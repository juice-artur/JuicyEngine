#pragma once

#include "Renderer/RenderResource.h"

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <glm/mat4x4.hpp>
#include <glm/vec4.hpp>

namespace JuicyEngine
{

class SpriteRenderer
{
public:
    using SpriteHandle = std::size_t;
    static constexpr SpriteHandle InvalidSprite = static_cast<SpriteHandle>(-1);

    virtual ~SpriteRenderer() = default;

    // Loads or cache-hits the texture and increments its reference count.
    virtual SpriteHandle ImportSprite(const std::filesystem::path& Path) = 0;
    virtual bool RemoveSprite(SpriteHandle Handle) = 0;
    virtual void ClearSprites() = 0;
    virtual bool IsSpriteValid(SpriteHandle Handle) const = 0;
    virtual std::size_t GetSpriteCount() const = 0;

    virtual void BeginFrame() = 0;
    virtual void DrawSprite(SpriteHandle Handle,
                            const glm::mat4& Model,
                            const glm::vec4& Color,
                            bool Billboard,
                            std::uint32_t ObjectID) = 0;

    // Editor/debug-only sprites: never affect ObjectID/picking, never occupy
    // gameplay texture slots, enabled explicitly per frame.
    virtual void SetDebugSpritesEnabled(bool Enabled) = 0;
    virtual void DrawDebugSprite(const std::filesystem::path& TexturePath,
                                 const glm::mat4& Model,
                                 const glm::vec4& Color,
                                 bool Billboard = true) = 0;
};

} // namespace JuicyEngine
