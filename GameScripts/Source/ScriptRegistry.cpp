#include "MakeScriptType.h"
#include "Scripts/Rotate.script.h"

#if defined(_WIN32)
#define JE_SCRIPT_EXPORT __declspec(dllexport)
#else
#define JE_SCRIPT_EXPORT __attribute__((visibility("default")))
#endif

namespace
{
using namespace JuicyEngine::Scripting;

constexpr ScriptType Types[] = {
    MakeScriptType<GameScripts::Rotate>("game.rotate", "Rotate"),
};

constexpr ScriptModule Module{Types, 1};
}

extern "C" JE_SCRIPT_EXPORT const JuicyEngine::Scripting::ScriptModule*
JE_GetScriptModule(std::uint32_t hostABI) noexcept
{
    return hostABI == JuicyEngine::Scripting::ABIVersion ? &Module : nullptr;
}