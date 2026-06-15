# Image Fluid — An Easy-to-Use Stable Fluids Playground

A drop-in playground for the **Stable Fluids** algorithm. Throw any photo
into the window and watch its subject get reborn as a cloud of glowing
dust, sitting inside a dimly-lit recess. Hover the mouse to stir the
fluid — the dust scatters with the flow, then drifts back into the figure.

The point of the project is to make the Stable Fluids math fun to poke at:
load whatever image you want (no preprocessing, no masking — the system
isolates the subject for you), stir, watch, then go open a shader and
change a constant to see what it does.

---

## 1. Install (macOS)

You need Homebrew, CMake, and a couple of graphics libraries:

```bash
brew install cmake glfw glm
```

If you don't have Homebrew yet: https://brew.sh.

The image-subject extractor uses Apple's **Vision Framework** (built into
macOS 14+), so no model downloads or Python environments are required.

## 2. Build

```bash
mkdir -p build && cd build
cmake ..
cmake --build .
```

This produces an executable `./image_fluid` inside `build/`, plus symlinks
to `shaders/` and `assets/` so edits to a shader take effect on the next
run with no rebuild.

## 3. Run

```bash
./image_fluid
```

## Controls

- **Hover the mouse** inside the window — stirs the fluid wherever the
  cursor moves (no click required).
- **Drag an image file onto the window** — load any photo and see it
  reborn as glowing dust. The system extracts the subject for you.
- **O** — open a native file-picker for the same purpose.
- **H** — toggle whether the system cursor is visible inside the window.
- **Esc** — quit.

---

## System architecture

A bird's-eye view of how the runtime is organized. Each box below is an
independently-testable C++ class / namespace with a narrow interface
(texture handles, framebuffer IDs, plain structs). `main.cpp` is the
only place that knows about all of them.

```
INPUT
  · mouse hover ─────────► splat velocity + dye into the fluid grid
  · drop image / O key ──► load → extract subject → reseed particles
  · H / Esc ─────────────► cursor toggle / quit
                                  │
                                  ▼
                  ╔══════════════════════════╗
                  ║   main.cpp orchestrator  ║
                  ║   (event loop + frame    ║
                  ║    pacing + sequencing)  ║
                  ╚═══╤═════╤═════╤═════╤════╝
                      │     │     │     │
        ┌─────────────┘     │     │     └─────────────┐
        │                   │     │                   │
        ▼                   ▼     ▼                   ▼
   ┌─────────┐         ┌──────────┐             ┌──────────┐
   │ Image   │         │  Fluid   │             │ Renderer │
   │Processor│         │  Solver  │             │          │
   │         │         │          │             │ HDR FBO  │
   │ Vision  │         │ curl     │             │ Room     │
   │ (macOS) │         │ vort.    │             │ Edges    │
   │  +      │         │ div.     │             │ Bloom    │
   │ flood-  │         │ Jacobi p │             │ ACES     │
   │ fill    │         │ ∇p subt. │             │ tonemap  │
   │ fallback│         │ advect   │             │          │
   └────┬────┘         └─────┬────┘             └────▲─────┘
        │                    │                       │
        │ silhouette         │ velocity texture      │ HDR scene
        │ (1-ch bytes)       │ (RG32F)               │ texture
        ▼                    ▼                       │
        ┌────────────────────────────────────────┐   │
        │           Particle System              │   │
        │       (Transform Feedback VBOs)        │   │
        │  buddha dust + dune sand + erosion     │───┘
        └────────────────────────────────────────┘
                                  │
                                  ▼
                          ┌──────────────┐
                          │ GLFW window  │
                          └──────────────┘

  Side modules:  HUD (text overlay), FileDialog (NSOpenPanel),
                 Shader (GLSL compile/link helper).
```

The data flows that hold it together:

- **Image bytes → mask** — `ImageProcessor` returns a `Silhouette`
  struct (CPU-side byte array). This is the only CPU↔CPU hand-off; the
  rest of the pipeline stays on the GPU.
- **Mask → particle seeds** — `ParticleSystem::reload` consumes the
  silhouette and uploads per-particle home positions into a VBO.
- **Mouse hover → fluid grid** — `FluidSolver::splat` injects velocity
  and dye at the cursor's normalized position every frame the cursor
  is inside the window and has moved.
- **Fluid → particles** — every frame, `ParticleSystem::update` binds
  `FluidSolver::velocityTexture()` and reads it in the particle update
  shader to advect the buddha dust.
- **Particles → HDR** — particles render with additive blending into
  the `Renderer`'s HDR scene buffer.
- **HDR → display** — `Renderer::composite` runs bloom + ACES tonemap
  into the default framebuffer; GLFW swaps the buffer to the screen.

What makes it a *system* rather than a one-off algorithm demo:

- Each subsystem can be swapped or extended independently (e.g.,
  replace Vision with a different segmentation model and the rest of
  the pipeline is unchanged).
- The image preprocessing is general enough to accept any user-supplied
  photo at runtime — no offline mask preparation step.
- State is owned by each subsystem and persists across frames
  (fluid ping-pong textures, particle ping-pong VBOs, bloom mipmap
  pyramid), all coordinated by the orchestrator.

---

## The stack

This is a Stable Fluids implementation, but a handful of supporting
techniques are what let it accept arbitrary images and render the result
without looking like a 1999 demo. The full pipeline:

### 1. Fluid simulation — Jos Stam's Stable Fluids (2D)

Implemented as a chain of fragment-shader passes that ping-pong between
framebuffers (macOS's OpenGL 4.1 has no compute shaders, so this is the
GPU-Gems-style port).

Each timestep runs, in order:

| Pass | What it does | Shader |
|------|--------------|--------|
| Curl | `∇ × v` — local rotation magnitude | `curl.frag` |
| Vorticity confinement | Re-injects small swirls eaten by numerical dissipation | `vorticity.frag` |
| Divergence | `∇ · v` for the pressure solve | `divergence.frag` |
| Pressure (Jacobi) | 30 iterations of Poisson relaxation | `pressure.frag` |
| Gradient subtract | `v ← v − ∇p` — project to divergence-free | `gradient_subtract.frag` |
| Advect velocity | Semi-Lagrangian: trace back along `−v·dt`, sample | `advect.frag` |
| Advect dye | Same advection, applied to the color field | `advect.frag` |

Mouse hover injects velocity and dye via a Gaussian splat
(`splat.frag`). Velocity uses an `RG32F` texture; dye uses `RGBA16F`.
Pressure uses `R32F`. Code: [`src/FluidSolver.{h,cpp}`](src/FluidSolver.cpp).

### 2. Subject extraction — Apple Vision (with flood-fill fallback)

So any photo works as input, regardless of background:

- **Primary path (`ImageProcessor.mm`)**: Apple Vision Framework's
  `VNGenerateForegroundInstanceMaskRequest` — the same neural net that
  powers iOS's "lift subject from background" feature. Works on cluttered
  backdrops, animals, statues, products, food. Runs on the Apple Neural
  Engine, no model files to ship.
- **Fallback (`ImageProcessor.cpp`)**: corner flood-fill background
  removal. If Vision is unavailable or finds no subject, falls back to
  this older path, which works on plain/gradient backdrops only.

Output is a single-channel grayscale silhouette with contrast-stretched
brightness on the subject (so the particle cloud retains internal shading).

### 3. GPU particle system — Transform Feedback

OpenGL 4.1 on macOS has no compute shaders, so particle updates run as a
vertex shader (`particle_update.vert`) with `GL_RASTERIZER_DISCARD`
enabled and the outputs captured to a second VBO via transform feedback
(ping-pong). Three particle "species" share one buffer (distinguished by
a `type` attribute):

- **Buddha dust (type 0)**: one particle per bright silhouette pixel,
  advected by the fluid velocity field, pulled back to a "home" position
  by a spring force (`F = k·(home − pos)`). Stirring scatters it; it
  reforms when you stop.
- **Dune sand (type 1)**: gravity-driven grains that settle into a
  dune-shaped pile under the figure.
- **Ambient erosion (type 2)**: small pool of grains that continuously
  shed off the silhouette edge — a horizontal outward kick, then a
  floaty descent with per-grain "falling-leaf" lateral sway (two
  sinusoidal oscillators at different per-grain frequencies). Conveys
  ongoing decay without ever removing particles from the figure itself.

Code: [`src/ParticleSystem.{h,cpp}`](src/ParticleSystem.cpp).

### 4. HDR rendering + bloom + ACES tonemap

- Scene is rendered into an `RGBA16F` HDR framebuffer with **additive
  particle blending**.
- A **separable Gaussian bloom** runs at half resolution: bright-pass
  extract → ping-pong horizontal/vertical blur ×4 → composite back.
- **ACES filmic tonemap** in the composite pass (`composite.frag`) maps
  HDR back into display range and gives the "holy glow" look without
  blowing out highlights.

Code: [`src/Renderer.{h,cpp}`](src/Renderer.cpp) +
`bloom_bright.frag`, `blur.frag`, `composite.frag`.

### 5. The recessed "shadow box"

The scene sits inside a 5-walled recess (back, floor, ceiling, two
sides) rendered with Cornell-box style per-face shading
(`room.frag`) — different base grays per face, soft contact-shadow
toward corners (ambient-occlusion approximation), drifting fbm haze,
and a soft halo behind the figure.

Structural edges are drawn as **screen-space-thickened line ribbons**:
each edge is a triangle strip whose vertex shader extrudes the line by a
fixed pixel width perpendicular to its screen-space direction. The
fragment shader gives them a Gaussian cross-section, low-frequency
"ink-running-thin" intensity dropouts (so the lines breathe rather than
sit as rigid CAD strokes), and a depth-aware brightness shape so they
dissolve into the dark at the front opening rather than caging the
figure. Code: `box.vert`, `box.frag`.

### 6. Native macOS bits

- **File dialog**: Cocoa `NSOpenPanel` via Objective-C++
  (`FileDialog.mm`).
- **Drag-and-drop loading**: GLFW `glfwSetDropCallback`.
- **HUD overlay**: minimal bitmap font rendered as a textured quad
  (`HUD.cpp`).

---

## Re-running after editing a shader

`build/shaders` and `build/assets` are symlinks back to the source
folders, so changing a GLSL file and re-running `./image_fluid` picks up
the new shader immediately — no rebuild needed. Only changes to `.cpp`
or `.mm` files require `cmake --build .`.

## Project layout

```
src/
  main.cpp              Event loop, hover-splat input, drop callback
  FluidSolver.{h,cpp}   2D Stable Fluids solver
  ParticleSystem.{h,cpp}  Buddha dust + sand + ambient erosion grains
  ImageProcessor.h      Public silhouette extraction API
  ImageProcessor.mm     Vision Framework path (primary)
  ImageProcessor.cpp    Flood-fill path (fallback)
  Renderer.{h,cpp}      HDR target, room/edge geometry, bloom, composite
  Shader.{h,cpp}        GLSL compile/link helper
  FileDialog.{h,mm}     Cocoa NSOpenPanel wrapper
  HUD.{h,cpp}           On-screen text overlay

shaders/
  Stable Fluids:        splat, advect, curl, vorticity, divergence,
                        pressure, gradient_subtract
  Particles:            particle_update, particle_render
  Recessed box:         room, box (edges)
  Post-process:         bloom_bright, blur, composite, fullscreen
  Misc:                 hud, debug_raw

assets/
  Default seed images.

external/
  GLAD (OpenGL loader) and stb image libraries.
```

## Tweaking knobs

A non-exhaustive list of "open this file, change this constant, see what
happens":

| What you want to change | File | Constant |
|---|---|---|
| Pressure-solver convergence | `FluidSolver.h` | `pressureIterations` |
| Vorticity strength (swirliness) | `FluidSolver.h` | `curlStrength` |
| Velocity / dye dissipation | `FluidSolver.h` | `*Dissipation` |
| Splat radius | `main.cpp` | `fluid.splat(..., radius=0.0008)` |
| Buddha dust particle cap | `main.cpp` | `particles.init(..., 150000, ...)` |
| Spring stiffness (figure reform) | `ParticleSystem.h` | `springK` |
| Fluid influence on dust | `ParticleSystem.h` | `fluidInfluence` |
| Bloom threshold / strength | `Renderer.h` | `bloomThreshold`, `bloomStrength` |
| ACES exposure | `Renderer.h` | `exposure` |
| Ambient erosion fall speed | `particle_update.vert` | `uGravity * 0.45`, terminal `-0.13` |
| Edge ribbon width / color | `Renderer.cpp` | `uHalfWidthPx`, `uColor` |

## License / credits

Stable Fluids: Jos Stam (1999). The GPU port follows the GPU Gems 3
fragment-shader-pipeline style. Image subject extraction:
Apple Vision Framework. Bundled headers: GLAD, stb_image, stb_image_write.
