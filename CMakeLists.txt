cmake_minimum_required(VERSION 3.10)
project(UDP_DNS_G16 C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)
set(CMAKE_C_EXTENSIONS ON)

find_package(Threads REQUIRED)

# ---- tre eseguibili indipendenti ----
add_executable(clientUDP_G16 clientUDP_G16.c)
add_executable(serverudp     serverudp.c)
add_executable(dnsserver     dnsserver.c)

foreach(t clientUDP_G16 serverudp dnsserver)
    if(MSVC)
        target_compile_options(${t} PRIVATE /W3)
    else()
        target_compile_options(${t} PRIVATE -Wall -Wextra)
    endif()

    if(WIN32)
        target_link_libraries(${t} PRIVATE ws2_32)
    endif()
endforeach()

# il server usa i thread (pthread su Linux/macOS, API Windows su Windows)
target_link_libraries(serverudp PRIVATE Threads::Threads)

# copia il file dei record DNS accanto agli eseguibili
configure_file(${CMAKE_CURRENT_SOURCE_DIR}/dns_records.txt
        ${CMAKE_CURRENT_BINARY_DIR}/dns_records.txt COPYONLY)