#include "jepch.h"
#include "LinuxInput.h"

#include "Core/Application.h"
#include "SDL3/SDL_keyboard.h"
#include "SDL3/SDL_mouse.h"

namespace JuicyEngine
{

Input* Input::s_Instance = new LinuxInput();

bool LinuxInput::IsKeyPressedImpl(int keycode)
{
    const bool* state = SDL_GetKeyboardState(NULL);
    return state[keycode] != 0;
}

bool LinuxInput::IsMouseButtonPressedImpl(int button)
{
    Uint32 buttons = SDL_GetMouseState(nullptr, nullptr);
    return (buttons & SDL_BUTTON_MASK(button)) != 0;
}

std::pair<float, float> LinuxInput::GetMousePositionImpl()
{
    float x, y;
    SDL_GetMouseState(&x, &y);
    return {x, y};
}

float LinuxInput::GetMouseXImpl()
{
    auto [x, y] = GetMousePositionImpl();
    return x;
}

float LinuxInput::GetMouseYImpl()
{
    auto [x, y] = GetMousePositionImpl();
    return y;
}

} // namespace JuicyEngine
