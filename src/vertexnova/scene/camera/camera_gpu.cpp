/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 *
 * Author:    Ajeet Singh Yadav
 * Created:   February 2026
 *
 * Autodoc:   yes
 * ----------------------------------------------------------------------
 */

#include "vertexnova/scene/camera/camera_gpu.h"
#include "vertexnova/scene/camera/camera.h"
#include <vertexnova/math/core/core.h>

namespace vne::scene {

namespace {

[[nodiscard]] Float4 toFloat4(const vne::math::Vec4f& v) noexcept {
    return Float4{v.x(), v.y(), v.z(), v.w()};
}

[[nodiscard]] Float4 toFloat4(const vne::math::Vec3f& v, float w) noexcept {
    return Float4{v.x(), v.y(), v.z(), w};
}

void copyMat4ToFloat4Columns(const vne::math::Mat4f& m, Float4& c0, Float4& c1, Float4& c2, Float4& c3) noexcept {
    c0 = toFloat4(m.getColumn(0));
    c1 = toFloat4(m.getColumn(1));
    c2 = toFloat4(m.getColumn(2));
    c3 = toFloat4(m.getColumn(3));
}

}  // namespace

CameraGpu makeCameraGpuFromMatricesAndParams(const vne::math::Mat4f& view,
                                             const vne::math::Mat4f& proj,
                                             const vne::math::Mat4f& view_proj,
                                             const vne::math::Vec3f& position,
                                             float near_plane,
                                             float far_plane,
                                             float viewport_width,
                                             float viewport_height) noexcept {
    CameraGpu out{};
    copyMat4ToFloat4Columns(view, out.view_col0, out.view_col1, out.view_col2, out.view_col3);
    copyMat4ToFloat4Columns(proj, out.proj_col0, out.proj_col1, out.proj_col2, out.proj_col3);
    copyMat4ToFloat4Columns(view_proj, out.view_proj_col0, out.view_proj_col1, out.view_proj_col2, out.view_proj_col3);
    out.position_near = toFloat4(position, near_plane);
    out.far_viewport = Float4{far_plane, viewport_width, viewport_height, 0.0f};
    return out;
}

CameraGpu makeCameraGpuFromMatricesAndParams(const vne::math::Mat4f& view,
                                             const vne::math::Mat4f& proj,
                                             const vne::math::Mat4f& view_proj,
                                             const vne::math::Vec3f& position,
                                             float near_plane,
                                             float far_plane,
                                             float viewport_width,
                                             float viewport_height,
                                             const vne::math::Vec3f& forward_dir,
                                             const vne::math::Vec3f& right_dir,
                                             const vne::math::Vec3f& up_dir) noexcept {
    CameraGpu out = makeCameraGpuFromMatricesAndParams(view,
                                                       proj,
                                                       view_proj,
                                                       position,
                                                       near_plane,
                                                       far_plane,
                                                       viewport_width,
                                                       viewport_height);
    out.forward_dir = toFloat4(forward_dir, 0.0f);
    out.right_dir = toFloat4(right_dir, 0.0f);
    out.up_dir = toFloat4(up_dir, 0.0f);
    return out;
}

CameraGpu packCameraGpu(const ICamera& camera) noexcept {
    return camera.toGpu();
}

}  // namespace vne::scene
