#include "JuicyEngine.h"
#include "Core/Input.h"
#include "Editor/EditorLayer.h"
#include "ImGui/ImGuiLayer.h"
#include "Platform/Vulkan/VulkanContext.h"
#include "Platform/Vulkan/VulkanImGuiBackend.h"
#include "Scene/Camera.h"

#include <memory>

class ExampleLayer : public JuicyEngine::Layer
{
public:
    ExampleLayer() : Layer("Example") {}

    void OnUpdate() override
    {
        if (JuicyEngine::Input::IsKeyPressed(43))
        {
            JE_TRACE("Tab key is pressed (poll)!");
        }
    }

    void OnEvent(JuicyEngine::Event& event) override
    {
        //   JE_TRACE("{0}", event.Handled);
    }
};

class Sandbox : public JuicyEngine::Application
{
public:
    Sandbox()
    {
        auto& Vulkan = GetVulkanContext();
        Vulkan.SetCamera(m_Camera);

        PushOverlay(std::make_unique<JuicyEngine::ImGuiLayer>(
            std::make_unique<JuicyEngine::VulkanImGuiBackend>(GetWindow(), Vulkan)));
        PushLayer(std::make_unique<JuicyEngine::EditorLayer>(
            GetWindow(), *this, Vulkan, Vulkan, m_Camera));
        PushLayer(std::make_unique<ExampleLayer>());
    }

    ~Sandbox() {}

private:
    JuicyEngine::Camera m_Camera;
};

JuicyEngine::Application* JuicyEngine::CreateApplication()
{
    return new Sandbox();
}
