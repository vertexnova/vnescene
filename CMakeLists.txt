#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   February 2026
#
# Autodoc:   yes
#==============================================================================

cmake_minimum_required(VERSION 3.19)

# Single source of truth for version (updated by release-please on release)
set(VERSION_FILE "${CMAKE_CURRENT_LIST_DIR}/VERSION")
if(EXISTS "${VERSION_FILE}")
    file(READ "${VERSION_FILE}" VERSION_FROM_FILE)
    string(STRIP "${VERSION_FROM_FILE}" VERSION_FROM_FILE)
    if(VERSION_FROM_FILE)
        set(PROJECT_VERSION_INIT "${VERSION_FROM_FILE}")
    endif()
endif()
if(NOT DEFINED PROJECT_VERSION_INIT)
    set(PROJECT_VERSION_INIT "1.0.0")
endif()

project(vnescene VERSION ${PROJECT_VERSION_INIT} LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Threading library (required for Android NDK and others; use Threads::Threads instead of -lpthread)
find_package(Threads REQUIRED)

# CMake modules from vnecmake submodule (cmake/vnecmake)
set(VNE_DEPS_INTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/internal)
set(VNE_DEPS_EXTERNAL_DIR ${PROJECT_SOURCE_DIR}/deps/external)
set(VNECMAKE_MODULES "${PROJECT_SOURCE_DIR}/cmake/vnecmake/modules")
if(NOT EXISTS "${VNECMAKE_MODULES}/VneUseDep.cmake")
    message(FATAL_ERROR "vnecmake not found at cmake/vnecmake. Run: git submodule update --init --recursive")
endif()
list(APPEND CMAKE_MODULE_PATH "${VNECMAKE_MODULES}")

include(ProjectSetup)

# Standalone release tarball: bundle PIC-static vnemath/vnelogging into libvnescene, skip
# dep install() rules, and install bundled math + common headers under the vnescene prefix.
# Must be declared before internal deps (skip-install + lib types apply to add_subdirectory).
option(VNE_SCENE_STANDALONE_INSTALL
    "Bundle internal deps into vnescene; skip separate dep installs (release tarball layout)"
    OFF)
if(VNE_SCENE_STANDALONE_INSTALL)
    set(VNE_MATH_SKIP_INSTALL ON CACHE BOOL "Skip VneMath install (vnescene standalone)" FORCE)
    set(VNE_MATH_INSTALL_HEADERS ON CACHE BOOL "Install vnemath's public headers (vnescene standalone)" FORCE)
    set(VNE_LOGGING_SKIP_INSTALL ON CACHE BOOL "Skip VneLogging install (vnescene standalone)" FORCE)
    set(VNE_COMMON_SKIP_INSTALL ON CACHE BOOL "Skip vnecommon install (vnescene standalone)" FORCE)
endif()

#==============================================================================
# Platform Detection
#==============================================================================
if(DEFINED VNE_TARGET_PLATFORM)
    message(STATUS "Using manually specified target platform: ${VNE_TARGET_PLATFORM}")
else()
    if(EMSCRIPTEN)
        set(VNE_TARGET_PLATFORM "Web")
    elseif(WIN32)
        set(VNE_TARGET_PLATFORM "Windows")
    elseif(APPLE)
        if(VISIONOS OR ${CMAKE_SYSTEM_NAME} STREQUAL "visionOS")
            set(VNE_TARGET_PLATFORM "visionOS")
        elseif(IOS OR ${CMAKE_SYSTEM_NAME} STREQUAL "iOS")
            set(VNE_TARGET_PLATFORM "iOS")
        else()
            set(VNE_TARGET_PLATFORM "macOS")
        endif()
    elseif(UNIX)
        if(${CMAKE_SYSTEM_NAME} STREQUAL "Linux")
            set(VNE_TARGET_PLATFORM "Linux")
        elseif(${CMAKE_SYSTEM_NAME} STREQUAL "Android")
            set(VNE_TARGET_PLATFORM "Android")
        else()
            message(FATAL_ERROR "Unsupported UNIX platform: ${CMAKE_SYSTEM_NAME}")
        endif()
    else()
        message(FATAL_ERROR "Unsupported platform")
    endif()
endif()
message(STATUS "Detected platform: ${VNE_TARGET_PLATFORM}")

#==============================================================================
# Platform-specific compile definitions
#==============================================================================
if(VNE_TARGET_PLATFORM STREQUAL "macOS")
    add_compile_definitions(VNE_PLATFORM_MACOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "iOS")
    add_compile_definitions(VNE_PLATFORM_IOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "visionOS")
    add_compile_definitions(VNE_PLATFORM_VISIONOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "Windows")
    add_compile_definitions(VNE_PLATFORM_WIN)
elseif(VNE_TARGET_PLATFORM STREQUAL "Linux")
    add_compile_definitions(VNE_PLATFORM_LINUX)
elseif(VNE_TARGET_PLATFORM STREQUAL "Android")
    add_compile_definitions(VNE_PLATFORM_ANDROID)
elseif(VNE_TARGET_PLATFORM STREQUAL "Web")
    add_compile_definitions(VNE_PLATFORM_WEB)
endif()

#==============================================================================
# Internal Libraries (deps/internal) - use if already in build, else add
#==============================================================================
include(VneUseDep)

# Resolved vnemath source tree (submodule/sibling); empty if only find_package(VneMath) provided the target.
function(_vnescene_get_vnemath_source_root out_var)
    if(EXISTS "${VNE_DEPS_INTERNAL_DIR}/vnemath/CMakeLists.txt")
        set(${out_var} "${VNE_DEPS_INTERNAL_DIR}/vnemath" PARENT_SCOPE)
        return()
    endif()
    if(EXISTS "${VNE_DEPS_EXTERNAL_DIR}/vnemath/CMakeLists.txt")
        set(${out_var} "${VNE_DEPS_EXTERNAL_DIR}/vnemath" PARENT_SCOPE)
        return()
    endif()
    get_filename_component(_vnemath_sibling "${PROJECT_SOURCE_DIR}/../vnemath" ABSOLUTE)
    if(EXISTS "${_vnemath_sibling}/CMakeLists.txt")
        set(${out_var} "${_vnemath_sibling}" PARENT_SCOPE)
        return()
    endif()
    set(${out_var} "" PARENT_SCOPE)
endfunction()

# VNE_SCENE_LIB_TYPE is declared later; resolve early so internal deps (vnelogging,
# vnemath) can match static vs shared before add_subdirectory. Default matches the
# later option default ("shared").
if(DEFINED VNE_SCENE_LIB_TYPE)
    set(VNE_SCENE_LIB_TYPE_FOR_DEPS "${VNE_SCENE_LIB_TYPE}")
elseif(DEFINED CACHE{VNE_SCENE_LIB_TYPE})
    set(VNE_SCENE_LIB_TYPE_FOR_DEPS "${CACHE{VNE_SCENE_LIB_TYPE}}")
else()
    set(VNE_SCENE_LIB_TYPE_FOR_DEPS "shared")
endif()

function(_vnescene_configure_vnecommon_dep)
    get_property(_vs_build_examples_ty CACHE BUILD_EXAMPLES PROPERTY TYPE)
    if(NOT _vs_build_examples_ty STREQUAL "NOTFOUND" AND _vs_build_examples_ty)
        set(_vs_build_examples_saved "${BUILD_EXAMPLES}")
    endif()
    vne_use_dep(TARGET vne::common SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnecommon" BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnecommon"
        CACHE_VARS BUILD_EXAMPLES OFF)
    if(DEFINED _vs_build_examples_saved)
        set(BUILD_EXAMPLES "${_vs_build_examples_saved}" CACHE BOOL "" FORCE)
    else()
        unset(BUILD_EXAMPLES CACHE)
    endif()
endfunction()
_vnescene_configure_vnecommon_dep()

function(_vnescene_configure_vnelogging_dep)
    # Align internal deps with vnescene: shared vnescene needs shared vnelogging on Linux
    # (non-PIC static .a into .so fails); static vnescene (e.g. iOS) must avoid shared
    # intermediates or Xcode requires signing for each dylib target.
    # Standalone install: use static PIC vnelogging folded into libvnescene (see POSITION_INDEPENDENT_CODE below).
    if(VNE_SCENE_STANDALONE_INSTALL AND VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "shared")
        set(VNE_LOGGING_LIB_TYPE "static" CACHE STRING
            "VneLogging library type (vnescene standalone: static into shared vnescene)" FORCE)
    elseif(VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "shared")
        set(VNE_LOGGING_LIB_TYPE "shared" CACHE STRING
            "VneLogging library type (vnescene sets shared when VNE_SCENE_LIB_TYPE is shared)" FORCE)
    elseif(VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "static")
        set(VNE_LOGGING_LIB_TYPE "static" CACHE STRING
            "VneLogging library type (vnescene sets static when VNE_SCENE_LIB_TYPE is static)" FORCE)
    endif()
    get_property(_vs_build_tests_ty CACHE BUILD_TESTS PROPERTY TYPE)
    if(NOT _vs_build_tests_ty STREQUAL "NOTFOUND" AND _vs_build_tests_ty)
        set(_vs_build_tests_saved "${BUILD_TESTS}")
    endif()
    get_property(_vs_build_examples_ty CACHE BUILD_EXAMPLES PROPERTY TYPE)
    if(NOT _vs_build_examples_ty STREQUAL "NOTFOUND" AND _vs_build_examples_ty)
        set(_vs_build_examples_saved "${BUILD_EXAMPLES}")
    endif()
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    vne_use_dep(TARGET vne::logging SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnelogging" BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnelogging"
        CACHE_VARS BUILD_TESTS OFF BUILD_EXAMPLES OFF)
    if(DEFINED _vs_build_tests_saved)
        set(BUILD_TESTS "${_vs_build_tests_saved}" CACHE BOOL "" FORCE)
    else()
        unset(BUILD_TESTS CACHE)
    endif()
    if(DEFINED _vs_build_examples_saved)
        set(BUILD_EXAMPLES "${_vs_build_examples_saved}" CACHE BOOL "" FORCE)
    else()
        unset(BUILD_EXAMPLES CACHE)
    endif()
endfunction()
_vnescene_configure_vnelogging_dep()

function(_vnescene_configure_vnemath_dep)
    set(VNE_MATH_TESTS OFF CACHE BOOL "Build vnemath test suite (OFF when used as dep of vnescene)" FORCE)
    if(VNE_SCENE_STANDALONE_INSTALL)
        # vnemath's headers are part of this package, also for `cmake --install . --component vnescene`.
        set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME vnescene)
    endif()
    # VneMath defaults to shared; force static when vnescene is static (see vnelogging above).
    # Standalone install: static PIC vnemath folded into shared libvnescene.
    if(VNE_SCENE_STANDALONE_INSTALL AND VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "shared")
        set(VNE_MATH_LIB_TYPE "static" CACHE STRING
            "VneMath library type (vnescene standalone: static into shared vnescene)" FORCE)
    elseif(VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "shared")
        set(VNE_MATH_LIB_TYPE "shared" CACHE STRING
            "VneMath library type (vnescene sets shared when VNE_SCENE_LIB_TYPE is shared)" FORCE)
    elseif(VNE_SCENE_LIB_TYPE_FOR_DEPS STREQUAL "static")
        set(VNE_MATH_LIB_TYPE "static" CACHE STRING
            "VneMath library type (vnescene sets static when VNE_SCENE_LIB_TYPE is static)" FORCE)
    endif()
    get_property(_vs_build_tests_ty CACHE BUILD_TESTS PROPERTY TYPE)
    if(NOT _vs_build_tests_ty STREQUAL "NOTFOUND" AND _vs_build_tests_ty)
        set(_vs_build_tests_saved "${BUILD_TESTS}")
    endif()
    get_property(_vs_build_examples_ty CACHE BUILD_EXAMPLES PROPERTY TYPE)
    if(NOT _vs_build_examples_ty STREQUAL "NOTFOUND" AND _vs_build_examples_ty)
        set(_vs_build_examples_saved "${BUILD_EXAMPLES}")
    endif()
    set(BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
    vne_use_dep(TARGET vne::math SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnemath" BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnemath"
        CACHE_VARS VNE_MATH_TESTS OFF BUILD_TESTS OFF BUILD_EXAMPLES OFF)
    if(NOT TARGET vne::math)
        vne_use_dep(TARGET vne::math SUBDIR "${VNE_DEPS_EXTERNAL_DIR}/vnemath" BINARY_DIR "${CMAKE_BINARY_DIR}/deps/external/vnemath"
            CACHE_VARS VNE_MATH_TESTS OFF BUILD_TESTS OFF BUILD_EXAMPLES OFF)
    endif()
    if(NOT TARGET vne::math)
        vne_use_dep(TARGET vne::math SUBDIR "${PROJECT_SOURCE_DIR}/../vnemath" BINARY_DIR "${CMAKE_BINARY_DIR}/vnemath"
            CACHE_VARS VNE_MATH_TESTS OFF BUILD_TESTS OFF BUILD_EXAMPLES OFF)
    endif()
    if(NOT TARGET vne::math)
        find_package(VneMath REQUIRED)
    endif()
    if(DEFINED _vs_build_tests_saved)
        set(BUILD_TESTS "${_vs_build_tests_saved}" CACHE BOOL "" FORCE)
    else()
        unset(BUILD_TESTS CACHE)
    endif()
    if(DEFINED _vs_build_examples_saved)
        set(BUILD_EXAMPLES "${_vs_build_examples_saved}" CACHE BOOL "" FORCE)
    else()
        unset(BUILD_EXAMPLES CACHE)
    endif()
endfunction()
_vnescene_configure_vnemath_dep()

_vnescene_get_vnemath_source_root(_VNE_VNEMATH_SOURCE_ROOT)
if(VNE_SCENE_STANDALONE_INSTALL)
    if(_VNE_VNEMATH_SOURCE_ROOT STREQUAL "")
        message(FATAL_ERROR
            "VNE_SCENE_STANDALONE_INSTALL requires a vnemath source tree under "
            "deps/internal/vnemath, deps/external/vnemath, or sibling ../vnemath. "
            "find_package(VneMath) without sources cannot produce a standalone bundle.")
    endif()
endif()

# ELF/macOS: link PIC static vnemath/vnelogging into shared libvnescene (standalone tarball).
function(_vnescene_set_pic_for_standalone alias_name)
    if(NOT VNE_SCENE_STANDALONE_INSTALL OR NOT TARGET "${alias_name}")
        return()
    endif()
    get_target_property(_real "${alias_name}" ALIASED_TARGET)
    if(_real)
        set_target_properties("${_real}" PROPERTIES POSITION_INDEPENDENT_CODE ON)
    endif()
endfunction()
_vnescene_set_pic_for_standalone(vne::math)
_vnescene_set_pic_for_standalone(vne::logging)

# Windows: libvnescene exports the vnemath API that it bundles (see src/CMakeLists.txt).
if(VNE_SCENE_STANDALONE_INSTALL)
    get_target_property(_vnescene_math_target vne::math ALIASED_TARGET)
    if(_vnescene_math_target)
        target_compile_definitions("${_vnescene_math_target}" PRIVATE VNE_MATH_BUILDING_DLL)
    endif()
endif()

# Include dirs and config
set(VNE_INCLUDE_DIR ${PROJECT_SOURCE_DIR}/include)
set(VNE_SRC_DIR ${PROJECT_SOURCE_DIR}/src)
configure_file(${PROJECT_SOURCE_DIR}/configs/config.h.in ${CMAKE_BINARY_DIR}/config.h)
include_directories(${CMAKE_BINARY_DIR})

#==============================================================================
# Build Options
#==============================================================================
# Option naming and deps:
# - Use VNE_SCENE_* for vnescene-only options so there is no conflict when
#   this project is used as a submodule (parent can set VNE_SCENE_TESTS=OFF
#   without affecting BUILD_TESTS used by other deps).
# - When VNE_SCENE_LIB_TYPE is shared/static, vnescene forces VNE_LOGGING_LIB_TYPE and
#   VNE_MATH_LIB_TYPE to match before deps (see VNE_SCENE_LIB_TYPE_FOR_DEPS).
# - BUILD_TESTS / BUILD_EXAMPLES are global; we force them (via VneUseDep
#   CACHE_VARS) before add_subdirectory for each dep so deps do not build their
#   own tests/examples when used as internal libs. We restore after each dep.
# - ENABLE_COVERAGE, ENABLE_DOXYGEN, WARNINGS_AS_ERRORS are global: if multiple
#   libs in deps/internal define the same option name, the first to run wins the
#   default; -D from the command line applies to all. No duplicate option()
#   definition (CMake uses cache), but behavior is "one value for the whole tree."
#==============================================================================
if(CMAKE_PROJECT_NAME STREQUAL "vnescene")
    set(VNE_SCENE_DEV_DEFAULT ON)
else()
    set(VNE_SCENE_DEV_DEFAULT OFF)
endif()
option(VNE_SCENE_DEV "Dev build: enable tests (local development)" ${VNE_SCENE_DEV_DEFAULT})
option(VNE_SCENE_CI "CI build: enable tests (e.g. -DVNE_SCENE_CI=ON in pipelines)" OFF)

if(VNE_SCENE_CI)
    set(VNE_SCENE_DEV OFF CACHE BOOL "" FORCE)
endif()

if(VNE_SCENE_CI)
    set(VNE_SCENE_TESTS_DEFAULT ON)
else()
    set(VNE_SCENE_TESTS_DEFAULT ${VNE_SCENE_DEV_DEFAULT})
endif()
option(VNE_SCENE_TESTS "Build vnescene test suite (default ON when vnescene is the top-level project, or in CI)"
    ${VNE_SCENE_TESTS_DEFAULT})
option(VNE_SCENE_EXAMPLES "Build vnescene example programs (turn OFF when used as submodule)" OFF)
set(VNE_SCENE_LIB_TYPE "shared" CACHE STRING "Library type for vnescene: static or shared (one per build)")
set_property(CACHE VNE_SCENE_LIB_TYPE PROPERTY STRINGS "static" "shared")
if(NOT VNE_SCENE_LIB_TYPE STREQUAL "static" AND NOT VNE_SCENE_LIB_TYPE STREQUAL "shared")
    message(FATAL_ERROR
        "VNE_SCENE_LIB_TYPE must be 'static' or 'shared'. Got: ${VNE_SCENE_LIB_TYPE}")
endif()
if(VNE_SCENE_STANDALONE_INSTALL AND VNE_SCENE_LIB_TYPE STREQUAL "static")
    message(FATAL_ERROR
        "VNE_SCENE_STANDALONE_INSTALL requires VNE_SCENE_LIB_TYPE=shared "
        "(PIC-static internal deps are linked into libvnescene). "
        "For static libraries use VNE_SCENE_STANDALONE_INSTALL=OFF so dependency "
        "archives install and consumers link them explicitly.")
endif()
get_property(_vnescene_shared_supported GLOBAL PROPERTY TARGET_SUPPORTS_SHARED_LIBS)
if(VNE_SCENE_STANDALONE_INSTALL AND NOT _vnescene_shared_supported)
    message(FATAL_ERROR
        "VNE_SCENE_STANDALONE_INSTALL needs a platform with shared libraries. "
        "On ${VNE_TARGET_PLATFORM}, CMake builds static archives instead, so vnemath and "
        "vnelogging would be missing from the package. "
        "Use VNE_SCENE_LIB_TYPE=static and VNE_SCENE_STANDALONE_INSTALL=OFF.")
endif()
option(ENABLE_DOXYGEN "Enable Doxygen documentation builds" OFF)
option(ENABLE_COVERAGE "Enable code coverage reporting" OFF)
option(ENABLE_ASAN "Enable AddressSanitizer + UndefinedBehaviorSanitizer (Clang/GCC, Linux/macOS only)" OFF)
option(WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

#==============================================================================
# Incompatible options: coverage and ASan/UBSan must not both be enabled
# (--coverage + -fsanitize=... together produce noisy/incorrect results).
#==============================================================================
if(ENABLE_COVERAGE AND ENABLE_ASAN)
    message(FATAL_ERROR
        "ENABLE_COVERAGE and ENABLE_ASAN cannot both be ON. "
        "Choose one: coverage (gcov/lcov) or ASan/UBSan. "
        "Reconfigure with -DENABLE_COVERAGE=OFF or -DENABLE_ASAN=OFF.")
endif()

#==============================================================================
# Coverage Support (gcov/lcov for CI; .gcda files generated when tests run)
#==============================================================================
if(ENABLE_COVERAGE)
    include(FindCoverage OPTIONAL)
    # Ensure coverage flags are applied (GCC/Clang) so .gcda files are emitted
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang")
        set(CMAKE_C_FLAGS "${CMAKE_C_FLAGS} --coverage")
        set(CMAKE_CXX_FLAGS "${CMAKE_CXX_FLAGS} --coverage")
        set(CMAKE_EXE_LINKER_FLAGS "${CMAKE_EXE_LINKER_FLAGS} --coverage")
    endif()
endif()

#==============================================================================
# AddressSanitizer + UndefinedBehaviorSanitizer
# Linux/macOS only; incompatible with coverage (--coverage + ASan = noise).
#==============================================================================
if(ENABLE_ASAN)
    if(CMAKE_C_COMPILER_ID MATCHES "GNU|Clang" AND NOT WIN32)
        add_compile_options(-fsanitize=address,undefined -fno-omit-frame-pointer)
        add_link_options(-fsanitize=address,undefined)
    else()
        message(WARNING "ENABLE_ASAN is only supported with GCC/Clang on Linux/macOS — ignoring.")
    endif()
endif()

if(VNE_SCENE_CI)
    # CI enables tests by default, but allow explicit -DVNE_SCENE_TESTS=OFF to override
    # (e.g. iOS/Android cross-compile builds: Xcode requires bundle ID for test targets).
    if(NOT DEFINED VNE_SCENE_TESTS OR VNE_SCENE_TESTS)
        set(VNE_SCENE_TESTS ON CACHE BOOL "" FORCE)
    endif()
    set(VNE_SCENE_EXAMPLES OFF CACHE BOOL "" FORCE)
    message(STATUS "VneScene: CI build -> VNE_SCENE_TESTS=${VNE_SCENE_TESTS}, VNE_SCENE_EXAMPLES=OFF")
elseif(VNE_SCENE_DEV)
    set(VNE_SCENE_TESTS ON CACHE BOOL "" FORCE)
    set(VNE_SCENE_EXAMPLES ON CACHE BOOL "" FORCE)
    message(STATUS "VneScene: DEV build -> VNE_SCENE_TESTS=ON, VNE_SCENE_EXAMPLES=ON")
endif()

#==============================================================================
# Compiler Warnings
#==============================================================================
add_library(SceneWarnings INTERFACE)
include(ProjectWarnings)
set_project_warnings(SceneWarnings)
add_library(vne::scene::Warnings ALIAS SceneWarnings)

#==============================================================================
# Build Settings Interface Library
#==============================================================================
add_library(SceneBuildSettings INTERFACE)
target_compile_features(SceneBuildSettings INTERFACE cxx_std_20)
add_library(vne::scene::BuildSettings ALIAS SceneBuildSettings)

if(CMAKE_BUILD_TYPE MATCHES Debug)
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_BUILD_TYPE_DEBUG VNE_DEVELOPER_BUILD)
elseif(CMAKE_BUILD_TYPE MATCHES Release)
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_BUILD_TYPE_RELEASE)
elseif(CMAKE_BUILD_TYPE MATCHES RelWithDebInfo)
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_BUILD_TYPE_RELWITHDEBINFO)
elseif(CMAKE_BUILD_TYPE MATCHES MinSizeRel)
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_BUILD_TYPE_MINSIZEREL)
endif()

if(VNE_TARGET_PLATFORM STREQUAL "Windows")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_WIN)
elseif(VNE_TARGET_PLATFORM STREQUAL "Linux")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_LINUX)
elseif(VNE_TARGET_PLATFORM STREQUAL "macOS")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_MACOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "iOS")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_IOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "visionOS")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_VISIONOS)
elseif(VNE_TARGET_PLATFORM STREQUAL "Android")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_ANDROID)
elseif(VNE_TARGET_PLATFORM STREQUAL "Web")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_PLATFORM_WEB)
endif()

#==============================================================================
# Add Library
#==============================================================================
add_subdirectory(src)

#==============================================================================
# Tests and examples (CTest needs enable_testing before add_test in either tree)
#==============================================================================
if(VNE_SCENE_TESTS OR VNE_SCENE_EXAMPLES)
    enable_testing()
endif()
if(VNE_SCENE_TESTS)
    add_subdirectory(tests)
endif()
if(VNE_SCENE_EXAMPLES)
    add_subdirectory(examples)
endif()

#==============================================================================
# Documentation
#==============================================================================
if(ENABLE_DOXYGEN)
    find_package(Doxygen QUIET OPTIONAL_COMPONENTS dot)
    if(Doxygen_FOUND)
        set(DOXYGEN_IN ${PROJECT_SOURCE_DIR}/docs/doxyfile.in)
        set(DOXYGEN_OUT ${CMAKE_BINARY_DIR}/doxyfile)
        set(DOXYGEN_HAVE_DOT ${DOXYGEN_DOT_FOUND})
        configure_file(${DOXYGEN_IN} ${DOXYGEN_OUT} @ONLY)
        add_custom_target(vnescene_doc_doxygen ALL
            COMMAND ${DOXYGEN_EXECUTABLE} ${DOXYGEN_OUT}
            WORKING_DIRECTORY ${CMAKE_BINARY_DIR}
            COMMENT "Generating API documentation with Doxygen"
            VERBATIM
        )
        message(STATUS "Doxygen target: vnescene_doc_doxygen")
    else()
        message(STATUS "Doxygen not found. Install doxygen to build documentation.")
    endif()
endif()

#==============================================================================
# Installation
# Use COMPONENT vnescene so that `cmake --install . --component vnescene`
# installs only this project’s rules. With VNE_SCENE_STANDALONE_INSTALL, dep
# install() is skipped and math/common headers are installed here.
#
# find_package(VneScene) uses the generated FindVneScene.cmake (MODULE mode).
# Set CMAKE_PREFIX_PATH to the install prefix, and CMAKE_MODULE_PATH to
# include ${CMAKE_INSTALL_PREFIX}/lib/cmake/VneScene for discovery.
#==============================================================================
include(GNUInstallDirs)

# Definitions the installed headers need (same as the in-tree target's interface).
set(FIND_VNESCENE_COMPILE_DEFINITIONS "")
if(VNE_SCENE_LIB_TYPE STREQUAL "shared")
    list(APPEND FIND_VNESCENE_COMPILE_DEFINITIONS VNE_SCENE_DLL)
endif()
if(VNE_SCENE_STANDALONE_INSTALL)
    set(FIND_VNESCENE_STANDALONE ON)
    list(APPEND FIND_VNESCENE_COMPILE_DEFINITIONS VNE_MATH_DLL)
    # No vne::math target in a standalone package, so carry what vnemath publishes for its headers.
    get_target_property(_vnescene_math_definitions vne::math INTERFACE_COMPILE_DEFINITIONS)
    if(_vnescene_math_definitions)
        list(APPEND FIND_VNESCENE_COMPILE_DEFINITIONS ${_vnescene_math_definitions})
    endif()
else()
    set(FIND_VNESCENE_STANDALONE OFF)
endif()
configure_file(
    "${PROJECT_SOURCE_DIR}/cmake/FindVneScene.cmake.in"
    "${CMAKE_BINARY_DIR}/FindVneScene.cmake"
    @ONLY
)

install(TARGETS vnescene SceneWarnings SceneBuildSettings
    LIBRARY DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnescene
    ARCHIVE DESTINATION ${CMAKE_INSTALL_LIBDIR} COMPONENT vnescene
    RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR} COMPONENT vnescene
    INCLUDES DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}
)
install(DIRECTORY include/vertexnova/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova
    COMPONENT vnescene
    FILES_MATCHING PATTERN "*.h")
install(DIRECTORY src/vertexnova/ DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova
    COMPONENT vnescene
    FILES_MATCHING PATTERN "*.h")
install(FILES ${CMAKE_BINARY_DIR}/config.h DESTINATION ${CMAKE_INSTALL_INCLUDEDIR}/vertexnova/scene
    COMPONENT vnescene)

if(VNE_SCENE_STANDALONE_INSTALL)
    if(_VNE_VNEMATH_SOURCE_ROOT)
        install(DIRECTORY "${_VNE_VNEMATH_SOURCE_ROOT}/include/vertexnova/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/vertexnova"
            COMPONENT vnescene
            FILES_MATCHING PATTERN "*.h")
        install(DIRECTORY "${_VNE_VNEMATH_SOURCE_ROOT}/src/vertexnova/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/vertexnova"
            COMPONENT vnescene
            FILES_MATCHING PATTERN "*.h")
    endif()
    if(EXISTS "${VNE_DEPS_INTERNAL_DIR}/vnecommon/include/")
        install(DIRECTORY "${VNE_DEPS_INTERNAL_DIR}/vnecommon/include/"
            DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}"
            COMPONENT vnescene)
    endif()
endif()

install(FILES "${CMAKE_BINARY_DIR}/FindVneScene.cmake"
    DESTINATION ${CMAKE_INSTALL_LIBDIR}/cmake/VneScene
    COMPONENT vnescene
)

# Root metadata (optional; release tarballs / local prefix install)
if(EXISTS "${PROJECT_SOURCE_DIR}/LICENSE")
    install(FILES "${PROJECT_SOURCE_DIR}/LICENSE" DESTINATION .
        COMPONENT vnescene)
endif()
if(EXISTS "${PROJECT_SOURCE_DIR}/CHANGELOG.md")
    install(FILES "${PROJECT_SOURCE_DIR}/CHANGELOG.md" DESTINATION .
        COMPONENT vnescene)
endif()
