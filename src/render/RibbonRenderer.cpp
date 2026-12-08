#include "render/RibbonRenderer.hpp"

#include <cstddef>
#include <glm/vec4.hpp>

namespace render {

namespace {

constexpr const char* kTexturedVS = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;
layout (location = 1) in vec2 aUV;

uniform mat4 uMVP;

out vec2 vUV;

void main() {
    vUV = aUV;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)glsl";

constexpr const char* kTexturedFS = R"glsl(
#version 330 core
in vec2 vUV;

uniform sampler2D uTexture;

out vec4 FragColor;

void main() {
    FragColor = texture(uTexture, vUV);
}
)glsl";

constexpr const char* kSolidVS = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPos;

uniform mat4 uMVP;

void main() {
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)glsl";

constexpr const char* kSolidFS = R"glsl(
#version 330 core
uniform vec4 uColor;

out vec4 FragColor;

void main() {
    FragColor = uColor;
}
)glsl";

// Screen-space extruded crisp polyline shader (works uniformly across all GL 3.3 Core drivers)
constexpr const char* kCenterlineVS = R"glsl(
#version 330 core
layout (location = 0) in vec3 aPosA;
layout (location = 1) in vec3 aPosB;
layout (location = 2) in vec2 aCorner; // x: 0=A, 1=B; y: -1 or +1 perpendicular side

uniform mat4 uMVP;
uniform vec2 uViewportSize;
uniform float uHalfWidthPx;

out float vEdge;

void main() {
    vec4 clipA = uMVP * vec4(aPosA, 1.0);
    vec4 clipB = uMVP * vec4(aPosB, 1.0);

    vec2 ndcA = clipA.xy / max(abs(clipA.w), 1e-5);
    vec2 ndcB = clipB.xy / max(abs(clipB.w), 1e-5);

    vec2 screenA = (ndcA * 0.5 + 0.5) * uViewportSize;
    vec2 screenB = (ndcB * 0.5 + 0.5) * uViewportSize;

    vec2 dir = screenB - screenA;
    float len = length(dir);
    vec2 tangent = (len > 1e-4) ? (dir / len) : vec2(1.0, 0.0);
    vec2 normal = vec2(-tangent.y, tangent.x);

    vec4 clip = mix(clipA, clipB, aCorner.x);
    vec2 offsetPx = normal * (aCorner.y * uHalfWidthPx);
    clip.xy += (offsetPx * 2.0 / max(uViewportSize, vec2(1.0))) * clip.w;

    vEdge = aCorner.y;
    gl_Position = clip;
}
)glsl";

constexpr const char* kCenterlineFS = R"glsl(
#version 330 core
in float vEdge;

uniform vec4 uColor;

out vec4 FragColor;

void main() {
    float alpha = 1.0 - smoothstep(0.65, 1.0, abs(vEdge));
    FragColor = vec4(uColor.rgb, uColor.a * alpha);
}
)glsl";

constexpr const char* kMarkerVS = R"glsl(
#version 330 core
layout (location = 0) in vec3 aWorldPos;
layout (location = 1) in vec2 aOffset;
layout (location = 2) in vec3 aColor;
layout (location = 3) in float aHalfSizePx;

uniform mat4 uMVP;
uniform vec2 uViewportSize;

out vec2 vLocal;
out vec3 vColor;

void main() {
    vec4 clip = uMVP * vec4(aWorldPos, 1.0);
    vec2 offsetNdc = (aOffset * aHalfSizePx * 2.0) / max(uViewportSize, vec2(1.0));
    clip.xy += offsetNdc * clip.w;

    vLocal = aOffset;
    vColor = aColor;
    gl_Position = clip;
}
)glsl";

constexpr const char* kMarkerFS = R"glsl(
#version 330 core
in vec2 vLocal;
in vec3 vColor;

out vec4 FragColor;

void main() {
    float edge = max(abs(vLocal.x), abs(vLocal.y));
    vec3 finalColor = (edge > 0.74) ? vec3(0.08, 0.08, 0.10) : vColor;
    FragColor = vec4(finalColor, 1.0);
}
)glsl";

struct CenterlineVertex {
    glm::vec3 posA;
    glm::vec3 posB;
    glm::vec2 corner;
};

struct MarkerVertex {
    glm::vec3 worldPos;
    glm::vec2 offset;
    glm::vec3 color;
    float halfSizePx;
};

}  // namespace

RibbonRenderer::~RibbonRenderer() {
    destroy();
}

void RibbonRenderer::destroy() {
    auto delVao = [](GLuint& id) {
        if (id != 0) {
            glDeleteVertexArrays(1, &id);
            id = 0;
        }
    };
    auto delBuf = [](GLuint& id) {
        if (id != 0) {
            glDeleteBuffers(1, &id);
            id = 0;
        }
    };

    delVao(ribbonVao_);
    delBuf(ribbonVbo_);
    delBuf(ribbonEbo_);
    delVao(centerlineVao_);
    delBuf(centerlineVbo_);
    delVao(markerVao_);
    delBuf(markerVbo_);
    delVao(gridVao_);
    delBuf(gridVbo_);
}

bool RibbonRenderer::init(std::string& outError) {
    if (!texturedShader_.compileFromSource(kTexturedVS, kTexturedFS, outError)) {
        return false;
    }
    if (!solidShader_.compileFromSource(kSolidVS, kSolidFS, outError)) {
        return false;
    }
    if (!centerlineShader_.compileFromSource(kCenterlineVS, kCenterlineFS, outError)) {
        return false;
    }
    if (!markerShader_.compileFromSource(kMarkerVS, kMarkerFS, outError)) {
        return false;
    }

    // Ribbon VAO/VBO/EBO
    glGenVertexArrays(1, &ribbonVao_);
    glGenBuffers(1, &ribbonVbo_);
    glGenBuffers(1, &ribbonEbo_);

    glBindVertexArray(ribbonVao_);
    glBindBuffer(GL_ARRAY_BUFFER, ribbonVbo_);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ribbonEbo_);

    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, sizeof(mesh::RibbonVertex),
        reinterpret_cast<const void*>(offsetof(mesh::RibbonVertex, position)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE, sizeof(mesh::RibbonVertex),
        reinterpret_cast<const void*>(offsetof(mesh::RibbonVertex, uv)));
    glBindVertexArray(0);

    // Centerline VAO/VBO
    glGenVertexArrays(1, &centerlineVao_);
    glGenBuffers(1, &centerlineVbo_);

    glBindVertexArray(centerlineVao_);
    glBindBuffer(GL_ARRAY_BUFFER, centerlineVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, sizeof(CenterlineVertex),
        reinterpret_cast<const void*>(offsetof(CenterlineVertex, posA)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE, sizeof(CenterlineVertex),
        reinterpret_cast<const void*>(offsetof(CenterlineVertex, posB)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(
        2, 2, GL_FLOAT, GL_FALSE, sizeof(CenterlineVertex),
        reinterpret_cast<const void*>(offsetof(CenterlineVertex, corner)));
    glBindVertexArray(0);

    // Marker VAO/VBO
    glGenVertexArrays(1, &markerVao_);
    glGenBuffers(1, &markerVbo_);

    glBindVertexArray(markerVao_);
    glBindBuffer(GL_ARRAY_BUFFER, markerVbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE, sizeof(MarkerVertex),
        reinterpret_cast<const void*>(offsetof(MarkerVertex, worldPos)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(
        1, 2, GL_FLOAT, GL_FALSE, sizeof(MarkerVertex),
        reinterpret_cast<const void*>(offsetof(MarkerVertex, offset)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(
        2, 3, GL_FLOAT, GL_FALSE, sizeof(MarkerVertex),
        reinterpret_cast<const void*>(offsetof(MarkerVertex, color)));
    glEnableVertexAttribArray(3);
    glVertexAttribPointer(
        3, 1, GL_FLOAT, GL_FALSE, sizeof(MarkerVertex),
        reinterpret_cast<const void*>(offsetof(MarkerVertex, halfSizePx)));
    glBindVertexArray(0);

    buildGridGeometry();

    std::string glErr;
    if (consumeGLErrors(&glErr) > 0) {
        outError = "OpenGL error during RibbonRenderer::init: " + glErr;
        return false;
    }

    outError.clear();
    return true;
}

void RibbonRenderer::buildGridGeometry() {
    std::vector<glm::vec3> lines;
    constexpr int kHalfExtent = 50;
    lines.reserve((kHalfExtent * 2 + 1) * 4);

    for (int i = -kHalfExtent; i <= kHalfExtent; ++i) {
        const float coord = static_cast<float>(i);
        lines.emplace_back(coord, static_cast<float>(-kHalfExtent), -0.02f);
        lines.emplace_back(coord, static_cast<float>(kHalfExtent), -0.02f);
        lines.emplace_back(static_cast<float>(-kHalfExtent), coord, -0.02f);
        lines.emplace_back(static_cast<float>(kHalfExtent), coord, -0.02f);
    }

    glGenVertexArrays(1, &gridVao_);
    glGenBuffers(1, &gridVbo_);
    glBindVertexArray(gridVao_);
    glBindBuffer(GL_ARRAY_BUFFER, gridVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(lines.size() * sizeof(glm::vec3)),
        lines.data(),
        GL_STATIC_DRAW);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(glm::vec3), nullptr);
    glBindVertexArray(0);

    gridVertexCount_ = static_cast<GLsizei>(lines.size());
}

void RibbonRenderer::uploadMesh(const mesh::RibbonMeshData& meshData) {
    glBindVertexArray(ribbonVao_);

    glBindBuffer(GL_ARRAY_BUFFER, ribbonVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(meshData.vertices.size() * sizeof(mesh::RibbonVertex)),
        meshData.vertices.data(),
        GL_DYNAMIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, ribbonEbo_);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(meshData.indices.size() * sizeof(std::uint32_t)),
        meshData.indices.data(),
        GL_DYNAMIC_DRAW);

    glBindVertexArray(0);
    ribbonIndexCount_ = static_cast<GLsizei>(meshData.indices.size());

    updateCenterlineQuadStrip(meshData.centerlinePoints);
}

void RibbonRenderer::updateCenterlineQuadStrip(const std::vector<glm::vec3>& centerlinePoints) {
    if (centerlinePoints.size() < 2) {
        centerlineVertexCount_ = 0;
        return;
    }

    const std::size_t segCount = centerlinePoints.size() - 1;
    std::vector<CenterlineVertex> verts;
    verts.reserve(segCount * 6);

    for (std::size_t i = 0; i < segCount; ++i) {
        const glm::vec3& a = centerlinePoints[i];
        const glm::vec3& b = centerlinePoints[i + 1];

        const CenterlineVertex v00{a, b, {0.0f, -1.0f}};
        const CenterlineVertex v10{a, b, {1.0f, -1.0f}};
        const CenterlineVertex v11{a, b, {1.0f, 1.0f}};
        const CenterlineVertex v01{a, b, {0.0f, 1.0f}};

        verts.push_back(v00);
        verts.push_back(v10);
        verts.push_back(v11);

        verts.push_back(v00);
        verts.push_back(v11);
        verts.push_back(v01);
    }

    glBindBuffer(GL_ARRAY_BUFFER, centerlineVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(verts.size() * sizeof(CenterlineVertex)),
        verts.data(),
        GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    centerlineVertexCount_ = static_cast<GLsizei>(verts.size());
}

void RibbonRenderer::uploadControlPoints(
    const std::vector<glm::vec2>& controlPoints,
    int hoveredIndex,
    int activeIndex) {
    if (controlPoints.empty()) {
        markerVertexCount_ = 0;
        return;
    }

    std::vector<MarkerVertex> verts;
    verts.reserve(controlPoints.size() * 6);

    const glm::vec2 offsets[4] = {
        {-1.0f, -1.0f},
        { 1.0f, -1.0f},
        { 1.0f,  1.0f},
        {-1.0f,  1.0f}
    };

    for (std::size_t i = 0; i < controlPoints.size(); ++i) {
        const bool isStart = (i == 0);
        const bool isHighlighted = (static_cast<int>(i) == hoveredIndex ||
                                    static_cast<int>(i) == activeIndex);

        // Start point P_0 is yellow; all other control points are crisp white
        glm::vec3 color = isStart ? glm::vec3(1.0f, 0.90f, 0.08f) : glm::vec3(1.0f, 1.0f, 1.0f);
        if (isHighlighted) {
            color = isStart ? glm::vec3(1.0f, 0.98f, 0.45f) : glm::vec3(0.45f, 0.85f, 1.0f);
        }

        const float halfSizePx = isHighlighted ? 7.0f : 5.5f;
        const glm::vec3 pos(controlPoints[i].x, controlPoints[i].y, 0.01f);

        verts.push_back({pos, offsets[0], color, halfSizePx});
        verts.push_back({pos, offsets[1], color, halfSizePx});
        verts.push_back({pos, offsets[2], color, halfSizePx});

        verts.push_back({pos, offsets[0], color, halfSizePx});
        verts.push_back({pos, offsets[2], color, halfSizePx});
        verts.push_back({pos, offsets[3], color, halfSizePx});
    }

    glBindBuffer(GL_ARRAY_BUFFER, markerVbo_);
    glBufferData(
        GL_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(verts.size() * sizeof(MarkerVertex)),
        verts.data(),
        GL_DYNAMIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    markerVertexCount_ = static_cast<GLsizei>(verts.size());
}

void RibbonRenderer::render(
    const glm::mat4& mvp,
    int viewportWidth,
    int viewportHeight,
    const Texture2D& texture,
    const RenderOptions& options) {
    // Dark charcoal background (#333333)
    glClearColor(0.2f, 0.2f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST);

    // Optional faint CAD coordinate grid
    if (options.showGrid && gridVertexCount_ > 0) {
        solidShader_.use();
        solidShader_.setMat4("uMVP", mvp);
        solidShader_.setVec4("uColor", glm::vec4(0.26f, 0.26f, 0.28f, 1.0f));
        glBindVertexArray(gridVao_);
        glDrawArrays(GL_LINES, 0, gridVertexCount_);
        glBindVertexArray(0);
    }

    const bool drawTextured =
        (options.mode == RenderMode::Textured || options.mode == RenderMode::Combined);
    const bool drawOverlay =
        (options.mode == RenderMode::WireframeOverlay) ||
        (options.mode == RenderMode::Combined && options.showOverlayInCombined);

    // 1. Textured Ribbon Pass
    if (drawTextured && ribbonIndexCount_ > 0) {
        glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        texturedShader_.use();
        texturedShader_.setMat4("uMVP", mvp);
        texturedShader_.setInt("uTexture", 0);
        texture.bind(0);

        glBindVertexArray(ribbonVao_);
        glDrawElements(GL_TRIANGLES, ribbonIndexCount_, GL_UNSIGNED_INT, nullptr);
        glBindVertexArray(0);
    }

    // 2. CAD Wireframe + Centerline + Control Points Overlay Pass
    if (drawOverlay) {
        // 2a. Triangle wireframe (#6E77D8)
        if (ribbonIndexCount_ > 0) {
            const float alpha = (options.mode == RenderMode::Combined)
                                    ? options.wireframeAlpha
                                    : 0.92f;
            glPolygonMode(GL_FRONT_AND_BACK, GL_LINE);
            glLineWidth(1.0f);

            solidShader_.use();
            solidShader_.setMat4("uMVP", mvp);
            solidShader_.setVec4(
                "uColor",
                glm::vec4(110.0f / 255.0f, 119.0f / 255.0f, 216.0f / 255.0f, alpha));

            glBindVertexArray(ribbonVao_);
            glDrawElements(GL_TRIANGLES, ribbonIndexCount_, GL_UNSIGNED_INT, nullptr);
            glBindVertexArray(0);

            glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
        }

        // 2b. Crisp white centerline polyline (#FFFFFF)
        if (centerlineVertexCount_ > 0) {
            centerlineShader_.use();
            centerlineShader_.setMat4("uMVP", mvp);
            centerlineShader_.setVec2(
                "uViewportSize",
                glm::vec2(static_cast<float>(viewportWidth), static_cast<float>(viewportHeight)));
            centerlineShader_.setFloat("uHalfWidthPx", 1.35f);
            centerlineShader_.setVec4("uColor", glm::vec4(1.0f, 1.0f, 1.0f, 1.0f));

            glBindVertexArray(centerlineVao_);
            glDrawArrays(GL_TRIANGLES, 0, centerlineVertexCount_);
            glBindVertexArray(0);
        }

        // 2c. Control point square markers (P_0 yellow, others white)
        if (markerVertexCount_ > 0) {
            markerShader_.use();
            markerShader_.setMat4("uMVP", mvp);
            markerShader_.setVec2(
                "uViewportSize",
                glm::vec2(static_cast<float>(viewportWidth), static_cast<float>(viewportHeight)));

            glBindVertexArray(markerVao_);
            glDrawArrays(GL_TRIANGLES, 0, markerVertexCount_);
            glBindVertexArray(0);
        }
    }

    glDisable(GL_BLEND);
}

std::size_t RibbonRenderer::consumeGLErrors(std::string* outLastError) {
    std::size_t count = 0;
    GLenum err = GL_NO_ERROR;
    while ((err = glGetError()) != GL_NO_ERROR) {
        ++count;
        if (outLastError) {
            *outLastError = "GL error 0x" + std::to_string(err);
        }
    }
    return count;
}

}  // namespace render
