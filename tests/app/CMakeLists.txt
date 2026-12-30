# An app with a tests/ folder, like the ones from `reactx new`. The test
# reactx_app_configure (../../CMakeLists.txt) configures it and lets Ninja read
# the result; nothing is compiled.
cmake_minimum_required(VERSION 3.24)
project(app LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
add_subdirectory(${REACTX_SOURCE_DIR} reactx)
reactx_add_app(app SOURCES src/main.cpp)
if(NOT TARGET app_tests)
  message(FATAL_ERROR "reactx_add_app made no app_tests from tests/*.cpp")
endif()
