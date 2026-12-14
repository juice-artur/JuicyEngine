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

        ImGuiID dock_main_id = ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Left, 0.3f, nullptr, &dockspace_id);

        ImGuiID dock_right_up, dock_right_down;
        ImGui::DockBuilderSplitNode(dockspace_id, ImGuiDir_Up, 0.35f, &dock_right_up, &dock_right_down);

        ImGui::DockBuilderDockWindow("FPS", dockspace_id);
        ImGui::DockBuilderDockWindow("Scene Viewport", dock_main_id);
        ImGui::DockBuilderDockWindow("Properties", dock_right_up);
        ImGui::DockBuilderDockWindow("Console", dock_right_down);
        ImGui::DockBuilderFinish(dockspace_id);
        first_frame = false;
    }

    std::vector<std::filesystem::path> PendingPaths;
    {
        const std::lock_guard Lock(g_PendingMeshPathsMutex);
        PendingPaths.swap(g_PendingMeshPaths);
    }

    if (!PendingPaths.empty())
    {
        std::size_t Loaded = 0;
        for (const auto& Path : PendingPaths)
        {
            if (m_MeshLibrary.LoadFromFile(Path))
                ++Loaded;
        }
        g_MeshStatus = "Loaded " + std::to_string(Loaded) + "/" + std::to_string(PendingPaths.size()) +
                       " (total " + std::to_string(m_MeshLibrary.GetMeshCount()) + ")";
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

            if (ImGui::MenuItem("Clear Scene", nullptr, false, m_MeshLibrary.GetMeshCount() > 0))
            {
                m_MeshLibrary.ClearMeshes();
                m_SelectedMeshIndex = -1;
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
    ImGui::Begin("FPS");
    ImGui::Text("FPS: %.1f", ImGui::GetIO().Framerate);
    ImGui::Text("Frame time: %.3f ms", 1000.0f / ImGui::GetIO().Framerate);
    ImGui::Text("Delta time: %.4f s", m_FrameTime);
    ImGui::End();

    ImGui::Begin("Scene Viewport");
    m_ViewportHovered = ImGui::IsWindowHovered();
    
    ImVec2 viewport_panel_size = ImGui::GetContentRegionAvail();
    if (viewport_panel_size.x > 0.0f && viewport_panel_size.y > 0.0f)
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

        if (m_SelectedMeshIndex >= 0 &&
            static_cast<std::size_t>(m_SelectedMeshIndex) <
                m_MeshLibrary.GetMeshCount())
        {
            const auto Index = static_cast<std::size_t>(m_SelectedMeshIndex);
        
            ImGuizmo::SetDrawlist();
            ImGuizmo::SetOrthographic(false);
            ImGuizmo::SetRect(
                ImageMin.x, ImageMin.y,
                ImageSize.x, ImageSize.y
            );
        
            const glm::mat4 View = m_Camera.GetViewMatrix();
            const glm::mat4 Projection =
                m_Camera.GetProjectionMatrix(ImageSize.x / ImageSize.y);
        
            glm::mat4 Transform = m_MeshLibrary.GetMeshTransform(Index);
        
            if (ImGuizmo::Manipulate(
                    glm::value_ptr(View),
                    glm::value_ptr(Projection),
                    ImGuizmo::TRANSLATE,
                    ImGuizmo::WORLD,
                    glm::value_ptr(Transform)))
            {
                m_MeshLibrary.SetMeshTransform(Index, Transform);
            }
        }

        if (ImageHovered &&
            ImGui::IsMouseClicked(ImGuiMouseButton_Left) &&
            !ImGuizmo::IsOver() &&
            !ImGuizmo::IsUsing() &&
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

                if (Picked != m_SelectedMeshIndex)
                {
                    m_SelectedMeshIndex = Picked;
                
                    if (m_SelectedMeshIndex >= 0 &&
                        static_cast<std::size_t>(m_SelectedMeshIndex) < m_MeshLibrary.GetMeshCount())
                    {
                        const std::string Name =
                            m_MeshLibrary.GetMeshName(static_cast<std::size_t>(m_SelectedMeshIndex));
                        AddLog("Selected: " + Name + " (#" + std::to_string(m_SelectedMeshIndex) + ")");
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

    ImGui::Begin("Properties");
    ImGui::TextUnformatted(g_MeshStatus.c_str());
    ImGui::End();

    ImGui::Begin("Console");
    for (const auto& Line : m_ConsoleLog)
        ImGui::TextUnformatted(Line.c_str());
    if (ImGui::GetScrollY() >= ImGui::GetScrollMaxY())
        ImGui::SetScrollHereY(1.0f);
    ImGui::End();

    ImGui::End();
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
