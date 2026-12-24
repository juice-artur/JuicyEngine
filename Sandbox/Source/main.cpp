#include "JuicyEngine.h"
#include "Platform/Vulkan/VulkanContext.h"
#include "Scene/Camera.h"
#include "Scene/Scene.h"
#include "Scene/SceneRenderer.h"
#include "Scene/SceneSerializer.h"
#include "Renderer/GraphicsContext.h"
#include <memory>
#include <stdexcept>

class RuntimeLayer : public JuicyEngine::Layer
{
public:
    explicit RuntimeLayer(JuicyEngine::MeshLibrary& Meshes, JuicyEngine::SpriteRenderer& Sprites)
        : Layer("Runtime"),
          m_Meshes(Meshes),
          m_Sprites(Sprites)
    {
    }

    void OnAttach() override
    {
        std::string Error;
        auto Loaded = JuicyEngine::SceneSerializer::Load(
            "Assets/Scenes/Main.json", Error);

        if (!Loaded)
            throw std::runtime_error(Error);

        m_Scene = std::move(*Loaded);

        m_Renderer =
            std::make_unique<JuicyEngine::SceneRenderer>(
                m_Scene, m_Meshes, m_Sprites);

        if (!m_Scene.OnRuntimeStart(JE_GAME_MODULE_PATH, Error))
            throw std::runtime_error("Could not start scripts: " + Error);
        m_Renderer->Sync();
    }

    void OnUpdate(float DeltaTime) override
    {
        m_Scene.OnRuntimeUpdate(DeltaTime);
        m_Renderer->Sync();
    }

    void OnDetach() override
    {
        m_Scene.OnRuntimeStop();

        if (m_Renderer)
        {
            m_Renderer->Clear();
            m_Renderer.reset();
        }

        m_Scene.Clear();
    }

private:
    JuicyEngine::MeshLibrary& m_Meshes;
    JuicyEngine::SpriteRenderer& m_Sprites;
    JuicyEngine::Scene m_Scene;
    std::unique_ptr<JuicyEngine::SceneRenderer> m_Renderer;
};

class SandboxApplication : public JuicyEngine::Application
{
public:
    SandboxApplication()
    {
        auto& Vulkan = GetVulkanContext();
        Vulkan.SetCamera(m_Camera);
        GetContext().SetPresentationMode(JuicyEngine::GraphicsContext::PresentationMode::GameWindow);
        PushLayer(std::make_unique<RuntimeLayer>(
            Vulkan.GetMeshLibrary(), Vulkan.GetSpriteRenderer()));
    }
private:
    JuicyEngine::Camera m_Camera;
};

JuicyEngine::Application* JuicyEngine::CreateApplication()
{
    return new SandboxApplication();
}