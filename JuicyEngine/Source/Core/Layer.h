#pragma once

#include "Events/Event.h"

namespace JuicyEngine
{

class Layer
{
public:
    Layer(const std::string& name = "Layer");
    virtual ~Layer();

    virtual void OnAttach() {}

    virtual void OnDetach() {}

    virtual void OnUpdate(float DeltaTime) {(void)DeltaTime;}

    virtual void OnEvent(Event&) {}

    // Called around the update of all layers, in stack order. Intended for
    // frame-scoped work such as starting and finishing a UI frame.
    virtual void OnBeginFrame() {}

    virtual void OnEndFrame() {}

    inline const std::string& GetName() const
    {
        return m_DebugName;
    }

protected:
    std::string m_DebugName;
};

} // namespace JuicyEngine