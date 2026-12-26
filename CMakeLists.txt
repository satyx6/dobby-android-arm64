cmake_minimum_required(VERSION 3.22.1)
project("cheat")

add_library(cheat SHARED main.cpp)
target_link_libraries(cheat log android dl)
