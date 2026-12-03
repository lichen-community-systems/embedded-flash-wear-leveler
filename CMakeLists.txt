cmake_minimum_required(VERSION 3.16)

project(tread VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Library is header-only
add_library(tread INTERFACE)

target_include_directories(tread INTERFACE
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

target_link_libraries(storage-examples PRIVATE tread)

# Tests
enable_testing()

# Unity test framework (vendored)
add_library(unity STATIC test/lib/unity/src/unity.c)
target_include_directories(unity PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/test/lib/unity/src)

add_executable(test_tread
    test/all-tests.cpp
)

target_include_directories(test_tread PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/examples
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/grouped-sector
    ${CMAKE_CURRENT_SOURCE_DIR}/drivers/mock
    ${CMAKE_CURRENT_SOURCE_DIR}/test/include
)

target_link_libraries(test_tread PRIVATE tread unity)

add_test(NAME test_tread COMMAND test_tread)

# Enable warnings
if(MSVC)
    target_compile_options(tread INTERFACE /W4)
else()
    target_compile_options(tread INTERFACE -Wall -Wextra -Wpedantic)
endif()

# Install
install(TARGETS tread
    EXPORT tread-targets
    INCLUDES DESTINATION include
)

install(DIRECTORY include/ DESTINATION include)

install(EXPORT tread-targets
    FILE tread-targets.cmake
    NAMESPACE tread::
    DESTINATION lib/cmake/tread
)

include(CMakePackageConfigHelpers)

configure_package_config_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/cmake/tread-config.cmake.in
    ${CMAKE_CURRENT_BINARY_DIR}/tread-config.cmake
    INSTALL_DESTINATION lib/cmake/tread
)

write_basic_package_version_file(
    ${CMAKE_CURRENT_BINARY_DIR}/tread-config-version.cmake
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

install(FILES
    ${CMAKE_CURRENT_BINARY_DIR}/tread-config.cmake
    ${CMAKE_CURRENT_BINARY_DIR}/tread-config-version.cmake
    DESTINATION lib/cmake/tread
)
