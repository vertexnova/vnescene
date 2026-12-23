#pragma once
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

/**
 * @file camera_transform_adapter.h
 * @brief Transform attachment policy: sync camera pose with vnemath TransformNode.
 *
 * The camera uses a quaternion-backed orientation API; @c setPosition / @c setTarget / @c setUp
 * drive the same pose state. TransformNode is the source of truth for hierarchy. Use these
 * adapters to sync:
 * - syncCameraFromTransformNode: copy node world transform -> camera position/target/up.
 * - syncTransformNodeFromCamera: copy camera world pose -> node local transform.
 *
 */

#include "vertexnova/scene/camera/camera.h"
#include <vertexnova/math/transform_node.h>
#include <vertexnova/math/transform_utils.h>
#include <vertexnova/math/core/core.h>

namespace vne::scene {

/**
 * @brief Copy TransformNode world transform into the camera pose.
 *
 * The look distance is kept, so getTarget() stays the same distance in front of the eye.
 * @param camera The camera to update.
 * @param node The transform node (world matrix used; node scale is ignored).
 */
inline void syncCameraFromTransformNode(ICamera& camera, const vne::math::TransformNode& node) noexcept {
    using vne::math::Vec3f;
    const vne::math::Mat4f world = node.getModelMatrix();
    const vne::math::Mat3f axes = vne::math::extractMat3(world);
    // Camera-to-world columns: +Y is up, +Z points back (away from the scene). normalized() maps a zero axis to zero.
    Vec3f up = axes.getColumn(1).normalized();
    Vec3f back = axes.getColumn(2).normalized();
    if (up.isZero()) {
        up = Vec3f::up();
    }
    if (back.isZero()) {
        back = Vec3f::zAxis();
    }

    float look_distance = (camera.getTarget() - camera.getPosition()).length();
    if (vne::math::isZero(look_distance)) {
        look_distance = 1.0f;
    }
    const Vec3f position = vne::math::extractTranslation(world);
    camera.lookAt(position, position - back * look_distance, up);
}

/**
 * @brief Copy the camera world pose into TransformNode so that node.getModelMatrix() equals it.
 *
 * Scene scale is a zoom, not part of the pose, and is not written to the node.
 * @param node The transform node to update (local transform set relative to its parent, if any).
 * @param camera The camera to read pose from.
 */
inline void syncTransformNodeFromCamera(vne::math::TransformNode& node, const ICamera& camera) noexcept {
    vne::math::Mat4f local =
        vne::math::compose(camera.getPosition(), camera.getOrientation(), vne::math::Vec3f(1.0f, 1.0f, 1.0f));
    if (const vne::math::TransformNode* parent = node.getParent()) {
        node.updateRootTransform();  // The node caches its parent's world matrix; refresh it before using it.
        local = parent->getModelMatrix().inverse() * local;
    }
    node.setLocalTransform(local);
}

}  // namespace vne::scene
