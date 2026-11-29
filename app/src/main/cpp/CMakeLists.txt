cmake_minimum_required(VERSION 3.18.1)
project("main")
add_library(main SHARED re2_native.cpp)
target_link_libraries(main GLESv3 EGL log android)
