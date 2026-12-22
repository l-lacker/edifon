/* Edifon's configuration of FluidSynth, written by hand in place of the one its CMake script makes: no drivers, no
 * threads of its own (the "embedded" system layer: everything happens on the caller's thread), single precision, the
 * native DLS loader, SF3 through stb_vorbis and MP3 waves through minimp3 (see patches/). */
#ifndef CONFIG_H
#define CONFIG_H

#define HAVE_ERRNO_H 1
#define HAVE_FCNTL_H 1
#define HAVE_INTTYPES_H 1
#define HAVE_LIMITS_H 1
#define HAVE_MATH_H 1
#define HAVE_SIGNAL_H 1
#define HAVE_STDARG_H 1
#define HAVE_STDINT_H 1
#define HAVE_STDIO_H 1
#define HAVE_STDLIB_H 1
#define HAVE_STRING_H 1
#define HAVE_SYS_STAT_H 1
#define HAVE_SYS_TYPES_H 1
#define STDC_HEADERS 1

#ifdef _WIN32
#define HAVE_IO_H 1
#define HAVE_WINDOWS_H 1
#else
#define HAVE_PTHREAD_H 1
#define HAVE_STRINGS_H 1
#define HAVE_SYS_MMAN_H 1
#define HAVE_SYS_TIME_H 1
#define HAVE_UNISTD_H 1
#define HAVE_SOCKLEN_T 1
#endif

#ifndef _MSC_VER
#define SUPPORTS_VLA 1
#endif

#define HAVE_SINF 1
#define HAVE_COSF 1
#define HAVE_FABSF 1
#define HAVE_POWF 1
#define HAVE_SQRTF 1
#define HAVE_LOGF 1

#define PACKAGE "fluidsynth"
#define WITH_FLOAT 1
#define OSAL_embedded 1
#define ENABLE_NATIVE_DLS 1
#define FLUID_STB_VORBIS 1
#define FLUID_DLS_MPEG 1

#endif
