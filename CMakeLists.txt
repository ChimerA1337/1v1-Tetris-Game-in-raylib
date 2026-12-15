cmake_minimum_required(VERSION 3.10)
project(tetorisu C)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_STANDARD_REQUIRED ON)

file(GLOB LIB_SOURCES
    "src/model/*.c"
    "src/view/*.c"
    "src/controller/*.c"
    "src/net/*.c"
    "src/shared/*.c"
)
list(REMOVE_ITEM LIB_SOURCES "${CMAKE_CURRENT_SOURCE_DIR}/src/controller/main.c")

add_library(tetorisu_core STATIC ${LIB_SOURCES})
target_include_directories(tetorisu_core PUBLIC include)

add_executable(tetorisu src/controller/main.c)
target_link_libraries(tetorisu PRIVATE tetorisu_core)

# Raylib
if(RAYLIB_INCLUDE_DIR AND RAYLIB_LIBRARY)
    target_include_directories(tetorisu_core PUBLIC ${RAYLIB_INCLUDE_DIR})
    target_link_libraries(tetorisu_core PUBLIC ${RAYLIB_LIBRARY})
else()
    find_package(raylib QUIET)
    target_link_libraries(tetorisu_core PUBLIC raylib)
endif()

# ENet
if(ENET_INCLUDE_DIR AND ENET_LIBRARY)
    target_include_directories(tetorisu_core PUBLIC ${ENET_INCLUDE_DIR})
    target_link_libraries(tetorisu_core PUBLIC ${ENET_LIBRARY})
else()
    find_library(ENET_LIB NAMES enet PATH_SUFFIXES lib)
    if(ENET_LIB)
        target_link_libraries(tetorisu_core PUBLIC ${ENET_LIB})
    else()
        message(FATAL_ERROR "ENet library not found. Install it via vcpkg: vcpkg install enet:x64-windows")
    endif()
endif()

# libcurl: native HTTP transport for Supabase login/ELO (W-79)
find_library(CURL_LIBRARY NAMES curl)
if(NOT CURL_LIBRARY AND EXISTS /usr/lib/x86_64-linux-gnu/libcurl.so.4)
    set(CURL_LIBRARY /usr/lib/x86_64-linux-gnu/libcurl.so.4)
endif()
find_path(CURL_INCLUDE_DIR NAMES curl/curl.h)
if(CURL_LIBRARY)
    target_compile_definitions(tetorisu_core PUBLIC TETORISU_HAVE_CURL=1)
    target_link_libraries(tetorisu_core PUBLIC ${CURL_LIBRARY})
    if(CURL_INCLUDE_DIR)
        target_include_directories(tetorisu_core PUBLIC ${CURL_INCLUDE_DIR})
    endif()
else()
    message(STATUS "libcurl not found - building without native HTTP transport (online login/ELO disabled at runtime); install libcurl dev package to enable")
endif()

if(UNIX AND NOT APPLE)
    target_link_libraries(tetorisu_core PUBLIC m pthread dl rt X11)
elseif(APPLE)
    target_link_libraries(tetorisu_core PUBLIC m pthread)
    target_link_libraries(tetorisu_core PUBLIC "-framework Cocoa" "-framework OpenGL")
elseif(WIN32)
    # Keep Windows headers from declaring symbols that collide with raylib
    target_compile_definitions(tetorisu_core PUBLIC
        WIN32_LEAN_AND_MEAN   # shrink windows.h
        NOGDI                 # prevent DrawText / Rectangle GDI conflicts
        NOUSER                # prevent CloseWindow / ShowCursor winuser conflicts
        NOMINMAX              # prevent min/max macro conflicts
        _WIN32_WINNT=0x0601   # suppress "please define _WIN32_WINNT" warning
    )

    # Windows-specific libs: winmm (raylib audio/time), ws2_32 (ENet sockets)
    target_link_libraries(tetorisu_core PUBLIC winmm ws2_32)
endif()

# Tests
enable_testing()
file(GLOB TEST_SOURCES "tests/*.c")
add_executable(tetorisu_tests ${TEST_SOURCES})
target_link_libraries(tetorisu_tests PRIVATE tetorisu_core)
add_test(NAME tetorisu_tests COMMAND tetorisu_tests WORKING_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
