#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

# vnescene - cameras, lights and scene state (VertexNova core).
#
# This file only sets the project up and includes the cmake/ modules in order; cmake/README.md describes each
# module and every cache option.
#   1. Project, version, paths
#   2. cmake/VneSceneOptions.cmake          options, library type, DEV / CI presets
#   3. cmake/VneScenePlatform.cmake         VNE_TARGET_PLATFORM and VNE_PLATFORM_* definitions
#   4. cmake/VneSceneDeps.cmake             vnecommon, vnelogging, vnemath
#   5. cmake/VneSceneInstrumentation.cmake  coverage and sanitizers
#   6. cmake/VneSceneTargetHelpers.cmake    warnings and build settings interfaces
#   7. src/, tests/, examples/
#   8. cmake/VneSceneDocs.cmake             vnescene_doc_doxygen
#   9. cmake/VneSceneInstall.cmake          install rules and FindVneScene.cmake

cmake_minimum_required(VERSION 3.19)

# Single source of truth for the version (updated by release-please on release).
file(READ "${CMAKE_CURRENT_LIST_DIR}/VERSION" _vnescene_version)
string(STRIP "${_vnescene_version}" _vnescene_version)
project(vnescene VERSION ${_vnescene_version} LANGUAGES CXX)

if(CMAKE_SOURCE_DIR STREQUAL PROJECT_SOURCE_DIR)
    set(_VNESCENE_IS_TOP_LEVEL TRUE)
else()
    set(_VNESCENE_IS_TOP_LEVEL FALSE)
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Required for the Android NDK and others: link Threads::Threads instead of -lpthread.
find_package(Threads REQUIRED)

# =============================================================================
# Paths and CMake module path
# =============================================================================
set(VNE_DEPS_INTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/internal)
set(VNE_DEPS_EXTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/external)
set(VNE_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(VNE_SRC_DIR ${PROJECT_SOURCE_DIR}/src)

if(NOT EXISTS "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules/VneUseDep.cmake")
    message(FATAL_ERROR "vnecmake not found at cmake/vnecmake. Run: git submodule update --init --recursive")
endif()
list(APPEND CMAKE_MODULE_PATH "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules" "${PROJECT_SOURCE_DIR}/cmake")

include(ProjectSetup)

# =============================================================================
# Options, platform, dependencies, compile helpers
# =============================================================================
include(VneSceneOptions)
include(VneScenePlatform)
include(VneSceneDeps)
include(VneSceneInstrumentation)
include(VneSceneTargetHelpers)

configure_file(${PROJECT_SOURCE_DIR}/configs/config.h.in ${CMAKE_BINARY_DIR}/config.h)
include_directories(${CMAKE_BINARY_DIR})

# =============================================================================
# Library, tests, examples
# =============================================================================
add_subdirectory(src)

# CTest needs enable_testing() before add_test() in either tree.
if(VNE_SCENE_TESTS OR VNE_SCENE_EXAMPLES)
    enable_testing()
endif()
if(VNE_SCENE_TESTS)
    add_subdirectory(tests)
endif()
if(VNE_SCENE_EXAMPLES)
    add_subdirectory(examples)
endif()

# =============================================================================
# Documentation and install
# =============================================================================
include(VneSceneDocs)
include(VneSceneInstall)
