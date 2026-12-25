cmake_minimum_required(VERSION 3.14)
project(cap VERSION 1.0.0 LANGUAGES CXX)

# ---------------------------------------------------------------------------
# Header-only library target.
#
# Consumers can use cap via:
#   find_package(cap CONFIG REQUIRED)
#   target_link_libraries(my_app PRIVATE cap::cap)
# or, when vendoring this repo:
#   add_subdirectory(cap)
#   target_link_libraries(my_app PRIVATE cap::cap)
# ---------------------------------------------------------------------------
add_library(cap INTERFACE)
add_library(cap::cap ALIAS cap)

target_compile_features(cap INTERFACE cxx_std_11)

target_include_directories(cap INTERFACE
    $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
    $<INSTALL_INTERFACE:include>)

# ---------------------------------------------------------------------------
# Installation / package export.
#
# Two logical install components:
#   cap  — the header-only library (headers + CMake package config + license)
#   calc — the calc example program
# Convenience targets `install_cap` and `install_calc` install just one
# component; `cmake --install` installs everything.
# ---------------------------------------------------------------------------
include(GNUInstallDirs)
include(CMakePackageConfigHelpers)

# Install the amalgamated single header so system include dirs are not polluted
# with generic names like common.hpp or parser.hpp.
install(FILES include1/cap.hpp DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT cap)

# Install the license alongside the package.
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/cap COMPONENT cap)

# Install the interface target and create the export set.
install(TARGETS cap EXPORT capTargets COMPONENT cap)

install(EXPORT capTargets
    FILE capTargets.cmake
    NAMESPACE cap::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cap
    COMPONENT cap)

# Generate a version file so find_package(cap 1.0) works across architectures.
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/capConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion
    ARCH_INDEPENDENT)

# Minimal package config that pulls in the targets file.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/capConfig.cmake"
"include(\"\${CMAKE_CURRENT_LIST_DIR}/capTargets.cmake\")\n")

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/capConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/capConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cap
    COMPONENT cap)

# ---------------------------------------------------------------------------
# Tests and examples (default ON when cap is the top-level project).
# ---------------------------------------------------------------------------
set(CAP_IS_TOP_LEVEL OFF)
if(CMAKE_CURRENT_SOURCE_DIR STREQUAL CMAKE_SOURCE_DIR)
    set(CAP_IS_TOP_LEVEL ON)
endif()

option(CAP_BUILD_TESTS "Build the cap test suite" ${CAP_IS_TOP_LEVEL})
option(CAP_BUILD_EXAMPLES "Build the cap example programs" ${CAP_IS_TOP_LEVEL})

if(CAP_BUILD_TESTS)
    enable_testing()

    # cap test suite against the modular headers.
    add_executable(test_cap tests/test_cap.cpp)
    target_link_libraries(test_cap PRIVATE cap::cap)
    target_include_directories(test_cap SYSTEM PRIVATE tests)
    add_test(NAME test_cap COMMAND test_cap)

    # Same suite against the generated single header.
    add_executable(test_cap_single tests/test_cap.cpp)
    target_compile_features(test_cap_single PRIVATE cxx_std_11)
    target_include_directories(test_cap_single PRIVATE include1)
    target_include_directories(test_cap_single SYSTEM PRIVATE tests)
    add_test(NAME test_cap_single COMMAND test_cap_single)

    # Release-mode suite: NDEBUG defined and CAP_ENABLE_DEBUG left off, so the release-only
    # code paths (e.g. help/version conflict detection) are exercised and guarded.
    add_executable(test_cap_release tests/test_cap_release.cpp)
    target_link_libraries(test_cap_release PRIVATE cap::cap)
    target_include_directories(test_cap_release SYSTEM PRIVATE tests)
    target_compile_definitions(test_cap_release PRIVATE NDEBUG)
    add_test(NAME test_cap_release COMMAND test_cap_release)

    # Tests for the calc example (expression engine + argument parser).
    add_executable(test_calc tests/test_calc.cpp)
    target_link_libraries(test_calc PRIVATE cap::cap)
    target_include_directories(test_calc SYSTEM PRIVATE tests)
    add_test(NAME test_calc COMMAND test_calc)

    # Multi-translation-unit linkage tests (modular headers and single header).
    add_executable(test_cap_multi_tu tests/test_cap_multi_tu_a.cpp tests/test_cap_multi_tu_b.cpp)
    target_link_libraries(test_cap_multi_tu PRIVATE cap::cap)
    add_test(NAME test_cap_multi_tu COMMAND test_cap_multi_tu)

    add_executable(test_cap_single_multi_tu tests/test_cap_multi_tu_a.cpp tests/test_cap_multi_tu_b.cpp)
    target_compile_features(test_cap_single_multi_tu PRIVATE cxx_std_11)
    target_include_directories(test_cap_single_multi_tu PRIVATE include1)
    add_test(NAME test_cap_single_multi_tu COMMAND test_cap_single_multi_tu)

    # No-exceptions test suite (-fno-exceptions on GCC/Clang, CAP_NO_EXCEPTIONS everywhere).
    add_executable(test_cap_no_exceptions tests/test_cap_no_exceptions.cpp)
    target_link_libraries(test_cap_no_exceptions PRIVATE cap::cap)
    target_compile_definitions(test_cap_no_exceptions PRIVATE CAP_NO_EXCEPTIONS)
    if(MSVC)
        target_compile_options(test_cap_no_exceptions PRIVATE /W4)
    else()
        target_compile_options(test_cap_no_exceptions PRIVATE -fno-exceptions -Wall -Wextra -Wpedantic)
    endif()
    add_test(NAME test_cap_no_exceptions COMMAND test_cap_no_exceptions)

    foreach(_cap_non_catch_target test_cap_multi_tu test_cap_single_multi_tu)
        if(MSVC)
            target_compile_options(${_cap_non_catch_target} PRIVATE /W4)
        else()
            target_compile_options(${_cap_non_catch_target} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()
endif()

if(CAP_BUILD_EXAMPLES)
    add_executable(video_player examples/video_player.cpp)
    target_link_libraries(video_player PRIVATE cap::cap)

    add_executable(generate_single_header examples/generate_single_header.cpp)
    target_link_libraries(generate_single_header PRIVATE cap::cap)

    # The calc example program, installed under the `calc` component into the
    # platform's binary directory (e.g. /usr/local/bin on Unix, the chosen
    # prefix on Windows).
    add_executable(calc examples/calc.cpp)
    target_link_libraries(calc PRIVATE cap::cap)
    install(TARGETS calc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT calc)

    foreach(_cap_example_target video_player generate_single_header calc)
        if(MSVC)
            target_compile_options(${_cap_example_target} PRIVATE /W4)
        else()
            target_compile_options(${_cap_example_target} PRIVATE -Wall -Wextra -Wpedantic)
        endif()
    endforeach()

    # Convenience install targets:
    #   cmake --build build --target install_cap    # library only
    #   cmake --build build --target install_calc   # calc binary only
    # CMake's built-in `install` target (cmake --install build) installs both.
    add_custom_target(install_cap
        COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR} --component cap
        COMMENT "Installing the cap library (component: cap)")

    add_custom_target(install_calc
        DEPENDS calc
        COMMAND ${CMAKE_COMMAND} --install ${CMAKE_BINARY_DIR} --component calc
        COMMENT "Installing the calc program (component: calc)")
endif()
