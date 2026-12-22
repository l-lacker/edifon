# The Edifon project file (.edifon)

What it is: the file "Save as" writes for work in progress. A SMAF or MIDI file cannot hold what a Song holds (patterns,
the playlist, mute and solo, colours, names of any length); the project file holds all of it. Status of every statement
here: **designed** (this is our own format, so there is nothing to measure against) and **tested** where the text says
so (tests/core/project). Code: src/core/project, src/core/json.*, src/core/model/compare.*.

## Layout

All numbers are little-endian. The checksum covers every byte before it.

| Offset | Size | What |
| --- | --- | --- |
| 0 | 6 | the ASCII bytes "EDIFON" |
| 6 | 2 | format major version (now 1) |
| 8 | 2 | format minor version (now 4; 1.1 added the graphics track, 1.2 target.phrase, 1.3 samples, scripts and voices, 1.4 MIDI tunes) |
| 10 | 4 | J: length of the JSON part in bytes |
| 14 | 4 | N: number of binary pieces |
| 18 | J | the JSON part: UTF-8, one object, written compact with a stable key order |
| 18 + J | | the piece table: N entries of u16 name length, the name (UTF-8), u32 data length |
| | | the pieces' data, back to back in table order |
| end - 4 | 4 | CRC-32 (polynomial 0xEDB88320, as in zip and PNG) of all bytes before it |

Lengths come before the data they describe, and the checksum is last, so a file that was cut off is recognised: the
reader checks each length against the bytes left, and a missing or wrong checksum is reported.

## Versions

A change that an older reader can ignore without damaging the song (a new key, a new piece) raises the minor version. A
change that it cannot (a different meaning for a field, a different piece layout) raises the major version. A reader
refuses a file of a newer major version with the finding project.newer_major and reads one of a newer minor version
with a note. Everything a reader does not know (keys, pieces) is handed to the caller as ProjectExtras and written back
by saveProject, so that opening and saving a newer file with an older program does not damage it.

## The JSON part

Keys, all optional on load (a missing key means the default of the model):

- target: chip (1, 2, 3, 5, 7, and since 1.4 also 0, a MIDI tune, whose fmMode is the number of further ports), fmMode, timebaseMs, compress, and since 1.2 phrase (1 or 2 for a SMAF Phrase song,
  written only when not 0; a 1.0 or 1.1 reader keeps it as an unknown key of "target").
- time: tempos, a list of [tick, microsPerQuarter]; meters, a list of [tick, numerator, denominator].
- info: the twelve text fields of Info (title, artist, composer, lyricist, arranger, copyright, genre, vendor, carrier,
  management, created, revised) and the booleans copyAllowed, saveAllowed, editAllowed.
- markers: start, stop, loopStart, loopEnd (ticks), and key, the key the tune is in as a text such as "A minor" or
  "F# pentatonic major" (absent when none is set; flats such as "Bb minor" are read too). The key only helps drawing
  notes in the piano roll; no ringtone has it.
- masterVolume.
- midiSystem (since 1.4, only when not 0): what a MIDI tune asks the synthesizer for: 1 General MIDI, 2 GS, 3 XG, 4 General MIDI 2.
- soundBank (since 1.4): the name of the piece with the instruments that came with a MIDI tune (an SF2 or DLS bank, "soundbank"),
  absent when it brought none.
- channels: a list of objects with name, color (0xAARRGGBB as a number), role (0 melody, 1 drums, 2 audio, 3 speech),
  voice, volume, pan, expression, bendRange, lamp, motor, followsKey, muted, solo, and drumLines when there are any
  (the keys of the drum lines added in the rack, in the order they were added; Edifon 0.x wrote the same key through
  the extension point, so its files read the same way). A voice is an object
  {source (0 none, 1 preset, 2 song), bankMsb, bankLsb, program, voice}.
- patterns: a list of objects with name, color, length and parts (the number of channel slots). The content of the
  parts is not in the JSON, see below.
- playlist: a list of clips with pattern, start, offset, length, row, muted.
- voices, samples, scripts: lists, one entry per thing, null for a thing that could not be saved. See "Voices, samples,
  scripts and the source file".
- source: true when the song has a source file (its bytes are pieces named "source...").
- graphics (since 1.1): present when the song has a graphics track: an object {width, height} with the screen size,
  for people reading the file; the track itself is the piece "graphics", the bytes of its GTR chunk exactly as
  core/gfx encodes them (docs/spec/smaf-graphics.md). A 1.0 reader keeps the key and the piece as unknown and writes
  them back. A missing or damaged piece gives project.piece_missing or project.graphics_not_loaded and no track.

Ticks are 64-bit integers and are written as exact integers. Strings are UTF-8 with the escapes JSON requires.

## Pattern pieces

A pattern with any part is stored as one piece named "pattern/<index>" (index counted from 0 in the patterns list), so
that a hundred thousand notes do not make the JSON large. A pattern with no parts has no piece. The piece holds one
record per channel slot, up to "parts" of them; slots after the end of the piece are silent.

    u8 present                       0 = no part (the channel is silent in this pattern), 1 = a part follows
    if present:
      varint noteCount
        noteCount times: zigzag(start - previous start), zigzag(length), u8 key, u8 velocity
      varint laneCount
        laneCount times: varint control, varint pointCount,
          pointCount times: zigzag(tick - previous tick), zigzag(value)
      varint voiceChangeCount
        each: zigzag(tick - previous tick), u8 source, u8 bankMsb, u8 bankLsb, u8 program, zigzag(voice)
      varint rawCount
        each: zigzag(tick - previous tick), varint byteCount, the bytes

A varint is 7 bits per byte, low bits first, the high bit set on every byte but the last (at most 10 bytes). Zigzag
maps a signed number n to (n << 1) xor (n >> 63). The "previous" of each list starts at 0, and the subtraction wraps in
64 bits, so every pair of ticks survives. Notes keep the order of the list as it is in memory.

On load every count is checked against the bytes left (a note takes at least 4 bytes, a point 2, a voice change 6, a
raw event 2) before anything is allocated. A piece that ends early gives the parts read so far and project.piece_damaged.

## Voices, samples, scripts and the source file

Voices, samples, scripts and the source file are types that other modules define; the project file has a place for
them and the module that defines a type writes two functions (src/core/project/project_ext.h, stubs in
project_ext.cpp):

- A thing becomes one JSON value (in the list "voices", "samples" or "scripts", at its index) and any number of binary
  pieces. Pieces are named "<kind>/<index>" or "<kind>/<index>/<detail>": "voice/3", "sample/0/pcm", "script/2". The
  source file uses "source" and "source/<detail>".
- A thing that cannot be saved is written as null so that the other indices stay the same, with a warning. A null on
  load is an empty slot.
- Content comparison for tests and for "has this changed" lives in model/compare.h (contentEqualVoice and the like),
  with the same stub arrangement.

Samples, scripts and voices are written since 1.3, as below. An older reader turns each into a null
(project.sample_not_loaded, project.script_not_loaded, project.voice_not_loaded) and so loses them, which is why the
minor version was raised: such a reader says the file is newer.

### Samples (src/core/project/project_sample.cpp, since 1.3)

A sample is an object:

- name, sourcePath (the WAV or AIFF it was loaded from; left out when empty).
- use: "none", "stream" (a stream wave, MA-3 and later), "audio" (an audio track wave, MA-1 and MA-2) or "voice" (the
  sample of a wavetable voice); waveNumber (0 to 255); coding asked for when the song is written: "adpcm4", "pcm8signed"
  or "pcm8offset"; rate asked for (0: chosen when writing); stereo.
- sound: rate (1000 to 384000), channels (1 to 8), frames, unityNote (-1 for none, 0 to 127), loops (a list of
  [start, end] in frames) and piece: the name of the piece "sample/<index>/pcm", which holds the sound's 16-bit samples,
  interleaved, little-endian, every sample as it is.
- file, only when the sample came from a ringtone: the description of the wave the file stored (coding, channels, rate)
  and the names of its pieces: wave ("sample/<index>/wave", the encoded bytes) and header ("sample/<index>/header", the
  Mwa header or the wave's setup bytes). A writer of SMAF uses them unchanged while the sound is not edited.

Loading checks every number against its range (project.bad_field, the nearest value is used), takes the frames the pcm
piece holds (a piece that ends inside a frame or disagrees with frames gives project.piece_damaged), and drops loops
outside the sound. Without the pcm piece the sound is decoded from the file's wave (project.piece_missing); without
either the sample is a null (project.sample_not_loaded). A wave whose header is missing is not written back as it is.

### Scripts (src/core/project/project_script.cpp, since 1.3)

A script is an object: number (0 to 63, the channel pressure that starts it), dialect ("J", "G", "C", "K", or "" for
none), and text: the whole script as UTF-8. Text that is not valid UTF-8, which JSON would change, is stored instead
as the piece "script/<index>/text" named by textPiece. What the file carried is kept as pieces: file
("script/<index>/file", the script's bytes as stored) and voices ("script/<index>/voices", the HVP voice parameter
block). A missing file or voices piece gives project.piece_missing and the script without them; a missing text piece
makes the script a null (project.script_not_loaded).

### Voices (src/core/project/project_voice.cpp, since 1.3)

A voice is an object with its name, chip (1, 2, 3, 5, 7 as in target), kind ("FM", "wave", "AL+FM", "AL+wave",
"raw"), "values" (the parameters of the voice's table in core/model/voice.h that are not per operator, by their key,
hidden ones left out), "operators" (for FM kinds: one object per stored operator, the same way) and "piece": the name
of the piece "voice/<index>" that holds the voice message a SMAF file would carry for it (core/smaf/voice_msg.h).

Loading decodes the message and then applies the values over it, clamped to each parameter's range, so that a value
changed by hand counts and every bit the values do not name (unknown and reserved ones) survives. When the piece is
missing or does not decode to the same chip and kind (project.piece_missing, project.voice_message), the values go
onto a plain voice of the kind. A raw voice cannot do without its message and is then dropped. An unknown chip or
kind gives project.voice_not_loaded and a null in the list.

The clipboard carries the same object as text, with "edifon": "voice" first and the message inline as hex in
"message" instead of a piece (src/core/project/voice_text.h).

## Unknown keys and pieces

On load, each object this version knows (the top level, target, time, info, markers, one channel, one pattern, one
clip) is checked for keys it does not know. They are returned in ProjectExtras.unknownKeys together with the place
they were found ("", "target", "channels/3", "patterns/0", "playlist/2", ...). Pieces nobody asked for are returned in
unknownPieces. saveProject given the same ProjectExtras writes the keys back to the same place if it still exists
(places are counted by position, so an unknown key of a channel that was deleted is dropped) and appends the pieces
after the known ones. Unknown keys inside the lists of voices, samples and scripts belong to the module that owns them.

What belongs to a pattern ("patterns/N" and the pieces "pattern/N/...") is bound to the pattern as it was read: loadProject records a fingerprint of the pattern
(name, colour, length and packed content) in ProjectExtras::patternFingerprints, and saveProject writes that data back only while pattern N still has it. A
pattern that was edited, moved or removed no longer matches, and its unknown data is left out with the warning project.unknown_dropped. Extras made by hand,
without fingerprints, are written as they are.

## What load does with damage

A file that does not start with "EDIFON" gives project.not_project and an empty song. Every other problem is a warning
and loading goes on with what is there: a truncated file (project.truncated), a wrong checksum (project.checksum), a
field of the wrong type (project.bad_field, the default is used), JSON that is damaged (the codes of json.h; the JSON
reader returns what it understood up to the damage). If the JSON part yields no object at all the result is an empty
song with project.no_song.

## The JSON library

src/core/json.h: a value type (null, bool, number, string, array, object with key order kept), a parser that never
fails hard, a writer with stable output. A number that is an integer in 64 bits is kept exactly; any other number is a
double, written with the fewest digits that read back to the same double (15 to 17). NaN and infinity are written as
null. Nesting deeper than 100 levels and inputs larger than 256 MB are refused. Invalid UTF-8 and bad escapes are
replaced by U+FFFD with a warning.
