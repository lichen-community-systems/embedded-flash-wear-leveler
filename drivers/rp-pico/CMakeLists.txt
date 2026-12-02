cmake_minimum_required(VERSION 3.13)

# Detect standalone vs consumed build
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(NAME pico-hardware-tests)
    set(PICO_PLATFORM rp2350)
    set(PICO_BOARD pico2_w)

    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
    endif()

    if(DEFINED ENV{PICO_TOOLCHAIN_PATH})
        set(CMAKE_C_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-gcc")
        set(CMAKE_CXX_COMPILER "$ENV{PICO_TOOLCHAIN_PATH}/bin/arm-none-eabi-g++")
    endif()

    set(PICO_SDK_PATH ${CMAKE_CURRENT_SOURCE_DIR}/lib/pico-sdk)
    include(${PICO_SDK_PATH}/external/pico_sdk_import.cmake)
    include(${PICO_SDK_PATH}/pico_sdk_init.cmake)

    project(${NAME} C CXX ASM)
    set(CMAKE_C_STANDARD 11)
    set(CMAKE_CXX_STANDARD 17)
    add_compile_options(-Wall)

    pico_sdk_init()

    add_subdirectory(${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/on-device-testing on-device-testing)

    add_executable(${NAME}
        test/all-pico-hardware-tests.cpp
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity/src/unity.c
    )

    target_include_directories(${NAME} PRIVATE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/include
        ${CMAKE_CURRENT_SOURCE_DIR}/../../examples
        ${CMAKE_CURRENT_SOURCE_DIR}/../../test/lib/unity/src
    )

    target_link_libraries(${NAME}
        pico_stdlib
        hardware_flash
        pico_flash
        pico_cyw43_arch_none
        on_device_testing_pico
    )

    pico_add_extra_outputs(${NAME})
    pico_enable_stdio_usb(${NAME} 1)
    pico_enable_stdio_uart(${NAME} 0)

else()
    # We're running in the context of another build,
    # so add library target consistent of the core library and the pico driver.

    add_library(tread INTERFACE)

    target_include_directories(tread INTERFACE
        ${CMAKE_CURRENT_SOURCE_DIR}/../../include
        ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    target_link_libraries(tread INTERFACE
        hardware_flash
        pico_flash
    )
endif()
