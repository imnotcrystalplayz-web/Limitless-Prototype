cmake_minimum_required(VERSION 3.20)

project(LPL
    VERSION 0.1.0
    DESCRIPTION "Limitless Prototype Language tools"
    LANGUAGES CXX
)

add_executable(lpl-check src/main.cpp)
target_compile_features(lpl-check PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(lpl-check PRIVATE /W4 /permissive-)
else()
    target_compile_options(lpl-check PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME lpl-check-help COMMAND lpl-check --help)
add_test(
    NAME lpl-check-nested-folder
    COMMAND lpl-check "${CMAKE_CURRENT_SOURCE_DIR}/examples/nested-folder.lpl"
)
