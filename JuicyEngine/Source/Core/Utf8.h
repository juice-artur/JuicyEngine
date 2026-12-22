#pragma once

#include <string_view>
#include <cstdint>

namespace JuicyEngine::Utf8
{
struct DecodeResult { char32_t Codepoint = U'\uFFFD'; std::size_t Size = 0; bool Ok = false; };

inline DecodeResult DecodeOne(std::string_view s)
{
    if (s.empty())
    {
        return DecodeResult{};
    }

    const auto* p = reinterpret_cast<const unsigned char*>(s.data());
    const unsigned char c = p[0];

    // ASCII
    if (c <= 0x7F)
        return {static_cast<char32_t>(c), 1, true};

    std::uint32_t cp  = 0;
    std::size_t   len = 0;
    std::uint32_t min = 0;

    if ((c & 0xE0) == 0xC0)      
    { 
        len = 2; 
        min = 0x80;    
        cp = c & 0x1F; 
    }
    else if((c & 0xF0) == 0xE0) 
    { 
        len = 3; 
        min = 0x800;   
        cp = c & 0x0F; 
    }
    else if ((c & 0xF8) == 0xF0) 
    { 
        len = 4; 
        min = 0x10000; 
        cp = c & 0x07; 
    }
    else
    {
        return {U'\uFFFD', 1, false};
    }

    if (s.size() < len)
    {
        return {U'\uFFFD', 1, false};
    }
    for (std::size_t i = 1; i < len; ++i)
    {
        const unsigned char cc = p[i];
        if ((cc & 0xC0) != 0x80)
        {
            return {U'\uFFFD', 1, false};
        }
        cp = (cp << 6) | (cc & 0x3F);
    }

    if (cp < min)                     
    {
        return {U'\uFFFD', static_cast<std::uint8_t>(len), false}; // overlong
    }
    if (cp > 0x10FFFF)  
    {
         return {U'\uFFFD', static_cast<std::uint8_t>(len), false};
    }             
        
    if (cp >= 0xD800 && cp <= 0xDFFF) 
    {
        return {U'\uFFFD', static_cast<std::uint8_t>(len), false}; // surrogate
    }

    return {static_cast<char32_t>(cp), static_cast<std::uint8_t>(len), true};
}

inline bool IsValid(std::string_view str)
{
    while (!str.empty())
    {
        const DecodeResult r = Utf8::DecodeOne(str);
        if (!r.Ok)
            return false;
        str.remove_prefix(r.Size);
    }
    return true;
};

class View
{
public:
    explicit View(std::string_view bytes) : m_Bytes(bytes) {}

    struct Iterator
    {
        std::string_view Rest;
        char32_t Current = U'\0';
        void operator++() 
        { 
            auto r = DecodeOne(Rest); 
            Current = r.Codepoint; 
            Rest.remove_prefix(r.Size ? r.Size : Rest.size()); 
        }

        char32_t operator*() const { return Current; }

        bool operator!=(const Iterator& o) const 
        { 
            return Rest.data() != o.Rest.data() || Rest.size() != o.Rest.size();
        }
    };

    Iterator begin() const { Iterator it{m_Bytes}; if (!m_Bytes.empty()) ++it; return it; }
    Iterator end() const { return Iterator{{m_Bytes.data() + m_Bytes.size(), 0}}; }

private:
    std::string_view m_Bytes;
};
}