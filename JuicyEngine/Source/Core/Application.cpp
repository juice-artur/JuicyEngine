#include "Application.h"
#include "jepch.h"

#include "Renderer/GraphicsContext.h"
#include "Platform/Vulkan/VulkanContext.h"

namespace JuicyEngine
{

#define BIND_EVENT_FN(x) std::bind(&Application::x, this, std::placeholders::_1)

Application::Application()
{
    m_Window = std::unique_ptr<Window>(Window::Create());
    m_Window->SetEventCallback(BIND_EVENT_FN(OnEvent));

    m_Context = GraphicsContext::Create();
    m_Context->Init(m_Window->GetNativeWindow());
}

Application::~Application()
{
    if (m_Context)
    {
        m_Context->WaitIdle();
        m_Context->PrepareShutdown();
    }

    m_LayerStack.Cleanup();

    if (m_Context)
        m_Context->Shutdown();
}

Window& Application::GetWindow()
{
    return *m_Window;
}

GraphicsContext& Application::GetContext()
{
    return *m_Context;
}

VulkanContext& Application::GetVulkanContext()
{
    return *static_cast<VulkanContext*>(m_Context.get());
}

void Application::PushLayer(std::unique_ptr<Layer> layer)
{
    m_LayerStack.PushLayer(std::move(layer));
}

void Application::PushOverlay(std::unique_ptr<Layer> layer)
{
    m_LayerStack.PushOverlay(std::move(layer));
}

void Application::OnEvent(Event& e)
{
    for (auto it = m_LayerStack.end(); it != m_LayerStack.begin();)
    {
        (*--it)->OnEvent(e);
        if (e.Handled)
        {
            break;
        }
    }
    if (!e.Handled)
    {
        EventDispatcher dispatcher(e);
        dispatcher.Dispatch<WindowCloseEvent>(BIND_EVENT_FN(OnWindowClose));
    }
}

void Application::Run()
{    
    using Clock = std::chrono::steady_clock;
    auto Previous = Clock::now();

    while (m_Running)
    {
        const auto Now = Clock::now();
        const float DeltaTime =
            std::chrono::duration<float>(Now - Previous).count();
        Previous = Now;

        m_Window->OnUpdate(DeltaTime);

        for (const auto& layer : m_LayerStack)
        {
            layer->OnBeginFrame();
        }

        for (const auto& layer : m_LayerStack)
        {
            layer->OnUpdate(DeltaTime);
        }

        for (const auto& layer : m_LayerStack)
        {
            layer->OnEndFrame();
        }

        m_Context->Draw();
        m_Context->SwapBuffers();
    }
}

void Application::Close()
{
    m_Running = false;
}

bool Application::OnWindowClose(WindowCloseEvent&)
{
    Close();
    return true;
}

} // namespace JuicyEngine
