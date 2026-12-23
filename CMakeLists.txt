cmake_minimum_required(VERSION 3.20)
project(WinCleanCpp LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(winclean src/main.cpp)
target_compile_definitions(winclean PRIVATE UNICODE _UNICODE WIN32_LEAN_AND_MEAN)
target_link_libraries(winclean PRIVATE shell32)

if(MSVC)
    target_compile_options(winclean PRIVATE /W4 /utf-8)
endif()
