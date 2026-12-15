#pragma once

#include <string_view>

namespace JuicyEngine
{

struct DebugColor
{
    float R = 0.2f;
    float G = 0.6f;
    float B = 1.0f;
    float A = 1.0f;
};

// Backend-agnostic command-label interface (Vulkan/D3D12/OpenGL implement this).
class GpuDebugCommands
{
public:
    virtual ~GpuDebugCommands() = default;

    virtual void BeginDebugLabel(std::string_view Name, DebugColor Color = {}) = 0;
    virtual void EndDebugLabel() = 0;
    virtual void InsertDebugLabel(std::string_view Name, DebugColor Color = {}) = 0;
};

class ScopedGpuLabel final
{
public:
    ScopedGpuLabel(GpuDebugCommands& Commands, std::string_view Name, DebugColor Color = {}) : m_Commands(Commands)
    {
        m_Commands.BeginDebugLabel(Name, Color);
    }

    ~ScopedGpuLabel()
    {
        m_Commands.EndDebugLabel();
    }

    ScopedGpuLabel(const ScopedGpuLabel&) = delete;
    ScopedGpuLabel& operator=(const ScopedGpuLabel&) = delete;
    ScopedGpuLabel(ScopedGpuLabel&&) = delete;
    ScopedGpuLabel& operator=(ScopedGpuLabel&&) = delete;

private:
    GpuDebugCommands& m_Commands;
};

} // namespace JuicyEngine
