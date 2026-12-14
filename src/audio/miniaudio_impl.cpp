// The one translation unit that holds miniaudio's implementation (see miniaudio_config.h for the configuration).
#define MINIAUDIO_IMPLEMENTATION

#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#pragma GCC diagnostic ignored "-Wunused-parameter"
#pragma GCC diagnostic ignored "-Wcast-function-type"
#endif

#include "audio/miniaudio_config.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#endif
