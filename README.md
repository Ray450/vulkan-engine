# Vulkan Engine

A C/C++ Vulkan 1.3 graphics and audio engine with native OS windowing (Win32, X11, Wayland), custom CPU/GPU memory allocators, GPU compute/raytracing, and a real-time stereo audio engine — relying only on the LunarG Vulkan SDK and single-header libraries (stb, miniaudio, tinysoundfont).

## Layout

```text
core/
  graphics/
    vulkan/         Modular Vulkan 1.3 backend (device, swapchain, sync, command,
                    pipelines, descriptors, typed buffers, textures, shadow mapping,
                    screenshots, compute, BVH compute raytracing)
      memory/       Slab-based GPU memory sub-allocator (vulkan_allocator.*)
    primitives/     Arena-backed geometry batches (triangle, line, point, UI),
                    texture/font atlas, skybox, pixel/quad helpers
    model.*, image_utils.h
  audio/            Real-time 44.1 kHz stereo f32 audio engine (miniaudio):
                    64-voice synth/SFX mixer (PolyBLEP, noise, sweeps, ADSR, LFO),
                    RAM clips, disk streaming, SF2 sample banks (.sf2), and MIDI sequencer/input
  memory/           Custom CPU allocators (arena, dynamic allocator, safe memory)
  math/             Matrix and 2D/3D/UI camera math
  platform/         Native OS windowing & input (Win32, Linux X11 & Wayland, terminal input)
  shaders/          Single-file GLSL shaders (.glsl with #ifdef VERT / #ifdef FRAG) & compute (.comp)
  logger.*
external/           Single-header vendored libraries (stb, miniaudio, tinysoundfont)
fonts/              Ubuntu font family
assets/             Textures, OBJ models, and planet/skybox imagery
tests/
  solar_system/              3D solar system scene (skybox, planet orbits, zoom/pan camera)
  graphics/
    line_test/               2D/3D wireframe & line batching demo
    triangle_test/           2D/3D triangle batching, procedural texture/font atlas & OBJ model
    point_test/              GPU point cloud / 3D galaxy demo
  compute/
    compute_test/            Headless Vulkan compute pipelines (SSBO + chained tiled MatMul & parallel row reduction)
  audio/
    audio_primitives/        Interactive DSP synthesizer (PolyBLEP waves, noise, sweeps, ADSR, LFO)
    midi_test/               Non-blocking MIDI sequencer (built-in track or CLI .mid file via AudioMixer)
  raytracing/
    compute_raytrace_test/   GPU compute path-tracing & Whitted raytracing demo
    triangle_raytrace_test/  BVH-accelerated triangle mesh GPU raytracing demo
```

## Prerequisites

This repository uses the standard **LunarG Vulkan SDK** (headers, loader, validation layers, and `glslc`).

* **Windows:** Install the [LunarG Vulkan SDK](https://vulkan.lunarg.com/) (sets `VULKAN_SDK`) and MinGW-w64 (`gcc`/`g++`/`make`).
* **Linux:** Install the LunarG Vulkan SDK (or system `libvulkan-dev` + `glslc`), plus X11, Wayland (`wayland-client`, `wayland-cursor`), and ALSA (`libasound2-dev`) development libraries.

## Building

From inside a test folder (e.g. `tests/solar_system/`):

```bash
make
make run
```

Pass `DEBUG=1` to enable Vulkan validation layers and debug symbols:

```bash
make DEBUG=1
```

`make` compiles all `core/` sources and compiles shaders under `core/shaders/` into SPIR-V under `core/shaders/compiled/` using LunarG `glslc`. `make clean` removes build artifacts.

## Third-Party & Asset Credits

* **Libraries:** [stb](https://github.com/nothings/stb) (image & TrueType loading), [miniaudio](https://miniaud.io/) (cross-platform audio output), [TinySoundFont](https://github.com/schellingb/TinySoundFont) (SF2 synthesis).
* **Assets:**
  * `viking_room.obj` and `viking_room.png` by **nigelgoh** (via [Sketchfab](https://sketchfab.com/3d-models/viking-room-a49f1b8e4f5c4ecf9e1fe7d81915ad38) / [vulkan-tutorial.com](https://vulkan-tutorial.com/)), licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (unmodified).
  * Planetary and starfield textures by **Solar System Scope / INOVE** ([solarsystemscope.com/textures](https://www.solarsystemscope.com/textures/)), licensed under [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (unmodified).
  * [Ubuntu Font Family](https://design.ubuntu.com/font), licensed under the Ubuntu Font Licence 1.0 (`fonts/Ubuntu/UFL.txt`).
