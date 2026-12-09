cmake_minimum_required(VERSION 3.16)
project(SocketOOP LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(socket_oop
    src/TcpSocket.cpp
    src/TcpClient.cpp
    src/TcpServer.cpp
)
target_include_directories(socket_oop PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include)

if(WIN32)
    target_link_libraries(socket_oop PUBLIC ws2_32)
endif()

add_executable(tcp_server examples/server_main.cpp)
target_link_libraries(tcp_server PRIVATE socket_oop)

add_executable(tcp_client examples/client_main.cpp)
target_link_libraries(tcp_client PRIVATE socket_oop)
