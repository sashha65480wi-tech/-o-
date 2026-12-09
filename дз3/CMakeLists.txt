cmake_minimum_required(VERSION 3.16)
project(HttpTextServer LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_executable(HttpTextServer main.cpp)

if(WIN32)
    target_link_libraries(HttpTextServer PRIVATE ws2_32)
endif()

# Копируем демонстрационные файлы в папку рядом с exe.
add_custom_command(TARGET HttpTextServer POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/homework"
            "$<TARGET_FILE_DIR:HttpTextServer>/homework"
)
