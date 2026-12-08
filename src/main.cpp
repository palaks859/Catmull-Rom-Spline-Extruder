#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include "io/PointsLoader.hpp"
#include "io/Screenshot.hpp"
#include "mesh/RibbonMesh.hpp"
#include "render/Camera2D3D.hpp"
#include "render/RibbonRenderer.hpp"
#include "render/Texture2D.hpp"
#include "spline/CatmullRomSpline.hpp"

namespace {

struct CliOptions {
    std::string pointsPath = "assets/Assignment_Points.txt";
    std::string texturePath = "assets/road_or_pattern.png";
    float width = 0.6f;
    int subdivisions = 24;
    render::RenderMode mode = render::RenderMode::Combined;
    std::string screenshotPath;
    bool quitAfterScreenshot = false;
    bool hideUI = false;
    bool showHelp = false;
};

void printUsage(const char* exeName) {
    std::cout
        << "Usage: " << exeName << " [options]\n"
        << "Options:\n"
        << "  --points <path>       Path to control points file (default: assets/Assignment_Points.txt)\n"
        << "  --texture <path>      Path to PNG/JPEG texture (default: assets/road_or_pattern.png)\n"
        << "  --width <float>       Total ribbon extrusion width (default: 0.6)\n"
        << "  --subdivisions <int>  Steps per spline segment (default: 24)\n"
        << "  --mode <name>         textured | wireframe | both (default: both)\n"
        << "  --screenshot <path>   Capture a PNG screenshot after first frame\n"
        << "  --hide-ui             Hide the ImGui control panel\n"
        << "  --quit                Exit immediately after capturing --screenshot\n"
        << "  -h, --help            Show this help message\n";
}

bool parseCli(int argc, char** argv, CliOptions& opts) {
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "-h" || arg == "--help") {
            opts.showHelp = true;
            return true;
        } else if (arg == "--points" && i + 1 < argc) {
            opts.pointsPath = argv[++i];
        } else if (arg == "--texture" && i + 1 < argc) {
            opts.texturePath = argv[++i];
        } else if (arg == "--width" && i + 1 < argc) {
            opts.width = std::max(0.01f, std::strtof(argv[++i], nullptr));
        } else if (arg == "--subdivisions" && i + 1 < argc) {
            opts.subdivisions = std::clamp(std::atoi(argv[++i]), 1, 256);
        } else if (arg == "--mode" && i + 1 < argc) {
            std::string m = argv[++i];
            std::transform(m.begin(), m.end(), m.begin(), [](unsigned char c) {
                return static_cast<char>(std::tolower(c));
            });
            if (m == "textured") {
                opts.mode = render::RenderMode::Textured;
            } else if (m == "wireframe") {
                opts.mode = render::RenderMode::WireframeOverlay;
            } else if (m == "both" || m == "combined") {
                opts.mode = render::RenderMode::Combined;
            } else {
                std::cerr << "Unknown --mode value: " << m << "\n";
                return false;
            }
        } else if (arg == "--screenshot" && i + 1 < argc) {
            opts.screenshotPath = argv[++i];
        } else if (arg == "--hide-ui") {
            opts.hideUI = true;
        } else if (arg == "--quit") {
            opts.quitAfterScreenshot = true;
        } else {
            std::cerr << "Unknown or incomplete argument: " << arg << "\n";
            return false;
        }
    }
    return true;
}

struct AppState {
    std::vector<glm::vec2> controlPoints;
    mesh::RibbonMeshData meshData;
    render::Camera2D3D camera;
    render::RibbonRenderer renderer;
    render::Texture2D texture;
    render::RenderOptions renderOpts;

    float ribbonWidth = 0.6f;
    int subdivisions = 24;
    bool hideUI = false;

    std::array<char, 512> pointsPathBuf{};
    std::array<char, 512> texturePathBuf{};
    std::array<char, 512> screenshotPathBuf{};
    std::string statusMessage;
    bool statusIsError = false;

    int viewportWidth = 1280;
    int viewportHeight = 800;

    // Mouse interaction state
    int draggingPointIndex = -1;
    bool isPanning = false;
    bool isOrbiting = false;
    glm::vec2 lastMousePos{0.0f, 0.0f};
    glm::vec2 dragPointOffset{0.0f, 0.0f};

    std::size_t totalGLErrors = 0;
};

void copyStringToBuffer(const std::string& s, std::array<char, 512>& buf) {
    std::fill(buf.begin(), buf.end(), '\0');
    const std::size_t len = std::min(s.size(), buf.size() - 1);
    std::memcpy(buf.data(), s.data(), len);
}

void rebuildGeometry(AppState& app) {
    const auto samples = spline::CatmullRomSpline::sample(
        app.controlPoints,
        app.subdivisions,
        spline::CatmullRomSpline::kDefaultAlpha);
    app.meshData = mesh::RibbonMeshBuilder::build(samples, app.ribbonWidth);
    app.renderer.uploadMesh(app.meshData);
    app.renderer.uploadControlPoints(
        app.controlPoints,
        app.renderOpts.hoveredPointIndex,
        app.renderOpts.activePointIndex);
}

void fitCameraToSpline(AppState& app) {
    if (app.meshData.bounds.valid) {
        app.camera.fitToBounds(
            app.meshData.bounds.min,
            app.meshData.bounds.max,
            app.viewportWidth,
            app.viewportHeight,
            1.28f);
    }
}

int hitTestControlPoint(const AppState& app, const glm::vec2& mousePx) {
    constexpr float kPickRadiusPx = 14.0f;
    float bestDistSq = kPickRadiusPx * kPickRadiusPx;
    int bestIndex = -1;

    for (std::size_t i = 0; i < app.controlPoints.size(); ++i) {
        const glm::vec2 screenPt = app.camera.worldToScreen(
            app.controlPoints[i],
            app.viewportWidth,
            app.viewportHeight);
        const glm::vec2 d = screenPt - mousePx;
        const float distSq = d.x * d.x + d.y * d.y;
        if (distSq <= bestDistSq) {
            bestDistSq = distSq;
            bestIndex = static_cast<int>(i);
        }
    }
    return bestIndex;
}

void glfwErrorCallback(int error, const char* description) {
    std::cerr << "[GLFW Error " << error << "] " << description << "\n";
}

}  // namespace

int main(int argc, char** argv) {
    CliOptions cli;
    if (!parseCli(argc, argv, cli)) {
        printUsage(argv[0]);
        return 1;
    }
    if (cli.showHelp) {
        printUsage(argv[0]);
        return 0;
    }

    std::string exeDir;
    if (argc > 0 && argv[0]) {
        std::error_code ec;
        exeDir = std::filesystem::weakly_canonical(argv[0], ec).parent_path().string();
    }

    glfwSetErrorCallback(glfwErrorCallback);
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW.\n";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_SAMPLES, 4);
#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    GLFWwindow* window = glfwCreateWindow(
        1280,
        800,
        "SplineExtruder - Centripetal Catmull-Rom Ribbon",
        nullptr,
        nullptr);
    if (!window) {
        std::cerr << "Failed to create GLFW OpenGL 3.3 Core window.\n";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    if (!gladLoadGLLoader(reinterpret_cast<GLADloadproc>(glfwGetProcAddress))) {
        std::cerr << "Failed to initialize GLAD.\n";
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    glEnable(GL_MULTISAMPLE);

    // Initialize Dear ImGui
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;  // Keep workspace clean from imgui.ini
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 6.0f;
    style.FrameRounding = 4.0f;
    style.GrabRounding = 4.0f;

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330 core");

    AppState app;
    app.ribbonWidth = cli.width;
    app.subdivisions = cli.subdivisions;
    app.renderOpts.mode = cli.mode;
    app.hideUI = cli.hideUI;

    glfwGetFramebufferSize(window, &app.viewportWidth, &app.viewportHeight);
    glViewport(0, 0, app.viewportWidth, app.viewportHeight);

    std::string initError;
    if (!app.renderer.init(initError)) {
        std::cerr << "Renderer initialization failed: " << initError << "\n";
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImGui::DestroyContext();
        glfwDestroyWindow(window);
        glfwTerminate();
        return 1;
    }

    // Resolve and load control points
    const std::string resolvedPoints = io::resolveAssetPath(cli.pointsPath, exeDir);
    copyStringToBuffer(resolvedPoints, app.pointsPathBuf);
    if (!io::loadPointsFromFile(resolvedPoints, app.controlPoints, initError)) {
        std::cerr << initError << " (using default assignment points)\n";
        app.controlPoints = {
            {0.0f, 0.0f},
            {1.0f, 1.0f},
            {2.0f, 3.0f},
            {5.0f, 1.0f},
            {7.0f, 8.0f}
        };
        app.statusMessage = initError;
        app.statusIsError = true;
    }

    // Resolve and load texture (generate procedural PNG if default texture does not exist yet)
    const std::string resolvedTexture = io::resolveAssetPath(cli.texturePath, exeDir);
    copyStringToBuffer(resolvedTexture, app.texturePathBuf);
    copyStringToBuffer("screenshot.png", app.screenshotPathBuf);

    std::error_code fsEc;
    if (std::filesystem::exists(resolvedTexture, fsEc)) {
        if (!app.texture.loadFromFile(resolvedTexture, initError)) {
            std::cerr << initError << " (falling back to procedural pattern)\n";
            app.texture.generateAndSaveProcedural("", initError);
            app.statusMessage = "Texture fallback active";
            app.statusIsError = true;
        }
    } else {
        const std::string targetOut =
            (cli.texturePath == "assets/road_or_pattern.png") ? resolvedTexture : "";
        if (!app.texture.generateAndSaveProcedural(targetOut, initError)) {
            std::cerr << "Procedural texture generation failed: " << initError << "\n";
        } else if (!targetOut.empty()) {
            std::cout << "Generated procedural texture at: " << targetOut << "\n";
        }
    }

    rebuildGeometry(app);
    fitCameraToSpline(app);

    glfwSetWindowUserPointer(window, &app);

    glfwSetFramebufferSizeCallback(window, [](GLFWwindow* win, int w, int h) {
        auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(win));
        if (!state) {
            return;
        }
        state->viewportWidth = std::max(w, 1);
        state->viewportHeight = std::max(h, 1);
        glViewport(0, 0, state->viewportWidth, state->viewportHeight);
    });

    glfwSetKeyCallback(window, [](GLFWwindow* win, int key, int /*scancode*/, int action, int /*mods*/) {
        auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(win));
        if (!state || action != GLFW_PRESS) {
            return;
        }
        if (ImGui::GetIO().WantCaptureKeyboard) {
            return;
        }
        if (key == GLFW_KEY_R) {
            fitCameraToSpline(*state);
        } else if (key == GLFW_KEY_ESCAPE) {
            glfwSetWindowShouldClose(win, GLFW_TRUE);
        }
    });

    glfwSetScrollCallback(window, [](GLFWwindow* win, double /*xoffset*/, double yoffset) {
        auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(win));
        if (!state || ImGui::GetIO().WantCaptureMouse) {
            return;
        }
        double mx = 0.0;
        double my = 0.0;
        glfwGetCursorPos(win, &mx, &my);
        const float zoomFactor = (yoffset > 0.0) ? 0.88f : 1.136f;
        state->camera.zoomAtScreenPoint(
            glm::vec2(static_cast<float>(mx), static_cast<float>(my)),
            state->viewportWidth,
            state->viewportHeight,
            zoomFactor);
    });

    glfwSetMouseButtonCallback(window, [](GLFWwindow* win, int button, int action, int mods) {
        auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(win));
        if (!state) {
            return;
        }

        double mx = 0.0;
        double my = 0.0;
        glfwGetCursorPos(win, &mx, &my);
        const glm::vec2 mousePos(static_cast<float>(mx), static_cast<float>(my));
        state->lastMousePos = mousePos;

        if (action == GLFW_RELEASE) {
            if (button == GLFW_MOUSE_BUTTON_LEFT) {
                state->draggingPointIndex = -1;
                state->renderOpts.activePointIndex = -1;
                state->isOrbiting = false;
                state->renderer.uploadControlPoints(
                    state->controlPoints,
                    state->renderOpts.hoveredPointIndex,
                    state->renderOpts.activePointIndex);
            }
            if (button == GLFW_MOUSE_BUTTON_MIDDLE || button == GLFW_MOUSE_BUTTON_RIGHT) {
                state->isPanning = false;
            }
            return;
        }

        if (ImGui::GetIO().WantCaptureMouse) {
            return;
        }

        if (action == GLFW_PRESS) {
            if (button == GLFW_MOUSE_BUTTON_LEFT) {
                if ((mods & GLFW_MOD_ALT) != 0 && state->camera.is3D()) {
                    state->isOrbiting = true;
                } else {
                    const int hitIdx = hitTestControlPoint(*state, mousePos);
                    if (hitIdx >= 0) {
                        state->draggingPointIndex = hitIdx;
                        state->renderOpts.activePointIndex = hitIdx;
                        glm::vec2 worldHit{};
                        if (state->camera.screenToWorldXY(
                                mousePos,
                                state->viewportWidth,
                                state->viewportHeight,
                                worldHit)) {
                            state->dragPointOffset =
                                state->controlPoints[static_cast<std::size_t>(hitIdx)] - worldHit;
                        } else {
                            state->dragPointOffset = glm::vec2(0.0f);
                        }
                        state->renderer.uploadControlPoints(
                            state->controlPoints,
                            state->renderOpts.hoveredPointIndex,
                            state->renderOpts.activePointIndex);
                    }
                }
            } else if (button == GLFW_MOUSE_BUTTON_MIDDLE || button == GLFW_MOUSE_BUTTON_RIGHT) {
                state->isPanning = true;
            }
        }
    });

    glfwSetCursorPosCallback(window, [](GLFWwindow* win, double xpos, double ypos) {
        auto* state = static_cast<AppState*>(glfwGetWindowUserPointer(win));
        if (!state) {
            return;
        }

        const glm::vec2 mousePos(static_cast<float>(xpos), static_cast<float>(ypos));
        const glm::vec2 delta = mousePos - state->lastMousePos;
        state->lastMousePos = mousePos;

        if (state->draggingPointIndex >= 0) {
            glm::vec2 worldPt{};
            if (state->camera.screenToWorldXY(
                    mousePos,
                    state->viewportWidth,
                    state->viewportHeight,
                    worldPt)) {
                state->controlPoints[static_cast<std::size_t>(state->draggingPointIndex)] =
                    worldPt + state->dragPointOffset;
                rebuildGeometry(*state);
            }
            return;
        }

        if (state->isPanning) {
            state->camera.panByScreenDelta(delta, state->viewportWidth, state->viewportHeight);
            return;
        }

        if (state->isOrbiting) {
            state->camera.orbitByScreenDelta(delta);
            return;
        }

        if (!ImGui::GetIO().WantCaptureMouse) {
            const int hovered = hitTestControlPoint(*state, mousePos);
            if (hovered != state->renderOpts.hoveredPointIndex) {
                state->renderOpts.hoveredPointIndex = hovered;
                state->renderer.uploadControlPoints(
                    state->controlPoints,
                    state->renderOpts.hoveredPointIndex,
                    state->renderOpts.activePointIndex);
            }
        }
    });

    bool screenshotPending = !cli.screenshotPath.empty();
    int frameIndex = 0;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        if (!app.hideUI) {
            ImGui::SetNextWindowPos(ImVec2(14.0f, 14.0f), ImGuiCond_FirstUseEver);
            ImGui::SetNextWindowSize(ImVec2(390.0f, 0.0f), ImGuiCond_FirstUseEver);
            ImGui::Begin("SplineExtruder Controls");
            ImGui::PushItemWidth(180.0f);

            bool meshDirty = false;
            if (ImGui::SliderFloat("Ribbon Width", &app.ribbonWidth, 0.05f, 3.0f, "%.3f")) {
                meshDirty = true;
            }
            if (ImGui::SliderInt("Subdivisions / Seg", &app.subdivisions, 2, 64)) {
                meshDirty = true;
            }
            if (meshDirty) {
                rebuildGeometry(app);
            }

            ImGui::SeparatorText("Render Mode");
            int modeInt = static_cast<int>(app.renderOpts.mode);
            if (ImGui::RadioButton("Textured Ribbon", &modeInt, 0)) {
                app.renderOpts.mode = render::RenderMode::Textured;
            }
            if (ImGui::RadioButton("CAD Wireframe Overlay", &modeInt, 1)) {
                app.renderOpts.mode = render::RenderMode::WireframeOverlay;
            }
            if (ImGui::RadioButton("Combined (Both)", &modeInt, 2)) {
                app.renderOpts.mode = render::RenderMode::Combined;
            }

            if (app.renderOpts.mode == render::RenderMode::Combined) {
                ImGui::Checkbox("Show Wireframe Overlay", &app.renderOpts.showOverlayInCombined);
                ImGui::SliderFloat("Wireframe Alpha", &app.renderOpts.wireframeAlpha, 0.1f, 1.0f, "%.2f");
            }
            ImGui::Checkbox("Show Coordinate Grid", &app.renderOpts.showGrid);

            bool is3D = app.camera.is3D();
            if (ImGui::Checkbox("3D Perspective Tilt (Alt+Drag Orbit)", &is3D)) {
                app.camera.set3D(is3D);
            }

            if (ImGui::Button("Auto-Fit Camera (R)")) {
                fitCameraToSpline(app);
            }

            ImGui::SeparatorText("Assets & Export");
            ImGui::InputText("Points File", app.pointsPathBuf.data(), app.pointsPathBuf.size());
            if (ImGui::Button("Load Points")) {
                std::vector<glm::vec2> loaded;
                std::string err;
                const std::string resolved = io::resolveAssetPath(app.pointsPathBuf.data(), exeDir);
                if (io::loadPointsFromFile(resolved, loaded, err)) {
                    app.controlPoints = std::move(loaded);
                    rebuildGeometry(app);
                    fitCameraToSpline(app);
                    app.statusMessage = "Loaded " + std::to_string(app.controlPoints.size()) + " points.";
                    app.statusIsError = false;
                } else {
                    app.statusMessage = err;
                    app.statusIsError = true;
                }
            }

            ImGui::InputText("Texture File", app.texturePathBuf.data(), app.texturePathBuf.size());
            if (ImGui::Button("Load Texture")) {
                std::string err;
                const std::string resolved = io::resolveAssetPath(app.texturePathBuf.data(), exeDir);
                if (app.texture.loadFromFile(resolved, err)) {
                    app.statusMessage = "Loaded texture (" + std::to_string(app.texture.width()) +
                                        "x" + std::to_string(app.texture.height()) + ").";
                    app.statusIsError = false;
                } else {
                    app.statusMessage = err;
                    app.statusIsError = true;
                }
            }

            ImGui::InputText("Screenshot PNG", app.screenshotPathBuf.data(), app.screenshotPathBuf.size());
            if (ImGui::Button("Export Screenshot")) {
                std::string err;
                if (io::saveFramebufferScreenshotPNG(
                        app.screenshotPathBuf.data(),
                        app.viewportWidth,
                        app.viewportHeight,
                        err)) {
                    app.statusMessage = std::string("Saved ") + app.screenshotPathBuf.data();
                    app.statusIsError = false;
                } else {
                    app.statusMessage = err;
                    app.statusIsError = true;
                }
            }

            if (!app.statusMessage.empty()) {
                const ImVec4 col = app.statusIsError
                                       ? ImVec4(1.0f, 0.45f, 0.45f, 1.0f)
                                       : ImVec4(0.55f, 0.92f, 0.60f, 1.0f);
                ImGui::TextColored(col, "%s", app.statusMessage.c_str());
            }

            ImGui::SeparatorText("Mesh & Spline Stats");
            ImGui::Text("Control Points: %zu", app.controlPoints.size());
            ImGui::Text("Spline Samples: %zu", app.meshData.sampleCount);
            ImGui::Text("Triangles: %zu", app.meshData.triangleCount);
            ImGui::Text("Arc Length: %.3f", app.meshData.totalArcLength);
            ImGui::Text("Texture Anisotropy: %.1fx", app.texture.maxAnisotropyApplied());
            ImGui::Text("GL Errors: %zu", app.totalGLErrors);
            ImGui::TextDisabled("Drag points | Wheel zoom | RMB/MMB pan | R fit");

            ImGui::PopItemWidth();
            ImGui::End();
        }

        ImGui::Render();

        const glm::mat4 mvp = app.camera.viewProjectionMatrix(app.viewportWidth, app.viewportHeight);
        app.renderer.render(
            mvp,
            app.viewportWidth,
            app.viewportHeight,
            app.texture,
            app.renderOpts);

        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

        std::string glErr;
        const std::size_t frameErrors = app.renderer.consumeGLErrors(&glErr);
        if (frameErrors > 0) {
            app.totalGLErrors += frameErrors;
            std::cerr << "[OpenGL Error] " << glErr << "\n";
        }

        // Capture CLI-requested screenshot after 2nd rendered frame so framebuffer is settled
        if (screenshotPending && frameIndex >= 1) {
            std::string shotErr;
            if (io::saveFramebufferScreenshotPNG(
                    cli.screenshotPath,
                    app.viewportWidth,
                    app.viewportHeight,
                    shotErr)) {
                std::cout << "Screenshot saved to: " << cli.screenshotPath << "\n";
            } else {
                std::cerr << "Screenshot error: " << shotErr << "\n";
            }
            screenshotPending = false;
            if (cli.quitAfterScreenshot) {
                glfwSetWindowShouldClose(window, GLFW_TRUE);
            }
        }

        glfwSwapBuffers(window);
        ++frameIndex;
    }

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();

    return (app.totalGLErrors == 0) ? 0 : 2;
}
