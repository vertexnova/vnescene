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

#include "vertexnova/scene/camera/orthographic_camera.h"
#include "vertexnova/scene/camera/camera_gpu.h"
#include <vertexnova/logging/logging.h>
#include <vertexnova/math/core/core.h>
#include <vertexnova/math/projection_utils.h>

#include <algorithm>
#include <cmath>
#include <utility>

namespace vne::scene {

using namespace vne::math;

namespace {

constexpr float kHalf = 0.5f;
constexpr float kClipSpaceExtent = 2.0f;  // Width and height of clip space, [-1, 1].
constexpr float kMinFarPlaneOffset = 0.1f;
constexpr float kMinSceneScale = 1e-4f;
constexpr float kMinDimension = 1e-3f;  // Minimum width/height to avoid degenerate projection.

CREATE_VNE_LOGGER_CATEGORY("vnescene.orthographic_camera");

/** Upper bound to project with: @p high, or moved off @p low when the two cannot form a finite projection. */
[[nodiscard]] float separatedBound(float low, float high) noexcept {
    const float extent = high - low;
    if (extent != 0.0f && std::isfinite(kClipSpaceExtent / extent) && std::isfinite((high + low) / extent)) {
        return high;
    }
    // Relative term keeps the offset representable for bounds far from the origin.
    constexpr float kRelativeExtent = 1e-6f;
    return low + std::max(kMinDimension, std::abs(low) * kRelativeExtent);
}

}  // namespace

OrthographicCamera::OrthographicCamera(
    float left, float right, float bottom, float top, float near_plane, float far_plane, std::string name)
    : CameraBase(std::move(name))
    , left_(std::min(left, right - kMinDimension))
    , right_(std::max(right, left + kMinDimension))
    , bottom_(std::min(bottom, top - kMinDimension))
    , top_(std::max(top, bottom + kMinDimension))
    , near_plane_(near_plane)
    , far_plane_(std::max(near_plane + kMinFarPlaneOffset, far_plane)) {
    updateViewMatrixImpl();
    updateProjectionMatrixImpl();
    view_projection_matrix_ = projection_matrix_ * view_matrix_;
    vp_matrix_dirty_ = false;
    VNE_LOG_INFO << "OrthographicCamera \"" << name_ << "\" created (l=" << left_ << ", r=" << right_
                 << ", b=" << bottom_ << ", t=" << top_ << ", near=" << near_plane_ << ", far=" << far_plane_ << ")";
}

OrthographicCamera::OrthographicCamera(float width, float height, float near_plane, float far_plane, std::string name)
    : CameraBase(std::move(name))
    , left_(-std::max(kMinDimension, width) * kHalf)
    , right_(std::max(kMinDimension, width) * kHalf)
    , bottom_(-std::max(kMinDimension, height) * kHalf)
    , top_(std::max(kMinDimension, height) * kHalf)
    , near_plane_(near_plane)
    , far_plane_(std::max(near_plane + kMinFarPlaneOffset, far_plane)) {
    updateViewMatrixImpl();
    updateProjectionMatrixImpl();
    view_projection_matrix_ = projection_matrix_ * view_matrix_;
    vp_matrix_dirty_ = false;
    VNE_LOG_INFO << "OrthographicCamera \"" << name_ << "\" created (" << width << "x" << height
                 << ", near=" << near_plane_ << ", far=" << far_plane_ << ")";
}

Vec3f OrthographicCamera::getPosition() const noexcept {
    return position_;
}

void OrthographicCamera::setPosition(const Vec3f& position) noexcept {
    position_ = position;
    view_matrix_dirty_ = true;
}

Vec3f OrthographicCamera::getTarget() const noexcept {
    return targetImpl();
}

void OrthographicCamera::setTarget(const Vec3f& target) noexcept {
    setTargetImpl(target);
}

Vec3f OrthographicCamera::getUp() const noexcept {
    return up_hint_;
}

void OrthographicCamera::setUp(const Vec3f& up) noexcept {
    setUpImpl(up);
}

Quatf OrthographicCamera::getOrientation() const noexcept {
    return orientation_;
}

void OrthographicCamera::setOrientationView(const Vec3f& position, const Quatf& orientation) noexcept {
    setOrientationViewImpl(position, orientation);
    // Only view changed — skip projection recompute.
    updateViewMatrixImpl();
    view_projection_matrix_ = projection_matrix_ * view_matrix_;
    vp_matrix_dirty_ = false;
}

Vec3f OrthographicCamera::getForwardDir() const noexcept {
    return forwardDirImpl();
}

Vec3f OrthographicCamera::getRightDir() const noexcept {
    return rightDirImpl();
}

Vec3f OrthographicCamera::getUpDir() const noexcept {
    return upDirImpl();
}

Mat4f OrthographicCamera::getViewMatrix() const noexcept {
    if (view_matrix_dirty_) {
        updateViewMatrixImpl();
    }
    return view_matrix_;
}

void OrthographicCamera::updateViewMatrixImpl() const noexcept {
    view_matrix_ = viewFromQuaternion(scene_scale_);
    view_matrix_dirty_ = false;
    vp_matrix_dirty_ = true;
}

void OrthographicCamera::updateViewMatrix() noexcept {
    updateViewMatrixImpl();
}

Mat4f OrthographicCamera::getProjectionMatrix() const noexcept {
    if (projection_matrix_dirty_) {
        updateProjectionMatrixImpl();
    }
    return projection_matrix_;
}

void OrthographicCamera::updateProjectionMatrixImpl() const noexcept {
    // Bounds may touch while they are being edited one at a time; never build a singular matrix.
    const float right = separatedBound(left_, right_);
    const float top = separatedBound(bottom_, top_);
    // Right-handed for every API, matching the view matrix; only the depth range is API-specific.
    projection_matrix_ = (getClipSpaceDepth(graphics_api_) == ClipSpaceDepth::eZeroToOne)
                             ? Mat4f::orthoRH_ZO(left_, right, bottom_, top, near_plane_, far_plane_)
                             : Mat4f::orthoRH_NO(left_, right, bottom_, top, near_plane_, far_plane_);
    projection_matrix_dirty_ = false;
    vp_matrix_dirty_ = true;
}

void OrthographicCamera::updateProjectionMatrix() noexcept {
    updateProjectionMatrixImpl();
}

void OrthographicCamera::setGraphicsApi(GraphicsApi api) noexcept {
    if (graphics_api_ != api) {
        graphics_api_ = api;
        // The view is right-handed for every API; only the projection depth range differs.
        projection_matrix_dirty_ = true;
    }
}

Mat4f OrthographicCamera::getViewProjectionMatrix() const noexcept {
    if (view_matrix_dirty_ || projection_matrix_dirty_ || vp_matrix_dirty_) {
        updateMatricesImpl();
    }
    return view_projection_matrix_;
}

void OrthographicCamera::updateMatrices() noexcept {
    updateMatricesImpl();
}

void OrthographicCamera::updateMatricesImpl() const noexcept {
    const bool need_view = view_matrix_dirty_;
    const bool need_projection = projection_matrix_dirty_;
    const bool need_vp_product = vp_matrix_dirty_;
    if (need_view) {
        updateViewMatrixImpl();
    }
    if (need_projection) {
        updateProjectionMatrixImpl();
    }
    if (need_view || need_projection || need_vp_product) {
        view_projection_matrix_ = projection_matrix_ * view_matrix_;
        vp_matrix_dirty_ = false;
    }
}

bool OrthographicCamera::isActive() const noexcept {
    return active_;
}

void OrthographicCamera::setActive(bool active) noexcept {
    active_ = active;
}

const std::string& OrthographicCamera::getName() const noexcept {
    return name_;
}

void OrthographicCamera::setName(const std::string& name) noexcept {
    name_ = name;
}

void OrthographicCamera::setLeft(float left) noexcept {
    left_ = left;
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setRight(float right) noexcept {
    right_ = right;
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setBottom(float bottom) noexcept {
    bottom_ = bottom;
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setTop(float top) noexcept {
    top_ = top;
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setNearPlane(float near_plane) noexcept {
    near_plane_ = near_plane;
    if (near_plane_ >= far_plane_) {
        far_plane_ = near_plane_ + kMinFarPlaneOffset;
    }
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setFarPlane(float far_plane) noexcept {
    far_plane_ = std::max(near_plane_ + kMinFarPlaneOffset, far_plane);
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setClipPlanes(float near_plane, float far_plane) noexcept {
    near_plane_ = near_plane;
    far_plane_ = std::max(near_plane_ + kMinFarPlaneOffset, far_plane);
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::setBounds(
    float left, float right, float bottom, float top, float near_plane, float far_plane) noexcept {
    if (right <= left) {
        VNE_LOG_WARN << "OrthographicCamera \"" << name_ << "\": setBounds right(" << right << ") <= left(" << left
                     << "), using centered minimum width";
        float mid = (left + right) * kHalf;
        left_ = mid - kMinDimension * kHalf;
        right_ = mid + kMinDimension * kHalf;
    } else {
        left_ = left;
        right_ = right;
    }
    if (top <= bottom) {
        VNE_LOG_WARN << "OrthographicCamera \"" << name_ << "\": setBounds top(" << top << ") <= bottom(" << bottom
                     << "), using centered minimum height";
        float mid = (bottom + top) * kHalf;
        bottom_ = mid - kMinDimension * kHalf;
        top_ = mid + kMinDimension * kHalf;
    } else {
        bottom_ = bottom;
        top_ = top;
    }
    near_plane_ = near_plane;
    far_plane_ = std::max(near_plane_ + kMinFarPlaneOffset, far_plane);
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::resize(float width, float height) noexcept {
    float w = std::max(kMinDimension, width);
    float h = std::max(kMinDimension, height);
    float half_w = w * kHalf;
    float half_h = h * kHalf;
    left_ = -half_w;
    right_ = half_w;
    bottom_ = -half_h;
    top_ = half_h;
    projection_matrix_dirty_ = true;
}

void OrthographicCamera::lookAt(const Vec3f& position, const Vec3f& target, const Vec3f& up) noexcept {
    lookAtImpl(position, target, up);
}

void OrthographicCamera::lookAt(const Vec3f& target, const Vec3f& up) noexcept {
    lookAtImpl(target, up);
}

void OrthographicCamera::setSceneScale(float scale) noexcept {
    if (scale <= 0.0f) {
        VNE_LOG_WARN << "OrthographicCamera \"" << name_ << "\": setSceneScale(" << scale << ") <= 0, clamped to "
                     << kMinSceneScale;
    }
    // Clamp to a small positive minimum to avoid singular or axis-flipped view matrices.
    scene_scale_ = std::max(kMinSceneScale, scale);
    view_matrix_dirty_ = true;
}

Mat4f OrthographicCamera::getClipToScreenMatrix(float width, float height) const noexcept {
    return vne::math::clipToScreenMatrix(width, height, graphics_api_);
}

float OrthographicCamera::getAspectRatio() const noexcept {
    float w = right_ - left_;
    float h = top_ - bottom_;
    return (h > 0.0f) ? (w / h) : 1.0f;
}

CameraGpu OrthographicCamera::toGpu() const noexcept {
    Mat4f view = getViewMatrix();
    Mat4f proj = getProjectionMatrix();
    Mat4f vp = getViewProjectionMatrix();
    Vec3f pos = getPosition();
    return makeCameraGpuFromMatricesAndParams(view,
                                              proj,
                                              vp,
                                              pos,
                                              getNearPlane(),
                                              getFarPlane(),
                                              getWidth(),
                                              getHeight(),
                                              getForwardDir(),
                                              getRightDir(),
                                              getUpDir());
}

}  // namespace vne::scene
