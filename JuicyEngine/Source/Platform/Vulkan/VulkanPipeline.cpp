#include "VulkanPipeline.h"

#include "VulkanContext.h"
#include "VulkanShader.h"
#include "Core/Assert.h"
#include "Renderer/Mesh.h"

#include <array>

namespace JuicyEngine
{

static VkFormat ToVkFormat(VertexFormat Format)
{
    switch (Format)
    {
        case VertexFormat::Float: return VK_FORMAT_R32_SFLOAT;
        case VertexFormat::Float2: return VK_FORMAT_R32G32_SFLOAT;
        case VertexFormat::Float3: return VK_FORMAT_R32G32B32_SFLOAT;
        case VertexFormat::Float4: return VK_FORMAT_R32G32B32A32_SFLOAT;
        case VertexFormat::Int: return VK_FORMAT_R32_SINT;
        case VertexFormat::Int2: return VK_FORMAT_R32G32_SINT;
        case VertexFormat::Int3: return VK_FORMAT_R32G32B32_SINT;
        case VertexFormat::Int4: return VK_FORMAT_R32G32B32A32_SINT;
        case VertexFormat::UInt: return VK_FORMAT_R32_UINT;
        case VertexFormat::UInt2: return VK_FORMAT_R32G32_UINT;
        case VertexFormat::UInt3: return VK_FORMAT_R32G32B32_UINT;
        case VertexFormat::UInt4: return VK_FORMAT_R32G32B32A32_UINT;
    }

    JE_CORE_ASSERT(false, "Unknown vertex format!");
    return VK_FORMAT_R32G32B32_SFLOAT;
}

static VkVertexInputRate ToVkInputRate(VertexInputRate Rate)
{
    switch (Rate)
    {
        case VertexInputRate::Vertex: return VK_VERTEX_INPUT_RATE_VERTEX;
        case VertexInputRate::Instance: return VK_VERTEX_INPUT_RATE_INSTANCE;
    }

    JE_CORE_ASSERT(false, "Unknown input rate!");
    return VK_VERTEX_INPUT_RATE_VERTEX;
}

static VkCullModeFlags ToVkCullMode(CullMode Mode)
{
    switch (Mode)
    {
        case CullMode::None: return VK_CULL_MODE_NONE;
        case CullMode::Front: return VK_CULL_MODE_FRONT_BIT;
        case CullMode::Back: return VK_CULL_MODE_BACK_BIT;
        case CullMode::FrontAndBack: return VK_CULL_MODE_FRONT_AND_BACK;
    }

    JE_CORE_ASSERT(false, "Unknown cull mode!");
    return VK_CULL_MODE_NONE;
}

VkShaderStageFlagBits VulkanPipeline::ToVkStage(ShaderStage Stage)
{
    switch (Stage)
    {
        case ShaderStage::Vertex: return VK_SHADER_STAGE_VERTEX_BIT;
        case ShaderStage::Fragment: return VK_SHADER_STAGE_FRAGMENT_BIT;
        case ShaderStage::Compute: return VK_SHADER_STAGE_COMPUTE_BIT;
    }

    JE_CORE_ASSERT(false, "Unknown shader stage!");
    return VK_SHADER_STAGE_VERTEX_BIT;
}

static VkShaderStageFlags ToVkStageFlags(uint32_t StageMask)
{
    VkShaderStageFlags Flags = 0;
    if (StageMask & ShaderStageVertexBit) Flags |= VK_SHADER_STAGE_VERTEX_BIT;
    if (StageMask & ShaderStageFragmentBit) Flags |= VK_SHADER_STAGE_FRAGMENT_BIT;
    if (StageMask & ShaderStageComputeBit) Flags |= VK_SHADER_STAGE_COMPUTE_BIT;
    return Flags;
}

void VulkanPipeline::Create(const GraphicsPipelineDesc& Desc,
                            VkRenderPass RenderPass,
                            VkDescriptorSetLayout DescriptorSetLayout)
{
    JE_CORE_ASSERT(DescriptorSetLayout != VK_NULL_HANDLE, "Pipeline requires a descriptor set layout!");
    // Recreating a pipeline without releasing the previous one leaks both the
    // VkPipeline and its VkPipelineLayout (VUID-vkDestroyDevice-device-05137).
    if (Pipeline != VK_NULL_HANDLE)
        Shutdown();
    DescriptorSetLayoutHandle = DescriptorSetLayout;

    std::vector<VkShaderModule> ShaderModules;
    std::vector<VkPipelineShaderStageCreateInfo> Stages;
    ShaderModules.reserve(Desc.ShaderStages.size());
    Stages.reserve(Desc.ShaderStages.size());

    for (const auto& StageDesc : Desc.ShaderStages)
    {
        const auto Code = VulkanShader::ReadFile(StageDesc.Path);
        VkShaderModule Module = VulkanShader::CreateShaderModule(m_Context.GetDevice()->GetLogicalDevice(), Code);
        ShaderModules.push_back(Module);
        m_Context.GetDevice()->GetDebug().SetObjectName(
            VK_OBJECT_TYPE_SHADER_MODULE, Module, StageDesc.Path);

        VkPipelineShaderStageCreateInfo StageInfo {};
        StageInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO;
        StageInfo.stage = ToVkStage(StageDesc.Stage);
        StageInfo.module = Module;
        StageInfo.pName = StageDesc.EntryPoint.c_str();
        Stages.push_back(StageInfo);
    }

    std::vector<VkVertexInputBindingDescription> Bindings;
    Bindings.reserve(Desc.VertexBindings.size());
    for (const auto& Binding : Desc.VertexBindings)
    {
        Bindings.push_back({
            .binding = Binding.Binding,
            .stride = Binding.Stride,
            .inputRate = ToVkInputRate(Binding.InputRate),
        });
    }

    std::vector<VkVertexInputAttributeDescription> Attributes;
    Attributes.reserve(Desc.VertexAttributes.size());
    for (const auto& Attribute : Desc.VertexAttributes)
    {
        VkVertexInputAttributeDescription VkAttribute {};
        VkAttribute.location = Attribute.Location;
        VkAttribute.binding = Attribute.Binding;
        VkAttribute.format = ToVkFormat(Attribute.Format);
        VkAttribute.offset = Attribute.Offset;
        Attributes.push_back(VkAttribute);
    }

    VkPipelineVertexInputStateCreateInfo VertexInputInfo {};
    VertexInputInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO;
    VertexInputInfo.vertexBindingDescriptionCount = static_cast<uint32_t>(Bindings.size());
    VertexInputInfo.pVertexBindingDescriptions = Bindings.empty() ? nullptr : Bindings.data();
    VertexInputInfo.vertexAttributeDescriptionCount = static_cast<uint32_t>(Attributes.size());
    VertexInputInfo.pVertexAttributeDescriptions = Attributes.empty() ? nullptr : Attributes.data();

    VkPipelineInputAssemblyStateCreateInfo InputAssembly {};
    InputAssembly.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO;
    InputAssembly.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    InputAssembly.primitiveRestartEnable = VK_FALSE;

    VkPipelineViewportStateCreateInfo ViewportState {};
    ViewportState.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO;
    ViewportState.viewportCount = 1;
    ViewportState.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo Rasterizer {};
    Rasterizer.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO;
    Rasterizer.depthClampEnable = VK_FALSE;
    Rasterizer.rasterizerDiscardEnable = VK_FALSE;
    Rasterizer.polygonMode = VK_POLYGON_MODE_FILL;
    Rasterizer.lineWidth = 1.0f;
    Rasterizer.cullMode = ToVkCullMode(Desc.Cull);
    Rasterizer.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;
    Rasterizer.depthBiasEnable = Desc.DepthBiasEnable ? VK_TRUE : VK_FALSE;
    Rasterizer.depthBiasConstantFactor = Desc.Constant;
    Rasterizer.depthBiasClamp = Desc.Clamp;
    Rasterizer.depthBiasEnable = Desc.DepthBiasEnable ? VK_TRUE : VK_FALSE;
    Rasterizer.depthBiasSlopeFactor = Desc.Slope;

    VkPipelineMultisampleStateCreateInfo Multisampling {};
    Multisampling.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO;
    Multisampling.sampleShadingEnable = VK_FALSE;
    Multisampling.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;

    VkPipelineDepthStencilStateCreateInfo DepthStencil {};
    DepthStencil.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO;
    DepthStencil.depthTestEnable = Desc.DepthTest ? VK_TRUE : VK_FALSE;
    DepthStencil.depthWriteEnable = Desc.DepthWrite ? VK_TRUE : VK_FALSE;
    DepthStencil.depthCompareOp = VK_COMPARE_OP_LESS;
    DepthStencil.depthBoundsTestEnable = VK_FALSE;
    DepthStencil.stencilTestEnable = VK_FALSE;

    std::vector<VkPipelineColorBlendAttachmentState> ColorBlendAttachments(Desc.ColorAttachmentCount);
    for (size_t i = 0; i < ColorBlendAttachments.size(); ++i)
    {
        auto& Attachment = ColorBlendAttachments[i];
        Attachment = {};
        const bool blendEnable = (i < Desc.ColorAttachmentBlends.size())
            ? Desc.ColorAttachmentBlends[i].BlendEnable
            : Desc.BlendEnable;
        const bool writeMask = (i < Desc.ColorAttachmentBlends.size())
            ? Desc.ColorAttachmentBlends[i].WriteMaskRGBA
            : true;
        Attachment.colorWriteMask = writeMask
            ? (VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT)
            : 0;
        Attachment.blendEnable = blendEnable ? VK_TRUE : VK_FALSE;
        Attachment.srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA;
        Attachment.dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        Attachment.colorBlendOp = VK_BLEND_OP_ADD;
        Attachment.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        Attachment.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
        Attachment.alphaBlendOp = VK_BLEND_OP_ADD;
    }

    VkPipelineColorBlendStateCreateInfo ColorBlending {};
    ColorBlending.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO;
    ColorBlending.logicOpEnable = VK_FALSE;
    ColorBlending.logicOp = VK_LOGIC_OP_COPY;
    ColorBlending.attachmentCount = static_cast<uint32_t>(ColorBlendAttachments.size());
    ColorBlending.pAttachments = ColorBlendAttachments.data();
    ColorBlending.blendConstants[0] = 0.0f;
    ColorBlending.blendConstants[1] = 0.0f;
    ColorBlending.blendConstants[2] = 0.0f;
    ColorBlending.blendConstants[3] = 0.0f;

    std::vector<VkDynamicState> DynamicStates = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};

    VkPipelineDynamicStateCreateInfo DynamicState {};
    DynamicState.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO;
    DynamicState.dynamicStateCount = static_cast<uint32_t>(DynamicStates.size());
    DynamicState.pDynamicStates = DynamicStates.data();

    std::vector<VkPushConstantRange> PushConstants;
    PushConstants.reserve(Desc.PushConstants.size());
    for (const auto& Range : Desc.PushConstants)
    {
        VkPushConstantRange VkRange {};
        VkRange.stageFlags = Range.StageMask
            ? ToVkStageFlags(Range.StageMask)
            : static_cast<VkShaderStageFlags>(ToVkStage(Range.Stage));
        VkRange.offset = Range.Offset;
        VkRange.size = Range.Size;
        PushConstants.push_back(VkRange);
    }

    VkPipelineLayoutCreateInfo PipelineLayoutInfo {};
    PipelineLayoutInfo.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO;
    PipelineLayoutInfo.setLayoutCount = 1;
    PipelineLayoutInfo.pSetLayouts = &DescriptorSetLayoutHandle;
    PipelineLayoutInfo.pushConstantRangeCount = static_cast<uint32_t>(PushConstants.size());
    PipelineLayoutInfo.pPushConstantRanges = PushConstants.data();

    auto PipelineLayoutResult = vkCreatePipelineLayout(
        m_Context.GetDevice()->GetLogicalDevice(), &PipelineLayoutInfo, nullptr, &PipelineLayout);

    JE_CORE_ASSERT(PipelineLayoutResult == VK_SUCCESS, "Failed to create pipeline layout!")

    if (!Desc.DebugName.empty())
        m_Context.GetDevice()->GetDebug().SetObjectName(
            VK_OBJECT_TYPE_PIPELINE_LAYOUT, PipelineLayout, Desc.DebugName + ".Layout");

    VkDebugUtilsObjectNameInfoEXT PipelineNameInfo {
        VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT,
        nullptr,
        VK_OBJECT_TYPE_PIPELINE,
        0,
        Desc.DebugName.c_str(),
    };

    VkGraphicsPipelineCreateInfo PipelineInfo {};
    PipelineInfo.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO;
    PipelineInfo.stageCount = static_cast<uint32_t>(Stages.size());
    PipelineInfo.pStages = Stages.data();
    PipelineInfo.pVertexInputState = &VertexInputInfo;
    PipelineInfo.pInputAssemblyState = &InputAssembly;
    PipelineInfo.pViewportState = &ViewportState;
    PipelineInfo.pRasterizationState = &Rasterizer;
    PipelineInfo.pMultisampleState = &Multisampling;
    PipelineInfo.pColorBlendState = &ColorBlending;
    PipelineInfo.pDynamicState = &DynamicState;
    PipelineInfo.layout = PipelineLayout;
    PipelineInfo.renderPass = RenderPass;
    PipelineInfo.subpass = 0;
    PipelineInfo.pDepthStencilState = &DepthStencil;
    PipelineInfo.basePipelineHandle = VK_NULL_HANDLE;

    if (m_Context.GetDevice()->GetDebug().IsEnabled() && !Desc.DebugName.empty())
    {
        PipelineInfo.pNext = &PipelineNameInfo;
    }

    auto Result = vkCreateGraphicsPipelines(
        m_Context.GetDevice()->GetLogicalDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);

    JE_CORE_ASSERT(Result == VK_SUCCESS, "Failed to create graphics pipeline!")

    if (!Desc.DebugName.empty())
        m_Context.GetDevice()->GetDebug().SetObjectName(VK_OBJECT_TYPE_PIPELINE, Pipeline, Desc.DebugName);

    for (auto Module : ShaderModules)
        vkDestroyShaderModule(m_Context.GetDevice()->GetLogicalDevice(), Module, nullptr);
}

void VulkanPipeline::Shutdown()
{
    const VkDevice Device = m_Context.GetDevice()->GetLogicalDevice();
    if (Pipeline != VK_NULL_HANDLE)
        vkDestroyPipeline(Device, Pipeline, nullptr);
    if (PipelineLayout != VK_NULL_HANDLE)
        vkDestroyPipelineLayout(Device, PipelineLayout, nullptr);

    Pipeline = VK_NULL_HANDLE;
    PipelineLayout = VK_NULL_HANDLE;
    DescriptorSetLayoutHandle = VK_NULL_HANDLE; // borrowed, not owned
}

void VulkanPipeline::Bind(VkCommandBuffer CommandBuffer)
{
    vkCmdBindPipeline(CommandBuffer, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline);
}
VkDescriptorSetLayout& VulkanPipeline::GetDescriptorSetLayout()
{
    return DescriptorSetLayoutHandle;
}
VkPipelineLayout& VulkanPipeline::GetPipelineLayout()
{
    return PipelineLayout;
}
} // namespace JuicyEngine
