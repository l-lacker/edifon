edifon_module(edifon_audio)
# miniaudio loads its backends (ole32, dsound, winmm, mmdevapi) at run time; only winmm is linked here, for MIDI input.
target_link_libraries(edifon_audio PUBLIC edifon_platform miniaudio winmm)
