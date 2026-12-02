cmake_minimum_required(VERSION 3.20)

# Detect standalone vs consumed build
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(NAME daisy-hardware-tests)

    set(FIRMWARE_NAME ${NAME})
    set(FIRMWARE_SOURCES
        test/all-daisy-hardware-tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity/src/unity.c
    )
    set(LIBDAISY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/lib/libDaisy)

    # Without optimization, the test firmware does not fit in the 128 KB of internal flash.
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE MinSizeRel CACHE STRING "Build type" FORCE)
    endif()

    project(${NAME})

    include(${LIBDAISY_DIR}/cmake/default_build.cmake)

    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/on-device-testing on-device-testing)
    target_link_libraries(${FIRMWARE_NAME} PRIVATE on_device_testing_daisy)

    set_target_properties(${FIRMWARE_NAME} PROPERTIES
        CXX_STANDARD 17
        CXX_STANDARD_REQUIRED YES
    )

    option(TREAD_DAISY_DIRECT_DRIVER
        "Run the hardware tests with DaisyDirectFlashDriver instead of DaisyFlashDriver"
        OFF
    )

    if(TREAD_DAISY_DIRECT_DRIVER)
        target_compile_definitions(${FIRMWARE_NAME} PRIVATE
            TREAD_DAISY_DIRECT_DRIVER=1
        )
    endif()

    option(TREAD_DAISY_PATCH_SM
        "Build the hardware tests for the Daisy Patch SM instead of the Daisy Seed"
        OFF
    )

    if(TREAD_DAISY_PATCH_SM)
        target_compile_definitions(${FIRMWARE_NAME} PRIVATE
            TREAD_DAISY_PATCH_SM=1
        )
    endif()

    target_include_directories(${NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../examples
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity/src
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
