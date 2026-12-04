#pragma once

#include <memory>

#include "LayerStack.h"
#include "Events/Event.h"
#include "Window.h"
#include "Events/ApplicationEvent.h"

namespace JuicyEngine
{
class GraphicsContext;
class VulkanContext;

class Application
{
public:
    Application();
    virtual ~Application();

    void Run();
    void Close();

    void OnEvent(Event& e);

    void PushLayer(std::unique_ptr<Layer> layer);
    void PushOverlay(std::unique_ptr<Layer> layer);

    Window& GetWindow();
    GraphicsContext& GetContext();
    VulkanContext& GetVulkanContext();

private:
    bool OnWindowClose(WindowCloseEvent& e);

    std::unique_ptr<Window> m_Window;
    std::unique_ptr<GraphicsContext> m_Context;
    bool m_Running = true;
    LayerStack m_LayerStack;
};

// To be defined in CLIENT
Application* CreateApplication();

} // namespace JuicyEngine
