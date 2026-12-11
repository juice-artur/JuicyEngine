@echo off
setlocal

set "ROOT_DIR=%~dp0.."
set "SHADER_DIR=%ROOT_DIR%\Sandbox\Assets\Shaders"
set "ENGINE_SHADER_DIR=%ROOT_DIR%\JuicyEngine\Assets\Shaders"

glslc "%SHADER_DIR%/shader.vert" -o "%SHADER_DIR%/vert.spv"
glslc "%SHADER_DIR%/shader.frag" -o "%SHADER_DIR%/frag.spv"
glslc "%SHADER_DIR%/shader_viewport.frag" -o "%SHADER_DIR%/frag_viewport.spv"

glslc "%ENGINE_SHADER_DIR%/Picking/picking.vert" -o "%ENGINE_SHADER_DIR%/Picking/picking.vert.spv"
glslc "%ENGINE_SHADER_DIR%/Picking/picking.frag" -o "%ENGINE_SHADER_DIR%/Picking/picking.frag.spv"

echo Shaders compiled successfully.
