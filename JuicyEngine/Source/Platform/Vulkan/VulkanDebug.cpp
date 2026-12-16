#include "VulkanDebug.h"

namespace JuicyEngine
{

void VulkanDebug::Init(VkDevice Device, bool DebugUtilsEnabled)
{
    m_Device = Device;
    m_SetName = nullptr;
    m_BeginLabel = nullptr;
    m_EndLabel = nullptr;
    m_InsertLabel = nullptr;

#if JE_ENABLE_GPU_DEBUG_INFO
    if (!DebugUtilsEnabled || Device == VK_NULL_HANDLE)
        return;

    m_SetName = reinterpret_cast<PFN_vkSetDebugUtilsObjectNameEXT>(
        vkGetDeviceProcAddr(Device, "vkSetDebugUtilsObjectNameEXT"));

    m_BeginLabel = reinterpret_cast<PFN_vkCmdBeginDebugUtilsLabelEXT>(
        vkGetDeviceProcAddr(Device, "vkCmdBeginDebugUtilsLabelEXT"));

    m_EndLabel = reinterpret_cast<PFN_vkCmdEndDebugUtilsLabelEXT>(
        vkGetDeviceProcAddr(Device, "vkCmdEndDebugUtilsLabelEXT"));

    m_InsertLabel = reinterpret_cast<PFN_vkCmdInsertDebugUtilsLabelEXT>(
        vkGetDeviceProcAddr(Device, "vkCmdInsertDebugUtilsLabelEXT"));
#else
    UNUSED(DebugUtilsEnabled);
#endif
}

void VulkanDebug::SetObjectNameRaw(VkObjectType Type, uint64_t Object, std::string_view Name) const
{
#if JE_ENABLE_GPU_DEBUG_INFO
    if (!m_SetName || Object == 0 || Name.empty() || m_Device == VK_NULL_HANDLE)
        return;

    const std::string OwnedName(Name);

    VkDebugUtilsObjectNameInfoEXT Info {};
    Info.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT;
    Info.objectType = Type;
    Info.objectHandle = Object;
    Info.pObjectName = OwnedName.c_str();

    m_SetName(m_Device, &Info);
#else
    UNUSED(Type);
    UNUSED(Object);
    UNUSED(Name);
#endif
}

void VulkanDebug::BeginLabel(VkCommandBuffer Commands, std::string_view Name, DebugColor Color) const
{
#if JE_ENABLE_GPU_DEBUG_INFO
    // Require both so begin/end remain balanced.
    if (!m_BeginLabel || !m_EndLabel || Commands == VK_NULL_HANDLE)
        return;

    const std::string OwnedName(Name);

    VkDebugUtilsLabelEXT Label {};
    Label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
    Label.pLabelName = OwnedName.c_str();
    Label.color[0] = Color.R;
    Label.color[1] = Color.G;
    Label.color[2] = Color.B;
    Label.color[3] = Color.A;

    m_BeginLabel(Commands, &Label);
#else
    UNUSED(Commands);
    UNUSED(Name);
    UNUSED(Color);
#endif
}

void VulkanDebug::EndLabel(VkCommandBuffer Commands) const
{
#if JE_ENABLE_GPU_DEBUG_INFO
    if (m_BeginLabel && m_EndLabel && Commands != VK_NULL_HANDLE)
        m_EndLabel(Commands);
#else
    UNUSED(Commands);
#endif
}

void VulkanDebug::InsertLabel(VkCommandBuffer Commands, std::string_view Name, DebugColor Color) const
{
#if JE_ENABLE_GPU_DEBUG_INFO
    if (!m_InsertLabel || Commands == VK_NULL_HANDLE)
        return;

    const std::string OwnedName(Name);

    VkDebugUtilsLabelEXT Label {};
    Label.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT;
    Label.pLabelName = OwnedName.c_str();
    Label.color[0] = Color.R;
    Label.color[1] = Color.G;
    Label.color[2] = Color.B;
    Label.color[3] = Color.A;

    m_InsertLabel(Commands, &Label);
#else
    UNUSED(Commands);
    UNUSED(Name);
    UNUSED(Color);
#endif
}

} // namespace JuicyEngine
