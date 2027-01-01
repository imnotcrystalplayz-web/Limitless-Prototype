cmake_minimum_required(VERSION 3.20)
project(LPENC VERSION 0.1.0 DESCRIPTION "LP encrypted DP recovery format" LANGUAGES CXX)

find_package(OpenSSL 3.0 REQUIRED COMPONENTS Crypto)

add_library(lpenc src/lpenc.cpp)
target_include_directories(lpenc PUBLIC include)
target_compile_features(lpenc PUBLIC cxx_std_20)
target_link_libraries(lpenc PUBLIC OpenSSL::Crypto)

if(MSVC)
    target_compile_options(lpenc PRIVATE /W4 /permissive-)
else()
    target_compile_options(lpenc PRIVATE -Wall -Wextra -Wpedantic)
endif()

enable_testing()
add_executable(lpenc-tests tests/lpenc_tests.cpp)
target_link_libraries(lpenc-tests PRIVATE lpenc)
add_test(NAME lpenc-tests COMMAND lpenc-tests)
