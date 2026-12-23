#include "jepch.h"
#include "Renderer/BmFont.h"

#include <fstream>

namespace JuicyEngine
{
namespace
{
    std::string ToOwnedString(std::string_view value)
    {
        return std::string(value);
    }

    float ReadFloat(const std::unordered_map<std::string, std::string>& attributes, const char* key, float fallback = 0.0f)
    {
        const auto it = attributes.find(key);
        return it != attributes.end() ? std::stof(it->second) : fallback;
    }

    uint32_t ReadUInt(const std::unordered_map<std::string, std::string>& attributes, const char* key, uint32_t fallback = 0)
    {
        const auto it = attributes.find(key);
        return it != attributes.end() ? static_cast<uint32_t>(std::stoul(it->second)) : fallback;
    }

}
BmFont::BmFont(const std::filesystem::path& fntPath)
{
    Parse(fntPath);
}

std::unordered_map<std::string, std::string> BmFont::ParseAttributes(std::string_view line)
{
    std::unordered_map<std::string, std::string> result;
    std::size_t pos = 0;

    while ((pos = line.find('=', pos)) != std::string_view::npos)
    {
        std::size_t keyBegin = line.find_last_of(" \t<", pos == 0 ? 0 : pos - 1);
        keyBegin = (keyBegin == std::string_view::npos) ? 0 : keyBegin + 1;

        const std::string key = ToOwnedString(line.substr(keyBegin, pos - keyBegin));

        const std::size_t quote1 = line.find('"', pos);
        if (quote1 == std::string_view::npos)
            break;

        const std::size_t quote2 = line.find('"', quote1 + 1);
        if (quote2 == std::string_view::npos)
            break;

        result[key] = ToOwnedString(line.substr(quote1 + 1, quote2 - quote1 - 1));
        pos = quote2 + 1;
    }

    return result;
}

uint64_t BmFont::MakeKerningKey(char32_t first, char32_t second)
{
    return (static_cast<uint64_t>(static_cast<uint32_t>(first)) << 32) |
           static_cast<uint64_t>(static_cast<uint32_t>(second));
}
void BmFont::Parse(const std::filesystem::path& fntPath)
{
    m_FntPath = fntPath;

    std::ifstream file(fntPath);
    JE_CORE_ASSERT(file.is_open(), "Failed to open BMFont file: {0}", fntPath.string());

    std::string line;
    while (std::getline(file, line))
    {
        std::string_view lineView = line;
        while (!lineView.empty() && (lineView.front() == ' ' || lineView.front() == '\t' || lineView.front() == '\r'))
            lineView.remove_prefix(1);

        if (lineView.rfind("<common ", 0) == 0)
        {
            const auto attributes = ParseAttributes(lineView);
            m_LineHeight = ReadFloat(attributes, "lineHeight", m_LineHeight);
            m_Base = ReadFloat(attributes, "base", m_Base);
            m_ScaleW = ReadFloat(attributes, "scaleW", m_ScaleW);
            m_ScaleH = ReadFloat(attributes, "scaleH", m_ScaleH);

            const uint32_t pages = ReadUInt(attributes, "pages", 1);
            JE_CORE_ASSERT(pages == 1, "BMFont '{0}' uses {1} pages, but only 1 page is supported", fntPath.string(), pages);
        }
        else if (lineView.rfind("<page ", 0) == 0)
        {
            const auto attributes = ParseAttributes(lineView);
            const auto fileIt = attributes.find("file");
            JE_CORE_ASSERT(fileIt != attributes.end(), "BMFont page entry has no 'file': {0}", fntPath.string());
            m_PagePath = fntPath.parent_path() / fileIt->second;
        }
        else if (lineView.rfind("<char ", 0) == 0)
        {
            const auto attributes = ParseAttributes(lineView);
            const char32_t id = static_cast<char32_t>(ReadUInt(attributes, "id"));

            BmGlyph glyph;
            glyph.X = ReadFloat(attributes, "x");
            glyph.Y = ReadFloat(attributes, "y");
            glyph.Width = ReadFloat(attributes, "width");
            glyph.Height = ReadFloat(attributes, "height");
            glyph.XOffset = ReadFloat(attributes, "xoffset");
            glyph.YOffset = ReadFloat(attributes, "yoffset");
            glyph.XAdvance = ReadFloat(attributes, "xadvance");
            m_Glyphs[id] = glyph;
        }
        else if (lineView.rfind("<kerning ", 0) == 0)
        {
            const auto attributes = ParseAttributes(lineView);
            const char32_t first = static_cast<char32_t>(ReadUInt(attributes, "first"));
            const char32_t second = static_cast<char32_t>(ReadUInt(attributes, "second"));
            const float amount = ReadFloat(attributes, "amount");
            m_Kernings[MakeKerningKey(first, second)] = amount;
        }
    }

    JE_CORE_ASSERT(!m_Glyphs.empty(), "BMFont has no glyphs: {0}", fntPath.string());
    JE_CORE_ASSERT(m_ScaleW > 0.0f && m_ScaleH > 0.0f, "BMFont has invalid atlas size: {0}", fntPath.string());
    JE_CORE_ASSERT(!m_PagePath.empty(), "BMFont has no page texture: {0}", fntPath.string());
}

const BmGlyph* BmFont::FindGlyph(char32_t codepoint) const
{
    const auto it = m_Glyphs.find(codepoint);
    return it != m_Glyphs.end() ? &it->second : nullptr;
}

float BmFont::GetKerning(char32_t first, char32_t second) const
{
    const auto it = m_Kernings.find(MakeKerningKey(first, second));
    return it != m_Kernings.end() ? it->second : 0.0f;
}
}