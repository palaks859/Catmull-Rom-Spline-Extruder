cmake_minimum_required(VERSION 3.20)

project(SplineExtruder VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Allow older FetchContent subprojects (e.g. glad v0.1.36) on CMake 4.x
if(NOT DEFINED CMAKE_POLICY_VERSION_MINIMUM)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
endif()

include(FetchContent)
find_package(OpenGL REQUIRED)

# ---------------------------------------------------------------------------
# Dependencies via FetchContent
# ---------------------------------------------------------------------------

# 1. GLFW
set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glfw
    GIT_REPOSITORY https://github.com/glfw/glfw.git
    GIT_TAG 3.4
    GIT_SHALLOW TRUE
)

# 2. GLAD (OpenGL 3.3 Core + anisotropic filtering extension)
set(GLAD_PROFILE "core" CACHE STRING "" FORCE)
set(GLAD_API "gl=3.3" CACHE STRING "" FORCE)
set(GLAD_GENERATOR "c" CACHE STRING "" FORCE)
set(GLAD_SPEC "gl" CACHE STRING "" FORCE)
set(GLAD_EXTENSIONS "GL_EXT_texture_filter_anisotropic" CACHE STRING "" FORCE)
set(GLAD_NO_LOADER OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glad
    GIT_REPOSITORY https://github.com/Dav1dde/glad.git
    GIT_TAG v0.1.36
    GIT_SHALLOW TRUE
)

# 3. GLM
set(GLM_BUILD_TESTS OFF CACHE BOOL "" FORCE)
FetchContent_Declare(
    glm
    GIT_REPOSITORY https://github.com/g-truc/glm.git
    GIT_TAG 1.0.1
    GIT_SHALLOW TRUE
)

# 4. stb (stb_image & stb_image_write)
FetchContent_Declare(
    stb
    GIT_REPOSITORY https://github.com/nothings/stb.git
    GIT_TAG 6b5799bae8a1fe3792691ef4b72ae26434c3e799
)

# 5. Dear ImGui
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5
    GIT_SHALLOW TRUE
)

FetchContent_MakeAvailable(glfw glad glm stb imgui)

# Interface target for stb headers
add_library(stb INTERFACE)
target_include_directories(stb INTERFACE ${stb_SOURCE_DIR})

# Static library target for Dear ImGui (GLFW + OpenGL3 backend)
add_library(imgui STATIC
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)
target_include_directories(imgui PUBLIC
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
)
target_link_libraries(imgui PUBLIC glfw glad OpenGL::GL)
target_compile_definitions(imgui PUBLIC IMGUI_IMPL_OPENGL_LOADER_GLAD)

# ---------------------------------------------------------------------------
# SplineExtruder Executable
# ---------------------------------------------------------------------------

add_executable(SplineExtruder
    src/main.cpp
    src/spline/CatmullRomSpline.cpp
    src/mesh/RibbonMesh.cpp
    src/render/Shader.cpp
    src/render/Texture2D.cpp
    src/render/Camera2D3D.cpp
    src/render/RibbonRenderer.cpp
    src/io/PointsLoader.cpp
    src/io/Screenshot.cpp
    src/third_party/stb_impl.cpp
)

target_include_directories(SplineExtruder PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/src
)

target_link_libraries(SplineExtruder PRIVATE
    glfw
    glad
    glm::glm
    stb
    imgui
    OpenGL::GL
)

target_compile_definitions(SplineExtruder PRIVATE
    GLFW_INCLUDE_NONE
)

if(MSVC)
    target_compile_options(SplineExtruder PRIVATE /W4 /utf-8)
else()
    target_compile_options(SplineExtruder PRIVATE -Wall -Wextra -Wpedantic)
    if(MINGW)
        target_link_options(SplineExtruder PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

# Copy assets folder next to the built executable so defaults work from any working dir
add_custom_command(TARGET SplineExtruder POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
        ${CMAKE_CURRENT_SOURCE_DIR}/assets
        $<TARGET_FILE_DIR:SplineExtruder>/assets
    COMMENT "Copying assets directory to binary output directory"
)
