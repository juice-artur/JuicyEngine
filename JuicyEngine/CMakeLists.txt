cmake_minimum_required(VERSION 3.20)

configure_file(
    "${CMAKE_CURRENT_SOURCE_DIR}/Source/Core/BuildConfig.h.in"
    "${CMAKE_CURRENT_BINARY_DIR}/Generated/Core/BuildConfig.h"
)

set(SOURCES
    Source/jepch.h
    Source/JuicyEngine.h
    Source/Core/Core.h
    Source/Core/Assert.h
    Source/Core/PlatformDetection.h
    Source/Core/EntryPoint.h
    Source/Core/Application.h
    Source/Core/Application.cpp
    Source/Core/Log.h
    Source/Core/Log.cpp
    Source/Core/Utf8.h
    Source/Core//Utf8String.h
    Source/Core//Utf8String.cpp
    Source/Core/Window.h
    Source/Core/Window.cpp
    Source/Core/Layer.h
    Source/Core/Layer.cpp
    Source/Core/LayerStack.h
    Source/Core/LayerStack.cpp
    Source/Core/Input.h
    Source/Events/ApplicationEvent.h
    Source/Events/Event.h
    Source/Events/KeyEvent.h
    Source/Events/MouseEvent.h
    Source/Renderer/GraphicsContext.h
    Source/Renderer/GraphicsContext.cpp
    Source/Renderer/GpuDebug.h
    Source/Renderer/Pipeline.h
    Source/Renderer/RenderResource.h
    Source/Renderer/Buffer.h
    Source/Renderer/Buffer.cpp
    Source/Renderer/Mesh.h
    Source/Renderer/MeshLibrary.h
    Source/Renderer/SpriteRenderer.h
    Source/Renderer/Viewport.h
    Source/Renderer/GLTFMeshLoader.h
    Source/Renderer/GLTFMeshLoader.cpp
    Source/Renderer/BmFont.h
    Source/Renderer/BmFont.cpp
    Source/Scene/Camera.h
    Source/Scene/Camera.cpp
    Source/Scene/Components.h
    Source/Scene/Scene.h
    Source/Scene/Scene.cpp
    Source/Scene/SceneSerializer.cpp
    Source/Scene/SceneSerializer.h
    Source/Scene/SceneRenderer.h
    Source/Scene/SceneRenderer.cpp
    Source/Platform/Vulkan/VulkanContext.h
    Source/Platform/Vulkan/VulkanContext.cpp
    Source/Platform/Vulkan/VulkanDevice.h
    Source/Platform/Vulkan/VulkanDevice.cpp
    Source/Platform/Vulkan/VulkanDeviceManager.h
    Source/Platform/Vulkan/VulkanDeviceManager.cpp
    Source/Platform/Vulkan/VulkanSurface.h
    Source/Platform/Vulkan/VulkanSurface.cpp
    Source/Platform/Vulkan/VulkanSwapChain.h
    Source/Platform/Vulkan/VulkanSwapChain.cpp
    Source/Platform/Vulkan/VulkanShader.h
    Source/Platform/Vulkan/VulkanShader.cpp
    Source/Platform/Vulkan/VulkanPipeline.h
    Source/Platform/Vulkan/VulkanPipeline.cpp
    Source/Platform/Vulkan/VulkanRenderPass.h
    Source/Platform/Vulkan/VulkanRenderPass.cpp
    Source/Platform/Vulkan/VulkanCommandBuffer.h
    Source/Platform/Vulkan/VulkanCommandBuffer.cpp
    Source/Platform/Vulkan/VulkanBuffer.h
    Source/Platform/Vulkan/VulkanBuffer.cpp
    Source/Platform/Vulkan/VulkanTexture2D.h
    Source/Platform/Vulkan/VulkanTexture2D.cpp 
    Source/Platform/Vulkan/VulkanMesh.h 
    Source/Platform/Vulkan/VulkanMesh.cpp
    Source/Platform/Vulkan/VulkanUtils.h
    Source/Platform/Vulkan/VulkanUtils.cpp
    Source/Platform/Vulkan/VulkanDebug.h
    Source/Platform/Vulkan/VulkanDebug.cpp
    Source/Platform/Vulkan/VulkanImage.h
    Source/Platform/Vulkan/VulkanImage.cpp
    Source/Platform/Vulkan/VulkanFramebuffer.h
    Source/Platform/Vulkan/VulkanFramebuffer.cpp
    Source/Platform/Vulkan/VulkanRenderTarget.h
    Source/Platform/Vulkan/VulkanRenderTarget.cpp 
    Source/Platform/Vulkan/VulkanImGuiBackend.h
    Source/Platform/Vulkan/VulkanImGuiBackend.cpp
    Source/Platform/Vulkan/VulkanMeshLibrary.h
    Source/Platform/Vulkan/VulkanMeshLibrary.cpp
    Source/Platform/Vulkan/VulkanRenderer.h
    Source/Platform/Vulkan/VulkanRenderer.cpp
    Source/Platform/Vulkan/VulkanRenderer2D.h
    Source/Platform/Vulkan/VulkanRenderer2D.cpp
    Source/Platform/Vulkan/VulkanSpriteRenderer.h
    Source/Platform/Vulkan/VulkanSpriteRenderer.cpp
    Source/Platform/Vulkan/VulkanFontAtlas.h
    Source/Platform/Vulkan/VulkanFontAtlas.cpp
    Source/Platform/GLTF/TinyGLTFImpl.cpp
    Source/ImGui/ImGuiBackend.h
    Source/ImGui/ImGuiLayer.cpp
    Source/ImGui/ImGuiLayer.h
    Source/Scripting/Script.h
    Source/Scripting/ScriptRuntime.cpp
    Source/Scripting/ScriptRuntime.h
    Source/Scripting/ScriptAPI.h
)

if(WIN32)
    set(PLATFORM_SOURCES
        Source/Platform/Windows/WindowsWindow.cpp
        Source/Platform/Windows/WindowsWindow.h
        Source/Platform/Windows/WindowsInput.cpp
        Source/Platform/Windows/WindowsInput.h
    )
elseif(UNIX AND NOT APPLE)
    set(PLATFORM_SOURCES
        Source/Platform/Linux/LinuxWindow.cpp
        Source/Platform/Linux/LinuxWindow.h
        Source/Platform/Linux/LinuxInput.cpp
        Source/Platform/Linux/LinuxInput.h
    )
else()
    message(FATAL_ERROR "Unsupported platform")
endif()

list(APPEND SOURCES ${PLATFORM_SOURCES})

add_subdirectory(vendor)

add_library(JuicyEngine STATIC)

target_compile_definitions(JuicyEngine PUBLIC JSON_NO_SIMD=1)

target_precompile_headers(JuicyEngine PRIVATE Source/jepch.h)

target_sources(JuicyEngine PRIVATE ${SOURCES})

# Match VS filters to directory structure on disk
source_group(TREE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${SOURCES})


target_link_libraries(JuicyEngine
        PUBLIC  project_options vendor
        PRIVATE project_warnings ${CMAKE_DL_LIBS}
)

target_include_directories(JuicyEngine PUBLIC "Source" "${CMAKE_CURRENT_BINARY_DIR}/Generated")
