#include <poker/server.hpp>

#include <crow.h>

#include <sys/types.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>

#include <charconv>
#include <chrono>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <future>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>

namespace fs = std::filesystem;

namespace {

struct Options {
    int      port = 18080;
    int      turnSeconds = 30;
    fs::path staticDir;
};

void printUsage() {
    std::cout << "Использование: server [--port N] [--static КАТАЛОГ] [--turn-seconds N]\n"
                 "  --port          порт HTTP и WebSocket (по умолчанию 18080)\n"
                 "  --static        каталог клиента (по умолчанию ./static)\n"
                 "  --turn-seconds  время на ход в секундах (по умолчанию 30)\n";
}

std::optional<int> parseNumber(std::string_view text, int min, int max) {
    int value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc{} || end != text.data() + text.size() || value < min || value > max)
        return std::nullopt;
    return value;
}

std::optional<Options> parseOptions(int argc, char** argv) {
    Options o;
    for (int i = 1; i < argc; i += 2) {
        const std::string_view key = argv[i];
        if (i + 1 >= argc) return std::nullopt;
        const std::string_view value = argv[i + 1];
        if (key == "--port") {
            auto n = parseNumber(value, 1, 65535);
            if (!n) return std::nullopt;
            o.port = *n;
        } else if (key == "--turn-seconds") {
            auto n = parseNumber(value, 1, 600);
            if (!n) return std::nullopt;
            o.turnSeconds = *n;
        } else if (key == "--static") {
            o.staticDir = value;
        } else {
            return std::nullopt;
        }
    }
    if (o.staticDir.empty())
        o.staticDir = fs::exists("static/index.html") ? fs::path("static") : fs::path(POKER_STATIC_DIR);
    return o;
}

std::string_view contentType(const fs::path& file) {
    const auto ext = file.extension();
    if (ext == ".html") return "text/html; charset=utf-8";
    if (ext == ".css")  return "text/css; charset=utf-8";
    if (ext == ".js")   return "text/javascript; charset=utf-8";
    if (ext == ".svg")  return "image/svg+xml";
    return "application/octet-stream";
}

/// Отдаёт файл клиента. Выход за пределы каталога static запрещён.
crow::response serveFile(const fs::path& root, const std::string& relative) {
    const fs::path path(relative);
    if (path.is_absolute() || relative.find('\\') != std::string::npos) return crow::response(404);
    for (const auto& part : path)
        if (part == "..") return crow::response(404);

    const fs::path full = root / path;
    std::error_code ec;
    if (!fs::is_regular_file(full, ec)) return crow::response(404);
    std::ifstream in(full, std::ios::binary);
    if (!in) return crow::response(404);

    crow::response res;
    res.body.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    res.set_header("Content-Type", std::string(contentType(full)));
    res.set_header("Cache-Control", "no-cache");
    return res;
}

/// Печатает адреса, по которым можно зайти с этой машины и из локальной сети.
void printAddresses(int port) {
    std::cout << "Сервер запущен.\n  На этом компьютере:  http://localhost:" << port << '\n';
    ifaddrs* list = nullptr;
    if (getifaddrs(&list) != 0) return;
    for (const ifaddrs* it = list; it; it = it->ifa_next) {
        if (!it->ifa_addr || it->ifa_addr->sa_family != AF_INET || (it->ifa_flags & IFF_LOOPBACK)) continue;
        char text[INET_ADDRSTRLEN]{};
        const auto* address = reinterpret_cast<const sockaddr_in*>(it->ifa_addr);
        if (inet_ntop(AF_INET, &address->sin_addr, text, sizeof text))
            std::cout << "  С других устройств:  http://" << text << ':' << port
                      << "   (" << it->ifa_name << ")\n";
    }
    freeifaddrs(list);
    std::cout << "Остановить: Ctrl+C\n" << std::flush;
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parseOptions(argc, argv);
    if (!options) {
        printUsage();
        return 1;
    }
    if (!fs::exists(options->staticDir / "index.html")) {
        std::cerr << "Не найден клиент: " << options->staticDir / "index.html" << '\n';
        return 1;
    }

    // server объявлен раньше app, значит разрушается позже: обработчики ссылаются на него.
    poker::Server server{std::chrono::seconds(options->turnSeconds)};
    crow::SimpleApp app;
    app.loglevel(crow::LogLevel::Warning);
    app.websocket_max_payload(4096);

    CROW_WEBSOCKET_ROUTE(app, "/ws")
        .onmessage([&server](crow::websocket::connection& conn, const std::string& data, bool binary) {
            server.onMessage(conn, data, binary);
        })
        .onclose([&server](crow::websocket::connection& conn, const std::string&, uint16_t) {
            server.onClose(conn);
        });

    const fs::path root = options->staticDir;
    CROW_ROUTE(app, "/")([root] { return serveFile(root, "index.html"); });
    CROW_ROUTE(app, "/<path>")([root](const std::string& file) { return serveFile(root, file); });

    try {
        app.bindaddr("0.0.0.0").port(static_cast<std::uint16_t>(options->port)).multithreaded();
        auto running = app.run_async();
        app.wait_for_server_start();
        // Если порт занят, run() завершается сразу: тогда это ошибка запуска.
        if (running.wait_for(std::chrono::milliseconds(300)) == std::future_status::ready) {
            running.get();
            std::cerr << "Не удалось запустить сервер на порту " << options->port
                      << ": возможно, он занят (выберите другой через --port)\n";
            server.shutdown();
            return 1;
        }
        printAddresses(options->port);
        running.get();
    } catch (const std::exception& e) {
        std::cerr << "Не удалось запустить сервер на порту " << options->port << ": " << e.what() << '\n';
        server.shutdown();
        return 1;
    }
    server.shutdown();
    return 0;
}
