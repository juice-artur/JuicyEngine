#pragma once

#include <string>
#include "Utf8.h"

namespace JuicyEngine
{
class Utf8String 
{
public:
    Utf8String(const char* Data);
    std::string_view  GetRawString() const;
    uint64_t GetCodepointCount();
    Utf8::View Codepoints() const 
    { 
        return Utf8::View(m_Data); 
    };

private:
    std::string m_Data;
    uint64_t m_CodepointCount;
};
}