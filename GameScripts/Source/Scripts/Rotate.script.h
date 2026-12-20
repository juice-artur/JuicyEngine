#pragma once

#include "Scripting/Script.h"

namespace GameScripts
{
class Rotate final : public JuicyEngine::Scripting::Script
{
public:
    static constexpr char ScriptID[] = "game.rotate";

    void OnUpdate(float deltaTime) noexcept override
    {
        RotateY(m_Speed * deltaTime);
    }

private:
    float m_Speed = 25.0f;
};
}
