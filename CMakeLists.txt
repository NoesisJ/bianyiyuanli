cmake_minimum_required(VERSION 3.12)
project(snlc LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(snlc src/main.cpp)

if (MSVC)
    target_compile_options(snlc PRIVATE /W4)
else()
    target_compile_options(snlc PRIVATE -Wall -Wextra)
endif()
