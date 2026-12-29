cmake_minimum_required(VERSION 3.20)
project(bitcask LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_library(bitcask src/bitcask.cpp src/record.cpp)
target_include_directories(bitcask PUBLIC src)
target_compile_options(bitcask PRIVATE -Wall -Wextra)
