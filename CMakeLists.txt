cmake_minimum_required(VERSION 3.16)
project(string2binary VERSION 1.0.0 LANGUAGES CXX)

add_executable(string2binary main.cpp)
target_compile_features(string2binary PRIVATE cxx_std_17)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(string2binary PRIVATE
        -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Werror)
endif()
