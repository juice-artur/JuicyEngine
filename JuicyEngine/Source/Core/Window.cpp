#include "jepch.h"

#include "Core/Window.h"

#if defined(JE_PLATFORM_WINDOWS)
#include "Platform/Windows/WindowsWindow.h"
#elif defined(JE_PLATFORM_LINUX)
#include "Platform/Linux/LinuxWindow.h"
#endif

namespace JuicyEngine
{
std::unique_ptr<Window> Window::Create(const WindowProps& props)
{
#if defined(JE_PLATFORM_WINDOWS)
    return std::make_unique<WindowsWindow>(props);
#elif defined(JE_PLATFORM_LINUX)
    return std::make_unique<LinuxWindow>(props);
#else
#error "Unsupported platform"
#endif
}
} // namespace JuicyEngine