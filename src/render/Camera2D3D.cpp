#include "render/Camera2D3D.hpp"

#include <algorithm>
#include <cmath>
#include <glm/gtc/matrix_transform.hpp>

namespace render {

namespace {

constexpr float kMinViewHeight = 0.05f;
constexpr float kMaxViewHeight = 5000.0f;
constexpr float kFovYDeg = 45.0f;

}  // namespace

void Camera2D3D::fitToBounds(
    const glm::vec2& minBounds,
    const glm::vec2& maxBounds,
    int viewportWidth,
    int viewportHeight,
    float padding) {
    const glm::vec2 size = maxBounds - minBounds;
    target_ = 0.5f * (minBounds + maxBounds);

    const float aspect = (viewportHeight > 0)
                             ? static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight)
                             : 1.0f;

    const float neededHeight = std::max(size.y * padding, (size.x * padding) / std::max(aspect, 0.1f));
    viewHeight_ = std::clamp(std::max(neededHeight, 1.0f), kMinViewHeight, kMaxViewHeight);

    const float halfFovRad = glm::radians(kFovYDeg * 0.5f);
    distance3D_ = std::clamp((viewHeight_ * 0.5f) / std::tan(halfFovRad), 0.5f, 5000.0f);
}

void Camera2D3D::panByScreenDelta(
    const glm::vec2& deltaPx,
    int viewportWidth,
    int viewportHeight) {
    if (viewportWidth <= 0 || viewportHeight <= 0) {
        return;
    }

    if (!is3D_) {
        const float unitsPerPx = viewHeight_ / static_cast<float>(viewportHeight);
        target_.x -= deltaPx.x * unitsPerPx;
        target_.y += deltaPx.y * unitsPerPx;
    } else {
        glm::vec2 before{};
        glm::vec2 after{};
        const glm::vec2 center(viewportWidth * 0.5f, viewportHeight * 0.5f);
        if (screenToWorldXY(center, viewportWidth, viewportHeight, before) &&
            screenToWorldXY(center + deltaPx, viewportWidth, viewportHeight, after)) {
            target_ -= (after - before);
        }
    }
}

void Camera2D3D::zoomAtScreenPoint(
    const glm::vec2& screenPos,
    int viewportWidth,
    int viewportHeight,
    float zoomScale) {
    if (viewportWidth <= 0 || viewportHeight <= 0) {
        return;
    }

    if (!is3D_) {
        glm::vec2 worldBefore{};
        screenToWorldXY(screenPos, viewportWidth, viewportHeight, worldBefore);

        viewHeight_ = std::clamp(viewHeight_ * zoomScale, kMinViewHeight, kMaxViewHeight);

        glm::vec2 worldAfter{};
        screenToWorldXY(screenPos, viewportWidth, viewportHeight, worldAfter);
        target_ += (worldBefore - worldAfter);
    } else {
        distance3D_ = std::clamp(distance3D_ * zoomScale, 0.5f, 5000.0f);
        const float halfFovRad = glm::radians(kFovYDeg * 0.5f);
        viewHeight_ = std::clamp(2.0f * distance3D_ * std::tan(halfFovRad), kMinViewHeight, kMaxViewHeight);
    }
}

void Camera2D3D::orbitByScreenDelta(const glm::vec2& deltaPx) {
    yawDeg_ += deltaPx.x * 0.35f;
    pitchDeg_ = std::clamp(pitchDeg_ + deltaPx.y * 0.35f, 8.0f, 89.0f);
}

void Camera2D3D::set3D(bool enabled) {
    if (is3D_ == enabled) {
        return;
    }
    is3D_ = enabled;
    if (is3D_) {
        const float halfFovRad = glm::radians(kFovYDeg * 0.5f);
        distance3D_ = std::clamp((viewHeight_ * 0.5f) / std::tan(halfFovRad), 0.5f, 5000.0f);
    }
}

glm::mat4 Camera2D3D::viewMatrix() const {
    if (!is3D_) {
        return glm::translate(glm::mat4(1.0f), glm::vec3(-target_.x, -target_.y, -10.0f));
    }

    const float yawRad = glm::radians(yawDeg_);
    const float pitchRad = glm::radians(pitchDeg_);
    const glm::vec3 center(target_.x, target_.y, 0.0f);

    // Z-up orbit camera tilted above XY plane
    const float cosPitch = std::cos(pitchRad);
    const glm::vec3 offset(
        distance3D_ * cosPitch * std::sin(yawRad),
        -distance3D_ * cosPitch * std::cos(yawRad),
        distance3D_ * std::sin(pitchRad));

    return glm::lookAt(center + offset, center, glm::vec3(0.0f, 0.0f, 1.0f));
}

glm::mat4 Camera2D3D::projectionMatrix(int viewportWidth, int viewportHeight) const {
    const float aspect = (viewportHeight > 0)
                             ? static_cast<float>(viewportWidth) / static_cast<float>(viewportHeight)
                             : 1.0f;

    if (!is3D_) {
        const float halfH = 0.5f * viewHeight_;
        const float halfW = halfH * aspect;
        return glm::ortho(-halfW, halfW, -halfH, halfH, 0.1f, 100.0f);
    }

    return glm::perspective(glm::radians(kFovYDeg), std::max(aspect, 0.01f), 0.05f, 10000.0f);
}

glm::mat4 Camera2D3D::viewProjectionMatrix(int viewportWidth, int viewportHeight) const {
    return projectionMatrix(viewportWidth, viewportHeight) * viewMatrix();
}

bool Camera2D3D::screenToWorldXY(
    const glm::vec2& screenPos,
    int viewportWidth,
    int viewportHeight,
    glm::vec2& outWorld) const {
    if (viewportWidth <= 0 || viewportHeight <= 0) {
        return false;
    }

    const float ndcX = (2.0f * screenPos.x) / static_cast<float>(viewportWidth) - 1.0f;
    const float ndcY = 1.0f - (2.0f * screenPos.y) / static_cast<float>(viewportHeight);

    const glm::mat4 invVP = glm::inverse(viewProjectionMatrix(viewportWidth, viewportHeight));
    const glm::vec4 nearClip(ndcX, ndcY, -1.0f, 1.0f);
    const glm::vec4 farClip(ndcX, ndcY, 1.0f, 1.0f);

    glm::vec4 nearWorld = invVP * nearClip;
    glm::vec4 farWorld = invVP * farClip;
    if (std::abs(nearWorld.w) < 1e-6f || std::abs(farWorld.w) < 1e-6f) {
        return false;
    }
    nearWorld /= nearWorld.w;
    farWorld /= farWorld.w;

    const glm::vec3 rayOrigin(nearWorld);
    const glm::vec3 rayDir = glm::vec3(farWorld) - rayOrigin;

    if (std::abs(rayDir.z) < 1e-6f) {
        outWorld = glm::vec2(rayOrigin.x, rayOrigin.y);
        return true;
    }

    const float t = -rayOrigin.z / rayDir.z;
    const glm::vec3 hit = rayOrigin + t * rayDir;
    outWorld = glm::vec2(hit.x, hit.y);
    return true;
}

glm::vec2 Camera2D3D::worldToScreen(
    const glm::vec2& worldPos,
    int viewportWidth,
    int viewportHeight) const {
    const glm::vec4 clip = viewProjectionMatrix(viewportWidth, viewportHeight) *
                           glm::vec4(worldPos.x, worldPos.y, 0.0f, 1.0f);
    if (std::abs(clip.w) < 1e-6f) {
        return glm::vec2(-10000.0f);
    }
    const glm::vec3 ndc = glm::vec3(clip) / clip.w;
    const float sx = (ndc.x * 0.5f + 0.5f) * static_cast<float>(viewportWidth);
    const float sy = (1.0f - (ndc.y * 0.5f + 0.5f)) * static_cast<float>(viewportHeight);
    return glm::vec2(sx, sy);
}

}  // namespace render
