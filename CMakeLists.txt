cmake_minimum_required(VERSION 3.16)

project(embedded-flash-wear-leveler VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Library is header-only
add_library(embedded-flash-wear-leveler INTERFACE)

target_include_directories(embedded-flash-wear-leveler INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>
)

# Example executable
add_executable(storage-examples
    examples/storage-examples.cpp
)

target_include_directories(storage-examples PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/mock
)

target_link_libraries(storage-examples PRIVATE embedded-flash-wear-leveler)

# Tests
enable_testing()

# Unity test framework (vendored)
add_library(unity STATIC test/lib/unity/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/test/lib/unity)

add_executable(test_embedded-flash-wear-leveler
    test/all-tests.cpp
)

target_include_directories(test_embedded-flash-wear-leveler PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/mock
    ${CMAKE_CURRENT_SOURCE_DIR}/test/include
)

target_link_libraries(test_embedded-flash-wear-leveler PRIVATE embedded-flash-wear-leveler unity)

add_test(NAME test_embedded-flash-wear-leveler COMMAND test_embedded-flash-wear-leveler)

# Enable warnings
if(MSVC)
    target_compile_options(embedded-flash-wear-leveler INTERFACE /W4)
else()
    target_compile_options(embedded-flash-wear-leveler INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS embedded-flash-wear-leveler
    EXPORT embedded-flash-wear-leveler-targets
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

install(EXPORT embedded-flash-wear-leveler-targets
    FILE embedded-flash-wear-leveler-targets.cmake
    NAMESPACE embedded-flash-wear-leveler::
    DESTINATION lib/cmake/embedded-flash-wear-leveler
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/embedded-flash-wear-leveler-config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/embedded-flash-wear-leveler-config.cmake
    INSTALL_DESTINATION lib/cmake/embedded-flash-wear-leveler
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/embedded-flash-wear-leveler-config-version.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/embedded-flash-wear-leveler-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/embedded-flash-wear-leveler-config-version.cmake
    DESTINATION lib/cmake/embedded-flash-wear-leveler
)
