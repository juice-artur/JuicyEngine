#pragma once

namespace JuicyEngine
{

/**
 * Window/renderer-specific part of the ImGui integration.
 *
 * ImGuiLayer owns the ImGui context and the generic frame lifecycle. A backend
 * only knows how to initialize its platform and renderer bindings and how to
 * start a new frame.
 */
class ImGuiBackend
{
public:
    virtual ~ImGuiBackend() = default;

    virtual void Init() = 0;
    virtual void NewFrame() = 0;
    virtual void Shutdown() = 0;
};

} // namespace JuicyEngine
