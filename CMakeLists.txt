cmake_minimum_required(VERSION 3.20...3.31)
# The ReactX version — the only place it is written (Semantic Versioning:
# MAJOR.MINOR.PATCH; release tags are vMAJOR.MINOR.PATCH, see CHANGELOG.md).
project(ReactX VERSION 1.9.1 LANGUAGES CXX)

# C++26: GCC 15+ natively (GCC 16+ for the reactx CLI), Emscripten 6+ for the web. We use the parts of
# C++23/C++26 each standard library ships, and nothing it doesn't
# (see README: "Стандарт C++").
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Inside another project (FetchContent / add_subdirectory, e.g. a project made
# by `reactx new`) only the libraries are built.
if(NOT DEFINED PROJECT_IS_TOP_LEVEL)  # CMake < 3.21
  string(COMPARE EQUAL "${CMAKE_SOURCE_DIR}" "${PROJECT_SOURCE_DIR}" PROJECT_IS_TOP_LEVEL)
endif()
option(REACTX_BUILD_EXAMPLES "Build the ReactX examples and the website" ${PROJECT_IS_TOP_LEVEL})
option(REACTX_BUILD_TESTS "Build the ReactX tests" ${PROJECT_IS_TOP_LEVEL})
option(REACTX_BUILD_TOOLS "Build reactx_serve, api_server and the reactx CLI" ${PROJECT_IS_TOP_LEVEL})
set(REACTX_DIR ${PROJECT_SOURCE_DIR} CACHE INTERNAL "ReactX source directory")

# Checks inside the standard library: v[i] / s[i] / front() on an empty
# container stop the program instead of corrupting memory. Cheap ("fast"
# mode in libc++), so on by default; applies to programs linking ReactX too.
option(REACTX_HARDENING "Bounds checks in the C++ standard library" ON)

# Faster builds. ccache, when it is installed, keeps compiled files: building
# the same code again (a clean build directory, a new project, CI with a saved
# cache) takes seconds. Apps made with reactx_add_app use it too.
option(REACTX_CCACHE "Compile through ccache when it is installed" ON)
if(REACTX_CCACHE AND NOT CMAKE_CXX_COMPILER_LAUNCHER)
  find_program(REACTX_CCACHE_PROGRAM ccache)
  if(REACTX_CCACHE_PROGRAM)
    # By default ccache keys a compile on absolute paths and on the build
    # folder, so two projects (or two checkouts) never share a cached file:
    # every `reactx new` compiled ReactX and Yoga from scratch. base_dir makes
    # paths under the top-level project relative (its _deps/ included) and
    # hash_dir=false leaves the build folder out: the same code hits the cache
    # wherever it is (ReactX: 10 -> 4 s in a second copy). KEY=VALUE arguments
    # need ccache 4.8+; CCACHE_BASEDIR / CCACHE_NOHASHDIR set by hand win.
    set(launcher ${REACTX_CCACHE_PROGRAM})
    execute_process(COMMAND ${REACTX_CCACHE_PROGRAM} --version OUTPUT_VARIABLE ccache_version ERROR_QUIET)
    string(REGEX MATCH "version ([0-9]+\\.[0-9]+)" ccache_version "${ccache_version}")
    if(CMAKE_MATCH_1 VERSION_GREATER_EQUAL 4.8 AND NOT DEFINED ENV{CCACHE_BASEDIR})
      list(APPEND launcher base_dir=${CMAKE_SOURCE_DIR})
      if(NOT DEFINED ENV{CCACHE_NOHASHDIR} AND NOT DEFINED ENV{CCACHE_HASHDIR})
        list(APPEND launcher hash_dir=false)
      endif()
    endif()
    # Global: reactx_add_app uses it for the app's own targets.
    set(REACTX_CCACHE_LAUNCHER "${launcher}" CACHE INTERNAL "ccache and its options")
    set(CMAKE_CXX_COMPILER_LAUNCHER ${launcher})
    set(CMAKE_C_COMPILER_LAUNCHER ${launcher})
  endif()
endif()
# Downloads shared by every project on this computer: Yoga's tarball here, and
# a ReactX release in a project made by `reactx new` (its CMakeLists.txt sets
# this variable before ReactX is fetched). $REACTX_CACHE_DIR, else
# $XDG_CACHE_HOME/reactx, ~/.cache/reactx or %LOCALAPPDATA%/reactx;
# -DREACTX_CACHE_DIR= (empty) turns it off.
if(NOT DEFINED REACTX_CACHE_DIR)
  set(cache_dir)
  if(DEFINED ENV{REACTX_CACHE_DIR})
    set(cache_dir "$ENV{REACTX_CACHE_DIR}")
  elseif(DEFINED ENV{XDG_CACHE_HOME})
    set(cache_dir "$ENV{XDG_CACHE_HOME}/reactx")
  elseif(DEFINED ENV{HOME})
    set(cache_dir "$ENV{HOME}/.cache/reactx")
  elseif(DEFINED ENV{LOCALAPPDATA})
    set(cache_dir "$ENV{LOCALAPPDATA}/reactx")
  endif()
  file(TO_CMAKE_PATH "${cache_dir}" cache_dir)
  set(REACTX_CACHE_DIR "${cache_dir}" CACHE PATH "Downloads shared by all ReactX projects (empty: off)")
endif()
# ccache can't cache a compile that is scanned for C++ modules, and only code
# that writes `import reactx;` needs the scan (the examples, the module test;
# the module itself is always scanned): the rest of ReactX goes without it.
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

# reactx/version.hpp (REACTX_VERSION, rx::version()) for the CLI and for apps.
configure_file(${PROJECT_SOURCE_DIR}/cmake/version.hpp.in ${PROJECT_BINARY_DIR}/generated/reactx/version.hpp @ONLY)

# The module (`import reactx;`) needs CMake 3.28+, the Ninja or Visual Studio
# generator (not Makefiles) and GCC 15+ / Clang 17+ / MSVC 17.4+.
# Otherwise the library still works through the headers.
set(REACTX_MODULES_DEFAULT OFF)
if(CMAKE_VERSION VERSION_GREATER_EQUAL 3.28 AND
   CMAKE_GENERATOR MATCHES "Ninja|Visual Studio" AND
   ((CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 14) OR
    (CMAKE_CXX_COMPILER_ID STREQUAL "Clang" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 17) OR
    (CMAKE_CXX_COMPILER_ID STREQUAL "MSVC" AND CMAKE_CXX_COMPILER_VERSION VERSION_GREATER_EQUAL 19.34)))
  set(REACTX_MODULES_DEFAULT ON)
endif()
# Web build: headers for now (the module also exports the terminal API).
if(EMSCRIPTEN)
  set(REACTX_MODULES_DEFAULT OFF)
endif()
# GCC (checked with 15.2) fails compiling modules with -fsanitize=undefined
# (internal compiler error) and -fsanitize=thread (TU-local entity errors).
if(CMAKE_CXX_COMPILER_ID STREQUAL "GNU" AND CMAKE_CXX_FLAGS MATCHES "sanitize=[a-z,]*(undefined|thread)")
  set(REACTX_MODULES_DEFAULT OFF)
endif()
option(REACTX_MODULES "Build the reactx C++20 module (import reactx;)" ${REACTX_MODULES_DEFAULT})

# ---- Standard library settings shared by every ReactX library ----
# Hardening (above) and C++23 <stacktrace>: a failed REACTX_PRE prints the
# call stack. GCC keeps std::stacktrace in libstdc++exp; without it (or with
# a library that lacks <stacktrace>) the check just prints file and line.
add_library(reactx_std INTERFACE)
if(REACTX_HARDENING)  # libstdc++ (GCC) and libc++ (Clang)
  target_compile_definitions(reactx_std INTERFACE _GLIBCXX_ASSERTIONS _LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST)
endif()
# Native builds need std::flat_map (C++23; GCC 15 is the first GCC with it) and
# std::text_encoding (GCC 14+). Newer parts (std::inplace_vector, constexpr
# std::flat_map) are used where the library has them, under their __cpp_lib_*
# macros. The web build (Emscripten libc++) has its own check: the sources.
include(CheckCXXSourceCompiles)
include(CheckCXXCompilerFlag)
if(NOT EMSCRIPTEN)
  check_cxx_source_compiles("#include <flat_map>\n#include <text_encoding>\n#include <string>\nint main() { std::flat_map<std::string, int> m; m[\"a\"] = 1; return static_cast<int>(m.size()) - 1; }"
                            REACTX_HAS_STD_LIBRARY)
  if(NOT REACTX_HAS_STD_LIBRARY)
    message(FATAL_ERROR "ReactX needs the standard library of GCC 15 or newer "
                        "(std::flat_map, std::text_encoding). "
                        "Configure with -DCMAKE_CXX_COMPILER=g++-15 (or g++-16).")
  endif()
endif()
# C++26 contracts (GCC 16): REACTX_PRE becomes contract_assert. PUBLIC, so an
# app and ReactX agree on it.
# GCC 15 accepts -fcontracts too, but for the older experimental design without
# contract_assert: checked with real code.
set(CMAKE_REQUIRED_FLAGS -fcontracts)
check_cxx_source_compiles("int main() { contract_assert(true); }" REACTX_HAS_FCONTRACTS)
unset(CMAKE_REQUIRED_FLAGS)
if(REACTX_HAS_FCONTRACTS)
  target_compile_options(reactx_std INTERFACE -fcontracts)
  message(STATUS "ReactX: C++26 contracts (-fcontracts)")
endif()
# C++26 reflection (<meta>, GCC 16): rx::json::to / from for plain structs.
# Opt-in per target — link reactx::reflection — because GCC 16 (checked with
# 16.0.1 20260322) can't read the reactx module back with -freflection on.
# Checked with real code: clang accepts -freflection with only a warning.
add_library(reactx_reflection INTERFACE)
add_library(reactx::reflection ALIAS reactx_reflection)
set(CMAKE_REQUIRED_FLAGS -freflection)
check_cxx_source_compiles("#include <meta>\nint main() { return std::meta::is_type(^^int) ? 0 : 1; }" REACTX_HAS_REFLECTION)
unset(CMAKE_REQUIRED_FLAGS)
if(REACTX_HAS_REFLECTION)
  target_compile_options(reactx_reflection INTERFACE -freflection)
  message(STATUS "ReactX: C++26 reflection available (link reactx::reflection)")
endif()
# JavaScript from C++ in the browser (reactx/js.hpp: rx::domElement, emscripten::val).
# Opt-in per target — link reactx::js — so apps without it don't carry embind.
add_library(reactx_js INTERFACE)
add_library(reactx::js ALIAS reactx_js)
if(EMSCRIPTEN)
  target_link_options(reactx_js INTERFACE -lembind)
endif()
option(REACTX_STACKTRACE "Print the call stack when a precondition fails (C++23 <stacktrace>)" ON)
if(REACTX_STACKTRACE)
  set(_rx_stacktrace_test "#include <stacktrace>\n#include <print>\nint main() { std::println(\"{}\", std::stacktrace::current()); }")
  check_cxx_source_compiles("${_rx_stacktrace_test}" REACTX_STACKTRACE_BUILTIN)
  if(NOT REACTX_STACKTRACE_BUILTIN)
    set(CMAKE_REQUIRED_LIBRARIES stdc++exp)
    check_cxx_source_compiles("${_rx_stacktrace_test}" REACTX_STACKTRACE_STDCXXEXP)
    unset(CMAKE_REQUIRED_LIBRARIES)
  endif()
  if(REACTX_STACKTRACE_BUILTIN OR REACTX_STACKTRACE_STDCXXEXP)
    target_compile_definitions(reactx_std INTERFACE REACTX_HAS_STACKTRACE)
    if(REACTX_STACKTRACE_STDCXXEXP)
      target_link_libraries(reactx_std INTERFACE stdc++exp)
    endif()
    message(STATUS "ReactX: std::stacktrace on precondition failures")
  endif()
endif()
# The terminal asks std::text_encoding whether the environment is UTF-8. Some
# GCC 15 builds keep text_encoding::environment() out of the shared libstdc++
# (only in libstdc++.a): there terminal.cpp asks POSIX nl_langinfo instead.
if(NOT EMSCRIPTEN)
  set(_rx_encoding_test "#include <text_encoding>\nint main() { return std::text_encoding::environment_is<std::text_encoding::id::UTF8>() ? 0 : 1; }")
  check_cxx_source_compiles("${_rx_encoding_test}" REACTX_TEXT_ENCODING_ENVIRONMENT)
  if(REACTX_TEXT_ENCODING_ENVIRONMENT)
    set_source_files_properties(src/terminal.cpp PROPERTIES COMPILE_DEFINITIONS REACTX_TEXT_ENCODING_ENVIRONMENT)
  endif()
endif()

# ---- libraries that come with ReactX (library/): reactx::charts, reactx::i18n ----
# In an app's build they are compiled only when the app links them. Both the
# web and the native build have them (the targets they link are defined below).
if(PROJECT_IS_TOP_LEVEL)
  add_subdirectory(library)
else()
  add_subdirectory(library EXCLUDE_FROM_ALL)
endif()

if(EMSCRIPTEN)
  # ---- Web build (emcmake cmake ...): core + DOM backend ----
  add_library(reactx
    src/element.cpp
    src/hooks.cpp
    src/utility_hooks.cpp
    src/reconciler.cpp
    src/root.cpp
    src/text_renderer.cpp
    src/html.cpp
    src/json.cpp
    src/router.cpp
    src/fetch.cpp
    src/websocket.cpp
    src/dom.cpp
    src/ui_web.cpp
    src/ui_helpers.cpp
  )
  target_include_directories(reactx PUBLIC include ${PROJECT_BINARY_DIR}/generated)
  target_compile_options(reactx PRIVATE -Wall -Wextra -Wpedantic)
  # Native WebAssembly exceptions (all current browsers and Node support them);
  # PUBLIC, so every program that links reactx uses the same model.
  target_compile_options(reactx PUBLIC -fwasm-exceptions)
  target_link_libraries(reactx PUBLIC reactx_std)
  target_link_options(reactx PUBLIC -fwasm-exceptions)
  add_library(reactx::reactx ALIAS reactx)
  # Prerendering ("web": {"prerender": [...]} in reactx.json): only the Node
  # build of an app links it, so apps don't carry renderToString for it.
  add_library(reactx_prerender OBJECT src/prerender.cpp)
  target_link_libraries(reactx_prerender PUBLIC reactx)
  target_compile_options(reactx_prerender PRIVATE -Wall -Wextra -Wpedantic)
  add_library(reactx::prerender ALIAS reactx_prerender)
  include(${PROJECT_SOURCE_DIR}/cmake/ReactXApp.cmake)
  # Functions and helpers the page's JavaScript calls (see src/dom.cpp).
  target_link_options(reactx INTERFACE
    "SHELL:-sEXPORTED_FUNCTIONS=_main,_rx_dom_event"
    "SHELL:-sEXPORTED_RUNTIME_METHODS=ccall"
    "SHELL:-sDEFAULT_LIBRARY_FUNCS_TO_INCLUDE=$stringToNewUTF8"
    "SHELL:-sALLOW_MEMORY_GROWTH=1")
  # Release builds for the browser optimize for size: the .wasm is downloaded
  # and compiled before the page shows anything, and -Oz makes it ~25% smaller
  # than -O3 at no visible cost for UI code. PUBLIC: the app's own code too.
  option(REACTX_WEB_OPTIMIZE_SIZE "Release web builds use -Oz instead of -O3" ON)
  if(REACTX_WEB_OPTIMIZE_SIZE)
    target_compile_options(reactx PUBLIC $<$<CONFIG:Release>:-Oz>)
    target_link_options(reactx PUBLIC $<$<CONFIG:Release>:-Oz>)
  endif()
  # Link-time optimization: ~5% smaller .wasm (gzip), but every link optimizes
  # the whole program again (a rebuild in `reactx dev` takes ~2 s longer), so it
  # is off by default; the website turns it on (the pages preset).
  option(REACTX_WEB_LTO "Release web builds use link-time optimization (smaller .wasm, slower links)" OFF)
  if(REACTX_WEB_LTO)
    target_compile_options(reactx PUBLIC $<$<CONFIG:Release>:-flto>)
    target_link_options(reactx PUBLIC $<$<CONFIG:Release>:-flto>)
  endif()
  message(STATUS "ReactX: web build (Emscripten) - DOM backend")
  if(NOT REACTX_BUILD_EXAMPLES AND NOT REACTX_BUILD_TESTS)
    return()
  endif()

  if(REACTX_BUILD_EXAMPLES)
  function(reactx_web_example name)
    add_executable(${name} examples/${name}.cpp)
    target_link_libraries(${name} PRIVATE reactx)
    set_target_properties(${name} PROPERTIES SUFFIX ".html")
    target_link_options(${name} PRIVATE "SHELL:--shell-file ${PROJECT_SOURCE_DIR}/web/shell.html")
    set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/web/shell.html)
  endfunction()
  reactx_web_example(web_counter)
  reactx_web_example(web_todo)
  reactx_web_example(web_ui_demo)
  # Chart.js from a CDN, loaded before the app: the shell plus one <script>.
  file(READ ${PROJECT_SOURCE_DIR}/web/shell.html _rx_shell)
  string(REPLACE "{{{ SCRIPT }}}"
         "<script src=\"https://cdn.jsdelivr.net/npm/chart.js@4.4.1/dist/chart.umd.min.js\"></script>\n  {{{ SCRIPT }}}"
         _rx_shell "${_rx_shell}")
  file(WRITE ${PROJECT_BINARY_DIR}/chart_shell.html "${_rx_shell}")
  # The kanban board: the same source as the terminal example `kanban`.
  # The libraries in library/, live (linked from the site's /demos): a page of
  # its own, so the site's .wasm doesn't carry them.
  add_executable(web_libraries examples/web_libraries.cpp)
  target_link_libraries(web_libraries PRIVATE reactx reactx_calendar reactx_charts reactx_dnd reactx_forms reactx_grid reactx_i18n reactx_icons
                        reactx_markdown reactx_motion reactx_query)
  set_target_properties(web_libraries PROPERTIES SUFFIX ".html")
  target_link_options(web_libraries PRIVATE "SHELL:--shell-file ${PROJECT_SOURCE_DIR}/web/shell.html")
  add_executable(web_kanban examples/kanban.cpp)
  target_link_libraries(web_kanban PRIVATE reactx)
  set_target_properties(web_kanban PROPERTIES SUFFIX ".html")
  target_link_options(web_kanban PRIVATE "SHELL:--shell-file ${PROJECT_SOURCE_DIR}/web/shell.html")
  add_executable(web_chart examples/web_chart.cpp)
  target_link_libraries(web_chart PRIVATE reactx reactx::js)
  set_target_properties(web_chart PROPERTIES SUFFIX ".html")
  target_link_options(web_chart PRIVATE "SHELL:--shell-file ${PROJECT_BINARY_DIR}/chart_shell.html")

  # web_app uses web/app_shell.html, the website web/site_shell.html; @REACTX_WEB_BASE@ becomes
  # <base href>: "/" for web_app, REACTX_WEB_BASE for the website.
  set(REACTX_WEB_BASE "/" CACHE STRING "Base path of the website (<base href>), e.g. /ReactX/ on GitHub Pages")
  set(REACTX_SITE_BASE ${REACTX_WEB_BASE})
  set(REACTX_WEB_BASE "/")
  configure_file(${PROJECT_SOURCE_DIR}/web/app_shell.html ${PROJECT_BINARY_DIR}/app_shell_root.html @ONLY)
  set(REACTX_WEB_BASE ${REACTX_SITE_BASE})
  # The website has its own shell: fonts, light/dark theme, its stylesheet.
  configure_file(${PROJECT_SOURCE_DIR}/web/site_shell.html ${PROJECT_BINARY_DIR}/site_shell.html @ONLY)

  function(reactx_web_page target source outdir shell)
    add_executable(${target} ${source})
    target_link_libraries(${target} PRIVATE reactx)
    set_target_properties(${target} PROPERTIES OUTPUT_NAME index SUFFIX ".html"
                                               RUNTIME_OUTPUT_DIRECTORY ${PROJECT_BINARY_DIR}/${outdir})
    target_link_options(${target} PRIVATE "SHELL:--shell-file ${shell}")
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${shell})
  endfunction()

  # Full-stack todo example: build/web/app/index.html, served with its REST API
  # by api_server (native build).
  reactx_web_page(web_app examples/web_app.cpp app ${PROJECT_BINARY_DIR}/app_shell_root.html)

  # The ReactX website (docs + demos). build/<preset>/site is everything for a
  # static host: the site is the start page and also 404.html, so direct links
  # like /ReactX/docs/hooks open it (GitHub Pages has no other fallback).
  reactx_web_page(website examples/site.cpp site_app ${PROJECT_BINARY_DIR}/site_shell.html)
  # The site's language lives in reactx::i18n.
  target_link_libraries(website PRIVATE reactx_i18n)
  # The same site under Node: puts the HTML of the home page and of every docs
  # page (renderToString) into site/index.html, site/docs/index.html and
  # site/docs/<page>.html, so they show before index.wasm arrives. 404.html,
  # which opens every other path, keeps the loading text.
  add_executable(site_prerender examples/site.cpp)
  target_link_libraries(site_prerender PRIVATE reactx reactx_i18n)
  target_compile_definitions(site_prerender PRIVATE REACTX_SITE_PRERENDER)
  target_link_options(site_prerender PRIVATE "SHELL:-sENVIRONMENT=node" "SHELL:-sNODERAWFS=1")
  add_custom_target(site ALL
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${PROJECT_BINARY_DIR}/site
    COMMAND ${CMAKE_COMMAND} -E make_directory ${PROJECT_BINARY_DIR}/site
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_BINARY_DIR}/site_app/index.js
            ${PROJECT_BINARY_DIR}/site_app/index.wasm ${PROJECT_BINARY_DIR}/site/
    COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:site_prerender>
            ${PROJECT_BINARY_DIR}/site_app/index.html ${PROJECT_BINARY_DIR}/site/index.html
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_BINARY_DIR}/site_app/index.html ${PROJECT_BINARY_DIR}/site/404.html
    COMMAND ${CMAKE_COMMAND} -E copy
            ${PROJECT_BINARY_DIR}/web_counter.html ${PROJECT_BINARY_DIR}/web_counter.js ${PROJECT_BINARY_DIR}/web_counter.wasm
            ${PROJECT_BINARY_DIR}/web_ui_demo.html ${PROJECT_BINARY_DIR}/web_ui_demo.js ${PROJECT_BINARY_DIR}/web_ui_demo.wasm
            ${PROJECT_BINARY_DIR}/web_chart.html ${PROJECT_BINARY_DIR}/web_chart.js ${PROJECT_BINARY_DIR}/web_chart.wasm
            ${PROJECT_BINARY_DIR}/web_kanban.html ${PROJECT_BINARY_DIR}/web_kanban.js ${PROJECT_BINARY_DIR}/web_kanban.wasm
            ${PROJECT_BINARY_DIR}/web_libraries.html ${PROJECT_BINARY_DIR}/web_libraries.js ${PROJECT_BINARY_DIR}/web_libraries.wasm
            ${PROJECT_BINARY_DIR}/site/
    # The API summary for AI assistants: https://sargisis.github.io/ReactX/llms.txt
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/llms.txt ${PROJECT_BINARY_DIR}/site/
    # The installer: curl -fsSL https://sargisis.github.io/ReactX/install.sh | sh
    COMMAND ${CMAKE_COMMAND} -E copy ${PROJECT_SOURCE_DIR}/install.sh ${PROJECT_BINARY_DIR}/site/
    COMMAND ${CMAKE_COMMAND} -E touch ${PROJECT_BINARY_DIR}/site/.nojekyll
    DEPENDS website site_prerender web_counter web_ui_demo web_chart web_kanban web_libraries ${PROJECT_SOURCE_DIR}/llms.txt ${PROJECT_SOURCE_DIR}/install.sh
    COMMENT "Assembling the website in ${PROJECT_BINARY_DIR}/site")
  # Start page with links to the demos (http://localhost:8090/).
  configure_file(${PROJECT_SOURCE_DIR}/web/index.html ${PROJECT_BINARY_DIR}/index.html COPYONLY)
  endif()  # REACTX_BUILD_EXAMPLES

  if(REACTX_BUILD_TESTS)
  # Tests run under Node with a tiny fake DOM (tests/web/fake_dom.js).
  enable_testing()
  # rx::parseNumber on libc++ (from_chars differs from libstdc++'s).
  add_executable(reactx_parse_tests tests/test_parse.cpp)
  target_link_libraries(reactx_parse_tests PRIVATE reactx)
  target_link_options(reactx_parse_tests PRIVATE "SHELL:-sENVIRONMENT=node")
  add_test(NAME reactx_parse_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_parse_tests>)

  add_executable(reactx_dom_tests tests/test_dom.cpp)
  target_link_libraries(reactx_dom_tests PRIVATE reactx reactx::js)
  target_link_options(reactx_dom_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_dom_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_dom_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_dom_tests>)

  add_executable(reactx_dom_events_tests tests/test_dom_events.cpp)
  target_link_libraries(reactx_dom_events_tests PRIVATE reactx)
  target_link_options(reactx_dom_events_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_dom_events_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_dom_events_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_dom_events_tests>)

  add_executable(reactx_web_app_tests tests/test_web_app.cpp)
  target_link_libraries(reactx_web_app_tests PRIVATE reactx)
  target_link_options(reactx_web_app_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_web_app_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_web_app_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_web_app_tests>)

  add_executable(reactx_web_base_tests tests/test_web_base.cpp)
  target_link_libraries(reactx_web_base_tests PRIVATE reactx)
  target_link_options(reactx_web_base_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_web_base_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_web_base_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_web_base_tests>)

  add_executable(reactx_ui_web_tests tests/test_ui_web.cpp)
  target_link_libraries(reactx_ui_web_tests PRIVATE reactx)
  target_link_options(reactx_ui_web_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_ui_web_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_ui_web_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_ui_web_tests>)

  add_executable(reactx_charts_web_tests tests/test_charts_web.cpp)
  target_link_libraries(reactx_charts_web_tests PRIVATE reactx::charts)
  target_link_options(reactx_charts_web_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_charts_web_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_charts_web_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_charts_web_tests>)

  add_executable(reactx_charts_width_web_tests tests/test_charts_width_web.cpp)
  target_link_libraries(reactx_charts_width_web_tests PRIVATE reactx::charts)
  target_link_options(reactx_charts_width_web_tests PRIVATE
    "SHELL:--pre-js ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js" "SHELL:-sENVIRONMENT=node")
  set_property(TARGET reactx_charts_width_web_tests APPEND PROPERTY LINK_DEPENDS ${PROJECT_SOURCE_DIR}/tests/web/fake_dom.js)
  add_test(NAME reactx_charts_width_web_tests COMMAND ${CMAKE_CROSSCOMPILING_EMULATOR} $<TARGET_FILE:reactx_charts_width_web_tests>)
  endif()  # REACTX_BUILD_TESTS
  return()
endif()

# ---- Yoga (Flexbox layout for the terminal backend) ----
# Uses an installed Yoga if CMake can find it, otherwise downloads v3.2.1.
# Offline: -DFETCHCONTENT_SOURCE_DIR_YOGA=/path/to/yoga
find_package(yoga CONFIG QUIET)
if(TARGET yoga::yogacore)
  set(REACTX_YOGA_TARGET yoga::yogacore)
  message(STATUS "ReactX: using installed Yoga")
else()
  include(FetchContent)
  set(yoga_url https://github.com/facebook/yoga/archive/refs/tags/v3.2.1.tar.gz)
  set(yoga_sha256 86b399ac31fd820d8ffa823c3fae31bb690b6fc45301b2a8a966c09b5a088b55)
  # The tarball is downloaded once per computer (REACTX_CACHE_DIR above), so
  # new projects need no network. Downloaded here, not with FetchContent's
  # DOWNLOAD_DIR: CMake 3.30+ (policy CMP0168) ignores that. A file appears in
  # the cache only whole and with the right hash; FetchContent checks it again.
  if(REACTX_CACHE_DIR)
    set(yoga_file ${REACTX_CACHE_DIR}/downloads/yoga-v3.2.1.tar.gz)
    if(NOT EXISTS ${yoga_file})
      string(RANDOM LENGTH 8 yoga_tmp)
      set(yoga_tmp ${yoga_file}.tmp-${yoga_tmp})
      file(DOWNLOAD ${yoga_url} ${yoga_tmp} STATUS yoga_status)
      list(GET yoga_status 0 yoga_failed)
      if(NOT yoga_failed)
        file(SHA256 ${yoga_tmp} yoga_got)
        if(yoga_got STREQUAL yoga_sha256)
          file(RENAME ${yoga_tmp} ${yoga_file} RESULT yoga_failed)  # another project may be first
        endif()
      endif()
      file(REMOVE ${yoga_tmp})
    endif()
    if(EXISTS ${yoga_file})
      set(yoga_url ${yoga_file})
    endif()
  endif()
  FetchContent_Declare(yoga
    URL ${yoga_url}
    URL_HASH SHA256=${yoga_sha256}
    SOURCE_SUBDIR yoga  # only the library, not Yoga's own tests
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
  )
  FetchContent_MakeAvailable(yoga)
  set(REACTX_YOGA_TARGET yogacore)
  message(STATUS "ReactX: using Yoga v3.2.1 (FetchContent)")
endif()

add_library(reactx
  src/element.cpp
  src/hooks.cpp
  src/utility_hooks.cpp
  src/reconciler.cpp
  src/root.cpp
  src/text_renderer.cpp
  src/html.cpp
  src/json.cpp
  src/router.cpp
  src/fetch.cpp
  src/websocket.cpp
  src/terminal_renderer.cpp
  src/terminal.cpp
  src/ui_terminal.cpp
  src/ui_helpers.cpp
)
target_include_directories(reactx PUBLIC include ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(reactx PUBLIC reactx_std PRIVATE ${REACTX_YOGA_TARGET} reactx_net)  # reactx_net: fetch() over HTTP
add_library(reactx::reactx ALIAS reactx)
# Tests of an app (reactx/testing.hpp, `reactx test`): Screen, RX_TEST and a
# main() that the linker takes only when the tests have none.
add_library(reactx_testing STATIC src/testing.cpp src/testing_main.cpp)
target_link_libraries(reactx_testing PUBLIC reactx)
add_library(reactx::testing ALIAS reactx_testing)
include(${PROJECT_SOURCE_DIR}/cmake/ReactXApp.cmake)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(reactx PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(reactx_testing PRIVATE -Wall -Wextra -Wpedantic)
endif()

if(REACTX_MODULES)
  target_sources(reactx PUBLIC FILE_SET CXX_MODULES FILES modules/reactx.cppm)
  target_compile_features(reactx PUBLIC cxx_std_20)
  message(STATUS "ReactX: module enabled (import reactx;)")
else()
  message(STATUS "ReactX: module disabled, using headers (needs CMake 3.28+, -G Ninja, GCC 15+)")
endif()

# ---- HTTP server (development server for the web build, API routes) ----
find_package(Threads REQUIRED)
add_library(reactx_net src/http.cpp)
target_include_directories(reactx_net PUBLIC include ${PROJECT_BINARY_DIR}/generated)
target_link_libraries(reactx_net PUBLIC reactx_std Threads::Threads)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(reactx_net PRIVATE -Wall -Wextra -Wpedantic)
endif()
add_library(reactx::net ALIAS reactx_net)

if(REACTX_BUILD_TOOLS)
  add_executable(reactx_serve tools/serve.cpp)
  target_link_libraries(reactx_serve PRIVATE reactx_net)

  # The CLI: reactx new / dev / build / add (tools/reactx.cpp). It reads
  # reactx.json with C++26 reflection, so it needs GCC 16+; with an older
  # compiler (or Clang) everything else is built and the CLI is left out.
  if(REACTX_HAS_REFLECTION)
    add_executable(reactx_cli tools/reactx.cpp tools/explain.cpp)
    target_link_libraries(reactx_cli PRIVATE reactx reactx_net reactx_reflection)  # reactx.json via json::from
    set_target_properties(reactx_cli PROPERTIES OUTPUT_NAME reactx)
    # Native projects are built with the compiler of the CLI unless CXX is set.
    target_compile_definitions(reactx_cli PRIVATE REACTX_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
                                                  REACTX_CXX_COMPILER="${CMAKE_CXX_COMPILER}")
    install(TARGETS reactx_cli RUNTIME DESTINATION bin)
  else()
    message(STATUS "ReactX: the reactx CLI is left out (it needs C++26 reflection: GCC 16+)")
  endif()

  # Site + REST API in one process (examples/web_app.cpp is its front end).
  add_executable(api_server examples/api_server.cpp)
  target_link_libraries(api_server PRIVATE reactx reactx_net)

  # cmake --install <build> --prefix ~/.local  ->  ~/.local/bin/reactx
  install(TARGETS reactx_serve RUNTIME DESTINATION bin)
endif()

# GCC's static analyzer (-fanalyzer) on the code that reads untrusted input:
# HTTP requests and replies, JSON, URLs, reactx.json. Findings are errors;
# CI builds with -DREACTX_ANALYZER=ON. Not on the UI code: GCC 16's C++
# support there reports static initializers of inline variables (ui.hpp)
# as leaks and uninitialized reads.
option(REACTX_ANALYZER "Run gcc -fanalyzer on the input parsers and tools, findings are errors" OFF)
if(REACTX_ANALYZER)
  set_source_files_properties(src/http.cpp src/json.cpp src/router.cpp src/fetch.cpp tools/reactx.cpp tools/serve.cpp
    TARGET_DIRECTORY reactx reactx_net
    PROPERTIES COMPILE_OPTIONS "-fanalyzer;-Werror")
endif()

if(NOT REACTX_BUILD_EXAMPLES AND NOT REACTX_BUILD_TESTS)
  return()
endif()

function(reactx_example name)
  add_executable(${name} examples/${name}.cpp)
  target_link_libraries(${name} PRIVATE reactx)
  if(REACTX_MODULES)
    target_compile_definitions(${name} PRIVATE REACTX_USE_MODULES)
    set_target_properties(${name} PROPERTIES CXX_SCAN_FOR_MODULES ON)
  endif()
endfunction()
if(REACTX_BUILD_EXAMPLES)
  reactx_example(counter)
  reactx_example(todo)
  reactx_example(todo_tui)
  reactx_example(ui_demo)
  reactx_example(kanban)
endif()

if(NOT REACTX_BUILD_TESTS)
  return()
endif()
enable_testing()
add_executable(reactx_parse_tests tests/test_parse.cpp)
target_link_libraries(reactx_parse_tests PRIVATE reactx_std)
target_include_directories(reactx_parse_tests PRIVATE include)
add_test(NAME reactx_parse_tests COMMAND reactx_parse_tests)

add_executable(reactx_tests tests/test_core.cpp)
target_link_libraries(reactx_tests PRIVATE reactx)
add_test(NAME reactx_tests COMMAND reactx_tests)

# Timings of the core on big lists (not a test): ./build/release/reactx_bench [rows]
add_executable(reactx_bench tests/bench_reconciler.cpp)
target_link_libraries(reactx_bench PRIVATE reactx)

add_executable(reactx_reconciler_tests tests/test_reconciler.cpp)
target_link_libraries(reactx_reconciler_tests PRIVATE reactx)
add_test(NAME reactx_reconciler_tests COMMAND reactx_reconciler_tests)

add_executable(reactx_terminal_tests tests/test_terminal.cpp)
target_link_libraries(reactx_terminal_tests PRIVATE reactx)
add_test(NAME reactx_terminal_tests COMMAND reactx_terminal_tests)

add_executable(reactx_router_tests tests/test_router.cpp)
target_link_libraries(reactx_router_tests PRIVATE reactx)
add_test(NAME reactx_router_tests COMMAND reactx_router_tests)

add_executable(reactx_json_tests tests/test_json.cpp)
target_link_libraries(reactx_json_tests PRIVATE reactx reactx_reflection)
add_test(NAME reactx_json_tests COMMAND reactx_json_tests)

# The CLI's reports of build errors, on outputs of real tools.
add_executable(reactx_explain_tests tests/test_explain.cpp tools/explain.cpp)
target_link_libraries(reactx_explain_tests PRIVATE reactx)
add_test(NAME reactx_explain_tests COMMAND reactx_explain_tests)

add_executable(reactx_todo_api_tests tests/test_todo_api.cpp)
target_link_libraries(reactx_todo_api_tests PRIVATE reactx reactx_net)
add_test(NAME reactx_todo_api_tests COMMAND reactx_todo_api_tests)

# Fuzzing of the input parsers; most useful in the ASan + UBSan build.
add_executable(reactx_fuzz_tests tests/fuzz_parsers.cpp)
target_link_libraries(reactx_fuzz_tests PRIVATE reactx reactx_net)
add_test(NAME reactx_fuzz_tests COMMAND reactx_fuzz_tests 20)
set_tests_properties(reactx_fuzz_tests PROPERTIES LABELS fuzz TIMEOUT 120)

add_executable(reactx_http_tests tests/test_http.cpp)
target_link_libraries(reactx_http_tests PRIVATE reactx_net)
add_test(NAME reactx_http_tests COMMAND reactx_http_tests)

add_executable(reactx_websocket_tests tests/test_websocket.cpp)
target_link_libraries(reactx_websocket_tests PRIVATE reactx reactx_net)
add_test(NAME reactx_websocket_tests COMMAND reactx_websocket_tests)

if(TARGET reactx_cli)
  # The reactx CLI as a real program. The end-to-end run (new -> build -> dev)
  # compiles projects and downloads Yoga: label "slow" (ctest -LE slow skips it).
  add_executable(reactx_cli_tests tests/test_cli.cpp)
  target_link_libraries(reactx_cli_tests PRIVATE reactx reactx_net)  # a backend for the --proxy test
  target_compile_definitions(reactx_cli_tests PRIVATE REACTX_CLI="$<TARGET_FILE:reactx_cli>"
                                                      REACTX_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
                                                      REACTX_TEST_CXX="${CMAKE_CXX_COMPILER}")
  add_dependencies(reactx_cli_tests reactx_cli)
  add_test(NAME reactx_cli_tests COMMAND reactx_cli_tests)
  add_test(NAME reactx_cli_e2e_tests COMMAND reactx_cli_tests --e2e)
  set_tests_properties(reactx_cli_e2e_tests PROPERTIES LABELS slow TIMEOUT 1500)
endif()

if(CMAKE_GENERATOR STREQUAL "Ninja")
  # reactx_add_app with this CMake: Ninja must be able to read the build.ninja of
  # an app with tests/ (CMake 4.5 once broke it: "bad $-escape"). The target
  # "help" makes Ninja load the file and compile nothing.
  add_test(NAME reactx_app_configure COMMAND ${CMAKE_CTEST_COMMAND}
    --build-and-test ${PROJECT_SOURCE_DIR}/tests/app ${CMAKE_CURRENT_BINARY_DIR}/app_configure
    --build-generator Ninja --build-makeprogram ${CMAKE_MAKE_PROGRAM} --build-target help
    --build-options -DREACTX_SOURCE_DIR=${PROJECT_SOURCE_DIR} -DCMAKE_CXX_COMPILER=${CMAKE_CXX_COMPILER}
                    "-DCMAKE_CXX_FLAGS=${CMAKE_CXX_FLAGS}" -DREACTX_MODULES=${REACTX_MODULES}
                    -DREACTX_CACHE_DIR=${REACTX_CACHE_DIR} -DFETCHCONTENT_SOURCE_DIR_YOGA=${yoga_SOURCE_DIR})
endif()

add_executable(reactx_testing_tests tests/test_testing.cpp)
target_link_libraries(reactx_testing_tests PRIVATE reactx_testing)
add_test(NAME reactx_testing_tests COMMAND reactx_testing_tests)

add_executable(reactx_ui_tests tests/test_ui.cpp)
target_link_libraries(reactx_ui_tests PRIVATE reactx)
add_test(NAME reactx_ui_tests COMMAND reactx_ui_tests)

# The public API is frozen in api/reactx.api: changing a public header fails
# this test until the snapshot is updated on purpose (see tests/api_check.cpp).
add_executable(reactx_api_check tests/api_check.cpp)
add_test(NAME reactx_api_check COMMAND reactx_api_check ${PROJECT_SOURCE_DIR})

if(REACTX_MODULES)
  add_executable(reactx_module_tests tests/test_module.cpp)
  target_link_libraries(reactx_module_tests PRIVATE reactx)
  set_target_properties(reactx_module_tests PROPERTIES CXX_SCAN_FOR_MODULES ON)
  add_test(NAME reactx_module_tests COMMAND reactx_module_tests)
endif()
