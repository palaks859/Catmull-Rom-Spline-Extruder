#include "io/Screenshot.hpp"

#include <glad/glad.h>
#include <stb_image_write.h>

#include <cstdint>
#include <vector>

namespace io {

bool saveFramebufferScreenshotPNG(
    const std::string& outputPath,
    int width,
    int height,
    std::string& outError) {
    if (width <= 0 || height <= 0) {
        outError = "Invalid framebuffer dimensions for screenshot.";
        return false;
    }

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(width) *
                                     static_cast<std::size_t>(height) * 4);

    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, width, height, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());

    const GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        outError = "glReadPixels failed with GL error code " + std::to_string(err);
        return false;
    }

    // Ensure opaque alpha in saved PNG and flip vertically (OpenGL origin is bottom-left)
    const int stride = width * 4;
    std::vector<std::uint8_t> flipped(pixels.size());
    for (int y = 0; y < height; ++y) {
        const std::uint8_t* srcRow = &pixels[static_cast<std::size_t>(height - 1 - y) * stride];
        std::uint8_t* dstRow = &flipped[static_cast<std::size_t>(y) * stride];
        for (int x = 0; x < width; ++x) {
            dstRow[x * 4 + 0] = srcRow[x * 4 + 0];
            dstRow[x * 4 + 1] = srcRow[x * 4 + 1];
            dstRow[x * 4 + 2] = srcRow[x * 4 + 2];
            dstRow[x * 4 + 3] = 255;
        }
    }

    if (stbi_write_png(outputPath.c_str(), width, height, 4, flipped.data(), stride) == 0) {
        outError = "stbi_write_png failed to write: " + outputPath;
        return false;
    }

    outError.clear();
    return true;
}

}  // namespace io
