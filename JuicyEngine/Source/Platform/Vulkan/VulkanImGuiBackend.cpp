#include "VulkanImGuiBackend.h"

#include "jepch.h"

#include "Core/Window.h"
#include "Core/Assert.h"
#include "Platform/Vulkan/VulkanContext.h"

#include <SDL3/SDL.h>
#include <backends/imgui_impl_sdl3.h>
#include <backends/imgui_impl_vulkan.h>

namespace JuicyEngine
{

VulkanImGuiBackend::VulkanImGuiBackend(Window& Window, VulkanContext& Context)
    : m_Window(Window), m_Context(Context) {}

VulkanImGuiBackend::~VulkanImGuiBackend()
{
    Shutdown();
}

void VulkanImGuiBackend::Init()
{
    VkDescriptorPoolSize PoolSizes[] = {{VK_DESCRIPTOR_TYPE_SAMPLER, 1000},
                                        {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1000},
                                        {VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, 1000},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1000},
                                        {VK_DESCRIPTOR_TYPE_UNIFORM_TEXEL_BUFFER, 1000},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_TEXEL_BUFFER, 1000},
                                        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1000},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1000},
                                        {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1000},
                                        {VK_DESCRIPTOR_TYPE_STORAGE_BUFFER_DYNAMIC, 1000},
                                        {VK_DESCRIPTOR_TYPE_INPUT_ATTACHMENT, 1000}};

    VkDescriptorPoolCreateInfo PoolInfo = {};
    PoolInfo.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO;
    PoolInfo.flags = VK_DESCRIPTOR_POOL_CREATE_FREE_DESCRIPTOR_SET_BIT;
    PoolInfo.maxSets = 1000;
    PoolInfo.poolSizeCount = std::size(PoolSizes);
    PoolInfo.pPoolSizes = PoolSizes;

    const VkDevice Device = m_Context.GetDevice()->GetLogicalDevice();
    const VkResult CreateResult = vkCreateDescriptorPool(Device, &PoolInfo, nullptr, &m_DescriptorPool);
    JE_CORE_ASSERT(CreateResult == VK_SUCCESS, "Failed to create ImGui descriptor pool!")

    SDL_Window* Window = m_Window.GetSDLWindow();
    JE_CORE_ASSERT(Window, "No SDL window available for ImGui!")

    ImGui_ImplVulkan_InitInfo InitInfo = {};
    InitInfo.Instance = m_Context.GetInstance();
    InitInfo.PhysicalDevice = m_Context.GetDevice()->GetPhysicalDevice();
    InitInfo.Device = Device;
    InitInfo.QueueFamily = m_Context.GetDevice()->GetQueueFamilyIndices().GraphicsFamily.value();
    InitInfo.Queue = m_Context.GetDevice()->GetGraphicsQueue();
    InitInfo.PipelineCache = VK_NULL_HANDLE;
    InitInfo.DescriptorPool = m_DescriptorPool;
    InitInfo.MinImageCount = 2;
    InitInfo.ImageCount = m_Context.GetSwapchain().GetImageCount();
    InitInfo.Allocator = nullptr;
    InitInfo.PipelineInfoMain.RenderPass = m_Context.GetImGuiRenderPass();
    InitInfo.PipelineInfoMain.Subpass = 0;
    InitInfo.PipelineInfoMain.MSAASamples = VK_SAMPLE_COUNT_1_BIT;

    JE_CORE_ASSERT(InitInfo.PipelineInfoMain.RenderPass != VK_NULL_HANDLE, "ImGuiRenderPass is null!")

    ImGui_ImplSDL3_InitForVulkan(Window);
    m_Window.SetNativeEventCallback([](SDL_Event& Event) { ImGui_ImplSDL3_ProcessEvent(&Event); });
    ImGui_ImplVulkan_Init(&InitInfo);
}

void VulkanImGuiBackend::NewFrame()
{
    ImGui_ImplVulkan_NewFrame();
    ImGui_ImplSDL3_NewFrame();
}

void VulkanImGuiBackend::Shutdown()
{
    if (m_DescriptorPool == VK_NULL_HANDLE)
        return;

    m_Window.SetNativeEventCallback({});
    ImGui_ImplVulkan_Shutdown();
    vkDestroyDescriptorPool(m_Context.GetDevice()->GetLogicalDevice(), m_DescriptorPool, nullptr);
    m_DescriptorPool = VK_NULL_HANDLE;
    ImGui_ImplSDL3_Shutdown();
}

} // namespace JuicyEngine
