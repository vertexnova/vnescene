#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Interface libraries used by the vnescene target.
#
# Defines:
#   SceneWarnings       (alias vne::scene::Warnings)       warning flags
#   SceneBuildSettings  (alias vne::scene::BuildSettings)  C++20, build type and platform definitions
#
# Reads:  VNE_PLATFORM_DEFINITION, WARNINGS_AS_ERRORS

add_library(SceneWarnings INTERFACE)
include(ProjectWarnings)
set_project_warnings(SceneWarnings)
add_library(vne::scene::Warnings ALIAS SceneWarnings)

add_library(SceneBuildSettings INTERFACE)
target_compile_features(SceneBuildSettings INTERFACE cxx_std_20)
target_compile_definitions(SceneBuildSettings INTERFACE ${VNE_PLATFORM_DEFINITION})
if(CMAKE_BUILD_TYPE MATCHES "^(Debug|Release|RelWithDebInfo|MinSizeRel)$")
    string(TOUPPER "VNE_BUILD_TYPE_${CMAKE_BUILD_TYPE}" _vnescene_build_type_definition)
    target_compile_definitions(SceneBuildSettings INTERFACE ${_vnescene_build_type_definition})
endif()
if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    target_compile_definitions(SceneBuildSettings INTERFACE VNE_DEVELOPER_BUILD)
endif()
add_library(vne::scene::BuildSettings ALIAS SceneBuildSettings)
