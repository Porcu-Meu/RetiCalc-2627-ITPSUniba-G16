cmake_minimum_required(VERSION 3.10)
project(udp_dns_lab C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang|AppleClang")
    add_compile_options(-Wall -Wextra)
endif()

find_package(Threads REQUIRED)

# 1. Client UDP
add_executable(clientUDP_G16 clientUDP_G16.c)

# 2. Server UDP multi-client
add_executable(serverudp serverUDP_G16.c)
target_link_libraries(serverudp PRIVATE Threads::Threads)

# 3. Mini server DNS
add_executable(dnsserver dnsserver.c)

# Librerie di rete su Windows (Winsock2)
if(WIN32)
    target_link_libraries(clientUDP_G16 PRIVATE ws2_32)
    target_link_libraries(serverudp PRIVATE ws2_32)
    target_link_libraries(dnsserver PRIVATE ws2_32)
endif()