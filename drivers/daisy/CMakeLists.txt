cmake_minimum_required(VERSION 3.20)

# Detect standalone vs consumed build
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(NAME daisy-hardware-tests)

    set(FIRMWARE_NAME ${NAME})
    set(FIRMWARE_SOURCES
        test/all-daisy-hardware-tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity/unity.c
    )
    set(LIBDAISY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/libDaisy)

    project(${NAME})

    include(${LIBDAISY_DIR}/cmake/default_build.cmake)

    set_target_properties(${FIRMWARE_NAME} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
    )

    target_include_directories(${NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/test/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity
    )

else()
    # Consumed build: create interface library with include directories.
    # The consuming project is responsible for providing libDaisy headers.

    add_library(tread INTERFACE)

    target_include_directories(tread INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )
endif()
