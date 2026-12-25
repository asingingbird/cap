cmake_minimum_required(VERSION 3.10)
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

# Install the modular headers.
install(DIRECTORY include/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR} COMPONENT cap)

# Install the license alongside the package.
install(FILES LICENSE DESTINATION ${CMAKE_INSTALL_DATAROOTDIR}/licenses/cap COMPONENT cap)

# Install the interface target and create the export set.
install(TARGETS cap EXPORT capTargets COMPONENT cap)

install(EXPORT capTargets
    FILE capTargets.cmake
    NAMESPACE cap::
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cap
    COMPONENT cap)

# Generate a version file so find_package(cap 1.0) works.
write_basic_package_version_file(
    "${CMAKE_CURRENT_BINARY_DIR}/capConfigVersion.cmake"
    VERSION ${PROJECT_VERSION}
    COMPATIBILITY SameMajorVersion)

# Minimal package config that pulls in the targets file.
file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/capConfig.cmake"
"include(\"\${CMAKE_CURRENT_LIST_DIR}/capTargets.cmake\")\n")

install(FILES
    "${CMAKE_CURRENT_BINARY_DIR}/capConfig.cmake"
    "${CMAKE_CURRENT_BINARY_DIR}/capConfigVersion.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/cap
    COMPONENT cap)

# ---------------------------------------------------------------------------
# Tests and examples (built only when cap is the top-level project).
# ---------------------------------------------------------------------------
if(CMAKE_PROJECT_NAME STREQUAL "cap")
    enable_testing()

    # cap test suite against the modular headers.
    add_executable(test_cap tests/test_cap.cpp)
    target_include_directories(test_cap PRIVATE include tests)
    add_test(NAME test_cap COMMAND test_cap)

    # Same suite against the generated single header.
    add_executable(test_cap_single tests/test_cap.cpp)
    target_include_directories(test_cap_single PRIVATE include1 tests)
    add_test(NAME test_cap_single COMMAND test_cap_single)

    # Release-mode suite: NDEBUG defined and CAP_ENABLE_DEBUG left off, so the release-only
    # code paths (e.g. help/version conflict detection) are exercised and guarded.
    add_executable(test_cap_release tests/test_cap_release.cpp)
    target_include_directories(test_cap_release PRIVATE include tests)
    target_compile_definitions(test_cap_release PRIVATE NDEBUG)
    add_test(NAME test_cap_release COMMAND test_cap_release)

    # Tests for the calc example (expression engine + argument parser).
    add_executable(test_calc tests/test_calc.cpp)
    target_include_directories(test_calc PRIVATE include tests)
    add_test(NAME test_calc COMMAND test_calc)

    # Multi-translation-unit linkage tests (modular headers and single header).
    add_executable(test_cap_multi_tu tests/test_cap_multi_tu_a.cpp tests/test_cap_multi_tu_b.cpp)
    target_link_libraries(test_cap_multi_tu PRIVATE cap::cap)
    add_test(NAME test_cap_multi_tu COMMAND test_cap_multi_tu)

    add_executable(test_cap_single_multi_tu tests/test_cap_multi_tu_a.cpp tests/test_cap_multi_tu_b.cpp)
    target_include_directories(test_cap_single_multi_tu PRIVATE include1)
    add_test(NAME test_cap_single_multi_tu COMMAND test_cap_single_multi_tu)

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
