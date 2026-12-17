#include "jepch.h"
#include "ImGuiLayer.h"

#include "ImGui/ImGuiBackend.h"

#include <imgui.h>
#include <ImGuizmo.h>

namespace JuicyEngine
{
ImGuiLayer::ImGuiLayer(std::unique_ptr<ImGuiBackend> Backend)
    : Layer("ImGuiLayer"), m_Backend(std::move(Backend)) {}

ImGuiLayer::~ImGuiLayer() {}

void ImGuiLayer::OnAttach()
{
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    ImFontConfig BaseConfig;
    BaseConfig.SizePixels = 16.0f;
    io.Fonts->AddFontDefault(&BaseConfig);

    ImFontConfig IconConfig;
    IconConfig.MergeMode = true;
    IconConfig.PixelSnapH = true;


    static const ImWchar IconRanges[] = { 0xf04b, 0xf04d, 0 };

    io.Fonts->AddFontFromFileTTF(
        "Assets/Fonts/fontawesome/otfs/"
        "Font Awesome 7 Free-Solid-900.otf",
        16.0f,
        &IconConfig,
        IconRanges
    );
    ImGui::StyleColorsDark();

    JE_CORE_ASSERT(m_Backend, "ImGuiLayer requires a backend!")
    m_Backend->Init();
}

void ImGuiLayer::OnDetach()
{
    if (m_Backend)
        m_Backend->Shutdown();

    ImGui::DestroyContext();
}

void ImGuiLayer::OnUpdate(float DeltaTime) {(void)(DeltaTime);}

void ImGuiLayer::OnEvent(Event&) {}

void ImGuiLayer::OnBeginFrame()
{
    m_Backend->NewFrame();
    ImGui::NewFrame();
    ImGuizmo::BeginFrame();
}

void ImGuiLayer::OnEndFrame()
{
    ImGui::Render();
}
} // namespace JuicyEngine
