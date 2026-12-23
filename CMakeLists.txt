cmake_minimum_required(VERSION 3.16)
project(kvlog_cpp VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(kvlog STATIC src/kvlog.cpp)
target_include_directories(kvlog PUBLIC include)
if(MSVC)
  target_compile_options(kvlog PRIVATE /W4)
else()
  target_compile_options(kvlog PRIVATE -Wall -Wextra -Wpedantic)
endif()

add_executable(kvlog_cli src/main.cpp)
target_link_libraries(kvlog_cli PRIVATE kvlog)

enable_testing()
add_executable(kvlog_tests tests/test_kvlog.cpp)
target_link_libraries(kvlog_tests PRIVATE kvlog)
add_test(NAME kvlog_unit_tests COMMAND kvlog_tests)
