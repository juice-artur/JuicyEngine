#pragma once

#include "Scripting/ScriptAPI.h"

namespace JuicyEngine::Scripting
{
template<typename T>
struct ScriptComponentAccess;

class Script
{
public:
    template<typename T>
    bool GetComponent(T& out, EntityHandle entity = InvalidEntity) const noexcept
    {
        return ScriptComponentAccess<T>::Get(
            m_Host, entity == InvalidEntity ? m_Entity : entity, out);
    }

    template<typename T>
    bool SetComponent(const T& value, EntityHandle entity = InvalidEntity) const noexcept
    {
        return ScriptComponentAccess<T>::Set(
            m_Host, entity == InvalidEntity ? m_Entity : entity, value);
    }

    bool HasComponent(ScriptComponentKind kind,
                      EntityHandle entity = InvalidEntity) const noexcept
    {
        const auto target = entity == InvalidEntity ? m_Entity : entity;
        return m_Host.HasComponent &&
               m_Host.HasComponent(m_Host.Context, target, kind);
    }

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

template<>
struct ScriptComponentAccess<Transform>
{
    static bool Get(const HostAPI& host, EntityHandle entity, Transform& out) noexcept
    {
        return host.GetTransform && host.GetTransform(host.Context, entity, &out);
    }
    static bool Set(const HostAPI& host, EntityHandle entity, const Transform& value) noexcept
    {
        return host.SetTransform && host.SetTransform(host.Context, entity, &value);
    }
};

template<>
struct ScriptComponentAccess<Sprite>
{
    static bool Get(const HostAPI& host, EntityHandle entity, Sprite& out) noexcept
    {
        return host.GetSprite && host.GetSprite(host.Context, entity, &out);
    }
    static bool Set(const HostAPI& host, EntityHandle entity, const Sprite& value) noexcept
    {
        return host.SetSprite && host.SetSprite(host.Context, entity, &value);
    }
};
}
