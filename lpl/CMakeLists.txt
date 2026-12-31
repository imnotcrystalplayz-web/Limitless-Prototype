cmake_minimum_required(VERSION 3.20)

project(LPL
    VERSION 0.2.0
    DESCRIPTION "Limitless Prototype Language engine"
    LANGUAGES CXX
)

add_executable(lpl-engine src/main.cpp)
target_compile_features(lpl-engine PRIVATE cxx_std_20)

if(MSVC)
    target_compile_options(lpl-engine PRIVATE /W4 /permissive-)
else()
    target_compile_options(lpl-engine PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_test(NAME lpl-engine-help COMMAND lpl-engine --help)
add_test(
    NAME lpl-engine-nested-folder
    COMMAND lpl-engine "${CMAKE_CURRENT_SOURCE_DIR}/examples/nested-folder.lpl"
)
add_test(
    NAME lpl-engine-content-types
    COMMAND lpl-engine "${CMAKE_CURRENT_SOURCE_DIR}/examples/content-types.lpl"
)
