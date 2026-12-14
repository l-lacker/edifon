// How miniaudio is configured here. Private to the audio module: every file that includes miniaudio.h must do it
// through this header, because the switches below change the layout of miniaudio's structures and all translation
// units have to agree on them.
//
// Only the three Windows backends (WASAPI, DirectSound, WinMM) and the null backend (used by the tests) are built.
// Decoding is on (decode.h reads WAV, FLAC and MP3 files with it); encoding, sound generation, the engine, the node graph
// and the resource manager are not needed.
#pragma once

#define MA_ENABLE_ONLY_SPECIFIC_BACKENDS
#define MA_ENABLE_WASAPI
#define MA_ENABLE_DSOUND
#define MA_ENABLE_WINMM
#define MA_ENABLE_NULL
#define MA_NO_ENCODING
#define MA_NO_GENERATION
#define MA_NO_RESOURCE_MANAGER
#define MA_NO_NODE_GRAPH
#define MA_NO_ENGINE

// Third-party code: its warnings are not ours to fix.
#if defined(_MSC_VER)
#pragma warning(push, 0)
#elif defined(__GNUC__)
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wall"
#pragma GCC diagnostic ignored "-Wextra"
#endif

#include "miniaudio.h"

#if defined(_MSC_VER)
#pragma warning(pop)
#elif defined(__GNUC__)
#pragma GCC diagnostic pop
#endif
