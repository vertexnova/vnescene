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
 * @file camera.h
 * @brief Base camera interface for the scene system.
 */

#include "vertexnova/scene/export.h"
#include "vertexnova/scene/camera/camera_gpu.h"
#include "vertexnova/scene/camera/camera_types.h"
#include <vertexnova/math/core/core.h>
#include <memory>
#include <string>

namespace vne::scene {

/**
 * @class ICamera
 * @brief Base camera interface for all camera types.
 *
 * Defines view and projection matrix handling, pose (quaternion-native with
 * derived target / stored up hint), and active/name state.
 *
 * @warning Not thread-safe. Const matrix getters refresh cached matrices, so even concurrent reads need external
 *          synchronization unless updateMatrices() was called after the last change.
 */
class VNE_SCENE_API ICamera {
   public:
    virtual ~ICamera() noexcept = default;

    /** @brief Get camera position in world space. */
    [[nodiscard]] virtual vne::math::Vec3f getPosition() const noexcept = 0;
    /**
     * @brief Set camera position (orientation unchanged; derived target moves with the eye).
     * @note setTarget() followed by setPosition() leaves the camera rotated; use lookAt() to change both.
     */
    virtual void setPosition(const vne::math::Vec3f& position) noexcept = 0;
    /** @brief Get look-at target point (derived from orientation and look distance). */
    [[nodiscard]] virtual vne::math::Vec3f getTarget() const noexcept = 0;
    /** @brief Set look-at target (recomputes orientation and look distance). */
    virtual void setTarget(const vne::math::Vec3f& target) noexcept = 0;
    /** @brief Get stored up hint (look-at up vector; not necessarily equal to camera basis up). */
    [[nodiscard]] virtual vne::math::Vec3f getUp() const noexcept = 0;
    /** @brief Set up hint and re-derive orientation for the current view direction. */
    virtual void setUp(const vne::math::Vec3f& up) noexcept = 0;

    /** @brief Camera-to-world rotation; getZAxis() is back (+Z camera), getYAxis() orthonormal up. */
    [[nodiscard]] virtual vne::math::Quatf getOrientation() const noexcept = 0;
    /** @brief Set eye position and camera-to-world orientation (normalised internally). */
    virtual void setOrientationView(const vne::math::Vec3f& position, const vne::math::Quatf& orientation) noexcept = 0;
    /** @brief Unit forward (eye toward scene) = -orientation.getZAxis(). */
    [[nodiscard]] virtual vne::math::Vec3f getForwardDir() const noexcept = 0;
    /** @brief Unit right = orientation.getXAxis() (ICamera name; not OrthographicCamera::getRight()). */
    [[nodiscard]] virtual vne::math::Vec3f getRightDir() const noexcept = 0;
    /** @brief Orthonormal camera up = orientation.getYAxis(). */
    [[nodiscard]] virtual vne::math::Vec3f getUpDir() const noexcept = 0;

    /** @brief Get current view matrix (cached, updated by updateViewMatrix). */
    [[nodiscard]] virtual vne::math::Mat4f getViewMatrix() const noexcept = 0;
    /** @brief Recompute view matrix from quaternion pose, position, and scene scale. */
    virtual void updateViewMatrix() noexcept = 0;
    /** @brief Get current projection matrix (cached, updated by updateProjectionMatrix). */
    [[nodiscard]] virtual vne::math::Mat4f getProjectionMatrix() const noexcept = 0;
    /** @brief Recompute projection matrix (e.g. after FOV or bounds change). */
    virtual void updateProjectionMatrix() noexcept = 0;
    /** @brief Get projection * view matrix (VP / clip-from-world; same product as @c proj * @c view). */
    [[nodiscard]] virtual vne::math::Mat4f getViewProjectionMatrix() const noexcept = 0;
    /** @brief Recompute both view and projection matrices. */
    virtual void updateMatrices() noexcept = 0;

    /** @brief Whether this camera is active (e.g. used for rendering). */
    [[nodiscard]] virtual bool isActive() const noexcept = 0;
    /** @brief Set active state. */
    virtual void setActive(bool active) noexcept = 0;
    /** @brief Get near clip plane distance. */
    [[nodiscard]] virtual float getNearPlane() const noexcept = 0;
    /** @brief Get far clip plane distance. */
    [[nodiscard]] virtual float getFarPlane() const noexcept = 0;
    /** @brief Set near clip plane distance. */
    virtual void setNearPlane(float near_plane) noexcept = 0;
    /** @brief Set far clip plane distance. */
    virtual void setFarPlane(float far_plane) noexcept = 0;
    /** @brief Set near and far clip planes at once. */
    virtual void setClipPlanes(float near_plane, float far_plane) noexcept = 0;
    /** @brief Get viewport/frustum width (0 if N/A). */
    [[nodiscard]] virtual float getWidth() const noexcept = 0;
    /** @brief Get viewport/frustum height (0 if N/A). */
    [[nodiscard]] virtual float getHeight() const noexcept = 0;
    /** @brief Resize viewport (perspective: aspect ratio) or frustum bounds (ortho: world units, centered). */
    virtual void resize(float width, float height) noexcept = 0;

    /**
     * @brief Atomic pose setter: set position, target, and up in one call.
     * Marks the view matrix dirty once instead of three times.
     */
    virtual void lookAt(const vne::math::Vec3f& position,
                        const vne::math::Vec3f& target,
                        const vne::math::Vec3f& up) noexcept = 0;
    /**
     * @brief Pose setter keeping the current position; updates target and up.
     * Marks the view matrix dirty once.
     */
    virtual void lookAt(const vne::math::Vec3f& target, const vne::math::Vec3f& up) noexcept = 0;

    /**
     * @brief Scene zoom factor (XY) applied in view space after lookAt (scale(s,s,1)).
     * Used by vneinteraction's eSceneScale zoom mode.
     * @return The stored scale after any clamping applied in setSceneScale().
     */
    [[nodiscard]] virtual float getSceneScale() const noexcept = 0;
    /**
     * @brief Set XY scene zoom; view-space depth is not scaled so near/far clip planes stay valid.
     * A value of 1.0 (default) has no effect.
     *
     * Concrete implementations clamp @p scale to at least a small positive minimum (currently
     * @c 1e-4f in PerspectiveCamera and OrthographicCamera): non-positive values and values
     * below that minimum are raised, so the stored scale is always in <tt>[1e-4f, +inf)</tt>.
     * Use getSceneScale() to read the effective value.
     */
    virtual void setSceneScale(float scale) noexcept = 0;

    /**
     * @brief Return the NDC→screen transform matrix for the given viewport size.
     * Default implementation delegates to vne::math::clipToScreenMatrix; override only
     * if the camera uses a non-standard screen-space convention.
     */
    [[nodiscard]] virtual vne::math::Mat4f getClipToScreenMatrix(float width, float height) const noexcept;

    /** @brief Get camera projection type (perspective or orthographic). */
    [[nodiscard]] virtual CameraType getCameraType() const noexcept = 0;
    /** @brief Get graphics API used for view/projection matrices (OpenGL, Vulkan, Metal, etc.). */
    [[nodiscard]] virtual vne::math::GraphicsApi getGraphicsApi() const noexcept = 0;
    /**
     * @brief Set graphics API; selects the clip-space depth range and screen origin.
     *
     * World and view space are right-handed (+Y up, looking along -Z) and NDC is +Y up for every API, so the view
     * matrix never changes. OpenGL projects to depth [-1,1], all other APIs to [0,1].
     * @note Vulkan NDC is +Y down: render with a negative viewport height (as vnerhi does) or flip Y yourself.
     */
    virtual void setGraphicsApi(vne::math::GraphicsApi api) noexcept = 0;

    /** @brief Pack camera data for GPU (view, proj, viewProj, position, near/far, viewport, basis dirs). */
    [[nodiscard]] virtual CameraGpu toGpu() const noexcept = 0;

    /** @brief Get camera name. */
    [[nodiscard]] virtual const std::string& getName() const noexcept = 0;
    /** @brief Set camera name. */
    virtual void setName(const std::string& name) noexcept = 0;
};

}  // namespace vne::scene
