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

#include <gtest/gtest.h>
#include "vertexnova/scene/camera/camera_transform_adapter.h"
#include "vertexnova/scene/camera/camera_factory.h"
#include "vertexnova/scene/camera/camera_types.h"
#include <vertexnova/math/core/core.h>
#include <vertexnova/math/transform_node.h>
#include <vertexnova/math/transform_utils.h>
#include <cmath>

using namespace vne::scene;
using namespace vne::math;

namespace {

constexpr float kTolerance = 1e-5f;

}  // namespace

TEST(CameraTransformAdapter, SyncCameraFromNode_MatchesExpectedPose) {
    TransformNode node;
    Vec3f pos(1.0f, 2.0f, 3.0f);
    node.setLocalTransform(Mat4f::translate(pos));

    PerspectiveCameraParameters params(60.0f, 1.0f, 0.1f, 100.0f);
    auto cam = CameraFactory::createPerspective(params);
    cam->setPosition(Vec3f(0, 0, 0));
    cam->setTarget(Vec3f(0, 0, -1));
    cam->updateMatrices();

    syncCameraFromTransformNode(*cam, node);
    Vec3f camPos = cam->getPosition();
    EXPECT_NEAR(camPos.x(), 1.0f, kTolerance);
    EXPECT_NEAR(camPos.y(), 2.0f, kTolerance);
    EXPECT_NEAR(camPos.z(), 3.0f, kTolerance);
}

TEST(CameraTransformAdapter, SyncNodeFromCamera_RoundTripStable) {
    PerspectiveCameraParameters params(60.0f, 1.0f, 0.1f, 100.0f);
    auto cam = CameraFactory::createPerspective(params);
    Vec3f pos(5.0f, 0.0f, 10.0f);
    Vec3f target(0.0f, 0.0f, 0.0f);
    Vec3f up(0.0f, 1.0f, 0.0f);
    cam->setPosition(pos);
    cam->setTarget(target);
    cam->setUp(up);
    cam->updateMatrices();

    TransformNode node;
    syncTransformNodeFromCamera(node, *cam);

    auto cam2 = CameraFactory::createPerspective(params);
    syncCameraFromTransformNode(*cam2, node);

    EXPECT_TRUE(cam2->getPosition().areSame(pos, kTolerance));
    Vec3f expectedForward = (target - pos).normalized();
    Vec3f actualForward = (cam2->getTarget() - cam2->getPosition()).normalized();
    float dot = expectedForward.x() * actualForward.x() + expectedForward.y() * actualForward.y()
                + expectedForward.z() * actualForward.z();
    EXPECT_GE(dot, 0.99f);
}

TEST(CameraTransformAdapter, UpVectorHandling_NoRollDrift) {
    PerspectiveCameraParameters params(60.0f, 1.0f, 0.1f, 100.0f);
    auto cam = CameraFactory::createPerspective(params);
    cam->setPosition(Vec3f(0.0f, 2.0f, 5.0f));
    cam->setTarget(Vec3f(0.0f, 0.0f, 0.0f));
    cam->setUp(Vec3f(0.0f, 1.0f, 0.0f));
    cam->updateMatrices();

    TransformNode node;
    syncTransformNodeFromCamera(node, *cam);
    syncCameraFromTransformNode(*cam, node);

    Vec3f up = cam->getUp();
    float len = std::sqrt(up.x() * up.x() + up.y() * up.y() + up.z() * up.z());
    EXPECT_NEAR(len, 1.0f, kTolerance);
    EXPECT_GT(up.y(), 0.5f);
}

TEST(CameraTransformAdapter, SyncCameraFromNode_ForwardDirectionCorrect) {
    // Camera looks from (5, 0, 10) toward origin. Pack to node, restore to cam2.
    // Verify cam2's forward direction points toward origin (not away from it).
    PerspectiveCameraParameters params(60.0f, 1.0f, 0.1f, 100.0f);
    auto cam = CameraFactory::createPerspective(params);
    Vec3f pos(5.0f, 0.0f, 10.0f);
    cam->setPosition(pos);
    cam->setTarget(Vec3f(0.0f, 0.0f, 0.0f));
    cam->setUp(Vec3f(0.0f, 1.0f, 0.0f));
    cam->updateMatrices();

    TransformNode node;
    syncTransformNodeFromCamera(node, *cam);

    auto cam2 = CameraFactory::createPerspective(params);
    syncCameraFromTransformNode(*cam2, node);

    Vec3f expected_fwd = (Vec3f(0.0f, 0.0f, 0.0f) - pos).normalized();
    Vec3f actual_fwd = cam2->getForwardDir();
    float dot =
        expected_fwd.x() * actual_fwd.x() + expected_fwd.y() * actual_fwd.y() + expected_fwd.z() * actual_fwd.z();
    EXPECT_GE(dot, 0.99f) << "Camera forward should point toward the original target, not away from it";
}

TEST(CameraTransformAdapter, OrthographicAndPerspective_BothSupported) {
    PerspectiveCameraParameters pparams(60.0f, 1.0f, 0.1f, 100.0f);
    auto pers = CameraFactory::createPerspective(pparams);
    pers->setPosition(Vec3f(1.0f, 0.0f, 5.0f));
    pers->setTarget(Vec3f(0.0f, 0.0f, 0.0f));
    pers->setUp(Vec3f(0.0f, 1.0f, 0.0f));
    pers->updateMatrices();

    TransformNode nodeP;
    syncTransformNodeFromCamera(nodeP, *pers);
    auto pers2 = CameraFactory::createPerspective(pparams);
    syncCameraFromTransformNode(*pers2, nodeP);
    EXPECT_TRUE(pers2->getPosition().areSame(pers->getPosition(), kTolerance));

    OrthographicCameraParameters oparams(-5.0f, 5.0f, -5.0f, 5.0f, 0.1f, 100.0f);
    auto ortho = CameraFactory::createOrthographic(oparams);
    ortho->setPosition(Vec3f(0.0f, 0.0f, 10.0f));
    ortho->setTarget(Vec3f(0.0f, 0.0f, 0.0f));
    ortho->setUp(Vec3f(0.0f, 1.0f, 0.0f));
    ortho->updateMatrices();

    TransformNode nodeO;
    syncTransformNodeFromCamera(nodeO, *ortho);
    auto ortho2 = CameraFactory::createOrthographic(oparams);
    syncCameraFromTransformNode(*ortho2, nodeO);
    EXPECT_TRUE(ortho2->getPosition().areSame(ortho->getPosition(), kTolerance));
}

TEST(CameraTransformAdapter, RoundTrip_PreservesPoseForEveryBackendAndSceneScale) {
    for (GraphicsApi api : {GraphicsApi::eOpenGL,
                            GraphicsApi::eVulkan,
                            GraphicsApi::eMetal,
                            GraphicsApi::eDirectX,
                            GraphicsApi::eWebGPU}) {
        SCOPED_TRACE(static_cast<int>(api));
        PerspectiveCamera cam(60.0f, 1.0f, 0.1f, 100.0f);
        cam.setGraphicsApi(api);
        cam.setSceneScale(2.0f);
        cam.lookAt(Vec3f(5.0f, 3.0f, 10.0f), Vec3f(0.0f, 1.0f, 0.0f), Vec3f(0.0f, 1.0f, 0.0f));
        const Vec3f forward = cam.getForwardDir();
        const Vec3f target = cam.getTarget();

        TransformNode node;
        syncTransformNodeFromCamera(node, cam);
        const Mat4f world = node.getModelMatrix();
        EXPECT_NEAR(Vec3f(world[0][0], world[0][1], world[0][2]).length(), 1.0f, kTolerance)
            << "scene scale must not leak into the node";

        syncCameraFromTransformNode(cam, node);
        EXPECT_TRUE(cam.getForwardDir().areSame(forward, 1e-4f));
        EXPECT_TRUE(cam.getTarget().areSame(target, 1e-3f)) << "look distance (orbit pivot) must be kept";
    }
}

TEST(CameraTransformAdapter, SyncNodeFromCamera_WithParent_KeepsWorldPose) {
    TransformNode parent;
    parent.setLocalTransform(Mat4f::translate(Vec3f(10.0f, 0.0f, 0.0f)) * Mat4f::rotateY(0.5f));
    TransformNode child;
    child.setParent(&parent);

    PerspectiveCamera cam(60.0f, 1.0f, 0.1f, 100.0f);
    cam.lookAt(Vec3f(1.0f, 2.0f, 3.0f), Vec3f(0.0f, 0.0f, 0.0f), Vec3f(0.0f, 1.0f, 0.0f));
    syncTransformNodeFromCamera(child, cam);

    EXPECT_TRUE(extractTranslation(child.getModelMatrix()).areSame(Vec3f(1.0f, 2.0f, 3.0f), 1e-4f));

    PerspectiveCamera restored(60.0f, 1.0f, 0.1f, 100.0f);
    syncCameraFromTransformNode(restored, child);
    EXPECT_TRUE(restored.getForwardDir().areSame(cam.getForwardDir(), 1e-4f));
    child.removeFromParent();
}
