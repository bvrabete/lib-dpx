cmake_minimum_required(VERSION 3.16)
project(libdpx VERSION 1.0.0 LANGUAGES C)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

option(LIBDPX_BUILD_SHARED "Build shared library" ON)
option(LIBDPX_BUILD_STATIC "Build static library" ON)
option(LIBDPX_BUILD_TESTS "Build unit tests" ON)

set(CMAKE_WINDOWS_EXPORT_ALL_SYMBOLS ON)

if(LIBDPX_BUILD_SHARED)
    add_library(dpx_shared SHARED src/dpx.c)
    add_library(libdpx::dpx ALIAS dpx_shared)
    set_target_properties(dpx_shared PROPERTIES
        OUTPUT_NAME dpx
        VERSION ${PROJECT_VERSION}
        SOVERSION ${PROJECT_VERSION_MAJOR}
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
    )
    target_include_directories(dpx_shared PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endif()

if(LIBDPX_BUILD_STATIC)
    add_library(dpx_static STATIC src/dpx.c)
    if(NOT TARGET libdpx::dpx)
        add_library(libdpx::dpx ALIAS dpx_static)
    endif()
    set_target_properties(dpx_static PROPERTIES
        OUTPUT_NAME dpx
        C_STANDARD 99
        C_STANDARD_REQUIRED ON
    )
    target_include_directories(dpx_static PUBLIC
        $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
        $<INSTALL_INTERFACE:${CMAKE_INSTALL_INCLUDEDIR}>
    )
endif()

foreach(tgt dpx_shared dpx_static)
    if(TARGET ${tgt})
        if(MSVC)
            target_compile_options(${tgt} PRIVATE /W4)
        else()
            target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endif()
endforeach()

configure_file(cmake/libdpx.pc.in "${CMAKE_CURRENT_BINARY_DIR}/libdpx.pc" @ONLY)
configure_package_config_file(
    cmake/libdpxConfig.cmake.in
    "${CMAKE_CURRENT_BINARY_DIR}/libdpxConfig.cmake"
    INSTALL_DESTINATION "${CMAKE_INSTALL_LIBDIR}/cmake/libdpx"
)
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/libdpxConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
)

if(LIBDPX_BUILD_TESTS)
    enable_testing()
    add_executable(test_dpx tests/test_dpx.c)
    set_target_properties(test_dpx PROPERTIES C_STANDARD 99 C_STANDARD_REQUIRED ON)
    target_link_libraries(test_dpx PRIVATE libdpx::dpx)
    add_test(NAME test_dpx COMMAND test_dpx)
endif()
