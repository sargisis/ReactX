// The CLI's reports of build errors (tools/explain.cpp): what the user sees for
// the output of Ninja and CMake. The outputs are copied from real runs.
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>

#include <unistd.h>

#include "../tools/explain.hpp"

namespace fs = std::filesystem;

namespace {

int failures = 0;

#define CHECK(cond)                                                                   \
    do {                                                                              \
        if (!(cond)) {                                                                \
            ++failures;                                                               \
            std::cerr << "  FAIL " << __FILE__ << ":" << __LINE__ << ": " #cond "\n"; \
        }                                                                             \
    } while (0)

bool contains(const std::string& s, const std::string& part) { return s.find(part) != std::string::npos; }

std::string report(const std::string& output, bool russian = false, const fs::path& buildDir = {}) {
    return explain::report(output, {.root = "/project", .buildDir = buildDir, .russian = russian});
}

void ninja() {
    std::cout << "ninja: an error in build.ninja, without and with the line\n";
    const std::string head = "ninja: error: build.ninja:2: bad $-escape (literal $ must be written as $$)\n";
    auto bare = report(head + "\n");
    CHECK(contains(bare, "1 error ") && contains(bare, head) && contains(bare, "→ CMake wrote a build file Ninja can't read"));
    CHECK(contains(report(head + "\n", true), "→ CMake записал файл сборки"));
    auto near = report(head + "  LIBS = $<x>\n         ^ near here\n");
    CHECK(contains(near, "  LIBS = $<x>\n         ^ near here\n  → "));

    std::cout << "ninja: the broken part comes from build.ninja\n";
    fs::path dir = fs::temp_directory_path() / ("reactx_explain_test_" + std::to_string(::getpid()));
    fs::create_directories(dir);
    std::ofstream(dir / "build.ninja") << "rule r\n  LIBS = $$<ok> ${in} a$ b.a $<BUILD_LOCAL_INTERFACE:@std> c.a\n";
    CHECK(contains(report(head + "\n", false, dir), "The place: $<BUILD_LOCAL_INTERFACE:@std>\n"));
    fs::remove(dir / "build.ninja");
    CHECK(!contains(report(head + "\n", false, dir), "The place"));
    fs::remove_all(dir);

    std::cout << "ninja: a missing file; an error without a rule is shown as it is\n";
    auto missing = report("ninja: error: '../src/logo.cpp', needed by 'app.o', missing and no known rule to make it\n");
    CHECK(contains(missing, "ninja: error: '../src/logo.cpp'") && contains(missing, "→ The build needs the file ../src/logo.cpp"));
    CHECK(contains(report("ninja: error: unknown target 'x'\n"), "\n  ninja: error: unknown target 'x'\n"));

    std::cout << "ninja: a failed command alone is left to the output's tail\n";
    CHECK(report("FAILED: [code=3] a\nsh -c x\nwhy\nninja: build stopped: subcommand failed.\n").empty());
    CHECK(report("oops\nninja: error: rebuilding 'build.ninja': subcommand failed\n").empty());
}

void cmake() {
    std::cout << "cmake: Ninja run by CMake: its error, not \"Running\"\n";
    auto run = report(
        "-- Configuring done (0.0s)\nCMake Error:\n  Running\n\n   '/usr/bin/ninja' '-C' '/project/build/native' '-t' 'restat'\n\n"
        "  failed with:\n\n   ninja: error: build.ninja:196: bad $-escape (literal $ must be written as $$)\n\n\n\n\n\n"
        "-- Generating done (0.0s)\nCMake Generate step failed.  Build files cannot be regenerated correctly.\n");
    CHECK(contains(run, "1 error ") && contains(run, "\n  ninja: error: build.ninja:196: bad $-escape") && contains(run, "→ "));
    CHECK(!contains(run, "Running") && !contains(run, "Generating"));

    std::cout << "cmake: every paragraph of a message, with the call stack\n";
    auto two = report(
        "CMake Error at CMakeLists.txt:4 (message):\n  One.\n\n\n\n  Two.\nCall Stack (most recent call first):\n"
        "  CMakeLists.txt:6 (f)\n\n\n-- Configuring incomplete, errors occurred!\n");
    CHECK(contains(two, "(message):\n  One.\n\n  Two.\nCall Stack (most recent call first):\n  CMakeLists.txt:6 (f)\n"));
    CHECK(!contains(two, "Configuring") && !contains(two, "\n\n\n"));

    std::cout << "cmake: what comes after the message is still read\n";
    auto after = report("CMake Error: bad\n\nninja: error: unknown target 'x'\n");
    CHECK(contains(after, "2 errors") && contains(after, "CMake Error: bad\n") && contains(after, "unknown target 'x'"));
}

}  // namespace

int main() {
    ninja();
    cmake();
    std::cout << (failures ? "FAILED: " + std::to_string(failures) : std::string("OK, all tests passed")) << '\n';
    return failures ? 1 : 0;
}
