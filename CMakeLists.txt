cmake_minimum_required(VERSION 3.16)

project(flash-wear-leveler VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Library is header-only
add_library(flash-wear-leveler INTERFACE)

target_include_directories(flash-wear-leveler INTERFACE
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

target_link_libraries(storage-examples PRIVATE flash-wear-leveler)

# Tests
enable_testing()

# Unity test framework (vendored)
add_library(unity STATIC test/lib/unity/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/test/lib/unity)

add_executable(test_flash-wear-leveler
    test/all-tests.cpp
)

target_include_directories(test_flash-wear-leveler PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/mock
    ${CMAKE_CURRENT_SOURCE_DIR}/test/include
)

target_link_libraries(test_flash-wear-leveler PRIVATE flash-wear-leveler unity)

add_test(NAME test_flash-wear-leveler COMMAND test_flash-wear-leveler)

# Enable warnings
if(MSVC)
    target_compile_options(flash-wear-leveler INTERFACE /W4)
else()
    target_compile_options(flash-wear-leveler INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS flash-wear-leveler
    EXPORT flash-wear-leveler-targets
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

install(EXPORT flash-wear-leveler-targets
    FILE flash-wear-leveler-targets.cmake
    NAMESPACE flash-wear-leveler::
    DESTINATION lib/cmake/flash-wear-leveler
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/flash-wear-leveler-config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/flash-wear-leveler-config.cmake
    INSTALL_DESTINATION lib/cmake/flash-wear-leveler
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/flash-wear-leveler-config-version.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/flash-wear-leveler-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/flash-wear-leveler-config-version.cmake
    DESTINATION lib/cmake/flash-wear-leveler
)
