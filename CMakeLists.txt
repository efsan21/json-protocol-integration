cmake_minimum_required(VERSION 3.14)
project(JsonProtocolIntegration LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_executable(protocol_server
    src/main.cpp
    src/ProtocolManager.cpp
)

target_include_directories(protocol_server PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/include
)

if(WIN32)
    target_link_libraries(protocol_server PRIVATE ws2_32)
endif()
