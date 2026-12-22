# The checks

What `core/check` reports, with the document each rule comes from (short names as in [targets.md](targets.md), section
1.2). Nothing here was measured on the emulator. Where documents disagree or are silent the stricter reading is a
Warning, never an Error, until the emulator has been asked; section 3 lists those.

Severity: **Error** the file would not play or the tool refused it, **Warning** it plays but not as written or a
guideline is broken, **Advice** worth knowing. "Strict" means the chip is an MA-2, whose tool refused where the later
chips play on; there a Warning below is an Error.

## 1. The rules

| Code | Severity | What is checked | Source | Fix |
| --- | --- | --- | --- | --- |
| check.timebase.not_allowed | Error | the song's timebase is one the chip can hold (MA-2, 3, 5: 4, 5, 10, 20 ms; MA-7, MA-1: 4) | Gl100_e p.11, GL5 p.8, UM7 p.9, Gl121 p.4 | use the first allowed timebase |
| check.channel.missing | Error | notes on a channel beyond the chip's (MA-1: 4, MA-2/3/5: 16, MA-7: 16 plus 16 audio) | Gl121 p.3, Gl100_e p.4, GL5 p.8, GL7 p.10 | none |
| check.channel.role | Error | recorded sounds where the mode has no streams (MA-5 ALL64), speech where there is no HV (MA-1, 2, 3, ALL64) | UM5 p.7, GL5 p.6 | none |
| check.voice.drums_on_melody, check.voice.melody_on_drums | Warning | a drum bank (MSB 123, 125) on a melody channel and the reverse | GL5 p.12-13, UM5 p.48 | change the channel's role |
| check.key.range | Warning (strict: Error) | keys outside the melody, drum, stream or HV range; one issue per channel with a count | Gl100_e p.8, GL3 p.8, GL5 p.10, GL7 p.22 | melody: move by octaves |
| check.overlap.same_key | Warning | the same key sounding twice in a channel; the chip ties them | UM5 p.93, GL5 p.11 | shorten the earlier note |
| check.timing.short_note | Warning | a note shorter than the timebase becomes one tick | GL-L p.9-10 | lengthen it |
| check.timing.long_note | Error | a note longer than 16511 timebase units (MA-2) | Gl100_e p.11 | none |
| check.timing.off_grid | Advice | times not on the timebase grid are rounded; says by how much at most | Gl121 p.4, GL3 p.6 | none |
| check.polyphony.fm / pcm / stream / hv / total / four_op / operators | Warning (strict: Error) | notes sounding at once against the mode's limits; a note that ends where another starts does not count; MA-2 counts operators (2 or 4 per note, 32 in all) and 4 operator notes (8) | GL3 p.6, UM5 p.7, GL5 p.7, UM7 p.8, Gl100_e p.4, um132_e p.56 | cut the earliest notes still sounding off where the overflow begins, one pass over the song; no fix when too many notes begin at one instant |
| check.polyphony.channel | Warning | MA-2, a tune opened from an MA-2 file: notes that start together on a channel, which plays one at a time (conversion.md 2.3a); a new file spreads them by itself | read MW `Search_OffList2` | |
| check.voices.count | Error (MA-7: Warning) | more than 128 voices in the song; a drum kit counts one voice per key | UM5 p.47, UM7 p.46, GL-L p.25 | none |
| check.voices.change_while_sounding | Error (MA-7: Warning) | a voice change while a note of the channel sounds | UM5 p.89, UM-L p.78, Gl100_e p.5 | none |
| check.voices.change_ignored | Warning | MA-1 keeps only the first voice of a channel | Gl121 p.5 | none |
| check.voices.drum_change | Error | MA-2: a voice change on a drum channel | Gl100_e p.5 | none |
| check.controls.unsupported | Warning (strict: Error) | a controller the chip ignores (MA-1: all but modulation; MA-2: only volume, pan, modulation, bend, bend range) | Gl121 p.5, Gl100_e p.5-9, um132_e p.58 | remove the lane |
| check.controls.invalid_on_role | Warning (strict: Error) | volume, expression, modulation, hold or bend on a stream channel; modulation or hold on a speech channel; bend on an MA-2 drum channel | GL-L p.12-16, GL5 p.14-20 | remove the lane |
| check.bend.range | Warning (strict: Error) | a bend range above 24 semitones | Gl100_e p.9, GL5 p.18, GL7 p.30 | limit to 24 |
| check.controls.too_close | Warning | volume, pan or expression changes less than 22 ms before a note (MA-3, MA-5); at the same moment (MA-7); points at tick 0 are the tune's starting state and are not judged | GL-L p.22, GL3 p.28, GL5 p.32, GL7 p.51 | move 22 ms earlier |
| check.controls.damper_late | Warning | hold on less than 10 ms before a note ends (MA-3) | GL-L p.14 | none |
| check.mono.late | Warning | mono mode set after the channel's first note | GL5 p.20, GL7 p.33, GL-L p.16 | none |
| check.mono.simultaneous | Warning | in mono mode, notes within 1.5 ms of each other (MA-3) | GL-L p.16 | none |
| check.tempo.range | Warning | tempo outside the chip's range; the tools treat it as 120 | GL3 p.6, GL5 p.8, Um121 p.19 | clamp |
| check.length.short, check.length.long | Error | total length not above 20 ms, above 2,000,000 ms | UM5 p.89, GL3 p.31, GL7 p.52 | none |
| check.song.no_notes | Advice | a song with no notes | GL5 p.11 | none |
| check.lamp.silent | Warning | lamp or motor set on a channel with no notes | GL5 p.32, GL7 p.51 | clear the flags |
| check.markers.order | Error | stop marker not after the start marker | UM-L p.24, GL5 p.22 | stop at the end |
| check.markers.start_beyond_end, check.markers.stop_beyond_end | Warning | a marker after the end of the song | GL5 p.22 | move the marker |
| check.density.average | Error | average event bytes per second above 500 | GL-L p.25, UM5 p.89, GL7 p.52 | none |
| check.density.peak | Warning | event bytes in the busiest window above 1000 per second | as above | none |
| check.memory.voices | Error | voice memory above the chip's (needs CheckOptions) | UM5 p.21, UM7 p.22 | none |
| check.size.file | Warning | file size above the chip's (needs CheckOptions). A Warning, not an Error: the emulators load and play files of 500 KB (measured, conversion.md 6); the limit is the handsets' | UM5 p.89, GL3 p.31 | none |
| check.stream.bandwidth, check.stream.count | Error | overlapping stream waves above the bandwidth or the number at once (needs CheckOptions) | GL5 p.29, GL7 p.50 | none |
| check.hv.spacing | Error | speech notes less than 100 ms apart | GL5 p.30, UM5 p.89, GL7 p.49 | none |
| check.samples.kind | Warning | a stream sound on MA-1/MA-2 or an audio-track sound on MA-3 and later: not saved | smaf-audio.md 1 | make it the chip's kind |
| check.samples.number | Warning | a sound without a wave number the chip knows (stream 1..32, audio track 1..62) or with one another sound has: not saved | smaf-audio.md 2.2, 3.1 | a free wave number |
| check.samples.rate | Warning | a rate asked for that the chip does not play for the coding: saved at the nearest | smaf-audio.md 3.1, conversion.md 6 | let the rate be chosen |
| check.samples.empty | Warning | a sound without samples: not saved | | none |
| check.samples.missing | Warning | a note of the sound channel whose key starts no sound of the tune: left out | smaf-audio.md 3.2, sample.h keyForWave | remove those notes |
| check.source.parts | Warning | the SMAF file the tune came from has speech (on a chip that does not speak) or a master track that a file for another chip cannot hold | conversion.md 3 | save for the chip it came from |
| check.voices.undefined | Warning | MA-3, MA-5, MA-7: a channel plays a voice of the tune's own melody banks (7C) that the tune does not define (MA-3, MA-5: other than 7C/00, which the default set gives); the phone plays another sound | conversion.md 7 (BigBoy) | the built-in voice of the same number |
| check.voices.drum_key | Warning | MA-2, a new file: a drum channel plays keys outside 24 to 84, for which the kits of the default set (fm_temp.vma) have no voice; the notes are left out of the file | conversion.md 2.4 | remove these notes |
| check.adpcm.first, .overlap, .gap | Error | MA-2 ADPCM: first sound one timebase unit after the start, one sound at a time, two units from note off to the next note on | Gl100_e p.12, um132_e p.64 | none |

## 2. How the numbers are counted

- Polyphony: a note sounds from its start up to, not including, its end. Kinds come from one function,
  `voiceClassOf`: an Audio channel plays a stream, a Speech channel HV, a Drums channel sampled drums on chips that
  have sampled voices (FM on MA-1 and MA-2), any other channel FM; an MA-2 preset of bank LSB 1 has 4 operators. The
  assumption that drums are sampled is not documented (the MA-5 presets mix PCM and FM drums, UM5 p.85-88), so it
  can raise a false sampled-note warning; it changes when voices are merged into the song.
- Event density: a note costs 6 bytes at its start, a controller 3, a voice change 2, a pitch bend 3, the registered
  parameters (bend range, tuning) 9, a raw message its length plus 2, counted at the event's time (UM-L p.27, GL7
  p.52). The average is the total over the length of the song; the peak is the busiest window, 1000 ms unless the
  caller says otherwise.
- Controllers close to a note: the distance is measured in time, through the tempo map, from the controller to the
  next note start in the same channel.

## 3. Ambiguous rules and how they are read

| Rule | Ambiguity | Reading used |
| --- | --- | --- |
| check.density.peak | the 1000 bytes per second is measured in a window that the tool lets the user choose (0.1 to 2.0 s, UM5 p.63); its default is not stated | Warning, window 1000 ms by default |
| check.controls.too_close for MA-7 | GL7 p.51 forbids a volume event "on the same time" as a note and gives no gap; MA-3 and MA-5 say 22 ms | the same tick only, as a Warning |
| check.polyphony | a chip with too many notes drops the earliest (GL5 p.7), a tool may refuse (MA-2); drums counted as sampled | Warning, MA-2 Error |
| check.voices.change_while_sounding for MA-7 | stated for MA-3 and MA-5 only | Warning |
| check.voices.count for MA-7 | "up to 128 voices can be displayed" is not a refusal | Warning |
| check.key.range | the .mld editions play melody from key 21, the SMAF editions from 0 (GL-L p.9 against GL3 p.8) | the SMAF range; keys 0 to 20 are not reported |
| check.tempo.range | MA-3: 10 to 1000 (SMAF) against 20 to 255 (.mld); MA-7: 10 against 4 as the lowest | the wider SMAF range, lowest 10 |
| check.length.short for MA-7 | "within 20 msec to 2000 sec" does not say whether 20 ms itself is inside | 20 ms or less is refused, as for MA-5 |
| check.density.average for MA-2 | no rule is documented | not checked |
| check.channel.role for MA-1 | streams and speech are not documented | not reported |

All of these are to be settled by rendering files on the emulator (targets.md section 8).

## 4. Speed

The checks flatten the song once and sweep each rule over sorted notes. In a debug build, 20,000 notes on 16 channels
take about 55 ms and a two-note song 0.2 ms (tests/core/check/test_check_speed.cpp prints both). A release build was not measured; it is expected to be several times faster. Either way the checks can run on
every edit, but the interface should still run them after the edit settles (for example 150 ms after the last change) rather than inside every frame of a drag.
