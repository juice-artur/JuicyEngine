#pragma once

#include "Core/Layer.h"

#include <memory>

namespace JuicyEngine
{
class ImGuiBackend;

class ImGuiLayer : public Layer
{
public:
    explicit ImGuiLayer(std::unique_ptr<ImGuiBackend> Backend);
    ~ImGuiLayer() override;

    void OnAttach() override;
    void OnDetach() override;
    void OnUpdate(float DeltaTime) override;
    void OnEvent(Event& event) override;

    void OnBeginFrame() override;
    void OnEndFrame() override;

private:
    std::unique_ptr<ImGuiBackend> m_Backend;
};
} // namespace JuicyEngine
