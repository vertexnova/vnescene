#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Internal dependencies. Each one is taken from the parent project when it already defines the target.
#   vnecommon    deps/internal
#   vnelogging   deps/internal
#   vnemath      deps/internal, then deps/external, then ../vnemath, then find_package(VneMath)
#
# Reads:  VNE_SCENE_LIB_TYPE, VNE_SCENE_STANDALONE_INSTALL, VNE_DEPS_INTERNAL_DIR, VNE_DEPS_EXTERNAL_DIR
# Sets:   VNE_SCENE_VNEMATH_SOURCE_DIR (empty when vnemath came from find_package)

include(VneUseDep)

# Variables set here are scoped to the function, so the subprojects' options see them (CMP0077).
# vnemath writes BUILD_TESTS / BUILD_EXAMPLES back into the cache, so the function puts both cache entries back.
function(_vnescene_add_internal_deps)
    foreach(_var IN ITEMS BUILD_TESTS BUILD_EXAMPLES)
        if(DEFINED CACHE{${_var}})
            set(_cached_${_var} "$CACHE{${_var}}")
        endif()
    endforeach()
    set(BUILD_TESTS OFF)
    set(BUILD_EXAMPLES OFF)
    set(VNE_MATH_TESTS OFF)

    vne_use_dep(TARGET vne::common SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnecommon"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnecommon")

    # vnelogging and vnemath follow vnescene's library type (they ask parents to do this through the cache): a
    # shared vnescene cannot link non-PIC archives, and a static one (iOS) must not pull in dylibs that need
    # signing. A standalone install folds static PIC copies into the shared libvnescene.
    set(_lib_type ${VNE_SCENE_LIB_TYPE})
    if(VNE_SCENE_STANDALONE_INSTALL)
        set(_lib_type static)
    endif()
    set(VNE_LOGGING_LIB_TYPE ${_lib_type} CACHE STRING "VneLogging library type (set by vnescene)" FORCE)
    set(VNE_MATH_LIB_TYPE ${_lib_type} CACHE STRING "VneMath library type (set by vnescene)" FORCE)

    vne_use_dep(TARGET vne::logging SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnelogging"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnelogging")

    if(VNE_SCENE_STANDALONE_INSTALL)
        # vnemath's headers are part of this package, also for `cmake --install . --component vnescene`.
        set(CMAKE_INSTALL_DEFAULT_COMPONENT_NAME vnescene)
    endif()
    vne_use_dep(TARGET vne::math SUBDIR "${VNE_DEPS_INTERNAL_DIR}/vnemath"
        BINARY_DIR "${CMAKE_BINARY_DIR}/deps/internal/vnemath")
    if(NOT TARGET vne::math)
        vne_use_dep(TARGET vne::math SUBDIR "${VNE_DEPS_EXTERNAL_DIR}/vnemath"
            BINARY_DIR "${CMAKE_BINARY_DIR}/deps/external/vnemath")
    endif()
    if(NOT TARGET vne::math)
        vne_use_dep(TARGET vne::math SUBDIR "${PROJECT_SOURCE_DIR}/../vnemath"
            BINARY_DIR "${CMAKE_BINARY_DIR}/vnemath")
    endif()

    foreach(_var IN ITEMS BUILD_TESTS BUILD_EXAMPLES)
        if(DEFINED _cached_${_var})
            set(${_var} "${_cached_${_var}}" CACHE BOOL "" FORCE)
        else()
            unset(${_var} CACHE)
        endif()
    endforeach()
endfunction()
_vnescene_add_internal_deps()

# Outside the function, so the variables find_package sets stay visible.
if(NOT TARGET vne::math)
    find_package(VneMath REQUIRED)
endif()

set(VNE_SCENE_VNEMATH_SOURCE_DIR "")
foreach(_vnemath_dir IN ITEMS
        "${VNE_DEPS_INTERNAL_DIR}/vnemath" "${VNE_DEPS_EXTERNAL_DIR}/vnemath" "${PROJECT_SOURCE_DIR}/../vnemath")
    if(EXISTS "${_vnemath_dir}/CMakeLists.txt")
        get_filename_component(VNE_SCENE_VNEMATH_SOURCE_DIR "${_vnemath_dir}" ABSOLUTE)
        break()
    endif()
endforeach()

# =============================================================================
# Standalone install: prepare the bundled libraries
# =============================================================================
if(VNE_SCENE_STANDALONE_INSTALL)
    if(NOT VNE_SCENE_VNEMATH_SOURCE_DIR)
        message(FATAL_ERROR
            "VNE_SCENE_STANDALONE_INSTALL requires a vnemath source tree under deps/internal/vnemath, "
            "deps/external/vnemath or ../vnemath; find_package(VneMath) cannot produce a standalone bundle.")
    endif()
    # ELF/macOS: PIC static archives, so they can be linked into the shared libvnescene.
    foreach(_alias IN ITEMS vne::math vne::logging)
        if(TARGET ${_alias})
            get_target_property(_real ${_alias} ALIASED_TARGET)
            if(_real)
                set_target_properties(${_real} PROPERTIES POSITION_INDEPENDENT_CODE ON)
            endif()
        endif()
    endforeach()
    # Windows: libvnescene exports the vnemath API that it bundles (see src/CMakeLists.txt).
    get_target_property(_vnemath_target vne::math ALIASED_TARGET)
    if(_vnemath_target)
        target_compile_definitions(${_vnemath_target} PRIVATE VNE_MATH_BUILDING_DLL)
    endif()
endif()
