cmake_minimum_required(VERSION 3.22.1)

project("deos")

add_library(
        deos
        SHARED
        device.cpp
        init.cpp
        adu.cpp
        tz.cpp
        strut.cpp
        Ae.cpp
        jm.cpp
        uz.cpp
        doa.cpp
)



find_library(
        log-lib
        log
)

find_library(
        android-lib
        android
)


target_link_libraries(
        deos
        ${log-lib}
        ${android-lib}
)