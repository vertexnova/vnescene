/* ---------------------------------------------------------------------
 * Copyright (c) 2026 Ajeet Singh Yadav. All rights reserved.
 * Licensed under the Apache License, Version 2.0 (the "License")
 * ----------------------------------------------------------------------
 */

#include "03_example.h"

#include "common/example_utils.h"
#include "vertexnova/scene/scene.h"

namespace vne::scene::examples {

namespace {

constexpr float kTol = 1e-4f;

/** NDC depth of a point on the near plane (view space looks along -Z). */
float nearPlaneDepth(const vne::math::Mat4f& projection, float near_plane) {
    const vne::math::Vec4f clip = projection * vne::math::Vec4f(0.0f, 0.0f, -near_plane, 1.0f);
    return clip.z() / clip.w();
}

}  // namespace

int runCameraBackendExample() {
    LoggingGuard logging_guard;
    using namespace vne::scene;
    using namespace vne::math;

    int failures = 0;

    printSection("Graphics API — projection depth convention");
    auto cam = CameraFactory::createPerspective(PerspectiveCameraParameters(60.0f, 16.0f / 9.0f, 0.1f, 1000.0f));
    cam->lookAt(Vec3f(0.0f, 0.0f, 5.0f), Vec3f(0.0f, 0.0f, 0.0f), Vec3f(0.0f, 1.0f, 0.0f));
    cam->resize(800.0f, 600.0f);

    cam->setGraphicsApi(GraphicsApi::eOpenGL);
    cam->updateMatrices();
    Mat4f proj_opengl = cam->getProjectionMatrix();
    VNE_LOG_INFO << "OpenGL NDC depth of the near plane: " << nearPlaneDepth(proj_opengl, cam->getNearPlane());

    cam->setGraphicsApi(GraphicsApi::eVulkan);
    cam->updateMatrices();
    Mat4f proj_vulkan = cam->getProjectionMatrix();
    VNE_LOG_INFO << "Vulkan NDC depth of the near plane: " << nearPlaneDepth(proj_vulkan, cam->getNearPlane());

    VNE_LOG_INFO << "getGraphicsApi() = " << static_cast<int>(cam->getGraphicsApi());

    // OpenGL clips depth to [-1,1], Vulkan to [0,1]. Neither projection flips Y: a Vulkan renderer corrects its
    // Y-down NDC with a negative viewport height.
    if (!checkNear("OpenGL near plane depth", nearPlaneDepth(proj_opengl, cam->getNearPlane()), -1.0f, kTol)) {
        ++failures;
    }
    if (!checkNear("Vulkan near plane depth", nearPlaneDepth(proj_vulkan, cam->getNearPlane()), 0.0f, kTol)) {
        ++failures;
    }
    if (!checkNear("Vulkan Y scale equals OpenGL", proj_vulkan[1][1], proj_opengl[1][1], kTol)) {
        ++failures;
    }

    return failures;
}

}  // namespace vne::scene::examples
