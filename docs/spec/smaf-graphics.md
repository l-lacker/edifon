# SMAF graphics track (GTR) and SCAS project files (.cas)

A SMAF file can carry a picture show that runs in step with its sound: pictures, two-colour bitmaps, rectangles and
text that appear, move, blink, wipe and scroll; karaoke lyrics are the common use. Yamaha calls this part the
Graphics Track and its authoring tool SCAS (SMAF Synchronous Contents Authoring System, "SMAF Multimedia Tools" in
the reference material). This document gives the byte layout of the track and of SCAS's project files. The container rules (and the contents
types 0x2_ and 0x4_ that mark files with a graphics track) are in [smaf-container.md](smaf-container.md).

How each statement is known:

- **read (polyfon)**: from `D:/GitHub/polyfon/docs/graphics-track.md` and the module `D:/GitHub/polyfon/gtr`
  (`GtrParser.kt`, `GtrRenderer.kt`, `GtrText.kt`). That work established the layout from four sources, which it
  marks and which are kept here as tags: **[S]** Yamaha's published outline (the archived smaf-yamaha.com page "Graphics
  Track Chunk") and the SCAS-MA2-SMAF 2.6.0 help; **[D]** the disassembly of `SMAFMMS5EMU.dll` (the phone emulator in
  MidRadio Player; `MAxSLC.dll` of ATS-MA7 has the same parser), hex numbers are addresses there; **[X]** cross-checks
  of SCAS `.cas` projects against the compiled tracks; **[V]** vavi-sound (https://github.com/umjammer/vavi-sound), an
  open Java SMAF library; **[I]** inferred by polyfon from the bytes and the rendered result. polyfon checked a renderer built on this against a screen recording of MidRadio Player
  playing GeneratePuzzle: the same picture on every 100 ms tick for 23 s.
- **read**: Yamaha documents, here the SCAS user manual
  `D:/GitHub/edifon-ref/text/SMAF Multimedia Tools/SCAS-MA7-SMAF-751-g/exe/SCAS_UM_EN.txt` ("SCAS manual"), and the
  MA-3 middleware source (https://github.com/wegi1/MA3_YMU762_AND_DISCOVERY_F407VG, `YMU762/mammfcnv.c`).
- **measured**: computed here over the files (scripts in `D:/GitHub/edifon-ref/scratch/spec-audio-gfx-hv-phrase/audio/`
  e40.py, e41.py, and `.../gfx/` cas3.py, cas4.py, castags.py) or rendered with the reference renderer.
- **assumed**: inferred, not checked.

The reference renderer (Yamaha's sound emulators) does not draw graphics; the sound engines skip the track. The MA-3
middleware lists `GTR` among the known top-level chunks and ignores it (read: `mammfcnv.c` load check, case 0x06
"Graphics Data Chunk": break), and Yamaha's test files with a `GTR\0` chunk added to a sound file load and play
unchanged on both emulators (measured: `smaf_audio/ma-3/05.Chunk ID/chunk02.mmf`, `06.Chunk Size/size24.mmf`). Graphics
can therefore not be measured with the emulators; the polyfon renderer is the reference until a graphics-capable
emulator is driven.

## 1. Corpus

53 distinct `.mmf` files have a `GTR` chunk (measured: e40.py over the corpus and the tool samples): 49 good tracks
and 4 of Yamaha's broken-on-purpose middleware tests. Header bytes 0..4: `00 00 23 00 18` 25 files (UTF-8),
`00 00 00 00 18` 19, `00 00 80 00 18` 5; options `RS` 24, `RS GL` 22, none 4 (a 6th header byte gives their size).
Sub-chunks: `Gtsu Gsq\x00 Gsq\x10 Gsq\x20 Gimd` 26, `Gtsu Gsq\x10 Gsq\x20 Gimd` 21, `Gtsu Gsq\x20 Gimd` 2. `Gimd` holds
1340 `Gig` pictures (1211 PNG, 129 JPEG) and 19 `Gbm` bitmaps. Contents class/type of these files: 0x00/0x45,
0x20/0x42, 0x20/0x44, 0x02/0x45, 0x01/0x45, 0x20/0x23, 0x00/0x32 and others. Note that the MA-5 emulator refuses
contents class 0x20 and 0x01 with -2017 (measured: smaf-audio.md 2.4), so many of Yamaha's graphics samples do not load
there for sound; a writer uses class 0x00.

## 2. Where the track is

```
MMMD
  CNTI, OPDA, MTR*, ATR*        sound
  GTR\0                         graphics track
    6-byte header + options
    Gtsu  { Gdpd }              display parameters
    Gsq\x00, Gsq\x10, Gsq\x20   sequences, one per plane
    Gimd  { Gig<n>, Gbm<n> }    pictures and two-colour bitmaps
    Gftd                        fonts (in no file)
```

Chunks are a 4-byte ID and a big-endian 32-bit size as everywhere in SMAF; the fourth byte of `Gsq`, `Gig`, `Gbm` is a
number (read (polyfon) [D]).

### 2.1 Header

| Byte | Field [S] | Values |
| --- | --- | --- |
| 0 | Format type | 0 (Handyphone Standard); anything else is refused [D] |
| 1 | Player type | 0, likewise |
| 2 | Text encode type | 0x23 = UTF-8; otherwise only 0x00 and 0x80 pass [D]. In the samples both are Shift-JIS (files "-KD" have 0x00, "-SB"/"-VF" 0x80 with the same text bytes) [I] |
| 3 | Colour type | 0 = direct colour RGB 3:3:2 (1 would be a palette [V]); only 0 passes [D] |
| 4 | Time base | ms per tick: 0x00..0x03 = 1, 2, 4, 5; 0x10..0x18 = 10, 20, 40, 50, 60, 70, 80, 90, 100 [D]. Every sample has 0x18 (100 ms); SCAS recommends 100 ms [S] |
| 5 | Option size | number of option bytes that follow |

Options are records: 2-letter ID, 1 length byte, data [D]:

- `RS`, 4 bytes: width and height (16 bit each) of the screen the track was made for. Without it the screen is
  120 x 120 [S]; the emulator's own fallback is 120 x 130 [D]. The SCAS manual gives "about 120 dots in width and 130
  dots in height" as the assumed display (7.1.1, read).
- `GL`, 2 bytes (`03 00` or `01 00` in UTF-8 samples): kept by the emulator for choosing a font; probably a script or
  language [I].

### 2.2 Numbers

- **Length, time, size** [D]: one byte below 0x80; otherwise two bytes, value = ((b0 & 0x7F) + 1) × 128 + b1 with b1 a
  full byte (0..255). `80 70` = 240, `86 68` = 1000; maximum 16,639. This is not the score track's variable length
  (128 + ((b0 & 0x7F) << 7) + (b1 & 0x7F), [smaf-sequence.md](smaf-sequence.md)): the two agree only while b1 is below 0x80.
- **Coordinate** [D]: one byte 0x00..0xDF is the value; 0xE0..0xEF starts a 12-bit two's complement number from its
  low nibble and the next byte: `EF DA` = -38, `E0 F0` = 240. SCAS's range is -2048..2047 [S].
- **Colour**: one byte RGB 3:3:2, red in bits 7-5, green 4-2, blue 1-0 [S][X]. The emulator works in RGB 5:5:5 [D].
  A writer converting a 24-bit colour keeps the top bits of each component.

## 3. Display parameters: Gtsu / Gdpd

`Gdpd` (inside `Gtsu`) is a list of records: length (number form above), type byte, then (length - 1) / 2 pairs of tag
and value [D][V]. Type 0x00 is the default of everything; types 0x40..0x7F start as a copy of it. A display event's
command byte (0x40..0x7F) selects the parameter set of that number [S].

| Tag | Name [V] | Meaning |
| --- | --- | --- |
| 0x01 | FontType | must be 0 [D] |
| 0x02 | FontSize | 12 in every sample (the emulator refuses another); events override it with 10, 14, 16, 20, 24 |
| 0x03, 0x04 | Direction, Attribute | fixed "horizontal", "normal" [S]; not read [D] |
| 0x10, 0x14 | FontColor0, BackColor0 | ink and paper of text and bitmaps [D] |
| 0x11, 0x15 | FontColor1, BackColor1 | the same after a colour change (karaoke wipe) |
| 0x12, 0x13 | EdgeColor0, EdgeColor1 | not changeable in SCAS [S]; not read [D] |
| 0x20 | Coordinates | coordinate system of events that give none (section 4.2) |
| 0x30 | BackDropColor | type 0x00 only: the screen colour at the start [S][D] |
| 0x31 | TransparentColor | key colour |
| 0x32 | TransparentEnable | non-zero: pixels of the key colour are not drawn |

Emulator defaults for missing tags: 10=00 11=E0 14=FF 15=FF 20=FA 30=FF 31=00 32=00 [D].

## 4. Sequences: Gsq

`Gsq\x00` is plane 0 and only sets the backdrop colour; `Gsq\x10` is plane 1, `Gsq\x20` plane 2, each with its own events.
Plane 2 is drawn over plane 1; within a plane, what appeared later is drawn over what appeared earlier [S][D]; the SCAS
manual says the same (section 3, read). The format allows more planes [S]; the emulator knows these three [D]. All 49
good corpus tracks have `Gsq\x20`, 47 also `Gsq\x10` (measured).

A sequence is a delta time, then events each followed by a delta time; four zero bytes where a delta or an event would
start end it [D]. Its length is the sum of its deltas, the last included; the track lasts as long as its longest
sequence [D].

| Event | Bytes | Meaning |
| --- | --- | --- |
| 0x00 | `00` | NOP [S] |
| 0x01 | `01` | Reset Origin: the sequence's window is the whole screen again [S][D] |
| other < 0x20 | 1 byte | nothing [D] |
| 0x20 | `20 01 cc` | Backdrop colour cc; acts in `Gsq\x00` only [S][D] |
| 0x21 | `21 len [flag] x y w h` | Offset Origin: the window becomes w x h placed like an object; coordinates of the first two kinds count from its edges [S][D] |
| 0x22..0x3F | `cmd len ...` | 0x22 "User" [S][V]; all skipped [D] |
| 0x40..0x7F | `cmd len body` | display object with parameter set cmd [S] |

### 4.1 Display event body

Lifetime (ticks, number form), an optional coordinate flag byte, x, y (coordinate form), then items: type byte, length
(number form), data [D]. Items below 0x80 are the object ("primary sub-block" [S]), items from 0x80 its effects
("auxiliary sub-blocks"). The object is on screen from the event's tick for its lifetime and then gone [D].

### 4.2 Coordinates

A flag byte `0xF0 | h << 2 | v` before x and y selects how each is counted [D]; without it tag 0x20 of the parameter set
does. SCAS calls the kinds standard, symmetric and layout coordinates [S] (SCAS manual 4 and 7.1.1, read):

| h or v | Position |
| --- | --- |
| 0 | from the left / top edge of the window |
| 1 | from the right / bottom edge: edge - (c + size) |
| 2 | layout: (screen - size) × c / 127, rounded; 0 flush left/top, 63 centred, 127 flush right/bottom |
| 3 | take it from the parameter set |

### 4.3 Objects

| Type | Data | |
| --- | --- | --- |
| 0x01 Text | characters to the end or a NUL | one line, no wrapping [D] |
| 0x02 Bitmap | number of a `Gbm` | two-colour bitmap in the text colours [D] |
| 0x03 Image | number of a `Gig` | picture [D]; either event finds either kind of data |
| 0x04 Rectangle | w, h, colour | filled [D][X] |
| 0x05 Text Block | box width (coordinate; 0 = screen width, negative = that much less), extra line pitch, box colour, characters | lines break at 0x0A and where the next character would not fit; 0x09 at a line start centres it and the lines after it, two 0x09 set them right, until a 0x0A [D] |
| 0x06, 0x07 | Image Tile, Bitmap Tile (number) | the picture repeated over the screen from the given place, without key colour [S]; in no sample |

### 4.4 Effects

Times are ticks from the event's start.

| Type | Name [S] | Data and meaning |
| --- | --- | --- |
| 0x80 | Parameter override | (tag, value) pairs as in `Gdpd`: 02, 10, 11, 14, 15, 20, 31, 32 [D][X] |
| 0x81 | WipeTiming | two numbers; at the second the whole text takes colours 1 [D]; in no sample |
| 0x82 | WipeSeq | n, then n times: character i takes colours 1 when the first i + 1 times have passed (karaoke; text only) [D][X: `.cas` EWSQ in ms] |
| 0x83 | BannerInfo | flags, colour, window, period, start (coordinate), distance, time (below) |
| 0x84 | TravelSeq | step, n (at most 20), then n × ([flag] x y time): moves to each place in its time at an even pace, stays at the last; time 0 jumps; step 0 = "as smooth as the terminal can", otherwise the place changes every step ticks [D][S][X: EMOV] |
| 0x85 | BlinkSeq | shown, hidden, count: alternates starting shown; after count changes it stays; count 0 = forever [D][S][X: EBNK] |
| 0x86 | ColorBlinkSeq | the same with text colours 0 and 1 [D]; in no sample |
| 0x87 | Fill-In/OutSeq | `in << 4 | out`, time in, time held, time out: the visible part grows from a collapsed shape, stays, shrinks [D][S][X: EFAD]. Shapes: 1 from left, 2 right, 3 vertical middle, 4 top, 5 bottom, 6 horizontal middle, 7..10 from the top-left, bottom-left, top-right, bottom-right corner, 11 centre, 0 none |

Banner [S][D]: the object is seen through a window `window` long in the banner's direction (flag 0x08 vertical); the
window's origin shows the object's pixel start + shift (flag 0x04: start - shift), where shift grows to `distance` over
`time` and stops, or with distance 0 runs on at 100 pixels per `time`. The object repeats every `period` pixels
(in the `.cas` a margin; the track holds margin + object length [X]) towards positive (flag 0x01) or negative (0x02)
positions. Where there is no object the banner colour is drawn (for text its paper) unless it is the key colour.

## 5. Pictures and bitmaps: Gimd

- `Gig`n: a whole PNG or JPEG file [S][I]; 1211 PNG and 129 JPEG in the corpus (measured). Phones show them reduced to
  RGB 3:3:2 [S]; a pixel is transparent when its reduced colour equals the key colour [S]. SCAS accepts PNG (index
  colour recommended, not interlaced, alpha not recommended), baseline JPEG (not progressive) and monochrome BMP
  (SCAS manual 2, read). A writer converts to those.
- `Gbm`n [D]: a packing byte, width and height as 12 bits each in three bytes, then one bit per pixel, most significant
  first, rows padded to bytes; set bit = ink (tag 0x10), clear = paper (0x14). Packing 0 = none; 1 = run length: a
  control byte below 0x80 is followed by control + 1 literal bytes, one from 0x80 by a byte repeated (control XOR 0xFF) + 2
  times.

## 6. Text and fonts

Text uses the phone's system font [S]; SCAS assumes cells of 12 x 13 dots (width 11-13, pitch 12-14; SCAS manual
7.1.2, read), the emulator 12 x 12 with Windows fonts of 9, 12, 16 or 20 pixels, full-width characters one cell wide,
half-width half a cell, every cell filled with the paper colour and the glyph drawn in the ink [D]. Encoding per header
byte 2 (0x23 UTF-8, else Shift-JIS). polyfon draws with the public-domain Shinonome 12-dot font (read). `Gftd`
(user fonts, sub-chunks `Ge??`/`Gu??` [D]; JIS rows 14 and 15 user-defined [S]) occurs in no file and is unsupported.

## 7. Timing and synchronisation

All sequences of a SMAF file, sound and graphics, start together at time 0 (SCAS manual 1.2: "All sequence data
included in one SMAF file are defined as a simultaneous play start at time 0", read). The graphics track has its own
time base and no tempo. The picture at t ms into a pass is the state at tick t / tickMs. The emulator moves objects
once a tick; phones redraw every 200-300 ms (SCAS manual 7.1.3). polyfon interpolates movement, scrolling and wipes
between ticks and keeps blinking, karaoke steps and lifetimes on ticks (read). After the last event only the backdrop
remains; what a phone shows when sound outlasts graphics or loops is not established (read (polyfon)).

## 8. Reader rules

- Accept header bytes as [D] does; on anything else, ignore the track and play the sound.
- Bound everything by the data: polyfon caps events read (50,000), shown (20,000), planes (16), objects on a plane at
  once (256), decoded picture size (1 megapixel each, 8 together), text layout (4 megapixels) and per-frame work (32
  screens), each far above the largest sample (read: polyfon "Limits"). Edifon adopts limits of the same kind.
- A picture reference to a missing `Gig`/`Gbm` draws nothing; a damaged event is skipped, not the track.

## 9. Writer notes

What SCAS writes (read: corpus): time base 0x18 (100 ms), `RS` with the authoring screen size, one `Gtsu/Gdpd` with type
0x00 and the used 0x40.. sets, `Gsq\x00` with the backdrop, `Gsq\x10`/`Gsq\x20`, `Gimd` with PNG/JPEG. Text encoding 0x23
(UTF-8) in newer SCAS output, Shift-JIS (0x00/0x80) in older. Writer output cannot be verified on Yamaha's emulators (the
sound engines ignore the track); verify with the polyfon renderer and, if available, MidRadio Player.

Words that are changed (core/gfx/gtr_words.h): the event keeps every item it had except the object, the 0x80 colour
pairs (tags 0x10, 0x11, 0x14, 0x15 and the key pair when it hides the paper) and the 0x82 WipeSeq, which are written
from fields; an event nothing was changed in is written from its bytes. Measured: all 493 text and text block events
of the corpus read and write back byte for byte, and the 15 tracks with words draw the same frames (Edifon's renderer)
with every one of them written from its fields. Karaoke is written as WipeSeq with one delta per drawn character
(line ends and tabs of a block are not counted; a character the reader makes no cell for is not counted either), the
characters of one tapped part with delta 0 after the first. The time resolution is the track's tick (100 ms in what
SCAS writes). Whether a phone shows such karaoke as SCAS's own is not established (assumed from [D] and section 4.4).

Words from a MIDI file (core/smf/words.h, core/gfx/gtr_lyrics.h): the words are read from Yamaha's XF karaoke chunk,
from lyric events, or from a KAR file's text events (XF Format Specifications 2.01 sections 3 and 4, read; KAR after
two open readers, read, no specification found). They become text events in sequence 0x20, two rows at the bottom
(layout coordinates down 110 and 127), lines of up to 20 half-width places by default (PsmPlayer's default as it was
reported to us; not checked), each character lighting at its syllable's time through WipeSeq. That a phone showed karaoke so is
assumed from karaoke machines and PsmPlayer; no SCAS file in the corpus has more than one line of karaoke at once.

## 10. SCAS project files (.cas)

A `.cas` file is SCAS's editable project. The SCAS manual: "Any data that SCAS has output to the SMAF can not be edited.
It is necessary to save any CAS file (*.cas) in the case of re-editing. (the CAS file is a special file format for
re-editing.)" (chapter 2, read). SCAS also reads `.mmf` (sound), `.hvs` (HV-Script), XF `.mid`, text, images, `.csv`/`.evt`
event lists and WAVE/AIFF (manual 2, read).

Files: 90 `.cas` in the reference material, 66 distinct (measured: e41.py): SCAS-MA2 2.6 help samples, SCAS-MA7 7.4/7.5
samples, `SCAS Example Files/HelloWorld`, and projects beside the graphics samples in the corpus. The `.cas` does not
embed the sound: it names the `.mmf` (no `MMMD` inside any of them; measured), but embeds the pictures (1037 PNG and
40 JPEG files found inside, measured).

### 10.1 Layout (measured on the files; field meanings marked assumed where they come from values only)

Little-endian throughout (unlike SMAF). The file is one record:

| Part | Size | Content |
| --- | --- | --- |
| tag | 4 | 4 ASCII capitals/digits, e.g. `SCAS` |
| count | 4 | number of fields |
| field × count | | u32 field index, u32 byte length, value |

A value is a u32 (length 4), a string (bytes, no terminator; Shift-JIS or ASCII), raw data (an embedded PNG/JPEG), a
nested record, or a list. Lists are a u32 item count followed by items; each item is a u32 class ID followed by the
records of that object (assumed from the values: 0x40000 track/block, 0x40002 text event, 0x40008 image event,
0x40010 rectangle event are seen) (measured: tree dumps, cas3.py on `HelloWorld.cas` and an SCAS-MA7 7.5 sample). A
generic reader that accepts these forms parses 64 of the 90 files completely; the 26 SCAS-MA2 2.6 help samples need
version-specific handling of some fields (measured: cas4.py).

Top record `SCAS`: field 0 is the format version. Distinct files by (field count, version): (12, 4) 28, (14, 7) 9,
(17, 9) 11, (17, 8) 3, (9, 3) 8, (7, 1) 6, (8, 1) 1 (measured). Fields seen:

| Field | Content |
| --- | --- |
| 0 | version (1, 3, 4, 7, 8, 9) |
| 1 | `CTSI` record, contents info: ~35 fields; 0..4 small numbers (field 0 = contents class? 2 / 32, field 2 = 66, field 3 = 248/249 resemble CNTI/OPDA values, assumed), 8 a title (e.g. "banner 1"), 16..18 short codes (e.g. "Y332BB"), 20 code page (932 = Shift-JIS), 24 a byte (0xFD/0xF8, copy status?), 31 the authoring window (four u32: 63, 63, 183, 183), 35 the file name of the sound `.mmf` |
| 2 | font name, "11 x 12 Standard Font" |
| 3 | `CDCF` record, terminal (phone) definition, 53 fields: name ("Unknown Cellular Phone"), screen sizes (150 x 150, 120 x 130, 96 x 104 ...), font cell sizes (11, 12, 12, 13), character ranges (0x4E00, 0xA7F8), 6000, 640 x 480, 336000 (a size limit? assumed) |
| 4 | track list: `TRCK` records (field 1 = the SMAF chunk ID as a number: `GTR\0` 53, `MTR\0` 61, `MSTR` 5 in the parsed files), each with `BLCK` blocks (start ms, length ms, name "Block0", event lists) |
| 5.. (versions 7-9) | more fields: a `YMMD`-tagged blob (0x594D4D44), MA-7 score/HV/audio data: `CHVE` (HV events), `CWAV`/`CWVE`/`WAVD` (audio events and wave data), `CAAC`, `STRK`/`SEVT`/`SEOT`/`SMOE` (score track events) (tags measured, meanings assumed from names) |

Event records (inside block lists): `EVNT` (class ID, start ms within the block, duration ms), `GEVT`, `CDOE` (display
object: field 0 the parameter set as a character, '@' = 0x40; field 2 the effects `EDSP` display/coordinates, `ECHC`
colour change, `EFAD` fill in/out, `EBNR` banner, `EBNK` blink, `ECBK` colour blink, `EMOV` travel; field 3 `EWSQ`
wipe sequence), then the object: `TXTE` (text and attributes), `IMGE` (picture reference), `BMPE` (bitmap reference),
`RCTE` (rectangle: w, h, 24-bit colour), `TEBE` (text block). Embedded data: `IMGD` (PNG/JPEG file), `BMPD`. Other
tags: `GBLK`, `GTRK`, `TINF`, `GEOT`, `CEBC`, `UNKT` (raw bytes of a track SCAS does not edit, e.g. an `MTR` header),
`PLTE`, `CC23` (measured: tag inventory over all 90 files, castags.py). Times are milliseconds and colours 24-bit in the
project; the compiler turns them into ticks and 3:3:2 (read (polyfon) [X]: for 33 tones every event's duration matches
its `.cas` to within a tick, and the counts of text, image and rectangle events, every text and the screen size agree).

Edifon can import `.cas` for its graphics editor only with a version-aware reader; reading the compiled `GTR` is the
reliable path. Writing `.cas` is not needed.

## 11. Open questions

- Nothing here was measured on a Yamaha graphics engine: the reference renderer does not draw graphics. A harness for
  `SMAFMMS5EMU.dll` (MidRadio) or `MAxSLC.dll` (ATS-MA7) would let Edifon compare frames as it compares sound.
- Text encode byte 0x80 versus 0x00 (both Shift-JIS in the samples) and the `GL` option.
- `Gftd` fonts, `Gcpd` palettes and colour type 1: in no file.
- Image Tile, Bitmap Tile, WipeTiming and ColorBlinkSeq are known from [S]/[D] only; no sample uses them.
- What a phone shows after the graphics end or on loop.
- `.cas`: the meaning of most CTSI and CDCF fields, the class-ID list, and the version 1/3 differences.
