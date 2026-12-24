@echo off

set "SCRIPT_DIR=%~dp0"
set "SHADER_DIR=%SCRIPT_DIR%../Sandbox/Assets/Shaders"
set "ENGINE_SHADER_DIR=%SCRIPT_DIR%../JuicyEngine/Assets/Shaders"

glslc "%SHADER_DIR%/shader.vert" -o "%SHADER_DIR%/vert.spv"
glslc "%SHADER_DIR%/shader.frag" -o "%SHADER_DIR%/frag.spv"
glslc "%SHADER_DIR%/shader_viewport.frag" -o "%SHADER_DIR%/frag_viewport.spv"

glslc "%ENGINE_SHADER_DIR%/Picking/picking.vert" -o "%ENGINE_SHADER_DIR%/Picking/picking.vert.spv"
glslc "%ENGINE_SHADER_DIR%/Picking/picking.frag" -o "%ENGINE_SHADER_DIR%/Picking/picking.frag.spv"
glslc "%ENGINE_SHADER_DIR%/present.vert" -o "%ENGINE_SHADER_DIR%/present.vert.spv"
glslc "%ENGINE_SHADER_DIR%/present.frag" -o "%ENGINE_SHADER_DIR%/present.frag.spv"

glslc "%ENGINE_SHADER_DIR%/ui.vert" -o "%ENGINE_SHADER_DIR%/ui.vert.spv"
glslc "%ENGINE_SHADER_DIR%/ui.frag" -o "%ENGINE_SHADER_DIR%/ui.frag.spv"

glslc "%ENGINE_SHADER_DIR%/sprite.vert" -o "%ENGINE_SHADER_DIR%/sprite.vert.spv"
glslc "%ENGINE_SHADER_DIR%/sprite.frag" -o "%ENGINE_SHADER_DIR%/sprite.frag.spv"
glslc "%ENGINE_SHADER_DIR%/sprite_debug.frag" -o "%ENGINE_SHADER_DIR%/sprite_debug.frag.spv"

glslc "%ENGINE_SHADER_DIR%/simpleDepthShader.vert" -o "%ENGINE_SHADER_DIR%/simpleDepthShader.vert.spv"
glslc "%ENGINE_SHADER_DIR%/simpleDepthShader.frag" -o "%ENGINE_SHADER_DIR%/simpleDepthShader.frag.spv"

echo Compilation finished.
pause
 