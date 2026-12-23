cmake_minimum_required(VERSION 3.22.1)

project("cocos-pack")

add_library(
        docos-pack
        SHARED
        decrypt.cpp
)



find_library(
        log-lib
        log
)

target_link_libraries(
        docos-pack
        ${log-lib}
)