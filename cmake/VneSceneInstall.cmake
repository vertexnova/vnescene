#==============================================================================
# Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
# Licensed under the Apache License, Version 2.0 (the "License")
#
# Author:    Ajeet Singh Yadav
# Created:   December 2026
#
# Autodoc:   yes
#==============================================================================

# Install rules and the generated FindVneScene.cmake.
#
# Everything uses COMPONENT vnescene, so `cmake --install . --component vnescene` installs only this project's
# rules. With VNE_SCENE_STANDALONE_INSTALL the deps install nothing, and their headers are installed here.
# find_package(VneScene) uses FindVneScene.cmake (MODULE mode): set CMAKE_PREFIX_PATH to the install prefix and add
# <prefix>/lib/cmake/VneScene to CMAKE_MODULE_PATH.
#
# Reads:  VNE_SCENE_LIB_TYPE, VNE_SCENE_STANDALONE_INSTALL, VNE_SCENE_VNEMATH_SOURCE_DIR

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
    install(DIRECTORY
            "${VNE_SCENE_VNEMATH_SOURCE_DIR}/include/vertexnova/"
            "${VNE_SCENE_VNEMATH_SOURCE_DIR}/src/vertexnova/"
        DESTINATION "${CMAKE_INSTALL_INCLUDEDIR}/vertexnova"
        COMPONENT vnescene
        FILES_MATCHING PATTERN "*.h")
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

# Root metadata (release tarballs / local prefix install).
foreach(_vnescene_file IN ITEMS LICENSE CHANGELOG.md)
    if(EXISTS "${PROJECT_SOURCE_DIR}/${_vnescene_file}")
        install(FILES "${PROJECT_SOURCE_DIR}/${_vnescene_file}" DESTINATION . COMPONENT vnescene)
    endif()
endforeach()
