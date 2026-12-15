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
std::mutex g_PendingMeshPathsMutex;
std::vector<std::filesystem::path> g_PendingMeshPaths;
std::string g_MeshStatus = "No meshes loaded";

void SDLCALL OnMeshFilesSelected(void*, const char* const* Files, int)
{
    if (!Files)
        return;

    // SDL may call this on another thread. Import on the render thread.
    const std::lock_guard Lock(g_PendingMeshPathsMutex);
    for (const char* const* File = Files; *File; ++File)
        g_PendingMeshPaths.emplace_back(*File);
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

    std::vector<std::filesystem::path> PendingPaths;
    {
        const std::lock_guard Lock(g_PendingMeshPathsMutex);
        PendingPaths.swap(g_PendingMeshPaths);
    }

    std::size_t Loaded = 0;
    for (const auto& Path : PendingPaths)
    {
        const entt::entity Entity =
            m_Scene.ImportMesh(m_MeshLibrary, Path);

        if (Entity != entt::null)
        {
            ++Loaded;
            m_SelectedEntity = Entity;
        }
    }

    if (!PendingPaths.empty())
    {
        g_MeshStatus = "Loaded " + std::to_string(Loaded) + "/" + std::to_string(PendingPaths.size());
        AddLog(g_MeshStatus);
    }

    if (ImGui::BeginMenuBar())
    {
        if (ImGui::BeginMenu("File"))
        {
            if (ImGui::MenuItem("Open Meshes..."))
            {
                static const SDL_DialogFileFilter Filters[] = {
                    {"glTF / GLB", "gltf;glb"},
                    {"All files", "*"},
                };
                SDL_ShowOpenFileDialog(OnMeshFilesSelected,
                                       nullptr,
                                       m_Window.GetSDLWindow(),
                                       Filters,
                                       static_cast<int>(std::size(Filters)),
                                       nullptr,
                                       true);
            }

            if (ImGui::MenuItem("Clear Scene", nullptr, false, m_Scene.GetEntityCount() > 0))
            {
                m_Scene.Clear(m_MeshLibrary);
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

                const entt::entity PickedEntity = Picked  >= 0 ? m_Scene.FindEntityByMeshIndex(
              static_cast<std::size_t>(Picked)) : entt::null;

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

    m_Scene.SyncTransforms(m_MeshLibrary);
}

void EditorLayer::DrawSceneHierarchy()
{
    if (!ImGui::Begin("Scene Hierarchy"))
    {
        ImGui::End();
        return;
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
    if (PendingDuplicate != entt::null)
        DuplicateEntity(PendingDuplicate);
    if (PendingDelete != entt::null)
        DeleteEntity(PendingDelete);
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
    if (Delete)
        DeleteEntity(Entity);
    else if (Duplicate)
        DuplicateEntity(Entity);
}

void EditorLayer::DuplicateEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return;

    const auto Copy = m_Scene.DuplicateEntity(m_MeshLibrary, Entity);
    if (Copy == entt::null)
    {
        AddLog("Duplicate failed: mesh instance limit or allocation failure");
        return;
    }
    m_SelectedEntity = Copy;
    AddLog("Duplicated: " + m_Scene.GetTag(Copy).Name);
}

void EditorLayer::DeleteEntity(entt::entity Entity)
{
    if (!m_Scene.IsValid(Entity))
        return;

    const auto Name = m_Scene.GetTag(Entity).Name;
    if (!m_Scene.DestroyEntity(m_MeshLibrary, Entity))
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
    Dispatcher.Dispatch<MouseScrolledEvent>([this](MouseScrolledEvent& e)
    {
        if (!m_ViewportHovered)
            return false;

        m_Camera.Zoom(e.GetYOffset());
        return true; 
    });
}

void EditorLayer::AddLog(std::string Message)
{
    JE_CORE_INFO("{}", Message);                
    m_ConsoleLog.push_back(std::move(Message));
    if (m_ConsoleLog.size() > 200)
        m_ConsoleLog.erase(m_ConsoleLog.begin());
}
}
