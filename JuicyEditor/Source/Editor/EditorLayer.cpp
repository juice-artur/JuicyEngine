#include "EditorLayer.h"
#include "jepch.h"

#include "Core/Application.h"
#include "Core/Window.h"
#include "Renderer/MeshLibrary.h"
#include "Renderer/Viewport.h"
#include "Scene/Camera.h"
#include "SDL3/SDL_dialog.h"

#include "Events/MouseEvent.h"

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
    entt::entity Target = entt::null;
};

std::mutex g_PendingMeshPathsMutex;
std::vector<PendingMeshImport> g_PendingMeshImports;
std::string g_MeshStatus = "No meshes loaded";

void SDLCALL OnMeshFilesSelected(void* UserData, const char* const* Files, int)
{
    entt::entity Target = entt::null;
    if (UserData != nullptr)
    {
        auto* TargetPtr = static_cast<entt::entity*>(UserData);
        Target = *TargetPtr;
        delete TargetPtr;
    }

    if (!Files)
        return;

    // SDL may call this on another thread. Import on the render thread.
    const std::lock_guard Lock(g_PendingMeshPathsMutex);
    for (const char* const* File = Files; *File; ++File)
        g_PendingMeshImports.push_back(PendingMeshImport {std::filesystem::path(*File), Target});
}
}

EditorLayer::EditorLayer(Window& Window,
                         Application& Application,
                         Viewport& Viewport,
                         MeshLibrary& MeshLibrary,
                         Camera& Camera)
    : Layer("EditorLayer"),
      m_Window(Window),
      m_Application(Application),
      m_Viewport(Viewport),
      m_MeshLibrary(MeshLibrary),
      m_Camera(Camera)
{
}

EditorLayer::~EditorLayer() {}

void EditorLayer::OnAttach() {}

void EditorLayer::OnDetach() {}

void EditorLayer::OnUpdate()
{
    if (!m_Scene.IsValid(m_SelectedEntity))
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
        const MeshLibrary::MeshHandle Handle = m_MeshLibrary.ImportMesh(Import.Path);
        if (Handle == MeshLibrary::InvalidMesh)
            continue;

        entt::entity Entity = Import.Target;
        const bool AttachToExisting = m_Scene.IsValid(Entity);

        if (AttachToExisting)
        {
            if (auto* Renderer = m_Scene.TryGetComponent<MeshRendererComponent>(Entity))
            {
                if (Renderer->MeshHandleValue != MeshLibrary::InvalidMesh &&
                    Renderer->MeshHandleValue != Handle)
                {
                    m_MeshLibrary.RemoveMesh(Renderer->MeshHandleValue);
                }
                Renderer->MeshHandleValue = Handle;
            }
            else
            {
                m_Scene.AddComponent<MeshRendererComponent>(Entity, Handle);
            }

            m_MeshLibrary.SetMeshTransform(Handle, m_Scene.GetTransform(Entity).Matrix);
        }
        else
        {
            Entity = m_Scene.CreateEntity(m_MeshLibrary.GetMeshName(Handle));
            m_Scene.GetTransform(Entity).Matrix = m_MeshLibrary.GetMeshTransform(Handle);
            m_Scene.AddComponent<MeshRendererComponent>(Entity, Handle);
        }

        ++Loaded;
        m_SelectedEntity = Entity;
    }

    if (!PendingImports.empty())
    {
        g_MeshStatus = "Loaded " + std::to_string(Loaded) + "/" + std::to_string(PendingImports.size());
        AddLog(g_MeshStatus);
    }

    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Open Meshes..."))
            {
                OpenMeshImportDialog(entt::null);
            }

            if (ImGui::MenuItem("Clear Scene", nullptr, false, m_Scene.GetEntityCount() > 0))
            {
                m_MeshLibrary.ClearMeshes();
                m_Scene.Clear();
                m_SelectedEntity = entt::null;
                g_MeshStatus = "No meshes loaded";
            }

            if (ImGui::MenuItem("Exit"))
            {
                m_Application.Close();
            }
            ImGui::EndMenu();
        }
        ImGui::EndMenuBar();
    }
    DrawSceneHierarchy();
    DrawInspector();

    ImGui::Begin("FPS");
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::Text("Frame time: %.3f ms", ImGui::GetIO().DeltaTime * 1000.0f);
    ImGui::Text("Delta time: %.4f s", ImGui::GetIO().DeltaTime);
    ImGui::End();

    const bool ViewportVisible = ImGui::Begin("Scene Viewport");
    m_ViewportHovered = false;
    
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

        if (m_Scene.IsValid(m_SelectedEntity))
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
                m_Scene.GetTransform(m_SelectedEntity);
                
            ImGuizmo::Manipulate(
                glm::value_ptr(View),
                glm::value_ptr(Projection),
                m_GizmoOperation,
                m_GizmoOperation == ImGuizmo::SCALE ? ImGuizmo::LOCAL : m_GizmoMode,
                glm::value_ptr(Transform.Matrix));
        }

        if (ImageHovered &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            (!m_Scene.IsValid(m_SelectedEntity) || (!ImGuizmo::IsOver() && !ImGuizmo::IsUsing())) &&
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

                entt::entity PickedEntity = entt::null;
                if (Picked >= 0)
                {
                    const auto PickedHandle = static_cast<MeshLibrary::MeshHandle>(Picked);
                    m_Scene.ForEach<TransformComponent, MeshRendererComponent>(
                        [&](entt::entity Entity, TransformComponent&, MeshRendererComponent& Renderer)
                        {
                            if (PickedEntity == entt::null && Renderer.MeshHandleValue == PickedHandle)
                                PickedEntity = Entity;
                        });
                }

                if (PickedEntity != m_SelectedEntity)
                {
                    m_SelectedEntity = PickedEntity;
                
                    if (m_Scene.IsValid(m_SelectedEntity))
                    {
                        AddLog(
                            "Selected: " +
                            m_Scene.GetTag(m_SelectedEntity).Name);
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

    m_Scene.ForEach<TransformComponent, MeshRendererComponent>(
        [this](entt::entity, TransformComponent& Transform, MeshRendererComponent& Renderer)
        {
            if (m_MeshLibrary.IsMeshValid(Renderer.MeshHandleValue))
                m_MeshLibrary.SetMeshTransform(Renderer.MeshHandleValue, Transform.Matrix);
        });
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
        m_SelectedEntity = m_Scene.CreateEntity();
        AddLog("Created: " + m_Scene.GetTag(m_SelectedEntity).Name);
    }

    ImGui::Text("Objects: %zu", m_Scene.GetEntityCount());
    ImGui::Separator();

    entt::entity PendingDuplicate = entt::null;
    entt::entity PendingDelete = entt::null;
    for (const auto Entity : m_Scene.GetEntities())
    {
        const auto& Tag = m_Scene.GetTag(Entity);
        const auto ID = std::to_string(entt::to_integral(Entity));
        ImGui::PushID(ID.c_str());
        // The hidden label keeps the widget identity stable while renaming.
        const std::string Label = (Tag.Name.empty() ? "<Unnamed>" : Tag.Name) + "###Entity";
        if (ImGui::Selectable(Label.c_str(), Entity == m_SelectedEntity))
            m_SelectedEntity = Entity;

        if (ImGui::BeginPopupContextItem("EntityActions"))
        {
            if (ImGui::MenuItem("Duplicate"))
                PendingDuplicate = Entity;
            if (ImGui::MenuItem("Delete"))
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
    if (!m_Scene.IsValid(m_SelectedEntity))
    {
        ImGui::TextUnformatted("No object selected");
        ImGui::End();
        return;
    }

    const auto Entity = m_SelectedEntity;
    const auto ID = std::to_string(entt::to_integral(Entity));
    ImGui::PushID(ID.c_str());
    auto& Tag = m_Scene.GetTag(Entity);
    auto& Transform = m_Scene.GetTransform(Entity);
    ImGui::InputText("Name", &Tag.Name);

    const auto* Renderer = m_Scene.TryGetMeshRenderer(Entity);
    bool RemoveMeshComponent = false;
    if (Renderer != nullptr)
    {
        ImGui::TextUnformatted("Type: Mesh entity");
        ImGui::Text("Mesh handle: %zu", static_cast<std::size_t>(Renderer->MeshHandleValue));
        if (ImGui::Button("Replace Mesh..."))
            OpenMeshImportDialog(Entity);
        ImGui::SameLine();
        RemoveMeshComponent = ImGui::Button("Remove Mesh");
    }
    else
    {
        ImGui::TextUnformatted("Type: Empty entity");
        if (ImGui::Button("Add Mesh..."))
            OpenMeshImportDialog(Entity);
    }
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
    const bool Duplicate = ImGui::Button("Duplicate");
    ImGui::SameLine();
    const bool Delete = ImGui::Button("Delete");
    ImGui::PopID();
    ImGui::End();

    // Component references above must not be used after either action.
    if (RemoveMeshComponent)
    {
        if (const auto* R = m_Scene.TryGetMeshRenderer(Entity))
        {
            if (R->MeshHandleValue != MeshLibrary::InvalidMesh)
                m_MeshLibrary.RemoveMesh(R->MeshHandleValue);
        }
        m_Scene.RemoveComponent<MeshRendererComponent>(Entity);
        AddLog("Removed mesh from entity");
        return;
    }
    if (Delete)
        DeleteEntity(Entity);
    else if (Duplicate)
        DuplicateEntity(Entity);
}

void EditorLayer::DuplicateEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return;

    // Duplicate renderer resource first when needed, so scene stays unchanged on failure.
    MeshLibrary::MeshHandle NewMeshHandle = MeshLibrary::InvalidMesh;
    if (const auto* Renderer = m_Scene.TryGetMeshRenderer(Entity))
    {
        NewMeshHandle = m_MeshLibrary.DuplicateMesh(Renderer->MeshHandleValue);
        if (NewMeshHandle == MeshLibrary::InvalidMesh)
        {
            AddLog("Duplicate failed: mesh instance limit or allocation failure");
            return;
        }
    }

    const auto Copy = m_Scene.DuplicateEntity(Entity);
    if (Copy == entt::null)
    {
        if (NewMeshHandle != MeshLibrary::InvalidMesh)
            m_MeshLibrary.RemoveMesh(NewMeshHandle);
        AddLog("Duplicate failed");
        return;
    }

    if (auto* Renderer = m_Scene.TryGetComponent<MeshRendererComponent>(Copy))
    {
        Renderer->MeshHandleValue = NewMeshHandle;
        m_MeshLibrary.SetMeshTransform(NewMeshHandle, m_Scene.GetTransform(Copy).Matrix);
    }

    m_SelectedEntity = Copy;
    AddLog("Duplicated: " + m_Scene.GetTag(Copy).Name);
}

void EditorLayer::DeleteEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return;

    const auto Name = m_Scene.GetTag(Entity).Name;

    // Release renderer resource (if any) before removing the entity.
    if (const auto* Renderer = m_Scene.TryGetMeshRenderer(Entity))
    {
        if (Renderer->MeshHandleValue != MeshLibrary::InvalidMesh &&
            !m_MeshLibrary.RemoveMesh(Renderer->MeshHandleValue))
        {
            AddLog("Delete failed: " + Name);
            return;
        }
    }

    m_Scene.DestroyEntity(Entity);
    if (m_SelectedEntity == Entity)
        m_SelectedEntity = entt::null;
    AddLog("Deleted: " + Name);
}

void EditorLayer::OnEvent(Event& event)
{
    EventDispatcher Dispatcher(event);
    Dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& e)
    {
        if (!m_ViewportHovered)
            return false;

        m_Camera.Zoom(e.GetYOffset());
        return true; 
    });
}

void EditorLayer::OpenMeshImportDialog(entt::entity TargetEntity)
{
    static const SDL_DialogFileFilter Filters[] = {
        {"glTF / GLB", "gltf;glb"},
        {"All files", "*"},
    };

    entt::entity* UserData = nullptr;
    if (TargetEntity != entt::null)
        UserData = new entt::entity(TargetEntity);

    SDL_ShowOpenFileDialog(OnMeshFilesSelected,
                           UserData,
                           m_Window.GetSDLWindow(),
                           Filters,
                           static_cast<int>(std::size(Filters)),
                           nullptr,
                           // Only single-select when attaching to an existing entity.
                           TargetEntity == entt::null);
}

void EditorLayer::AddLog(std::string Message)
{
    JE_CORE_INFO("{}", Message);                
    m_ConsoleLog.push_back(std::move(Message));
    if (m_ConsoleLog.size() > 200)
        m_ConsoleLog.erase(m_ConsoleLog.begin());
}
}
