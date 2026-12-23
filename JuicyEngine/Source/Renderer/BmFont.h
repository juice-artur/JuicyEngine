#pragma once

#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>

namespace JuicyEngine
{
struct BmGlyph
{
    float X = 0.0f;
    float Y = 0.0f;
    float Width = 0.0f;
    float Height = 0.0f;
    float XOffset = 0.0f;
    float YOffset = 0.0f;
    float XAdvance = 0.0f;
};

class BmFont
{
public:
    explicit BmFont(const std::filesystem::path& fntPath);

    const BmGlyph* FindGlyph(char32_t codepoint) const;
    float GetKerning(char32_t first, char32_t second) const;

    float GetLineHeight() const { return m_LineHeight; }
    float GetBase() const { return m_Base; }
    float GetScaleW() const { return m_ScaleW; }
    float GetScaleH() const { return m_ScaleH; }

    const std::filesystem::path& GetFntPath() const { return m_FntPath; }
    const std::filesystem::path& GetPagePath() const { return m_PagePath; }

private:
    static std::unordered_map<std::string, std::string> ParseAttributes(std::string_view line);
    static uint64_t MakeKerningKey(char32_t first, char32_t second);

    void Parse(const std::filesystem::path& fntPath);

private:
    std::filesystem::path m_FntPath;
    std::filesystem::path m_PagePath;

    float m_LineHeight = 0.0f;
    float m_Base = 0.0f;
    float m_ScaleW = 1.0f;
    float m_ScaleH = 1.0f;

    std::unordered_map<char32_t, BmGlyph> m_Glyphs;
    std::unordered_map<uint64_t, float> m_Kernings;
};
}