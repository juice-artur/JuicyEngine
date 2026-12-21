#pragma once

#include "Scripting/Script.h"
#include "Scripting/ScriptAPI.h"

namespace GameScripts
{
class Rotate final : public JuicyEngine::Scripting::Script
{
public:
    static constexpr char ScriptID[] = "game.rotate";

    void OnUpdate(float deltaTime) noexcept override
    {
        RotateY(m_Speed * deltaTime);

        JuicyEngine::Scripting::Transform transform{};
        if (!GetComponent(transform))
            return;
    }

private:
    float m_Speed = 25.0f;
};
}
