#include "io/PointsLoader.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <sstream>

namespace io {

namespace {

std::string trim(const std::string& s) {
    auto isSpace = [](unsigned char ch) { return std::isspace(ch) != 0; };
    auto begin = std::find_if_not(s.begin(), s.end(), isSpace);
    auto end = std::find_if_not(s.rbegin(), s.rend(), isSpace).base();
    if (begin >= end) {
        return {};
    }
    return std::string(begin, end);
}

}  // namespace

bool loadPointsFromFile(
    const std::string& path,
    std::vector<glm::vec2>& outPoints,
    std::string& outError) {
    std::ifstream file(path);
    if (!file.is_open()) {
        outError = "Failed to open points file: " + path;
        return false;
    }

    std::vector<glm::vec2> parsed;
    std::string rawLine;
    std::size_t lineNumber = 0;

    while (std::getline(file, rawLine)) {
        ++lineNumber;
        std::string line = trim(rawLine);
        if (line.empty() || line[0] == '#' ||
            (line.size() >= 2 && line[0] == '/' && line[1] == '/')) {
            continue;
        }

        // Support both "x,y" and "x y" (or mixed whitespace/comma)
        std::replace(line.begin(), line.end(), ',', ' ');
        std::istringstream iss(line);

        float x = 0.0f;
        float y = 0.0f;
        if (!(iss >> x >> y)) {
            outError = "Invalid coordinate syntax at line " +
                       std::to_string(lineNumber) + " in " + path;
            return false;
        }

        std::string trailing;
        if (iss >> trailing) {
            if (trailing[0] != '#' &&
                !(trailing.size() >= 2 && trailing[0] == '/' && trailing[1] == '/')) {
                outError = "Unexpected extra token '" + trailing + "' at line " +
                           std::to_string(lineNumber) + " in " + path;
                return false;
            }
        }

        parsed.emplace_back(x, y);
    }

    if (parsed.size() < 2) {
        outError = "Points file must contain at least 2 control points: " + path;
        return false;
    }

    outPoints = std::move(parsed);
    outError.clear();
    return true;
}

std::string resolveAssetPath(const std::string& path, const std::string& exeDir) {
    namespace fs = std::filesystem;
    std::error_code ec;

    fs::path p(path);
    if (fs::exists(p, ec)) {
        return p.string();
    }

    if (p.is_relative() && !exeDir.empty()) {
        fs::path base(exeDir);
        const fs::path candidates[] = {
            base / p,
            base / ".." / p,
            base / ".." / ".." / p,
            base / ".." / ".." / ".." / p,
        };
        for (const auto& candidate : candidates) {
            if (fs::exists(candidate, ec)) {
                return fs::weakly_canonical(candidate, ec).string();
            }
        }
    }

    return path;
}

}  // namespace io
