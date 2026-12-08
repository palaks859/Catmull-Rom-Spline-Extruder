#pragma once

#include "mesh/RibbonMesh.hpp"
#include "render/Shader.hpp"
#include "render/Texture2D.hpp"

#include <glad/glad.h>
#include <glm/mat4x4.hpp>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <string>
#include <vector>

namespace render {

enum class RenderMode {
    Textured = 0,
    WireframeOverlay = 1,
    Combined = 2
};

struct RenderOptions {
    RenderMode mode = RenderMode::Combined;
    bool showOverlayInCombined = true;
    bool showGrid = false;
    float wireframeAlpha = 0.72f;
    int hoveredPointIndex = -1;
    int activePointIndex = -1;
};

class RibbonRenderer {
public:
    RibbonRenderer() = default;
    ~RibbonRenderer();

    RibbonRenderer(const RibbonRenderer&) = delete;
    RibbonRenderer& operator=(const RibbonRenderer&) = delete;

    bool init(std::string& outError);
    void uploadMesh(const mesh::RibbonMeshData& meshData);
    void uploadControlPoints(
        const std::vector<glm::vec2>& controlPoints,
        int hoveredIndex,
        int activeIndex);

    void render(
        const glm::mat4& mvp,
        int viewportWidth,
        int viewportHeight,
        const Texture2D& texture,
        const RenderOptions& options);

    std::size_t consumeGLErrors(std::string* outLastError = nullptr);

private:
    void destroy();
    void updateCenterlineQuadStrip(const std::vector<glm::vec3>& centerlinePoints);
    void buildGridGeometry();

    Shader texturedShader_;
    Shader solidShader_;
    Shader centerlineShader_;
    Shader markerShader_;

    // Ribbon mesh VAO/VBO/EBO
    GLuint ribbonVao_ = 0;
    GLuint ribbonVbo_ = 0;
    GLuint ribbonEbo_ = 0;
    GLsizei ribbonIndexCount_ = 0;

    // Screen-space thick centerline polyline VAO/VBO
    GLuint centerlineVao_ = 0;
    GLuint centerlineVbo_ = 0;
    GLsizei centerlineVertexCount_ = 0;

    // Control-point screen-space square markers VAO/VBO
    GLuint markerVao_ = 0;
    GLuint markerVbo_ = 0;
    GLsizei markerVertexCount_ = 0;

    // Optional faint CAD reference grid
    GLuint gridVao_ = 0;
    GLuint gridVbo_ = 0;
    GLsizei gridVertexCount_ = 0;
};

}  // namespace render
