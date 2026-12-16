#pragma once

#include "Core/BuildConfig.h"
#include "Renderer/GpuDebug.h"

#include <cstdint>
#include <string>
#include <string_view>
#include <type_traits>
#include <vulkan/vulkan.h>

namespace JuicyEngine
{

class VulkanDebug final
{
public:
    void Init(VkDevice Device, bool DebugUtilsEnabled);

    template<typename Handle>
    void SetObjectName(VkObjectType Type, Handle Object, std::string_view Name) const
    {
#if JE_ENABLE_GPU_DEBUG_INFO
        SetObjectNameRaw(Type, ToUint64(Object), Name);
#else
        UNUSED(Type);
        UNUSED(Object);
        UNUSED(Name);
#endif
    }

    void BeginLabel(VkCommandBuffer Commands, std::string_view Name, DebugColor Color = {}) const;
    void EndLabel(VkCommandBuffer Commands) const;
    void InsertLabel(VkCommandBuffer Commands, std::string_view Name, DebugColor Color = {}) const;

    bool IsEnabled() const
    {
        return m_SetName != nullptr || m_BeginLabel != nullptr;
    }

private:
    template<typename Handle>
    static uint64_t ToUint64(Handle Object)
    {
        if constexpr (std::is_pointer_v<Handle>)
            return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(Object));
        else
            return static_cast<uint64_t>(Object);
    }

    void SetObjectNameRaw(VkObjectType Type, uint64_t Object, std::string_view Name) const;

    VkDevice m_Device = VK_NULL_HANDLE;

    PFN_vkSetDebugUtilsObjectNameEXT m_SetName = nullptr;
    PFN_vkCmdBeginDebugUtilsLabelEXT m_BeginLabel = nullptr;
    PFN_vkCmdEndDebugUtilsLabelEXT m_EndLabel = nullptr;
    PFN_vkCmdInsertDebugUtilsLabelEXT m_InsertLabel = nullptr;
};

} // namespace JuicyEngine
