#pragma once

#include <functional>

#include "Events/Event.h"

struct SDL_Window;
union SDL_Event;

namespace JuicyEngine
{
struct WindowProps
{
    std::string Title;
    uint32_t Width;
    uint32_t Height;

    WindowProps(const std::string& title = "JuicyEngine", uint32_t width = 1280, uint32_t height = 720)
        : Title(title), Width(width), Height(height)
    {
    }
};

// Interface representing a desktop system based Window
class Window
{
public:
    using EventCallbackFn = std::function<void(Event&)>;
    using NativeEventCallbackFn = std::function<void(SDL_Event&)>;

    virtual ~Window() {}

    virtual void OnUpdate(float DeltaTime) = 0;
    virtual uint32_t GetWidth() const = 0;
    virtual uint32_t GetHeight() const = 0;
    // Window attributes
    virtual void SetEventCallback(const EventCallbackFn& callback) = 0;
    // Optional hook for platform-native events, used by UI backends.
    virtual void SetNativeEventCallback(const NativeEventCallbackFn&) {}
    virtual void SetVSync(bool enabled) = 0;
    virtual bool IsVSync() const = 0;
    virtual void* GetNativeWindow() const = 0;
    virtual SDL_Window* GetSDLWindow() const
    {
        return nullptr;
    }
    static std::unique_ptr<Window> Create(const WindowProps& props = WindowProps());
};
} // namespace JuicyEngine