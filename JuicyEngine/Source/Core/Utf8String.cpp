#include "Utf8String.h"

#include "Utf8.h"
#include "Core.h"

namespace JuicyEngine
{
Utf8String::Utf8String(const char* Data)
{
    if (!Data)
    {
       return;
    }
    
    bool IsValid = Utf8::IsValid(Data);
    if (!IsValid)
    {
        return;
    }

    m_Data = Data;
    m_CodepointCount = 0;
    for (char32_t cp : Utf8::View(m_Data))
    {
        UNUSED(cp);
        m_CodepointCount++;
    };
}

std::string_view  Utf8String::GetRawString() const
{
    return m_Data;
}

uint64_t Utf8String::GetCodepointCount()
{
    return m_CodepointCount;
}

}