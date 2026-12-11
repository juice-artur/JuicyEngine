#pragma once

#include <cstdint>

namespace JuicyEngine
{

struct ViewportSize
{
    uint32_t Width = 0;
    uint32_t Height = 0;
};

/**
 * Renderer-independent view of an offscreen render target that UI layers can
 * present. The texture id is an opaque backend handle.
 */
class Viewport
{
public:
    virtual ~Viewport() = default;

    virtual void Resize(uint32_t Width, uint32_t Height) = 0;
    virtual ViewportSize GetSize() const = 0;
    virtual uint64_t GetTextureID() const = 0;
    virtual int32_t PickObject(int32_t X, int32_t Y) = 0;
};

} // namespace JuicyEngine
