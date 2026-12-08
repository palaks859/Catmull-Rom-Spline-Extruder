#include "mesh/RibbonMesh.hpp"

#include <algorithm>
#include <limits>

namespace mesh {

RibbonMeshData RibbonMeshBuilder::build(
    const std::vector<spline::SplineSample>& samples,
    float width) {
    RibbonMeshData data;
    if (samples.size() < 2) {
        return data;
    }

    const float safeWidth = std::max(width, 1e-4f);
    const float halfWidth = 0.5f * safeWidth;
    const std::size_t numSamples = samples.size();
    const std::size_t numSteps = numSamples - 1;

    data.sampleCount = numSamples;
    data.triangleCount = numSteps * 4;
    data.totalArcLength = samples.back().arcLength;

    data.vertices.reserve(numSamples * 3);
    data.centerlinePoints.reserve(numSamples);
    data.indices.reserve(numSteps * 12);

    glm::vec2 bMin(std::numeric_limits<float>::max());
    glm::vec2 bMax(std::numeric_limits<float>::lowest());

    auto expandBounds = [&](const glm::vec2& p) {
        bMin.x = std::min(bMin.x, p.x);
        bMin.y = std::min(bMin.y, p.y);
        bMax.x = std::max(bMax.x, p.x);
        bMax.y = std::max(bMax.y, p.y);
    };

    for (const auto& s : samples) {
        const glm::vec2 leftPos = s.position + s.normal * halfWidth;
        const glm::vec2 centerPos = s.position;
        const glm::vec2 rightPos = s.position - s.normal * halfWidth;
        const float u = s.arcLength / safeWidth;

        data.vertices.push_back({glm::vec3(leftPos, 0.0f), glm::vec2(u, 1.0f)});
        data.vertices.push_back({glm::vec3(centerPos, 0.0f), glm::vec2(u, 0.5f)});
        data.vertices.push_back({glm::vec3(rightPos, 0.0f), glm::vec2(u, 0.0f)});

        data.centerlinePoints.emplace_back(centerPos, 0.0f);

        expandBounds(leftPos);
        expandBounds(centerPos);
        expandBounds(rightPos);
    }

    for (std::size_t i = 0; i < numSteps; ++i) {
        const std::uint32_t l0 = static_cast<std::uint32_t>(i * 3 + 0);
        const std::uint32_t c0 = static_cast<std::uint32_t>(i * 3 + 1);
        const std::uint32_t r0 = static_cast<std::uint32_t>(i * 3 + 2);

        const std::uint32_t l1 = static_cast<std::uint32_t>((i + 1) * 3 + 0);
        const std::uint32_t c1 = static_cast<std::uint32_t>((i + 1) * 3 + 1);
        const std::uint32_t r1 = static_cast<std::uint32_t>((i + 1) * 3 + 2);

        // Left-to-center quad (2 CCW triangles)
        data.indices.push_back(c0);
        data.indices.push_back(c1);
        data.indices.push_back(l1);

        data.indices.push_back(c0);
        data.indices.push_back(l1);
        data.indices.push_back(l0);

        // Center-to-right quad (2 CCW triangles)
        data.indices.push_back(r0);
        data.indices.push_back(r1);
        data.indices.push_back(c1);

        data.indices.push_back(r0);
        data.indices.push_back(c1);
        data.indices.push_back(c0);
    }

    data.bounds.min = bMin;
    data.bounds.max = bMax;
    data.bounds.valid = true;
    return data;
}

}  // namespace mesh
