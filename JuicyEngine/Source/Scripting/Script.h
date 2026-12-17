#pragma once

#include "Scripting/ScriptAPI.h"

namespace JuicyEngine::Scripting
{
class Script
{
public:
    Script() noexcept = default;
    virtual ~Script() noexcept = default;

    virtual void OnUpdate(float deltaTime) noexcept = 0;

    EntityHandle GetEntity() const noexcept
    {
        return m_Entity;
    }

    void RotateY(float radians) noexcept
    {
        if (m_Host.RotateLocalY)
            m_Host.RotateLocalY(m_Host.Context, m_Entity, radians);
    }

private:
    template<typename T>
    friend constexpr ScriptType MakeScriptType(const char* defaultID, const char* displayName);

    void RunUpdate(const HostAPI& host, EntityHandle entity, float deltaTime) noexcept
    {
        m_Host = host;
        m_Entity = entity;
        OnUpdate(deltaTime);
        m_Host = {};
        m_Entity = {};
    }

    HostAPI m_Host{};
    EntityHandle m_Entity{};
};
}
