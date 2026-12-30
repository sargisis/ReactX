// Tests for the reactx CLI (tools/reactx.cpp), run as a real program.
//   reactx_cli_tests            quick: files, manifest, errors (no compiling)
//   reactx_cli_tests --e2e      slow: new -> build (terminal, and web if EMSDK
//                               is set) -> dev with a rebuild after an edit
#include <fcntl.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <string>
#include <thread>
#include <vector>

#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>

#include "../src/ws_frame.hpp"
#include "reactx/http.hpp"
#include "reactx/json.hpp"
#include "reactx/version.hpp"

namespace fs = std::filesystem;
using namespace std::chrono_literals;

namespace {

int failures = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            ++failures;                                                               \
            std::cerr << "  FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                             \
    } while (0)

struct Result {
    int code = -1;
    std::string out;  // stdout + stderr
};

// Runs `reactx args...` in `cwd` and collects its output.
Result reactx(const std::vector<std::string>& args, const fs::path& cwd) {
    int pipefd[2];
    if (::pipe(pipefd) != 0) return {};
    pid_t pid = ::fork();
    if (pid == 0) {
        ::dup2(pipefd[1], 1);
        ::dup2(pipefd[1], 2);
        ::close(pipefd[0]);
        ::close(pipefd[1]);
        if (::chdir(cwd.c_str()) != 0) ::_exit(127);
        if (!std::getenv("REACTX_TEST_UPDATE_NOTICE")) ::setenv("REACTX_NO_UPDATE_CHECK", "1", 1);  // no network in tests
        else ::unsetenv("CI");  // CI turns the notice off; this test wants it (the stamp keeps the network out)
        std::vector<char*> argv{const_cast<char*>(REACTX_CLI)};
        for (const auto& a : args) argv.push_back(const_cast<char*>(a.c_str()));
        argv.push_back(nullptr);
        ::execv(REACTX_CLI, argv.data());
        ::_exit(127);
    }
    ::close(pipefd[1]);
    Result r;
    char buf[4096];
    for (ssize_t n; (n = ::read(pipefd[0], buf, sizeof buf)) > 0;) r.out.append(buf, static_cast<std::size_t>(n));
    ::close(pipefd[0]);
    int status = 0;
    ::waitpid(pid, &status, 0);
    r.code = WIFEXITED(status) ? WEXITSTATUS(status) : 128;
    return r;
}

std::string read(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

// A fresh folder, removed at the end.
struct TempDir {
    fs::path path = fs::temp_directory_path() / ("reactx_cli_test_" + std::to_string(::getpid()));
    TempDir() {
        fs::remove_all(path);
        fs::create_directories(path);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

// ---- quick tests ----

void quick(const fs::path& tmp) {
    std::cout << "new: web project files and manifest\n";
    auto made = reactx({"new", "my-app", "--local"}, tmp);
    CHECK(made.code == 0);
    CHECK(contains(made.out, "Created my-app (web app)"));
    fs::path app = tmp / "my-app";
    for (const char* f : {"reactx.json", "CMakeLists.txt", "CMakePresets.json", "src/main.cpp", "src/app.cpp", "src/app.hpp",
                          "tests/app_tests.cpp", "public/style.css", ".gitignore",
                          "README.md", "AGENTS.md", ".clangd", ".vscode/settings.json", ".vscode/extensions.json"})
        CHECK(fs::exists(app / f));
    // The editor reads the web build's flags through clangd, not IntelliSense.
    CHECK(contains(read(app / ".clangd"), "CompilationDatabase: build/web") && contains(read(app / ".clangd"), "-fcontracts"));
    CHECK(contains(read(app / ".vscode/settings.json"), "\"C_Cpp.intelliSenseEngine\": \"disabled\""));
    CHECK(contains(read(app / ".vscode/settings.json"), "${env:EMSDK}/upstream/bin/clangd"));
    auto agents = read(app / "AGENTS.md");  // notes for AI agents: filled in, web rules, the API link
    CHECK(contains(agents, "# my-app — notes for coding agents") && contains(agents, "reactx/dom.hpp"));
    CHECK(contains(agents, "llms.txt") && contains(agents, "onPointerDown") && !contains(agents, "{{"));
    CHECK(contains(agents, "reactx/ui.hpp") && contains(agents, "reactx test"));  // components, tests
    auto manifest = rx::json::parse(read(app / "reactx.json"));
    CHECK(manifest["name"].asString() == "my-app");
    CHECK(manifest["template"].asString() == "web");
    CHECK(manifest["reactx"]["path"].asString() == REACTX_SOURCE_DIR);
    CHECK(manifest["web"]["base"].asString() == "/");
    CHECK(contains(read(app / "CMakeLists.txt"), "reactx_add_app(my_app SOURCES src/main.cpp src/app.cpp"));  // '-' -> '_'
    CHECK(contains(read(app / "src/app.cpp"), "Hello, my-app!") && contains(read(app / "src/main.cpp"), "mountDom(rx::h(App))"));
    CHECK(contains(read(app / "tests/app_tests.cpp"), "RX_TEST(") && contains(read(app / "tests/app_tests.cpp"), "Hello, my-app!"));

    std::cout << "test: help, and a project without tests\n";
    auto testHelp = reactx({"test", "--help"}, tmp);
    CHECK(testHelp.code == 0 && contains(testHelp.out, "RX_TEST(") && contains(testHelp.out, "s.click("));
    fs::remove_all(app / "tests");
    auto noTests = reactx({"test"}, app);
    CHECK(noTests.code != 0 && contains(noTests.out, "no tests/*.cpp here"));

    std::cout << "new: terminal project, git dependency by default\n";
    CHECK(reactx({"new", "tui", "--terminal"}, tmp).code == 0);
    auto tui = rx::json::parse(read(tmp / "tui/reactx.json"));
    CHECK(tui["template"].asString() == "terminal");
    CHECK(tui["reactx"]["git"].asString() == "https://github.com/sargisis/ReactX.git");
    CHECK(tui["reactx"]["rev"].asString() == std::string("v") + REACTX_VERSION);  // the release tag, not a branch
    CHECK(!tui.contains("web"));
    CHECK(contains(read(tmp / "tui/src/main.cpp"), "TerminalApp app;"));
    auto tuiAgents = read(tmp / "tui/AGENTS.md");  // terminal flavour: no browser rules
    CHECK(contains(tuiAgents, "reactx/terminal.hpp") && !contains(tuiAgents, "onPointerDown") && !contains(tuiAgents, "{{"));
    CHECK(contains(tuiAgents, ".scroll = true"));  // long lists
    CHECK(contains(read(tmp / "tui/.clangd"), "CompilationDatabase: build/native"));
    CHECK(!contains(read(tmp / "tui/.vscode/settings.json"), "clangd.path"));  // any clangd: no Emscripten needed
    auto container = rx::json::parse(read(tmp / "tui/.devcontainer/devcontainer.json"));  // this release's image
    CHECK(container["image"].asString() == std::string("ghcr.io/sargisis/reactx:") + REACTX_VERSION);
    CHECK(container["name"].asString() == "tui");
    CHECK(!fs::exists(app / ".devcontainer"));  // --local: the image has no local sources

    std::cout << "new: bad names and existing folders\n";
    CHECK(reactx({"new", "1abc"}, tmp).code != 0);
    CHECK(reactx({"new", "a/b"}, tmp).code != 0);
    CHECK(reactx({"new", "../evil"}, tmp).code != 0);
    auto again = reactx({"new", "my-app"}, tmp);
    CHECK(again.code != 0 && contains(again.out, "already exists"));

    std::cout << "add / remove dependencies (also from a subfolder)\n";
    auto added = reactx({"add", "fmt", "https://github.com/fmtlib/fmt.git", "--rev", "11.0.2", "--target", "fmt::fmt"}, app / "src");
    CHECK(added.code == 0 && contains(added.out, "Added fmt"));
    auto withDep = rx::json::parse(read(app / "reactx.json"));
    CHECK(withDep["dependencies"]["fmt"]["rev"].asString() == "11.0.2");
    CHECK(withDep["dependencies"]["fmt"]["target"].asString() == "fmt::fmt");
    CHECK(reactx({"add", "fmt", "https://github.com/fmtlib/fmt.git", "--rev", "12.0.0"}, app).out.find("Updated fmt") !=
          std::string::npos);
    CHECK(reactx({"add", "bad", "ftp://example.com/x"}, app).code != 0);
    CHECK(reactx({"add", "onlyname"}, app).code != 0);
    CHECK(reactx({"remove", "fmt"}, app).code == 0);
    CHECK(rx::json::parse(read(app / "reactx.json"))["dependencies"].size() == 0);
    CHECK(reactx({"remove", "fmt"}, app).code != 0);

    std::cout << "broken manifest is reported, not crashed on\n";
    std::ofstream(app / "reactx.json") << "{ not json";
    auto broken = reactx({"add", "x", "https://example.com/x.git"}, app);
    CHECK(broken.code == 1 && contains(broken.out, "reactx.json: json: "));
    // Checked field by field (C++26 reflection): the message says where.
    std::ofstream(app / "reactx.json") << R"({"dependencies": {}})";
    CHECK(contains(reactx({"remove", "x"}, app).out, "reactx.json: missing field \"name\""));
    std::ofstream(app / "reactx.json") << R"({"name": "app", "dependencies": []})";
    CHECK(contains(reactx({"remove", "x"}, app).out, "reactx.json: field \"dependencies\": expected an object"));
    std::ofstream(app / "reactx.json") << R"({"name": "app", "dependencies": {"fmt": {"git": "https://x"}}})";
    CHECK(contains(reactx({"remove", "x"}, app).out, "reactx.json: field \"dependencies\": \"fmt\": missing field \"rev\""));

    std::cout << "dev: bad proxy rules stop it before building\n";
    std::ofstream(app / "reactx.json") << R"({"name": "app", "web": {"proxy": {"api": "http://127.0.0.1:5000"}}})";
    auto noSlash = reactx({"dev"}, app);
    CHECK(noSlash.code != 0 && contains(noSlash.out, "proxy prefix \"api\" must start with /"));
    std::ofstream(app / "reactx.json") << R"({"name": "app", "web": {"proxy": {"/api": "https://example.com"}}})";
    CHECK(contains(reactx({"dev"}, app).out, "https isn't supported"));
    std::ofstream(app / "reactx.json") << R"({"name": "app"})";
    CHECK(contains(reactx({"dev", "--proxy", "/graphql=localhost:4000"}, app).out, "isn't a URL like http://"));
    CHECK(contains(reactx({"dev", "--proxy", "http://h:70000"}, app).out, "bad port"));

    std::cout << "build: a Ninja error is shown with its reason\n";
    {
        // A cmake that fails as the real one does when build.ninja is broken.
        fs::path bin = tmp / "fake-bin", dir = tmp / "ninja-app";
        fs::create_directories(bin);
        fs::create_directories(dir / "build/native");
        std::ofstream(dir / "reactx.json") << R"({"name": "ninja-app", "template": "terminal"})";
        std::ofstream(dir / "build/native/build.ninja") << "rule r\n  LIBS = a.a $<BUILD_LOCAL_INTERFACE:@std> b.a\n";
        std::ofstream(bin / "cmake") << "#!/bin/sh\ncat <<'END'\n"
                                        "ninja: error: build.ninja:2: bad $-escape (literal $ must be written as $$)\n\nEND\nexit 1\n";
        fs::permissions(bin / "cmake", fs::perms::owner_all);
        const char* old = std::getenv("PATH");
        const std::string path = old ? old : "";
        ::setenv("PATH", (bin.string() + ":" + path).c_str(), 1);
        auto broken = reactx({"build"}, dir);
        ::setenv("PATH", path.c_str(), 1);
        CHECK(broken.code != 0 && contains(broken.out, "ninja: error: build.ninja:2: bad $-escape"));
        CHECK(contains(broken.out, "$<BUILD_LOCAL_INTERFACE:@std>\n") && contains(broken.out, "→ "));
        CHECK(!contains(broken.out, "\n\n\n"));
    }

    std::cout << "errors and help\n";
    auto outside = reactx({"build"}, tmp);
    CHECK(outside.code != 0 && contains(outside.out, "no reactx.json"));
    auto unknown = reactx({"frobnicate"}, tmp);
    CHECK(unknown.code == 2 && contains(unknown.out, "unknown command"));
    CHECK(reactx({"help"}, tmp).code == 0);
    auto addHelp = reactx({"add", "--help"}, tmp);  // help for one command, not "unknown option"
    CHECK(addHelp.code == 0 && contains(addHelp.out, "--target T") && contains(addHelp.out, "Example:"));
    CHECK(contains(reactx({"help", "dev"}, tmp).out, "--proxy [PREFIX=]URL"));
    CHECK(contains(reactx({"build", "-h"}, tmp).out, "--native"));
    CHECK(reactx({"frobnicate", "--help"}, tmp).code == 2);
    CHECK(contains(reactx({"--version"}, tmp).out, std::string("reactx ") + REACTX_VERSION));

    std::cout << "a newer release found by the daily check is announced, with how to get it\n";
    {
        fs::path home = tmp / "notice-home";
        fs::create_directories(home);
        std::ofstream(home / "update-check") << "";  // checked just now: no new check starts
        std::ofstream(home / "update-check.tags") << "abc\trefs/tags/v0.1.0\ndef\trefs/tags/v99.0.0\nfed\trefs/tags/v100.0.0-rc.1\n";
        ::setenv("REACTX_HOME", home.c_str(), 1);
        ::setenv("REACTX_TEST_UPDATE_NOTICE", "1", 1);
        auto told = reactx({"build"}, tmp);  // no project here: fails, but says it first
        ::unsetenv("REACTX_TEST_UPDATE_NOTICE");
        CHECK(contains(told.out, "ReactX v99.0.0 is out") && contains(told.out, "reactx upgrade") &&
              contains(told.out, "releases/tag/v99.0.0"));
        CHECK(!contains(reactx({"build"}, tmp).out, "is out"));  // REACTX_NO_UPDATE_CHECK=1
        CHECK(!contains(reactx({"--version"}, tmp).out, "is out"));
        ::unsetenv("REACTX_HOME");
        auto upgradeHelp = reactx({"upgrade", "--help"}, tmp);
        CHECK(upgradeHelp.code == 0 && contains(upgradeHelp.out, "REACTX_NO_UPDATE_CHECK"));
        auto badUpgrade = reactx({"upgrade", "--to", "nope"}, tmp);
        CHECK(badUpgrade.code != 0 && contains(badUpgrade.out, "--to needs a version"));
    }

    std::cout << "install: --check lists the tools without downloading anything\n";
    {
        auto checked = reactx({"install", "--check"}, tmp);
        CHECK(checked.code == 0 || checked.code == 1);  // 1: something is missing on this machine
        for (const char* tool : {"cmake", "ninja", "emscripten", "gcc"}) CHECK(contains(checked.out, tool));
        CHECK(!fs::exists(tmp / "rx-home"));  // --check writes nothing
        CHECK(contains(reactx({"install", "--help"}, tmp).out, "Emscripten"));
        auto bad = reactx({"install", "--nope"}, tmp);
        CHECK(bad.code != 0 && contains(bad.out, "unknown option --nope"));
    }
}

// `reactx test` that can't build says why, not always "run reactx update".
// Tiny CMake projects without ReactX, so nothing of it is compiled.
void testHints(const fs::path& tmp) {
    std::cout << "test: the hint after a failed build names the real reason\n";
    int n = 0;
    auto hint = [&](const std::string& reactxSource, const std::string& cmake) {
        fs::path dir = tmp / ("hint-" + std::to_string(++n));
        fs::create_directories(dir / "tests");
        std::ofstream(dir / "tests/app_tests.cpp") << "int main() {}\n";
        std::ofstream(dir / "reactx.json") << R"({"name": "my-app", "reactx": )" << reactxSource << "}";
        std::ofstream(dir / "CMakePresets.json") << R"({"version": 6,
            "configurePresets": [{"name": "native", "generator": "Ninja", "binaryDir": "${sourceDir}/build/native"}],
            "buildPresets": [{"name": "native", "configurePreset": "native"}]})";
        std::ofstream(dir / "CMakeLists.txt") << "cmake_minimum_required(VERSION 3.24)\nproject(x LANGUAGES NONE)\n" << cmake;
        auto r = reactx({"test"}, dir);
        CHECK(r.code == 1);
        auto at = r.out.rfind("reactx: test: ");
        CHECK(at != std::string::npos);
        return at == std::string::npos ? r.out : r.out.substr(at);
    };
    const std::string now = R"({"git": "https://example.com/x.git", "rev": "v1.9.1"})";
    const std::string old = R"({"git": "https://example.com/x.git", "rev": "v0.17.0"})";
    const std::string failingStep = "add_custom_target(my_app_tests COMMAND ${CMAKE_COMMAND} -E false)\n";

    // The tests' code (or the app's) is wrong: no word about versions, whatever the project's ReactX.
    for (const auto& source : {now, old}) {
        auto step = hint(source, failingStep);
        CHECK(contains(step, "the tests don't build") && !contains(step, "v0.18.0") && !contains(step, "reactx update"));
    }
    auto configure = hint(now, "message(FATAL_ERROR \"broken on purpose\")\n");
    CHECK(contains(configure, "CMake couldn't configure") && !contains(configure, "reactx update"));
    // CMakeLists.txt broken after the first build: Ninja runs CMake again, and that fails.
    hint(now, failingStep);
    fs::path dir = tmp / ("hint-" + std::to_string(n));
    std::ofstream(dir / "CMakeLists.txt", std::ios::app) << "message(FATAL_ERROR \"broken later\")\n";
    fs::last_write_time(dir / "CMakeLists.txt", fs::file_time_type::clock::now() + 2s);  // surely newer than build.ninja
    auto again = reactx({"test"}, dir);
    CHECK(again.code == 1 && contains(again.out, "test: CMake couldn't configure") && !contains(again.out, "reactx update"));

    // No <name>_tests target: the only case where an old ReactX can be the reason.
    auto noTargetOld = hint(old, "");
    CHECK(contains(noTargetOld, "ReactX v0.17.0") && contains(noTargetOld, "run `reactx update`"));
    auto noTarget = hint(now, "");
    CHECK(contains(noTarget, "no target my_app_tests") && contains(noTarget, "reactx_add_app(my_app ...)"));
    CHECK(!contains(noTarget, "v0.18.0") && !contains(noTarget, "reactx update"));
    for (const std::string source : {R"({"path": "/src/reactx"})", R"({"git": "https://example.com/x.git", "rev": "main"})"}) {
        auto unknown = hint(source, "");  // the version isn't known: both reasons
        CHECK(contains(unknown, "no target my_app_tests") && contains(unknown, "v0.18.0 or newer"));
    }
}

// `reactx update` against a local git repository with release tags (no network).
void update(const fs::path& tmp) {
    std::cout << "update picks the newest release (SemVer, not text order)\n";
    fs::path repo = tmp / "fake-reactx";
    fs::create_directories(repo);
    std::string git = "git -C " + repo.string() + " -c user.name=t -c user.email=t@t -c init.defaultBranch=main ";
    bool ok = std::system((git + "init -q && " + git + "commit -q --allow-empty -m x").c_str()) == 0;
    for (const char* tag : {"v0.1.0", "v0.2.0", "v0.9.0", "v0.10.0", "v0.11.0-rc.1", "latest", "v1.2"})
        ok = ok && std::system((git + "tag " + tag).c_str()) == 0;
    CHECK(ok);
    if (!ok) return;  // no git here

    fs::path app = tmp / "upd-app";
    fs::create_directories(app);
    auto manifest = [&](const std::string& rev) {
        std::ofstream(app / "reactx.json") << R"({"name": "upd-app", "reactx": {"git": "file://)" + repo.string() +
                                                  R"(", "rev": ")" + rev + R"("}, "dependencies": {}})";
    };
    auto rev = [&] { return rx::json::parse(read(app / "reactx.json"))["reactx"]["rev"].asString(); };

    manifest("v0.2.0");
    auto check = reactx({"update", "--check"}, app);
    CHECK(check.code == 0 && contains(check.out, "v0.2.0 → v0.10.0 is available"));
    CHECK(rev() == "v0.2.0");  // --check changes nothing

    auto up = reactx({"update"}, app);
    CHECK(up.code == 0 && contains(up.out, "ReactX v0.2.0 → v0.10.0"));
    CHECK(contains(up.out, "may need changes in your code"));  // a new MINOR while MAJOR is 0
    CHECK(rev() == "v0.10.0");                                  // not v0.9.0, not the -rc.1
    CHECK(contains(reactx({"update"}, app).out, "the newest version, nothing to do"));

    auto pre = reactx({"update", "--to", "v0.11.0-rc.1"}, app);  // a pre-release only when asked
    CHECK(pre.code == 0 && rev() == "v0.11.0-rc.1");
    auto ahead = reactx({"update"}, app);  // v0.11.0-rc.1 > v0.10.0: never downgrade without --to
    CHECK(ahead.code == 0 && contains(ahead.out, "newer than the newest release v0.10.0") && rev() == "v0.11.0-rc.1");
    CHECK(reactx({"update", "--to", "v0.10.0"}, app).code == 0 && rev() == "v0.10.0");
    auto missing = reactx({"update", "--to", "v3.0.0"}, app);
    CHECK(missing.code == 1 && contains(missing.out, "there is no release v3.0.0"));
    CHECK(reactx({"update", "--to", "latest"}, app).code == 1);  // not a version
    CHECK(reactx({"update", "--sideways"}, app).code == 1);

    manifest("main");  // a branch, not a release: update pins the newest release
    CHECK(contains(reactx({"update"}, app).out, "\"main\" (not a release) → v0.10.0") && rev() == "v0.10.0");

    std::ofstream(app / "reactx.json") << R"({"name": "upd-app", "reactx": {"path": "/src/reactx"}})";
    auto local = reactx({"update"}, app);
    CHECK(local.code == 0 && contains(local.out, "local ReactX sources"));

    manifest("v0.1.0");
    std::ofstream(app / "reactx.json") << R"({"name": "upd-app", "reactx": {"git": "file:///nowhere/at/all", "rev": "v0.1.0"}})";
    auto offline = reactx({"update"}, app);
    CHECK(offline.code == 1 && contains(offline.out, "can't list the releases"));
}

// ---- slow end-to-end tests ----

std::string httpGet(int port, const std::string& path) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<std::uint16_t>(port));
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) != 0) {
        ::close(fd);
        return {};
    }
    std::string req = "GET " + path + " HTTP/1.1\r\nHost: localhost\r\n\r\n";
    ::send(fd, req.data(), req.size(), MSG_NOSIGNAL);
    std::string raw;
    char buf[8192];
    for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) raw.append(buf, static_cast<std::size_t>(n));
    ::close(fd);
    auto end = raw.find("\r\n\r\n");
    return end == std::string::npos ? std::string{} : raw.substr(end + 4);
}

// A WebSocket through `port`: the echo of "hi", or "" if anything fails.
std::string webSocketEcho(int port, const std::string& path) {
    int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(static_cast<std::uint16_t>(port));
    ::inet_pton(AF_INET, "127.0.0.1", &addr.sin_addr);
    timeval timeout{.tv_sec = 5, .tv_usec = 0};
    ::setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof timeout);
    std::string got;
    if (::connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof addr) == 0) {
        std::string req = "GET " + path + " HTTP/1.1\r\nHost: localhost\r\nUpgrade: websocket\r\nConnection: Upgrade\r\n"
                          "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\nSec-WebSocket-Version: 13\r\n\r\n" +
                          rx::detail::ws::encode(rx::detail::ws::Text, "hi", true);
        ::send(fd, req.data(), req.size(), MSG_NOSIGNAL);
        std::string raw;
        char buf[8192];
        for (ssize_t n; (n = ::recv(fd, buf, sizeof buf, 0)) > 0;) {
            raw.append(buf, static_cast<std::size_t>(n));
            auto end = raw.find("\r\n\r\n");
            if (end == std::string::npos) continue;
            std::string frames = raw.substr(end + 4);
            int error = 0;
            if (auto f = rx::detail::ws::take(frames, false, error)) {
                got = raw.starts_with("HTTP/1.1 101") ? f->payload : "";
                break;
            }
        }
    }
    ::close(fd);
    return got;
}

template <class F>
bool waitFor(F ready, std::chrono::seconds limit) {
    auto until = std::chrono::steady_clock::now() + limit;
    while (std::chrono::steady_clock::now() < until) {
        if (ready()) return true;
        std::this_thread::sleep_for(250ms);
    }
    return false;
}

void endToEnd(const fs::path& tmp) {
    std::cout << "e2e: terminal app builds\n";
    CHECK(reactx({"new", "term-app", "--terminal", "--local"}, tmp).code == 0);
    auto built = reactx({"build"}, tmp / "term-app");
    CHECK(built.code == 0);
    CHECK(fs::exists(tmp / "term-app/build/native/term_app"));
    if (built.code != 0) std::cerr << built.out.substr(built.out.size() > 3000 ? built.out.size() - 3000 : 0) << '\n';

    std::cout << "e2e: reactx test builds and runs the project's tests\n";
    auto tested = reactx({"test"}, tmp / "term-app");
    CHECK(tested.code == 0 && contains(tested.out, "OK, 2 tests passed"));
    {
        std::ofstream(tmp / "term-app/tests/app_tests.cpp", std::ios::app)
            << "\nRX_TEST(fails_on_purpose) { rx::testing::Screen s(rx::h(App)); CHECK(s.shows(\"no such text\")); }\n";
    }
    auto failing = reactx({"test"}, tmp / "term-app");
    CHECK(!contains(failing.out, "don't build"));  // built and ran: the test failed, not the build
    CHECK(failing.code != 0 && contains(failing.out, "FAIL") && contains(failing.out, "no such text"));
    auto filtered = reactx({"test", "plus_one"}, tmp / "term-app");
    CHECK(filtered.code == 0 && contains(filtered.out, "OK, 1 test passed"));

    std::cout << "e2e: a changed reactx.json is picked up (reactx update / add)\n";
    // --verbose: the build's own output (CMake's "Configuring done"), not just the summary.
    CHECK(!contains(reactx({"build", "--verbose"}, tmp / "term-app").out, "Configuring done"));  // nothing changed
    std::this_thread::sleep_for(1100ms);  // a newer modification time than CMakeCache.txt
    auto text = read(tmp / "term-app/reactx.json");
    std::ofstream(tmp / "term-app/reactx.json") << text;
    auto again = reactx({"build", "--verbose"}, tmp / "term-app");
    CHECK(again.code == 0 && contains(again.out, "Configuring done"));

    std::cout << "e2e: a broken build.ninja is made again, without deleting build/native\n";
    {
        fs::path app = tmp / "term-app", native = app / "build/native", ninja = native / "build.ninja";
        // The rewritten reactx.json above is newer than CMakeCache.txt (CMake leaves an
        // unchanged cache alone), so every build would configure before Ninja runs.
        fs::last_write_time(app / "reactx.json", fs::last_write_time(native / "CMakeCache.txt") - 1s);
        const std::string good = read(ninja);
        std::ofstream(native / "kept.txt") << "kept";
        const auto object = fs::last_write_time(native / "CMakeFiles/term_app.dir/src/main.cpp.o");
        auto heals = [&](const char* what, bool told) {
            fs::remove(native / "term_app");  // so that a build which does nothing shows
            auto r = reactx({"build"}, app);
            bool ok = r.code == 0 && fs::exists(native / "term_app") && read(ninja) == good &&
                      contains(r.out, "making it again") == told;
            if (!ok) std::cerr << "  " << what << ":\n" << r.out << '\n';
            return ok;
        };
        ::setenv("LC_ALL", "C", 1);  // the message in English
        std::ofstream(ninja, std::ios::app) << "\nbuild broken: phony $<X>\n";  // what CMake 4.5 + ReactX 1.9.0 left
        CHECK(heals("bad $-escape", true));
        std::ofstream(ninja) << good.substr(0, good.find("\nbuild ") + 8);
        CHECK(heals("cut off", true));
        std::ofstream(native / "CMakeFiles/rules.ninja") << "garbage\n";
        CHECK(heals("rules.ninja", true));
        std::ofstream(ninja).close();
        CHECK(heals("empty", false));
        fs::remove(ninja);
        CHECK(heals("missing", false));
        CHECK(heals("healthy", false));
        CHECK(!contains(reactx({"build", "--verbose"}, app).out, "Configuring done"));  // a working build isn't configured again
        CHECK(fs::exists(native / "kept.txt"));
        CHECK(fs::last_write_time(native / "CMakeFiles/term_app.dir/src/main.cpp.o") == object);  // nor compiled again

        // CMake itself fails: its error is shown, and shown again by the next build.
        const std::string lists = read(app / "CMakeLists.txt");
        std::ofstream(app / "CMakeLists.txt", std::ios::app) << "message(FATAL_ERROR \"broken on purpose\")\n";
        std::ofstream(ninja) << "garbage\n";
        for (int i = 0; i < 2; ++i) {
            auto r = reactx({"build"}, app);
            CHECK(r.code != 0 && contains(r.out, "broken on purpose"));
        }
        std::ofstream(app / "CMakeLists.txt") << lists;
        CHECK(reactx({"build"}, app).code == 0);
        ::unsetenv("LC_ALL");
    }

    std::cout << "e2e: a native build of a web project builds its tests, not the browser main\n";
    {
        fs::path dir = tmp / "web-tests";
        CHECK(reactx({"new", "web-tests", "--local"}, tmp).code == 0);
        fs::create_directories(dir / "tests");
        std::ofstream(dir / "tests/app_tests.cpp") << "#include \"reactx/reactx.hpp\"\nint main() { return rx::h(\"p\").type == \"p\" ? 0 : 1; }\n";
        std::ofstream(dir / "CMakeLists.txt", std::ios::app)
            << "if(NOT EMSCRIPTEN)\n  add_executable(app_tests tests/app_tests.cpp)\n"
               "  target_link_libraries(app_tests PRIVATE reactx::reactx)\nendif()\n";
        std::string cmd = "cd '" + dir.string() + "' && cmake -S . -B build/test -G Ninja -DCMAKE_CXX_COMPILER='" REACTX_TEST_CXX
                          "' > build.log 2>&1 && cmake --build build/test >> build.log 2>&1 && ./build/test/app_tests";
        bool ok = std::system(cmd.c_str()) == 0;
        CHECK(ok);
        if (!ok) std::cerr << read(dir / "build.log").substr(0, 3000) << '\n';
        CHECK(!fs::exists(dir / "build/test/web_tests"));  // the app (main calls mountDom) is left out
    }

    if (!std::getenv("EMSDK")) {
        std::cout << "e2e: web part SKIPPED (EMSDK is not set)\n";
        return;
    }
    std::cout << "e2e: web app builds\n";
    fs::path web = tmp / "web-app";
    CHECK(reactx({"new", "web-app", "--local"}, tmp).code == 0);
    auto wb = reactx({"build"}, web);
    CHECK(wb.code == 0);
    for (const char* f : {"index.html", "index.js", "index.wasm", "404.html", "style.css"}) CHECK(fs::exists(web / "build/web/dist" / f));
    // A built site doesn't poll the dev server (only `reactx dev` adds the reload script).
    CHECK(!contains(read(web / "build/web/dist/index.html"), "__reactx"));
    CHECK(!contains(read(web / "build/web/dist/404.html"), "__reactx"));

    std::cout << "e2e: a CSS edit alone reaches dist\n";
    std::ofstream(web / "public/style.css", std::ios::app) << "\n.css-probe { color: red; }\n";
    CHECK(reactx({"build"}, web).code == 0);
    CHECK(contains(read(web / "build/web/dist/style.css"), ".css-probe"));

    std::cout << "e2e: build reports the .wasm size and what makes it big\n";
    CHECK(contains(wb.out, "index.wasm: ") && !contains(wb.out, "reactx: size:"));  // a fresh project is lean
    CHECK(contains(wb.out, "biggest parts: ") && contains(wb.out, "ReactX reconciler.cpp"));
    {
        std::ofstream main(web / "src/main.cpp", std::ios::app);
        main << "\n#include <format>\nstatic const std::string sizeProbe = std::format(\"{}\", 42);\n";
    }
    auto heavy = reactx({"build"}, web);
    CHECK(heavy.code == 0 && contains(heavy.out, "reactx: size: std::format") && contains(heavy.out, "src/main.cpp"));

    std::cout << "e2e: prerender writes the listed routes\n";
    {
        auto m = rx::json::parse(read(web / "reactx.json"));
        m["web"]["prerender"] = rx::json::array({"/", "/about"});
        std::ofstream(web / "reactx.json") << m.dump(2);
    }
    auto pre = reactx({"build"}, web);
    CHECK(pre.code == 0 && contains(pre.out, "prerendered /about -> about.html"));
    fs::path dist = web / "build/web/dist";
    CHECK(contains(read(dist / "index.html"), "Hello, web-app!"));  // the home page, before the .wasm
    CHECK(contains(read(dist / "index.html"), "<main id=app>"));     // still the page's main landmark
    CHECK(contains(read(dist / "about.html"), "<h1>About</h1>") && contains(read(dist / "about.html"), "href=\"/about\""));
    CHECK(contains(read(dist / "about.html"), "<title>About</title>"));  // useTitle, though effects don't run there
    CHECK(contains(read(dist / "index.html"), "id=\"rx-ui-styles\""));  // rx::ui's CSS is in the page too
    for (const char* empty : {"404.html", "200.html"})                  // other routes: the page without content
        CHECK(contains(read(dist / empty), "<main id=app></main>") && !contains(read(dist / empty), "Hello"));

    std::cout << "e2e: dev serves, proxies /api, rebuilds after an edit, survives a broken edit\n";
    rx::net::HttpServer backend("127.0.0.1", 0);  // the app's own API server (Flask, ...)
    backend.get("/api/ping", [](const rx::net::Request& q) { return rx::net::Response::text("pong " + q.query); });
    backend.webSocket("/api/ws", {.onMessage = [](const rx::net::WebSocketPtr& w, const std::string& m) { w->send("echo " + m); }});
    backend.start();
    std::jthread backendThread([&] { backend.run(); });
    int port = 18000 + ::getpid() % 2000;
    pid_t dev = ::fork();
    if (dev == 0) {
        int null = ::open("/dev/null", O_WRONLY);
        ::dup2(null, 1);
        ::dup2(null, 2);
        if (::chdir(web.c_str()) != 0) ::_exit(127);
        std::string p = std::to_string(port);
        std::string api = "http://127.0.0.1:" + std::to_string(backend.port());
        ::execl(REACTX_CLI, REACTX_CLI, "dev", "--port", p.c_str(), "--proxy", api.c_str(), static_cast<char*>(nullptr));
        ::_exit(127);
    }
    CHECK(waitFor([&] { return httpGet(port, "/__reactx/version") == "1"; }, 120s));
    CHECK(contains(httpGet(port, "/"), "__reactx/version"));        // the reload script, added by dev
    CHECK(contains(httpGet(port, "/some/route"), "__reactx/version"));  // also on SPA routes
    CHECK(httpGet(port, "/api/ping?x=1") == "pong x=1");               // --proxy
    CHECK(webSocketEcho(port, "/api/ws") == "echo hi");                // --proxy passes WebSockets through
    CHECK(contains(httpGet(port, "/some/route"), "<main id=app>") ||  // SPA fallback (minified HTML)
          contains(httpGet(port, "/some/route"), "<main id=\"app\">"));

    std::string marker = "edited-" + std::to_string(::getpid());
    std::string original = read(web / "src/app.cpp");
    std::string edited = original;
    edited.replace(edited.find("Hello, web-app!"), std::string("Hello, web-app!").size(), marker);
    std::ofstream(web / "src/app.cpp") << edited;
    CHECK(waitFor([&] { return httpGet(port, "/__reactx/version") == "2"; }, 300s));
    CHECK(contains(httpGet(port, "/index.wasm"), marker));

    std::ofstream(web / "src/app.cpp") << edited << "\nthis is not C++\n";
    std::this_thread::sleep_for(20s);  // enough for the failed rebuild
    CHECK(httpGet(port, "/__reactx/version") == "2");                 // the old build stays
    CHECK(contains(httpGet(port, "/index.wasm"), marker));

    ::kill(dev, SIGINT);
    int status = 0;
    ::waitpid(dev, &status, 0);
    CHECK(WIFEXITED(status) && WEXITSTATUS(status) == 0);  // Ctrl+C stops it cleanly
    backend.stop();
}

}  // namespace

int main(int argc, char** argv) {
    bool e2e = argc > 1 && std::string(argv[1]) == "--e2e";
    TempDir tmp;
    try {
        if (e2e) endToEnd(tmp.path);
        else {
            // Quick tests don't see the tools `reactx install` put into ~/.reactx:
            // with them, `reactx new` writes their path instead of ${env:EMSDK}.
            ::setenv("REACTX_HOME", (tmp.path / "rx-home").c_str(), 1);
            quick(tmp.path);
            testHints(tmp.path);
            update(tmp.path);
        }
    } catch (const std::exception& e) {
        ++failures;
        std::cerr << "  EXCEPTION: " << e.what() << '\n';
    }
    std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("OK, all tests passed")) << '\n';
    return failures ? 1 : 0;
}
