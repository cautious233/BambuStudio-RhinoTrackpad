#include "StudioMcp.hpp"
#include "GUI_App.hpp"
#include "Plater.hpp"
#include "GLToolbar.hpp"
#include "SelectMachine.hpp"
#include "TaskManager.hpp"
#include "DeviceCore/DevManager.h"
#include "DeviceCore/DevBed.h"
#include "DeviceCore/DevChamber.h"
#include "DeviceCore/DevExtruderSystem.h"
#include "DeviceWeb/ViewModels/FilamentManager/FilamentManagerVM.hpp"
#include "fila_manager/wgtFilaManagerCloudDispatcher.h"
#include "fila_manager/wgtFilaManagerStore.h"
#include <algorithm>

namespace Slic3r::GUI {
using Json = nlohmann::json;
void studio_mcp_set_slot(MachineObject&, int, int, const std::string&, std::string);

namespace {
void require(bool ok, const char* msg) {
    if (!ok)
        throw std::runtime_error(msg);
}

std::string text_arg(const Json& args, const char* key, size_t max_size = 128) {
    auto s = args.at(key).get<std::string>();
    require(!s.empty() && s.size() <= max_size && s.find_first_of("\r\n\t") == s.npos && s.find('\0') == s.npos,
            "Invalid text argument");
    return s;
}
int index_arg(const Json& a, const char* k, int maximum) {
    const auto& v = a.at(k);
    require(v.is_number_integer() && v >= 0 && v <= maximum, "Index out of range");
    return v.get<int>();
}
std::string rgb_arg(const Json& a, const char* k) {
    auto value = text_arg(a, k, 7);
    require(value.size() == 7 && value[0] == '#' &&
                value.find_first_not_of("0123456789abcdefABCDEF", 1) == value.npos,
            "Use #RRGGBB for color");
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char c) { return std::toupper(c); });
    return value;
}
std::string task_id(MachineObject& p) {
    for (const auto* id : {&p.subtask_id_, &p.job_id_, &p.task_id_})
        if (!id->empty() && *id != "0")
            return *id;
    return {};
}
Json job(MachineObject& p) {
    return {{"job_id", task_id(p)},
            {"name", p.subtask_name},
            {"state", p.print_status},
            {"progress_percent", p.mc_print_percent},
            {"remaining_seconds", p.mc_left_time},
            {"layer", p.curr_layer},
            {"total_layers", p.total_layers},
            {"error", p.print_error}};
}
Json spool_tool(const std::string& tool, const Json& a) {
    auto& app = wxGetApp();
    auto* agent = app.getAgent();
    auto* store = app.fila_manager_store();
    auto* sync = app.fila_manager_cloud_disp();
    require(store && sync, "Enable Filament Manager in Studio Preferences and restart Studio");
    require(agent && agent->is_user_login(), "Sign in to Studio to use filament inventory");
    if (tool == "list_spools")
        return {{"spools", FilamentManagerVM::build_spool_list()},
                {"sync_busy", sync->is_busy()},
                {"last_sync", sync->last_synced_at()},
                {"last_sync_error", sync->last_error_code()}};
    require(agent->is_server_connected(), "Filament cloud service is disconnected");
    if (tool == "refresh_spools") {
        sync->enqueue_pull();
        return {{"state", "refresh_requested"}};
    }
    const auto id = text_arg(a, "spool_id");
    auto* spool = store->get_spool(id);
    require(spool, "Unknown spool");
    auto patch = a.at("patch");
    require(patch.is_object() && !patch.empty(), "Provide at least one spool change");
    for (auto it = patch.begin(); it != patch.end(); ++it) {
        if (it.key() == "note")
            require(it->is_string() && it->get_ref<const std::string&>().size() <= 1024, "Invalid note");
        else if (it.key() == "color_code")
            rgb_arg(patch, "color_code");
        else if (it.key() == "total_net_weight" || it.key() == "net_weight")
            index_arg(patch, it.key().c_str(), 100000);
        else
            throw std::runtime_error("Unsupported spool field: " + it.key());
    }
    if (patch.contains("total_net_weight") || patch.contains("net_weight"))
        require(patch.value("net_weight", spool->net_weight) <=
                    patch.value("total_net_weight", spool->effective_total_net_weight()),
                "Remaining weight exceeds total weight");
    if (patch.contains("color_code")) {
        auto rgb = rgb_arg(patch, "color_code");
        patch["color_code"] = rgb;
        patch["colors"] = Json::array({rgb});
        patch["color_type"] = 2;
    }
    sync->enqueue_push_update(id, patch);
    return {{"state", "queued"}, {"spool_id", id}};
}
} // namespace

Json studio_mcp_call(const std::string& tool, const Json& args) {
    auto& app = wxGetApp();
    require(app.preset_bundle && app.plater(), "Studio is still initializing");
    if (tool == "list_filament_presets")
        return FilamentManagerVM::build_preset_options();
    if (tool == "list_spools" || tool == "update_spool" || tool == "refresh_spools")
        return spool_tool(tool, args);
    auto* mgr = app.getDeviceManager();
    require(mgr && app.getAgent() && app.getAgent()->get_network_agent(),
            "Studio networking plugin is unavailable");
    if (tool == "list_printers")
        return FilamentManagerVM::build_machine_list();
    if (tool == "print_history") {
        auto* agent = app.getAgent();
        require(agent->is_user_login() && agent->is_server_connected(), "Studio cloud is disconnected");
        BBL::TaskQueryParams query{};
        query.limit = index_arg(args, "limit", 50);
        require(query.limit > 0, "Limit must be positive");
        query.offset = index_arg(args, "offset", 1000000);
        std::string raw;
        require(agent->get_user_tasks(query, &raw) == 0, "Studio could not retrieve print history");
        auto page = Json::parse(raw);
        Json rows = Json::array();
        for (const auto& hit : page.at("hits")) {
            Json row = Json::object();
            for (auto key : {"id", "title", "deviceId", "deviceName", "status", "startTime", "endTime"})
                if (hit.contains(key))
                    row[key] = hit.at(key);
            rows.push_back(std::move(row));
        }
        return {{"jobs", rows}, {"total", page.at("total")}};
    }
    if (tool == "print_dialog_status" || tool == "submit_print_job") {
        SelectMachineDialog* dialog = nullptr;
        for (auto* window : wxTopLevelWindows) {
            auto* candidate = dynamic_cast<SelectMachineDialog*>(window);
            if (candidate && candidate->IsShown() && candidate->IsModal()) {
                dialog = candidate;
                break;
            }
        }
        if (tool == "print_dialog_status")
            return dialog ? dialog->mcp_print_plan() : Json{{"open", false}};
        require(dialog && dialog->IsEnabled(), "No active print dialog");
        auto expected = args.at("plan");
        require(expected == dialog->mcp_print_plan() && expected.at("ready") == true,
                "Print plan changed or is not ready");
        dialog->mcp_request_send(expected);
        return {{"state", "send_requested"},
                {"device_id", expected.at("device_id")},
                {"plate", expected.at("plate")}};
    }
    if (tool == "open_print_dialog") {
        auto* plater = app.plater();
        auto* plate = plater->get_partplate_list().get_curr_plate();
        require(plate && plate->is_slice_result_valid(), "Slice the current plate in Studio first");
        wxPostEvent(plater, SimpleEvent(EVT_GLTOOLBAR_PRINT_PLATE));
        return {{"state", "print_dialog_requested"}, {"sent", false}};
    }
    const auto id = text_arg(args, "device_id");
    auto* p = mgr->get_my_machine(id);
    require(p, "Unknown printer in this Studio profile");
    if (tool == "select_printer") {
        require((mgr->get_selected_machine() == p && p->is_connected()) || mgr->set_selected_machine(id),
                "Could not select printer");
        return {{"selected_device_id", id}, {"connected", p->is_connected()}};
    }
    if (tool == "rename_printer") {
        auto name = text_arg(args, "name");
        auto wxname = wxString::FromUTF8(name);
        require(!wxname.empty() && wxname.size() <= 31 && name.front() != ' ' && name.back() != ' ' &&
                    name.find_first_of("<>[]:/\\|?*\"") == name.npos &&
                    name.find(PresetCollection::get_suffix_modified()) == name.npos,
                "Invalid Studio printer name");
        require(app.getAgent()->is_user_login() && app.getAgent()->is_server_connected(),
                "Sign in and connect Studio to rename a cloud printer");
        require(app.getAgent()->modify_printer_name(id, name) == 0, "Network plugin rejected printer rename");
        mgr->update_user_machine_list_info();
        return {{"state", "accepted"}, {"device_id", id}, {"name", name}};
    }
    bool connected = p->is_connected();
    Json status = {{"device_id", id},
                   {"name", p->get_dev_name()},
                   {"online", p->is_online()},
                   {"connected", connected},
                   {"selected", mgr->get_selected_machine() == p},
                   {"model", p->printer_type}};
    if (tool == "device_status") {
        if (connected && p->is_info_ready(false)) {
            status["job"] = job(*p);
            if (auto* bed = p->GetBed())
                status["bed_c"] = bed->GetBedTemp();
            if (auto chamber = p->GetChamber())
                status["chamber_c"] = chamber->GetChamberTemp();
            if (auto* ext = p->GetExtderSystem())
                if (auto e = ext->GetCurrentExtder())
                    status["nozzle_c"] = e->GetCurrentTemp();
            status["last_report_unix"] = std::chrono::system_clock::to_time_t(p->last_update_time);
        }
        return status;
    }
    require(mgr->get_selected_machine() == p, "Select this printer first");
    require(connected && p->is_info_ready(false), "Waiting for live printer data");
    if (tool == "list_ams")
        return FilamentManagerVM::build_ams_data();
    if (tool == "print_job")
        return job(*p);
    if (tool == "update_ams_slot") {
        require(!p->is_in_printing() && !p->is_in_prepare(), "Printer is busy");
        studio_mcp_set_slot(*p, index_arg(args, "ams_id", 255), index_arg(args, "slot_id", 255),
                            text_arg(args, "filament_id"), rgb_arg(args, "color").substr(1));
        return {{"state", "dispatched"}, {"device_id", id}};
    }
    if (tool == "control_print_job") {
        require(task_id(*p) == text_arg(args, "job_id"), "Print job changed");
        auto action = text_arg(args, "action");
        int rc = -1;
        if (action == "pause" && p->can_pause())
            rc = p->command_task_pause();
        else if (action == "resume" && p->can_resume())
            rc = p->command_task_resume();
        else if (action == "cancel" && p->can_abort())
            rc = p->command_task_abort();
        else
            throw std::runtime_error("Action unavailable for the current job state");
        require(rc == 0, "Network plugin rejected task command");
        return {{"state", "requested"}, {"action", action}, {"device_id", id}};
    }
    throw std::runtime_error("Unknown tool");
}
} // namespace Slic3r::GUI
