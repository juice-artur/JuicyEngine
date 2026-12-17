#pragma once

#include <cstdint>

namespace JuicyEngine::Scripting
{
inline constexpr std::uint32_t ABIVersion = 1;
using EntityHandle = std::uint32_t;

struct HostAPI
{
    void* Context;
    void (*RotateLocalY)(void* context, EntityHandle entity, float radians) noexcept;
};

struct ScriptType
{
    const char* ID;
    const char* DisplayName;

    void* (*Create)() noexcept;
    void (*Destroy)(void* instance) noexcept;
    void (*Update)(void* instance, const HostAPI* host,
                   EntityHandle entity, float dt) noexcept;
};

struct ScriptModule
{
    const ScriptType* Types;
    std::uint32_t Count;
};

using GetScriptModule = const ScriptModule* (*)(std::uint32_t hostABI) noexcept;
}