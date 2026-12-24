#include "Scripting/ScriptRuntime.h"

#include "Scene/Scene.h"
#include "Scripting/ScriptAPI.h"

#include <glm/gtc/matrix_transform.hpp>

#include <bit>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <dlfcn.h>
#endif
#include <chrono>
#include <glm/gtc/type_ptr.hpp>
#include <cstring>

namespace JuicyEngine
{
namespace
{
    using namespace Scripting;

#if defined(_WIN32)
std::string LastLibraryError()
{
    const auto code = GetLastError();
    return std::system_category().message(static_cast<int>(code));
}
#endif

class ScriptLibrary
{
public:
    ScriptLibrary() = default;
    ScriptLibrary(const ScriptLibrary&) = delete;
    ScriptLibrary& operator=(const ScriptLibrary&) = delete;

    ~ScriptLibrary()
    {
        if (m_Handle)
        {
#if defined(_WIN32)
            FreeLibrary(m_Handle);
#else
            dlclose(m_Handle);
#endif
        }
    }

    bool Open(const std::filesystem::path& path, std::string& error)
    {
#if defined(_WIN32)
        m_Handle = LoadLibraryExW(
            path.c_str(), nullptr,
            LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_DEFAULT_DIRS);
        if (!m_Handle)
            error = LastLibraryError();
#else
        m_Handle = dlopen(path.c_str(), RTLD_NOW | RTLD_LOCAL);
        if (!m_Handle)
        {
            const char* message = dlerror();
            error = message ? message : "dlopen failed";
        }
#endif
        return m_Handle != nullptr;
    }

    GetScriptModule FindEntry(std::string& error) const
    {
#if defined(_WIN32)
        const auto symbol = GetProcAddress(m_Handle, "JE_GetScriptModule");
        if (!symbol)
        {
            error = LastLibraryError();
            return nullptr;
        }
        return std::bit_cast<GetScriptModule>(symbol);
#else
        dlerror();
        void* symbol = dlsym(m_Handle, "JE_GetScriptModule");
        if (const char* message = dlerror())
        {
            error = message;
            return nullptr;
        }
        if (!symbol)
        {
            error = "JE_GetScriptModule has a null address";
            return nullptr;
        }
        return reinterpret_cast<GetScriptModule>(symbol);
#endif
    }

private:
#if defined(_WIN32)
    HMODULE m_Handle = nullptr;
#else
    void* m_Handle = nullptr;
#endif
};

void RotateLocalY(void* context, EntityHandle handle, float radians) noexcept
{
    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    if (auto* transform = scene.TryGetComponent<TransformComponent>(entity))
    {
        transform->Matrix = glm::rotate(
            transform->Matrix, radians, glm::vec3{0.0f, 1.0f, 0.0f});
    }
}

}

struct StagedScriptModule
{
    std::filesystem::path Directory;
    std::filesystem::path File;

    ~StagedScriptModule()
    {
        std::error_code ignored;
        if (!File.empty())
            std::filesystem::remove(File, ignored);
        if (!Directory.empty())
            std::filesystem::remove(Directory, ignored);
    }

    bool CopyFrom(const std::filesystem::path& source, std::string& error)
    {
        std::error_code ec;
        const auto temp = std::filesystem::temp_directory_path(ec);
        if (ec)
        {
            error = ec.message();
            return false;
        }

        const auto stamp = std::chrono::steady_clock::now()
                               .time_since_epoch().count();
        for (int attempt = 0; attempt < 32; ++attempt)
        {
            const auto directory = temp / (
                "JuicyScripts-" + std::to_string(stamp) + "-" +
                std::to_string(attempt));

            if (std::filesystem::create_directory(directory, ec))
            {
                Directory = directory;
                File = Directory / source.filename();
                if (std::filesystem::copy_file(source, File, ec))
                    return true;

                error = "Could not copy script module: " + ec.message();
                return false;
            }

            if (ec)
            {
                error = "Could not create script module directory: " + ec.message();
                return false;
            }
        }

        error = "Could not reserve a directory for the script module";
        return false;
    }
};

struct ScriptRuntime::Generation
{
    using Instance = std::unique_ptr<void, decltype(ScriptType::Destroy)>;

    struct Binding
    {
        entt::entity Entity;
        const ScriptType* Type;
        Instance Object;
    };

    StagedScriptModule Staged;
    ScriptLibrary Library;
    std::vector<ScriptInfo> Types;
    std::vector<Binding> Bindings;
};

ScriptRuntime::ScriptRuntime() = default;
ScriptRuntime::~ScriptRuntime() = default;

bool ScriptRuntime::Reload(Scene& scene, const std::filesystem::path& modulePath,
                           std::string& error)
{
    error.clear();
    if (!modulePath.is_absolute())
    {
        error = "Script module path must be absolute";
        return false;
    }

    auto candidate = std::make_unique<Generation>();
    if (!candidate->Staged.CopyFrom(modulePath, error) ||
        !candidate->Library.Open(candidate->Staged.File, error))
    {
        return false;
    }

    const auto entry = candidate->Library.FindEntry(error);
    if (!entry)
        return false;

    const auto* module = entry(ABIVersion);
    if (!module || (module->Count != 0 && !module->Types))
    {
        error = "Invalid script module or incompatible ABI";
        return false;
    }

    std::unordered_map<std::string_view, const ScriptType*> types;
    for (std::uint32_t index = 0; index < module->Count; ++index)
    {
        const auto& type = module->Types[index];
        if (!type.ID || !*type.ID || !type.DisplayName ||
            !type.Create || !type.Destroy || !type.Update ||
            !types.emplace(type.ID, &type).second)
        {
            error = "Invalid or duplicate script type";
            return false;
        }
        candidate->Types.push_back({type.ID, type.DisplayName});
    }

    for (const auto entity : scene.GetEntities())
    {
        const auto* component = scene.TryGetComponent<ScriptComponent>(entity);
        if (!component)
            continue;

        const auto type = types.find(component->TypeID);
        if (type == types.end())
        {
            error = "Missing script type: " + component->TypeID;
            return false;
        }

        const auto* descriptor = type->second;
        Generation::Instance instance{descriptor->Create(), descriptor->Destroy};
        if (!instance)
        {
            error = "Could not create script: " + component->TypeID;
            return false;
        }

        candidate->Bindings.push_back({entity, descriptor, std::move(instance)});

    }

    m_Current = std::move(candidate);
    return true;
}

const std::vector<ScriptInfo>& ScriptRuntime::GetTypes() const noexcept
{
    static const std::vector<ScriptInfo> empty;
    return m_Current ? m_Current->Types : empty;
}

static bool HostHasComponent(void* context, EntityHandle handle,
                             ScriptComponentKind kind) noexcept
{
    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    switch (kind)
    {
    case ScriptComponentKind::Transform:
        return scene.HasComponent<TransformComponent>(entity);
    case ScriptComponentKind::Tag:
        return scene.HasComponent<TagComponent>(entity);
    case ScriptComponentKind::Sprite:
        return scene.HasComponent<SpriteRendererComponent>(entity);
    }
    return false;
}

static bool HostGetTransform(void* context, EntityHandle handle,
                             Transform* out) noexcept
{
    if (!out)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    const auto* transform = scene.TryGetComponent<TransformComponent>(entity);
    if (!transform)
        return false;

    std::memcpy(out->Matrix, glm::value_ptr(transform->Matrix), sizeof(out->Matrix));
    return true;
}

static bool HostSetTransform(void* context, EntityHandle handle,
                             const Transform* value) noexcept
{
    if (!value)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    auto* transform = scene.TryGetComponent<TransformComponent>(entity);
    if (!transform)
        return false;

    std::memcpy(glm::value_ptr(transform->Matrix), value->Matrix,
                sizeof(value->Matrix));
    return true;
}

static bool HostGetTag(void* context, EntityHandle handle,
                       char* out, std::uint32_t outSize) noexcept
{
    if (!out || outSize == 0)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    const auto* tag = scene.TryGetComponent<TagComponent>(entity);
    if (!tag)
        return false;
    std::snprintf(out, outSize, "%s", tag->Name.c_str());
    out[outSize - 1] = '\0';
    return true;
}

static bool HostSetTag(void* context, EntityHandle handle,
                       const char* value) noexcept
{
    if (!value)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    auto* tag = scene.TryGetComponent<TagComponent>(entity);
    if (!tag)
        return false;

    tag->Name = value;
    return true;
}

static bool HostGetSprite(void* context, EntityHandle handle,
                          Sprite* out) noexcept
{
    if (!out)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    const auto* sprite = scene.TryGetComponent<SpriteRendererComponent>(entity);
    if (!sprite)
        return false;

    for (int C = 0; C < 4; ++C)
        out->Color[C] = sprite->Color[C];
    out->Billboard = sprite->Billboard ? 1u : 0u;
    return true;
}

static bool HostSetSprite(void* context, EntityHandle handle,
                          const Sprite* value) noexcept
{
    if (!value)
        return false;

    auto& scene = *static_cast<Scene*>(context);
    const auto entity = static_cast<entt::entity>(handle);
    auto* sprite = scene.TryGetComponent<SpriteRendererComponent>(entity);
    if (!sprite)
        return false;

    for (int C = 0; C < 4; ++C)
        sprite->Color[C] = value->Color[C];
    sprite->Billboard = value->Billboard != 0u;
    return true;
}

void ScriptRuntime::Update(Scene& scene, float deltaTime)
{
    if (!m_Current)
        return;

    const HostAPI host {
         &scene,
        RotateLocalY,
        HostHasComponent,
        HostGetTransform,
        HostSetTransform,
        HostGetTag,
        HostSetTag,
        HostGetSprite,
        HostSetSprite
    };

    for (const auto& binding : m_Current->Bindings)
    {
        const auto* component = scene.TryGetComponent<ScriptComponent>(binding.Entity);
        if (component && component->TypeID == binding.Type->ID)
        {
            binding.Type->Update(binding.Object.get(), &host,
                                 entt::to_integral(binding.Entity), deltaTime);
        }
    }
}

void ScriptRuntime::Stop() noexcept
{
    m_Current.reset();
}
}