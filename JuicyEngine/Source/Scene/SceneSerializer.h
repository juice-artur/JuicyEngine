#pragma once

#include "Scene/Scene.h"
#include <filesystem>
#include <memory>
#include <string>

namespace JuicyEngine
{
class SceneSerializer
{
public:
    static bool Save(const Scene& Source, const std::filesystem::path& Path, std::string& Error);
    static std::unique_ptr<Scene> Load(const std::filesystem::path& Path, std::string& Error);
};
}
