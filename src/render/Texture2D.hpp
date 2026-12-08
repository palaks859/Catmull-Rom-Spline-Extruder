#pragma once

#include <glad/glad.h>
#include <string>

namespace render {

class Texture2D {
public:
    Texture2D() = default;
    ~Texture2D();

    Texture2D(const Texture2D&) = delete;
    Texture2D& operator=(const Texture2D&) = delete;
    Texture2D(Texture2D&& other) noexcept;
    Texture2D& operator=(Texture2D&& other) noexcept;

    /**
     * @brief Load a PNG/JPEG image from disk with mipmaps, GL_REPEAT, and anisotropic filtering.
     */
    bool loadFromFile(const std::string& path, std::string& outError);

    /**
     * @brief Generate a high-contrast 512x512 procedural checkerboard + directional arrow PNG
     *        at `outputPath` (creating parent directories if needed) and upload it to OpenGL.
     */
    bool generateAndSaveProcedural(const std::string& outputPath, std::string& outError);

    void bind(GLuint unit = 0) const;
    GLuint id() const { return textureId_; }
    int width() const { return width_; }
    int height() const { return height_; }
    float maxAnisotropyApplied() const { return anisotropyApplied_; }

private:
    bool uploadRGBA(int width, int height, const unsigned char* pixels, std::string& outError);
    void destroy();

    GLuint textureId_ = 0;
    int width_ = 0;
    int height_ = 0;
    float anisotropyApplied_ = 1.0f;
};

}  // namespace render
