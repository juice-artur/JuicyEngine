#pragma once

#include "Scripting/Script.h"
#include <type_traits>
#include <concepts>
#include <new>

namespace JuicyEngine::Scripting
{
template<typename T>
constexpr ScriptType MakeScriptType(const char* defaultID, const char* displayName)
{
    static_assert(std::derived_from<T, Script>,
                  "Scripts must publicly derive from Script");
    static_assert(!std::is_abstract_v<T>,
                  "Scripts must implement OnUpdate");
    static_assert(std::is_nothrow_default_constructible_v<T>,
                  "Scripts must have a noexcept default constructor");
    static_assert(std::is_nothrow_destructible_v<T>,
                  "Scripts must have a noexcept destructor");

    const char* id = defaultID;
    if constexpr (requires { T::ScriptID; })
    {
        constexpr const char* explicitID = T::ScriptID;
        static_assert(explicitID && explicitID[0] != '\0',
                      "ScriptID must be a non-empty constant string");
        id = explicitID;
    }

    return ScriptType{
        id,
        displayName,
        []() noexcept -> void* {
            return new (std::nothrow) T;
        },
        [](void* instance) noexcept {
            delete static_cast<T*>(instance);
        },
        [](void* instance, const HostAPI* host, EntityHandle entity, float dt) noexcept {
            Script& script = *static_cast<T*>(instance);
            script.RunUpdate(*host, entity, dt);
        },
    };
}
}
