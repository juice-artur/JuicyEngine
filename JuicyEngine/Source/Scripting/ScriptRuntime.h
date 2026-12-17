#pragma once

#include <filesystem>
#include <memory>
#include <string>

namespace JuicyEngine
{
class Scene;
struct ScriptInfo
{
    std::string ID;
    std::string DisplayName;
};

class ScriptRuntime
{
public:
    ScriptRuntime();
    ~ScriptRuntime();

    bool Reload(Scene& scene, const std::filesystem::path& modulePath,
                std::string& error);
    void Update(Scene& scene, float deltaTime);
    void Stop() noexcept;
    const std::vector<ScriptInfo>& GetTypes() const noexcept;


private:
    struct Generation;
    std::unique_ptr<Generation> m_Current;
};
}