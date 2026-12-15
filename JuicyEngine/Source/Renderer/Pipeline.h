#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace JuicyEngine
{

enum class ShaderStage : uint8_t
{
    Vertex = 0,
    Fragment,
    Compute
};

struct ShaderStageDesc
{
    ShaderStage Stage = ShaderStage::Vertex;
    std::string Path;
    std::string EntryPoint = "main";
};

struct PushConstantRangeDesc
{
    ShaderStage Stage = ShaderStage::Vertex;
    uint32_t Offset = 0;
    uint32_t Size = 0;
};

struct GraphicsPipelineDesc
{
    std::string DebugName;
    std::vector<ShaderStageDesc> ShaderStages;
    uint32_t ColorAttachmentCount = 1;
    std::vector<PushConstantRangeDesc> PushConstants;
};

} // namespace JuicyEngine
