# Juicy Engine

![JuicyEngine](Resources/Branding/JuicyEngineSplash.jpg "JuicyEngine")


# Goals
- C++ is the main programming language
- Vulkan as primary graphics API
---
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


