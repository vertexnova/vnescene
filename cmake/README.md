# vnescene CMake modules

Project-specific CMake helpers for [vnescene](../README.md). The shared VertexNova modules (`ProjectSetup`, `ProjectWarnings`, `VneUseDep`, ...) live in the [vnecmake](vnecmake/README.md) submodule under `cmake/vnecmake/modules/`.

## Include order

The root `CMakeLists.txt` sets up the project and paths, then loads the modules in this order. Each module uses only what the modules before it set.

```text
project(vnescene), paths, ProjectSetup
  -> VneSceneOptions           options, library type, standalone install, DEV / CI presets
  -> VneScenePlatform          VNE_TARGET_PLATFORM, VNE_PLATFORM_*
  -> VneSceneDeps              vnecommon, vnelogging, vnemath
  -> VneSceneInstrumentation   coverage and sanitizers
  -> VneSceneTargetHelpers     SceneWarnings, SceneBuildSettings
  -> config.h, src/, tests/, examples/
  -> VneSceneDocs              vnescene_doc_doxygen
  -> VneSceneInstall           install rules and FindVneScene.cmake
```

`FindVneScene.cmake.in` is the template for the installed find module.

## Targets

| Target | Alias |
|--------|-------|
| `vnescene` | `vne::scene` |
| `SceneWarnings` | `vne::scene::Warnings` |
| `SceneBuildSettings` | `vne::scene::BuildSettings` |

[src/CMakeLists.txt](../src/CMakeLists.txt) lists each header next to the sources of its area. To add a file, add it to that area's list.

## Cache options

| Option | Default | Description |
|--------|---------|-------------|
| `VNE_SCENE_LIB_TYPE` | `shared` | `static` or `shared`; vnelogging and vnemath follow it. |
| `VNE_SCENE_DEV` | ON when top-level | Forces tests and examples ON. |
| `VNE_SCENE_CI` | OFF | Forces `VNE_SCENE_DEV` and examples OFF; tests default ON. |
| `VNE_SCENE_TESTS` | ON when top-level or CI | GoogleTest suite. |
| `VNE_SCENE_EXAMPLES` | OFF | Example programs. |
| `VNE_SCENE_STANDALONE_INSTALL` | OFF | Bundles vnemath and vnelogging into a shared libvnescene. |
| `ENABLE_DOXYGEN` | OFF | Adds `vnescene_doc_doxygen`. |
| `ENABLE_COVERAGE` | OFF | gcov/lcov instrumentation. |
| `ENABLE_ASAN` | OFF | AddressSanitizer + UBSan (GCC/Clang, not Windows). |
| `WARNINGS_AS_ERRORS` | OFF | Treats warnings as errors. |

Other input: `VNE_TARGET_PLATFORM`.

## Stable names

vneinteraction, vnetestbed, vnegfx and vnerhi add vnescene as a subproject and use its options, targets and aliases. Keep these names unchanged.
