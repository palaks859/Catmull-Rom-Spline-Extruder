#pragma once

#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>

namespace render {

class Camera2D3D {
public:
    Camera2D3D() = default;

    void fitToBounds(
        const glm::vec2& minBounds,
        const glm::vec2& maxBounds,
        int viewportWidth,
        int viewportHeight,
        float padding = 1.25f);

    void panByScreenDelta(
        const glm::vec2& deltaPx,
        int viewportWidth,
        int viewportHeight);

    void zoomAtScreenPoint(
        const glm::vec2& screenPos,
        int viewportWidth,
        int viewportHeight,
        float zoomScale);

    void orbitByScreenDelta(const glm::vec2& deltaPx);

    glm::mat4 viewMatrix() const;
    glm::mat4 projectionMatrix(int viewportWidth, int viewportHeight) const;
    glm::mat4 viewProjectionMatrix(int viewportWidth, int viewportHeight) const;

    bool screenToWorldXY(
        const glm::vec2& screenPos,
        int viewportWidth,
        int viewportHeight,
        glm::vec2& outWorld) const;

    glm::vec2 worldToScreen(
        const glm::vec2& worldPos,
        int viewportWidth,
        int viewportHeight) const;

    bool is3D() const { return is3D_; }
    void set3D(bool enabled);

    glm::vec2 target() const { return target_; }
    float viewHeight() const { return viewHeight_; }
    float yawDeg() const { return yawDeg_; }
    float pitchDeg() const { return pitchDeg_; }

private:
    glm::vec2 target_{3.5f, 4.0f};
    float viewHeight_ = 10.0f;

    bool is3D_ = false;
    float yawDeg_ = -25.0f;
    float pitchDeg_ = 48.0f;
    float distance3D_ = 12.0f;
};

}  // namespace render
