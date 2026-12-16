#pragma once

#include <memory>

namespace JuicyEngine
{
enum class RendererAPI { Vulkan };

class GraphicsContext
{
public:
    enum class PresentationMode
    {
        EditorViewport,
        GameWindow
    };

    virtual ~GraphicsContext() = default;

    static std::unique_ptr<GraphicsContext> Create(RendererAPI API = RendererAPI::Vulkan);

    virtual void Init(void* Window) = 0;
    virtual void SwapBuffers() = 0;
    virtual void Shutdown() = 0;
    virtual void Draw() = 0;

    // Waits for the GPU and releases resources that UI layers may still
    // reference. Called after all layers have finished, before Shutdown().
    virtual void WaitIdle() = 0;
    virtual void PrepareShutdown() = 0;

    virtual void SetPresentationMode(PresentationMode Mode) { m_PresentationMode = Mode; }
    PresentationMode GetPresentationMode() const { return m_PresentationMode; }

protected:
    PresentationMode m_PresentationMode = PresentationMode::EditorViewport;
};
} // namespace JuicyEngine
