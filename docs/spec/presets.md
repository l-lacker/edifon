# Built-in voices: banks, presets, drum kits

What the chips and Yamaha's authoring tools have built in, as `core/presets.h` gives it to the voice chooser and
the checks. Marks as in [smaf-voices.md](smaf-voices.md): **read** (from a named document), **measured** (on Yamaha's
files, named), **assumed**. Section 3.4 and 3.5 of smaf-voices.md are the background; this file corrects and
completes them.

## 1. Three kinds of bank

| Role | Banks | What it means |
| --- | --- | --- |
| Preset | MA-3, MA-5, MA-7: 124/0; drum kits 0 and 1 (MA-7: kit 0). MA-2: 122/0 (2-op), 122/1 (4-op), kits 0 (2-op) and 1 (4-op) of 123/0 | the voices of the authoring tool's default list. A file carries the ones it uses (read: the MA-3 middleware treats 7C/0 as a RAM bank, smaf-voices.md 3.4; MA-2 has no voices of its own; assumed that the tools write the used presets into the file, as the corpus files register their voices) |
| ROM | 124/10, drum kit 10 (MA-3, MA-5, MA-7) | the chip's own voices. MA-3: a file that uses them carries no voice data (read: MA-3 middleware, LSB 10 and above select the ROM voice). MA-5: the default lists hold the bank (measured), but the MA-5 tool moves LSB 10 and above to LSB 1 and kits 10 and above to kit 2 when it reads a MIDI file (read: ATS-MA5 GL 4.4.1 table 5), and the MA-5 manuals print no ROM map. MA-7: the MA-7 SMAF tool writes the ROM voices into the file as ordinary (RAM) voices (read: MA-7 GL table 4, note 5) |
| User | 124/1..9, kits 2..9 (MA-7: 1..9); MA-2: 122/2..9, kits 2..9 | for the song's own voices. The tools start them from their user lists (measured: DefMA3_16U.vm3 and the other "U" lists; banks 124/1..9 and kits 1..9 of default.m7p; banks 2..9 of fm_temp.vma hold placeholders "User1" ...) |

MA-1 has no voices and no documented banks. MA-2 has no voices of its own either: a file defines every voice it
plays (smaf-voices.md 3.1). Its tool's presets (read: ATS-MA2 GL 8.3 and 8.4, which count programs from 1) are the
voices of `fm_temp.vma`: bank 0 the 128 General MIDI voices with 2 operators, bank 1 the same with 4, drum banks 10
and 11 the 2-op and 4-op kits (measured; the drum bank's 79 records are keys 13..91 in order, its names fall on the
GL's keys). The MA-2 names differ from the MA-3/5/7 ones in ten programs ("Harpsi", "Clavi", "JazzGtr", "Contrabs",
"AltoSax", "VoiceLd", "FifthLd", "Bass&Ld", "WarmPad", "HaloPad") and five drum keys ("SeqClick H", "Brush Swirl L",
"Brush Swirl H", "Jingle Bell", "Belltree"); bank 10 spells key 28 "Brash Swirl H". In MA-2 voice messages a melody
voice has the bank byte 0..9 and a drum voice 80 + kit with its key as program (measured on the corpus: bank 0 holds
514 2-op and 2 4-op voices, bank 1 28 4-op and 11 2-op, bank 80 282 2-op drums, 81 one 4-op drum, 82 166 2-op drums).

## 2. Evidence for the kits (measured)

The voice lists the MA-3 and MA-5 tools install (`DefMA3_16.vm3`, `DefMA3_32.vm3`, `DefMA5_16.vm5`,
`DefMA5_32.vm5`, 493 voices each) hold exactly: 124/0 (128 voices), drum kits 0 and 1 (79 voices each, keys
13..91), 124/10 (128) and kit 10 (79). Kits 2..9 and banks 124/1..9 are in the "U" lists (`DefMA3_16U.vm3` ...).
So the preset kits are 0 and 1 and the ROM kit is 10. The manuals' drum maps print two named columns whose labels
were lost in the text extraction (smaf-voices.md open question 5); the lists settle it:

| Kit | FM16 lists | FM32 lists |
| --- | --- | --- |
| 0 | wave voices (ROM waves) on keys 31, 33, 35, 36, 38, 40..52, 55, 57, 59; 4-op FM on the other keys 24..84 | the same keys wave, 2-op FM |
| 1 | 4-op FM on every key 24..84 | 2-op FM |
| 10 | as kit 0 | as kit 0 |

Keys 13..23 and 85..91 hold 2-op voices named "Default" in every kit: no instrument. The MA-3 UM's ROM drum map
(5.2.8) gives the ROM kit as 2-op FM and waves; the FM16 list's copy of kit 10 is 4-op (what a file would carry).

The names in these lists are those of the tables in presets.cpp, for every program and every key 24..84 (pinned
by tests/core/test_presets.cpp when the lists are present). `default.m7p` (ATS-MA7) holds banks 124/0..9 and drum
kits 0..9, 128 voices each; its bank 124/0 has the same 128 names.

## 3. Corrections to smaf-voices.md 3.5

1. **MA-5 program 2 (E.GrandP) is FM, not PCM.** Every voice map in the reference set prints it as F4 (FM16) or F2
   (FM32): ATS-MA5-SMAF UM 1.4.0 5.1.1/5.1.3, ATS-MA5-L UM 2.3.0, ATS-MA5-S UM 2.3.1, ATS-MA3-L UM 5.2.1; the MA-5 GL
   (2.3.0) lists it as "FM". Measured: it is 4-op FM in DefMA5_16.vm5 and 2-op in DefMA5_32.vm5.
2. **The MA-5 FM32 map for programs 64..127 exists**: ATS-MA5-L UM 2.3.0 5.1.4, all 2-op FM. (In the 1.4.0 UM the
   page under that heading shows a drum map.)
3. **The drum names of the MA-5 UM are cut**: key 37 is "Closed Rim Shot", 53 "Ride Cymbal Cup", 71 and 72
   "Samba Whistle H" and "Samba Whistle L" (read: ATS-MA3-L UM 5.2.5 and 5.2.8; measured: the default lists).
4. **MA-7** (read: ATS-MA7-SMAF UM 1.6.0 section 9.1, which numbers programs from 1): bank 124/0 ("Normal") is 4-op
   FM except GrandPno, BritePno, Trem.Str, Strings1, Strings2, MelodTom (PCM with a ROM wave), Pizz.Str, Timpani,
   Orch.Hit, WoodBlok, Syn.Drum (PCM with a wave in RAM, which the file carries) and Seashore, Helicptr, Applause
   ("Noise"). Bank 124/10 ("Rom") is the same with the RAM-wave programs as 4-op FM. The "Standard Kit" is mostly
   ROM waves; keys 24..28, 32, 53, 67..69, 71, 72, 75, 80, 81, 83, 84 are 4-op FM, 30, 76, 77 RAM waves (in the Rom
   kit 30 is "WT", taken as a ROM wave: assumed, and 76, 77 are FM).
5. **MA-7 drum kit numbers.** The MA-7 GL table 4 makes program 10 of 125/0 the ROM kit and 0..9 RAM kits; GL 6.3.2
   says program 0 of the drum bank cannot be edited, so kit 0 is taken as the preset "Standard Kit" (assumed; the
   UM prints the kits as "Pch# 1" and "Pch# 10", one counted from 1 and one apparently from 0).

## 4. General MIDI groups

The sixteen families of eight programs (Piano, Chromatic Percussion, Organ, Guitar, Bass, Strings, Ensemble,
Brass, Reed, Pipe, Synth Lead, Synth Pad, Synth Effects, Ethnic, Percussive, Sound Effects) are read from the
program list of en.wikipedia.org/wiki/General_MIDI; the MMA's specification (RP-003) was not reachable and is not in
the reference set.

## 5. Built-in waves

The wavetable voices of MA-3, MA-5 and MA-7 play either a wave the file carries or one of the chip's built-in (ROM)
waves, by number (smaf-voices.md 3.2.4, 3.3.3). `core::romWaveName` names them.

| Wave | MA-3, MA-5 | MA-7 |
| --- | --- | --- |
| 0..6 | Kick, Snare, TOM, Hi-Hat Closed, Hi-Hat Open, Ride, Crash | the same |
| 7..21 | none | Open Rim Shot, Closed Rim Shot, Snare Roll, Hand Clap, Tambourine, Cowbell, Vibraslap, Bongo, Conga Mute, Conga Open, Timbale, Guiro, Cuica Mute, Cuica Open, Shaker |
| 22..28 | none | Piano C2, Piano E3, Piano G4, Piano E5, Strings G2, Strings G4, Strings C5 |

MA-7 (read): ATS-MA7-SMAF UM 1.60 e, "MA-7 ROM Wave Map", page 93 (text/.../ATS-MA7-SMAF_SMFMulti_UM_160_e.txt line
8860); the same names, in the same order, are a string resource of MA7VoiceEdit.DLL at file offset 0x10B18C.

MA-3 and MA-5 (measured): no manual names the seven waves (the MA-3 and MA-5 manuals only say the ROM holds seven).
The wavetable drums of the preset kits of DefMA3_16.vm3 and DefMA5_16.vm5 use wave 0 for Bass Drum L, M and H, 1 for
the snares, 2 for the toms, 3 for Hi-Hat Closed and Hi-Hat Pedal, 4 for Hi-Hat Open, 5 for the ride cymbals and 6 for
the crash, Chinese and splash cymbals. These are the first seven drums of the MA-7 map, so the names are taken from it.

## 6. MA-7: the tool's default voice list

ATS-MA7's default.m7p (the same voices in all five copies of the tool, measured) holds 20 banks of 128 voices: melody
banks 7C/00..09 and drum kits 7D/00 with program 0..9, one voice per key. Measured on the I160-e copy:

| Bank | What it is |
| --- | --- |
| 7C/00..05 | the same General MIDI set (06 differs in one voice, SlapBas1): 114 FM voices and 14 wave voices, as the UM's "Normal" voice map (read: UM 1.60 e page 91) types them. GrandPno and BritePno are five key zones on the piano waves 22..25, Trem.Str, Strings1 and Strings2 four zones on the string waves 26..28, MelodTom one zone on wave 2, Seashore, Helicptr and Applause noise; Pizz.Str, Timpani, Orch.Hit, WoodBlok and Syn.Drum play waves of the tool's wave library (RAM waves 120..126) |
| 7C/07, 08 | variants of that set ("GrandPno2", "GrandPnoDX", ChoirAah2 ...), some on library waves 66..81 |
| 7C/09 | an all-FM set in the MA-5 manner ("5-GrandPno" ...) |
| 7D/00 kit 0, 1 | the Standard kit (the same on keys 24..84); library waves for Castanet (127) and Wood Block (126) |
| 7D/00 kit 2..8 | Room, Rock/Power, Electro, Analog/Techno, Jazz, Brush, Orchestra kits, on library waves 87..119 |
| 7D/00 kit 9 | an MA-5 style kit, ROM waves only |

Which bank a tune gets (read: MA-7 GL table 4, applied by the tool to a MIDI file): melody bank select 124 or 122 with
LSB 0..9 stays a bank of the tune (the tool writes the voice); LSB 10 is the chip's ROM set (no voice data); any other
LSB, MSB 121, or no bank select becomes 124/1, which holds the General MIDI set above. Drums: program 0..9 of 125/0
are kits of the tune, program 10 the ROM kit, a drum channel without a bank select becomes 125/0/1. So Edifon takes
7C/00 and kits 0 and 1 as the MA-7 presets (core::defaultVoices), as it takes 124/0 for MA-3 and MA-5; the voices on
library waves are left out, because the wave is not copied with them.

The chip's ROM set (124/10) has the same 128 General MIDI names and types, all FM but the six voices on ROM waves and
the three noise voices (read: UM page 91 "Rom"). Its voice images are inside M7_EmuHw.dll from file offset 0x20F8E0;
11 of the 128 default voices occur there byte for byte and 23 more begin the same, so the ROM set is related to
default.m7p but not the same (measured); its layout is not decoded.

A voice of several key zones is written into a file as one message 21 per zone, one after another, all with the zone
flag: byte 3 is 80 + the lowest key, byte 4 the highest; a zone's lowest key is the previous zone's highest plus one
(measured on the corpus: MA7_Sample.mmf's 7C/01/37 is default.m7p's Strings1 byte for byte; AccidentCafe.mmf's
GrandPno has default.m7p's five zone keys). Message 23 is written once for each RAM wave a voice plays and not for ROM
waves (measured). core::VoiceCatalogue::voiceZones gives every zone, and Edifon copies all of them.

## 7. Open questions

1. Whether a file that selects 124/0 without defining the voice plays the preset or the ROM voice (the middleware
   says ROM; smaf-voices.md open question 4). Measure on the emulator.
2. MA-5 ALL64 mode: which kind the presets are (taken as FM32's 2-op: assumed).
3. The meaning of the "*" programs of the voice maps (115..119, 122..127: "treated as drum voice by key control",
   with pitch steps per semitone of 5 to 50 cents). Not used yet.
