#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace JuicyEngine
{

// API-agnostic resource creation descriptors.
// Backends consume these and map fields to native API objects.
struct BufferDesc
{
    size_t Size = 0;
    std::string DebugName;
};

struct TextureDesc
{
    uint32_t Width = 0;
    uint32_t Height = 0;
    std::string DebugName;
};

struct TextureFileDesc
{
    std::string Path;
    std::string DebugName;
};

} // namespace JuicyEngine
