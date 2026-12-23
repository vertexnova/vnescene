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

#include "vertexnova/scene/camera/camera_utils.h"
#include "vertexnova/scene/camera/perspective_camera.h"
#include <vertexnova/logging/logging.h>
#include <vertexnova/math/core/core.h>
#include <vertexnova/math/core/types.h>
#include <algorithm>
#include <cmath>

namespace vne::scene {

using namespace vne::math;

namespace {

constexpr float kHalfFovFactor = 0.5f;
constexpr float kNearMargin = 0.99f;  // Keep the sphere strictly inside the clip planes.
constexpr float kFarMargin = 1.01f;

CREATE_VNE_LOGGER_CATEGORY("vnescene.camera.utils")

}  // namespace

void fitToAabb(PerspectiveCamera& cam, const Aabb& aabb, float padding) noexcept {
    const Vec3f center = aabb.center();
    const float radius = aabb.halfExtents().length();
    if (radius <= 0.0f || padding <= 0.0f) {
        VNE_LOG_WARN << "fitToAabb: AABB radius (" << radius << ") and padding (" << padding
                     << ") must be positive, skipping";
        return;
    }

    // Scene scale multiplies view-space XY, which narrows the visible angle. The narrower of the vertical and
    // horizontal half-angles decides; a sphere touches the frustum sides at radius / sin(half_angle).
    const float tan_vertical = std::tan(degToRad(cam.getFieldOfView()) * kHalfFovFactor) / cam.getSceneScale();
    const float tan_horizontal = tan_vertical * cam.getAspectRatio();
    const float half_angle = std::atan(std::min(tan_vertical, tan_horizontal));
    // The near plane cannot go below kMinNearPlane, so a tiny box must not be approached closer than that.
    const float min_distance = radius + PerspectiveCamera::kMinNearPlane / kNearMargin;
    const float distance = std::max(min_distance, (radius * padding) / std::sin(half_angle));

    const Vec3f from_center = cam.getPosition() - center;
    const Vec3f direction = from_center.isZero() ? -cam.getForwardDir() : from_center.normalized();
    cam.lookAt(center + direction * distance, center, cam.getUp());

    // Extend the clip range only where the bounding sphere would be cut.
    const float required_near = (distance - radius) * kNearMargin;
    const float required_far = (distance + radius) * kFarMargin;
    if (required_near < cam.getNearPlane() || required_far > cam.getFarPlane()) {
        cam.setClipPlanes(std::min(cam.getNearPlane(), required_near), std::max(cam.getFarPlane(), required_far));
    }
}

}  // namespace vne::scene
