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

#include "vertexnova/scene/scene_state.h"
#include <vertexnova/logging/logging.h>
#include <algorithm>
#include <cstddef>
#include <utility>

namespace vne::scene {

namespace {
CREATE_VNE_LOGGER_CATEGORY("vnescene.scene")
}  // namespace

void SceneState::setActiveCamera(CameraPtr camera) noexcept {
    if (camera == active_camera_) {
        return;
    }
    active_camera_ = std::move(camera);
    if (active_camera_) {
        VNE_LOG_INFO << "SceneState: active camera set to \"" << active_camera_->getName() << "\"";
    } else {
        VNE_LOG_INFO << "SceneState: active camera cleared";
    }
}

SceneState::CameraPtr SceneState::getActiveCamera() const noexcept {
    return active_camera_;
}

bool SceneState::hasActiveCamera() const noexcept {
    return active_camera_ != nullptr;
}

void SceneState::addLight(LightPtr light) {
    if (!light) {
        VNE_LOG_WARN << "SceneState::addLight: null light ignored";
        return;
    }
    lights_.push_back(std::move(light));
    trimToMaxLights();
}

bool SceneState::removeLight(const LightPtr& light) {
    auto it = std::find(lights_.begin(), lights_.end(), light);
    if (it == lights_.end()) {
        return false;
    }
    lights_.erase(it);
    return true;
}

void SceneState::clearLights() noexcept {
    lights_.clear();
}

const std::vector<SceneState::LightPtr>& SceneState::getLights() const noexcept {
    return lights_;
}

std::size_t SceneState::getLightCount() const noexcept {
    return lights_.size();
}

void SceneState::setMaxLights(std::size_t max_lights) noexcept {
    max_lights_ = max_lights;
    trimToMaxLights();
}

void SceneState::trimToMaxLights() noexcept {
    if (max_lights_ == 0 || lights_.size() <= max_lights_) {
        return;
    }
    const auto excess = static_cast<std::ptrdiff_t>(lights_.size() - max_lights_);
    VNE_LOG_INFO << "SceneState: light limit " << max_lights_ << " exceeded, dropping " << excess << " oldest light(s)";
    lights_.erase(lights_.begin(), lights_.begin() + excess);
}

}  // namespace vne::scene
