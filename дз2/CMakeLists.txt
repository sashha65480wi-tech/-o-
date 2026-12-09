cmake_minimum_required(VERSION 3.16)

project(RockPaperScissors LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(server src/server.cpp)
add_executable(client src/client.cpp)

target_include_directories(server PRIVATE include)
target_include_directories(client PRIVATE include)

if(WIN32)
    target_link_libraries(server PRIVATE ws2_32)
    target_link_libraries(client PRIVATE ws2_32)
endif()
