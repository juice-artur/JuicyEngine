#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
SHADER_DIR="${SCRIPT_DIR}/../Sandbox/Assets/Shaders"

if ! command -v glslc >/dev/null 2>&1; then
    echo "glslc not found. Install shaderc/glslc or source the Vulkan SDK environment." >&2
    exit 1
fi

glslc "${SHADER_DIR}/shader.vert" -o "${SHADER_DIR}/vert.spv"
glslc "${SHADER_DIR}/shader.frag" -o "${SHADER_DIR}/frag.spv"

echo "Shaders compiled to ${SHADER_DIR}"
