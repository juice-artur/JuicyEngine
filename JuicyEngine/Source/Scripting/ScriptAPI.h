#pragma once

#include <cstdint>

namespace JuicyEngine::Scripting
{
inline constexpr std::uint32_t ABIVersion = 1;
using EntityHandle = std::uint32_t;
inline constexpr EntityHandle InvalidEntity = ~EntityHandle{0};

enum class ScriptComponentKind : std::uint32_t
{
    Transform = 0,
    Tag       = 1,
    Sprite    = 2,
};

struct Transform
{
    float Matrix[16];
};

struct Sprite
{
    float Color[4];
    std::uint32_t Billboard;
};

struct HostAPI
{
    void* Context;
    void (*RotateLocalY)(void* context, EntityHandle entity, float radians) noexcept;
    bool (*HasComponent)(void* context, EntityHandle entity,
                         ScriptComponentKind kind) noexcept;
    bool (*GetTransform)(void* context, EntityHandle entity,
                         Transform* out) noexcept;
    bool (*SetTransform)(void* context, EntityHandle entity,
                         const Transform* value) noexcept;
    bool (*GetTag)(void* context, EntityHandle entity,
                   char* out, std::uint32_t outSize) noexcept;
    bool (*SetTag)(void* context, EntityHandle entity,
                   const char* value) noexcept;
    // Appended after the original v1 ABI; may be null when called against an older host.
    bool (*GetSprite)(void* context, EntityHandle entity,
                      Sprite* out) noexcept;
    bool (*SetSprite)(void* context, EntityHandle entity,
                      const Sprite* value) noexcept;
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