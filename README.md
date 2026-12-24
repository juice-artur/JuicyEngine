# Juicy Engine

![JuicyEngine](Resources/Branding/JuicyEngineSplash.jpg "JuicyEngine")


# Goals
- C++ is the main programming language
- Vulkan as primary graphics API

## Scene files

Use **File → New / Open / Save / Save As** for JSON scenes. New/Open/Clear/Exit
and window close offer **Save / Discard / Cancel** when there are unsaved edits.
Canceling Save As or failing to save does not proceed with the pending action.

Format version 1 stores an `entities` array with `uuid` (UUID v4), `name`,
`transform` (16 column-major numbers), optional `mesh.asset`, and optional
`sprite` (`color` as 4 numbers, `billboard` boolean, optional `texture.asset`).
A sprite with no `texture.asset` is not rendered. Asset paths are relative to
the scene file where possible and are resolved against its directory when
loading. Runtime entity IDs and renderer handles are never written to disk.
Missing assets retain their references; renderer loading errors are logged.
Invalid scene files leave the current scene intact.

### Scene lifetime and duplication

- Call `SceneRenderer::Sync()` after scene updates, before drawing. Direct entity
  destruction, component removal and scene clearing release instances on this sync.
  Failed releases remain owned and are retried on subsequent syncs.
- Mesh replacement loads the new instance before releasing the old one. A failed
  import/release preserves the old component and instance; failed rollback releases
  are retained for retry. Replacement needs room for one additional instance.
- Duplication generates a new runtime ID and UUID, appends ` Copy` to the name,
  and copies the transform. Optional components added through the Scene API
  automatically register a value-copy policy (their C++ copy constructor).
  Non-copyable components are rejected; owning runtime resources belong in systems.
  Pointer/reference members retain their normal C++ copy semantics.
- Dirty detection compares persisted scene values, including edits through mutable
  component references. Extend the snapshot and serializer together when adding
  new persisted component types.
---

### Build Game code
```cmake --build build --target GameScripts --config Debug```
# Project setup

## Cloning
```bash
git clone https://github.com/juice-artur/JuicyEngine.git --recursive
```

## Build
1. Create a build directory in the project root: ```mkdir build && cd build```
2. Generate project files with CMake: ```cmake ..```

## Linux

### Dependencies (Ubuntu/Debian)
```bash
sudo apt install build-essential cmake ninja-build \
    libx11-dev libxrandr-dev libxi-dev libxcursor-dev libxinerama-dev \
    libxkbcommon-dev libwayland-dev libdecor-0-dev libegl-dev libudev-dev \
    libvulkan-dev vulkan-validationlayers vulkan-tools glslc
```

Alternatively, if the Vulkan SDK is installed locally, source its environment
instead of installing `libvulkan-dev` and `vulkan-validationlayers`:

```bash
source /path/to/vulkan-sdk/setup-env.sh
```

### Build and run
```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build -j"$(nproc)"
cd build/Bin && ./Sandbox
```

The build copies `Sandbox/Assets` next to the executable, so run the editor from
`build/Bin` (or from `Sandbox/` in the source tree).

Shaders can be recompiled with:
```bash
./Scripts/CompileShaders.sh
```
