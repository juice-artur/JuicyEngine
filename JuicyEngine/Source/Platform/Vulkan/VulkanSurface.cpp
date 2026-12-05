#include "Core/PlatformDetection.h"

#ifdef JE_PLATFORM_WINDOWS
#define VK_USE_PLATFORM_WIN32_KHR
#endif

#include "VulkanSurface.h"
#include "Core/Assert.h"

#ifdef JE_PLATFORM_WINDOWS
#include <windows.h>
#include <vulkan/vulkan_win32.h>
#elif defined(JE_PLATFORM_LINUX)
#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#endif

namespace JuicyEngine
{
VulkanSurface::VulkanSurface(const VkInstance& Instance) : Instance(Instance) {}

void VulkanSurface::Init(void* Window)
{
    JE_CORE_ASSERT(Window, "Window handle is null!")

#ifdef JE_PLATFORM_WINDOWS
    HINSTANCE hInstance = GetModuleHandle(nullptr);

    VkWin32SurfaceCreateInfoKHR SurfaceCreateInfo {};
    SurfaceCreateInfo.sType = VK_STRUCTURE_TYPE_WIN32_SURFACE_CREATE_INFO_KHR;
    SurfaceCreateInfo.hinstance = hInstance;
    SurfaceCreateInfo.hwnd = static_cast<HWND>(Window);

    VkResult result = vkCreateWin32SurfaceKHR(Instance, &SurfaceCreateInfo, nullptr, &Surface);
    JE_CORE_ASSERT(result == VK_SUCCESS, "Failed to create Win32 Vulkan surface!")
#elif defined(JE_PLATFORM_LINUX)
    SDL_Window* SDLWindow = static_cast<SDL_Window*>(Window);
    bool Created = SDL_Vulkan_CreateSurface(SDLWindow, Instance, nullptr, &Surface);
    JE_CORE_ASSERT(Created, "Failed to create Vulkan surface: {0}", SDL_GetError())
#endif
}

void VulkanSurface::Shutdown()
{
    vkDestroySurfaceKHR(Instance, Surface, nullptr);
}

const VkSurfaceKHR& VulkanSurface::GetSurface()
{
    return Surface;
}
} // namespace JuicyEngine
