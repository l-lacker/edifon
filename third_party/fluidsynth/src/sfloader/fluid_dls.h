#ifndef _FLUID_DLS_H
#define _FLUID_DLS_H

#include "fluidsynth/types.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Exported (polyfon), so that an application can give the native DLS loader file callbacks of its own and load a
 * DLS bank from memory, as it can with new_fluid_defsfloader() for SoundFonts. */
#if defined(__GNUC__)
__attribute__((visibility("default")))
#endif
fluid_sfloader_t *new_fluid_dls_loader(fluid_synth_t *synth, fluid_settings_t *settings);

#ifdef __cplusplus
}
#endif

#endif // _FLUID_DLS_H
