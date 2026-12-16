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
    void OnUpdate(float DeltaTime) override;
    void OnEvent(Event& event) override;

private:
    void AddLog(std::string Message);
    void DrawSceneHierarchy();
    void DrawInspector();
    void DuplicateEntity(entt::entity Entity);
    void DeleteEntity(entt::entity Entity);
    void OpenMeshImportDialog(entt::entity TargetEntity = entt::null);
    void OpenSceneDialog(bool Save);
    bool SaveScene(const std::filesystem::path& Path);
    enum class DocumentAction { None, New, Open, Clear, Exit };
    void RequestAction(DocumentAction Action, std::filesystem::path Path = {});
    void ExecuteAction();
    void DrawUnsavedDialog();
    std::string SceneSnapshot() const;


    void StartRuntime();
    void StopRuntime();
    void SetActiveScene(Scene& SceneRef);

private:
    enum class SceneState
    {
        Edit,
        Play
    };

    Window& m_Window;
    Application& m_Application;
    Viewport& m_Viewport;
    MeshLibrary& m_MeshLibrary;
    Camera& m_Camera;

    bool first_frame = true;
    bool m_ViewportHovered = false;
    
    std::filesystem::path m_ScenePath;
    entt::entity m_SelectedEntity = entt::null;
    ImGuizmo::OPERATION m_GizmoOperation = ImGuizmo::TRANSLATE;
    ImGuizmo::MODE m_GizmoMode = ImGuizmo::WORLD;

    std::vector<std::string> m_ConsoleLog;

    std::string m_SavedSnapshot;
    bool m_Dirty = false;
    bool m_WaitingForSave = false;
    DocumentAction m_PendingAction = DocumentAction::None;
    std::filesystem::path m_PendingPath;

    SceneState m_SceneState = SceneState::Edit;
    std::unique_ptr<Scene> m_EditorScene = std::make_unique<Scene>();
    std::unique_ptr<Scene> m_RuntimeScene;

    Scene* m_ActiveScene = nullptr;
    std::unique_ptr<SceneRenderer> m_SceneRenderer;
};
} // namespace JuicyEngine
