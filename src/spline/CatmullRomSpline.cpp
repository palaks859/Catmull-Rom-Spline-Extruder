#include "spline/CatmullRomSpline.hpp"

#include <algorithm>
#include <cmath>
#include <glm/geometric.hpp>

namespace spline {

namespace {

constexpr float kMinKnotDelta = 1e-4f;
constexpr float kMinTangentLen = 1e-6f;

float knotInterval(const glm::vec2& a, const glm::vec2& b, float alpha) {
    const float dist = glm::length(b - a);
    const float dt = std::pow(std::max(dist, 0.0f), alpha);
    return std::max(dt, kMinKnotDelta);
}

}  // namespace

void CatmullRomSpline::evaluateSegment(
    const glm::vec2& p0,
    const glm::vec2& p1,
    const glm::vec2& p2,
    const glm::vec2& p3,
    float u,
    float alpha,
    glm::vec2& outPosition,
    glm::vec2& outTangent) {
    u = std::clamp(u, 0.0f, 1.0f);

    const float t0 = 0.0f;
    const float t1 = t0 + knotInterval(p0, p1, alpha);
    const float t2 = t1 + knotInterval(p1, p2, alpha);
    const float t3 = t2 + knotInterval(p2, p3, alpha);

    const float t = t1 + u * (t2 - t1);

    const float inv10 = 1.0f / (t1 - t0);
    const float inv21 = 1.0f / (t2 - t1);
    const float inv32 = 1.0f / (t3 - t2);
    const float inv20 = 1.0f / (t2 - t0);
    const float inv31 = 1.0f / (t3 - t1);

    // First level of Barry-Goldman pyramid and analytical derivatives w.r.t. t
    const glm::vec2 a1 = ((t1 - t) * p0 + (t - t0) * p1) * inv10;
    const glm::vec2 a2 = ((t2 - t) * p1 + (t - t1) * p2) * inv21;
    const glm::vec2 a3 = ((t3 - t) * p2 + (t - t2) * p3) * inv32;

    const glm::vec2 da1 = (p1 - p0) * inv10;
    const glm::vec2 da2 = (p2 - p1) * inv21;
    const glm::vec2 da3 = (p3 - p2) * inv32;

    // Second level
    const glm::vec2 b1 = ((t2 - t) * a1 + (t - t0) * a2) * inv20;
    const glm::vec2 b2 = ((t3 - t) * a2 + (t - t1) * a3) * inv31;

    const glm::vec2 db1 = (a2 - a1) * inv20 + ((t2 - t) * da1 + (t - t0) * da2) * inv20;
    const glm::vec2 db2 = (a3 - a2) * inv31 + ((t3 - t) * da2 + (t - t1) * da3) * inv31;

    // Final position and derivative
    outPosition = ((t2 - t) * b1 + (t - t1) * b2) * inv21;
    glm::vec2 deriv = (b2 - b1) * inv21 + ((t2 - t) * db1 + (t - t1) * db2) * inv21;

    float derivLen = glm::length(deriv);
    if (derivLen < kMinTangentLen) {
        glm::vec2 chord = p2 - p1;
        float chordLen = glm::length(chord);
        if (chordLen >= kMinTangentLen) {
            outTangent = chord / chordLen;
        } else {
            outTangent = glm::vec2(1.0f, 0.0f);
        }
    } else {
        outTangent = deriv / derivLen;
    }
}

std::vector<SplineSample> CatmullRomSpline::sample(
    const std::vector<glm::vec2>& controlPoints,
    int stepsPerSegment,
    float alpha) {
    std::vector<SplineSample> samples;
    const std::size_t n = controlPoints.size();
    if (n < 2) {
        return samples;
    }

    stepsPerSegment = std::max(stepsPerSegment, 1);
    const std::size_t numSegments = n - 1;
    samples.reserve(numSegments * static_cast<std::size_t>(stepsPerSegment) + 1);

    // Synthesize ghost endpoints: P_{-1} = 2*P_0 - P_1, P_{n+1} = 2*P_n - P_{n-1}
    const glm::vec2 ghostStart = 2.0f * controlPoints.front() - controlPoints[1];
    const glm::vec2 ghostEnd = 2.0f * controlPoints.back() - controlPoints[n - 2];

    auto getPoint = [&](std::ptrdiff_t idx) -> const glm::vec2& {
        if (idx < 0) {
            return ghostStart;
        }
        if (idx >= static_cast<std::ptrdiff_t>(n)) {
            return ghostEnd;
        }
        return controlPoints[static_cast<std::size_t>(idx)];
    };

    float cumulativeLength = 0.0f;
    for (std::size_t seg = 0; seg < numSegments; ++seg) {
        const glm::vec2& p0 = getPoint(static_cast<std::ptrdiff_t>(seg) - 1);
        const glm::vec2& p1 = getPoint(static_cast<std::ptrdiff_t>(seg));
        const glm::vec2& p2 = getPoint(static_cast<std::ptrdiff_t>(seg) + 1);
        const glm::vec2& p3 = getPoint(static_cast<std::ptrdiff_t>(seg) + 2);

        const int startStep = (seg == 0) ? 0 : 1;
        for (int step = startStep; step <= stepsPerSegment; ++step) {
            const float u = static_cast<float>(step) / static_cast<float>(stepsPerSegment);
            glm::vec2 pos{};
            glm::vec2 tan{};
            evaluateSegment(p0, p1, p2, p3, u, alpha, pos, tan);

            if (!samples.empty()) {
                cumulativeLength += glm::length(pos - samples.back().position);
            }

            SplineSample s;
            s.position = pos;
            s.tangent = tan;
            s.normal = glm::vec2(-tan.y, tan.x);
            s.arcLength = cumulativeLength;
            samples.push_back(s);
        }
    }

    return samples;
}

}  // namespace spline
