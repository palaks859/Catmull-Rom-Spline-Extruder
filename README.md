# SplineExtruder

A C++17 OpenGL 3.3 Core graphics application for **2D/3D Textured Ribbon Extrusion Along a Centripetal Catmull-Rom Spline**.

## Mathematical & Geometric Design

### 1. Centripetal Catmull-Rom Spline ($\alpha = 0.5$)
Given control points $P_0, P_1, \dots, P_n$, two ghost endpoints are synthesized so the interpolated curve begins exactly at $P_0$ and terminates at $P_n$:
$$P_{-1} = 2P_0 - P_1, \qquad P_{n+1} = 2P_n - P_{n-1}$$

For each segment $(P_{i-1}, P_i, P_{i+1}, P_{i+2})$, the knot sequence is parameterized using chord-length exponent $\alpha = 0.5$:
$$t_0 = 0, \qquad t_{k+1} = t_k + \|P_{i+k} - P_{i+k-1}\|^{\alpha}$$

Using the Barry-Goldman pyramid over $t \in [t_1, t_2]$, both position $C(t)$ and the exact analytical tangent $C'(t)$ are evaluated without cusps or self-intersections under uneven control-point spacing. The unit tangent and perpendicular 2D normal at sample $i$ are:
$$T_i = \frac{C'(t_i)}{\|C'(t_i)\|}, \qquad N_i = (-T_{i,y},\; T_{i,x})$$

### 2. 3-Vertex Ribbon Extrusion & Triangulation
Each segment is subdivided into $N$ steps (default $N = 24$). At every sample point $C_i$, three vertices are emitted across the ribbon width $W$:
- **Left edge:** $L_i = C_i + N_i \cdot \frac{W}{2}$
- **Center spine:** $C_i$
- **Right edge:** $R_i = C_i - N_i \cdot \frac{W}{2}$

Each strip step $[i, i+1]$ is triangulated into **4 counter-clockwise triangles**:
- Left-to-center quad: $(C_i, C_{i+1}, L_{i+1})$ and $(C_i, L_{i+1}, L_i)$
- Center-to-right quad: $(R_i, R_{i+1}, C_{i+1})$ and $(R_i, C_{i+1}, C_i)$

This guarantees a crisp center spine and uniform diagonal triangulation in CAD wireframe mode.

### 3. Arc-Length Parameterized UVs
Cumulative Euclidean arc length $s_i$ along the sampled centerline is accumulated as:
$$s_0 = 0, \qquad s_i = s_{i-1} + \|C_i - C_{i-1}\|$$

Texture coordinates are assigned as:
- $U_i = \frac{s_i}{W}$ (with `GL_REPEAT`, mipmaps, and `GL_EXT_texture_filter_anisotropic`)
- $V \in \{0.0,\; 0.5,\; 1.0\}$ for $(R_i,\; C_i,\; L_i)$

This ensures textures tile at a 1:1 physical aspect ratio with zero stretching regardless of control-point spacing.

## Build Instructions (CMake + FetchContent)

All dependencies (`GLFW 3.4`, `GLAD`, `GLM 1.0.1`, `stb`, and `Dear ImGui v1.91.5`) are automatically fetched via CMake `FetchContent`.

### Windows (MinGW-w64 + Ninja)
```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

### Windows (Visual Studio / MSVC)
```powershell
cmake -S . -B build
cmake --build build --config Release
```

## CLI Usage

Running `SplineExtruder` with no arguments launches immediately using the default assignment points (`assets/Assignment_Points.txt`), default width (`0.6`), and a procedural checkerboard/directional arrow texture (`assets/road_or_pattern.png` generated automatically if absent):

```powershell
.\build\SplineExtruder.exe
```

### Options
- `--points <path>`: Control points file (`x,y` or `x y` per line). Default: `assets/Assignment_Points.txt`
- `--texture <path>`: PNG or JPEG texture file. Default: `assets/road_or_pattern.png`
- `--width <float>`: Total extrusion width. Default: `0.6`
- `--subdivisions <int>`: Subdivisions per spline segment. Default: `24`
- `--mode <textured|wireframe|both>`: Initial render mode. Default: `both`
- `--screenshot <path>`: Save PNG screenshot after rendering.
- `--hide-ui`: Hide the Dear ImGui panel (useful for clean renders).
- `--quit`: Exit immediately after capturing `--screenshot`.

## Interactive Controls
- **Left-Click + Drag** on any control point: Reshape the spline and re-extrude the mesh in real time.
- **Mouse Wheel**: Zoom toward cursor.
- **Middle / Right-Click + Drag**: Pan camera.
- **`R` Key**: Auto-fit camera bounds to the spline.
- **Alt + Left-Click + Drag** (when 3D Perspective Tilt is enabled): Orbit in 3D.
