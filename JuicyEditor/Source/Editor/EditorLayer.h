#pragma once

#include "Core/Layer.h"
#include "Scene/Scene.h"
#include "Scene/SceneRenderer.h"
#include <imgui.h>
#include <ImGuizmo.h>
#include <string>
#include <vector>
#include <chrono>
#include <filesystem>
#include <optional>

namespace JuicyEngine
{
class Application;
class Camera;
class MeshLibrary;
class SpriteRenderer;
class Viewport;
class Window;

class EditorLayer : public Layer
{
public:
    EditorLayer(Window& Window, Application& Application, Viewport& Viewport,
                MeshLibrary& MeshLibrary, SpriteRenderer& Sprites, Camera& Camera);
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
    void OpenTextureImportDialog(entt::entity TargetEntity);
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
    void RefreshScriptTypes();

    void PollScriptReload();

    template<typename... T>
void DrawAddComponentMenu(Scene& SceneRef, entt::entity Entity, JuicyEngine::ComponentGroup<T...>)
{
   ([&]()
    {
        if (!SceneRef.HasComponent<T>(Entity))
        {
            if (ImGui::Selectable(GetComponentName<T>()))
                SceneRef.AddComponent<T>(Entity);
        }
    }(), ...);
}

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
    SpriteRenderer& m_Sprites;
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

    std::optional<std::filesystem::file_time_type> m_LastSeenScriptMarker;
    std::chrono::steady_clock::time_point m_NextScriptReloadCheck{};

    Scene* m_ActiveScene = nullptr;
    std::unique_ptr<SceneRenderer> m_SceneRenderer;
    std::vector<ScriptInfo> m_ScriptTypes;
};
} // namespace JuicyEngine
