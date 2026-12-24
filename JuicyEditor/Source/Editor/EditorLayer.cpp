#include "EditorLayer.h"
#include "jepch.h"

#include "Core/Application.h"
#include "Core/Window.h"
#include "Renderer/MeshLibrary.h"
#include "Renderer/SpriteRenderer.h"
#include "Renderer/Viewport.h"
#include "Scene/Camera.h"
#include "Scene/SceneSerializer.h"
#include "SDL3/SDL_dialog.h"

#include "Events/MouseEvent.h"
#include "Events/ApplicationEvent.h"
#include <sstream>
#include <iomanip>

#include <imgui.h>
#include <imgui_internal.h>
#include <misc/cpp/imgui_stdlib.h>

#include <cmath>
#include <filesystem>
#include <iterator>
#include <mutex>
#include <vector>
#include <ImGuizmo.h>
#include <glm/gtc/type_ptr.hpp>
    
namespace JuicyEngine
{

namespace
{
struct PendingMeshImport
{
    std::filesystem::path Path;
    std::uint64_t TargetEntityID = 0; // 0 => create new entity
};

struct PendingTextureImport
{
    std::filesystem::path Path;
    std::uint64_t TargetEntityID = 0;
};

std::mutex g_PendingMeshPathsMutex;
std::vector<PendingMeshImport> g_PendingMeshImports;
std::vector<PendingTextureImport> g_PendingTextureImports;
std::string g_MeshStatus = "No meshes loaded";
struct SceneFileRequest
{
    std::filesystem::path Path;
    bool Save;
};
std::vector<SceneFileRequest> g_SceneFileRequests;

void SDLCALL OnSceneFileSelected(void* UserData, const char* const* Files, int)
{
    const std::unique_ptr<bool> Save(static_cast<bool*>(UserData));
    const std::lock_guard Lock(g_PendingMeshPathsMutex);
    g_SceneFileRequests.push_back({Files && *Files ? *Files : "", *Save});
}

void SDLCALL OnMeshFilesSelected(void* UserData, const char* const* Files, int)
{
    std::uint64_t TargetEntityID = 0;
    if (UserData != nullptr)
    {
        auto* TargetPtr = static_cast<std::uint64_t*>(UserData);
        TargetEntityID = *TargetPtr;
        delete TargetPtr;
    }

    if (!Files)
        return;

    // SDL may call this on another thread. Import on the render thread.
    const std::lock_guard Lock(g_PendingMeshPathsMutex);
    for (const char* const* File = Files; *File; ++File)
        g_PendingMeshImports.push_back(PendingMeshImport {std::filesystem::path(*File), TargetEntityID});
}

void SDLCALL OnTextureFilesSelected(void* UserData, const char* const* Files, int)
{
    std::uint64_t TargetEntityID = 0;
    if (UserData != nullptr)
    {
        auto* TargetPtr = static_cast<std::uint64_t*>(UserData);
        TargetEntityID = *TargetPtr;
        delete TargetPtr;
    }

    if (!Files || !*Files)
        return;

    const std::lock_guard Lock(g_PendingMeshPathsMutex);
    g_PendingTextureImports.push_back(PendingTextureImport {std::filesystem::path(*Files), TargetEntityID});
}
}

std::optional<std::filesystem::file_time_type> ReadScriptMarker()
{
    std::filesystem::path marker{JE_GAME_MODULE_PATH};
    marker += ".ready";

    std::error_code error;
    const auto timestamp = std::filesystem::last_write_time(marker, error);
    if (error)
        return std::nullopt;

    return timestamp;
}

EditorLayer::EditorLayer(Window& Window,
                         Application& Application,
                         Viewport& Viewport,
                         MeshLibrary& MeshLibrary,
                         SpriteRenderer& Sprites,
                         Camera& Camera)
    : Layer("EditorLayer"),
      m_Window(Window),
      m_Application(Application),
      m_Viewport(Viewport),
      m_MeshLibrary(MeshLibrary),
      m_Sprites(Sprites),
      m_Camera(Camera)
{
    SetActiveScene(*m_EditorScene);
}

EditorLayer::~EditorLayer() {}

void EditorLayer::OnAttach() 
{ 
    m_SavedSnapshot = SceneSnapshot(); 
    RefreshScriptTypes();
}

void EditorLayer::OnDetach()
{
    if (m_RuntimeScene)
        m_RuntimeScene->OnRuntimeStop();

    if (m_SceneRenderer)
    {
        m_SceneRenderer->Clear();
        m_SceneRenderer.reset();
    }

    m_ActiveScene = nullptr;
    m_RuntimeScene.reset();
    m_EditorScene->Clear();
    m_SceneState = SceneState::Edit;
}

void EditorLayer::OnUpdate(float DeltaTime)
{
    std::vector<SceneFileRequest> Requests;
    {
        const std::lock_guard Lock(g_PendingMeshPathsMutex);
        Requests.swap(g_SceneFileRequests);
    }
    for (const auto& Request : Requests)
    {
        if (Request.Save)
        {
            const bool Continue = m_WaitingForSave;
            m_WaitingForSave = false;
            if (Request.Path.empty())
                m_PendingAction = DocumentAction::None;
            else if (SaveScene(Request.Path) && Continue)
                ExecuteAction();
        }
        else
        {
            if (!Request.Path.empty())
                RequestAction(DocumentAction::Open, Request.Path);
        }
    }
    if (!m_ActiveScene->IsValid(m_SelectedEntity))
        m_SelectedEntity = entt::null;

    ImGuiDockNodeFlags dockspace_flags = ImGuiDockNodeFlags_None;

    ImGuiWindowFlags window_flags = ImGuiWindowFlags_MenuBar | ImGuiWindowFlags_NoDocking;
    const ImGuiViewport* viewport = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(viewport->WorkPos);
    ImGui::SetNextWindowSize(viewport->WorkSize);
    ImGui::SetNextWindowViewport(viewport->ID);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    window_flags |=
        ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove;
    window_flags |= ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoNavFocus;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
    ImGui::Begin("DockSpace", nullptr, window_flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleVar(2);

    ImGuiID dockspace_id = ImGui::GetID("MyDockSpace");
    ImGui::DockSpace(dockspace_id, ImVec2(0.0f, 0.0f), dockspace_flags);

    if (first_frame)
    {
        ImGui::DockBuilderRemoveNode(dockspace_id);
        ImGui::DockBuilderAddNode(dockspace_id, ImGuiDockNodeFlags_None);
        ImGui::DockBuilderSetNodeSize(dockspace_id, viewport->Size);

        ImGuiID Center = dockspace_id;
        const ImGuiID Left =
            ImGui::DockBuilderSplitNode(Center, ImGuiDir_Left, 0.20f, nullptr, &Center);
        const ImGuiID Right =
            ImGui::DockBuilderSplitNode(Center, ImGuiDir_Right, 0.28f, nullptr, &Center);
        const ImGuiID Bottom =
            ImGui::DockBuilderSplitNode(Center, ImGuiDir_Down, 0.22f, nullptr, &Center);

        ImGui::DockBuilderDockWindow("Scene Hierarchy", Left);
        ImGui::DockBuilderDockWindow("Inspector", Right);
        ImGui::DockBuilderDockWindow("Scene Viewport", Center);
        ImGui::DockBuilderDockWindow("Console", Bottom);
        ImGui::DockBuilderDockWindow("FPS", Bottom);
        ImGui::DockBuilderFinish(dockspace_id);
        first_frame = false;
    }

    std::vector<PendingMeshImport> PendingImports;
    {
        const std::lock_guard Lock(g_PendingMeshPathsMutex);
        PendingImports.swap(g_PendingMeshImports);
    }

    std::size_t Loaded = 0;
    for (const auto& Import : PendingImports)
    {
        if (m_SceneState != SceneState::Edit)
        {
            AddLog("Mesh import cancelled: runtime is active");
            continue;
        }

        entt::entity Entity = entt::null;
        if (Import.TargetEntityID != 0)
        {
            m_ActiveScene->ForEach<IDComponent>([&](entt::entity Candidate, IDComponent& ID)
            {
                if (Entity == entt::null && ID.Value == Import.TargetEntityID)
                    Entity = Candidate;
            });

            if (!m_ActiveScene->IsValid(Entity))
            {
                AddLog("Mesh import cancelled: target entity no longer exists");
                continue;
            }

            if (m_SceneRenderer->SetMeshAsset(Entity, Import.Path, false))
            {
                ++Loaded;
                m_SelectedEntity = Entity;
            }
            else
            {
                AddLog("Failed to load mesh: " + Import.Path.string());
            }
            continue;
        }

        const std::string Name = Import.Path.stem().string().empty() ? "Mesh" : Import.Path.stem().string();
        Entity = m_ActiveScene->CreateEntity(Name);
        if (m_SceneRenderer->SetMeshAsset(Entity, Import.Path, true))
        {
            ++Loaded;
            m_SelectedEntity = Entity;
        }
        else
        {
            // Keep scene clean when import fails.
            m_ActiveScene->DestroyEntity(Entity);
            AddLog("Failed to load mesh: " + Import.Path.string());
        }
    }

    if (!PendingImports.empty())
    {
        g_MeshStatus = "Loaded " + std::to_string(Loaded) + "/" + std::to_string(PendingImports.size());
        AddLog(g_MeshStatus);
    }

    std::vector<PendingTextureImport> PendingTextureImports;
    {
        const std::lock_guard Lock(g_PendingMeshPathsMutex);
        PendingTextureImports.swap(g_PendingTextureImports);
    }

    for (const auto& Import : PendingTextureImports)
    {
        if (m_SceneState != SceneState::Edit)
        {
            AddLog("Texture import cancelled: runtime is active");
            continue;
        }

        entt::entity Entity = entt::null;
        m_ActiveScene->ForEach<IDComponent>([&](entt::entity Candidate, IDComponent& ID)
        {
            if (Entity == entt::null && ID.Value == Import.TargetEntityID)
                Entity = Candidate;
        });

        if (!m_ActiveScene->IsValid(Entity))
        {
            AddLog("Texture import cancelled: target entity no longer exists");
            continue;
        }

        if (m_SceneRenderer->SetSpriteTexture(Entity, Import.Path))
            AddLog("Loaded sprite texture: " + Import.Path.string());
        else
            AddLog("Failed to load sprite texture: " + Import.Path.string());
    }

    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("New"))
                RequestAction(DocumentAction::New);
            if (ImGui::MenuItem("Open..."))
                OpenSceneDialog(false);
            if (ImGui::MenuItem("Save"))
            {
                if (m_ScenePath.empty()) OpenSceneDialog(true);
                else SaveScene(m_ScenePath);
            }
            if (ImGui::MenuItem("Save As..."))
                OpenSceneDialog(true);
            ImGui::Separator();
            if (ImGui::MenuItem("Open Meshes...", nullptr, false, m_SceneState == SceneState::Edit))
            {
                OpenMeshImportDialog(entt::null);
            }

            if (ImGui::MenuItem("Clear Scene", nullptr, false, m_EditorScene->GetEntityCount() > 0))
                RequestAction(DocumentAction::Clear);

            if (ImGui::MenuItem("Exit"))
            {
                RequestAction(DocumentAction::Exit);
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }

    if (m_SceneState == SceneState::Play)
    {
        PollScriptReload();
        m_RuntimeScene->OnRuntimeUpdate(DeltaTime);
    }

    DrawSceneHierarchy();
    DrawInspector();

    m_SceneRenderer->SetDebugSpritesEnabled(m_SceneState == SceneState::Edit);
    m_SceneRenderer->Sync();

    m_Dirty = SceneSnapshot() != m_SavedSnapshot;


    const bool ViewportVisible = ImGui::Begin("Scene Viewport");
    m_ViewportHovered = false;

    const float ButtonSize = ImGui::GetFrameHeight();

    const bool IsPlaying = m_SceneState == SceneState::Play;

    ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(0, 0, 0, 0));
    ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 0.0f);

    ImGui::SetCursorPosX(
        ImGui::GetCursorPosX() +
        std::max(0.0f,
            (ImGui::GetContentRegionAvail().x - ButtonSize) * 0.5f)
    );

    if (ImGui::Button(
            IsPlaying ? "\xEF\x81\x8D##Runtime" : "\xEF\x81\x8B##Runtime",
            ImVec2(ButtonSize, ButtonSize)))
    {
        if (IsPlaying)
            StopRuntime();
        else
            StartRuntime();
    }

    ImGui::PopStyleVar();
    ImGui::PopStyleColor(3);
    
    ImVec2 viewport_panel_size = ImGui::GetContentRegionAvail();
    if (ViewportVisible && viewport_panel_size.x >= 1.0f && viewport_panel_size.y >= 1.0f)
    {
        uint32_t vp_width = static_cast<uint32_t>(viewport_panel_size.x);
        uint32_t vp_height = static_cast<uint32_t>(viewport_panel_size.y);

        const ViewportSize current_size = m_Viewport.GetSize();
        if (current_size.Width != vp_width || current_size.Height != vp_height)
        {
            m_Viewport.Resize(vp_width, vp_height);
        }

        const ImTextureID texture_id = static_cast<ImTextureID>(m_Viewport.GetTextureID());
        ImGui::Image(texture_id, viewport_panel_size);

        const ImVec2 ImageMin = ImGui::GetItemRectMin();
        const ImVec2 ImageMax = ImGui::GetItemRectMax();
        const ImVec2 ImageSize(ImageMax.x - ImageMin.x, ImageMax.y - ImageMin.y);

        const bool ImageHovered = ImGui::IsItemHovered();
        m_ViewportHovered = ImageHovered;

        const ImGuiIO& IO = ImGui::GetIO();
        const bool CanChangeGizmo =
            (ImageHovered || ImGui::IsWindowFocused()) &&
            !IO.WantTextInput && !ImGui::IsAnyItemActive() &&
            !ImGuizmo::IsUsing() &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Left) &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Right) &&
            !ImGui::IsMouseDown(ImGuiMouseButton_Middle) &&
            !IO.KeyAlt && !IO.KeyShift && !IO.KeySuper;

        if (CanChangeGizmo)
        {
            if (IO.KeyCtrl)
            {
                if (ImGui::IsKeyPressed(ImGuiKey_GraveAccent, false))
                    m_GizmoMode = m_GizmoMode == ImGuizmo::WORLD ? ImGuizmo::LOCAL : ImGuizmo::WORLD;
            }
            else if (ImGui::IsKeyPressed(ImGuiKey_W, false))
                m_GizmoOperation = ImGuizmo::TRANSLATE;
            else if (ImGui::IsKeyPressed(ImGuiKey_E, false))
                m_GizmoOperation = ImGuizmo::ROTATE;
            else if (ImGui::IsKeyPressed(ImGuiKey_R, false))
                m_GizmoOperation = ImGuizmo::SCALE;
            else if (ImGui::IsKeyPressed(ImGuiKey_Space, false))
            {
                switch (m_GizmoOperation)
                {
                    case ImGuizmo::TRANSLATE: m_GizmoOperation = ImGuizmo::ROTATE; break;
                    case ImGuizmo::ROTATE: m_GizmoOperation = ImGuizmo::SCALE; break;
                    default: m_GizmoOperation = ImGuizmo::TRANSLATE; break;
                }
            }
        }

        if (m_ActiveScene->IsValid(m_SelectedEntity))
        {
            ImGuizmo::SetDrawlist();
            ImGuizmo::SetOrthographic(false);

            ImGuizmo::SetRect(
                ImageMin.x,
                ImageMin.y,
                ImageSize.x,
                ImageSize.y);
            
            const glm::mat4 View = m_Camera.GetViewMatrix();
            
            const glm::mat4 Projection =
                m_Camera.GetProjectionMatrix(
                    ImageSize.x / ImageSize.y);
                
            auto& Transform =
                m_ActiveScene->GetTransform(m_SelectedEntity);
                
            ImGuizmo::Manipulate(
                glm::value_ptr(View),
                glm::value_ptr(Projection),
                m_GizmoOperation,
                m_GizmoOperation == ImGuizmo::SCALE ? ImGuizmo::LOCAL : m_GizmoMode,
                glm::value_ptr(Transform.Matrix));
        }

        if (ImageHovered &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            (!m_ActiveScene->IsValid(m_SelectedEntity) || (!ImGuizmo::IsOver() && !ImGuizmo::IsUsing())) &&
            ImageSize.x > 0.0f && ImageSize.y > 0.0f)
        {
            const ViewportSize VP = m_Viewport.GetSize();
            if (VP.Width > 0 && VP.Height > 0)
            {
                const ImVec2 Mouse = ImGui::GetMousePos();
                const float U = (Mouse.x - ImageMin.x) / ImageSize.x;
                const float V = (Mouse.y - ImageMin.y) / ImageSize.y;

                const int32_t PixelX = std::clamp(
                    static_cast<int32_t>(U * static_cast<float>(VP.Width)), 0,
                    static_cast<int32_t>(VP.Width) - 1);
                const int32_t PixelY = std::clamp(
                    static_cast<int32_t>(V * static_cast<float>(VP.Height)), 0,
                    static_cast<int32_t>(VP.Height) - 1);

                const int32_t Picked = m_Viewport.PickObject(PixelX, PixelY);
                const entt::entity PickedEntity = (Picked >= 0)
                    ? m_SceneRenderer->FindEntityByObjectID(static_cast<std::uint32_t>(Picked))
                    : entt::null;

                if (PickedEntity != m_SelectedEntity)
                {
                    m_SelectedEntity = PickedEntity;
                
                    if (m_ActiveScene->IsValid(m_SelectedEntity))
                    {
                        AddLog(
                            "Selected: " +
                            m_ActiveScene->GetTag(m_SelectedEntity).Name);
                    }
                    else
                    {
                        AddLog("Selected: none");
                    }
                }
            }
        }
    }
    ImGui::End();

    ImGui::Begin("Console");
    for (const auto& Line : m_ConsoleLog)
        ImGui::TextUnformatted(Line.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);
    ImGui::End();

    ImGui::End();

    m_SceneRenderer->Sync();
    m_Dirty = SceneSnapshot() != m_SavedSnapshot;
    DrawUnsavedDialog();
}

void EditorLayer::DrawSceneHierarchy()
{
    if (!ImGui::Begin("Scene Hierarchy"))
    {
        ImGui::End();
        return;
    }

    if (ImGui::Button("Create Empty"))
    {
        m_SelectedEntity = m_ActiveScene->CreateEntity();
        AddLog("Created: " + m_ActiveScene->GetTag(m_SelectedEntity).Name);
    }

    ImGui::Text("Objects: %zu", m_ActiveScene->GetEntityCount());
    ImGui::Separator();

    entt::entity PendingDuplicate = entt::null;
    entt::entity PendingDelete = entt::null;
    for (const auto Entity : m_ActiveScene->GetEntities())
    {
        const auto& Tag = m_ActiveScene->GetTag(Entity);
        const auto ID = std::to_string(entt::to_integral(Entity));
        ImGui::PushID(ID.c_str());
        // The hidden label keeps the widget identity stable while renaming.
        const std::string Label = (Tag.Name.empty() ? "<Unnamed>" : Tag.Name) + "###Entity";
        if (ImGui::Selectable(Label.c_str(), Entity == m_SelectedEntity))
            m_SelectedEntity = Entity;

        if (ImGui::BeginPopupContextItem("EntityActions"))
        {
            if (ImGui::MenuItem("Duplicate", nullptr, false, m_SceneState == SceneState::Edit))
                PendingDuplicate = Entity;
            if (ImGui::MenuItem("Delete", nullptr, false, m_SceneState == SceneState::Edit))
                PendingDelete = Entity;
            ImGui::EndPopup();
        }
        ImGui::PopID();
    }
    ImGui::End();

    // Mutate component pools only after finishing the traversal.
    if (PendingDelete != entt::null)
        DeleteEntity(PendingDelete);
    if (PendingDuplicate != entt::null)
        DuplicateEntity(PendingDuplicate);
}

void EditorLayer::DrawInspector()
{
    if (!ImGui::Begin("Inspector"))
    {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted(g_MeshStatus.c_str());
    ImGui::Separator();
    if (!m_ActiveScene->IsValid(m_SelectedEntity))
    {
        ImGui::TextUnformatted("No object selected");
        ImGui::End();
        return;
    }

    const auto Entity = m_SelectedEntity;
    const auto ID = std::to_string(entt::to_integral(Entity));
    ImGui::PushID(ID.c_str());
    auto& Tag = m_ActiveScene->GetTag(Entity);
    auto& Transform = m_ActiveScene->GetTransform(Entity);
    ImGui::InputText("Name", &Tag.Name);


    ImGui::BeginDisabled(m_SceneState != SceneState::Edit);

    if (ImGui::BeginCombo("##AddComponent", "Add Component..."))
    {
        DrawAddComponentMenu(*m_ActiveScene, Entity, JuicyEngine::AddableComponents{});
        ImGui::EndCombo();
    }

    ImGui::EndDisabled();

    const auto* Renderer = m_ActiveScene->TryGetMeshRenderer(Entity);
    bool RemoveMeshComponent = false;
    bool RemoveSpriteComponent = false;
    if (Renderer != nullptr)
    {
        ImGui::SeparatorText("Mesh");
        
        ImGui::TextUnformatted("Type: Mesh entity");
        ImGui::TextWrapped("Asset: %s", Renderer->MeshAssetPath.empty() ? "<none>" : Renderer->MeshAssetPath.string().c_str());
        ImGui::BeginDisabled(m_SceneState != SceneState::Edit);
        if (ImGui::Button("Replace Mesh..."))
            OpenMeshImportDialog(Entity);
        ImGui::EndDisabled();
        ImGui::SameLine();
        RemoveMeshComponent = ImGui::Button("Remove Mesh");
    }

    auto* Sprite = m_ActiveScene->TryGetComponent<SpriteRendererComponent>(Entity);
    if (Sprite != nullptr)
    {
        ImGui::PushID("SpriteRendererComponent");
        ImGui::SeparatorText("Sprite Renderer");

        ImGui::BeginDisabled(m_SceneState != SceneState::Edit);
        ImGui::ColorEdit4("Color", glm::value_ptr(Sprite->Color));
        ImGui::Checkbox("Billboard", &Sprite->Billboard);
        ImGui::TextWrapped("Texture: %s",
                           Sprite->TextureAssetPath.empty() ? "<none>" : Sprite->TextureAssetPath.string().c_str());
        if (Sprite->TextureAssetPath.empty())
            ImGui::TextWrapped("No texture selected: nothing is rendered.");
        if (ImGui::Button("Choose Texture..."))
            OpenTextureImportDialog(Entity);
        ImGui::SameLine();
        if (ImGui::Button("Clear Texture") && !Sprite->TextureAssetPath.empty())
            Sprite->TextureAssetPath.clear();
        ImGui::SameLine();
        RemoveSpriteComponent = ImGui::Button("Remove Sprite");
        ImGui::EndDisabled();

        ImGui::PopID();
    }

    const auto* script = m_ActiveScene->TryGetComponent<ScriptComponent>(Entity);

    ImGui::BeginDisabled(m_SceneState != SceneState::Edit);
    if(script)
    {
        ImGui::SeparatorText("Script");

        if (ImGui::BeginCombo("Type", script ? script->TypeID.c_str() : "<none>"))
        {
            if (ImGui::Selectable("<none>", !script))
                m_ActiveScene->RemoveComponent<ScriptComponent>(Entity);

            for (const auto& type : m_ScriptTypes)
            {
                ImGui::PushID(type.ID.c_str());
                if (ImGui::Selectable(type.DisplayName.c_str()))
                {
                    m_ActiveScene->AddOrReplaceComponent<ScriptComponent>(
                        Entity, ScriptComponent{type.ID});
                }
                ImGui::PopID();
            }
            ImGui::EndCombo();
        }
    }

    ImGui::EndDisabled();

    auto* lightSrc = m_ActiveScene->TryGetComponent<PointLightComponent>(Entity);

    ImGui::BeginDisabled(m_SceneState != SceneState::Edit);
    if(lightSrc)
    {
        ImGui::PushID("PointLightComponent");

        bool RemoveLight = false;

        if (ImGui::BeginTable("Header", 2, ImGuiTableFlags_SizingStretchProp))
        {
            ImGui::TableSetupColumn("Title", ImGuiTableColumnFlags_WidthStretch);
            ImGui::TableSetupColumn(
                "Action",
                ImGuiTableColumnFlags_WidthFixed,
                ImGui::CalcTextSize("x").x + ImGui::GetStyle().FramePadding.x * 2.0f
            );
        
            ImGui::TableNextRow();
            ImGui::TableSetColumnIndex(0);
            ImGui::SeparatorText("Point Light");
        
            ImGui::TableSetColumnIndex(1);
            RemoveLight = ImGui::SmallButton("x");
        
            if (ImGui::IsItemHovered())
                ImGui::SetTooltip("Remove component");
        
            ImGui::EndTable();
        }

        ImGui::ColorEdit3("Color", &lightSrc->Color.x);

        ImGui::DragFloat(
            "Intensity", &lightSrc->Intensity,
            0.1f, 0.0f, 1000.0f, "%.2f",
            ImGuiSliderFlags_AlwaysClamp
        );
    
        ImGui::DragFloat(
            "Radius", &lightSrc->Radius,
            0.1f, 0.01f, 1000.0f, "%.2f",
            ImGuiSliderFlags_AlwaysClamp
        );

        if (RemoveLight)
        {
            m_ActiveScene->RemoveComponent<PointLightComponent>(Entity);
            lightSrc = nullptr;
        }

        ImGui::PopID();
    }

    ImGui::EndDisabled();

    ImGui::SeparatorText("Transform");

    float Position[3], Rotation[3], Scale[3];
    ImGuizmo::DecomposeMatrixToComponents(
        glm::value_ptr(Transform.Matrix), Position, Rotation, Scale);
    bool Changed = false;
    Changed |= ImGui::DragFloat3("Position", Position, 0.05f);
    Changed |= ImGui::DragFloat3("Rotation", Rotation, 0.5f);
    Changed |= ImGui::DragFloat3("Scale", Scale, 0.01f);
    if (Changed)
    {
        for (float& Value : Scale)
        {
            if (std::abs(Value) < 0.0001f)
                Value = Value < 0.0f ? -0.0001f : 0.0001f;
        }
        ImGuizmo::RecomposeMatrixFromComponents(
            Position, Rotation, Scale, glm::value_ptr(Transform.Matrix));
    }
    if (ImGui::Button("Reset Transform"))
        Transform.Matrix = glm::mat4(1.0f);

    ImGui::Separator();
    ImGui::BeginDisabled(m_SceneState != SceneState::Edit);
    const bool Duplicate = ImGui::Button("Duplicate");
    ImGui::SameLine();
    const bool Delete = ImGui::Button("Delete");
    ImGui::EndDisabled();
    ImGui::PopID();
    ImGui::End();

    if (RemoveMeshComponent)
    {
        if (m_SceneRenderer->RemoveMesh(Entity))
            AddLog("Removed mesh from entity");
        else
            AddLog("Failed to remove mesh from entity");
        return;
    }
    if (RemoveSpriteComponent)
    {
        if (m_SceneRenderer->RemoveSprite(Entity))
            AddLog("Removed sprite from entity");
        else
            AddLog("Failed to remove sprite from entity");
        return;
    }
    if (Delete)
        DeleteEntity(Entity);
    else if (Duplicate)
        DuplicateEntity(Entity);
}

void EditorLayer::DuplicateEntity(entt::entity Entity)
{
    if (m_SceneState != SceneState::Edit || !m_ActiveScene->IsValid(Entity))
        return;

    const auto Copy = m_ActiveScene->DuplicateEntity(Entity);
    if (Copy == entt::null)
    {
        AddLog("Duplicate failed");
        return;
    }

    m_SceneRenderer->Sync();

    m_SelectedEntity = Copy;
    AddLog("Duplicated: " + m_ActiveScene->GetTag(Copy).Name);
}

void EditorLayer::DeleteEntity(entt::entity Entity)
{
    if (m_SceneState != SceneState::Edit || !m_ActiveScene->IsValid(Entity))
        return;

    const auto Name = m_ActiveScene->GetTag(Entity).Name;
    if (!m_SceneRenderer->DestroyEntity(Entity))
    {
        AddLog("Delete failed: " + Name);
        return;
    }

    if (m_SelectedEntity == Entity)
        m_SelectedEntity = entt::null;
    AddLog("Deleted: " + Name);
}

void EditorLayer::OnEvent(Event& event)
{
    EventDispatcher Dispatcher(event);
    Dispatcher.Dispatch<WindowCloseEvent>([this](WindowCloseEvent&)
    {
        RequestAction(DocumentAction::Exit);
        return true;
    });
    Dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& e)
    {
        if (!m_ViewportHovered)
            return false;

        m_Camera.Zoom(e.GetYOffset());
        return true; 
    });
}

void EditorLayer::OpenTextureImportDialog(entt::entity TargetEntity)
{
    if (m_SceneState != SceneState::Edit || !m_ActiveScene->IsValid(TargetEntity))
        return;

    static const SDL_DialogFileFilter Filters[] = {
        {"Images", "png;jpg;jpeg;bmp;tga;gif;psd"},
        {"All files", "*"},
    };

    auto* UserData = new std::uint64_t(m_ActiveScene->GetID(TargetEntity).Value);
    SDL_ShowOpenFileDialog(OnTextureFilesSelected,
                           UserData,
                           m_Window.GetSDLWindow(),
                           Filters,
                           static_cast<int>(std::size(Filters)),
                           nullptr,
                           false);
}

void EditorLayer::OpenMeshImportDialog(entt::entity TargetEntity)
{
    if (m_SceneState != SceneState::Edit)
        return;

    static const SDL_DialogFileFilter Filters[] = {
        {"glTF / GLB", "gltf;glb"},
        {"All files", "*"},
    };

    std::uint64_t* UserData = nullptr;
    if (TargetEntity != entt::null && m_ActiveScene->IsValid(TargetEntity))
        UserData = new std::uint64_t(m_ActiveScene->GetID(TargetEntity).Value);

    SDL_ShowOpenFileDialog(OnMeshFilesSelected,
                           UserData,
                           m_Window.GetSDLWindow(),
                           Filters,
                           static_cast<int>(std::size(Filters)),
                           nullptr,
                           // Only single-select when attaching to an existing entity.
                           TargetEntity == entt::null);
}

bool EditorLayer::SaveScene(const std::filesystem::path& Path)
{
    std::string Error;
    auto Destination = Path;
    if (!Destination.has_extension()) Destination += ".json";
    if (SceneSerializer::Save(*m_EditorScene, Destination, Error))
    {
        m_ScenePath = Destination;
        m_SavedSnapshot = SceneSnapshot();
        m_Dirty = false;
        AddLog("Saved scene: " + Destination.string());
        return true;
    }
    else
        AddLog("Save failed: " + Error);
    return false;
}

std::string EditorLayer::SceneSnapshot() const
{
    std::ostringstream Out;
    Out << std::hexfloat;
    for (auto Entity : m_EditorScene->GetEntities())
    {
        Out << std::quoted(m_EditorScene->GetID(Entity).UUID)
            << std::quoted(m_EditorScene->GetTag(Entity).Name);
        const auto& Matrix = m_EditorScene->GetTransform(Entity).Matrix;
        for (int C = 0; C < 4; ++C)
            for (int R = 0; R < 4; ++R) Out << ' ' << Matrix[C][R];
        const auto* Mesh = m_EditorScene->TryGetMeshRenderer(Entity);
        Out << ' ' << (Mesh != nullptr);
        if (Mesh) Out << std::quoted(Mesh->MeshAssetPath.generic_string());
        const auto* Sprite = m_EditorScene->TryGetComponent<SpriteRendererComponent>(Entity);
        Out << ' ' << (Sprite != nullptr);
        if (Sprite)
        {
            for (int C = 0; C < 4; ++C) Out << ' ' << Sprite->Color[C];
            Out << ' ' << Sprite->Billboard
                << std::quoted(Sprite->TextureAssetPath.generic_string());
        }
        const auto* script = m_EditorScene->TryGetComponent<ScriptComponent>(Entity);
        Out << ' ' << (script != nullptr);
        if (script)
            Out << ' ' << std::quoted(script->TypeID);
        Out << '\n';
    }
    return Out.str();
}

void EditorLayer::RequestAction(DocumentAction Action, std::filesystem::path Path)
{
    if (m_PendingAction != DocumentAction::None) return;
    m_PendingAction = Action;
    m_PendingPath = std::move(Path);
    m_Dirty = SceneSnapshot() != m_SavedSnapshot;
    if (!m_Dirty) ExecuteAction();
}

void EditorLayer::ExecuteAction()
{
    const auto Action = m_PendingAction;
    m_PendingAction = DocumentAction::None;
    if (Action == DocumentAction::None) return;
    if (Action == DocumentAction::Exit)
    {
        m_Application.Close();
        return;
    }
    if (Action == DocumentAction::Open)
    {
        std::string Error;
        auto Loaded = SceneSerializer::Load(m_PendingPath, Error);
        if (!Loaded)
        {
            AddLog("Open failed: " + Error);
            return;
        }
        StopRuntime();
        m_SceneRenderer->Clear();
        *m_EditorScene = std::move(*Loaded);
        m_ScenePath = m_PendingPath;
    }
    else
    {
        StopRuntime();
        m_SceneRenderer->Clear();
        m_EditorScene->Clear();
        if (Action == DocumentAction::New) m_ScenePath.clear();
    }
    m_SelectedEntity = entt::null;
    if (Action != DocumentAction::Clear) m_SavedSnapshot = SceneSnapshot();
    m_Dirty = SceneSnapshot() != m_SavedSnapshot;
    m_SceneRenderer->Sync();
}

void EditorLayer::DrawUnsavedDialog()
{
    if (m_PendingAction != DocumentAction::None && !m_WaitingForSave)
        ImGui::OpenPopup("Unsaved changes");
    if (ImGui::BeginPopupModal("Unsaved changes", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
    {
        ImGui::TextUnformatted("Save changes to the current scene?");
        if (ImGui::Button("Save"))
        {
            if (m_ScenePath.empty())
            {
                m_WaitingForSave = true;
                OpenSceneDialog(true);
                ImGui::CloseCurrentPopup();
            }
            else if (SaveScene(m_ScenePath))
            {
                ExecuteAction();
                ImGui::CloseCurrentPopup();
            }
        }
        ImGui::SameLine();
        if (ImGui::Button("Discard"))
        {
            ExecuteAction();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (ImGui::Button("Cancel"))
        {
            m_PendingAction = DocumentAction::None;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
}

void EditorLayer::OpenSceneDialog(bool Save)
{
    static const SDL_DialogFileFilter Filters[] = {{"Juicy Scene (JSON)", "json"}};
    auto* Data = new bool(Save);
    if (Save)
        SDL_ShowSaveFileDialog(OnSceneFileSelected, Data, m_Window.GetSDLWindow(),
                               Filters, 1, nullptr);
    else
        SDL_ShowOpenFileDialog(OnSceneFileSelected, Data, m_Window.GetSDLWindow(),
                               Filters, 1, nullptr, false);
}

void EditorLayer::AddLog(std::string Message)
{
    JE_CORE_INFO("{}", Message);                
    m_ConsoleLog.push_back(std::move(Message));
    if (m_ConsoleLog.size() > 200)
        m_ConsoleLog.erase(m_ConsoleLog.begin());
}

void EditorLayer::SetActiveScene(Scene& SceneRef)
{
    if (m_SceneRenderer)
        m_SceneRenderer->Clear();

    m_SceneRenderer.reset();

    m_ActiveScene = &SceneRef;
    m_SelectedEntity = entt::null;

    m_SceneRenderer =
        std::make_unique<SceneRenderer>(SceneRef, m_MeshLibrary, m_Sprites);

    m_SceneRenderer->Sync();
}

void EditorLayer::StartRuntime()
{
    if (m_SceneState == SceneState::Play)
        return;

    auto runtime = m_EditorScene->Clone();

    const auto initialMarker = ReadScriptMarker();

    std::string error;
    if (!runtime->OnRuntimeStart(JE_GAME_MODULE_PATH, error))
    {
        AddLog("Could not start scripts: " + error);
        return;
    }

    m_LastSeenScriptMarker = initialMarker;
    m_NextScriptReloadCheck =
        std::chrono::steady_clock::now() + std::chrono::milliseconds{250};

    m_RuntimeScene = std::move(runtime);
    SetActiveScene(*m_RuntimeScene);
    m_SceneState = SceneState::Play;
}

void EditorLayer::PollScriptReload()
{
    const auto now = std::chrono::steady_clock::now();
    if (now < m_NextScriptReloadCheck)
        return;

    m_NextScriptReloadCheck = now + std::chrono::milliseconds{250};

    const auto marker = ReadScriptMarker();
    if (!marker || marker == m_LastSeenScriptMarker)
        return;

    m_LastSeenScriptMarker = marker;

    std::string error;
    if (!m_RuntimeScene->ReloadScripts(JE_GAME_MODULE_PATH, error))
    {
        AddLog("Script hot reload failed: " + error);
        return;
    }

    AddLog("Scripts reloaded");
}

void EditorLayer::StopRuntime()
{
    if (m_SceneState == SceneState::Edit)
        return;

    m_RuntimeScene->OnRuntimeStop();

    SetActiveScene(*m_EditorScene);
    m_RuntimeScene.reset();

    m_SceneState = SceneState::Edit;
}

void EditorLayer::RefreshScriptTypes()
{
    Scene emptyScene;
    ScriptRuntime catalog;
    std::string error;

    if (catalog.Reload(emptyScene, JE_GAME_MODULE_PATH, error))
        m_ScriptTypes = catalog.GetTypes();
    else
        AddLog("Could not read script types: " + error);
}
}
