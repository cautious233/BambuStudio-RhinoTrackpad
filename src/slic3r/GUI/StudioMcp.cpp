#include "StudioMcp.hpp"
#include <wx/app.h>
#include <boost/asio.hpp>
#include <wx/window.h>
#include <wx/timer.h>
#include <boost/log/trivial.hpp>
#include <nlohmann/json.hpp>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/socket.h>
#include <fcntl.h>
#include <unistd.h>
#include <atomic>
#include <thread>

namespace Slic3r::GUI {
namespace {
namespace asio = boost::asio;
using Socket = asio::local::stream_protocol;
using Error = boost::system::error_code;
using Json = nlohmann::json;

struct Request : std::enable_shared_from_this<Request> {
    Socket::socket socket;
    asio::steady_timer timer;
    asio::streambuf input{32768};
    std::string output;
    // A queued UI callback may outlive the client's deadline.
    std::atomic<bool> active{true};
    explicit Request(asio::io_context& io) : socket(io), timer(io) {}

    void close() {
        active = false;
        Error ignored;
        socket.close(ignored);
        timer.cancel();
    }
    void read() {
        auto self = shared_from_this();
        timer.expires_after(std::chrono::seconds(25));
        timer.async_wait([self](Error ec) {
            if (!ec)
                self->close();
        });
        asio::async_read_until(socket, input, '\n', [self](Error ec, size_t n) {
            if (ec) {
                self->close();
                return;
            }
            std::string line(n, '\0');
            std::istream(&self->input).read(line.data(), n);
            std::weak_ptr<Request> weak(self);
            wxTheApp->CallAfter([weak, line = std::move(line)] {
                auto req = weak.lock();
                if (!req || !req->active)
                    return;
                Json response;
                try {
                    auto call = Json::parse(line);
                    if (!call.at("arguments").is_object())
                        throw std::runtime_error("Expected arguments object");
                    const auto tool = call.at("name").get<std::string>();
                    const bool edits = tool == "select_printer" || tool == "rename_printer" ||
                                       tool == "update_ams_slot" || tool == "update_spool" ||
                                       tool == "open_print_dialog" || tool == "control_print_job";
                    if (edits && wxTheApp->GetTopWindow() && !wxTheApp->GetTopWindow()->IsEnabled())
                        throw std::runtime_error("Studio has a modal dialog open");
                    response["result"] = studio_mcp_call(tool, call.at("arguments"));
                } catch (const std::exception& e) {
                    response = {{"error", e.what()}};
                }
                auto bytes = response.dump(-1, ' ', false, Json::error_handler_t::replace) + "\n";
                asio::post(req->socket.get_executor(), [req, bytes = std::move(bytes)]() mutable {
                    if (!req->active)
                        return;
                    req->output = std::move(bytes);
                    asio::async_write(req->socket, asio::buffer(req->output),
                                      [req](Error, size_t) { req->close(); });
                });
            });
        });
    }
};

class Server {
    asio::io_context io;
    Socket::acceptor acceptor{io};
    std::thread worker;
    int lock_fd = -1;
    std::string socket_path;
    void accept() {
        auto request = std::make_shared<Request>(io);
        acceptor.async_accept(request->socket, [this, request](Error ec) {
            if (!ec) {
                uid_t uid;
                gid_t gid;
                if (::getpeereid(request->socket.native_handle(), &uid, &gid) == 0 && uid == ::geteuid())
                    request->read();
            }
            if (acceptor.is_open())
                accept();
        });
    }

public:
    bool start(const std::string& root) {
        const std::string dir = root + "/mcp";
        if (::mkdir(dir.c_str(), 0700) != 0 && errno != EEXIST)
            throw std::runtime_error("Cannot create private MCP directory");
        struct stat st{};
        if (::lstat(dir.c_str(), &st) || !S_ISDIR(st.st_mode) || st.st_uid != ::geteuid() ||
            (st.st_mode & 0077))
            throw std::runtime_error("MCP directory must be owned by the current user and mode 0700");
        lock_fd = ::open((dir + "/owner.lock").c_str(), O_RDWR | O_CREAT | O_CLOEXEC | O_NOFOLLOW, 0600);
        if (lock_fd == -1)
            throw std::runtime_error("Cannot open Studio profile lock");
        if (::flock(lock_fd, LOCK_EX | LOCK_NB)) {
            if (errno == EWOULDBLOCK)
                return false;
            throw std::runtime_error("Cannot lock Studio profile");
        }
        auto path = dir + "/studio.sock";
        Socket::endpoint endpoint(path);
        if (::lstat(path.c_str(), &st) == 0) {
            if (!S_ISSOCK(st.st_mode) || ::unlink(path.c_str()) != 0)
                throw std::runtime_error("Cannot replace stale Studio socket");
        }
        acceptor.open();
        acceptor.bind(endpoint);
        socket_path = path;
        if (::chmod(path.c_str(), 0600))
            throw std::runtime_error("Cannot protect MCP socket");
        acceptor.listen(8);
        accept();
        worker = std::thread([this] { io.run(); });
        return true;
    }
    ~Server() {
        io.stop();
        if (worker.joinable())
            worker.join();
        if (!socket_path.empty())
            ::unlink(socket_path.c_str());
        if (lock_fd != -1)
            ::close(lock_fd);
    }
};
class Retry : public wxTimer {
public:
    std::string profile;
    void Notify() override { start_studio_mcp(profile); }
};
std::unique_ptr<Retry> retry;
std::unique_ptr<Server> server;
} // namespace

void start_studio_mcp(const std::string& dir) {
    if (server)
        return;
    try {
        auto instance = std::make_unique<Server>();
        if (!instance->start(dir)) {
            if (!retry)
                retry = std::make_unique<Retry>();
            retry->profile = dir;
            retry->StartOnce(2000);
            return;
        }
        server = std::move(instance);
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "Studio MCP: " << e.what();
    }
}
void stop_studio_mcp() {
    retry.reset();
    server.reset();
}
} // namespace Slic3r::GUI
