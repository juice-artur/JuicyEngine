#pragma once

#include <filesystem>

namespace JuicyEngine
{

/**
 * Renderer-independent entry point for loading a mesh into the active scene.
 */
class MeshLibrary
{
public:
    virtual ~MeshLibrary() = default;

    virtual bool LoadFromFile(const std::filesystem::path& Path) = 0;
};

} // namespace JuicyEngine
