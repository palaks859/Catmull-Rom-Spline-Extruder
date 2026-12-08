#pragma once

#include "spline/CatmullRomSpline.hpp"

#include <cstdint>
#include <glm/vec2.hpp>
#include <glm/vec3.hpp>
#include <vector>

namespace mesh {

struct RibbonVertex {
    glm::vec3 position{0.0f, 0.0f, 0.0f};
    glm::vec2 uv{0.0f, 0.0f};
};

struct BoundingBox2D {
    glm::vec2 min{0.0f, 0.0f};
    glm::vec2 max{0.0f, 0.0f};
    bool valid = false;
};

/**
 * @brief Extruded 3-vertex-per-cross-section ribbon mesh with 4 triangles per step
 *        and arc-length parameterized UVs.
 */
struct RibbonMeshData {
    std::vector<RibbonVertex> vertices;      // 3 * numSamples vertices: (L_i, C_i, R_i)
    std::vector<std::uint32_t> indices;      // 4 triangles * 3 indices per step
    std::vector<glm::vec3> centerlinePoints; // C_i positions for crisp spline overlay
    BoundingBox2D bounds;
    float totalArcLength = 0.0f;
    std::size_t sampleCount = 0;
    std::size_t triangleCount = 0;
};

class RibbonMeshBuilder {
public:
    /**
     * @brief Build ribbon geometry from sampled spline points.
     *
     * For every sample C_i with normal N_i = (-T_y, T_x):
     *   - Left edge   L_i = C_i + N_i * (width / 2), UV = (s_i / width, 1.0)
     *   - Center      C_i,                           UV = (s_i / width, 0.5)
     *   - Right edge  R_i = C_i - N_i * (width / 2), UV = (s_i / width, 0.0)
     *
     * Each strip step [i, i+1] is triangulated into 4 CCW triangles:
     *   - Left-to-center quad:  (C_i, C_{i+1}, L_{i+1}) and (C_i, L_{i+1}, L_i)
     *   - Center-to-right quad: (R_i, R_{i+1}, C_{i+1}) and (R_i, C_{i+1}, C_i)
     */
    static RibbonMeshData build(
        const std::vector<spline::SplineSample>& samples,
        float width);
};

}  // namespace mesh
