@echo off

set "SCRIPT_DIR=$~dp0"
set "SHADER_DIR=%SCRIPT_DIR%../Sandbox/Assets/Shaders"
set "ENGINE_SHADER_DIR=%SCRIPT_DIR%../JuicyEngine/Assets/Shaders"

glslc "%SHADER_DIR%/shader.vert" -o "%SHADER_DIR%/vert.spv"
glslc "%SHADER_DIR%/shader.frag" -o "%SHADER_DIR%/frag.spv"

glslc "%ENGINE_SHADER_DIR%/Picking/picking.vert" -o "%ENGINE_SHADER_DIR%/Picking/picking.vert.spv"
glslc "%ENGINE_SHADER_DIR%/Picking/picking.frag" -o "%ENGINE_SHADER_DIR%/Picking/picking.frag.spv"
glslc "%ENGINE_SHADER_DIR%/present.vert" -o "%ENGINE_SHADER_DIR%/present.vert.spv"
glslc "%ENGINE_SHADER_DIR%/present.frag" -o "%ENGINE_SHADER_DIR%/present.frag.spv"
echo Compilation finished.
pause
