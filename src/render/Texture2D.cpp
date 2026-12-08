#include "render/Texture2D.hpp"

#include <stb_image.h>
#include <stb_image_write.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace render {

Texture2D::~Texture2D() {
    destroy();
}

Texture2D::Texture2D(Texture2D&& other) noexcept
    : textureId_(other.textureId_),
      width_(other.width_),
      height_(other.height_),
      anisotropyApplied_(other.anisotropyApplied_) {
    other.textureId_ = 0;
    other.width_ = 0;
    other.height_ = 0;
    other.anisotropyApplied_ = 1.0f;
}

Texture2D& Texture2D::operator=(Texture2D&& other) noexcept {
    if (this != &other) {
        destroy();
        textureId_ = other.textureId_;
        width_ = other.width_;
        height_ = other.height_;
        anisotropyApplied_ = other.anisotropyApplied_;
        other.textureId_ = 0;
        other.width_ = 0;
        other.height_ = 0;
        other.anisotropyApplied_ = 1.0f;
    }
    return *this;
}

void Texture2D::destroy() {
    if (textureId_ != 0) {
        glDeleteTextures(1, &textureId_);
        textureId_ = 0;
    }
    width_ = 0;
    height_ = 0;
    anisotropyApplied_ = 1.0f;
}

bool Texture2D::uploadRGBA(int width, int height, const unsigned char* pixels, std::string& outError) {
    if (!pixels || width <= 0 || height <= 0) {
        outError = "Invalid image pixel buffer.";
        return false;
    }

    destroy();

    glGenTextures(1, &textureId_);
    glBindTexture(GL_TEXTURE_2D, textureId_);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        GL_RGBA8,
        width,
        height,
        0,
        GL_RGBA,
        GL_UNSIGNED_BYTE,
        pixels);

    glGenerateMipmap(GL_TEXTURE_2D);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    anisotropyApplied_ = 1.0f;
    if (GLAD_GL_EXT_texture_filter_anisotropic) {
        GLfloat maxAniso = 1.0f;
        glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAniso);
        anisotropyApplied_ = std::clamp(maxAniso, 1.0f, 16.0f);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, anisotropyApplied_);
    }

    glBindTexture(GL_TEXTURE_2D, 0);

    const GLenum err = glGetError();
    if (err != GL_NO_ERROR) {
        outError = "OpenGL error during texture upload: " + std::to_string(err);
        destroy();
        return false;
    }

    width_ = width;
    height_ = height;
    outError.clear();
    return true;
}

bool Texture2D::loadFromFile(const std::string& path, std::string& outError) {
    stbi_set_flip_vertically_on_load(1);
    int w = 0;
    int h = 0;
    int channels = 0;
    unsigned char* data = stbi_load(path.c_str(), &w, &h, &channels, 4);
    if (!data) {
        const char* reason = stbi_failure_reason();
        outError = "Failed to load texture '" + path + "': " + (reason ? reason : "unknown error");
        return false;
    }

    const bool ok = uploadRGBA(w, h, data, outError);
    stbi_image_free(data);
    return ok;
}

bool Texture2D::generateAndSaveProcedural(const std::string& outputPath, std::string& outError) {
    constexpr int kSize = 512;
    std::vector<std::uint8_t> pngPixels(static_cast<std::size_t>(kSize) * kSize * 4);

    // Build top-to-bottom pixel buffer for PNG output (v=1 at top, v=0 at bottom)
    for (int y = 0; y < kSize; ++y) {
        const float v = 1.0f - (static_cast<float>(y) + 0.5f) / static_cast<float>(kSize);
        for (int x = 0; x < kSize; ++x) {
            const float u = (static_cast<float>(x) + 0.5f) / static_cast<float>(kSize);

            // 8x8 high-contrast slate/charcoal checkerboard base
            const int cellX = static_cast<int>(std::floor(u * 8.0f));
            const int cellY = static_cast<int>(std::floor(v * 8.0f));
            const bool lightCell = ((cellX + cellY) & 1) == 0;

            std::uint8_t r = lightCell ? 76 : 44;
            std::uint8_t g = lightCell ? 84 : 49;
            std::uint8_t b = lightCell ? 98 : 60;

            // Subtle grid hairline at tile boundary (u=0/1) to visualize exact 1.0*width repeat
            if (u < 0.015f || u > 0.985f) {
                r = 110;
                g = 122;
                b = 148;
            }

            // Crisp outer edge curb stripes along v=0 and v=1
            if (v < 0.06f || v > 0.94f) {
                r = 240;
                g = 244;
                b = 248;
            } else if ((v >= 0.06f && v < 0.095f) || (v > 0.905f && v <= 0.94f)) {
                r = 242;
                g = 176;
                b = 42;
            }

            // Center dashed divider line along v = 0.5
            const float distCenter = std::abs(v - 0.5f);
            if (distCenter < 0.018f && (u < 0.28f || (u > 0.36f && u < 0.44f))) {
                r = 245;
                g = 245;
                b = 245;
            }

            // High-contrast directional chevron/arrow pointing in +U (tangent direction)
            const float dy = std::abs(v - 0.5f);
            bool inArrow = false;
            // Arrow shaft
            if (u >= 0.52f && u <= 0.72f && dy <= 0.065f) {
                inArrow = true;
            }
            // Arrow head (triangle tip at u = 0.90)
            if (u >= 0.70f && u <= 0.90f) {
                const float headHalfHeight = (0.90f - u) / 0.20f * 0.21f;
                if (dy <= headHalfHeight) {
                    inArrow = true;
                }
            }
            // Secondary subtle chevron near u = 0.22
            const float chevU = 0.22f - std::abs(v - 0.5f) * 0.65f;
            if (u >= chevU - 0.045f && u <= chevU + 0.045f && dy <= 0.22f && dy >= 0.05f) {
                r = 66;
                g = 198;
                b = 245;
            }

            if (inArrow) {
                r = 250;
                g = 204;
                b = 46;
            }

            const std::size_t idx = (static_cast<std::size_t>(y) * kSize + x) * 4;
            pngPixels[idx + 0] = r;
            pngPixels[idx + 1] = g;
            pngPixels[idx + 2] = b;
            pngPixels[idx + 3] = 255;
        }
    }

    // Save PNG to disk if a path is provided
    if (!outputPath.empty()) {
        std::error_code ec;
        const std::filesystem::path p(outputPath);
        if (p.has_parent_path()) {
            std::filesystem::create_directories(p.parent_path(), ec);
        }
        stbi_write_png(outputPath.c_str(), kSize, kSize, 4, pngPixels.data(), kSize * 4);
    }

    // Flip vertically for OpenGL upload (matching stbi_set_flip_vertically_on_load(1))
    std::vector<std::uint8_t> glPixels(pngPixels.size());
    const int stride = kSize * 4;
    for (int y = 0; y < kSize; ++y) {
        const std::uint8_t* src = &pngPixels[static_cast<std::size_t>(kSize - 1 - y) * stride];
        std::uint8_t* dst = &glPixels[static_cast<std::size_t>(y) * stride];
        std::copy(src, src + stride, dst);
    }

    return uploadRGBA(kSize, kSize, glPixels.data(), outError);
}

void Texture2D::bind(GLuint unit) const {
    glActiveTexture(GL_TEXTURE0 + unit);
    glBindTexture(GL_TEXTURE_2D, textureId_);
}

}  // namespace render
