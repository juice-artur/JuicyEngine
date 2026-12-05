#pragma once

#include "PlatformDetection.h"
#include "Log.h"

#if defined(JE_PLATFORM_WINDOWS)
	#define JE_DEBUGBREAK() __debugbreak()
#elif defined(JE_PLATFORM_LINUX)
	#include <signal.h>
	#define JE_DEBUGBREAK() raise(SIGTRAP)
#else
	#error "Platform doesn't support debugbreak yet!"
#endif


#define JE_ENABLE_ASSERTS
#ifdef JE_ENABLE_ASSERTS


#define JE_ASSERT(x, ...)                                                                                              \
    {                                                                                                                  \
        if (!(x))                                                                                                      \
        {                                                                                                              \
            JE_ERROR("Assertion Failed: {0}", __VA_ARGS__);                                                            \
            JE_DEBUGBREAK();                                                                                            \
        }                                                                                                              \
    }
#define JE_CORE_ASSERT(x, ...)                                                                                         \
    {                                                                                                                  \
        if (!(x))                                                                                                      \
        {                                                                                                              \
            JE_CORE_ERROR("Assertion Failed: {0}", __VA_ARGS__);                                                       \
            JE_DEBUGBREAK();                                                                                            \
        }                                                                                                              \
    }
#else
#define JE_ASSERT(x, ...)
#define JE_CORE_ASSERT(x, ...)
#endif