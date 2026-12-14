#pragma once

#include <cstddef>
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

    // Append the mesh to the active scene.
    virtual bool LoadFromFile(const std::filesystem::path& Path) = 0;
    virtual void ClearMeshes() = 0;
    virtual std::size_t GetMeshCount() const = 0;
    virtual std::string GetMeshName(std::size_t Index) const = 0;
};

} // namespace JuicyEngine
