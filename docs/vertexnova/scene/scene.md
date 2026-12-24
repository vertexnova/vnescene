# Scene Module

## Overview

The Scene module provides cameras, lights, and scene state building blocks for VertexNova. It does not implement ECS, rendering, or input; it focuses on view (cameras) and lighting data with GPU-friendly packing for use by a renderer or viewer.

![System Context](diagrams/context.png)

**Figure 1: Context Diagram**

| Element | Description |
|---------|-------------|
| C++ Application | Developer/user code that creates cameras, lights, and a `SceneState`, then drives the render loop |
| VneScene | Scene library; manages pose, projection, light parameters, GPU packing, and scene state |
| GPU / Renderer | Consumes `CameraGpu` and `LightGpu` packed structs uploaded by the application |
| vnemath | Required dependency; provides matrices, vectors, quaternions, rays, and graphics-API–specific projection utilities |
| vnelogging | Required dependency; provides `VNE_LOG_*` macros used internally for lifecycle and degenerate-input diagnostics |

**Key characteristics:**

- **Cameras**: Perspective and orthographic cameras with quaternion-native pose, lazy dirty-flag matrix evaluation, GPU pack layout, `fitToAabb`, `screenToWorldRay`, multi-backend projection (OpenGL, Vulkan, Metal, DirectX, WebGPU), and transform-node sync.
- **Lights**: Ambient, directional, point, and spot lights with a common `LightGpu` layout and optional shadow settings on directional lights.
- **SceneState**: Move-only container holding a single active camera plus a bounded light list; suitable for sandbox and viewer use cases.
- **Handles**: Type-safe generational handles (`CameraId`, `LightId`) for stable identity without raw pointers.

## Architecture

The module follows a layered architecture with a clear interface/implementation split:

- **Interface Layer** (`ICamera`, `ILight`): polymorphic API consumed by the application and `SceneState`; no implementation details exposed.
- **Base Layer** (`CameraBase`): protected shared mixin providing quaternion pose state, dirty-flag tracking, and `lookAt` / `setTarget` / `setUp` helpers to concrete cameras. Not part of the public polymorphic API.
- **Concrete Layer** (`PerspectiveCamera`, `OrthographicCamera`, `AmbientLight`, `DirectionalLight`, `PointLight`, `SpotLight`): full implementations with projection-specific logic.
- **Utility Layer** (`CameraFactory`, `camera_utils.h`, `camera_transform_adapter.h`, GPU packing): stateless helpers and adapters.
- **State Layer** (`SceneState`, `Environment`): lightweight aggregates managing runtime scene data.

![Component Diagram](diagrams/component.png)

**Figure 2: Component Diagram**

| Component | Description |
|-----------|-------------|
| Camera Module | `ICamera`, `CameraBase`, `PerspectiveCamera`, `OrthographicCamera`, `CameraFactory`, `camera_utils.h`, `camera_transform_adapter.h` |
| Light Module | `ILight`, `AmbientLight`, `DirectionalLight`, `PointLight`, `SpotLight`, `ShadowSettings` |
| Scene State | `SceneState` (active camera + bounded light list), `Environment` (exposure, gamma, clear color, HDRI id) |
| GPU Pack Layer | `CameraGpu` (view/proj/VP matrices, position, clip planes, directions), `LightGpu` (color, range, direction, type flags) |
| Handle | `Handle<Tag>` (32-bit slot + 32-bit generation), `CameraId`, `LightId` |

![Class Diagram](diagrams/class.png)

**Figure 3: Class Diagram**

| Element | Description |
|---------|-------------|
| `ICamera` | Abstract camera interface; view/projection/VP matrices, quaternion pose, clip planes, resize, `lookAt`, scene scale, GPU pack |
| `CameraBase` | Protected mixin; stores `orientation_` (Quatf camera-to-world), `position_`, `look_distance_`, `up_hint_`; implements dirty-flag lazy evaluation |
| `PerspectiveCamera` | Perspective projection; FOV, aspect ratio or explicit width×height; translation helpers (`moveForward`, `moveRight`, `moveUp`) |
| `OrthographicCamera` | Orthographic projection; explicit LRTB bounds or width×height form; `setBounds`, `resize`, `getAspectRatio` |
| `CameraFactory` | Static factory; `createPerspective` / `createOrthographic` from typed or base `CameraParameters` |
| `ILight` | Abstract light interface; color, intensity, position/direction, enabled flag, `toGpu`, `update` |
| `AmbientLight` | Uniform ambient light; color and intensity only |
| `DirectionalLight` | Infinite directional light; normalized direction, optional shadow settings (`ShadowSettings`) |
| `PointLight` | Omnidirectional point light; position and range |
| `SpotLight` | Cone-shaped spot light; position, direction, inner/outer angle, range |
| `SceneState` | Move-only scene container; one active `ICamera`, bounded `vector<shared_ptr<ILight>>` with FIFO trim |
| `Environment` | Data-only environment settings; exposure, gamma, clear color, optional HDRI asset id |
| `Handle<Tag>` | 32-bit slot + 32-bit generation generational handle; `CameraId` and `LightId` are distinct instantiations |
| `CameraGpu` | GPU-ready packed camera struct; view, projection, VP (= **P*V**), position, clip planes, forward/right/up directions |
| `LightGpu` | GPU-ready packed light struct; `color_intensity`, `position_range`, `direction_inner_cos`, `misc` (type, enabled, outer cos) |

## Key Components

### Cameras

#### `ICamera`

Abstract base class defining the full camera interface. All operations are `noexcept`; degenerate inputs (zero vectors, coincident eye/target, out-of-range values) are handled by graceful fallbacks with diagnostic warnings where appropriate in the implementations.

**Key Methods:**

- `getPosition()` / `setPosition(pos)`: camera eye in world space
- `getTarget()` / `setTarget(target)`: derived look-at point (from orientation + look distance); setTarget recomputes orientation. Calling `setTarget` and then `setPosition` leaves the camera rotated; use `lookAt` to change both
- `getUp()` / `setUp(up)`: stored up hint; re-derives orientation for the current forward direction
- `getOrientation()`: camera-to-world rotation as `Quatf`; `getZAxis()` = back (+Z), `getYAxis()` = orthonormal up
- `setOrientationView(pos, orientation)`: atomic pose setter via quaternion; skips projection recompute
- `getForwardDir()` / `getRightDir()` / `getUpDir()`: orthonormal camera basis vectors derived from orientation
- `lookAt(pos, target, up)`: atomic three-parameter pose setter; marks view dirty once
- `lookAt(target, up)`: keeps current position, updates look direction
- `getViewMatrix()` / `getProjectionMatrix()` / `getViewProjectionMatrix()`: lazy-evaluated cached matrices (`getViewProjectionMatrix()` returns **projection * view**, i.e. P*V / clip-from-world)
- `updateViewMatrix()` / `updateProjectionMatrix()` / `updateMatrices()`: force recompute
- `resize(width, height)`: updates aspect ratio (perspective; ignored if either size is <= 0) or ortho bounds in world units; recomputes projection
- `setClipPlanes(near, far)` / `getNearPlane()` / `getFarPlane()`: clip plane management with minimum enforcement
- `getSceneScale()` / `setSceneScale(scale)`: XY view-space zoom factor (default 1.0); clamped to `[1e-4f, +inf)`
- `setGraphicsApi(api)` / `getGraphicsApi()`: selects the clip depth range (OpenGL `[-1,1]`, all others `[0,1]`). World and view space are right-handed for every API, and no projection flips Y
- `getClipToScreenMatrix(width, height)`: NDC→screen transform for the chosen API
- `getCameraType()`: returns `CameraType::ePerspective` or `CameraType::eOrthographic`
- `toGpu()`: packs all camera state into a `CameraGpu` struct

#### `CameraBase`

Protected shared base (not part of the public polymorphic API) providing:

- Pose state: `orientation_` (Quatf camera-to-world), `position_`, `look_distance_`, `up_hint_`
- Dirty flags: `view_matrix_dirty_`, `projection_matrix_dirty_`, `vp_matrix_dirty_`
- `lookAtImpl(pos, target, up)` / `lookAtImpl(target, up)`: shared implementation using `resolveBackUnitAndLookDistance` + `orientationFromPosBack`
- `setTargetImpl` / `setUpImpl`: individual pose component setters
- `forwardDirImpl` / `rightDirImpl` / `upDirImpl`: basis vector helpers
- `viewFromQuaternion(scene_scale)`: builds the right-handed view matrix from quaternion + scene_scale factor

**Design note:** Dirty-flag lazy evaluation uses `mutable` caches that `const` getters refresh on demand. This is intentionally single-threaded: even concurrent reads need external synchronization unless `updateMatrices()` was called after the last change.

#### `PerspectiveCamera`

Perspective camera with FOV-based projection.

**Additional Methods:**

- `getFieldOfView()` / `setFieldOfView(fov_deg)`: vertical FOV in degrees; clamped to `[1.0, 179.0]`
- `getAspectRatio()`: width / height
- `getWidth()` / `getHeight()`: stored viewport dimensions (set via `resize`)
- `moveForward(delta)` / `moveRight(delta)` / `moveUp(delta)`: position translation along camera axes
- Orbital inspection (yaw/pitch around a pivot while preserving look distance) is not a dedicated API; compose `lookAt`, `setOrientationView`, `getTarget()`, and quaternion helpers from vnemath in application code.

#### `OrthographicCamera`

Orthographic camera with explicit bounds projection.

**Additional Methods:**

- `setLeft(l)` / `setRight(r)` / `setBottom(b)` / `setTop(t)`: individual bound setters
- `setBounds(l, r, b, t, near, far)`: atomic full-bounds setter with degenerate-input guards
- `resize(width, height)`: recomputes symmetric LRTB from `[-w/2, w/2, -h/2, h/2]`
- `getAspectRatio()`: `(right - left) / (top - bottom)`

#### `CameraFactory`

Static factory for creating cameras via parameters.

**Methods:**

- `createPerspective(PerspectiveCameraParameters)`: returns `shared_ptr<PerspectiveCamera>`
- `createOrthographic(OrthographicCameraParameters)`: returns `shared_ptr<OrthographicCamera>`
- `create(CameraParameters)`: creates by `CameraType` enum; falls back to defaults if `dynamic_cast` fails (logged as WARN)

#### Camera Utilities (`camera_utils.h`)

| Function | Description |
|----------|-------------|
| `buildFrustum(cam)` | World-space frustum for culling; correct for both clip depth ranges |
| `fitToAabb(cam, aabb, padding)` | Moves perspective camera to see the full AABB (vertical and horizontal FOV) and targets its center; extends near/far planes when they would clip it |
| `project(cam, world_pos, viewport_w, viewport_h)` | Projects world point to screen pixel coordinates |
| `screenToWorldRay(cam, screen_x, screen_y, viewport_w, viewport_h)` | Generates a world-space ray from screen coordinates; starts at the eye (perspective) or on the near plane (orthographic) |

#### Camera Transform Adapter (`camera_transform_adapter.h`)

| Function | Description |
|----------|-------------|
| `syncCameraFromTransformNode(cam, node)` | Reads node's world matrix and sets camera position + orientation; forward = `-col2.normalized()` (right-handed). Keeps the look distance |
| `syncTransformNodeFromCamera(node, cam)` | Sets the node's local transform so that its world matrix equals the camera pose, also under a parent; scene scale is not written |

### Lights

#### `ILight`

Abstract base class defining the light interface.

**Key Methods:**

- `getColor()` / `setColor(color)`: RGB light color
- `getIntensity()` / `setIntensity(intensity)`: clamped to `[0, +inf)`
- `getPosition()` / `setPosition(pos)`: world-space position (unused for ambient and directional)
- `getDirection()` / `setDirection(dir)`: normalized direction; near-zero vectors fall back to `(0,-1,0)`
- `isEnabled()` / `setEnabled(enabled)`: on/off toggle; packed into `LightGpu.misc.y`
- `getLightType()`: returns `LightType` enum (`eAmbient`, `eDirectional`, `ePoint`, `eSpot`)
- `getName()` / `setName(name)`: diagnostic label
- `update(delta_time)`: per-frame update hook
- `toGpu()`: packs light state into a `LightGpu` struct

#### Light GPU Layout (`LightGpu`)

All four light types share the same `LightGpu` struct packed into four `Float4` fields:

| Field | Contents |
|-------|---------|
| `color_intensity` | `(r, g, b, intensity)` |
| `position_range` | `(px, py, pz, range)` — range=0 for ambient/directional |
| `direction_inner_cos` | `(dx, dy, dz, cos(inner_angle))` — angles are half-angles from the axis; inner_cos=0 for non-spot |
| `misc` | `(type, enabled, outer_cos, 0)` — type: 0=Ambient, 1=Directional, 2=Point, 3=Spot |

#### Shadow Settings (`ShadowSettings`)

Every light stores a `ShadowSettings` (`getShadowSettings()` / `setShadowSettings()`). `DirectionalLight` limits the values to valid ranges and adds individual setters:

| Method | Description |
|--------|-------------|
| `setShadowCasting(bool)` | Enable/disable shadow map generation |
| `setShadowMapSize(uint32_t)` | Shadow map resolution; rounded up to next power of 2 |
| `setShadowBias(float)` | Depth bias; clamped to `[0, +inf)` |
| `setShadowFarPlane(float)` | Far plane for shadow frustum; clamped to minimum 0.1 |

### Scene State and Environment

#### `SceneState`

Move-only container for runtime scene data.

**Methods:**

| Method | Description |
|--------|-------------|
| `setActiveCamera(shared_ptr<ICamera>)` | Set or clear the active camera |
| `getActiveCamera()` | Returns `shared_ptr<ICamera>` (may be null) |
| `hasActiveCamera()` | True if active camera is set |
| `addLight(shared_ptr<ILight>)` | Append a light; null lights are silently ignored (logged as WARN) |
| `removeLight(shared_ptr<ILight>)` | Remove a specific light |
| `getLights()` | Returns `const vector<shared_ptr<ILight>>&` |
| `setMaxLights(n)` | Set cap; FIFO-trims oldest lights when exceeded |
| `getMaxLights()` | Returns current cap |

**Design notes:**
- Move-only: `SceneState` has a deleted copy constructor and copy-assignment.
- `addLight` is O(N) when FIFO trimming fires (vector erase at begin).
- Max-light trimming logs an INFO message with the count of dropped lights.

#### `Environment`

Data-only struct for environment settings (no GPU textures; application manages any HDRI upload).

| Field | Description |
|-------|-------------|
| `exposure` | Linear exposure scale |
| `gamma` | Gamma correction value; must be > 0 |
| `clear_color` | Background clear color, RGB (`Vec3f`) |
| `clear_color_opacity` | Clear color alpha, `[0, 1]` |
| `hdri_asset_id` | Optional asset id for an HDRI background texture |

### Handles

`Handle<Tag>` — 32-bit slot + 32-bit generation generational handle. `CameraId` and `LightId` are distinct template instantiations to prevent cross-type misuse.

- `Handle::Create(slot, gen)` / `Handle::Invalid()`: factory functions
- `Handle::Slot()` / `Handle::Gen()`: component accessors
- `Handle::IsValid()`: returns true if the raw value is not `UINT64_MAX`
- `Handle::Raw()`: packed 64-bit value for storage or comparison

### Umbrella Header

`scene.h` includes the full public API and provides `packLightGpu(ILight)` as a convenience wrapper.

## Logging

All implementation files (`*.cpp`) emit structured log messages through `vne::logging` using per-category names. Logging is a **required** CMake dependency (`vne::logging` linked `PUBLIC`); no logging calls are in hot per-frame paths.

The table lists each `CREATE_VNE_LOGGER_CATEGORY(...)` string, the `src/` file(s) that define it, and what is emitted today at each severity—use it to tune filters (for example only `vnescene.spot_light`). Configure sinks / patterns so category names appear in output. Exact message text may change between releases.

**Log Categories:**

| Category | Source File(s) | What is logged |
|----------|---------------|----------------|
| `vnescene.camera` | `camera_base.cpp`, `camera_factory.cpp` | **Base:** degenerate eye==target (WARN), near-zero back vector (WARN), up parallel to look (WARN). **Factory:** perspective/orthographic creation via factory (INFO); `dynamic_cast` failure for typed parameters (WARN). |
| `vnescene.perspective_camera` | `perspective_camera.cpp` | Construction (INFO); FOV clamp (WARN); empty `resize` (WARN); non-positive `setSceneScale` clamp (WARN). |
| `vnescene.orthographic_camera` | `orthographic_camera.cpp` | Construction (INFO); degenerate `setBounds` (WARN); non-positive `setSceneScale` clamp (WARN). |
| `vnescene.camera.utils` | `camera_utils.cpp` | `fitToAabb`: zero/negative AABB radius or padding skip (WARN). |
| `vnescene.scene` | `scene_state.cpp` | Active camera set/cleared (INFO); null light ignored (WARN); FIFO trim when light limit exceeded or lowered (INFO). |
| `vnescene.directional_light` | `directional_light.cpp` | Construction (INFO); near-zero direction fallback (WARN). |
| `vnescene.point_light` | `point_light.cpp` | Construction (INFO). |
| `vnescene.spot_light` | `spot_light.cpp` | Construction (INFO); near-zero direction fallback (WARN). |
| `vnescene.ambient_light` | `ambient_light.cpp` | Construction (INFO). |

Example programs under `examples/` use category `vnescene.examples` (`examples/common/logging_guard.h`).

**Usage pattern in library code:**

```cpp
#include <vertexnova/logging/logging.h>

namespace {
CREATE_VNE_LOGGER_CATEGORY("vnescene.perspective_camera")
}  // namespace

VNE_LOG_INFO << "PerspectiveCamera \"" << name_ << "\" created (fov=" << fov_ << "deg, aspect=" << aspect_ratio_
             << ", near=" << near_plane_ << ", far=" << far_plane_ << ")";

VNE_LOG_WARN << "PerspectiveCamera \"" << name_ << "\": resize to " << width << "x" << height
             << " is empty, aspect ratio unchanged";
```

## Usage Examples

### Minimal: camera and scene state

```cpp
#include <vertexnova/scene/scene.h>

int main() {
    using namespace vne::scene;
    using namespace vne::math;

    auto camera = CameraFactory::createPerspective(
        PerspectiveCameraParameters(60.0f, 16.0f / 9.0f, 0.1f, 1000.0f));
    camera->lookAt(Vec3f(0.0f, 0.0f, 5.0f), Vec3f(0.0f, 0.0f, 0.0f), Vec3f(0.0f, 1.0f, 0.0f));
    camera->resize(800.0f, 600.0f);

    SceneState state;
    state.setActiveCamera(camera);
    state.addLight(std::make_shared<AmbientLight>(Vec3f(0.2f), 1.0f));

    if (state.hasActiveCamera()) {
        CameraGpu cam_gpu = state.getActiveCamera()->toGpu();
        // ... upload cam_gpu to GPU
    }
    return 0;
}
```

### Quaternion pose

```cpp
#include <vertexnova/scene/scene.h>

using namespace vne::scene;
using namespace vne::math;

// Set pose via quaternion (e.g. imported from an animation or transform node)
Quatf orientation = Quatf::fromAxisAngle(Vec3f(0.0f, 1.0f, 0.0f), degToRad(45.0f));
camera->setOrientationView(Vec3f(3.0f, 2.0f, 3.0f), orientation);

// Read back orthonormal basis
Vec3f forward = camera->getForwardDir();   // -Z in camera space
Vec3f right   = camera->getRightDir();
Vec3f up      = camera->getUpDir();
```

### Multi-backend projection

```cpp
#include <vertexnova/scene/scene.h>
#include <vertexnova/math/core/graphics_api.h>

using namespace vne::scene;
using namespace vne::math;

// Vulkan clip depth [0,1]. Y is not flipped: render with a negative viewport height, or flip Y yourself
camera->setGraphicsApi(GraphicsApi::eVulkan);
Mat4f proj_vk = camera->getProjectionMatrix();

// OpenGL clip depth [-1,1]
camera->setGraphicsApi(GraphicsApi::eOpenGL);
Mat4f proj_gl = camera->getProjectionMatrix();
```

### Fit camera to AABB and screen ray

```cpp
#include <vertexnova/scene/camera/camera_utils.h>

using namespace vne::scene;
using namespace vne::math;

// Fit perspective camera so the entire AABB is in view
fitToAabb(*camera, aabb, 1.1f);  // 10% margin

// Cast a ray from a screen pixel into the scene
auto ray = screenToWorldRay(*camera, mouse_x, mouse_y, 1280.0f, 720.0f);
```

### Lights and GPU packing

```cpp
#include <vertexnova/scene/scene.h>

using namespace vne::scene;
using namespace vne::math;

SceneState state;
state.setMaxLights(8);

auto ambient = std::make_shared<AmbientLight>(Vec3f(1.0f), 0.1f, "ambient");
auto sun = std::make_shared<DirectionalLight>(Vec3f(0.0f, -1.0f, 0.0f), Vec3f(1.0f), 3.0f, "sun");
sun->setShadowCasting(true);
sun->setShadowMapSize(2048);

auto spot = std::make_shared<SpotLight>(
    Vec3f(0.0f, 5.0f, 0.0f), Vec3f(0.0f, -1.0f, 0.0f),
    Vec3f(1.0f, 0.8f, 0.6f), 10.0f, 20.0f, 15.0f, 30.0f, "key_spot");

state.addLight(ambient);
state.addLight(sun);
state.addLight(spot);

// Pack all lights for GPU upload
std::vector<LightGpu> gpu_lights;
for (auto& light : state.getLights()) {
    gpu_lights.push_back(light->toGpu());
}
```

### Camera transform sync

```cpp
#include <vertexnova/scene/camera/camera_transform_adapter.h>

using namespace vne::scene;

// Sync camera pose from a scene graph transform node
syncCameraFromTransformNode(*camera, transform_node);

// Write camera pose back into a transform node
syncTransformNodeFromCamera(transform_node, *camera);
```

See also **examples 01–07** under [`examples/`](../../../examples/README.md).

## Best Practices

### Camera Setup

- Prefer `lookAt(pos, target, up)` for initial placement; use `setOrientationView` when importing quaternion poses from a scene graph or animation.
- Always call `resize(w, h)` when the viewport changes; do not rely on construction-time dimensions if the window can be resized.
- Use `setGraphicsApi` once at startup; mixing APIs within the same frame is not supported.
- `getUp()` returns the stored up **hint**, not the orthonormal basis up — use `getUpDir()` when you need the true camera basis Y.

### Light Management

- `SceneState::addLight` trims from the front of the list (FIFO) when `max_lights` is exceeded — order matters for priority.
- Always call `setEnabled(false)` rather than removing and re-adding a light when toggling visibility; removal is O(N).
- `SpotLight` inner angle must be ≤ outer angle; the constructor and `setInnerOuterAnglesDeg` enforce this automatically.

### GPU Packing

- Call `toGpu()` only when the camera or light state has changed; avoid calling per-vertex or per-draw.
- `CameraGpu` stores the VP matrix pre-multiplied as `projection * view`; use it directly for `gl_Position = vp * model * pos`.

## Testing

Unit tests cover camera construction, matrix correctness, degenerate-input handling, GPU packing, scene state lifecycle, handle operations, and light serialization.

Run tests:

```bash
cmake -B build -DVNE_SCENE_TESTS=ON
cmake --build build
ctest --output-on-failure
```

Or with both tests and examples:

```bash
cmake -B build -DVNE_SCENE_DEV=ON
cmake --build build
ctest --output-on-failure
```

Key test files:

| File | Coverage |
|------|---------|
| `perspective_camera_test.cpp` | FOV clamp, resize, aspect ratio, empty-size guard, scene scale clamp |
| `orthographic_camera_test.cpp` | Bounds, near/far clamp, setBounds degenerate, scene scale clamp |
| `camera_utils_test.cpp` | `fitToAabb` containment and clip planes, `screenToWorldRay`, `buildFrustum` |
| `camera_transform_adapter_test.cpp` | Forward direction correctness, round-trip stability, parented nodes |
| `scene_state_test.cpp` | Move construct/assign, null light guard, FIFO trim |

## Dependencies

| Dependency | Required | Notes |
|------------|----------|-------|
| **vnemath** | Yes | Matrices, vectors, quaternions, rays, graphics-API projection utilities |
| **vnelogging** | Yes | `VNE_LOG_*` macros; linked `PUBLIC` via `if(TARGET vne::logging)` guard in CMake |

## See Also

- [Documentation index](../../README.md) — how to generate API documentation (Doxygen).
- [Examples](../../../examples/README.md) — 01_basic through 07_camera_transform_sync.
- Diagrams — draw.io sources in `diagrams/`: `context.drawio`, `component.drawio`, `class.drawio`.
- [vnelogging](../../../../vnelogging/docs/vertexnova/logging/logging.md) — logging configuration, categories, and pattern reference.
