cmake_minimum_required(VERSION 3.22.1)
project("cheat")

add_library(dobby SHARED IMPORTED)
set_target_properties(dobby PROPERTIES IMPORTED_LOCATION ${CMAKE_SOURCE_DIR}/libdobby.so)

add_library(cheat SHARED main.cpp)
include_directories(${CMAKE_SOURCE_DIR})

target_link_libraries(cheat
        log
        android
        dl
        dobby)
