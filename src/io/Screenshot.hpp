#pragma once

#include <string>

namespace io {

/**
 * @brief Capture the current OpenGL default framebuffer (back or front) and write a PNG file.
 */
bool saveFramebufferScreenshotPNG(
    const std::string& outputPath,
    int width,
    int height,
    std::string& outError);

}  // namespace io
