#pragma once

#include <glm/vec2.hpp>
#include <vector>

namespace spline {

struct SplineSample {
    glm::vec2 position{0.0f, 0.0f};
    glm::vec2 tangent{1.0f, 0.0f};
    glm::vec2 normal{0.0f, 1.0f};
    float arcLength = 0.0f;
};

/**
 * @brief Centripetal Catmull-Rom spline evaluator (alpha = 0.5).
 *
 * Synthesizes ghost endpoints P_{-1} = 2*P_0 - P_1 and P_{n+1} = 2*P_n - P_{n-1}
 * so the curve interpolates all control points from P_0 to P_n with C^1 continuity
 * and zero cusps or self-intersections under uneven point spacing.
 */
class CatmullRomSpline {
public:
    static constexpr float kDefaultAlpha = 0.5f;

    /**
     * @brief Sample the centripetal Catmull-Rom spline across all segments.
     * @param controlPoints Input 2D control points (requires >= 2 points for non-empty output).
     * @param stepsPerSegment Number of subdivisions per segment (minimum 1, default 24).
     * @param alpha Parameterization exponent (0.5 = centripetal).
     * @return Ordered samples along the spline with exact analytical tangents, normals, and cumulative arc length.
     */
    static std::vector<SplineSample> sample(
        const std::vector<glm::vec2>& controlPoints,
        int stepsPerSegment = 24,
        float alpha = kDefaultAlpha);

    /**
     * @brief Evaluate position and analytical derivative on a single Catmull-Rom segment.
     */
    static void evaluateSegment(
        const glm::vec2& p0,
        const glm::vec2& p1,
        const glm::vec2& p2,
        const glm::vec2& p3,
        float u,
        float alpha,
        glm::vec2& outPosition,
        glm::vec2& outTangent);
};

}  // namespace spline
