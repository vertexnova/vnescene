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

#include "vertexnova/scene/camera/camera_base.h"
#include <vertexnova/logging/logging.h>

namespace vne::scene {

using vne::math::Mat3f;
using vne::math::Mat4f;
using vne::math::Quatf;
using vne::math::Vec3f;

namespace {

constexpr float kEps = 1e-6f;
CREATE_VNE_LOGGER_CATEGORY("vnescene.camera");

/** Unit vector along @p v, or @p fallback (assumed unit) when @p v is near zero. */
[[nodiscard]] Vec3f toUnitVector(const Vec3f& v, const Vec3f& fallback) noexcept {
    const float len = v.length();
    return (len < kEps) ? fallback : v / len;
}

}  // namespace

std::pair<Vec3f, float> CameraBase::resolveBackUnitAndLookDistance(const Vec3f& eye,
                                                                   const Vec3f& target,
                                                                   const Quatf& orientation_fallback) noexcept {
    const Vec3f back = eye - target;
    const float distance = back.length();
    if (distance > kEps) {
        return {back / distance, distance};
    }
    VNE_LOG_WARN << "CameraBase: eye and target coincide, preserving current orientation as look direction";
    return {toUnitVector(orientation_fallback.getZAxis(), Vec3f::zAxis()), 0.0f};
}

Quatf CameraBase::orientationFromPosBack(Vec3f back, Vec3f up_hint, const Vec3f& fallback_up) noexcept {
    if (back.length() < kEps) {
        VNE_LOG_WARN << "CameraBase: degenerate back vector, falling back to +Z";
    }
    back = toUnitVector(back, Vec3f::zAxis());
    const Vec3f fallback = toUnitVector(fallback_up, Vec3f::up());
    up_hint = toUnitVector(up_hint, fallback);

    Vec3f right = up_hint.cross(back);
    if (right.length() < kEps) {
        right = fallback.cross(back);
    }
    if (right.length() < kEps) {
        VNE_LOG_WARN << "CameraBase: up vector parallel to look direction, falling back to +X right";
    }
    right = toUnitVector(right, Vec3f::xAxis());
    const Vec3f up = back.cross(right);
    return Quatf::fromMatrix(Mat3f(right, up, back)).normalized();
}

Mat4f CameraBase::viewFromQuaternion(float scene_scale) const noexcept {
    const Vec3f fwd = forwardDirImpl();
    const Vec3f up = upDirImpl();
    return composeViewWithSceneScale(Mat4f::lookAtRH(position_, position_ + fwd, up), scene_scale);
}

void CameraBase::setTargetImpl(const Vec3f& target) noexcept {
    const Vec3f back = position_ - target;
    const float distance = back.length();
    // Eye and target coincide (or nearly): keep the view direction; zero distance keeps getTarget() consistent.
    const bool coincident = distance <= kEps;
    look_distance_ = coincident ? 0.0f : distance;
    orientation_ = orientationFromPosBack(coincident ? orientation_.getZAxis() : back, up_hint_);
    view_matrix_dirty_ = true;
}

void CameraBase::setUpImpl(const Vec3f& up) noexcept {
    up_hint_ = up;
    orientation_ = orientationFromPosBack(orientation_.getZAxis(), up_hint_);
    view_matrix_dirty_ = true;
}

void CameraBase::setOrientationViewImpl(const Vec3f& pos, const Quatf& q) noexcept {
    position_ = pos;
    orientation_ = q.normalized();
    up_hint_ = orientation_.getYAxis();
    view_matrix_dirty_ = true;
}

void CameraBase::lookAtImpl(const Vec3f& position, const Vec3f& target, const Vec3f& up) noexcept {
    position_ = position;
    lookAtImpl(target, up);
}

void CameraBase::lookAtImpl(const Vec3f& target, const Vec3f& up) noexcept {
    up_hint_ = up;
    const auto [back, distance] = resolveBackUnitAndLookDistance(position_, target, orientation_);
    look_distance_ = distance;
    orientation_ = orientationFromPosBack(back, up_hint_);
    view_matrix_dirty_ = true;
}

}  // namespace vne::scene
