#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Cache options, library type and build presets (VNE_SCENE_DEV / VNE_SCENE_CI).
# Included before the dependencies, which follow the library type and the standalone option.
#
# Reads:  _VNESCENE_IS_TOP_LEVEL
# Sets:   every VNE_SCENE_* option listed in cmake/README.md
#
# VNE_SCENE_* names do not clash with a parent project. ENABLE_* and WARNINGS_AS_ERRORS are shared by every
# VertexNova library in the build: one value applies to the whole tree.

# =============================================================================
# Options
# =============================================================================
option(VNE_SCENE_DEV "Dev build: enable tests (local development)" ${_VNESCENE_IS_TOP_LEVEL})
option(VNE_SCENE_CI "CI build: enable tests (e.g. -DVNE_SCENE_CI=ON in pipelines)" OFF)
if(VNE_SCENE_CI)
    set(VNE_SCENE_DEV OFF CACHE BOOL "" FORCE)
    set(_vnescene_tests_default ON)
else()
    set(_vnescene_tests_default ${_VNESCENE_IS_TOP_LEVEL})
endif()
option(VNE_SCENE_TESTS "Build vnescene test suite (default ON when vnescene is the top-level project, or in CI)"
    ${_vnescene_tests_default})
option(VNE_SCENE_EXAMPLES "Build vnescene example programs (turn OFF when used as submodule)" OFF)
option(VNE_SCENE_STANDALONE_INSTALL
    "Bundle internal deps into vnescene; skip separate dep installs (release tarball layout)" OFF)
option(ENABLE_DOXYGEN "Enable Doxygen documentation builds" OFF)
option(ENABLE_COVERAGE "Enable code coverage reporting" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer + UndefinedBehaviorSanitizer (Clang/GCC, Linux/macOS only)" OFF)
option(WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

# =============================================================================
# Library type
# =============================================================================
set(VNE_SCENE_LIB_TYPE "shared" CACHE STRING "Library type for vnescene: static or shared (one per build)")
set_property(CACHE VNE_SCENE_LIB_TYPE PROPERTY STRINGS "static" "shared")
if(NOT VNE_SCENE_LIB_TYPE STREQUAL "static" AND NOT VNE_SCENE_LIB_TYPE STREQUAL "shared")
    message(FATAL_ERROR "VNE_SCENE_LIB_TYPE must be 'static' or 'shared'. Got: ${VNE_SCENE_LIB_TYPE}")
endif()

# =============================================================================
# Standalone install (release tarball): PIC-static vnemath and vnelogging inside libvnescene
# =============================================================================
if(VNE_SCENE_STANDALONE_INSTALL)
    if(VNE_SCENE_LIB_TYPE STREQUAL "static")
        message(FATAL_ERROR
            "VNE_SCENE_STANDALONE_INSTALL requires VNE_SCENE_LIB_TYPE=shared "
            "(PIC-static internal deps are linked into libvnescene). "
            "For static libraries use VNE_SCENE_STANDALONE_INSTALL=OFF so dependency "
            "archives install and consumers link them explicitly.")
    endif()
    get_property(_vnescene_shared_supported GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS)
    if(NOT _vnescene_shared_supported)
        message(FATAL_ERROR
            "VNE_SCENE_STANDALONE_INSTALL needs a platform with shared libraries. On this one CMake builds "
            "static archives instead, so vnemath and vnelogging would be missing from the package. "
            "Use VNE_SCENE_LIB_TYPE=static and VNE_SCENE_STANDALONE_INSTALL=OFF.")
    endif()
    # The deps install nothing of their own; VneSceneInstall.cmake installs the headers that are needed.
    set(VNE_MATH_SKIP_INSTALL ON CACHE BOOL "Skip VneMath install (vnescene standalone)" FORCE)
    set(VNE_MATH_INSTALL_HEADERS ON CACHE BOOL "Install vnemath's public headers (vnescene standalone)" FORCE)
    set(VNE_LOGGING_SKIP_INSTALL ON CACHE BOOL "Skip VneLogging install (vnescene standalone)" FORCE)
    set(VNE_COMMON_SKIP_INSTALL ON CACHE BOOL "Skip vnecommon install (vnescene standalone)" FORCE)
endif()

# =============================================================================
# Presets
# =============================================================================
if(VNE_SCENE_CI)
    # Tests are on unless -DVNE_SCENE_TESTS=OFF (iOS/Android cross builds: Xcode needs a bundle ID for tests).
    set(VNE_SCENE_EXAMPLES OFF CACHE BOOL "" FORCE)
    message(STATUS "VneScene: CI build -> VNE_SCENE_TESTS=${VNE_SCENE_TESTS}, VNE_SCENE_EXAMPLES=OFF")
elseif(VNE_SCENE_DEV)
    set(VNE_SCENE_TESTS ON CACHE BOOL "" FORCE)
    set(VNE_SCENE_EXAMPLES ON CACHE BOOL "" FORCE)
    message(STATUS "VneScene: DEV build -> VNE_SCENE_TESTS=ON, VNE_SCENE_EXAMPLES=ON")
endif()
