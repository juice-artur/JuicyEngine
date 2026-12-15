#pragma once

#include "Core/Layer.h"
#include "Scene/Scene.h"

namespace JuicyEngine
{
class Application;
class Camera;
class MeshLibrary;
class Viewport;
class Window;

class EditorLayer : public Layer
{
public:
    EditorLayer(Window& Window, Application& Application, Viewport& Viewport, MeshLibrary& MeshLibrary, Camera& Camera);
    ~EditorLayer() override;

    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate() override;
    void OnEvent(Event& event) override;

private:
    void AddLog(std::string Message);

private:
    Window& m_Window;
    Application& m_Application;
    Viewport& m_Viewport;
    MeshLibrary& m_MeshLibrary;
    Camera& m_Camera;

    float m_FrameTime = 0.0f;
    bool first_frame = true;
    bool m_ViewportHovered = false;
    
    Scene m_Scene;
    entt::entity m_SelectedEntity = entt::null;

    std::vector<std::string> m_ConsoleLog;
};
} // namespace JuicyEngine
