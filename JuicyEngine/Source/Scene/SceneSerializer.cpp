#include "Scene/SceneSerializer.h"
#include <nlohmann/json.hpp>
#include <fstream>
#include <cmath>
#include <regex>
#include <unordered_set>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace JuicyEngine
{
namespace
{
using Json = nlohmann::json;
void Require(bool Condition, const char* Message)
{
    if (!Condition) throw std::runtime_error(Message);
}
bool ValidUUID(const std::string& Value)
{
    static const std::regex Pattern(
        "[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}");
    return std::regex_match(Value, Pattern);
}
}

bool SceneSerializer::Save(const Scene& Source, const std::filesystem::path& Path, std::string& Error)
{
    Error.clear();
    auto Temporary = Path;
    Temporary += ".tmp";
    try
    {
        Json Root = {{"version", 1}, {"entities", Json::array()}};
        std::unordered_set<std::string> IDs;
        const auto Base = std::filesystem::absolute(Path).parent_path();
        for (auto Entity : Source.GetEntities())
        {
            const auto& UUID = Source.GetID(Entity).UUID;
            Require(ValidUUID(UUID) && IDs.insert(UUID).second, "Invalid or duplicate UUID");
            Json Matrix = Json::array();
            const auto& Transform = Source.GetTransform(Entity).Matrix;
            for (int Column = 0; Column < 4; ++Column)
                for (int Row = 0; Row < 4; ++Row)
                {
                    Require(std::isfinite(Transform[Column][Row]), "Non-finite transform");
                    Matrix.push_back(Transform[Column][Row]);
                }
            Json Item = {{"uuid", UUID}, {"name", Source.GetTag(Entity).Name}, {"transform", Matrix}};
            if (auto* Mesh = Source.TryGetMeshRenderer(Entity))
            {
                auto Asset = std::filesystem::absolute(Mesh->MeshAssetPath).lexically_normal();
                auto Relative = Asset.lexically_relative(Base);
                Item["mesh"] = {{"asset", (Relative.empty() ? Asset : Relative).generic_string()}};
            }

            if (const auto* Sprite = Source.TryGetComponent<SpriteRendererComponent>(Entity))
            {
                Json Color = Json::array();
                for (int C = 0; C < 4; ++C)
                {
                    Require(std::isfinite(Sprite->Color[C]), "Non-finite sprite color");
                    Color.push_back(Sprite->Color[C]);
                }
                Item["sprite"] = {{"color", Color},
                                  {"billboard", Sprite->Billboard}};
                if (!Sprite->TextureAssetPath.empty())
                {
                    auto Asset = std::filesystem::absolute(Sprite->TextureAssetPath).lexically_normal();
                    auto Relative = Asset.lexically_relative(Base);
                    Item["sprite"]["texture"] =
                        {{"asset", (Relative.empty() ? Asset : Relative).generic_string()}};
                }
            }

            if (const auto* Light = Source.TryGetComponent<PointLightComponent>(Entity))
            {
                Json Color = Json::array();
                for (int C = 0; C < 3; ++C)
                {
                    Require(std::isfinite(Light->Color[C]), "Non-finite point light color");
                    Color.push_back(Light->Color[C]);
                }
                Require(std::isfinite(Light->Intensity) && std::isfinite(Light->Radius),
                        "Non-finite point light parameters");
                Item["pointLight"] = {{"color", Color},
                                      {"intensity", Light->Intensity},
                                      {"radius", Light->Radius}};
            }

            if (const auto* script = Source.TryGetComponent<ScriptComponent>(Entity))
                Item["script"] = {{"type", script->TypeID}};

            Root["entities"].push_back(std::move(Item));
        }
        {
            std::ofstream Output(Temporary, std::ios::binary | std::ios::trunc);
            Output.exceptions(std::ios::failbit | std::ios::badbit);
            Output << Root.dump(2) << '\n';
            Output.close();
        }
#ifdef _WIN32
        if (!MoveFileExW(Temporary.c_str(), Path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category(), "Cannot replace scene file");
#else
        std::filesystem::rename(Temporary, Path);
#endif
        return true;
    }
    catch (const std::exception& Exception)
    {
        Error = Exception.what();
        std::error_code Ignored;
        std::filesystem::remove(Temporary, Ignored);
        return false;
    }
}

std::unique_ptr<Scene> SceneSerializer::Load(const std::filesystem::path& Path, std::string& Error)
{
    Error.clear();
    try
    {
        std::ifstream Input(Path, std::ios::binary);
        Require(Input.is_open(), "Cannot open scene file");
        const auto Root = Json::parse(Input);
        Require(Root.is_object() && Root.at("version").is_number_integer() &&
                Root.at("version") == 1, "Unsupported scene format version");
        Require(Root.at("entities").is_array(), "entities must be an array");
        auto Result = std::make_unique<Scene>();
        std::unordered_set<std::string> IDs;
        const auto Base = std::filesystem::absolute(Path).parent_path();
        for (const auto& Item : Root.at("entities"))
        {
            const auto UUID = Item.at("uuid").get<std::string>();
            Require(ValidUUID(UUID) && IDs.insert(UUID).second, "Invalid or duplicate UUID");
            const auto Name = Item.at("name").get<std::string>();
            const auto& Matrix = Item.at("transform");
            Require(Matrix.is_array() && Matrix.size() == 16, "transform must contain 16 column-major numbers");
            glm::mat4 Transform(1.0f);
            for (int Index = 0; Index < 16; ++Index)
            {
                Require(Matrix[Index].is_number(), "Invalid transform element");
                float Value = Matrix[Index].get<float>();
                Require(std::isfinite(Value), "Non-finite transform");
                Transform[Index / 4][Index % 4] = Value;
            }
            auto Entity = Result->CreateEntity(Name);
            Result->GetID(Entity).UUID = UUID;
            Result->GetTransform(Entity).Matrix = Transform;
            if (Item.contains("mesh"))
            {
                auto Asset = std::filesystem::path(Item.at("mesh").at("asset").get<std::string>());
                Require(!Asset.empty(), "Empty mesh asset path");
                if (Asset.is_relative()) Asset = Base / Asset;
                Result->AddComponent<MeshRendererComponent>(Entity, Asset.lexically_normal());
            }

            if (Item.contains("sprite"))
            {
                const auto& SpriteJson = Item.at("sprite");
                Require(SpriteJson.is_object(), "sprite must be an object");
                SpriteRendererComponent Sprite {};
                if (SpriteJson.contains("color"))
                {
                    const auto& ColorJson = SpriteJson.at("color");
                    Require(ColorJson.is_array() && ColorJson.size() == 4,
                            "sprite.color must contain 4 numbers");
                    for (int C = 0; C < 4; ++C)
                    {
                        Require(ColorJson[C].is_number(), "Invalid sprite.color element");
                        const float Value = ColorJson[C].get<float>();
                        Require(std::isfinite(Value), "Non-finite sprite color");
                        Sprite.Color[C] = Value;
                    }
                }
                if (SpriteJson.contains("billboard"))
                {
                    Require(SpriteJson.at("billboard").is_boolean(), "sprite.billboard must be a boolean");
                    Sprite.Billboard = SpriteJson.at("billboard").get<bool>();
                }
                if (SpriteJson.contains("texture"))
                {
                    auto Asset = std::filesystem::path(SpriteJson.at("texture").at("asset").get<std::string>());
                    Require(!Asset.empty(), "Empty sprite texture asset path");
                    if (Asset.is_relative()) Asset = Base / Asset;
                    Sprite.TextureAssetPath = Asset.lexically_normal();
                }
                Result->AddComponent<SpriteRendererComponent>(Entity, std::move(Sprite));
            }

            if (Item.contains("pointLight"))
            {
                const auto& LightJson = Item.at("pointLight");
                Require(LightJson.is_object(), "pointLight must be an object");
                PointLightComponent Light {};
                if (LightJson.contains("color"))
                {
                    const auto& ColorJson = LightJson.at("color");
                    Require(ColorJson.is_array() && ColorJson.size() == 3,
                            "pointLight.color must contain 3 numbers");
                    for (int C = 0; C < 3; ++C)
                    {
                        Require(ColorJson[C].is_number(), "Invalid pointLight.color element");
                        const float Value = ColorJson[C].get<float>();
                        Require(std::isfinite(Value), "Non-finite point light color");
                        Light.Color[C] = Value;
                    }
                }
                if (LightJson.contains("intensity"))
                {
                    Require(LightJson.at("intensity").is_number(), "pointLight.intensity must be a number");
                    Light.Intensity = LightJson.at("intensity").get<float>();
                    Require(std::isfinite(Light.Intensity), "Non-finite point light intensity");
                }
                if (LightJson.contains("radius"))
                {
                    Require(LightJson.at("radius").is_number(), "pointLight.radius must be a number");
                    Light.Radius = LightJson.at("radius").get<float>();
                    Require(std::isfinite(Light.Radius), "Non-finite point light radius");
                }
                Result->AddComponent<PointLightComponent>(Entity, std::move(Light));
            }

            if (Item.contains("script"))
            {
               auto type = Item.at("script").at("type").get<std::string>();
               Require(!type.empty(), "Empty script type");
               Result->AddComponent<ScriptComponent>(
                   Entity, ScriptComponent{std::move(type)});
            }
        }
        return Result;
    }
    catch (const std::exception& Exception)
    {
        Error = Exception.what();
        return nullptr;
    }
}
}
