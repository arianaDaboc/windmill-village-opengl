# Windmill Village: Photorealistic OpenGL Scene

A real-time, photorealistic 3D scene written in **C++17** and **modern OpenGL 4.1 (core profile)** with GLSL shaders.
It shows a small countryside village built around an old windmill, at dusk, during a rain storm, and lets the user explore and manipulate it with the mouse and keyboard.

Every mesh and every texture in the scene is **generated procedurally in code**, so the project uses no external models or images.

## Demo

https://github.com/user-attachments/assets/13d0e85b-11bd-4bba-8dfd-02d1e82c6a41

If the player does not load, [open the demo video in the browser](https://github.com/user-attachments/assets/13d0e85b-11bd-4bba-8dfd-02d1e82c6a41).

---

## Screenshots

| Dusk in the rain (start view) | Night: moon, street lamps, flashlight |
|:---:|:---:|
| ![Start view](media/start.jpg) | ![Night](media/night.jpg) |
| **Day: overview of the village** | **Dusk: the cart and the plaza** |
| ![Day](media/day.jpg) | ![Dusk](media/dusk.jpg) |
| **Night storm at the pond** | **Wireframe / flat shading** |
| ![Storm at the pond](media/storm-pond.jpg) | ![Wireframe](media/wireframe.jpg) |

---

## Features

The features are grouped by the requirements of the project.

| Requirement | What the application does |
|---|---|
| **Scene visualisation** (scaling, translation, rotation, camera) | Free first-person camera (move, look, zoom); select any object and translate, rotate and scale it with the keyboard or the mouse; **animated camera tour** along a closed Catmull-Rom spline |
| **Light sources** | Directional **sun / moon** (global), **7 point lights** (6 street lamps + a moving cart lantern, with flicker), **2 spot lights** (camera flashlight and a sweeping search light with a visible beam); smooth day / dusk / night presets |
| **Solid, wireframe, polygonal & smooth** | Solid, wireframe and point rendering; smooth or flat (polygonal) shading using face normals from `dFdx/dFdy` |
| **Textures & materials** | 12 procedural tileable materials (value noise, fBm, Worley noise) with **normal maps**, full **mipmaps** and **16× anisotropic filtering**; sRGB colour textures; terrain texture splatting with slope-based rock; per-material specular / shininess / emissive |
| **Shadows** | **Shadow mapping** (2048² depth map) with 3×3 **PCF** soft edges and slope-scaled bias; animated and wind-swayed objects cast moving shadows |
| **Animation of object components** | Hierarchical windmill (cap turns into the wind → hub → 4 sails), cart driving around the road with rolling wheels, swaying trees, water waves, flickering lights, moving clouds |
| **Photo-realism & algorithms** | **Rain particle system** (6000 drops with splashes, colliding with terrain, water and roofs), **wind** with gusts, height-based exponential **fog**, **lightning**, wet surfaces, **AABB collision detection** for the camera, the rain and the cart, Fresnel water reflections, **HDR + bloom + ACES tone mapping**, **MSAA**, frustum culling |
| **Documentation** | Full project documentation in [`docs/`](docs) ([PDF](docs/Documentation.pdf) · [DOCX](docs/Documentation.docx)) |

### Rendering pipeline

Each frame is rendered in five passes:

1. **Shadow pass**: depth from the sun into a 2048 × 2048 shadow map
2. **Scene pass**: sky, objects, transparent water, light beam and rain into a multisampled HDR framebuffer
3. **Resolve**: MSAA → HDR texture
4. **Bloom**: bright-pass extraction at half resolution + separable Gaussian blur
5. **Post-processing**: bloom composite, ACES filmic tone mapping and gamma correction

---

## Controls

The list of commands is also printed in the console at start-up (press **H** to show it again). The window title shows the FPS and the current state.

| Category | Key / mouse | Action |
|---|---|---|
| **Camera** | `W` `A` `S` `D` | Move forward / left / back / right |
| | `Space` / `C` | Move up / down |
| | `Shift` | Move faster |
| | Mouse / scroll wheel | Look around / zoom |
| | `M` | Free / capture the mouse cursor |
| | `T` | Start / stop the animated camera tour |
| **Objects** | `Tab` / `Shift+Tab` | Select next / previous object |
| | Arrow keys, `PgUp` / `PgDn` | Translate the selected object |
| | `Q` / `E` | Rotate the selected object |
| | `Z` / `X` | Tilt the selected object |
| | Left mouse drag | Rotate the selected object with the mouse |
| | `+` / `−`, `Ctrl` + scroll | Scale the selected object |
| | `Backspace` | Reset the selected object |
| **Display** | `1` / `2` / `3` | Solid / wireframe / points |
| | `4` | Flat (polygonal) or smooth shading |
| | `5` | Texture filtering (nearest → bilinear → trilinear → anisotropic) |
| | `6` / `7` | Normal maps on/off / textures on/off |
| | `B` | Bloom on/off |
| | `F3` | Anti-aliasing (2×, 4×, off) |
| **Lights** | `N` | Day / dusk / night |
| | `K` | Sun or moon on/off |
| | `L` | Street lamps and lantern on/off |
| | `F` | Flashlight (spot light attached to the camera) |
| | `J` | Search light |
| | `O` | Shadows on/off |
| **Weather** | `R` | Rain on/off |
| | `G` | Fog on/off |
| | `[` / `]` | Fog density − / + |
| | `,` / `.` | Wind strength − / + |
| **Other** | `V` | Collisions on/off |
| | `P` | Pause animations |
| | `F12` | Save a screenshot (PNG) |
| | `H` | Help |
| | `Esc` | Quit |

---

## Building and running

Requires Windows, Visual Studio 2022 (*Desktop development with C++*) and a GPU with OpenGL 4.1. All dependencies are included.

1. Clone the repository and open `GPScene.sln`.
2. Select **x64** and **Release**.
3. Press **F5**.

---

## Project structure

```
.
├── GPScene.sln                 Visual Studio 2022 solution
├── CMakeLists.txt              alternative CMake build
├── GPScene/
│   ├── GPScene.vcxproj
│   ├── src/
│   │   ├── main.cpp            window, input, render passes, post-processing
│   │   ├── Scene.cpp / .h      world construction, animation, collisions, drawing
│   │   ├── Mesh.cpp / .h       procedural geometry (Geo::*): terrain, boxes, cylinders, roofs…
│   │   ├── Texture.cpp / .h    procedural textures + normal maps (Tex::*)
│   │   ├── Rain.cpp / .h       rain particle system with splashes
│   │   ├── Shader.cpp / .h     GLSL program loading
│   │   ├── Camera.h            first-person camera
│   │   └── Common.h
│   ├── shaders/                scene, depth (shadows), sky, rain, bright, blur, post
│   └── textures/               optional photo textures
├── external/                   GLFW 3.4, glad, GLM 1.0.1, stb
├── docs/                       project documentation (PDF, DOCX)
└── media/                      demo video and screenshots
```

---

## Third-party libraries

| Library | Role | License |
|---|---|---|
| [GLFW 3.4](https://www.glfw.org/) | window, OpenGL context, input | zlib |
| [glad](https://github.com/Dav1dde/glad) | OpenGL 4.1 core function loader | MIT |
| [GLM 1.0.1](https://github.com/g-truc/glm) | vector and matrix math | MIT |
| [stb_image / stb_image_write](https://github.com/nothings/stb) | optional image textures, PNG screenshots | public domain |
