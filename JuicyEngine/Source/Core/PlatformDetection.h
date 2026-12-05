#pragma once

#ifdef _WIN64
	#define JE_PLATFORM_WINDOWS
#elif defined(__linux__)
    #define JE_PLATFORM_LINUX
#else
	#error "Unknown platform!"
#endif