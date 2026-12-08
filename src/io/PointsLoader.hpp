#pragma once

#include <glm/vec2.hpp>
#include <string>
#include <vector>

namespace io {

/**
 * @brief Load 2D control points from a text file with "x,y" or "x y" per line.
 *        Empty lines and lines starting with '#' or '//' are ignored.
 */
bool loadPointsFromFile(
    const std::string& path,
    std::vector<glm::vec2>& outPoints,
    std::string& outError);

/**
 * @brief Resolve an input or asset path relative to CWD or the executable directory.
 */
std::string resolveAssetPath(const std::string& path, const std::string& exeDir);

}  // namespace io
