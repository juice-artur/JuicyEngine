#pragma once

#include "Core/Layer.h"
#include "Scene/Scene.h"
#include "Scene/SceneRenderer.h"
#include <imgui.h>
#include <ImGuizmo.h>
#include <string>
#include <vector>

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
    void DrawSceneHierarchy();
    void DrawInspector();
    void DuplicateEntity(entt::entity Entity);
    void DeleteEntity(entt::entity Entity);
    void OpenMeshImportDialog(entt::entity TargetEntity = entt::null);
    void OpenSceneDialog(bool Save);
    void SaveScene(const std::filesystem::path& Path);

private:
    Window& m_Window;
    Application& m_Application;
    Viewport& m_Viewport;
    MeshLibrary& m_MeshLibrary;
    Camera& m_Camera;

    bool first_frame = true;
    bool m_ViewportHovered = false;
    
    Scene m_Scene;
    std::filesystem::path m_ScenePath;
    SceneRenderer m_SceneRenderer;
    entt::entity m_SelectedEntity = entt::null;
    ImGuizmo::OPERATION m_GizmoOperation = ImGuizmo::TRANSLATE;
    ImGuizmo::MODE m_GizmoMode = ImGuizmo::WORLD;

    std::vector<std::string> m_ConsoleLog;
};
} // namespace JuicyEngine
