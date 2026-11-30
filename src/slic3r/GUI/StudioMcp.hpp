#pragma once

#include <string>
#include <nlohmann/json_fwd.hpp>

namespace Slic3r::GUI {
void start_studio_mcp(const std::string& data_dir);
void stop_studio_mcp();
nlohmann::json studio_mcp_call(const std::string& tool, const nlohmann::json& arguments);
} // namespace Slic3r::GUI
