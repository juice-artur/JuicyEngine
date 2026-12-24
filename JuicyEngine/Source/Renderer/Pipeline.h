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

constexpr uint32_t ShaderStageVertexBit = 1u << static_cast<uint32_t>(ShaderStage::Vertex);
constexpr uint32_t ShaderStageFragmentBit = 1u << static_cast<uint32_t>(ShaderStage::Fragment);
constexpr uint32_t ShaderStageComputeBit = 1u << static_cast<uint32_t>(ShaderStage::Compute);

enum class VertexFormat : uint8_t
{
    Float,
    Float2,
    Float3,
    Float4,
    Int,
    Int2,
    Int3,
    Int4,
    UInt,
    UInt2,
    UInt3,
    UInt4
};

enum class VertexInputRate : uint8_t
{
    Vertex = 0,
    Instance
};

enum class CullMode : uint8_t
{
    None = 0,
    Front,
    Back,
    FrontAndBack
};

struct ShaderStageDesc
{
    ShaderStage Stage = ShaderStage::Vertex;
    std::string Path;
    std::string EntryPoint = "main";
};

struct PushConstantRangeDesc
{
    // Keep Stage/Offset/Size first so positional initializers stay compatible.
    ShaderStage Stage = ShaderStage::Vertex;
    uint32_t Offset = 0;
    uint32_t Size = 0;
    // When non-zero, overrides Stage with a combination of ShaderStage*Bit flags.
    uint32_t StageMask = 0;
};

struct VertexBindingDesc
{
    uint32_t Binding = 0;
    uint32_t Stride = 0;
    VertexInputRate InputRate = VertexInputRate::Vertex;
};

struct VertexAttributeDesc
{
    uint32_t Location = 0;
    uint32_t Binding = 0;
    VertexFormat Format = VertexFormat::Float3;
    uint32_t Offset = 0;
};

struct ColorAttachmentBlendDesc
{
    bool BlendEnable = false;
    bool WriteMaskRGBA = true;
};

struct GraphicsPipelineDesc
{
    std::string DebugName;
    std::vector<ShaderStageDesc> ShaderStages;
    uint32_t ColorAttachmentCount = 1;
    std::vector<PushConstantRangeDesc> PushConstants;

    std::vector<VertexBindingDesc> VertexBindings;
    std::vector<VertexAttributeDesc> VertexAttributes;

    bool DepthTest = true;
    bool DepthWrite = true;
    bool BlendEnable = false;
    std::vector<ColorAttachmentBlendDesc> ColorAttachmentBlends; // optional per-attachment
    CullMode Cull = CullMode::None;

    bool DepthBiasEnable = false;
    float Constant = 0;
    float Slope = 0;
    float Clamp = 0.0;
};

} // namespace JuicyEngine