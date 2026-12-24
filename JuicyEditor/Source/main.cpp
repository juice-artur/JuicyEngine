#include "JuicyEngine.h"
#include "Editor/EditorLayer.h"
#include "ImGui/ImGuiLayer.h"
#include "Platform/Vulkan/VulkanContext.h"
#include "Platform/Vulkan/VulkanImGuiBackend.h"
#include "Scene/Camera.h"

#include <memory>

class EditorApplication : public JuicyEngine::Application
{
public:
    EditorApplication()
    {
        auto& Vulkan = GetVulkanContext();
        Vulkan.SetCamera(m_EditorCamera);

        PushOverlay(std::make_unique<JuicyEngine::ImGuiLayer>(
            std::make_unique<JuicyEngine::VulkanImGuiBackend>(
                GetWindow(), Vulkan)));

        PushLayer(std::make_unique<JuicyEngine::EditorLayer>(
            GetWindow(), *this, Vulkan, Vulkan.GetMeshLibrary(),
            Vulkan.GetSpriteRenderer(), m_EditorCamera));

    }

private:
    JuicyEngine::Camera m_EditorCamera;
};

JuicyEngine::Application* JuicyEngine::CreateApplication()
{
    return new EditorApplication();
}