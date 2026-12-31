cmake_minimum_required(VERSION 3.20)

project(LimitlessPrototype VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(limitless_core
    src/limitless_core.cpp
)
target_include_directories(limitless_core
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

add_executable(limitless
    app/main.cpp
)
target_link_libraries(limitless PRIVATE limitless_core)

include(CTest)
if(BUILD_TESTING)
    add_executable(limitless_core_tests
        tests/core_tests.cpp
    )
    target_link_libraries(limitless_core_tests PRIVATE limitless_core)
    add_test(NAME limitless_core_tests COMMAND limitless_core_tests)
endif()
