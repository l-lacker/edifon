# Other Yamaha tools: what they could do

Inventory of Yamaha's converters, decorators, players and voice libraries, so that Edifon covers all of their functions. Written from the manuals in D:/GitHub/edifon-ref/text/ and from the shipped files under D:/GitHub/edifon-ref/yamaha/. Nothing was executed. Authoring tools (ATS-MA2/3/5/7, SMAF Phrase) are inventoried in a separate document.

## How to read this file

Source markers. (read: path, page N) names a text file relative to D:/GitHub/edifon-ref/text/ and the "===== page N =====" marker in it. In the tool sections the path is often shortened to the tool folder plus the file name, or to a short alias defined in the section (for example EN751 in the SCAS section). (measured: ...) means looked at in a shipped file (size, strings, header bytes, PE data read with pefile) without running it. (assumed) or "inferred" means the author's reading, not stated by a document. Where two documents disagree, both statements are given and the disagreement is named.

Scratch material (not part of the repository): D:/GitHub/edifon-ref/scratch/inventory-other-tools/ holds the fragments this file was assembled from, decoded SMAF Maker seed files (sdmx_decoded.txt) and voice list tables (voicelists/).

Status of the content. The seven fragments were written by separate reading passes, one per tool group, and then assembled. The orchestrator spot-checked the STC and LSC-MA7 sections against the source text (the STC defaults of 5000 ms and the LSC-MA7 error messages and conversion notes match). The other sections were not re-read in full; treat their numbers as claims with page references and check a page before relying on a value.

## Tool index

| Tool | Short | What it does | Input to output | Section |
|---|---|---|---|---|
| SMAF Sound Decorator | SSD | Turns an SMF into a SMAF with a chosen voice set | .mid to .mmf (MA-2, MA-3, MA-5) | SMAF Sound Decorator |
| Wave Sound Decorator | WSD | Wave to SMAF with simple wave editing and effects | .wav/.aif to .mmf (MA-2/3/5/7) | Wave Sound Decorator |
| HV-Script Decorator | HVD | Builds HV-Script (speech) text, wraps it in SMAF or MFi, makes a script from a recording | .hvs, .wav to .hvs, .mmf, .mld | HV-Script Decorator |
| HV-Script documents | | Define the HV-Script text language (JP, Global, Chinese) | | HV-Script (language reference) |
| Becky! HV Plug-in | | HV-Script edit and playback inside a mail client | .hvs attachments | Becky! HV Plug-in |
| ADPCM ACM Driver | | Windows codec for Yamaha ADPCM | PCM to Yamaha ADPCM | YAMAHA ADPCM ACM Driver |
| MidRadio (MCP-MA7) | | Preview player with MA-7 emulator | plays .mid .mmf .mld .m3f .mqf | MidRadio |
| SMAF Multimedia Tools | SCAS | Authors the graphics (text, images, effects) track of a SMAF, synchronised to music | .cas project, .mmf to .mmf | SMAF Multimedia Tools |
| Master Volume Converter | MVC | Raises or lowers loudness of finished files | .mmf, .mld to .mmf, .mld | Master Volume Converter |
| SMAF Time Controller | STC | Sets playback length, adds time gap, fade-out, size limit | .mmf to .mmf (console) | SMAF Time Controller |
| SMF Format Converter | FC10 | SMF format 1 to format 0 | .mid to .mid | SMF Format Converter |
| SMF to SMAF Converter | SSC-MA1 | SMF to SMAF for MA-1 | .mid to .mmf | SMF to SMAF Converter for MA-1 |
| MA-1/2 to MA-7 Converter | LSC-MA7 | Re-targets MA-1 and MA-2 SMAF to MA-7 | .mmf to .mmf | MA-1/2 to MA-7 Converter |
| SCP-MAX plugins | SCP | SMAF to MFi (MLD) for NEC (N) and LG (L) style terminals, generations MA-2, MA-3, MA-5, MA-7 | .mmf to .mld | SCP-MAX |
| Wave to SMAF Converter | WSC-MA2 | Wave to SMAF (MA-2 ADPCM) | .wav/.aif to .mmf | Wave to SMAF Converter |
| Wave to MLD Converter | WMC | Wave to MFi (MA-2, MA-3) | .wav to .mld | Wave to MLD Converter |
| SMAF Maker | | Template (seed) based graphic SMAF with a BGM, mail delivery | .sdmx, images, .mmf to .mmf | SMAF Maker |
| Voice libraries | VLF, VLP, VLW, VLA, VLD, VLH, SVL, PLF | Voice data for the authoring tools and decorators | | Voice library documents |


---

Source root for all (read: ...) markers: D:/GitHub/edifon-ref/text/. Each marker gives the path and the "===== page N =====" number of the text file (which equals the printed page number in these manuals). English files were read in full; Japanese files were read where the English was garbled or silent. Short names used in prose: SSD = SMAF Sound Decorator, WSD = Wave Sound Decorator, SMF = Standard MIDI File, GL-MA2 = "SMAF Sound Decorator Contents Authoring Guideline, MA-2 edition" (Ver.1.2.0, 2004/09/02), GL-MA3/5 = the "MA-3 / MA-5 Edition" (Ver.1.2.1, 2004/11/22).

What a "decorator" is, in one paragraph. In these Yamaha products a decorator takes plain source material and wraps it in SMAF: SSD takes an SMF (MIDI) and replaces its voices by a preset "voice-set" from a Yamaha voice library, converting bank/program numbers, adding Channel Reserve (MA-2), LED/vibration sync flags, copy status and contents information, and writes a SMAF (.mmf) file (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 2). WSD takes a WAV or AIFF wave, offers simple wave edits (select, normalize, trim, fade, resample, stereo-to-mono) and converts it to a SMAF (.mmf) file with PCM data (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 2). The voices SSD adds come from the voice libraries "VLD-MA2" (FM 2-operator voices, 5 sets) and "VLD-MA3" (FM 4-operator plus PCM voices, 5 sets); the libraries state that their voice data is the same data used in the corresponding SSD modes (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 4). WSD uses no voice library (none is named in its manual).

---

## SMAF Sound Decorator (SSD)

Version documented: SSD User's Manual Ver.1.2.3, 2007/11/30 (software folder SSD-123) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 1).

### Purpose

- Converts an SMF (Format 0 or 1) to a SMAF file (.mmf) for MA-2, MA-3 or MA-5 mobile sound chips; ten voice-sets are preset (five for MA-3/MA-5, five for MA-2), and the user picks the set that matches the mood of the music (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 2).
- Also plays the result back for checking, and can play (only play) existing SMAF files of MA-1, MA-2, MA-3, MA-5 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 13).
- Input must follow the "Contents Authoring Guideline" for the chosen chip; behaviour for other SMF is not guaranteed (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 4) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 5).
- Recommended environment: Windows XP, 2000, Vista; Pentium/Celeron-class 800 MHz or more (recommended Pentium 4 2.4 GHz or more); 128 MB RAM or more (recommended 512 MB); 40 MB disk (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 2). Installation by Setup.exe wizard; creates shortcut on desktop and start menu (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 5).

### Inputs and outputs

| Item | Value | Source |
|---|---|---|
| Input, convertible | SMF Format 0, SMF Format 1 (extension .mid) | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 13) |
| Input, play only | SMAF/MA-1, MA-2, MA-3, MA-5 (extension .mmf); "only a playback of the file on SMAF player is supported" | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 13) |
| Output | SMAF (.mmf), one of three formats chosen with the output format button on the main window | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 13) |
| Files per open | one only; drag-and-drop of several files gives an error | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26) |
| SMF Format 1 | automatically converted to Format 0 (message "Automatically converted SMF format1 to SMF format 0.") | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 24) |
| SMF time base | SMF with time-code time division is not supported (error "Tempo of SMF is not supported.") | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26) |

Output formats (table "Supported File Format") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 13):

| Output | FM synthesizer | PCM (wavetable) synthesizer | Total simultaneous | Contents Class |
|---|---|---|---|---|
| SMAF/MA-2 | 2OP: 16 | none | 16 | 0x00 |
| SMAF/MA-3 | 4OP: 16 | 8 | 24 | 0x00 |
| SMAF/MA-5 | 4OP: 16 | 16 | 32 | 0x00 |

- The manual says to select the output format according to the target chip of the mobile phone (modes follow "simultaneous sound generation numbers") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 8).
- GL-MA3/5 names the mode "FM 16 tones mode"; in it both 4-operator and 2-operator voices can be used (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 7). GL-MA2 states: only FM 2-operator voices are used in MA-2 of SSD, maximum 16 notes (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 5).
- Notes beyond the maximum simultaneous polyphony in MA-3/MA-5: "the note voice-generated last shall be muted on a last-come-first-served basis" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 7).

Files used by SSD at run time (from error messages): voice file SsdDefMA3_16.vm3 (MA-3/MA-5) and SsdDefMA2.vma (MA-2), both expected next to SSD.exe, plus DLLs ("Can not find DLL." when "Necessary SSD [DLL] cannot be found in the same directory as SSD.exe") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26). The manual does not name the DLLs.

### Functions and settings

Main window (11 areas) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 6):

| No. | Area | Function |
|---|---|---|
| 1 | Title Bar | shows name of the read SMF (*.mid) or SMAF (*.mmf) |
| 2 | Menu Bar | File, Option, Help menus |
| 3 | SMAF File Player | playback, stop, repeat etc. |
| 4 | Copy Status | copy status of the SMAF |
| 5 | Output Format Selection | choose MA-2 / MA-3 / MA-5 |
| 6 | CONTENTS INFORMATION button | opens Contents Information dialog |
| 7 | SAVE AS... | saves the read file as SMAF (*.mmf) |
| 8 | SELECT THE VOICE-SET | planet icons that choose the voice-set |
| 9 | Mixer | volume balance, LED/VIB channels |
| 10 | Message Box | application state, input/output file info, errors |
| 11 | Voice Assign Map | list of voices assigned in the SMAF |

Work flow (manual steps 1-8) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 7): start SSD, choose output format, open SMF (File > Open or drag and drop onto the main window), click a planet icon (voices are then assigned automatically and listed in the Voice Assign Map), press Play, optionally set volume / LED / VIB / copy status / contents information, press SAVE AS... (or File > Save/Save As), result is a .mmf file. In MA-2 mode the "MA-2 Voice Setting" dialog may open after the voice-set click (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 9). While a SMAF plays, the voice-set and copy status cannot be changed; stop first (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 9). After a successful save the Message Box shows output file name and size (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 12).

#### Menu bar (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 14)

| Menu | Item | Shortcut | Function |
|---|---|---|---|
| File | Open | Ctrl+O | reads a file (formats in "Input Format") |
| File | Close | - | closes the file, main window returns to start-up state; shows "Close currently opened SMF?" (dialog) |
| File | Save.. | Ctrl+S | overwrites the SMAF file |
| File | Save As.. | Ctrl+A | "Save As" dialog, name and save the SMAF |
| File | Exit | Alt+F4 | ends the application |
| Option | Preference | - | shows the Preference dialog |
| Option | SMF Filter | - | ON: automatic adjustment of SMF that does not follow the MA-2 guideline is enabled; OFF: disabled. Must be ON to use the MA-2 Voice Setting dialog. Displayed only in MA-2 mode. "Be sure to set the SMF Filter before opening a SMF file." |
| Option | MA-2 Voice Setting | - | shows the MA-2 Voice Setting dialog; enabled only when SMF Filter is ON in MA-2 mode |
| Help | About | - | version information; link to the "SMAF GLOBAL" website at the bottom of the dialog (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 15) |

#### SMAF File Player (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 16)

| Button | Function |
|---|---|
| Pause | pauses; second click resumes from the stopped position |
| Play | plays the music |
| Stop | stops and returns to start |
| Repeat | sets repeat playback mode |

#### Copy Status (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 16)

Available only after a SMF is read; controls disabled and not operable when a SMAF is read.

| Indicator | Lit (enabled) | Unlit (disabled) |
|---|---|---|
| EDIT | editing of the SMAF in the mobile phone allowed | not allowed |
| SAVE | saving of the SMAF into a mobile phone allowed | not allowed |
| TRANS. | transfer of the SMAF from a mobile phone allowed | not allowed |

- With output format MA-2 the EDIT control display/operation is disabled (the note refers to the first indicator; figure missing in the text) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 16).
- With output format MA-2, TRANS. can be enabled only when SAVE is enabled (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 16).
- Example in the manual: SAVE lit, EDIT and TRANS. unlit means "only saving into a mobile phone is available" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 16).

#### Contents Information dialog (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 17)

Opened with the CONTENTS INFORMATION button; only available when a SMF is read.

| No. | Field | Meaning |
|---|---|---|
| 1 | CODE TYPE | character code of the contents information written (list of codes not given in the SSD manual; WSD offers Shift-JIS, Latin-1, EUC-KR, UTF-8) |
| 2 | VENDOR NAME | vendor name |
| 3 | CARRER NAME (sic) | carrier name |
| 4 | CATEGORY NAME | category name of song |
| 5 | SONG TITLE | song title |
| 6 | ARTIST NAME | artist name |
| 7 | LYRICIST | lyricist |
| 8 | COMPOSER | composer |
| 9 | ARRANGER | arranger |
| 10 | COPYRIGHT (C) | copyright |
| 11 | MANAGEMENT GROUP | management group name |
| 12 | MANAGEMENT INFO. | management information |
| 13 | CREATION DATE | creation date |
| 14 | REVISION DATE | revision date |

- If the SMF has song name, lyricist, composer, arranger, artist and/or copyright meta events, they are put into the dialog; message "Contents Information updated with SMF META Events." means the dialog values were overwritten by the SMF meta events (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 17) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 28).
- Format limits of the entry fields (length, allowed date format) are not stated (open point).

#### SELECT THE VOICE-SET (planet icons) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 18)

Clicking an icon changes ALL voices to the selected set, "even if voices are individually switched in Voice-Assign-Map". Disabled when a SMAF is read. The selected set name is echoed in the Message Box as "Currently selected sound set: [BITTER]" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 24).

| Output | Set | Manual description |
|---|---|---|
| MA-3/MA-5 | STANDARD (printed STANDATRD) | typical GM voices (FM-4OP/PCM), standard set |
| MA-3/MA-5 | BRIGHT | slightly bright, fine voices (FM-4OP/PCM) |
| MA-3/MA-5 | BITTER | well-trained (Japanese: shibui, subdued) voices (FM-4OP/PCM) |
| MA-3/MA-5 | REFLECT | echo-like sound such as reverb (FM-4OP/PCM) |
| MA-3/MA-5 | CYBER | cyber atmosphere (FM-4OP/PCM) |
| MA-2 | BASIC | typical GM voices (FM-2OP), standard set |
| MA-2 | LUMINOUS | slightly bright, fine voices (FM-2OP) |
| MA-2 | ACID | well-trained voices (FM-2OP) |
| MA-2 | MICROCOMPUTER | English UM: echo sound such as reverb (FM-2OP); Japanese UM: "old computer-like" set; VLD-MA2: "TV-Game sound" (read: SMAF Sound Decorator/SSD-123-j/Doc/SSD_UM_Ver123.txt, page 18) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 6) |
| MA-2 | DIGITAL | cyber atmosphere (FM-2OP) |

#### MA-2 Voice Setting dialog (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 19)

Selects which voices are valid when converting to SMAF/MA-2 (MA-2 holds at most 16 voices; see limits).

- Opens automatically only when all three hold: MA-2 mode selected; SMF Filter ON; the read SMF uses 17 or more voices, or the sum of Channel Reserve numbers is 17 or more. It opens automatically only when a voice-set is newly selected; otherwise open it via Option > MA-2 Voice Setting.

| No. | Item | Meaning |
|---|---|---|
| 1 | circle / dash (ON/OFF) | double-click toggles voice enabled (circle) / disabled (dash) |
| 2 | Voice | voice name |
| 3 | CH | channel number |
| 4 | RESERVE | Channel Reserve number held on that channel at conversion (equals MA-2 channel count, maximum simultaneous sounding) |
| 5 | PROG | Program Change number |
| 6 | NOTE | note number, for drum voices |
| 7 | CH | channel numbers 1 to 16 |
| 8 | RES. | channel number of reserved voice and total number |
| 9 | Assigned Voice Count | total of selected voices |

#### Voice Assign Map (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 20)

Lists the voices and bank information currently assigned; disabled when a SMAF is read.

| Column | Normal channel | Drum channel |
|---|---|---|
| VOICE | voice name; planet icon shows the voice-set | same |
| MSB (Bank Select MSB, converted automatically) | MA-3/MA-5: 124; MA-2: 122 | MA-3/MA-5: 125; MA-2: 123 |
| LSB (Bank Select LSB, converted automatically) | 000 | - |
| PROG (Program Change) | 001 to 128 | 001 |
| NOTE | - | 024 to 084 |
| CH | SMF channel | SMF channel |

Individual voice change: left-click a voice name; a pop-up lists the voices with the same Bank MSB/LSB (for drums: same Program Change) and a planet icon per set; clicking one replaces that voice and its icon (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 21).

Normal/drum decision at conversion (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 21):

| Bank Select MSB found in SMF | Action for MA-3/MA-5 output | Action for MA-2 output |
|---|---|---|
| 0-121, 126, 127, unspecified (LSB 0-10 or 11-127 irrelevant) | channels except 10: replace with MSB 124, LSB 0. Channel 10: MSB 125, LSB 0, Program Change 0 | channels except 10: MSB 122, LSB 0. Channel 10: MSB 123, LSB 0, Program Change 0 |
| 122 or 124 (normal) | LSB replaced by 0 | LSB replaced by 0 |
| 123 or 125 (drum) | LSB 0, Program Change 0 | LSB 0, Program Change 0 |

So an MA-2 SMF using 124/125 and an MA-3 SMF using 122/123 are accepted and mapped to the target output (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 9) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 12).

#### Mixer (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 22)

| No. | Control | Range / behaviour |
|---|---|---|
| 1 | Master Volume Slider | initial = SMF master volume; mouse drag, trackball vertical, keyboard; adjustable +60 dB to -60 dB; "In case of MA-2 mode, change of Master volume is disabled" |
| 2 | Channel Volume Slider | initial = SMF channel volume; +60 dB to -60 dB; per channel; only sliders of available channels are targets (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 10) |
| 3 | CH | channel number of the row |
| 4 | LED | LED note-synchronous blinking ON/OFF. MA-3/MA-5: any number of channels; MA-2: only one channel can be ON |
| 5 | VIB. | vibration note-synchronous ON/OFF. MA-3/MA-5: per channel; MA-2: only one channel can be ON |
| 6 | dB | dB value set by the slider, relative to the SMF value ("0 SMF"); a value from +60 to -60 can be typed directly |
| 7 | SMF | volume value in the SMF (absolute value); updates in sync with the dB value |

- Controls disabled when a SMAF is read (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 22).
- If the SMF has no LED channel designation by meta event, LED sync information "is added to the latest channel that includes note numbers" (the Japanese says "the youngest (lowest-numbered) channel which contains note numbers"; the English wording "latest" and the Japanese differ) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 10) (read: SMAF Sound Decorator/SSD-123-j/Doc/SSD_UM_Ver123.txt, page 22).
- Meta-event LED/VS designation: GL-MA3/5 meta event FFH 7FH 14H 43H 02H 00H 04H dd...dd (16 bytes, one per channel 1-16): 0 = VS off, LED off; 1 = VS off, LED on; 2 = VS on, LED off; 3 = VS on, LED on (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 22).
- The manual does not say how the dB offset is applied in the file (e.g. to which controller). Open point.

#### Message Box (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 23)

Shows state, input/output file info, errors. Errors and warnings are each displayed up to 10; the 11th and later of each are not displayed.

#### Preference dialog (Option > Preference) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 23)

| Item | Setting | Effect |
|---|---|---|
| 1 Contents Information A | clear on close | when a file is closed, entered contents information is reset to initial state; CODE TYPE is kept |
| 1 Contents Information B | hold | information is held while the application runs; reset at application exit; CODE TYPE is kept |
| 2 MA-2: SMF Filter C | enable | SMF Filter on (MA-2 mode only) |
| 2 MA-2: SMF Filter D | disable | SMF Filter off (MA-2 mode only) |

### Exact rules the manual states

Taken from the Contents Authoring Guidelines, which define what SSD accepts and how it converts.

#### Common to all targets

- SMF Format 0 or 1; MIDI channels 1-16 usable (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 5) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 7).
- Tempo: SMF tempo is reflected; tempo changes are supported; if no tempo is given SSD assumes quarter note = 120 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 5) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 7). GL-MA2 section 2.4 also says "Tempo cannot be changed once the data is converted into the ringing melody contents for MA-2" next to "It supports a tempo change in music" (contradictory sentence as printed) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 5).
- GL-MA3/5: valid Set Tempo range 5BH 8DH 80H (quarter = 10) to 00H EAH 60H (quarter = 1000) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 7). (Byte values as printed; 0x5B8D80 = 6,000,000 us/quarter = 10 BPM, 0x00EA60 = 60,000 us = 1000 BPM, measured: arithmetic.)
- Meta events kept by the converter: 0x01 Text, 0x02 Copyright, 0x07 Cue Point, 0x2F End of Track, 0x51 Tempo, 0x58 Beat; all other meta events deleted ("Converter deleted: Meta Event is not supported.") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26).
- Cue Point START (FFH 07H 05H 53 54 41 52 54) and STOP (FFH 07H 04H 53 54 4F 50) set play start and stop; START is placed at or before the first Note On, STOP after the last Note Off; must be a pair; START must precede STOP (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 16) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 20). On repeat playback the play returns from STOP to START, so control data (bank, program, volume, pan) placed before START is not executed again; put such control data after START, or repeat it before STOP (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 16). GL-MA3/5: control messages placed after START are re-read on repeat (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 20); "Reset All Controller" should be placed before the Start Point (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 17).
- Total length after conversion must exceed 20 ms, else error (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 26); Inadequate-playtime error range: 20 ms or shorter, or 2,000,000 ms or more (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 27).
- Text meta event (FFH 01H) with an "XFln" language-specific XF Information Header gives Song Title, Lyrics/Lyricist, Composer, Arranger, Performer, Programmer; converted into Contents Info chunk (MA-2) or Optional Data chunk (MA-3/5). Items are separated by an 8-bit colon ":"; language code L1 (Latin 1), JP (Shift-JIS), KR (EUC-KR); line feed in song name by "/"; family and given name divided by a space, several persons by "/"; control symbols "(", "[", "/" of the XF header are not interpreted by phones, SSD outputs them as characters (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 15) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 20) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 21) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 19) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 27) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 28).
- Copyright meta event (FFH 02H) goes to Copyright of the Contents Info chunk (MA-2) / Optional Data chunk (MA-3/5) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 15) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 19).
- Drum channel Program Change may not be sent mid-song; Bank Select MSB/LSB not after first Note On (errors listed below).
- Event density limit (MA-3/MA-5 guideline, and error messages for all): average 500 Byte/s, momentary maximum 1000 Byte/s; sizes: Note 6 bytes, Program Change 2, Control Change 3, Pitch Bend 3, SysEx = data bytes + 2 (F0, F7); data above the limits "cannot be saved" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 26) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26).
- Voice count limit: used voices must be under 128 (error "The Number of voices must be under 128.") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 27).
- Gate time 1-16511 units; actual gate = value x time base; SSD fixes the time base at 4 ms for MA-2, giving a maximum of 66.044 s; gate shorter than the time base is extended, longer than 16511 cut to 16511 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 17) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 25).

#### MA-2 specific (GL-MA2)

Usable MIDI events (Table 2; any others warn) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 6):

| Event | Form |
|---|---|
| Channel Reserve (SSD specific) | BnH 37H ssH |
| Bank Select | BnH 00H mmH (MSB), BnH 20H llH (LSB) |
| Program Change | CnH ppH |
| Channel Volume | BnH 07H vvH |
| Modulation (vibrato) | BnH 01H vvH |
| Channel Pan | BnH 0AH vvH |
| Note Off | 8nH kkH vvH |
| Note On | 9nH kkH vvH |
| Data Entry | BnH 06H mmH (MSB), BnH 26H llH (LSB) |
| RPN | BnH 64H aaH (LSB), BnH 65H bbH (MSB) |
| Pitch Bend | EnH llH mmH |
| Tempo | FFH 51H 03H aaH bbH ccH |
| Text | FFH 01H llH ddH...ddH |
| Copyright | FFH 02H llH ddH |
| Cue Point | FFH 07H 05H "START"; FFH 07H 04H "STOP" |

- Channel Reserve (control change 55) must be at the start (1:1:0) of each used MIDI channel; a warning is issued when absent. ss range 1 to 15 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 7) (revision history: range corrected to "1 to 15" and the description of 0 deleted (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 3); the English body still says "If <number of channels to reserve> is set to 0, this MIDI channel is ignored", the Japanese body does not contain that sentence (read: SMAF Sound Decorator/SSD-123-j/Doc/SSD_GL_MA2_120.txt, page 8)). Normal channel: number of MA-2 channels allocated, usually the maximum simultaneous notes of that MIDI channel; more than needed helps long-release voices; ss = 1 gives monophonic mode (slurs possible), 2 or more gives polyphonic mode (no slur). Drum channel: number of distinct drum voices used (e.g. Notes 33, 40, 42, 46 gives ss = 4), even if never simultaneous. Example: 4 channels on MIDI channel 1 = B0H 37H 04H (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 7). Sum of reserves over 16 gives error "Channel Reserve must be under 17" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 28).
- Bank Select: normal voice MSB 122 (7AH), LSB 0; drum voice MSB 123 (7BH), LSB 0; must be followed by Program Change (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 8). SSD maps MSB 124 to 122 and 125 to 123 so MA-3/5 SMF can be used (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 9).
- Program Change: normal 0-127, drum 0; must follow Bank Select at the head of each channel; changes during sounding are not accepted; prohibited mid-song on drum channels (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 9).
- Note numbers: normal voice 13-108 (0DH-6CH); drum voice 24-84 (18H-54H); Note Off velocity ignored (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 12).
- Note On velocity 1-127 is converted to MA-2 Expression messages inserted before the note, following the dB table below; velocity 0 = Note Off; unchanged converted values produce no Expression event; many velocity changes enlarge the file; a small first velocity can click because Expression starts at 127; avoid rapid velocity swings (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 13).
- Channel Volume (CC7): default vv 96-99 (-4.34 dB) per the table; values below have steps (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 10).
- Modulation (CC1): MA-2 recognizes only five levels; vv 0 turns vibrato off for all operators; 1-31 as the voice defines; 32-63 adds +1 to the voice's vibrato DVB value; 64-95 adds +2; 96-127 adds +3; result capped at +3; only some voices respond (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 11).
- Pan (CC10): center 64; usable during Note On; table below (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 12).
- Data Entry/RPN: only RPN 0:0 pitch bend sensitivity; Data Entry MSB 0-24 (00H-18H), LSB ignored; initial 2/0; RPN MSB/LSB must be 0 and set before Data Entry (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 14).
- Pitch Bend: range set by Data Entry MSB; "significantly increases the size of the data", especially with Channel Reserve of 2 or more because bend data is also inserted for the other channels (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 14). Notes on a LED/vibration channel that use Pitch Bend do not light/blink the LED (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 19).
- LED/VIB sync in MA-2: one SMF channel each, chosen in Mixer; when that channel has Channel Reserve 2 or more its notes are spread over the same number of MA-2 channels and only the specific notes get the sync flag; with reserve 1 all notes sync (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 17). Phone-side modes: mode 1 LED lit during gate time; mode 2 LED blinks at a selectable frequency of 4, 8, 12, 16 or 18 Hz; depends on the phone (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 19). Channel chosen should have notes throughout the piece.
- Slur only in monophonic mode (Channel Reserve 1): Note On of a different note before the previous Note Off; overlap at least 1 gate time unit; not possible on drum channels (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 18).
- Cautions: Program Change while a previous note's release still sounds can give unintended sound, insert after decay; consecutive similar events (volume, pan, modulation, program change) on a silent channel do nothing but add data (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 19).
- Ticks per time base (time base 4 ms) vs tempo: 20 and 30 BPM = 1 tick; 40 to 60 = 2; 70 to 90 = 3; 100 and 110 = 4; as printed: 20:1, 30:1, 40:2, 50:2, 60:2, 70:3, 80:3, 90:3, 100:4, 110:4, 120:4, 130:5, 140:5, 150:5, 160:6, 170:6, 180:6, 190:7, 200:7 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 22) (pairing reconstructed from the flattened two-column table).

MA-2 volume table (Channel Volume vv, and Note On velocity vv; same dB values) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 10) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 13):

| vv | dB | vv | dB |
|---|---|---|---|
| 0-3 (velocity 1-3) | -inf | 64-67 | -11.11 |
| 4-7 | -47.95 | 68-71 | -10.10 |
| 8-11 | -42.49 | 72-75 | -9.14 |
| 12-15 (printed "12~14") | -37.10 | 76-79 | -8.25 |
| 16-19 | -33.00 | 80-83 | -7.38 |
| 20-23 | -29.67 | 84-87 | -6.56 |
| 24-27 | -26.91 | 88-91 | -5.79 |
| 28-31 | -24.49 | 92-95 | -5.04 |
| 32-35 | -22.38 | 96-99 | -4.34 (marked default for channel volume) |
| 36-39 | -20.51 | 100-103 | -3.63 |
| 40-43 | -18.82 | 104-107 | -2.98 |
| 44-47 | -17.27 | 108-111 | -2.34 |
| 48-51 | -15.84 | 112-115 | -1.71 |
| 52-55 | -14.53 | 116-119 | -1.13 |
| 56-59 | -13.31 | 120-123 | -0.56 |
| 60-63 | -12.19 | 124-127 | 0 |

MA-2 pan table (dB per side) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 12):

| vv | L dB | R dB | vv | L dB | R dB |
|---|---|---|---|---|---|
| 0-1 | 0 | -inf | 71 | -4.5 | -3.0 |
| 2 | 0 | -37.5 | 72-80 | -4.5 | -1.5 |
| 3 | 0 | -31.5 | 81-88 | -6.0 | -1.5 |
| 4 | 0 | -28.5 | 89-94 | -7.5 | -1.5 |
| 5 | 0 | -25.5 | 95 | -7.5 | 0 |
| 6 | 0 | -24.0 | 96-100 | -9.0 | 0 |
| 7 | 0 | -22.5 | 101-104 | -10.5 | 0 |
| 8 | 0 | -21.0 | 105-108 | -12.0 | 0 |
| 9-10 | 0 | -19.5 | 109-111 | -13.5 | 0 |
| 11-12 | 0 | -18 | 112-113 | -15.0 | 0 |
| 13-14 | 0 | -16.5 | 114-115 | -16.5 | 0 |
| 15-16 | 0 | -15.0 | 116-117 | -18.0 | 0 |
| 17-19 | 0 | -13.5 | 118-119 | -19.5 | 0 |
| 20-23 | 0 | -12.0 | 120 | -21.0 | 0 |
| 24-27 | 0 | -10.5 | 121 | -22.5 | 0 |
| 28-32 | 0 | -9.0 | 122 | -24.0 | 0 |
| 33 | 0 | -7.5 | 123 | -25.5 | 0 |
| 34-39 | -1.5 | -7.5 | 124 | -28.5 | 0 |
| 40-47 | -1.5 | -6.0 | 125 | -31.5 | 0 |
| 48-56 | -1.5 | -4.5 | 126 | -37.5 | 0 |
| 57 | -3.0 | -4.5 | 127 | -inf | 0 |
| 58-70 | -3.0 | -3.0 | | | |

(The English pan table header does not say which end is left; row 0 shows R = -inf, so vv 0 is hard left as in MIDI, inferred.)

#### MA-3 / MA-5 specific (GL-MA3/5)

Differences MA-3 vs MA-5 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 6):

| Topic | MA-3 | MA-5 |
|---|---|---|
| Velocity curve | 20 log(vel/127) | 40 log(vel/127) (wider dynamic range) |
| Hold1 (damper) at same timing as Note Off (duration 0) | - | do not place; playback may not reflect it; avoid when the same SMF is used for both |
| Poly-Mode On (BnH 7FH 00H) | valid | ignored |
| Mono-Mode On limit of maximum simultaneous polyphony | contents exceeding the polyphony in a Mono-Mode-On channel cannot be converted (error) | no such limit |
| Several Note On at same timing in a Mono-Mode-On channel | do not place; latter note sounds but volume may not reach Total Level | no such limit |
| Polyphony (FM + WT) | 16 + 8 = 24 | 16 + 16 = 32 |

Usable events (Table 3; SSD "ignores other than these events"; a note event is mandatory) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 9): Note On/Off, Program Change, Bank Select (MSB/LSB), Modulation Depth, Channel Volume, Panpot, Expression, Hold1, Data Entry, RPN, All Sound Off, Reset All Controller, All Note Off, Mono-Mode-On, Poly-Mode-On (MA-3 only), Pitch Bend, Tempo, Text, Copyright, Cue Point, XF Cue Point (FFH 7FH 04H 43H 7BH 02H rr), Channel status (FFH 7FH 14H 43H 02H 00H 04H dd..), Master Volume (F0H 7FH 7FH 04H 01H ll mm F7H), User event (F0H 43H 79H 06H 7FH 10H dd F7H).

| Event | Range / default | Rule |
|---|---|---|
| Note On 9nH kk vv | kk 0-114 (A 440 Hz = 69); vv 0 = Note Off | same-key same-channel simultaneous notes are tied into one; later of 2+ simultaneous notes is delayed about 115 us (output level can drop for same note at same time) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 10) |
| Note Off 8nH | kk 0-114; velocity ignored | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 10) |
| Program Change | 0-127, initial 0 | place right after bank select at channel head; mid-song Program Change not accepted; list numbers start at 1 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 11) |
| Bank Select | MSB/LSB 0-127, initial 0/0 | Table 4 mapping (as UM 3.8.2); 14-bit values: MSB 124 LSB 0..9 = 15872..15881; MSB 125 LSB 0 = 16000; previous program stays until next Program Change; latest bank select wins; normal bank channels accept key control, drum bank channels do not (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 12) |
| Modulation (CC1) | initial 0 | vibrato depth multiple of the per-voice depth: 0 off; 1-31 x1; 32-63 x2; 64-95 x4; 96-127 x8 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 13) |
| Channel Volume (CC7) | initial 100 | Gain[dB] = 20*log(vv^2 / 127^2) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 13) |
| Panpot (CC10) | initial 64 | recommended: Left gain = 20*log(cos(pi/2 * vv/127)) dB, Right gain = 20*log(sin(pi/2 * vv/127)) dB (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 14) |
| Expression (CC11) | initial 127 | Exp[dB] = 20*log(vv^2 / 127^2); for musical expression, whereas Channel Volume is for mix-down (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 14) |
| Hold1 (CC64) | initial 0 | off 0-63, on 64-127 (printed "0 to 127" in the on case, typo) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 15) |
| Data Entry | 0/0 initial | for RPN value (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 15) |
| RPN | initial 127/127 (null) | parameter select |
| Pitch Bend Sensitivity (RPN 0:0) | MSB 0-24 semitones, LSB fixed 0 (cents), initial 2/0 | (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 16) |
| Pitch Bend | 14-bit, center 0/64 (LSB/MSB), initial center | default range +-2 semitones (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 18) |
| All Sound Off BnH 78H 00H | | mutes immediately |
| Reset All Controller BnH 79H 00H | | Modulation 0, Expression 127, Hold1 0, RPN LSB/MSB 127 (NULL), Pitch Bend MSB 64 / LSB 0, Key Velocity 64; Program change, bank select, channel volume, pan not reset (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 17) |
| All Note Off BnH 7BH 00H | | turns off sounding voices of the channel |
| Mono-Mode On BnH 7EH 01H | | only valid before the first note; in-song mode change prohibited; poly notes slurred (legato); retrigger possible if first note silenced by DVA; if two or more Note On at same timing the last is kept, others deleted (also for drum/stream PCM channels) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 18) |
| Poly-Mode On BnH 7FH 00H | | MA-3 only; before first note (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 18) |
| Master Volume (Universal RT SysEx F0 7F id 04 01 ll mm F7) | initial 100 (64H) | final stage volume; ll ignored; Gain[dB] = 20*log(data^2/127^2) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 23) |
| User event (F0 43 79 06 7F 10 dd F7) | dd 0-15 (16 kinds) | interrupt position for Java/game; does not affect play; at least 100 ms between user events (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 24) |
| XF Cue Point FFH 7FH 04H 43H 7BH 02H rr | | rehearsal marks converted to SMAF Phrase List; place between START and STOP (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 21) |

Rehearsal mark to Phrase List mapping (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 21): Intro to Introduction (PI); Ending to Ending (PE); A to Melody A (PA); B to Melody B (PB); C to Bridge (PS); D to Interlude (PK); E to Refrain (PR). Appendix: rr = 0yyyxxxx, low 4 bits 0 Intro, 1 Ending, 2 Fill-in, 3 A, 4 B ... 15 M; upper 3 bits 0-7 variation (1 = A', 2 = A'') (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 29).

Other rules (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 8) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 25) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 26):
- Channel attribute: normal or drum, switched by bank select; with no bank select, channel 10 is drum and the others normal.
- Time base: no restriction; SSD converts time base and tempo to "time per tick" events.
- Do not place a note at the same time as a volume change (Master Volume, Channel Volume, Expression, Pan): noise or lost attack; leave at least 22 ms after the volume message; same for a short gap between Start Point and first Note On on repeat.
- Vibration/LED: use on channels that are not always sounding, ideally a track with only chosen notes (e.g. hi-hat); short gate times or short gaps may hide the effect (motor response); check on a real phone.
- Key control status "OFF" for a channel when: only bank select MSB 125 exists and a Program Change follows; or on channel 10 no bank select MSB 124 (or 122) exists; or the channel has no note events. Such channels are judged as drum / stream PCM channels. Other channels are "unspecified" (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 26).
- RAM size limit: converting fails if the voices that use RAM exceed the MA-3/MA-5 RAM size; avoid by choosing voices that do not use RAM (see drum map "RA"/"P") (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 26).
- Pitch notation of voices marked in the voice list: *1 50 cent per half-tone, #69 = F#4; *2 50 cent, #69 = A2; *3 50 cent, #69 = C#4; *4 50 cent; *5 20 cent; *6 5 cent; *7 10 cent per half-tone; Pch# 116 to 128 voices marked * are treated as drum tones for key control judgement; P = PCM voice (only Pch# 118) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 32).
- Drum map: only voices marked "@" respond to Key Off; "RA" = voice uses RAM; exclusive allocation (one cuts the other) for notes 42/44/46, 71/72, 73/74, 78/79, 80/81 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 33). Revision 1.2.1: notes 29, 38, 40 of CYBER changed to voices that use RAM (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 4).

### Command line

None. The manual describes a GUI only and documents no command-line switches (open point for batch use).

### Limits and error messages

Message-box display of warnings and errors is capped at 10 each (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 23).

#### Warnings (Message Box, SMF Filter / converter; these repair the data and continue) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 25) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26)

| No. | Message | What the filter does |
|---|---|---|
| 1 | Save the changed data? | (dialog) on closing unsaved; YES opens Save As |
| 2 | Overlapping notes were tied Automatically. | same channel and same note overlap is tied |
| 3 | More than one note message found on the same duration in a mono mode channel. Only the last note message will be accepted. | only the last note is output |
| 4 | SMF Filter modified: Gate Time is too short. | gate shorter than time base extended to time base |
| 5 | SMF Filter modified: Gate Time is too long. | gate above 16511 cut to 16511 |
| 6 | SMF Filter added: Note On has no corresponding Note Off. | Note Off added at the latest position of data |
| 7 | SMF Filter deleted: Note number is out of range on drum channel. | notes 0-23 and 85-127 deleted |
| 8 | SMF Filter deleted: Notes are overlapped on drum channel. | same-key overlapping notes and notes exceeding the Channel Reserve deleted |
| 9 | SMF Filter deleted: Note number is out of range on normal channel. | notes 0-12 and 109-127 deleted |
| 10 | SMF Filter deleted: Notes are overlapped on normal channel. | same-key overlaps deleted |
| 11 | SMF Filter deleted: Note Off has no corresponding Note On. | Note Off deleted |
| 12 | SMF Filter deleted: After Touch (Key Pressure) is not supported. | polyphonic key pressure deleted |
| 13 | SMF Filter modified: Pitch Bend Sensitivity is out of range. | values above 24 set to 24 |
| 14 | ...Data Entry MSB is not specified for Pitch Bend Sensitivity. | unrelated Data Entry MSB deleted |
| 15 | ...Data Entry LSB is not specified for Pitch Bend Sensitivity. | unrelated Data Entry LSB deleted |
| 16 / 17 | ...NRPN LSB / MSB is not supported. | deleted |
| 18 / 19 | ...RPN LSB / MSB must be 0. | RPN unrelated to pitch bend sensitivity deleted |
| 20 | ...Channel Reserve is specified more than once. | 2nd and later deleted |
| 21 | ...Control Change is not supported. | invalid control change deleted |
| 22 | ...Same Program Change is repeated on normal channel. | repeats deleted |
| 23 | ...After Touch (Channel Pressure) is not supported. | deleted |
| 24 | ...Pitch Bend is not supported on drum channel. | deleted |
| 25 | ...System Exclusive Message is not supported. | deleted (in the MA-2 flow; the MA-3/5 guideline does use Master Volume and User event SysEx) |
| 26 | SMF Filter added: Channel Reserve is not specified. | Channel Reserve added |
| 27 | ...Channel Reserve is not equal to the number of assigned tones. | reserve corrected |
| 28 / 29 | ...START / STOP is specified more than once. | 2nd and later deleted |
| 30 | Converter deleted: Meta Event is not supported. | keeps only 0x01, 0x02, 0x07, 0x2F, 0x51, 0x58 |
| 31 | ...Program Change has no corresponding note message. | deleted |
| 32 | ...Assigned Normal note count exceeded the Channel Reserve. | reserve corrected |
| 33 | ...Program Change is specified in between Note On and Note Off on normal channel. | sounding voice set to Note Off at the Program Change |
| 34 | Close currently opened SMF? | (dialog) |

The SMF Filter is only present in MA-2 mode (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 14).

#### Errors (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 26) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 27) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 28)

Errors 1-4 and 53 may appear in a dialog; the rest are shown in the Message Box (columns marked in manual). In the English manual the explanation column for errors 26 to 52 is shifted by one row against the message column; the Japanese manual has the correct pairing, used below (read: SMAF Sound Decorator/SSD-123-j/Doc/SSD_UM_Ver123.txt, page 27) (read: SMAF Sound Decorator/SSD-123-j/Doc/SSD_UM_Ver123.txt, page 28).

| No. | Message | Meaning |
|---|---|---|
| 1 | Only one file can be opened at a time. | several files dropped |
| 2 | Extension is not ".mid"/".mmf" | wrong input extension |
| 3 | Can not find DLL. | required DLL missing next to SSD.exe; reinstall |
| 4 | DLL is invalid. | wrong DLL or arguments, perhaps old version; reinstall |
| 5 / 6 | Can not open / ... SsdDefMA3_16.vm3 file (is invalid) | MA-3/5 voice file missing / invalid |
| 7 / 8 | Can not open / ... SsdDefMA2.vma file (is invalid) | MA-2 voice file missing / invalid |
| 9 | Input file is not SMF. | header or track chunk ID wrong |
| 10 | SMF is invalid. | file size, header or track chunk size wrong |
| 11 | Format of SMF is not supported. | only Format 0 and 1 |
| 12 | No note message in SMF. | |
| 13 | Tempo of SMF is not supported. | time-code time division |
| 14 / 15 | Input file is not SMAF file. / SMAF file is invalid. | |
| 16 / 17 | Contents Class / Contents Type of SMAF file is not supported. | |
| 18 | Mono mode is used and the maximum number of simultaneous notes is exceeded. | MA-3 Mono-On rule |
| 19 | Max Event Density must be under 1000byte/s. | |
| 20 | Average Event Density must be under 500 byte/s. | |
| 21 | Can not assign voices. The Number of voices must be under 128. | |
| 22 | RAM size overflow. | RAM voices exceed MA-3/MA-5 RAM |
| 23 | Inadequate SMAF file playtime. | 20 ms or shorter, or 2,000,000 ms or more |
| - | Buffer overflow was happened. | codes 0xF1001112, 0xF1001216, 0xF1001412, 0x31000101, 0x31000105, 0x31000201, 0x31000205, 0x51000101, 0x51000105, 0x51000201, 0x51000205; SMF may be too big |
| - | Internal error. SMAF conversion was failed. | 0xF1F00003, 0x31000103, 0x31000203, 0x51000103, 0x51000203; restart |
| - | Internal error. File generation was failed. | 0x31000100, 0x31000200, 0x51000100, 0x51000200 |
| - | Can not convert a file to SMAF. Un-supported file format. | 0x31000102, 0x31000202, 0x51000102, 0x51000202 |
| 24 | Can not convert SMF to SMAF. Convert Error='Error Code' | un-defined event; codes 0x31000104, 0x31000204, 0x51000104, 0x51000204 |
| 25 | Can not play file. Player Error='Error Code' | codes 0xF1001501, 0xF1001503, 0xF1001505; restart |
| 26 | Not enough Memory. | memory allocation failed; increase system memory |
| 27 | MidiCh n: Control Change is not supported. | invalid control change used |
| 28 | MidiCh n: Can not assign a normal tone. | registered voices exceed 16; reduce Program Changes on normal channel |
| 29 | MidiCh n: Can not assign a drum tone. | exceeds 16; reduce note count on drum channel |
| 30 | MidiCh n: Channel Reserve is not specified. | |
| 31 | MidiCh n: Program Change is not specified. | |
| 32 | MidiCh n: Data Entry is out of range. | pitch bend sensitivity must be 0-24 |
| 33 | MidiCh n: Pitch Bend is not supported on drum channel. | |
| 34 | MidiCh n: After Touch is not supported. | poly and channel pressure |
| 35 | MidiCh n: Program Change is specified incorrectly on drum channel. | no mid-song or multiple Program Changes on drum channel |
| 36 / 37 | MidiCh n: Bank Select MSB / LSB is specified incorrectly on drum channel. | not after first Note On |
| 38 | MidiCh n: Channel Reserve is specified more than once. | |
| 39 | MidiCh n: Channel Reserve is not equal to the number of assigned drum tones. | |
| 40 / 41 | MidiCh n: RPN LSB / MSB is not specified. | set RPN LSB / MSB = 0 before Data Entry MSB |
| 42 / 43 | MidiCh n: RPN LSB / MSB must be 0. | only 0x00 (pitch bend sensitivity) |
| 44 | MidiCh n: Program Change is specified incorrectly on normal channel. | not after first Note On nor during a note |
| 45 | MidiCh n: Gate Time is 0. | |
| 46 | MidiCh n: Gate Time is too long. | over 66.044 s |
| 47 | MidiCh n: Notes are overlapped. | same key same channel |
| 48 | MidiCh n: Assigned note count exceeded the Channel Reserve. | delete note or set reserve again |
| 49 | MidiCh n: Note number is out of range on normal channel. | use 13-108 |
| 50 | MidiCh n: Note number is out of range on drum channel. | use 24-84 |
| 51 | START / STOP is specified incorrectly. | START must be before STOP |
| 52 | Note On has no corresponding Note Off. | |
| 53 | File Pass (sic) File Access Error. | cannot access the file (dialog) |
| 54 | Can not assign tones. Channel Reserve must be under 17. | |

Codes appear to be grouped by prefix 0x31 / 0x51 / 0xF1 (0x31 and 0x51 repeat the same last digits; likely MA-3 and MA-5 converter), inferred, not stated.

### Differences between variants and versions

- SSD revision history (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_UM_V123_e.txt, page 4): 1.0.0 2003/12/05 first release; 1.1.0 2004/1/23 MA-2 support; 1.1.1 2004/5/20 text added to chapter 2.2; 1.2.0 2004/8/30 reorganised, sections 2.2, 3.7 (MA-2 Voice Setting), 3.11 (Preference), 4.6 (Notice) added, messages changed; 1.2.1 2004/12/8 error message added; 1.2.2 2005/5/11 Preference description corrected; 1.2.3 2007/11/30 Windows Vista added.
- GL-MA2 history: 1.0.0 2004/01/22; 1.2.0 2004/08/31 Text and Copyright events added, Channel Reserve range corrected to 1-15, Bank Select table updated, XF header added (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 3). GL-MA3/5 history: 1.0.0 2004/02/03; 1.2.0 2004/08/16 Text/Copyright added, notes on same-key notes, bank select 14-bit table, Mono-mode note, Poly mode value corrected, XF header; 1.2.1 2004/11/22 CYBER drum notes 29, 38, 40 changed to RAM voices (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 4).
- MA-2 vs MA-3/5: see tables above (Channel Reserve exists only for MA-2; MA-3/5 uses Expression, Hold1, Master Volume, Mono/Poly mode; MA-2 supports Velocity as Expression, vibrato in 5 levels, one LED and one VIB channel only, no master volume change, no EDIT copy flag).
- English vs Japanese manuals: Japanese gives the correct error table pairing; the English MA-2 guideline keeps the "reserve 0" sentence; Japanese MICROCOMPUTER description differs (see voice-set table); other content matched on the parts compared (UM sections 3.2-3.11, 4.x, GL MA-2 3.1, GL MA-3/5 5.x).

### Voice list (from the guidelines)

Voice sets and prefixes: MA-3/MA-5 set prefixes St- (STANDARD), Br- (BRIGHT), Bi- (BITTER), Re- (REFLECT), Cy- (CYBER); MA-2 prefixes Ba- (BASIC), Lu- (LUMINOUS), Ac- (ACID), Mi- (MICROCOMPUTER), Di- (DIGITAL). Within each chip every set has the same 128 normal voices (GM order, Pch# 1-128, bank MSB 124 for MA-3/5 and 122 for MA-2, LSB 0) and 61 drum voices (Note# 24-84, bank MSB 125 / 123, Pch# 1 as displayed). Names below omit the prefix; small spelling differences between sets exist in the source (e.g. "Alto Sax" with a space in some sets, "Hat Closed" for ACID note 42) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 30) (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 23).

| Pch# (1-128) | MA-3/MA-5 STANDARD name (prefix St-) | MA-2 BASIC name (prefix Ba-) |
|---|---|---|
| 1 | GrandPno | GrandPno |
| 2 | BritePno | BritePno |
| 3 | E.GrandP | E.GrandP |
| 4 | HnkyTonk | HnkyTonk |
| 5 | E.Piano1 | E.Piano1 |
| 6 | E.Piano2 | E.Piano2 |
| 7 | Harpsi. | Harpsi |
| 8 | Clavi. | Clavi |
| 9 | Celesta | Celesta |
| 10 | Glocken | Glocken |
| 11 | MusicBox | MusicBox |
| 12 | Vibes | Vibes |
| 13 | Marimba | Marimba |
| 14 | Xylophon | Xylophon |
| 15 | TubulBel | TubulBel |
| 16 | Dulcimer | Dulcimer |
| 17 | DrawOrgn | DrawOrgn |
| 18 | PercOrgn | PercOrgn |
| 19 | RockOrgn | RockOrgn |
| 20 | ChrchOrg | ChrchOrg |
| 21 | ReedOrgn | ReedOrgn |
| 22 | Acordion | Acordion |
| 23 | Harmnica | Harmnica |
| 24 | TangoAcd | TangoAcd |
| 25 | NylonGtr | NylonGtr |
| 26 | SteelGtr | SteelGtr |
| 27 | Jazz Gtr | Jazz Gtr |
| 28 | CleanGtr | CleanGtr |
| 29 | Mute.Gtr | Mute.Gtr |
| 30 | Ovrdrive | Ovrdrive |
| 31 | Dist.Gtr | Dist.Gtr |
| 32 | GtrHarmo | GtrHarmo |
| 33 | Aco.Bass | Aco.Bass |
| 34 | FngrBass | FngrBass |
| 35 | PickBass | PickBass |
| 36 | Fretless | Fretless |
| 37 | SlapBas1 | SlapBas1 |
| 38 | SlapBas2 | SlapBas2 |
| 39 | SynBass1 | SynBass1 |
| 40 | SynBass2 | SynBass2 |
| 41 | Violin | Violin |
| 42 | Viola | Viola |
| 43 | Cello | Cello |
| 44 | ContraBs | Contrabs |
| 45 | Trem.Str | Trem.Str |
| 46 | Pizz.Str | Pizz.Str |
| 47 | Harp | Harp |
| 48 | Timpani | Timpani |
| 49 | Strings1 | Strings1 |
| 50 | Strings2 | Strings2 |
| 51 | Syn.Str1 | Syn.Str1 |
| 52 | Syn.Str2 | Syn.Str2 |
| 53 | ChoirAah | ChoirAah |
| 54 | VoiceOoh | VoiceOoh |
| 55 | SynVoice | SynVoice |
| 56 | Orch.Hit | Orch.Hit |
| 57 | Trumpet | Trumpet |
| 58 | Trombone | Trombone |
| 59 | Tuba | Tuba |
| 60 | Mute.Trp | Mute.Trp |
| 61 | Fr.Horn | Fr.Horn |
| 62 | BrasSect | BrasSect |
| 63 | SynBras1 | SynBras1 |
| 64 | SynBras2 | SynBras2 |
| 65 | SprnoSax | SprnoSax |
| 66 | Alto Sax | AltoSax |
| 67 | TenorSax | TenorSax |
| 68 | Bari.Sax | Bari.Sax |
| 69 | Oboe | Oboe |
| 70 | Eng.Horn | Eng.Horn |
| 71 | Bassoon | Bassoon |
| 72 | Clarinet | Clarinet |
| 73 | Piccolo | Piccolo |
| 74 | Flute | Flute |
| 75 | Recorder | Recorder |
| 76 | PanFlute | PanFlute |
| 77 | Bottle | Bottle |
| 78 | Shakhchi | Shakhchi |
| 79 | Whistle | Whistle |
| 80 | Ocarina | Ocarina |
| 81 | SquareLd | SquareLd |
| 82 | Saw.Lead | Saw.Lead |
| 83 | CaliopLd | CaliopLd |
| 84 | ChiffLd | ChiffLd |
| 85 | CharanLd | CharanLd |
| 86 | Voice Ld | VoiceLd |
| 87 | Fifth Ld | FifthLd |
| 88 | Bass &Ld | Bass&Ld |
| 89 | NewAgePd | NewAgePd |
| 90 | Warm Pad | WarmPad |
| 91 | PolySyPd | PolySyPd |
| 92 | ChoirPad | ChoirPad |
| 93 | BowedPad | BowedPad |
| 94 | MetalPad | MetalPad |
| 95 | Halo Pad | HaloPad |
| 96 | SweepPad | SweepPad |
| 97 | Rain | Rain |
| 98 | SoundTrk | SoundTrk |
| 99 | Crystal | Crystal |
| 100 | Atmosphr | Atmosphr |
| 101 | Bright | Bright |
| 102 | Goblins | Goblins |
| 103 | Echoes | Echoes |
| 104 | Sci-Fi | Sci-Fi |
| 105 | Sitar | Sitar |
| 106 | Banjo | Banjo |
| 107 | Shamisen | Shamisen |
| 108 | Koto | Koto |
| 109 | Kalimba | Kalimba |
| 110 | Bagpipe | Bagpipe |
| 111 | Fiddle | Fiddle |
| 112 | Shanai | Shanai |
| 113 | TnklBell | TnklBell |
| 114 | Agogo | Agogo |
| 115 | SteelDrm | SteelDrm |
| 116 | WoodBlok | WoodBlok |
| 117 | TaikoDrm | TaikoDrm |
| 118 | MelodTom | MelodTom |
| 119 | Syn.Drum | Syn.Drum |
| 120 | RevCymbl | RevCymbl |
| 121 | FretNoiz | FretNoiz |
| 122 | BrthNoiz | BrthNoiz |
| 123 | Seashore | Seashore |
| 124 | Tweet | Tweet |
| 125 | Telphone | Telphone |
| 126 | Helicptr | Helicptr |
| 127 | Applause | Applause |
| 128 | Gunshot | Gunshot |

Drum voices (names of the STANDARD and BASIC sets). Type columns come from the VLD-MA3 voice map (P = PCM voice, F4 = FM 4-operator voice); the guideline marks RAM-using voices "RA" but its extracted text does not give a complete per-set mark list (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 33) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 9) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 10):

| Note# | MA-3/MA-5 STANDARD name | MA-2 BASIC name | MA-3 library type St/Br/Bi/Re | MA-3 library type Cy |
|---|---|---|---|---|
| 24 | Seq Click H | SeqClick H | F4 | F4 |
| 25 | Brush Tap | Brush Tap | F4 | F4 |
| 26 | Brush Swirl | Brush Swirl L | F4 | F4 |
| 27 | Brush Slap | Brush Slap | F4 | F4 |
| 28 | BrushTapSwirl | Brush Swirl H | F4 | F4 |
| 29 | Snare Roll | Snare Roll | F4 | P (PCM) |
| 30 | Castanet | Castanet | F4 | F4 |
| 31 | Snare L | Snare L | P (PCM) | P (PCM) |
| 32 | Sticks | Sticks | F4 | F4 |
| 33 | Bass Drum L | Bass Drum L | P (PCM) | F4 |
| 34 | Open Rim Shot | Open Rim Shot | P (PCM) | F4 |
| 35 | Bass Drum M | Bass Drum M | P (PCM) | F4 |
| 36 | Bass Drum H | Bass Drum H | P (PCM) | F4 |
| 37 | ClosedRimShot | ClosedRimShot | F4 | F4 |
| 38 | Snare M | Snare M | P (PCM) | P (PCM) |
| 39 | Hand Clap | Hand Clap | P (PCM) | P (PCM) |
| 40 | Snare H | Snare H | P (PCM) | P (PCM) |
| 41 | Floor Tom L | Floor Tom L | P (PCM) | P (PCM) |
| 42 | Hi-Hat Closed | Hi-Hat Closed | P (PCM) | P (PCM) |
| 43 | Floor Tom H | Floor Tom H | P (PCM) | P (PCM) |
| 44 | Hi-Hat Pedal | Hi-Hat Pedal | P (PCM) | P (PCM) |
| 45 | Low Tom | Low Tom | P (PCM) | P (PCM) |
| 46 | Hi-Hat Open | Hi-Hat Open | P (PCM) | P (PCM) |
| 47 | Mid Tom L | Mid Tom L | P (PCM) | P (PCM) |
| 48 | Mid Tom H | Mid Tom H | P (PCM) | P (PCM) |
| 49 | CrashCymbal 1 | CrashCymbal 1 | P (PCM) | P (PCM) |
| 50 | High Tom | High Tom | P (PCM) | P (PCM) |
| 51 | Ride Cymbal 1 | Ride Cymbal 1 | P (PCM) | P (PCM) |
| 52 | ChineseCymbal | ChineseCymbal | P (PCM) | P (PCM) |
| 53 | RideCymbalCup | RideCymbalCup | F4 | F4 |
| 54 | Tambourine | Tambourine | P (PCM) | F4 |
| 55 | Splash Cymbal | Splash Cymbal | P (PCM) | P (PCM) |
| 56 | Cowbell | Cowbell | P (PCM) | F4 |
| 57 | CrashCymbal 2 | CrashCymbal 2 | P (PCM) | P (PCM) |
| 58 | Vibraslap | Vibraslap | F4 | P (PCM) |
| 59 | Ride Cymbal 2 | Ride Cymbal 2 | P (PCM) | P (PCM) |
| 60 | Bongo H | Bongo H | P (PCM) | F4 |
| 61 | Bongo L | Bongo L | P (PCM) | F4 |
| 62 | Conga H Mute | Conga H Mute | P (PCM) | F4 |
| 63 | Conga H Open | Conga H Open | P (PCM) | F4 |
| 64 | Conga L | Conga L | P (PCM) | F4 |
| 65 | Timbale H | Timbale H | P (PCM) | F4 |
| 66 | Timbale L | Timbale L | P (PCM) | F4 |
| 67 | Agogo H | Agogo H | F4 | F4 |
| 68 | Agogo L | Agogo L | F4 | F4 |
| 69 | Cabasa | Cabasa | F4 | F4 |
| 70 | Maracas | Maracas | F4 | F4 |
| 71 | SambaWhistleH | SambaWhistleH | F4 | F4 |
| 72 | SambaWhistleL | SambaWhistleL | F4 | F4 |
| 73 | Guiro Short | Guiro Short | F4 | F4 |
| 74 | Guiro Long | Guiro Long | P (PCM) | F4 |
| 75 | Claves | Claves | F4 | F4 |
| 76 | Wood Block H | Wood Block H Lu-Wood Block H Ac-Wood Block H Mi-Wood Block H | F4 | F4 |
| 77 | Wood Block L | Wood Block L | F4 | F4 |
| 78 | Cuica Mute | Cuica Mute | F4 | F4 |
| 79 | Cuica Open | Cuica Open | F4 | F4 |
| 80 | Triangle Mute | Triangle Mute | F4 | F4 |
| 81 | Triangle Open | Triangle Open | F4 | F4 |
| 82 | Shaker | Shaker | F4 | F4 |
| 83 | Jingle Bells | Jingle Bell | F4 | F4 |
| 84 | Bell Tree | Bell Tree | F4 | F4 |

### Open points

- File layout of the .mmf produced (chunks, how Channel Reserve / bank numbers / volume offsets are written) is not described in these manuals.
- How the Mixer dB offsets are written into the file (Channel Volume, Expression or a gain event) is not stated.
- CODE TYPE choices and field length limits in SSD Contents Information are not listed in the SSD manual.
- No command line, no batch mode, no settings file are mentioned.
- Exact RAM sizes of MA-3 and MA-5 and the RAM cost per voice are not given ("RAM size limit" only).
- The MA-3/MA-5 guideline gives pan formulas as "recommended"; whether SSD itself applies them (it only writes the MIDI value) is not stated.
- Which of the two LED channel rules ("latest" or "youngest") applies is not decided by the manuals.

---

## Wave Sound Decorator (WSD)

Documented: English manual Version 1.1.0 (2005/10/19) (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 1); Japanese manual Version 1.1.2 (2010/2/8, program folder "v1.12") (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 1); Sample Type Spec Sheet (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1).

### Purpose

WSD is an application for MA-2/MA-3/MA-5/MA-7 mobile terminals that play SMAF. It contains a "PCM-to-SMAF conversion function" and a "simplified waveform editing function" (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 2).

Recommended environment (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 2) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 2):

| | English 1.1.0 | Japanese 1.1.2 |
|---|---|---|
| OS | Windows XP, Windows 2000 | Windows XP, Windows Vista, Windows 7 (2000 removed) |
| CPU | Pentium 4 2.0 GHz or faster or compatible | Pentium 4 2.0 GHz or compatible; recommended Pentium 4 2.4 GHz equivalent or more |
| Memory | 256 MB or more | 256 MB or more; recommended 1 GB or more |
| Disk | 40 MB or more | 40 MB or more |

Install: run Setup.exe, choose folder, Next, Confirm Installation Next, Close; shortcut on desktop and start menu (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 4). In 1.1.2, on Vista/Windows 7 a User Account Control dialog may appear before the setup wizard; click Yes (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 4).

### Inputs and outputs

| | Value |
|---|---|
| Input file | WAV (uncompressed PCM) [*.wav], AIFF [*.aif, *.aiff] (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 4) |
| Input bit depth | 8 bit or 16 bit |
| Input channels | Mono or Stereo |
| Input sampling frequency | 4 kHz to 48 kHz (the WSD can play files of 4-48 kHz) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1) |
| Output file | SMAF [*.mmf] |

Output conditions per SMAF format (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 4) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1):

| Output format | Channels | Sampling frequency | Max play time (error 9) |
|---|---|---|---|
| SMAF/MA-2 | Mono | 4 kHz or 8 kHz | 66040 ms |
| SMAF/MA-3 | Mono | 4 kHz to 16 kHz | 2097151 ms |
| SMAF/MA-5 | Mono | 4 kHz to 24 kHz | 2097151 ms |
| SMAF/MA-5 | Stereo | 4 kHz to 12 kHz | 2097151 ms |
| SMAF/MA-7 | Mono | 4 kHz to 48 kHz | 2097151 ms |
| SMAF/MA-7 | Stereo | 4 kHz to 24 kHz | 2097151 ms |

- "WAVE-to-SMAF conversion beyond the following ranges cannot be supported" (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 4).
- Spec sheet footnote: "Mono to Stereo conversion is not possible" (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1). The MA-2 and MA-3 rows are mono only; the error list states "MA-2/3 -> Mono, MA-5/7 -> Mono/Stereo" (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 14).
- Output bit depth of the SMAF PCM data is not stated (open point). The tool saves with the "present settings" and shows a file-size estimate (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 11).
- Stereo waveform view: upper level L, lower level R (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 5).

### Functions and settings

Main window (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 5): 1 Title Bar (application name "WSD" and loaded file; system icon with Minimize, Maximize/Undo, Close buttons (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 7); system menu Restore (R), Move (M), Size (S), Minimize (N), Maximize (X), Close (C) Alt+F4); 2 Menu Bar; 3 Tool Bar; 4 Waveform View; 5 Status Bar. Start from Start > Programs > YAMAHA > WSD or the desktop shortcut (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 6).

Work flow (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 6): start WSD; open WAV/AIFF by File > Open or drag and drop onto the window; set target selection box and Sample Type to the target content spec; waveform appears (one level mono, two levels stereo); edit with the menu (Normalize, Trimming, Fade In, Fade Out, Sample Type); a part can be selected with the mouse (status bar shows its info); the selected part can only be played, not saved, so to save it use select range, Trimming, then Save; save as SMAF (*.mmf).

File menu (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 8):

| Item | Shortcut | Function |
|---|---|---|
| Open... | Ctrl+O | opens file dialog; WAV(PCM) [*.wav] or AIFF [*.aif, *.aiff] |
| Save | Ctrl+S | converts the loaded file to SMAF and saves it |
| Save As... | - | dialog, converts to SMAF and saves under chosen name |
| Exit | - | quits; a save confirmation dialog appears if edited and unsaved |

Edit menu (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 8):

| Item | Shortcut | Function |
|---|---|---|
| Select All | Ctrl+A | selects the whole waveform |
| Normalize | - | scales the waveform in amplitude so that the maximum sample within the selected range becomes 0 dB (100%); view is updated |
| Trimming | - | deletes everything outside the selected range; the remaining range is displayed maximized |
| Fade In | - | start of selected range 0%, end 100% (volume gradually increases) |
| Fade Out | - | start 100%, end 0% |
| Sample Type... | - | opens the Sample Type dialog |

The manual does not state the fade curve shape (linear or other) or whether Normalize on a selection scales the whole file; open points. Illustration page shows the four functions with range selection by mouse (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 9).

View menu: Zoom In, Zoom Out (one step of waveform magnification on the time axis) (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 10). Help menu: Sample Type Spec Sheet... (shows the PDF), About WSD... (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 10).

Tool bar (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 10):

| No. | Control | Function |
|---|---|---|
| 1 | Target Selection Combo Box | chooses SMAF output type: MA-2 / MA-3 / MA-5 / MA-7 |
| 2 | Open button | opens WAV/AIFF |
| 3 | Save button | saves as SMAF (*.mmf) |
| 4 | Zoom In | magnify time axis by one step |
| 5 | Zoom Out | reduce by one step |
| 6 | Play | converts the displayed wave to SMAF and plays it; if a part is selected only that part plays |
| 7 | Stop | stops playback |
| 8 | Information | opens the Contents Information dialog |

Status bar (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 11): 1 starting position of selected range (time); 2 end position; 3 selected range length (start to end); 4 estimated size of the resulting SMAF in KB (1 KB = 1024 bytes), shown only when the file can be saved as SMAF; 5 sample type (sampling frequency, bit depth, channels). Waveform view (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 11): waveform, level (time) scale (called horizontal scale in the Japanese manual), vertical (amplitude) scale, playback cursor.

Sample Type dialog (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 12):

| No. | Control | Value / meaning |
|---|---|---|
| 1 | Resample On/Off | checkbox; enables re-sampling |
| 2 | Resample combo box | target frequency, only lower than the loaded wave's frequency: 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000, 4000 Hz (Japanese: this full list is for 48 kHz input) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 13) |
| 3 | Convert to Mono On/Off | checkbox; stereo to mono; mixing L 50% + R 50% |

Note: repeated re-sampling lowers sound quality. Resampling algorithm and any dither are not described. 44100 and 32000 were added in the 1.1.0 revision (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 3).

Contents Information dialog (Information button) (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 13):

| No. | Field | Meaning |
|---|---|---|
| 1 | Copy Status | Edit / Save / Trans.: checked = enabled, unchecked = disabled. MA-3/5/7: Edit, Save, Trans. settable; MA-2: only Save and Trans. |
| 2 | Code Type | character code of the contents information: Shift-JIS, Latin-1, EUC-KR, UTF-8 |
| 3 | Vender Name | text |
| 4 | Carrier Name | text |
| 5 | Category Name | text |
| 6 | Song Title | text |
| 7 | Artist Name | text |
| 8 | Lyricist | text |
| 9 | Composer | text |
| 10 | Arranger | text |
| 11 | Copyright | text |
| 12 | Management Group | text |
| 13 | Management Info. | text |
| 14 | Creation Date | text |
| 15 | Revision Date | text |

About WSD dialog shows version info (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 12).

### Exact rules the manual states

- Frequency, channel and play-time limits per target as in the table above and error list.
- Stereo to mono: L 50% + R 50% (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 12). Mono to stereo is not possible (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1).
- Normalize target 0 dB (100%) relative to the maximum sample within the selection (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 8).
- Fade In 0% to 100%, Fade Out 100% to 0% across the selection (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 8).
- A loaded wave shorter than or equal to 20 ms is rejected (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 14).
- Not converted / not supported: compressed WAV (ADPCM, MP3), bit depths other than 8/16, channel counts other than 1/2, frequencies outside 4-48 kHz, frequencies outside the target's range (no automatic resampling on save; the user must resample in the Sample Type dialog) (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 14) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 5).
- The manual does not state how the PCM is encoded inside the SMAF (e.g. ADPCM vs PCM chunk type), bit depth in the SMAF, or loop handling.

### Command line

None documented.

### Limits and error messages (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 14)

| No. | Message | Cause |
|---|---|---|
| 1 | Cannot open WAV / AIFF file | file access error; read not permitted or file in use |
| 2 | Extension is not .wav / .aif / aiff | other file type or wrong extension |
| 3 | Filename length exceeds limit | absolute path of the file to load (drop, Open dialog) or of the save target (Save As) exceeds the character limit (limit value not stated) |
| 4 | Audio format not supported | neither WAV(PCM) nor AIFF; broken data; WAV other than PCM (ADPCM, MP3) |
| 5 | Sampling Frequency not supported | frequency outside 4-48 kHz input, or save at a frequency the target does not support (MA-2 4000/8000 Hz; MA-3 4000-16000; MA-5 4000-24000 mono, 4000-12000 stereo; MA-7 4000-48000 mono, 4000-24000 stereo) |
| 6 | Bits per sample not supported | not 8 or 16 bit |
| 7 | Channel count not supported | not 1 or 2 channels, or save with unsupported channels (MA-2/3 mono; MA-5/7 mono or stereo) |
| 8 | Inadequate playback time | file of 20 ms or shorter |
| 9 | Playback time exceeds limit | saving beyond MA-2 66040 ms or MA-3/5/7 2097151 ms |
| 10 | Cannot save SMAF file | file access error: same-name file read-only, folder not writable, disk full |
| 11 | Cannot open Sample Type Spec Sheet | WSD_SampleTypeSpecSheet.pdf missing or no PDF viewer |
| 12 | Cannot Load DLL | M7_EmuSmw7.dll (English 1.1.0) / M7_EmuSmw.dll (Japanese 1.1.2) or M7_EmuHw.dll cannot be loaded (playback emulation libraries) |
| 13 (1.1.2 only) | Application is already running. | WSD is already started; multiple instances are not allowed (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 15) |

Also: the English 1.1.0 revision removed the confirmation message for a sampling frequency that cannot be played (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 3).

### Differences between variants and versions

| Item | 1.0.0 (2005/1/20, per EN history) | 1.1.0 (2005/10/19) | 1.1.2 (2010/2/8, JP) |
|---|---|---|---|
| Targets | MA-2, MA-3, MA-5 (implied) | MA-7 added (sections 2, 3.2, 3.3.3, 3.3.8, 4.1.1) | same |
| Resample list | without 44100, 32000 (implied) | 44100 and 32000 Hz added | same |
| Environment | Pentium III 800 MHz, 128 MB (implied) | Pentium 4 2.0 GHz, 256 MB | OS list: Windows 2000 removed, Vista and 7 added; UAC note added |
| Error list | not stated | 12 messages | 13th message (already running) added; DLL name M7_EmuSmw.dll |

The revision tables are flattened in the text, so which change belongs to which version row is ambiguous: the English table has a change block between the 1.0.0 row and the 1.1.0 row, the Japanese table puts the OS/UAC change block before the 1.1.2 row. The assignment above is a best reading, not certain.

Revision dates differ between manuals: the English history lists 1.0.0 as 2005/1/20, the Japanese history as 2004/12/23 (read: Wave Sound Decorator/WSD-110-e/Doc/WSD_UM_Ver110_e.txt, page 3) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 3). The Japanese 1.1.2 manual otherwise has the same functions as 1.1.0; only the above changes appear. The Japanese 1.1.2 Contents Information note says MA-3/5/7 can set Edit, Save, Trans., MA-2 only Save and Trans., identical to English (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_UM_Ver112.txt, page 14). The Installer folder of v1.12 contains a placeholder WSD_SampleTypeSpecSheet.txt whose content is "CAUTION !! This file is a dummy file." (measured: 60-byte text file); the real sheet content is the Doc copy WSD_SampleTypeSpecSheet_110.txt (version 1.1.0) (read: Wave Sound Decorator/Wave Sound Decorator v1.12/Doc/WSD_SampleTypeSpecSheet_110.txt, page 1).

### Open points

- Encoding of the PCM inside the SMAF (format, bit depth, compression), loop/start/end points and the SMAF chunk layout are not documented.
- Resampling filter and fade curve are not described.
- Maximum file path length for error 3 not given.
- Whether Normalize/Fade apply to the selection only or the whole file when a range is selected: the text says "selected range" for all three; behaviour with no selection is not described beyond Select All.
- Decorator voice library: none referenced; WSD adds no voices.

---

## Decorator voice libraries VLD-MA2 and VLD-MA3

### Purpose and contents

| | VLD-MA2 (Voice Library of Decorator for MA-2) | VLD-MA3 (Voice Library of Decorator for MA-3) |
|---|---|---|
| Document version | 1.0.1, 2005/2/10 (1.0.0 2004/9/10 first release; 1.0.1 only document version changed) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 3) | 1.0.0, 2004/9/1 (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 3) |
| Intended for | "MA-2 Authoring Tool" voice expansion | "MA-3 / MA-5 Authoring Tool" voice expansion |
| Relation to SSD | same voice data as MA-2 mode of SSD (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4) | same voice data as MA-3 mode and MA-5 mode of SSD (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 4) |
| Voice type | all FM 2-operator ("F2") (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 5) | FM 4-operator ("F4") plus PCM ("P"); usable only in FM16 mode (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 5) |
| Categories (voice sets) | 5: BASIC (standard), LUMINOUS (slightly bright, fine), ACID (well-trained), MICROCOMPUTER (TV-game sound, such as reverb), DIGITAL (cyber atmosphere) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 6) | 5: STANDARD (standard), BRIGHT (slightly bright, fine), BITTER (well-trained), REFLECT (echo such as reverb), CYBER (cyber atmosphere) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 6) |
| Voices per set | 128 normal (Pch# 1-128, "Pch Origin = 1") plus 61 drum notes 24-84 = 189 (measured: counted from the guideline voice lists; the VLD map shows the same layout) | same: 128 normal plus 61 drum = 189 |
| Total voices | 5 x 189 = 945 voice entries; the VLD-MA2 map text contains 945 "F2" tokens (measured: counted in the text) | 5 x 189 = 945 voice entries (calculated); PCM entries counted in the VLD-MA3 map: 33 drum voices in each of STANDARD, BRIGHT, BITTER, REFLECT, 21 in CYBER, plus Pch# 118 MelodTom as PCM in every set, i.e. 34 PCM voices per set for four sets and 22 for CYBER, 158 PCM entries total (measured: counted from the text map) |
| Bank | Normal Bank #122 (MSB 122, LSB 0), Drum Bank #123 (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 5) | Normal Bank #124, Drum Bank #125 (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 5) |
| File naming | files named "**NormalBank.vma" and "**DrumBank.vma" (** = set name, per the notes) | "**NormalBank.vm3" and "**DrumBank.vm3" |
| Names | prefix Ba-/Lu-/Ac-/Mi-/Di- plus the GM name | prefix St-/Br-/Bi-/Re-/Cy- plus the GM name |

### Usage and cautions

- The voice data are arranged according to the GM order, so load/import them to match the pieces to be created (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 4).
- Files are "Bank" unit data: they can be imported into any Bank slot of the authoring tool's Voice Map / Voice List window, and can be combined with self-made voices (see Authoring Tool user's manual) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 4).
- VLD-MA2: bank files cannot be imported with [Load (All)]; load each **NormalBank.vma only into Normal Bank (#122) and each **DrumBank.vma only into Drum Bank (#123); "When Bank differs, it cannot be loaded" (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 5).
- VLD-MA3: .vm3 voice list bank files cannot be imported with [Open Voice File] (all voice reading) of the File menu; load **NormalBank.vm3 only into Normal Bank (#124) and **DrumBank.vm3 only into Drum Bank (#125); usable only in FM16 mode because FM 4-operator voices are recorded; "You cannot open more than 128 of PCM voices (waveform data)" when importing into the Voice List window (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 5).
- The VLD-MA2 map in the English text lists drum notes 24-84 under bank MSB 123 and shows note row labels 13-23 and 85-91 without voice entries (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 9) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 10); the VLD-MA3 map likewise (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 9) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 10).
- Table symbols in the maps: F2 = FM 2-operator voice, F4 = FM 4-operator voice, P = PCM voice; the type letters are not explained in the library manuals, the meaning is taken from the guideline legends and the cautions above (inferred).
- Voice names, voice parameters and PCM sample data (sampling rate, bit depth, size) of the library are not in the text manuals; the manuals list only names and types. Sample format of the PCM voices: not stated (open point; the binary .vm3/.vma files, not these manuals, hold it).

### Voice map

The per-Pch# and per-note voice names are the same lists as in the SSD guideline voice list in the SSD section above (names of VLD-MA2 are the BASIC/LUMINOUS/ACID/MICROCOMPUTER/DIGITAL columns of GL-MA2 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA2_120_e.txt, page 23); names of VLD-MA3 are the STANDARD/BRIGHT/BITTER/REFLECT/CYBER columns of GL-MA3/5 (read: SMAF Sound Decorator/SSD-123-e/Doc/SSD_GL_MA3_MA5_121_e.txt, page 30)). Differences seen in the VLD spelling: VLD-MA2 has "Ba-Harpsi." and "Ba-Clavi." (with period) in BASIC but "Lu-Harpsi", "Lu-Clavi" in the other sets; Pch# 44 "Ba-ContraBs" against "Lu-Contrabs" (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 7). In the MA-3 library the PCM (type P) drum voices are those in the type columns of the drum table above. The guideline's RA (RAM) marks in the MA-3/5 guideline mostly coincide with P voices (RAM is used by PCM data), but the extracted guideline text marks fewer notes than the library map; trust the library map for the type and treat the RAM correspondence as inferred.

### Open points

- Number of bytes of each library file and the contents of the actual .vma/.vm3 files were not read here (manuals only).
- Voice parameters (operator settings) are not documented.

---

Scope: HV-Script Decorator (HVD), HV-Script language references (JP guide v1.0, HSK-MA5 know-how, JP 2.0.3, Global 1.0.0, Chinese 1.0.0), Becky! HV Plug-in, YAMAHA ADPCM ACM Driver, MidRadio (MCP-MA7). Source paths are relative to D:/GitHub/edifon-ref/text/ unless marked "yamaha/", which is relative to D:/GitHub/edifon-ref/yamaha/ (raw files, decoded as CP932 by me).

General caveat: the manuals are text extracts of PDFs. Screenshots and dialog images are missing from the text, so button captions that appear only inside screenshots are not recoverable (marked "image only"). The exact binary HV chunk format is covered elsewhere and is not repeated here.

---

## HV-Script Decorator (HVD)

### Purpose
- Application to create HV-Script (.hvs) text files. With an additional DLL it can also wrap the HV-Script in SMAF (.mmf) or MFi (.mld). It also converts a voice recording (.wav) plus its hiragana text into an HV-Script. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 4)
- HVD = "HV-Script Decorator", manual Ver. 1.2.1 (2006/02/02). Version history: 0.9.0 2003/11/28 new; 1.0.0 2003/12/03 release; 1.1.0 2004/04/20 SMAF (.mmf) and MFi (.mld) output, various new functions; 1.2.0 2004/07/20 Intonation Edit dialog and Wave To HV-Script; 1.2.1 2006/02/02 "Jump to site" menu changed. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 3)
- Part of the tool uses code marked "Copyright 1991 Lance Norskog And Sundry Contributors" (this is the SoX copyright line; the manual does not say SoX, I note only the text). (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 3)
- Operating environment: Windows 2000 or XP Japanese edition, Celeron 400 MHz or compatible, 64 MB RAM, 10 MB free disk. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 5)
- Setup: double-click Setup.exe in the installer. Start: double-click the EXE or its shortcut, or Run dialog or command prompt. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, pages 5-6)

### Inputs and outputs
| Item | Format / condition | Source |
|---|---|---|
| Input HV-Script | .hvs, text, Shift-JIS. Header "HV#J" (ASCII upper-case). Body: hiragana plus full-width symbols long vowel, tilde long vowel and space; phrase separators , . ? * (half-width) | (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 8) |
| Phrase separator requirement | Needed when the non-header text exceeds 100 bytes in total (full-width 2 bytes, half-width 1 byte) | (read: same, page 8) |
| Input audio | .wav, mono, 16-bit, sampling rate 16 kHz to 44.1 kHz. Can be opened in the Intonation Edit dialog or the Audio Convert dialog; drag and drop also accepted | (read: same, pages 19, 22, 24) |
| Recording | 16 bit, 44.1 kHz, mono; automatic normalize when the recording level is low | (read: same, page 23) |
| Output | Save dialog "file type": .hvs, .mmf (SMAF), .mld (MFi). ".hvs is always saved" along with the chosen format | (read: same, page 13) |
| Output .mmf / .mld | The HVD package (HVD-121-j) ships with SMAF (.mmf) samples; the HVD-N package (HVD-N-121-j) ships with MFi (.mld) samples. Release notes: HVD-j 1.1.0 outputs SMAF (.mmf) so MA-5 terminals without HVS playback can still play it; HVD-N 1.1.0 outputs MLD (.mld). Because the .hvs is always written too, HVD can reload and re-edit | (read: yamaha/HV-Script Decorator/HVD-121-j/Documents/HVD-121-j.txt and yamaha/HV-Script Decorator/HVD-N-121-j/Documents/HVD-N-121-j.txt, CP932) |
| Drag and drop | .hvs and .wav onto the Play dialog and the Intonation Edit dialog | (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, pages 9, 19, 27) |
| Files allowed to be opened per dialog | Play dialog: .hvs, .wav. Script Edit dialog: .hvs. Intonation Edit: .hvs, .wav. Audio Convert dialog: .wav | (read: same, page 27) |

### Functions and settings

#### Dialog flow (page 27)
Play dialog (hiragana input; opens .hvs/.wav) -> Script Edit dialog (prosody symbols and script editing; .hvs) and Intonation Edit dialog (pitch, volume, speed, text; .hvs/.wav) -> Audio Convert dialog (wav + input text; .wav) -> Segment Edit dialog (string to waveform, position, pitch). Voice quality and copyright info are edited from the edit dialogs. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 27)

#### 1. Play dialog (first dialog after start)
| Function | Behaviour | Source |
|---|---|---|
| Hiragana input | Only hiragana, long vowel (minus sign and tilde), and silence (space) can be typed. Typing shows the "stop-kun" (stop icon) button; hover turns it into "play-kun"; clicking plays. Pressing play deletes every character other than hiragana, long vowel, space. While playing the play icon glows; clicking again stops | (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, pages 6-7) |
| Exit | Exit button bottom right; right-click menu "Owaru" (end); taskbar icon right-click "Close" | (read: same, page 7) |
| Open file | Right-click menu "ファイルを開く..." (Open file), or drop a file. Only the body (hiragana, long vowel, space) is shown; prosody symbols are hidden in this dialog | (read: same, page 9) |
| Change voice | Right-click, "声を変える": choose one of 16 voice qualities | (read: same, page 9) |
| Change body text | Edit the shown hiragana; keeps the intonation, changes only the words. If the character count differs, playback can change prosody; warning shown on play | (read: same, pages 10, 32) |
| Save | Right-click "ファイルに保存する" | (read: same, page 10) |
| Edit | Right-click "編集する" then "スクリプトエディットダイアログ" or "イントネーションエディットダイアログ" | (read: same, page 10) |
| Clear all | Deletes the loaded HV-Script, returns to the state at start | (read: same, page 11) |
| About HVD | Right-click "About HVD" shows version dialog (image only) | (read: same, page 29) |
| Jump to site | Right-click "サイトにJUMP" (menu changed in 1.2.1; entries are image only) | (read: same, page 30) |

#### 2. Script Edit dialog
Opened via right-click, "編集する", "スクリプトエディットダイアログ". Inherits from the Play dialog: HV-Script body (including prosody symbols, without header), voice quality, playback volume. Shows all prosody symbols and control strings. (read: same, pages 12-13)

| Control | Behaviour | Source |
|---|---|---|
| Open button | Opens .hvs | (read: same, page 13) |
| Save button | Save dialog, file type chooses .hvs/.mmf/.mld; .hvs is always saved | (read: same, page 13) |
| OK | Asks confirmation: Yes = close and reflect to Play dialog; No = close, discard changes; Cancel = back to dialog | (read: same, page 14) |
| Cancel / title-bar close | Asks confirmation: OK = close and discard; Cancel = back | (read: same, page 14) |
| Play / Stop | Play first "forms" the HV-Script (optimize) then plays | (read: same, page 15) |
| Insert buttons | Insert a symbol at the text cursor | (read: same, page 15) |
| High/low accent, strong/weak accent, "早口" (fast talk), "*", "?" | The number box to the right is inserted together. If the number is 1, only "早口" inserts the number | (read: same, page 16) |
| "音量" (volume), music note (pitch), "発話長" (utterance length), "感情" (emotion), "声" (voice) | Pick a value from the drop-down, then press the button | (read: same, page 16) |
| "著作権情報" (copyright info) | Tick the check box, then press the button (field contents image only) | (read: same, page 16) |
| Absolute pitch check box | Checked: inserts absolute pitch (note letter); unchecked: relative pitch | (read: same, page 17) |
| Keep line breaks check box | Checked: line breaks are reflected in the HV-Script text | (read: same, page 17) |
| Insert phrase separator check box | Checked: when 100 BYTE run inside one phrase, a phrase separator is inserted automatically. Without it, over 100 bytes gives unexpected pronunciation | (read: same, page 17) |
| Loop playback check box | Loops playback | (read: same, page 17) |
| Base voice ("基本の声") | Reflected at the head of the HV-Script (K code) | (read: same, page 17) |
| Voice ("声") | Inserted at the cursor | (read: same, page 17) |
| Volume bar | Changes playback volume (range not stated) | (read: same, page 18) |
| Echo button | Select a part of the script (highlighted) and press Echo; an echo-processed HV-Script is inserted (the generation rule is not stated; see HSK-MA5 section for the hand technique with Vx and > x) | (read: same, page 18) |

#### 3. Intonation Edit dialog
Opened via right-click, "編集する", "イントネーションエディットダイアログ". Edits intonation and strength. Accepts .hvs and .wav drag and drop. (read: same, page 19)
| Element | Behaviour | Source |
|---|---|---|
| Pitch change graph | Red polyline; drag points up/down. CTRL+click selects a point, multiple selection allowed; CTRL+Up/Down arrow moves selected points; double-click on the graph outside a point selects the graph | (read: same, page 20) |
| Volume change graph | Green polyline; same operations | (read: same, page 20) |
| Utterance-length speed bar | Blue vertical bar; drag left/right to change pronunciation speed; unit 20 ms; later bars move together | (read: same, page 20) |
| Character display field | Blue boxed text box. Double-click opens the character edit dialog. CTRL+click selects; CTRL+Left/Right moves focus; CTRL+Enter opens the character edit dialog | (read: same, page 20) |
| "スピード" (Speed) | Speed at dialog start or .hvs load is the reference; relative change in the range -10 to +10 | (read: same, page 20) |
| Right-click "ひらがなを追加" (add hiragana) | Mouse must be off the vertical bar. Takes pitch, volume, speed, hiragana string of the phoneme mark right after the mouse position and inserts it in the area under the mouse | (read: same, page 21) |
| Right-click "ひらがなを変更" (change hiragana) | Mouse on a character field. Shows a dialog to change the hiragana | (read: same, page 21) |
| Right-click "ひらがなを削除" (delete hiragana) | Mouse on a character field. Deletes the selected phoneme mark | (read: same, page 21) |
| Base voice, Play, Stop, Volume slider, Loop playback check box, Copyright info | Same as in the Script Edit dialog | (read: same, page 21) |
| "録音" (Record) button | Opens the Audio Convert dialog (record, load wav, text entry) | (read: same, page 22) |
| Clear button | Clears the data under edit | (read: same, page 22) |
| Open button | Loads .hvs or .wav. wav conditions: mono, 16 kHz to 44.1 kHz, 16 bit. Loading wav opens the Audio Convert dialog. If an HV-Script already exists in the dialog, the wav is converted to hiragana and reflected | (read: same, page 22) |
| Save, OK, Cancel | Same as Script Edit dialog | (read: same, page 22) |

#### 4. Audio Convert dialog (wav to HV-Script)
Started from the Intonation Edit dialog by the Record button or by loading a wav. (read: same, page 23)
| Element | Behaviour | Source |
|---|---|---|
| Recording status: Play, Stop, Rec | Play recorded/loaded wav, stop, record. Recorded wav is 16 bit, 44.1 kHz, mono. Automatic normalize when level is low | (read: same, page 23) |
| Status display | Elapsed time during record/play; shows file name of recorded/loaded wav | (read: same, page 23) |
| "喋ってる言葉は" input area | Hiragana string matching the wav. Accepts hiragana, long vowel, silence (space), phrase separator symbols | (read: same, page 23) |
| Open | Loads wav (mono, 16-44.1 kHz, 16 bit) | (read: same, page 24) |
| OK | Takes the hiragana and wav, opens the Segment Edit dialog | (read: same, page 24) |
| Cancel | Discards hiragana and wav, closes dialog | (read: same, page 24) |

#### 5. Segment Edit dialog
Shows waveform with per-character segment positions. Started by OK in the Audio Convert dialog. (read: same, page 25)
| Element | Behaviour | Source |
|---|---|---|
| Segment position bar | Blue vertical bar; drag left/right; unit 20 ms; later bars move together | (read: same, page 25) |
| Character display field | CTRL+click selects, multiple allowed; the selected range is the partial playback range | (read: same, page 26) |
| Zoom in/out buttons | Horizontal axis of graph | (read: same, page 26) |
| Play, Stop, volume, loop playback | Plays the HV-Script | (read: same, page 26) |
| "オクターブ修正" (octave fix) | Raises/lowers pitch of the HV-Script in 1-octave steps. Not changed if a pitch string at the maximum octave already exists. Does not work in "speaking mode". Initial display "デフォルト" (default) | (read: same, page 26) |
| "ピッチ微調整" (pitch fine-tune) | Raises/lowers pitch in units of one high/low accent symbol; range -10 to +10; initial display 0 | (read: same, page 26) |
| "モード切替" (mode switch) | Mode at conversion to HV-Script. Speaking mode (initial): expressed only with high/low accent symbols. Singing mode: expressed with note (pitch) symbols and high/low accent symbols | (read: same, page 26) |
| "WAVE再生" | Plays the loaded wav | (read: same, page 26) |
| OK / Cancel | OK: converts, with edits, to HV-Script and returns to Intonation Edit dialog. Cancel: closes and returns to Audio Convert dialog | (read: same, page 26) |

### Exact rules the manual states
- Script body header must be HV#J and file is Shift-JIS text. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 8)
- One phrase (clause) is limited to 100 bytes; beyond that pronunciation is unexpected (HV-Script rule). "Insert phrase separator" auto-inserts a separator after a 100 byte run. (read: same, page 17)
- Script Edit dialog: if the script has no K (voice) symbol at the head, the tool inserts a K value on play/save/OK (warning "HV-Script に声質記号がないのでK 値を挿入します。"). (read: same, page 32)
- Intonation Edit speed granularity 20 ms; speed combo -10 to +10; segment bars 20 ms. (read: same, pages 20, 25)
- Sample hand-written example: "ちゃうねんて" plus accents gives "K0^ちゃ^5 う$2 ね$2 ん^3 て" as printed in the manual (the printed result is not identical to the instruction list: the manual says insert 1 before ち, 5 before う, 2 before ね, 2 before ん, 3 before て; the printed string is as quoted, treat as manual typo-level inconsistency). (read: same, page 28)
- Wave to HV-Script details (how pitch, volume, segment times are mapped to symbols) are NOT specified in the manual; only the dialogs are described.

### Command line
The manual states the tool can be started from "Run" and from the command prompt (read: same, page 6). No switches or arguments are documented.

### Limits and error messages
Messages are listed in Japanese; quoted briefly with meaning. (read: same, pages 31-32)
| Kind | Message (quoted) | Meaning / when |
|---|---|---|
| ERROR I/O | HV-Script のフォーマットが不正です。 | Reading .hvs: Optimize of HV-Script did not succeed |
| ERROR I/O | 有効な文字がありません。 | Reading .hvs with no valid pronounceable string |
| ERROR I/O | 拡張子が.hvs ではありません。またはファイルパスが長すぎます。 | Not a .hvs file, or file path is 260 bytes or longer |
| ERROR I/O | ファイルの読み込みに失敗しました。 | Unsupported-format .hvs or .wav |
| ERROR I/O | ファイルの保存に失敗しました。 | Failed saving .hvs, .mmf, .mld |
| ERROR I/O | HV-Script の長さが最大長を超えています。 | .hvs load or .hvs/.mmf/.mld save: HV-Script exceeds maximum byte count (value not given) |
| ERROR I/O | HV の再生時間が最大値を超えています。 | .mmf/.mld save: HV play time exceeds each format's maximum (values not given) |
| ERROR user | HV-Script のフォーマットが不正です。 | On play or save: Optimize failed |
| ERROR user | 一文節の長さが100 バイトを超えています。 | Script Edit play/save and "insert phrase separator" is unchecked |
| ERROR user | 有効な文字がありません。 | Play, save, graph edit in Intonation Edit, or hiragana input dialog got only invalid characters |
| ERROR user | データの再生に失敗しました。 | Play button, data could not be played |
| ERROR user | Wav ファイルの変換に失敗しました。 | Audio Convert OK: the wav cannot be converted |
| ERROR user | HV-Script の作成に失敗しました。 | Segment Edit play/OK: cannot convert to HV-Script |
| ERROR user | HV の再生時間が最大値を超えています。 | Intonation Edit graph edit: play time over maximum |
| ERROR user | これ以上変更できません。 | Intonation Edit speed combo: S value cannot change further |
| WARNING | 文字数が異なるため、再生が保証されません。 | Play dialog: number of characters in loaded HV-Script differs from dialog text |
| WARNING | HV-Script に声質記号がないのでK 値を挿入します。 | Script Edit: no K at head on play/save/OK |
| CONFIRM | 内容を破棄しますか？ (OK/Cancel) | Cancel pressed after unsaved edits, changing dialog or exiting |
| CONFIRM | HV-Script が保存されていません。保存しますか？ (Yes/No/Cancel) | Open another file with unsaved edit |
| CONFIRM | 内容を再生ダイアログに反映させますか？ (Yes/No/Cancel) | OK in Script Edit or Intonation Edit with unsaved edit |
| CONFIRM | 同名のファイルが存在します。上書きしますか？ (Yes/No) | Saving over an existing file |

### Differences between variants/versions
| Item | HVD-121-j | HVD-N-121-j |
|---|---|---|
| Installer folder | Installer (data1.cab, data2.cab 4,023,372 bytes) | Installer_N (data2.cab 4,009,269 bytes) |
| Container output | SMAF .mmf | MFi .mld |
| Samples | sample/smaf/ | sample/mld/ |
| Manual | HVD_UM_v121 (same in both; mentions both .mmf and .mld) | same PDF (222,204 bytes JP FG, 716,318 bytes UM) |
(read: yamaha/HV-Script Decorator listing, measured: file sizes; yamaha/HV-Script Decorator/HVD-N-121-j/Documents/HVD-N-121-j.txt)

### Files shipped under yamaha/HV-Script Decorator (measured: file listing, nothing executed)
| Path | Size (bytes) |
|---|---|
| HVD-121-j/Documents/HV-Script_FG_JP_v10.pdf | 222,204 |
| HVD-121-j/Documents/HVD-121-j.txt (release note) | 1,790 |
| HVD-121-j/Documents/HVD_UM_v121.pdf | 716,318 |
| HVD-121-j/Installer/ data1.cab 304,180; data1.hdr 11,626; data2.cab 4,023,372; engine32.cab 470,174; layout.bin 455; setup.exe 118,736; setup.ibt 390,503; setup.ini 473; setup.inx 202,691; links/links.html 4,380 and 8 banner images | InstallShield layout |
| HVD-N-121-j/Installer_N/ same set: data1.cab 304,176; data2.cab 4,009,269; setup.inx 202,689; setup.ini 472 | |
| HVD-N-121-j/Documents/HVD-N-121-j.txt | 1,771 |
Sample data (each variant has the same two sets; folders named by the song, file names in Shift-JIS, mojibake in the raw listing):
| Set | File | Bytes | Measured content |
|---|---|---|---|
| ちゃうねんて | 元ちゃうねんて(手入力でもOK).hvs | 16 | text "HV#J" + ちゃうねんて |
| | 完成ちゃうねんて.hvs | 121 | finished script, see below |
| | ちゃうねんて.wav | 74,410 | PCM (fmt 1), mono, 44100 Hz, 16 bit, 0.843 s (measured) |
| | 完成ちゃうねんて.mmf (smaf) / .mld (mld) | 368 / 351 | MMMD container / "melo" container (measured: first bytes) |
| ぼうずがびょうぶに... | 元...(手入力でもOK).hvs | 50 | "HV#J" + hiragana only |
| | 完成....hvs | 651 | finished script |
| | ....wav | 294,958 | PCM, mono, 44100 Hz, 16 bit, 3.344 s (measured) |
| | 完成....mmf / .mld | 933 / 915 | container |
Measured script of 完成ちゃうねんて.hvs (long vowel is stored as 0x817C full-width minus, shown here as "-W"): HV#JK2S61'<3ちゃ>4-W>3-W^2<8-W>2-WS56^>う>-W>-W-WS58<7ね$-W-W$>-W$2-W$>3ん$2>2-W$-W-W$-WS59,S57_7>19て^-W<18-W$2>3-W$3>-W  (measured: bytes of the file; hiragana bytes 0x82xx decoded by me). It shows the typical HVD output: K voice, S speed, accent symbols with numeric parameters, "," as a phrase separator (S59,S57 as a 1-silence trick), no W control. The .mmf holds the same script text at the end of the file followed by 2 bytes (measured: tail bytes; CRC assumed, not verified). The .mmf starts with "MMMD" with length 0x168, a CNTI chunk of 5 bytes (00 35 01 f8 00) and an OPDA chunk (measured).

### Open points
- Which exact DLL adds .mmf/.mld output (the manual says "dll を追加することで") is not stated; the installer packages contain engine32.cab (not unpacked by me).
- Max HV-Script byte length and max HV play time per format: not stated.
- Echo algorithm, Wave To HV-Script algorithm, and the 16 voice list in HVD are not given in the manual (voice list is in the HV-Script guide, below).
- Volume bar range, recording device selection, copyright info field contents: image only.
- Window and dialog screenshots are absent from the text.

---

## HV-Script (language reference, compact)

Sources: JP guide v1.0 "日本語HV-Script フォーマットガイド" (2003-12-16, shipped with HVD and Becky plug-in), HSK-MA5(J) know-how v1.0.0, Specification of Japanese HV-Script Format Ver. 2.0.3 (2003/12/24), HV-Script Global Format Ver. 1.0.0 (2003/12/24), Chinese HV-Script Format 1.0.0.0 (2004/02/13). The binary HV chunk is covered elsewhere; this section is the script text language only.

### Purpose
HV-Script is a text format for voice synthesis: synthesis string with prosody marks, voice settings, and messages to the playback application. Text input is for ease of user input. Composition: 4-byte ASCII Header plus Body written in the character code named by the header. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HV-Script_JP_203_e.txt, page 5; HV-Script/HV-Script_FG_JP_v10/HV-Script_FG_JP_v10.txt, page 4)

### Header and character code (the three variants)
| Variant | Header | Body code | Reading marks | Source |
|---|---|---|---|---|
| Japanese | HV#J (0x48 0x56 0x23 0x4A) | Shift-JIS | full-width hiragana | (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HV-Script_JP_203_e.txt, page 6) |
| Global | HV#G (G = 0x47) | ASCII | lower-case romaji | (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HV-Script_GL_100_e.txt, page 5) |
| Chinese | HV#C (C = 0x43) | ASCII (comments may use GB2312, Big5, ASCII) | PinYin string + tone digit 0-4, lower-case | (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HV-Script_CN_100_e.txt, pages 5-6) |

Global "G" is a tool-side distinction: it is converted to "J" (Japanese HV-Script) when played by middleware, and the voice string is converted to Shift-JIS hiragana. (read: ...HV-Script_GL_100_e.txt, page 5)
Case: Japanese treats upper/lower case and full/half width as equivalent. Global and Chinese distinguish case: lower-case for reading marks, upper-case for rhythm, control and event marks. (read: ...JP_203_e.txt, page 6; ...GL_100_e.txt, page 5; ...CN_100_e.txt, page 5)

### Body elements
Body = voice character string, rhythm marks, control strings, events, comments. (read: ...JP_203_e.txt, page 6)

#### Voice character string
| Element | Rule | Source |
|---|---|---|
| Reading mark (JP) | Full-width hiragana, input the pronounced sound (わたしは is written わたしわ). Voiced sounds must be one character (じ not し゛). Exception: う with dakuten mark U+309B-like code 0x814A; う゛ぁ -> ば, う゛ぃ -> び, う゛ぇ -> べ, う゛ぉ -> ぼ, other う゛ -> ぶ. Tables 10-12 list the allowed kana and Shift-JIS codes, including ぁぃぅぇぉ ゃゅょ っ ゎ ゐ ゑ and combinations (きゃ, しぇ, つぁ, てぃ, とぅ, ふぁ, うぃ, すぃ, ずぃ, づぃ, でぃ, どぅ etc.) | (read: ...JP_203_e.txt, pages 7, 17-18) |
| Reading mark (Global) | Lower-case ASCII romaji, kunrei system primarily, Hepburn also possible (hu recommended, fu possible). Tables 13-17 map roman to kana with byte counts (4 for kya-type, 2 for single kana). small kana: xa xi xu xe xo xya xyu xyo xtu xwa. ん = nn. va/vi/vu/ve/vo become ば/び/ぶ/べ/ぼ (not う゛ぁ) | (read: ...GL_100_e.txt, pages 6, 19-22) |
| Reading mark (Chinese) | PinYin syllable + tone number 0-4 (0 = light tone), e.g. ni2hao3ma0. Syllable tables 9-12; er-ized (r) input possible for syllables marked "*" in the tables; also syllables "yo" and "ng" in Table 12 | (read: ...CN_100_e.txt, pages 6, 17-19) |
| Long vowel | "ー" (fixed pitch) and "～" (vibrato pitch). Extends the previous reading mark; more repeats, longer. JP accepts several codes: ー 0x815B, － 0x815C, － 0x817C, ‐ 0x815D, half-width ｰ 0xB0 and -, ～ 0x8160 and ~ . Global/Chinese: "-" and "~". Global: reading mark before long vowel should be a vowel (a e i o u or nn) | (read: ...JP_203_e.txt, pages 7, 20; ...GL_100_e.txt, page 6) |
| Silence | Space; each consecutive space lengthens the silence. Global: reading mark before a silence should be a vowel | (read: same) |
| Phrase (clause) separators | JP: 、 ， 。 ． ？ ＊ (and half-width). "、" "，" force 1 silence unit, "。" "．" force 2. Global/Chinese: , = 1 silence, . = 2 silences, ? and * | (read: ...JP_203_e.txt, page 8; ...GL_100_e.txt, page 6) |
| "?" | Raises pitch and volume of the latest reading mark or long vowel (question); suffix 1-99 increases the amount (e.g. ?99); forces 2 silences; consecutive "?????" each end a clause, change amount same as one "?" but silence grows by count | (read: ...JP_203_e.txt, page 8) |
| "*" | Lowers pitch and volume of the latest reading mark or long vowel; suffix 1-99; forces 2 silences; consecutive works as "?" | (read: ...JP_203_e.txt, page 8) |
| Chinese "?" "*" | The pitch is not shifted by the tone mark of the reading mark | (read: ...CN_100_e.txt, page 8) |

Chinese tone pitch rules: tone number gives the pitch shift (Fig. 2: first, second, third, fourth tone contours; light tone 0 contour depends on the preceding tone, Fig. 3); after a Third Tone, a non-Third-Tone syllable in the same clause makes the third tone shift only its first half (half third tone with lowest pitch); the pitch value shifts to the height of the preceding syllable in a clause; if a height accent is attached to a reading mark or long vowel, the tone mark does not shift that mark's pitch; with long vowel the pitch shifts as much as its length. (read: ...CN_100_e.txt, page 6)

#### Rhythm marks
| Symbol(s) | Meaning | Source |
|---|---|---|
| ' | Raise pitch at onset (head of word) | (read: ...JP_203_e.txt, page 9) |
| ^ | Raise pitch gradually during pronunciation | same |
| _ | Lower pitch at onset | same |
| $ | Lower pitch gradually during pronunciation | same |
| < | Raise volume during pronunciation (0 to +0.5 over the char, per figure) | (read: ...JP_203_e.txt, page 10) |
| > | Lower volume during pronunciation | same |
| / | Clear pitch shift set by accent marks | same |
| = | Clear volume shift | same |
| & | Clear both | same |
| @ | (clause head) rises at 2nd reading mark, falls at last | (read: ...JP_203_e.txt, page 11) |
| ! | (clause head) falls at 2nd, rises at last | same |
| ; | (clause head) rises at 2nd | same |
| : | (clause head) falls at 2nd | same |
| + | (clause head) random pitch; height accents inside that clause are ignored | same |
Rules: an accent mark is written immediately before a reading mark or long vowel. The change accumulates until a clause punctuation mark or one of / = &. A height accent and a strength accent may both attach to one reading mark; if different height accents (or strength accents) are written the later wins; combining with clear marks is allowed ("'/" resets shift to 0 and then applies). Repeating a mark, or a number 1-99 after it ("'99"), enlarges the shift. When ? or * is effective on the next mark, the accent mark is skipped. The ' mark ramp is described in a figure as 0 to 0.16 time; horizontal axis 1 = the utterance length of each character. (read: ...JP_203_e.txt, pages 9-10; HV-Script/HV-Script_FG_JP_v10/HV-Script_FG_JP_v10.txt, page 8)
Becky plug-in manual: playback of a script with several kinds of height accent symbols before a single hiragana is not guaranteed. (read: Becky! HV Plugin/BeckyHVPlugin-100-j/Doc/BeckyHVPlugin_um100-j.txt, page 13)

#### Control strings and events (all variants)
| Mark | Syntax | Range (default) | Meaning, scaling | Source |
|---|---|---|---|---|
| Volume | V[n] | 1-5 (4) | V1 -24 dB, V2 -18, V3 -12, V4 -6, V5 0 dB. Effective from the next reading mark | (read: ...JP_203_e.txt, page 12) |
| Pitch | note letter C C# D D# E F F# G G# A A# B plus optional octave | octave 1-3 (2) | octave 1 = voice default -1 octave, 2 = default, 3 = default +1 octave; octave omitted = previous value; absent = voice default. Octave height adapted automatically to the voice | (read: ...JP_203_e.txt, pages 12-13) |
| Speed | S[n] | 0-99 (50) | each +1 shortens utterance length by a fixed amount; effective from next reading mark, long vowel, silence, clause mark. Placing S inside a long vowel run is not guaranteed in JP/Global (Chinese says it becomes effective from the next reading mark) | (read: ...JP_203_e.txt, page 13; ...CN_100_e.txt, page 13) |
| Utterance length unify | L[n] | 0-1 (0) | 0 = each reading mark its own length, 1 = same length. Inside long vowel not guaranteed (Chinese: effective from next reading mark) | (read: ...JP_203_e.txt, page 13) |
| Voice quality | K[n] default voice / X[n] extended voice | 0-15 (K0) | K0-K15 default voices (map below). X0-X15 extended voices must be set up beforehand | (read: ...JP_203_e.txt, page 14) |
| User event | U[n] | 0-9 | message to execute a user-specified event during playback | (read: ...JP_203_e.txt, page 14) |
| Accent degree | W[n] | 1-5 (3) | W1 1/6, W2 1/2, W3 1, W4 2, W5 5 times the height-accent and clause-rhythm change. W inside long vowel not guaranteed | (read: ...JP_203_e.txt, pages 14-15) |
| Comment | [text] | | text in [ ] ignored by playback. Cannot nest or be put inside a command (V[Volume]5 is invalid) | (read: ...JP_203_e.txt, page 15) |
Numeric values after K/V/S etc. may be half-width digits 0x30-0x39 or full-width digits (listed as 0xA3B0-0xA3B9, which is the EUC-style code printed in the table; the full-width Shift-JIS digits would be 0x824F-0x8258, this is a possible table error). (read: ...JP_203_e.txt, page 21)

Example from the spec: "HV#J@S54 おはよ^～＜、ございますU1。  お’＜げ_ん=きですか？  S56 きょ_おわ[...]V5s51 とっっっっ’ても,Ｓ54’い/いて$ん_き、です_ね。L1W5K4 そーですね―。" (read: ...JP_203_e.txt, page 16)

### Default voice map (K0-K15)
Identical in JP, Global and Chinese except noted. Columns: Name, base voice (m/w), pitch shift in cent, fixed pitch in Hz, prosodic volume (E = volume marks valid, U = ignored). (read: ...JP_203_e.txt, page 22)
| K | Name | Base | Pitch shift (cent) | Fixed pitch (Hz) | Prosodic volume | Description (JP spec) |
|---|---|---|---|---|---|---|
| 0 | Normal Man | m | 0 | - | E | Normal male |
| 1 | Normal Woman | w | 0 | - | E | Normal female |
| 2 | Onih-san | m | 0 | - | E | Fine male |
| 3 | Oneh-san | w | 300 | - | E | Soft female |
| 4 | Boy | w | 700 | - | E | Boy (Chinese spec: base m, 1200) |
| 5 | Girl | w | 1200 | - | E | Girl |
| 6 | Radio Voice Man | m | 100 | - | E | AM radio male |
| 7 | Radio Voice Woman | w | 300 | - | E | AM radio female |
| 8 | Hard-boiled | m | -1200 | - | E | Low male |
| 9 | Witch | m | 0 | - | E | Old witch |
| 10 | Hanazumari | m | 0 | - | E | Stuffy nose |
| 11 | Shitatarazu | m | 200 | - | E | Lisp |
| 12 | Water | m | 0 | - | E | Underwater |
| 13 | Martian | m | 0 | - | E | Vibrating alien |
| 14 | Robot | m | 0 | 80 | E | Robot, no intonation: pitch changes in the script are ignored, fixed 80 Hz |
| 15 | Synth | m | 1200 | - | E | Synthesizer |
Notes: no voice has prosodic volume U in this table. When a voice has fixed pitch, script pitch is ignored. When prosodic volume is U, strength accent and volume marks are ignored. The Chinese spec differs in K4 (m, 1200) and names the column "Basic Voice". The spec text says "[f] means a female" but the table uses "w". (read: ...JP_203_e.txt, page 22; ...CN_100_e.txt, page 23)

### Limits (as stated)
- Maximum 100 bytes in one clause between clause punctuation marks (Global spec 3.3): clause marks include ? and *; comments and the digits after ? * count toward the clause; consecutive clause marks are separate clauses; header excluded; long vowel and silence count as 2 bytes even in 1-byte form; newline counts 1 or 2 bytes; if the 100th byte is a lead byte of a full-width character or of a mark that carries digits or "#", the trailing bytes can load up to 105 bytes. Data over 0x7FFFFFFF bytes cannot play (the spec prints "214783547"). Byte counts follow the Japanese format; Global tables list byte counts (space 2, "-" 2, "~" 2, vowels 2, kya-type 4). (read: ...GL_100_e.txt, pages 14, 17-22)
- The Japanese 2.0.3 and Chinese specs have no "Playback Limitation" section; the 100-byte limit for Japanese comes from the HVD manual (page 8, 17), Becky plug-in error table (page 16) and HSK-MA5 page 7. (read: HV-Script Decorator/HVD-121-j/Documents/HVD_UM_v121.txt, page 8; Becky! HV Plugin/BeckyHVPlugin-100-j/Doc/BeckyHVPlugin_um100-j.txt, page 16; HV-Script/HSK-MA5-100-j/HSK-MA5(J).txt, page 7)
- Becky plug-in notes that a clause error can also come from 100 or more consecutive prosody marks. (read: Becky! HV Plugin/BeckyHVPlugin-100-j/Doc/BeckyHVPlugin_um100-j.txt, page 16)

### Differences between JP guide v1.0, JP 2.0.3, Global and Chinese
| Item | JP guide v1.0 (2003-12-16) | JP spec 2.0.3 | Global 1.0.0 | Chinese 1.0.0 |
|---|---|---|---|---|
| User event U[0-9] | Not described (only in the example "U1") | Section 3.2.4.2 | Section 3.2.4.2 | Section 3.2.4.2 |
| Letters in Table | K, L, S, V, W, X, A-G ... | adds U | adds U | adds U |
| 100-byte section | none | none | 3.3 Playback Limitation | none |
| Conversion rules | none | none | Global<->Japanese kana/romaji map | none |
| Reading marks | hiragana | hiragana | romaji | PinYin + tone |
| Extra marks | | | | "%" listed in Table 14 as "Rhythm of Clause" but not described in text (JP spec history says "%" was deleted in 2.0.1.2) |
| Table 9 voiced mark | 0x814A | 0x814A | n/a | n/a |
Global Table 11 as printed has apparent shifted rows (e.g. "," listed as Rhythm of clause, "+" as Clause punctuation); I treat this as a print error, not as a rule. (read: ...GL_100_e.txt, page 18)
The JP 2.0.3 revision list notes a copy typo in "2004.12.24" for 2.0.3 whose date is 2003/12/24 on the cover. (read: ...JP_203_e.txt, pages 1, 3)

### HSK-MA5(J) "HV-Script know-how" (version 1.0.0, 2003)
Tips (examples quoted from the slides): (read: HV-Script/HSK-MA5-100-j/HSK-MA5(J).txt, pages 2-10)
- First character: vary pitch slightly (e.g. ^2 or $2) for more human sound; compare "HV#Jこ^3んにちわ.", "HV#J^2こ^3んにちわ.", "HV#J$2こ^3んにちわ." (page 3)
- Use ^ and $ (gradual) for natural pitch change; ' and _ (immediate) sound robotic; if hard to hear, swap the symbol (page 4)
- Hard to hear: か, た, ぱ rows. Insert "S70 (space) Sxx": "HV#JS52わS70 S52^5たし." (page 5). Return to the original speed after the space.
- Hard "ご": put a small short ん before: "HV#JS52S70>20ん<20S52ご$5ーる." (page 6)
- Long scripts: 100-byte clause limit; use S70 plus a comma (comma makes one silence unit, S70 shortens it) then Sxx to return; a comma resets pitch and volume changes (< >). Example "HV#J...........えっちぶいすS70,S50くりぷと...." (page 7)
- Robot voice: K14 (ignores pitch), K8 low male (pitch valid): "HV#JK14はれたらいいねー." (page 8)
- Echo: repeat with V2, V1 etc. or >x: "HV#Jやっ_5ほー'5V2やっ_5ほー'5V1やっほー." (page 9)
- Emotion with W: W1 calm, W3 normal, W5 energetic: "HV#JW3こ^3>5ん<5ば>5ん<5わ." (page 10)

### Open points
- Physical mapping of cent/ms/Hz numbers to the synthesizer: pitch scaling for accent steps (per +1 how many cents), amount of < > per unit, S step size in ms, silence unit length: all not stated.
- Behaviour of unspecified combos (S/L/W inside long vowels): "not guaranteed".
- Extended voice (X) content: "must be set up beforehand", mechanism not described in these documents.
- The figures (pitch curves, "0.16", "0.5" in Fig. 2/3, shifts +2..-1 in Fig. 4) are only partly visible in text.

---

## Becky! HV Plug-in

### Purpose
Plug-in DLL for Becky! Internet Mail Ver.2 that adds HV-Script edit support and playback to the mail client; exchange mail with .hvs attachments between phones that play .hvs or between Becky instances with the plug-in. Manual Ver. 1.0.0 (2004/01/29). (read: Becky! HV Plugin/BeckyHVPlugin-100-j/Doc/BeckyHVPlugin_um100-j.txt, pages 2-3)

### Inputs and outputs
- Attachment: HV-Script file *.hvs (attached to the mail being composed, or read from a received mail). If several attachments exist, the first one is read/inserted. Attachment encoding must be Base64 ("添付ファイルのデコードに失敗しました。添付ファイルのエンコード方式をBase64 にしてください。"). The attachment file name is added automatically; when re-editing, a new differently-named file is attached and the old one should be removed by hand. (read: same, pages 10, 12, 16)
- The release note says: .hvs compatible phones play it automatically when the mail is opened; also can be registered as a ringtone-like "caller-specific incoming voice" (translation: "相手アドレス別の着信ボイスなどとして登録可能"); PC to PC possible. (read: yamaha/Becky! HV Plugin/BeckyHVPlugin-100-j/ReleaseNote/BeckyHVPlugin_rn-j.txt, CP932)
- Output of the script edit dialog when called from main window: file save dialog (.hvs). (read: ...BeckyHVPlugin_um100-j.txt, page 13)

### Functions and settings
| Menu item | Where it is added | Behaviour | Source |
|---|---|---|---|
| HV スクリプトの編集 (Edit HV-Script) | Compose window right-click menu; compose window menu bar Tools(T); main window menu bar Tools(T) | Opens the Script Edit dialog with the first attached .hvs loaded; empty dialog if no mail selected or no HV-Script attached | (read: same, page 10) |
| HV スクリプトの挿入 (Insert HV-Script) | Compose window right-click menu | Inserts the text of the attached .hvs at the cursor in the mail body (first attachment) | (read: same, page 10) |
| HV Plug-in について | Main window menu bar Help(H) | Version and copyright dialog | (read: same, page 10) |
Compose workflow: right-click in the body area -> "HV スクリプトの編集" -> type hiragana (example "えいちぶいすくりぷとぉー") -> choose voice and press Play (a voice symbol is auto-inserted at the head) -> OK -> confirm "Yes (Y)" and the .hvs is attached. Receive: right-click the received mail -> "HV スクリプトの編集" loads the attachment, press Play. (read: same, pages 7-9)

Script Edit dialog (same as HVD Script Edit; features): (read: same, pages 11-15)
- Open and Save buttons: standard file open and save-as dialogs.
- OK/Cancel behaviour depends on caller. From the compose window: confirmation, Yes = attach the HV-Script to the mail and close; No = discard and close; Cancel = back. From the main window: confirmation only if edited, Yes = file save dialog; No = discard; Cancel = back. Cancel button or title-bar close: OK = discard and close, Cancel = back.
- Play/Stop; an HV-Script optimize pass runs before play.
- Insert buttons: "早口", "*", "?" insert the number box value too (if the number is 1 only "早口" inserts the number); "音量", music note, "発話長", "感情" use a drop-down then the button; "著作権情報" with check box. There is no absolute-pitch, newline-keep, auto phrase separator, loop, echo or "声" insert button listed in this manual (the HVD manual lists them).
- Voice selection ("声質変更"): reflected at the head of the script. Volume bar changes playback volume.
- Example script in the manual: K2S52V5W5^は^し$る$は^し$る^そ$れ^そ$れK11C2S46 ぽD1 こF2 ぽG3L1 こ～. (read: same, page 11)

### Exact rules the manual states
- Needs Becky! Internet Mail Ver.2 installed beforehand; installer asks for the folder, default is Becky's default install folder; "RimArts" folder must be found if Becky is elsewhere. Becky must not be running when setup.exe is run. Uninstall via Control Panel "Add/Remove Programs". (read: same, pages 4-6)
- Environment: Windows 2000 or XP, Celeron 400 MHz, 64 MB, 10 MB free. (read: same, page 4)
- Optimize runs before play. (read: same, page 13)

### Command line
None (Becky plug-in). Setup is a Windows Installer package: setup.exe with setup.ini containing "[MSILoader] MSIFileName=BkHV.msi" (measured: setup.ini, 35 bytes). No switches documented.

### Limits and error messages (read: same, page 16)
| Message (quoted) | Cause and countermeasure |
|---|---|
| HV-Script に有効な文字列がありません。 | No hiragana in the script |
| HV-Script のフォーマットが不正です。 | Possibly 100 or more consecutive prosody marks |
| 一文節の長さが100 バイトを超えています。 | Insert a phrase separator so a clause is under 100 bytes |
| HV-Script ファイル(*.hvs)の読み込みに失敗しました。 | File read not permitted; check attribute |
| HV-Script ファイル(*.hvs)への書き込みに失敗しました。 | Read-only file of the same name, or folder write not allowed |
| 拡張子が.hvs ではありません。またはファイルパスが長すぎます。 | Extension is not .hvs or the absolute path is over the length limit |
| DLL の初期化でエラーが発生しました。 | Internal DLL init failed; restart Becky, else run the installer repair |
| 再生時に内部的なエラーが発生しました。 | Playback DLL internal error; same remedy |
| 添付ファイルの取得に失敗しました。 | Attachment decode failed; encode as Base64 |

### Differences between variants/versions
Single version 1.0.0 (2004/01/29). No variants. (read: same, page 2)

### Files shipped under yamaha/Becky! HV Plugin (measured: listing)
Doc/BeckyHVPlugin_um100-j.pdf 266,107; Doc/HV-Script_FG_JP_v10.pdf 81,097; Installer/BkHV.msi 926,208; InstMsiA.exe 1,511,680; InstMsiW.exe 1,509,632; setup.exe 83,717; setup.ini 35; ReleaseNote/BeckyHVPlugin_rn-j.txt 1,831. No sample or data files.

### Open points
- Which HV DLL(s) the MSI installs and the plug-in API version: not stated (MSI not opened).
- No note on Unicode or UTF-8 mails; mail charset for body insertion not stated.

---

## YAMAHA ADPCM ACM Driver

### Purpose
Audio Compression Manager (ACM) codec for the YAMAHA ADPCM format. After installing, ACM-aware software can convert PCM to YAMAHA ADPCM. Manual Ver.1.0.0 (2005/3/18). Recommended OS Windows 2000 / XP. (read: ADPCM ACM Driver/Yamaha-ADPCM-ACM-Driver-100-j/Doc/ADPCM_ACM_Driver_Ver1.0.0.txt, pages 2, 4)

### Inputs and outputs
Input PCM and output YAMAHA ADPCM share the same rate list. Sample size input 16 bit; output 4 bit. (read: same, pages 6, 8)
| Sample rate | Channels (input PCM 16 bit) | Channels (output YAMAHA ADPCM 4 bit) |
|---|---|---|
| 8.000 kHz | mono, stereo | mono, stereo |
| 11.025 kHz | mono, stereo | mono, stereo |
| 12.000 kHz | mono, stereo | mono, stereo |
| 16.000 kHz | mono, stereo | mono, stereo |
| 22.050 kHz | mono, stereo | mono, stereo |
| 24.000 kHz | mono, stereo | mono, stereo |
| 32.000 kHz | mono, stereo | mono, stereo |
| 44.100 kHz | mono, stereo | mono, stereo |
| 48.000 kHz | mono, stereo | mono, stereo |
Both the manual tables (input and output) and readme.txt list these nine rates, each in mono and stereo, input 16 bit PCM; the output table shows 4 bit. The extracted table does not show the stereo row for every rate in the same order, but the text rows are consistent with the table above. (read: ADPCM ACM Driver/Yamaha-ADPCM-ACM-Driver-100-j/Doc/ADPCM_ACM_Driver_Ver1.0.0.txt, pages 6, 8; yamaha/ADPCM ACM Driver/Yamaha-ADPCM-ACM-Driver-100-j/readme.txt, CP932)
The file container is whatever the host application writes (WAV via Windows Sound Recorder in the manual); the WAVE format tag number and block size are not given in the manual.

### Functions and settings
- Install: run Driver/Install.exe; a message box asks (English text in the readme: "This application will install "YAMAHA ADPCM Codec". Do wish to continue?"); Yes starts the file copy. (read: same, page 5; readme.txt)
- Convert (Windows XP Sound Recorder): prepare a PCM wav in one of the listed formats -> Start > All Programs > Accessories > Entertainment > Sound Recorder -> File > Open -> File > Save As -> "Change" button opens "Select Sound" dialog: Format = YAMAHA ADPCM, Attributes = desired rate/channels -> OK -> Save. Use a new file name if the source must not be overwritten. Rate/channel/size can be checked via file right-click > Properties > Summary > Advanced. (read: same, pages 6-8)

### Exact rules the manual states
- Driver registers as a "msacm" driver; the INF (measured: yadpcm.inf, 2,572 bytes) does: copy Yadpcm.acm and Yadpcm.inf to the system folder (LDID 11) and inf folder (LDID 17); registry HKLM\SYSTEM\CurrentControlSet\Control\MediaResources\msacm\msacm.yadpcm (Description, Driver = Yadpcm.acm, FriendlyName) on non-NT install; HKLM\SOFTWARE\Microsoft\Windows NT\CurrentVersion\drivers32 "msacm.yadpcm" = "Yadpcm.acm" and drivers.desc entry; display name "YAMAHA ADPCM Codec"; driver version 1.0.0.0 dated 10/01/2004 in the INF. (measured: read of yadpcm.inf)
- Readme: version 1.0.0.0, Copyright 2004-2005, release 2005/03/18; restrictions: "特になし" (none). (read: yamaha readme.txt)
- yadpcm.acm (7,168 bytes) is a 32-bit x86 DLL, 3 sections, exports DriverProc, imports USER32 LoadStringW, KERNEL32 LocalAlloc/LocalFree, WINMM DefDriverProc/GetDriverModuleHandle (measured: pefile, nothing executed). The decoder/encoder algorithm is not published; 32-bit only means a 64-bit Windows host needs a 32-bit ACM client (my inference, not measured).

### Command line
None documented. Install.exe has no documented switches.

### Limits and error messages
None documented in the manual. Only OS stated: Windows 2000 and XP.

### Differences between variants/versions
Single version 1.0.0.0. (read: same, page 4)

### Files shipped (measured: listing)
Doc/ADPCM_ACM_Driver_Ver1.0.0.pdf 75,145; Driver/Install.exe 49,152; Driver/yadpcm.acm 7,168; Driver/yadpcm.inf 2,572; readme.txt 2,402. No sample audio.

### Open points
- Does not define the YAMAHA ADPCM bit layout (it is the same codec family as the SMAF/MA-x ADPCM; the manual does not claim this): the container block size, header predictor/step, are not stated.
- Compatibility with Windows later than XP is not stated.

---

## MidRadio (MCP-MA7)

### Purpose
MCP-MA7 "Contents Player" is an application to preview mobile-phone content files. Playback of SMF (Standard MIDI File), SMAF and MFi(N) can be checked on the "MA-7 Emulator". MFi(N): only NEC-phone MFi files are played correctly. Manual Ver.1.6.2 (2007/12/06). (read: MidRadio/MCP-MA7-162-e/Doc/MCP-MA7_UM_162_e.txt, page 2)
The English and Japanese manuals (1.6.2) have identical structure and content; I compared all pages. The only differences are language. (read: MidRadio/MCP-MA7-162-j/Doc/MCP-MA7_UM_162.txt, all pages)
Environment: Windows XP, 2000, Vista; CPU Pentium 4 2 GHz or faster, or Pentium M 1 GHz, or compatible (the table also lists Pentium 4 2.4 GHz equivalent); memory 256 MB or more (512 MB or more listed); HDD 40 MB or more. (read: ...MCP-MA7_UM_162_e.txt, page 2)
Revision history: 1.5.10 (2006/09/12) first edition; 1.6.2 (2007/12/06) Windows Vista compatible. (read: same, page 3)

### Inputs and outputs
| Type | Extension |
|---|---|
| SMF | .mid |
| SMAF | .mmf |
| MFi(N) (NEC phones only) | .mld |
| Photo Mixer (SMAF/MA-3 QQ-VGA) | .m3f |
| Photo Mixer (SMAF/MA-3 Q-VGA) | .mqf |
| List file | .m7l (stores file names and file paths of all list entries) |
(read: same, pages 4, 10)
No audio file export or render is described (play only).
Graphic data of "SCAS-SMAF" (display-type SMAF) is shown in the Graphic Bar during playback. (read: same, pages 5, 14)

### Functions and settings
Window layout: Title Bar, Menu Bar, Tool Bar, Transport Bar, Volume Bar, Device Control Bar, Graphic Bar, Information Bar, Status Bar, List View. Each bar can be shown/hidden; bars other than Status Bar can be rearranged by dragging. (read: same, page 6)

**List View** (read: same, page 7): columns FileName and FilePath (click header to sort); Add (also by drag and drop, many at once), Delete/Del (also by dragging a file out of the window), Up, Down (move one row). Space key plays/stops the selected file. List can be saved as .m7l.

**Title bar**: shows the file name of the list file loaded. System menu: Restore, Move, Size, Minimize, Maximize, Close (standard). (read: same, page 8)

**File menu** (read: same, page 10): New (new list; asks to save when editing), Open..., Save, Save As..., Exit.
**Edit menu** (read: same, page 10): Add, Del (Delete), Up, Down.
**View menu** (read: same, page 11): Tool Bar, Volume Bar, Transport Bar, Device Control Bar, Status Bar, Information Bar, Graphics Bar (each toggled, check-marked when active).
**Help menu** (read: same, page 11): About MCP-MA7... (version information), Yamaha SMAF GLOBAL (opens website).

**Tool Bar** (read: same, page 12): New, Open, Save, Up, Down, About.

**Volume Bar** (read: same, page 12)
| Control | Value | Note |
|---|---|---|
| Setting | Default, A, B, C, D, E | "This function is not available in this tool" |
| Set | saves settings | not available |
| Output Mode | Headphone / Speaker | available |
| Peak Gain | -12 to 0 dB | not available |

**Device Control Bar / Transport Bar** (read: same, page 13)
| Control | Values | Meaning |
|---|---|---|
| Tempo Control (TC) | 70 to 130 %, unit % | playback speed; applies immediately; not written to content |
| Key Control (KC) | -12 to +12, unit semitone (1) | applies immediately; not written to content |
| LED lamp and period | Default (No Blink), 18 Hz, 16 Hz, 12 Hz, 8 Hz, 4 Hz | emulates the phone LED |
| Vib lamp and period | Default (No Blink), 2.25 Hz, 2.0 Hz, 1.5 Hz, 1.0 Hz, 0.5 Hz | emulates the vibrator (MTR) |
| Rewind, Stop, Play | | transport |
| Playback select | Play a song once / Repeat a song / Play list once / Repeat list | |
| Phrase List selection | selects the phrase list for playback (phrase list concept not explained) | |
| Seek slider | | set/show position; usable during playback |
| Playback Frequency | 48 kHz, 44.1 kHz, 32 kHz, 22.05 kHz | emulator sample rate |

**Information Bar**: Title, Copyright, Date (created date) shown during playback. **Status Bar**: message area and fixed text "Copyright (c) Yamaha Corporation". (read: same, page 14)

### Exact rules the manual states
- TC and KC changes affect the preview only, not the content data. (read: same, page 13)
- Only MFi files for NEC phones play correctly. (read: same, page 2)
- Rendering engine is called "MA-7 Emulator"; it supports SMF, SMAF, MFi(N). Emulation of other chips (MA-3/MA-5) is not stated. HV (HV-Script) playback is not stated in this manual.

### Command line
None documented.

### Limits and error messages
No error messages or limits are documented. List capacity not stated.

### Differences between variants/versions
- MCP-MA7-162-e and -j: same program (measured: Installer files identical in size: data1.cab 352,003; data1.hdr 12,067; data2.cab 11,104,706; engine32.cab 553,805; setup.exe 121,064; setup.ibt 396,348; setup.inx 213,854; setup.ini 477; links.html 4,692 in both). Docs differ: MCP-MA7_UM_162_e.pdf 225,712 bytes, MCP-MA7_UM_162.pdf 269,715 bytes; release notes MCP-MA7-e.txt 439 bytes, MCP-MA7-j.txt 415 bytes. Release note: Ver.1.6.2 Windows Vista compatible; Ver1.5.10 newly released. (read: yamaha/MidRadio/MCP-MA7-162-e/Doc/MCP-MA7-e.txt, MCP-MA7-j.txt)
- Separate package "MidRadio/Yamaha MidRadio 7.2 (SMAF Playback).msi/Yamaha MidRadio 7.2 (SMAF Playback).msi", 22,761,984 bytes (measured: size). No manual for it is in my assigned list; not read.

### Open points
- Whether MCP-MA7 plays .hvs/HV chunks: manual silent.
- Rendering sample rate default and output bit depth: only the four playback frequencies are listed.
- Features that exist in the UI but are disabled (Setting, Set, Peak Gain) are marked "not available in this tool"; the reason is not given.

---

Source legend (all paths relative to D:/GitHub/edifon-ref/text/). A marker "(read: EN751, page N)" means: the file named below, page N of the "===== page N =====" markers.

| Tag | File |
|---|---|
| EN751 | SMAF Multimedia Tools/SCAS-MA7-SMAF-751-g/exe/SCAS_UM_EN.txt (primary, read completely, pages 1-174) |
| EN740 | SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/SCAS_UM_EN.txt |
| KR740, KR751 | SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/SCAS_UM_KR.txt and .../SCAS-MA7-SMAF-751-g/exe/SCAS_UM_KR.txt |
| SC740, SC751 | same folders, SCAS_UM_SC.txt |
| KD740, SB740 | SMAF Multimedia Tools/SCAS-MA7-SMAF-740-j/exe/SCAS_UM_KD.txt and SCAS_UM_SB.txt |
| KD752, SB752, EM752 | SMAF Multimedia Tools/SCAS-MA7-SMAF-752-j/exe/SCAS_UM_KD.txt, SCAS_UM_SB.txt, SCAS_UM_EM.txt |

Reading status: EN751 read completely. KR, SC, KD, SB, EM were compared with line diffs (measured: python difflib on whitespace-normalised lines, table-of-contents lines removed) and the passages that differ, plus the carrier-specific chapters (KD752 pages 5-23, 28-52, 70-73, 90-93, 100-137, 144-162; KR751 pages 7-9, 18-19, 40-42, 107-111, 118-125, 131-134; SC751 pages 2-9) were read directly. The remaining pages of the non-English variants were not read line by line; where this fragment says "same as EN" for a variant it is based on the line diff showing no difference (measured). All dialog screenshots in the manuals are images and are not in the text files, so the exact dialog layout (control order, default values drawn in the picture) is not available except where the text states it.

Command-line note: the manual describes no command line, no switches and no batch mode (measured: rg for "command line", "コマンドライン", "命令行", "명령" in EN751 and KD752 returns nothing).

---

## SMAF Multimedia Tools (SCAS, "SMAF Graphical Contents Development Tool")

Product names seen in the manuals: "SMAF Graphical Contents Development Tool (English)", "SCAS (Synchronous Contents Authoring System)", installer/uninstall entry "YAMAHA SCAS-MA7-SMAF", Start menu path [YAMAHA] -> [SCAS] -> [SCAS-MA7-SMAF] (read: EN751, pages 1, 8, 39). Manual version 7.5.1 (2007/12/5) for the 751-g package; 7.4.0 (2006/10/03) for 740 (read: EN751, page 4; EN740, page 1).

### Purpose

- SCAS is a Windows application that authors the display part ("graphical content": text, images, rectangles, effects) of a SMAF file and synchronises it to the music of the same file; the output is a SMAF file (.mmf) (read: EN751, pages 5, 10-11, 20).
- SMAF is described as "Synthetic Music Mobile Application Format". A SMAF file bundles independent sequence data per output device: a synthesizer device (MIDI-like control data), a PCM synthesizer device and a display device (text and images). All sequences start simultaneously at time 0 (read: EN751, pages 10-11).
- SCAS authors only the display (LCD) sequence. Music is imported from SMAF files made by another (sound authoring) tool; in the Score Track only HV and Audio notes and a few channel settings can be edited (read: EN751, pages 11, 22, 50).
- Intended target: Japanese-style mobile phone with an effective SMAF display area of about 120 x 130 dots in the global (EN/KR/SC) build (read: EN751, pages 5, 18).
- Re-editing is only possible through the proprietary CAS file (*.cas); a generated SMAF cannot be loaded back for graphic editing, only its music tracks can be imported (read: EN751, pages 41, 141).

### Inputs and outputs

#### Files SCAS reads (Chapter 1, "Readable Files") (read: EN751, page 7)

| Kind | Extension | Direction / use | Conditions stated |
|---|---|---|---|
| CAS edit file | .cas | open/save (project file) | File versions 1,2,3,4,6,7,8,9 (see CAS version table) (read: EN751, page 23). Open by File>Open or by drag and drop on the main window (read: EN751, page 39). |
| Sound SMAF | .mmf | import of music (Score Track, PCM, HV tracks) | SMAF/MA-1, MA-2, MA-3, MA-5, MA-7; maximum 1 (read: EN751, page 49) |
| HV-Script | .hvs | register (HV Registration) | maximum 64 scripts (read: EN751, page 49) |
| XF file | .mid (MIDI with XF lyrics) | lyric import (Graphics Track) | also .xkm accepted as lyric data (read: EN751, page 118) |
| Text | .txt | lyric/text import, Text Event creation | see Text import rules |
| PNG | .png | image object | "3 Index Color recommended, interlaced PNG unreadable, PNG with an alpha channel not recommended" (read: EN751, page 7) |
| JPEG | .jpg/.jpeg | image object | progressive JPEG unreadable (read: EN751, page 7) |
| Binary (monochrome) bitmap | .bms/.bmp | bitmap object | only 2-value (black/white) Windows bitmap loadable (read: EN751, pages 7, 96) |
| Event CSV | .csv | Event > Load / Save | (read: EN751, page 7, 27) |
| Event information | .evt | Event > Load / Save | (read: EN751, page 7, 27) |
| Audio | .wav/.aif/.aiff | audio object (WAVE/AIFF) | maximum 32 registered audio data (read: EN751, pages 7, 49) |
| Graphics Track parameter set | .par | Graphics Track Information > Save / Load | folder "Param", created automatically at first save (read: EN751, pages 9, 46) |
| Terminal information | .cfg | Terminal Information dialog Save / Load | folder "Conf"; standard files installed (read: EN751, pages 9, 137-139) |
| Palette | smaf_8bit_palette.act | Adobe Photoshop Color Table, 768 bytes (measured: file listing), 256-colour palette identical to SCAS colours | for reducing PNG colours before registration (read: EN751, page 154) |

The manual does not state sample rates, bit depths or channel counts accepted for WAVE/AIFF, nor how audio is converted or encoded into the SMAF PCM/ADPCM/MP3 form. (Open point.)

#### Files SCAS writes

| Kind | Extension | Command | Notes |
|---|---|---|---|
| CAS | .cas | File > Save / Save As | "Untitled" initial name; Save over an existing name overwrites without dialog (read: EN751, page 39) |
| CAS for SCAS-MA2-SMAF | .cas | File > Save for SCAS-MA2-SMAF... | music data (play information) is deleted; a later plain Save re-saves in the SCAS-MA7-SMAF specific format (read: EN751, pages 23, 39). Added in 7.4.0 (read: EN751, page 4) |
| SMAF | .mmf | File > SMAF File... ("Generate SMAF File" dialog) | MA-3, MA-5 or MA-7 target (see Rules). The document step list says "Generate a SMAF file (.miff)" which is a typo for .mmf (read: EN751, page 20; KD752 page 25 says .mmf) |
| Text export | .txt | File > Export > Text file | all Text Event and Text Block Event strings; one line per Event, one blank line between Blocks (read: EN751, page 42) |
| Event file | .evt, .csv, .csv (Event Select) | Event > Save... | selected Events; an Event type can be chosen to extract from the open CAS (read: EN751, pages 27, 63) |
| Registered image/bitmap | same format as registered | Object Registration > Export | "exported and saved as the same file format" (read: EN751, page 97) |
| HV-Script | .hvs | HV Registration > Export; HV-Script Edit > Save | (read: EN751, pages 127, 129) |
| Parameter set | .par | Graphics Track Information > Save | (read: EN751, page 46) |
| Terminal info | .cfg | Terminal Information > Save | "Be sure to save in the conf directory" (read: EN751, page 158) |

#### Installed folder layout (read: EN751, page 9)

- SCAS folder: application; sub folders per destination ("EN", "KD", "SC" ... named in the text as examples).
- "EN" folder: contains "help" and "conf" folders and the user manual file.
- Param folder: .par files, auto-created at first save.
- Conf folder: .cfg terminal files.
- Japanese builds add a Userfont folder holding external character files (.cft) (read: KD752, page 9).

### Track and event model

#### Track types

| Track | Count | Content | Editable in SCAS |
|---|---|---|---|
| Graphics Track | exactly 1 ("the number of Graphics Track which can be made is one") (read: EN751, page 43) | Blocks containing display Events | fully |
| Score Track (SMAF) | 1 imported SMAF (MA-1,2,3,5,7) (read: EN751, page 49) | Score (MIDI-like) tracks, PCM tracks, HV tracks | not edited; only channel status (Peak Gain, Vib, LED, Mixer values) and HV/Audio note events (read: EN751, pages 22, 50) |
| HV (voice synthesis) | up to 64 HV-Scripts registered | HV Note events on a channel | create/edit script and events |
| Audio (PCM) | up to 32 audio data registered | Audio Note events on a channel | create events, per-audio Stream PCM Pan |

Score Track pane shows the Score Track type ("Score Track / PCM Audio Track") and channel number; each channel can be shown as Pianoroll or Chart; HV and Audio notes are only editable in Chart display (read: EN751, page 22).

#### Graphics Event types (Graphics Track "Type of Events") (read: EN751, page 56)

Text Event, Text Block Event, Bitmap Text Event, Image Event, Image Tile Event, Bitmap Event, Bitmap Tile Event, Rectangle Event (8 types); plus HV Event and Audio Event, which are created from the same menu but live in the Score Track (read: EN751, pages 27, 56).

Event effects: Wipe, Wipe Sequence, Banner, Blink, Color Blink, Fade, Move (7). Several can be combined, but Wipe, Wipe Sequence and Color Blink "can not be designated redundantly" (i.e. only one of these three per Event) (read: EN751, page 86).

Event/effect applicability (read: EN751, pages 87-94):

| Effect | Applicable Events |
|---|---|
| Wipe | Text, Text Block, Bitmap Text, Bitmap |
| Wipe Sequence | Text, Text Block, Bitmap Text |
| Banner | Text, Text Block, Image, Bitmap, Rectangle |
| Blink | Text, Text Block, Image, Bitmap, Rectangle |
| Color Blink | Text, Text Block, Bitmap (EN text; Bitmap Text not named) |
| Fade | Text, Text Block, Image, Bitmap, Rectangle |
| Move Sequence | Text, Text Block, Image, Bitmap, Rectangle |

Notes: Image Tile Event and Bitmap Tile Event: transparency "cannot be executed ... at present condition" (read: EN751, pages 79, 83). Rectangle Event: a transparent colour may be designated but "no particular change is shown" (read: EN751, page 85).

#### Block model (read: EN751, pages 11-13, 52)

- A Block is the editing unit: a chunk of the timeline holding several Events. Events inside a Block use time relative to the Block start; absolute display time = Block start + Event display time.
- After output to SMAF the Block concept does not exist; stacking order is decided only by Plane order and time order.
- Block lifetime cannot be edited in the Graphics Track List Edit; it is computed from Display Time and Lifetime of its Events (read: EN751, page 105).
- In the Graphics Track List Edit, Block "Display Time" is from the start of the contents and Event "Display Time" is from the start of the Block (read: EN751, page 105).

#### Planes and stacking (read: EN751, pages 12-13, 151-152)

- Three planes: Plane0 (lowest, used for the backdrop colour, no graphic objects), Plane1, Plane2 (top; always drawn over Plane1).
- Same plane: the Event that comes later is drawn on top.
- Practical order in SCAS: (1) Plane2 over Plane1; (2) same plane, different start time: the later start is on top; (3) same plane and same start time: the Event added later is on top. In the List Edit the Event listed lower is drawn on top for equal display time and location (read: EN751, page 103).
- Plane lock: View > Plane (Plane1, Plane2, Plane3 named in the menu description; toolbar and View menu list Plane0/1/2) makes Events of that plane uneditable and shades them gray (read: EN751, pages 29, 32, 61, 66). The text names the menu sub items "[Plane1], [Plane2], and [Plane3]" on page 30 but the Plane Bar and Chapter 2 use Plane0, Plane1, Plane2; the manual is inconsistent here.

#### Event parameters (read: EN751, pages 15, 45-48, 149-150)

- SMAF Graphic Events can select a parameter type in the range 0x40 to 0x7F. The number has no meaning in the specification; the colour set defined for that number (edited in Graphics Track Information) is used for interpretation. Parameter 0x00 only carries the Backdrop colour.
- Suggested uses (not enforced): lyrics, male part lyrics, female part lyrics, mixed part lyrics, music title, lyricist name, artist name, script, interlude, comments.
- Parameters hold colour attributes and coordinate systems; reusing them "can save data size" when colours change repeatedly.
- Changing the Parameter in an Event dialog raises the message "Change event attribute from parameter. Change OK?"; Yes rewrites display position and colour of the Event from the parameter (read: EN751, pages 147-150).
- Text import uses parameter 0x40 (read: EN751, page 44).

### Functions and settings

#### Main window layout (read: EN751, pages 21-22)

Three windows, five panes: upper row Page Edit Pane (left) and Graphics Track Edit Pane (right); middle row Score Track Information Pane (left) and Score Track Edit Pane (right); lower row Memory Usage Indication Pane.

- Page Edit Pane: shows the screen at the [E] mark on the Graphics Track timebase; all Events on that line are shown and can be edited or created. Move the [E] mark by right-click on the main-window timebase or left-click in the Graphics Track window. Solid frame = authoring rendering size; broken frame = output RS tag size (both set in Contents Information).
- Graphics Track Edit Pane: Blocks and Events on the timebase.
- Score Track Information Pane: Score Track type and channel numbers. Three areas: Play Information Display Area, Score Track Channel Display Area, Compressed Audio Channel Display Area; double-click the Play Information Display Area to open the Play Information dialog (read: EN751, page 121).
- Score Track Edit Pane: Chart or Pianoroll display per channel.
- Memory Usage Indication Pane: two indicators.

| Indicator | Meaning |
|---|---|
| Image Development Load Indicator | The phone player expands compressed images while playing; short intervals between images may not finish; shows high-load areas (red line = limit) (read: EN751, pages 22, 144, 162) |
| Static Memory Indicator | Watches whether image-expansion memory on the phone would be exceeded; red = exceeding the "Available memory" limit; "objects may not be displayed" for large display areas (read: EN751, pages 22, 144, 161) |

Dividing bars can be dragged; View > Split moves the cursor to the bar (arrow keys, Enter to accept) (read: EN751, page 41). Status bar: left = menu hint, right = selected Block/Event info (read: EN751, page 38).

#### File menu (read: EN751, page 23)

| Item | Function |
|---|---|
| New | new data; asks to save if modified (read: EN751, page 39) |
| Open... | open CAS |
| Save / Save As... | save CAS |
| Save for SCAS-MA2-SMAF... | write CAS importable by SCAS-MA2-SMAF; deletes music (play information) |
| SMAF File... | generate SMAF (Generate SMAF File dialog) |
| Import | submenu of importable files (SMAF File..., XF file..., Text file... as named in the text) |
| Export | submenu of exportable files (Text file) |
| CAS File Info... | shows CAS file version (table below) |
| Document (recent files) | recently used files |
| Exit... | exit |

CAS file version table shown by "CAS File Info" (read: EN751, page 23):

| Version | Created by |
|---|---|
| 1 | before SCAS MA-2 ver 1.80 or MA-3 ver 3.04 |
| 2 | after SCAS MA-2 ver 1.81 or MA-3 ver 3.05 |
| 3 | after SCAS MA-2 ver 2.01, MA-3 ver 3.20, or MA-5 ver 4.01 |
| 4 | after SCAS MA-5 ver 5.10 |
| 6 | after SCAS MA-5 ver 6.02 |
| 7 | after SCAS-MA7-SMAF ver 6.03 |
| 8 | after SCAS-MA7-SMAF ver 7.0.0 |
| 9 | after SCAS-MA7-SMAF ver 7.3.0 |

(No version 5 is listed.) Using one CAS file across different destinations/builds "might" corrupt font/character information; keep CAS files separate per specification family 2.x, 5.x, 6.x, 7.x (read: EN751, page 141).

#### Edit menu (read: EN751, pages 24-25)

Undo (history is initialised by New, file Import, image delete), Redo (only once, to recover from over-undo), Cut, Copy, Paste (also Events in Page Edit window), Delete, Select All (Blocks in the Graphics Track window or Events in the Page Edit window), Paste Text (clipboard text as Text Event, one Event per line), Paste Special (Block paste, Block paste with image and bitmap, Event paste, Event paste with image and bitmap, Paste color attribute, Paste color attribute to all events in block), Contents Info..., Graphics Track Information..., Play Information..., Mixer..., Create Block, Edit Block... (leftmost selected Block), Change Block Name..., Delete Block, Background Color (Add / Modify / Delete), Merge Blocks..., Split Block...

#### Tool menu (read: EN751, pages 26-27)

Wipe Edit..., Graphics Track List Edit..., List Edit..., Block List..., Duplication Check..., Object Registration..., HV Registration..., Audio Registration..., Delete Play Information... (deletes all sound tracks except Graphics Track).

#### Event menu (shown only when the Page Edit window is selected) (read: EN751, pages 27-28)

Save..., Load..., New (Text..., Text Block..., Bitmap Text..., Image..., Image Tile..., Bitmap..., Bitmap Tile..., Rectangle, HV, Audio), Attribute..., Move Sequence..., Split Text..., Merge Text..., Auto Layout..., Align Left, Centering, Align Right.

#### Emulator menu (read: EN751, pages 28-29)

Play, Pause, Stop, Forward (+1 s), Rewind (-1 s), Forward 100ms, Rewind 100ms (both unavailable in Time Signature Display), Terminal Information..., Emulator List (registered terminals, toggles window), Emulator Window..., MIDI Time Code....

#### View menu (read: EN751, pages 29-30)

Display Timebase (Time Signature Display / Actual Time Display), Designation Quantize... (Quantize Setting dialog), Display Channel (Pianoroll / Chart), Magnification (x1, x2, x3, x4), Rendering Size Guideline (broken-line frame, "File output RS tag line"), Origin Designation Guideline (solid frame), Plane, Tool Bar, Status Bar, Split, Indicator (Image Development Load + Static Memory Indicator), Zoom In, Zoom Out. In dialogs derived from the main window the View menu also has Previous Block / Next Block, Event display filter, Attribute display filter, Display size and (Block List) Magnification x0.5, x1, x2 (read: EN751, pages 66, 103, 106, 109, 133).

Help menu: About SCAS (copyright, version; also tells the applicable country and carrier), Help (this manual), Yamaha SMAF GLOBAL link (read: EN751, pages 41-42, 166).

#### Tool bars (12, all floating, toggled in View > Tool Bar) (read: EN751, pages 31-32, 38)

Tool Bar (New, Open, Save, Generate SMAF File, Cut, Copy, Paste, Graphics Track List Edit, Register Object, Contents Information), Edit Bar (Create Block, Delete Block), Zoom Bar (+/-), Play Bar (time display, Rewind, Rewind 100ms, Play, Pause, Stop, Forward 100ms, Forward), Emulator Bar (Emulator Window, Open And Close Emulator), Volume Bar (slider), Object Edit Bar (Text, Text Block, Bitmap Text, Image, Image Tile, Monochrome Bitmap, Monochrome Bitmap Tile, Rectangle, HV Note, Audio Note, Attribute, Split Text, Merge Text, Delete Event), Page Zoom Bar (x1 to x4), Page Layout Bar (Align Left, Centering, Align Right, Auto Layout), Plane Bar (Plane0, Plane1, Plane2), Play Information Bar (Play Information Setting, Mixer Information), Quantize Bar (button showing the Quantize Selection dialog value + ON/OFF checkbox). The Block Edit window additionally has previous/next page arrow buttons.

#### Right-click menus (read: EN751, pages 33-37)

- Page Edit Pane: New, Attribute..., Move Sequence, Split Text..., Merge Text..., Align Left/Centering/Align Right.
- Graphics Track Edit Pane: Graphics Track Information..., Create Block, Edit Block..., Change Block Name..., Delete Block, Backdrop Color, Wipe Edit..., Graphics Track List Edit..., List Edit..., Block List..., Duplication Check..., Object Registration..., Import (XF file and Text file), Export (Text file), Display Time Base, Zoom In, Zoom Out.
- Score Track Information Pane: Display Channel, Play Information..., New (HV or Audio), HV-Script Registration..., Audio Registration..., Import, Delete Play Information...
- Score Track Edit Pane: Cut, Copy, Paste, Display Channel, Play Information..., New (HV, Audio), HV Registration..., Audio Registration..., Import, Display Timebase, Zoom In, Zoom Out, Delete Play Information...
- Memory Indicator Pane: show/hide Static Memory and Image Development Load indicators.

#### Keyboard (read: EN751, pages 68-70, 135)

| Context | Key | Action |
|---|---|---|
| Page Edit pane | TAB | select next Event (earlier first) |
| | arrows | move Event |
| | Page Up / Page Down | switch page (Block) |
| | DEL | delete selected Event |
| | A | open Event setup dialog |
| | C / L / R | align center / left / right |
| | BS | merge selected Text Event into the Text Event just before |
| | Shift+BS | merge into the Text Event just after |
| Time Edit pane | TAB, arrows, Page Up/Down, DEL, A | as above |
| Main window | DEL or D | delete Block/Event |
| Emulator | F12 | open/close emulator window |
| | Space | start/pause toggle |
| | Enter | start |
| | 2 | pause |
| | 0 | stop and return to beginning |
| | 1 | rewind to beginning |
| | 4 | rewind 1000 ms |
| | 5 | rewind 100 ms (not in Time Signature Display) |
| | 6 | forward 100 ms (not in Time Signature Display) |
| | + | EN751 text says "forwarded for 100msec"; KR751 and KD752 say 1000 msec (read: EN751, page 135; KR751, page 130; KD752, page 124) |

Wipe Edit: Space records wipe timing (see rules).

#### Graphics Track Information dialog (Edit > Graphics Track Information) (read: EN751, pages 45-48)

| Property | Value | Meaning |
|---|---|---|
| Format Type | fixed | "HandyPhoneStandard" only |
| Player Type | fixed | mobile phone only |
| Character Code | fixed (EN) | "character code only for the Carrier is set up" (JP builds differ, see variants) |
| Color Type | fixed | StandardColor only |
| Timebase | ms | minimum resolution of Event time; phone sync resolution assumed about 100 ms; recommended 100 ms (read: EN751, page 143) |
| Parameter list | 0x00 and 0x40-0x7F | per-type colour set / coordinate system |
| Save / Load | .par | Load clears existing parameter data |
| Change... (parameter dialog) | see below | |

Change Parameter dialog: Parameter name (free text); Parameter type (identifier, shown); Font (not changeable); Font size fixed 12; Display direction fixed Horizontal; Attribute fixed Normal; Coordinate system; Text color, Background color, Text color after wipe, Background color after wipe (Edge colour and Edge colour after wipe cannot be changed); Backdrop color (only parameter type 0x00; used as default backdrop colour of the Graphics Track); Transparent process (on/off and transparent colour; "SMAF displays a multi-colored image data in the reduction color into RGB=3:2:2" on page 48 while page 18 says RGB 3:3:2; to use transparency the reduced colour must match the transparent colour value).

#### Contents Information dialog (Edit > Contents Info...) (read: EN751, pages 109-113)

SMAF Information tab:

| Field | Meaning |
|---|---|
| Contents Class | fixed; carrier-specific |
| Contents Type | list depends on Score Track content; "based on the Carrier specification" |
| Character Code | fixed (EN) |
| Copy Status | enable/disable Edit, Save, Transfer of the content on a phone; carrier specific; a CAS from SCAS MA-2 gives "editable" |
| Song title, Artist's name, Words by, Composed by, Arranged by, Category name | free text |
| Vendor's name, Copyright(c), Carrier's name, Copyright managed by, Management information | free text |

The value lists of Contents Type and Copy Status are not given in the text (images only). (Open point.)

Rendering Size tab: "Screen Rendering Size" (authoring) and "File Output RS Tag" (written to the SMAF file). Normally identical; both width/height 120 x 130 recommended for the global build (read: EN751, pages 111, 142-143). A different authoring size (larger) is possible to preview other screens; the rendering size shown applies to Page Edit, Block Edit and Block List windows.

Origin Designation tab: Enable/Disable; X and Y value + coordinate system (-2048 to 2047 for Standard and Symmetrical, 0 to 127 for Layout); Width/Height 1 to 2047; Reset button matches origin designation to the current File Output RS Tag (read: EN751, page 112).

Terminal Information tab: Available Memory (fixed mode = real phone memory; variable mode = size assumed in SCAS; input range 0 to 214748347), Max image sizes (width and height 0 to 32767; images exceeding cannot be imported) (read: EN751, page 113). Recommended setup for the global build: "QQ-VGA (16bit color) fixed mode" (read: EN751, page 143).

#### Event dialogs (read: EN751, pages 71-95)

Common fields: Parameter, Display time (start, ms, relative to Block start; range 0 to (2097151 - Lifetime) and divisible by Timebase), Life time (ms; 0 to Timebase x 16511), Display plane (Plane1/Plane2 named), Display position (X, Y; Standard and Symmetrical -2048 to 2047, Layout 0 to 127), Coordinate system (Standard / Symmetrical / Layout, independent for X and Y).

| Event | Specific fields |
|---|---|
| Text | Text; Font size 2 to 254 (external characters only with size 12); Display direction fixed Horizontal; Attribute fixed Normal; Text color / Background color (edge colour fixed); Transparent process |
| Text Block | Text with line feed by Enter and per-line Left/Center/Right layout buttons; Block Width: "Layout size fixed" (width of Effective Display Area, width not editable), "Standard width" (entered value), "Layout size subtracted width" (Effective Display Area width minus entered value); Spacing (line space); Block background color; Font size 2 to 254; colours; Transparent process |
| Bitmap Text | Text rendered as bitmap so any font can be used; Font size; Text color/Background color |
| Image | Image Designation button (image must be registered); Transparent process (on/off + colour) |
| Image Tile | Image Designation; transparency not possible |
| Bitmap | Bitmap Designation; Text color / Background color (binary bitmap can be wiped like text); Transparent process |
| Bitmap Tile | Bitmap Designation; Text/Background colour (edge fixed); transparency not possible |
| Rectangle | Size: width and height 1 to 319 pixels; Color; Transparent process (no visible effect) |

Page 74 gives for Text Block the Display time the same wording as Lifetime (0 to Timebase x 16511), an editorial slip against the other events (read: EN751, page 74).

#### Effect dialogs (read: EN751, pages 86-95)

| Effect | Field | Range / meaning |
|---|---|---|
| Wipe | Wipe check box; Wipe time; Text color after wipe / Background color after wipe | time counted from Event start, ms, 0 to Timebase x 16511; edge colour not changeable; effective by default when a Text Event is created |
| Wipe Sequence | Wipe Sequence check box; per-character Wipe Time (drag character boxes on a time grid, ms after Event start; cannot exceed Lifetime; multi-select); "Designate number of characters to be wipe" (when off all characters wiped); colours after wipe | |
| Banner | Banner check box; Banner style (horizontal / vertical); Display direction (positive/negative); Turn; Backdrop color (banner window background, changeable for Image or Rectangle Event); Window size (width of horizontal banner / height of vertical, 0 to 16511); Margin size (dots between objects, 0 to 16511); Banner start position (-2048 to 2047; object top-left is origin; negative value larger than window size lets the object enter from the end); Moving distance (dots, 0 to 16511; 0 = moves for the whole Lifetime); Banner time (0 to Timebase x 16511) | Horizontal positive: right to left; horizontal negative: left to right; vertical positive: bottom to top; vertical negative: top to bottom. Turn: positive turn with positive banner or negative turn with negative banner repeats infinitely. Speed = moving distance / banner time; with distance 0 the time is "moving time per 100 dots" |
| Blink | check box; Display time (100 to Timebase x 16511 ms); Non-display time (100 to Timebase x 16511 ms); Blink count (0 to 16511; 0 = blink during the whole Lifetime) | count = number of state changes (on->off->on) |
| Color Blink | check box; Normal display time (100 to Timebase x 16511 ms); Wipe display time (100 to Timebase x 16511 ms); Blink count (0 to 16511; 0 = whole Lifetime) | alternates normal text colour and after-wipe colour |
| Fade | check box; Fade-in style; Fade-in time (0 to Timebase x 16511); Fade-out style; Fade-out time (0 to Timebase x 16511) | style list is shown only as a picture ("Left Top Corner In", "Right Bottom Corner Out" appear in the sample) |
| Move Sequence | Move step (display update interval, 0 to Timebase x 255; 0 = as smooth as possible on the terminal); Move sequence list (max 20 entries) with Add, Change, Delete, Upward, Downward; per entry destination X/Y (-2048 to 2047 Standard/Symmetrical, 0 to 127 Layout) and Move Time (0 to Timebase x 16511; 0 = momentary) | constant velocity between entries; consecutive 0 moves are "ignored or not displayed"; same coordinate with a time means holding still (read: EN751, pages 173-174) |

Blink time minimum 100 ms is the stated input minimum; Banner copy limit is in "Limits".

#### Block and Event operations (read: EN751, pages 51-70)

- Create Block: Graphics Track window must be selected; Edit > Create Block or Edit Bar button; created at the [E] mark.
- Select Block: left-click on name (dark gray to light gray); Ctrl+click multi-select. Delete: Delete Block, DEL or D key. Copy/Cut/Paste at the [E] mark. Move: drag in the Graphics Track window only (multi-block). Drag the bottom-right corner to scale Display time, Lifetime and Wipe time of all Events of the Block by the same factor; drag the bottom-left corner to change the Block display time and lifetime while the end time stays.
- Change Block Name: any string. Merge Blocks: needs at least two Blocks; Block Merge dialog. Split Block: needs at least two Events in the Block; "Block to be split" list (left) to "New block to split" list (right) with editable new name.
- Backdrop colour (Edit > Backdrop Color > Add / Modify / Delete at the [E] mark; Delete removes the backdrop colour defined after the mark; border can be dragged; dragging across a neighbouring border deletes that neighbouring colour). The transparent colour is chosen from a palette of eight colours at the left of the Backdrop Color dialog (read: EN751, page 152).
- Create Event requires a selected Block. Event bar drag: centre = move (display time); left edge = change display start; right edge = lifetime; Wipe mark and Wipe Sequence mark drag. Events can be moved between Blocks by drag and drop. Multi-select by rubber band.
- Paste Special options: Block paste (Events referencing unregistered image numbers cannot be pasted); Block/Event paste with image and bitmap (images auto-registered; the menu item appears only if the clipboard contains Image, Image Tile, Bitmap or Bitmap Tile Events); Paste color attribute (to selected Events); Paste color attribute to all events in block.
- Create Events by dragging files onto Graphics Track / Page / Block windows: Text file -> Text, Text Block, Bitmap Text; Image file -> Image, Image Tile; Binary bitmap -> Bitmap, Bitmap Tile; HV-Script file -> HV Event; Audio file -> Audio Event. HV and Audio Events are created on the Score Track even if dropped on the Graphics Track pane; a new Block is created when none exists (read: EN751, pages 56, 124).
- Block Edit window: edit by double-click on a Block, Edit > Edit Graphics Block, or the Graphics block edit button. Left = layout (Page Edit pane, solid and dotted frames), right = time edit (Time Edit pane); tabs at the bottom switch Blocks; Previous/Next Block in View. Page Edit pane operations: select/move Event, resize Rectangle and Text Block Events by corner handles, edit Move Sequence path by dragging points, Move Sequence popup (Add..., Modify..., Synchronize with Event), Align Left/Center/Right, Auto Layout (Select Layout Style dialog, applies to Text Events of the selected Block), magnification x1-x4. Text split: Split Text dialog with cursor, or press and hold the left mouse button on the Text Event for more than one second to split at that character (nothing happens at start or end); both parts keep attributes; left part stays selected. Text merge: Text Merge dialog; result = [text to be merged] + [text to merge], attributes of the first are kept (read: EN751, pages 65-66).
- Event files: Save as .evt, .csv, or "Csv File (Event Select)"; Load into the displayed Block (a new Block may be created).

#### Main-window time axis (read: EN751, pages 41, 69)

Display Timebase: Time Signature Display (bar/beat) or Actual Time Display (time). Zoom In/Out also with [+] and [-] Zoom Bar buttons (continuous while held). Quantize: Designation Quantize dialog and Quantize Bar (ON/OFF); the dialog content is not described in text (Open point). Page Edit magnification x1 to x4. Emulator window magnification x1 to x4.

#### Wipe Edit (Tool > Wipe Edit...) (read: EN751, pages 99-101)

Purpose: synchronise colour-change (wipe) time of Text and Text Block Events with music playback.
Operation: (1) set a wipe timing flag by clicking the Event bar text, or Flag menu > Set All / Set at Both Ends (red flag mark; clicking again or Flag > Cancel All clears). (2) Play (Emulator > Play or Play button; start position adjustable with Forward/Rewind). (3) Press Space when the music reaches the flagged position; flag turns blue. Press Space once more after the last input to end; replay also ends automatically after 10 seconds. (4) After replay a SCAS confirmation dialog: Yes applies the timings, "the Wipe Timing of each Event is fine-tuned by a linear interpolation"; No discards. If the number of flags and key presses differ, replay continues past the last Event; Stop discards. Fine tuning: drag Event bar text; with several flags selected, dragging the first Event also adjusts the last flagged Event. Wipe mark [▼] on the Event bar can be dragged for a single Event.

#### List Edit (Tool > List Edit...) (read: EN751, pages 102-103)

All Events in display-time order. Display Time and Lifetime editable (cell edit by double-click or Edit > Change Time; spin buttons or typed). A Display Time can only be changed within the display times of the neighbouring Events. Wipe Time is shown only for Events with Wipe enabled and is not editable. Condition column: x = display time or location overlaps on the same plane (all Events), triangle = Wipe Time under 2000 msec, circle = no problem. Edit > Move Forward / Move Backward changes order only within the same Block and between Events with the same display time. Tool bar buttons filter Event types ([All] button toggles all); View menu has the same filter.

#### Graphics Track List Edit (Tool > Graphics Track List Edit...) (read: EN751, pages 104-107)

Lists Blocks and Events by display time with every attribute and effect (all items of the Event dialog). Cell editing: text box (Text/Bitmap Text), Text Block Input window, spin buttons, Image/Bitmap Designation dialog, Color Designation dialog, Wipe Information Setup window, Move Sequence Setup window, combo box, enable/disable check box (when Disabled the attribute details are shown gray). Copy/Paste values between cells of the same format; Ctrl multi-select; click the list title to select a column. Multiple Events dialog (select two or more Events then Attribute): changes apply to every selected Event that has the attribute; colour attributes and image designation apply only when their check box is checked; enable/disable check boxes cycle ON, grayed (no change), OFF. Search: choose an item (left column) and a search value (right column) to show only matching Events. Event type and Attribute type display filters on the tool bar and in View > Event / Attribute.

#### Duplication Check (read: EN751, page 108)

Detects Text Events and Text Block Events that overlap on screen and in time; "regardless of the display plane" on page 108 (menu text on page 26 says overlapped Events at the same time). Only possible with at least two Blocks. Buttons: Check Start, Block Edit (opens the Block Edit window for the selected result, also by double-click), Close.

#### Block List (Tool > Block List...) (read: EN751, page 109)

Lists all Blocks (pages); double-click or Edit > Block Edit opens the Block Edit window; View > Magnification x0.5, x1, x2 (initially x1).

#### Object Registration (Tool > Object Registration...) (read: EN751, pages 96-98)

Registers images (PNG, JPEG) and monochrome bitmaps used by Image, Image Tile, Bitmap and Bitmap Tile Events. Drag and drop from Explorer registers several files at once. Check box left of an item = in use; in-use items cannot be deleted. Buttons: Registration, Replace (JPEG/PNG cannot be replaced by Bitmap and vice versa), Export (same format), Change Number (Change Object Number dialog, choose a free number), Delete (or DEL key), Sort (reassign IDs in current display order), OK, Cancel; clicking the list title sorts the list. Objects whose colour is wrong: PNG colour is "reduced into 256 colors" (read: EN751, page 154).

#### HV Registration and HV-Script Edit (read: EN751, pages 127-129)

HV Registration dialog (Tool > HV Registration... / HV-Script Registration...): Registration (multiple files), Replace, Export, Delete (not while in use; DEL key), Edit (also double-click), New (also double-click empty space), OK, Cancel. HV-Script Edit dialog controls: Height Accent buttons (4 high/low accent symbols), Strength Accent buttons (2 strong/weak), Accent Clear buttons (3), Rhythm of Clause buttons (5), Control Character buttons (5), Echo button (selected range), HV-Script name, Default Voice combo (voice-quality symbol at script start; default is a normal male voice), Optimize HV-Script check box, Remain Linefeed check box, Insert Segment End check box, Long Vowel / Silent / Segment End buttons, Copyright button (Save, Edit, Trans check boxes), Replay/Stop, Volume slider (MV, 0 to 127, default 100), Loop check box, Open File, Save, OK/Cancel. The HV-Script format itself is "a separate format guide" and is not in this manual (Open point).

#### Audio Registration (read: EN751, pages 130-131)

Tool > Audio Registration...: Registration (drag and drop of several files allowed), Replace, Delete (DEL key), Edit (Audio Information Edit dialog), OK/Cancel. Audio Information Edit: Pan check box (insert Stream PCM Pan into SMAF; normally checked and masked = always inserted), Pan slider (0 to 127), Panpot / Clear / PanOFF radio buttons (Stream PCM Pan event kind).

#### Play Information dialog and Mixer dialog (read: EN751, pages 121-124)

| Item | Range / meaning |
|---|---|
| Peak Gain | Score Track playback volume, scale -12 to 0 |
| Vib. | per-channel On/Off (double-click cell) |
| LED | per-channel On/Off |
| (Start Time Delay / playback beginning time) | named as adjustable in the menu description (page 25); no range or unit is given |
| Mixer: MSB/LSB/PCh | shown, not editable (values at the head of each channel) |
| Mixer: Pan slider | 0 to 127 (default 64 stated in KR751 page 121 and KD752 page 113, not in EN751) |
| Mixer: Send area | DrySend (D), ReverbSend (R), ChorusSend (C): insert or not (button), value 0 to 127 (slider) |
| Mixer: Vol. slider | channel volume 0 to 127, default 100; invalid for audio channels (set volume per Audio Note) |
| Reverb Setting / Chorus Setting parameter check boxes | insert default parameters; masked (not editable) when the imported SMAF already contains them |

#### HV Note Event and Audio Note Event dialogs (read: EN751, pages 125-126)

HV Event: HV (script), Channel (for HV Note On), Pronunciation Start Time (ms, 0 to 2097151 - Lifetime). Audio Event: Audio (data), Velocity slider 0 to 127 (if unchecked the Audio Event plays at default 100 or the previous note volume), Channel, Pronunciation Start Time (ms, 0 to 2097151 - Lifetime), Play button (preview), Volume slider (listening volume, "not reflected upon SMAF").

#### Emulator and Terminal Information (read: EN751, pages 132-140)

- Emulator window opened via the Emulator menu terminal list (toggle, check mark), the Emulator Window dialog (list sortable by Terminal Name or Update Time) or the Open And Close Emulator button. Magnification x1 to x4. Screen update interval of the emulator is every 100 msec, so phones slower than 100 msec "may not" show as intended.
- Playback: Play, Pause (Event stops; Stop cancels), Stop (counter returns to 0:00:00 / 1:1), Forward/Rewind (1 s), Forward/Rewind 100 ms; click on the timebase moves the [P] mark (not while playing). Playback ends at the end of the longer of Graphics Track and Score Track. [P] mark and counter scroll the window automatically.
- MIDI Time Code dialog: "Offset MIDI Time Code" check box (output MIDI time code during emulator replay), Device out (external device), Offset (maximum 12 hours, 59 minutes, 59 seconds, 28 frames) (read: EN751, page 136). The frame rate is not stated.
- Terminal Information dialog (Emulator > Terminal Info...):

| Tab / field | Range / meaning |
|---|---|
| Terminal Name | free text, many terminals can be saved |
| Display Size | width, height 1 to 2047 |
| Effective Display Area | left end coordinate and top end coordinate 0 to 255; width, height 1 to 2047 (area where SMAF drawing is done during replay) |
| Font | default font width/height used for Text and Text Block Events in the emulator and in the "SMAF Player Window"; do not change without reason; defaults width 12, height 13 (read: EN751, pages 138, 157) |
| Limitation: Available Memory | 0 to 21474834 bytes on page 139 (page 113 says 0 to 214748347) ; default "QQ-VGA(16bit color) Fixed mode" (page 157) |
| Limitation: Max Image Size | width and height 0 to 32767; default 640 x 480 (page 157) |
| Buttons | OK (save edit), Save (adds a new terminal; file goes to conf dir; then Cancel to avoid overwrite), Load (replace terminal from another directory), "Set to contents information" (copies Available Memory and Max Image Size into Edit > Contents Info > Terminal Information), click header to sort |

The Chapter 7 text and Chapter 8 text both recommend entering 120 x 130 into "Effective Display Area" and "Default Effective Display Area" (read: EN751, page 157). The latter field is not described in Chapter 7 of EN751 (Open point); KD752 explains it: used when content has no RS tag; SCAS emulator always uses the RS size so the value is never used (read: KD752, page 125).

### Exact rules the manual states

#### Display model of the target phone (read: EN751, page 18)

- Effective display area about 120 x 130 dots; coordinate systems Standard (origin top-left dot), Symmetrical (origin bottom-right dot) and Layout (0 = left/top justify, 63 = centre, 127 = right/bottom justify, independent of LCD size).
- Colour: 256 direct colours, RGB = 3:3:2 assumed; images are reduced to it (page 48 writes 3:2:2 for the same statement).
- Fonts: system font of the phone; contents are created and emulated with 12 x 13 dot; assumed width 11 to 13 and pitch 12 to 14.
- Phone screen rewriting assumed 200 to 300 msec ("3 to 5 frames in one second") (read: EN751, pages 18, 169).

#### Coordinates (read: EN751, pages 14-15, 114-118)

Three systems per axis (X and Y independent). Standard/Symmetrical are pixel positions; Layout is a ratio of the screen. Standard drifts to the top-left on a bigger screen and lets banners that should enter from outside be visible at the start; Symmetrical drifts bottom-right; Layout keeps relative placement but spreads Events apart on bigger screens and overlaps can differ between screens. Origin designation: a rectangle (e.g. 96 x 104 centred in a 120 x 117 terminal) becomes the new origin for Standard and Symmetrical coordinates; Layout-coordinate objects are not affected by the origin and use the real terminal size. Sample terminals in the manual: 96 x 104 and 120 x 117.

#### Time quantisation (read: EN751, page 143)

Timebase is the smallest unit of the SMAF time axis; SCAS recommends 100 msec. Display Time/Lifetime values below the Timebase are corrected to Timebase units inside the SMAF data; example: three Rectangle Events starting at 10, 20 and 30 msec with Timebase 100 msec all start at 0 msec in the generated SMAF.

#### Text import (File > Import > Text file) (read: EN751, page 44)

One text line = one Text Event; a long string is divided into pieces of at most 128 bytes (JP, KR, SC builds say the string is cut/limited at 128 bytes instead of divided: "カットされます", "제한됩니다", "被切断"; see variants); two consecutive line feeds end a page and start a new Block; Events use colour attribute and coordinate system of parameter 0x40. Import replaces all existing Graphics Track data. Display position, display time, wipe time and lifetime are set automatically and should be corrected with Wipe Edit.

#### XF import (read: EN751, pages 43-44, 118-120)

- Accepts XF files (*.mid) as used by "KARAKU" (Japanese karaoke), and XKM files (*.xkm). A new Graphics Track is generated.
- Title Block at content start with Text Events for title and artist taken from the XFIH chunk (XF information header).
- Blocks and Events: a line feed in the lyrics starts a new Text Event in a different Block; an XFKM VocalPartCue section becomes a Block (a line feed inside the section still starts a new Block); Text Events in one Block get the same display time; one Text Event per line up to the nearest line-feed code; Events are auto-laid out: X alternates Align Left and Align Right from the top of the screen, an odd last line is centred, Y is "Align Bottom"; a line wider than the display area is broken at an XF event and the following line is right aligned. Wipe information comes from the XF lyric event timing, the lyric display offset of the XF lyrics header, or the START cue.
- Other XF markup: '^' space designation becomes a half-width space (en quad); '%' sub line feed is handled as a normal line feed; tab designation (shown as '^' in the text) right-aligns the following line.
- Parameter, Wipe and Wipe Sequence mapping from VocalPartCue (read: EN751, page 119; the table was resolved from the PDF layout, measured with pymupdf word positions):

| Event parameter | Meaning | Wipe effect | Wipe Sequence effect |
|---|---|---|---|
| 40h | Music title, player, anything except lyrics | not set up | not set up |
| 41h | Solo | set up | set up |
| 42h | Male voice | set up | set up |
| 43h | Female voice | set up | set up |
| 44h | Mixed voice | set up | set up |
| 45h | Chorus | set up | not set up |
| 46h | Lyrics (Words); KD752 calls it "セリフ" (spoken line) | not set up | not set up |

(JP manual rows for 45h/46h agree: KD752 page 109.) The color attributes and coordinate systems per parameter should be set in Graphics Track Information before import; the display plane of all imported Text Events is Plane2.
- Import options: "Import As Wipe Sequence" (on: Wipe Sequence from each lyric event timing; off: Wipe effect using only the first character's lyric event); "Import contents information also" (imports music title, artist, lyricist, composer, arranger; category is initialised); "Lyrics offset value" (msec or tick); "Clear play tracks before import" (default checked; uncheck to keep Graphics Track information). Import replaces existing Graphics Track data.
- Import aborts when: the SMF format is not 0; no tempo in the SMF track chunk; no music title in XFIH; no XFKM chunk or an error loading it; no lyric data in XFKM. KD752 adds: the XF lyric header language information is not "JP" (read: KD752, page 110).
- When a SMAF music file is imported (File > Import > SMAF File...): a SMAF Import dialog appears; SCORE, PCM and HV tracks are imported; existing sound tracks are cleared first; "Import contents information also" overwrites copy status, title etc.

#### SMAF file generation (File > SMAF File..., "Generate SMAF File" dialog) (read: EN751, pages 40-41, 163-165)

- Fields: Terminal (radio MA-3, MA-5, MA-7; auto-selected: MA-3 when no music data or MA-3 music, MA-5 for MA-5 music, MA-7 for MA-7 music), Output File (name, [>>] button picks the directory), Message area.
- When a radio button is chosen SCAS checks the definition; any problem shows a warning and the SMAF cannot be generated. Checks: (a) Graphics Track has data (not applied to "SCAS-MX-SMAF" as written); (b) SMAF definition valid for the target terminal; (c) drawing load of banner definitions within the standard range (banner copy count); (d) total of registered images, bitmaps and bitmap texts is less than 50 (MA-7: less than 128); on a valid definition two messages are shown: whether a font size designation exists in the Event, and the size of the SMAF file after generation.
- Banner copy limit: simultaneous banner copies exceeding 15 block generation (read: EN751, page 163). The message lists each banner Event as "[n] Time:ms Event:type Win:window Obj:count(count) Copy:n" and overload periods "T:3000 ( 4.1s) Copy:18 ( 1 2 3 )" meaning 18 copies for 4.1 s from 3000 msec, built from banner entries 1, 2, 3; summary "[Total] Banner: 2counts" and "[WarningTime / TotalTime] 6.8s / 17.2s" (read: EN751, pages 163-164). Reduce by using larger Events for banners (a large Window size on a small Event increases copies).
- Image/bitmap count: MA-3 and MA-5 limit is 50, MA-7 limit is 128 (the manual's page 163 wording is "exceeds 50 or 128" and says images and bitmaps; page 40 adds bitmap texts). Example: MA-3 with 51 registered images/bitmaps cannot output.
- SCAS does not limit SMAF file size or object size; the file size is only displayed; delivery limits are the author's responsibility (read: EN751, page 144).
- The generated SMAF cannot be edited; save the CAS (read: EN751, page 41).

#### Simultaneous display limits (emulator and phone) (read: EN751, pages 158-160)

"Simultaneous display 16": at most 16 Events (text, images ...) exist at one time; "simultaneous expression 16": at most 16 pieces of modification information (effects such as wipe, move) at one time; counted separately. Example: Text with Banner and Move (2 items) plus Bitmap with Banner, Move, Color Blink (3 items) = 2 objects and 5 modification items. The Event holding the 17th modification item is not displayed. Also exceeded static memory (red) or image development load (red) hides Events. A font size in the Event dialog differing from the terminal font size can push memory over the limit although SCAS shows OK (e.g. Event 12, terminal 16).

#### Memory/size restrictions in SCAS (read: EN751, page 144)

Available Memory: limits the Static Memory Indicator (red = over). Maximum image width and height: restrict import (an image exceeding either side cannot be imported). Image development capability: Image Development Load Indicator limit, varies by terminal; verify on a real phone.

#### Parameter/colour rules (read: EN751, pages 154-156)

PNG: reduced to 256 colours; use smaf_8bit_palette.act (Adobe Photoshop Color Table) when reducing; PNG "Type3 Index color" recommended (page 155 writes "Type2" in one sentence, inconsistent with page 7); other PNG types show a notice; transparency or alpha channel PNG may not show as intended. JPEG: no compression limit; higher compression gives smaller data (example sizes 23 kB, 4 kB, 2 kB in the manual). Progressive or broken JPEG cannot be registered.

### Command line

None documented (measured: no command-line text in EN751 or KD752). SCAS is a GUI application started from the Start menu; installation is setup.exe in the extracted download folder (read: EN751, page 8). Uninstall through the Control Panel entry "YAMAHA SCAS-MA7-SMAF" (read: EN751, page 8).

### System requirements (read: EN751, page 7)

| Item | Windows Vista | Windows XP |
|---|---|---|
| OS | Windows XP, Windows Vista (Windows 2000 removed in 7.5.1) | |
| CPU | Pentium 4 2.4 GHz or more | Pentium 4 "2GB" (sic, 2 GHz in JP/KR) or compatible; for MA-5 Emulator Pentium/Celeron 800 MHz or more |
| Memory | 512 MB or more | 256 MB or more; 64 MB or more for MA-5 Emulator |
| HDD | 300 MB free | 300 MB free |
| Monitor | XGA 1024 x 768 or more | |

Windows Vista with User Account Control turned off: "SCAS may not install correctly". The startup "Tool Setting" dialog (Chapter 3) selects MA-5 Emulator (plays SMAF/MA-3 and MA-5) or MA-7 Emulator (also MA-7); MA-7 contents need the MA-7 emulator (read: EN751, page 19). Because this dialog is described only in words, its other content is unknown (Open point).

### Limits and error messages

| Item | Value | Source |
|---|---|---|
| Graphics Tracks | 1 | (read: EN751, page 43) |
| SMAF music files imported | 1 (SMAF/MA-1, MA-2, MA-3, MA-5, MA-7) | (read: EN751, page 49) |
| HV-Scripts registered | 64 | (read: EN751, page 49) |
| Audio data registered | 32 (WAVE, AIFF) | (read: EN751, page 49) |
| Images + bitmaps (+ bitmap texts) in one SMAF | under 50 (MA-3, MA-5); under 128 (MA-7); "exceeds 50 or 128" error | (read: EN751, pages 40-41, 163) |
| Simultaneous banner copies | up to 15; 16 or more blocks generation | (read: EN751, page 163) |
| Simultaneous Events / effects | 16 / 16 | (read: EN751, pages 158-159) |
| Move Sequence entries | 20 | (read: EN751, page 94) |
| Event display time | 0 to 2097151 - Lifetime ms, multiple of Timebase | (read: EN751, page 72) |
| Lifetime, wipe time, banner time, move time, fade times | 0 to Timebase x 16511 | (read: EN751, pages 72-95) |
| Move step | 0 to Timebase x 255 | (read: EN751, page 94) |
| Blink / Color Blink times | 100 to Timebase x 16511 | (read: EN751, pages 91-92) |
| Blink counts, banner window, margin, distance | 0 to 16511 | (read: EN751, pages 90-92) |
| Positions | -2048 to 2047 (Standard, Symmetrical); 0 to 127 (Layout) | (read: EN751, page 72) |
| Rectangle size | 1 to 319 each | (read: EN751, page 85) |
| Font size (Text, Text Block) | 2 to 254; external characters only at 12 | (read: EN751, page 72) |
| Imported text line | cut/split at 128 bytes | (read: EN751, page 44) |
| Origin designation width/height | 1 to 2047 | (read: EN751, page 112) |
| Terminal display size | 1 to 2047 | (read: EN751, page 137) |
| Effective display area origin | 0 to 255; size 1 to 2047 | (read: EN751, page 137) |
| Max image size | 0 to 32767 each | (read: EN751, pages 113, 139) |
| Available memory | 0 to 214748347 (contents info) or 0 to 21474834 (terminal info); both stated | (read: EN751, pages 113, 139) |
| Peak Gain | -12 to 0 | (read: EN751, page 122) |
| Channel/Pan/Send/Volume | 0 to 127; volume default 100 | (read: EN751, page 123) |
| MIDI Time Code offset | up to 12 h 59 min 59 s 28 frames | (read: EN751, page 136) |
| Emulator update | 100 msec; phone assumed 200 to 300 msec | (read: EN751, pages 133, 18) |
| SMAF size, object size | not limited by SCAS | (read: EN751, page 144) |

Messages and conditions quoted (many dialogs are pictures; text only is listed):

- "Change event attribute from parameter. Change OK?" - changing the parameter of an Event; Yes rewrites position and colours from the parameter table; No keeps them (read: EN751, pages 147-148).
- CAS open failure: a message dialog (text not in the text file) appears when the CAS version is newer than the SCAS; response: use the newest SCAS (read: EN751, pages 141-142).
- JPEG registration failure: a message dialog (text not included) when the file is broken or progressive (read: EN751, page 154).
- PNG other than Type3 gives "a notice" (text not included) (read: EN751, page 155).
- Generate SMAF warnings: banner copy over 15 (message with lines "Overwork contents check", "[Total] Banner: n counts", "[WarningTime / TotalTime]"), image/bitmap count over 50/128 (read: EN751, pages 163-165).
- Wipe Edit confirmation dialog titled "SCAS" after replay (apply timings Yes/No) (read: EN751, page 100).
- Backdrop colour delete confirmation: "SCAS" confirmation dialog, OK deletes (read: EN751, page 52).
- Unable to create an Event: "Create Event" is unavailable until a Block is selected (read: EN751, page 145).
- Text Block shows an unwanted white area: Block background colour; set it to the transparent colour (read: EN751, pages 145-146).
- Events missing on replay: terminal info wrong, 16/16 limits, memory limit, image development load (read: EN751, page 158).
- Phone cannot play: wrong carrier/country build ("About SCAS" shows it), wrong target terminal (use MA-3 if unsure), carrier/maker limits (read: EN751, pages 166-167).
- Misplaced positions: Rendering Size / Font size in SCAS differs from phone display area/font; fix by setting Rendering size and File output RS tag to the real effective area (read: EN751, pages 168-169).

### Differences between variants and versions

#### 740 versus 751 (EN) - measured by line diff (read: EN740, page 1-174; EN751 pages 1-174)

- Manual version 7.4.0 to 7.5.1. Revision entry 7.5.1 (2007/12/5): "Added Windows Vista to the support OSs (Windows 2000 was deleted)", "Corrected the description of the esect sample". Same revision lines 7.2.0 (2006/03/31 First Release), 7.3.0 (2006/05/19, edit function for Play Event added), 7.4.0 (2006/10/03: quantize selection bar, Create-Event-by-drag-and-drop strengthened, sort in Object Registration, item selection in Graphics Track List Edit, output of CAS importable by SCAS-MA2-SMAF, misc) (read: EN751, page 4).
- OS/hardware: 740 "Windows 2000, Windows XP"; 751 "Windows XP, Windows Vista" with separate Vista requirements (Pentium 4 2.4 GHz, 512 MB) and the UAC note. Install text still mentions Windows 2000/XP in 751 (leftover).
- Sample chapter: 740 text said "start multiple emulators" and "Multiple LCD screen information can be registered at the Display Size tab ... Input the smallest size ... at the Origin Designation tab"; 751 says "start emulators" and adds "checking the Origin designation guideline of the Display menu is needed".
- No functional UI difference appears in the diff between 740 and 751 for EN (measured). KR, SC, KD, SB show the same pattern (OS/Vista rows, wording, a few typographic fixes) (measured: difflib).
- Sample files in the packages differ in size/date: 740-g samplecas dated 2005-06-29; 751-g samplecas dated 2007-10-29 (size changes, e.g. layout.cas 119673 to 140031 bytes); 752-j banner1.cas and wipe1.cas were re-saved on 2007-07-26 (measured: file listing).
- Product file sizes: setup.inx 222568 (740) to 231128 (751) bytes, data1.hdr 42090 to 79218, data2.cab 16273772 to 16102083 (measured: file listing). The reason is not documented.

#### Global builds: EN, KR, SC (751) (measured / read)

| Aspect | EN | KR | SC |
|---|---|---|---|
| Effective display area | 120 x 130 | same (read: KR751, page 18) | same (read: SC751, page 5) |
| Score Track editing | HV and Audio | Audio only: spec text "스코어 트랙 편집(오디오에만 대응)"; Chapter 6 has no HV Event or HV Registration section; the menu text says "HV-Script 편집을 할 수 없습니다" (cannot edit HV-Script); HV Event still in the drag-and-drop list (read: KR751, pages 8, 27, 118-125) | HV and Audio, same as EN (read: SC751, pages 8, 105-114) |
| Bitmap Text Event | present | present (read: KR751, page 56) | present in sections 3.1.3 and drag-drop list; the Graphics Track "type of Events" list omits it (read: SC751, page 48) |
| Display Time range text | 0 to (2097151 - Lifetime) (read: EN751, page 72) | 0 to 2147483647 (read: KR751, pages 73-84) | 0 to 2147483647 (read: SC751, pages 62-73) |
| Text import line | divided into pieces of 128 bytes (read: EN751, page 44) | limited to 128 bytes (read: KR751, page 45) | cut at 128 bytes (read: SC751, page 38) |
| Mid-file edit function list | no external characters | "외부 폰트 편집" listed but no section | "外国字编辑" listed but no section |
| Install folder name | "EN" | "KR" folder with Help, conf | "SC" folder with Help, conf |
| Chapter 3 first step | "MA-5 or MA-7" with Tool Setting dialog | same | same |
| Time Axis wording | horizontal | KR page 42 writes the time axis as "vertical axis" (translation slip) | |
| Wipe-count sample (swipe sample, wipe Sequence) | "Designate number ... 40" | 740: "10", 751: "28" | |

EN, KR and SC all lack gaiji registration, Userfont folder, Q-VGA/QQ-VGA chapters, ES tag, emoji palette. The KR/SC revision history text is the same as EN.

#### Japanese builds: KD (KDDI), SB (SoftBank), EM (EMOBILE) (read: KD752, SB752, EM752)

Titles: "SMAF 表示系コンテンツ作成ツール for KDDI / for SoftBank / for EMOBILE" (read: KD752 / SB752 / EM752, page 1). Same SCAS-MA7-SMAF program name and structure as the global manual, plus:

| Feature | KD (KDDI) | SB (SoftBank) | EM (EMOBILE) |
|---|---|---|---|
| Version/date | 7.2.0 to 7.5.1 history | same | revision history only "7.5.1 2007/12/5 新規作成" (first release) (read: EM752, page 4) |
| Q-VGA SMAF effective size | 240 x 240 | 240 x 260 | 240 x 260 |
| QQ-VGA SMAF effective size | 120 x 120 | 120 x 130 | 120 x 130 |
| Guideline text | "Q-VGA 高詳細LCD", font sizes up to 4 kinds in Q-VGA, 1 kind in QQ-VGA | same | same |
| Font size selection | Q-VGA: nearest size equal or smaller than the content's size among the phone's sizes; QQ-VGA: content font size ignored, phone's single font used | same | same |
| Rendering size (RS tag) to choose | 240x240 (Q-VGA) / 120x120 (QQ-VGA) | 240x260 / 120x130 | 240x260 / 120x130 |
| Character Code (Graphics Track Information) | fixed: carrier-specific | selectable: PDC or UTF-8, linked to the radio button in the SMAF generate dialog | fixed "Shift JIS" |
| Character Code (Contents Info) | fixed | "SoftBank PDC / Unicode" selectable, linked to the generate dialog | fixed |
| Accumulated memory indicator ("積算メモリインジケータ") | absent | present in the Memory Usage pane and View > Indicator (3 indicators) | present |
| CAS version 9 line in CAS File Info | absent (lists up to version 8) | present | present |
| ES tag in Contents Info | present (enabled only when Copy Status is editable) | present | present |
| Emoji in text | "絵文字" palette in Text and Text Block dialogs (button [>>] opens a character palette dialog with registered emoji and external characters); samples use "KDDI 絵文字" | same palette; sample text still says "KDDI 絵文字" | sample says "EMOBILE 絵文字"; animated-emoji sentence removed |
| Install | MA-5 emulator mode lines present | same | MA-5 emulator lines removed (no MA-5 CPU/memory rows); Chapter 3 "MA-5 or MA-7" paragraph replaced by "2. 仕向け" (destination); "install, then restart the PC" |
| Score Track | "編集対象となるスコアトラックは、SMAF/MA-5 およびSMAF/MA-7" present in 752 for SB and EM, not in KD (diff) | | |

Common to all Japanese builds (read: KD752 pages 8-9, 17-23, 33, 71-73, 91-93, 101-104, 125-127, 134-137):

- Edit function list adds "外字編集" (external character edit); Tool menu item "外字編集(U)..." opens the external character edit window: character code is selected and a grid is painted with drawing tools; external characters are stored as FontData inside the SMAF file. Files: .cft in the Userfont folder. Edit window menus: File (open/save CFT), Edit (cut, copy, paste, undo; import/export Windows Bitmap), Tool (point, line, rectangle, filled rectangle, circle, filled circle, fill, range select, transparent colour), View (toolbar, statusbar, split ratio, magnification). SMAF uses JIS code 0x0208 rows (ku) 14 and 15 as the external character area; XF import maps lyrics code points in this range to external characters. External characters work only for font size 12 Text/Text Block Events; changing the font size to a value other than 12 silently converts external characters to full-width spaces (read: KD752, pages 91-92, 136-137). Bitmap Text Event is recommended for other sizes/fonts.
- Chapter 2 section "Q-VGA? QQ-VGA?" (7.1 definition, 7.2 Q-VGA guideline with example terminals A (fonts 12x12, 16x16, 24x24, 32x32, "Q-VGA mode") and B (16x16, 24x24), 7.3 QQ-VGA guideline (font 12x12 only, "QQ-VGA mode")) replaces the MA-5/MA-7 model; example Q-VGA content uses RS tag width 240 and font sizes 12x12, 16x16, 20x20, 24x24, 32x32 (five sizes) (read: KD752, pages 17-22).
- Contents Information > Terminal Information: Available Memory selects "QVGA mode" or "QQVGA mode" instead of a numeric range / "QQ-VGA 16bit fixed"; Max image size 0 to 32767 (read: KD752, pages 104, 129-130). The Terminal Information dialog has a Font tab (font size applied in the emulator; with MS Gothic as Windows standard font the size is corrected to the nearest bitmap size, so the display can differ slightly) and a Limitation tab with "Q-VGA mode / QQ-VGA mode" selection (read: KD752, pages 126-127).
- Drag and drop file list identical; the Event menu "New" list in JP omits Bitmap Text although the Event and drag-drop list include it.
- Text file import: long strings "are cut at 128 bytes" (read: KD752, page 48).
- XF import restriction added: language information of the XF lyric header must be "JP"; ruby/yomigana are ignored (read: KD752, pages 108-110).
- Mixer: Pan default 64 stated (read: KD752, page 113).
- Wipe is called 色替え (colour change). Sample files wipe1.cas, swipe.cas, banner1.cas, blink.cas, colorblink1.cas, fade1.cas, travel1.cas, layout.cas, origin.cas; the sample text mentions KDDI emoji (in KD/SB) or EMOBILE emoji (EM). The Wipe-sequence sample says "ワイプ設定文字数指定を10" (10 characters) whereas EN says "40" (read: KD752, page 159; EN751, page 172).
- Image Tile Event dialog (JP): parameter text mentions only the coordinate system (colour not used) (read: KD752, page 77).
- Common: Score Track editable only for HV and Audio, same limits 1/64/32, same 50/128 image limits, same banner copy 15 and simultaneous 16/16 rules (read: KD752, pages 44, 51, 152-153).
- Japanese builds describe sending by e-mail attachment, web download, external memory; and carrier support (read: KD752, pages 154-155) - same as EN.

KD740/SB740 versus KD752/SB752: only the Windows Vista/OS rows, UAC note, a changed install name wording, the 5.7 sample text (re-register 96x104 and 120x117 terminals and check the Origin designation guideline), and revision rows (7.5.1) differ (measured: difflib).

### Open points (what the manuals do not say)

- Exact SMAF chunk structure written by SCAS; the manual only names chunk tags in XF import (XFIH, XFKM) and nothing about the SMAF Graphics (GTRK?) chunk layout, compression of images (JPEG pass-through or re-encoded), PNG-to-SMAF conversion, quantisation of audio. Not stated.
- Image conversion: "reduced to 256 colours" using a 3:3:2 palette (smaf_8bit_palette.act, 768 bytes) is the only statement; dithering method not stated.
- Format of WAVE/AIFF accepted (sample rate, bit depth, channels), how it is encoded into SMAF audio, and size limits of audio: not stated.
- Whether SCAS validates Contents Type / Copy Status value lists per carrier: lists exist only in dialog pictures.
- Start Time Delay: named in the Edit > Play Information description but no range or unit given.
- MIDI Time Code frame rate and device list not stated.
- Quantize Selection dialog values not stated.
- Tool Setting dialog (first startup screen choosing MA-5 or MA-7 emulator, called "Tool Setting" on page 19) content not described beyond the two choices.
- Banner copy count formula (how Obj and Copy are derived from window size, Event size, margin) is not given; only the example line format is documented.
- Fade styles list is not given in text; Auto layout styles not given; HV-Script format is delegated to a separate format guide not provided; Text Block rendering details (line spacing unit) not given.
- Where the transparent colour of PNG/JPEG goes in the output, and how Text Event transparency interacts with colour reduction beyond the sentence about matching reduced colour.
- Real file names/limits of the Help and "conf" terminal files are not listed in the manual (the .cfg files inside the data cabinets were not opened).

---

## Files shipped under D:/GitHub/edifon-ref/yamaha/SMAF Multimedia Tools (names and sizes, nothing executed)

(measured: directory listing)

Seven package folders. Only the four SCAS-MA7 folders have manuals covered above. The three SCAS-MA2-SMAF-260 folders are an older SCAS generation with HTML help; their help pages were not read for this fragment.

### SCAS-MA7-SMAF-751-g/ (global, v7.5.1; exe dated 2007-09-12 for installer files, PDFs 2008-01/03)

| File | Size (bytes) |
|---|---|
| exe/SCAS_UM_EN.pdf | 2,752,612 |
| exe/SCAS_UM_KR.pdf | 3,004,718 |
| exe/SCAS_UM_SC.pdf | 3,018,719 |
| exe/data1.cab | 344,520 |
| exe/data1.hdr | 79,218 |
| exe/data2.cab | 16,102,083 |
| exe/engine32.cab | 470,174 |
| exe/layout.bin | 455 |
| exe/setup.exe | 118,736 |
| exe/setup.ibt | 390,503 |
| exe/setup.ini | 473 |
| exe/setup.inx | 231,128 |
| exe/icon/app.ico, cas.ico | 13,302; 2,550 |
| exe/links/img/but_gprs.jpe, smaf-entertainmentc-full.jpe | 3,138; 64,684 |
| samplecas/banner1.cas, blink.cas, colorblink1.cas, fade1.cas, layout.cas, origin.cas, swipe.cas, travel1.cas, wipe1.cas | 35,811; 26,367; 26,417; 32,701; 140,031; 26,287; 28,674; 27,182; 26,376 |
| samplepalette/smaf_8bit_palette.act | 768 |

### SCAS-MA7-SMAF-740-g/ (global, v7.4.0)

exe/SCAS_UM_EN.pdf 2,734,966; SCAS_UM_KR.pdf 2,999,876; SCAS_UM_SC.pdf 2,744,637; data1.cab 343,971; data1.hdr 42,090; data2.cab 16,273,772; engine32.cab 470,174; layout.bin 455; setup.exe 118,736; setup.ibt 390,503; setup.ini 473; setup.inx 222,568; icon/app.ico 13,302, cas.ico 2,550; links/img as above; samplecas (9 files: banner1 33,729; blink 25,681; colorblink1 25,687; fade1 30,557; layout 119,673; origin 25,569; swipe 24,898; travel1 25,916; wipe1 25,666); samplepalette/smaf_8bit_palette.act 768.

### SCAS-MA7-SMAF-740-j/ (Japan, v7.4.0, KDDI and SoftBank manuals)

exe/SCAS_UM_KD.pdf 3,634,321; SCAS_UM_SB.pdf 3,877,751; data1.cab 343,971; data1.hdr 42,090; data2.cab 16,273,772 (identical sizes to 740-g, so the installer payload is the same size; contents not compared); engine32.cab 470,174; layout.bin 455; setup.exe 118,736; setup.ibt 390,503; setup.ini 473; setup.inx 222,568; icon, links as above; samplecas (same 9 sizes as 740-g); samplepalette/smaf_8bit_palette.act 768.

### SCAS-MA7-SMAF-752-j/ (Japan, folder name 752, manuals are version 7.5.1; KDDI, SoftBank, EMOBILE)

exe/SCAS_UM_EM.pdf 4,406,811; SCAS_UM_KD.pdf 3,406,479; SCAS_UM_SB.pdf 3,546,234; data1.cab 344,520; data1.hdr 79,218; data2.cab 14,573,312; engine32.cab 470,174; layout.bin 455; setup.exe 118,736; setup.ibt 390,503; setup.ini 473; setup.inx 231,077; icon, links as above; samplecas: banner1 39,295; blink 25,681; colorblink1 25,687; fade1 30,557; layout 119,673; origin 25,569; swipe 24,898; travel1 25,916; wipe1 29,803; samplepalette/smaf_8bit_palette.act 768.

Observation (measured sizes; the "InstallShield" attribution is my inference from the file names, not stated anywhere): the installer is an InstallShield-style set (setup.exe, setup.ini, setup.inx, setup.ibt, layout.bin, data1.cab/hdr, data2.cab, engine32.cab); data2.cab is about 16 MB in 740/751 and 14.6 MB in 752-j; setup.exe and engine32.cab are byte-size-identical in all four MA7 packages (118,736 and 470,174), so the engine is unchanged. The cab contents (the SCAS executable, DLLs, emulator, HV engine, terminal .cfg files, emoji data) were not unpacked or inspected here. (Open point: the executable's own capabilities beyond the manual.)

### SCAS-MA2-SMAF-KD-260-j/, SCAS-MA2-SMAF-UTF8-260-e/, SCAS-MA2-SMAF-VF-260-j/ (older generation, v2.6.0, HTML help)

Each has data1.cab 342,2xx; data1.hdr ~10.7 kB; data2.cab (KD 1,396,061; UTF8-e 1,289,774; VF 1,485,665); engine32.cab 470,174; layout.bin 455; setup.exe 118,736; setup.ibt 390,503; setup.ini ~490; setup.inx ~207 kB; icon/cas.ico 2,550 and scas.ico 13,302; help/ with ymhlg.png, samplecas (banner1, blink, colorblink1, fade1, layout, origin, travel1, wipe1 .cas, dated 2002-2004; KD and VF copies are identical in size) and samplepalette/smaf_8bit_palette.act 768. KD-260-j additionally ships a full HTML help tree (help2-5.html ... help4-3.html, main.html, leftpain.html, about 100 GIF screenshots under help/image/). These are not part of the manuals read here.

---

Source marker keys are expanded to paths relative to D:/GitHub/edifon-ref/text/. Statements marked (measured: ...) come from my own inspection of shipped files (ini files, strings of the exe files, a rendered PDF page), not from the manual text.

## Master Volume Converter (MVC)

### Purpose

MVC-MA7 is a Windows tool (Windows 2000 / XP) that changes volume values inside finished mobile-phone music files. It exists as six packages (see "Differences between variants"). Per format it edits (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt in Japanese, page 5):

| Input format | What is controlled |
|---|---|
| SMAF/MA-2 | ChannelVolume of each channel (1 to 16 and the ADPCM channel) |
| SMAF/MA-3, SMAF/MA-5 | MasterVolume (whole volume) |
| SMAF/MA-7 | MasterVolume and MaxGain |
| MFi 2.0 (NEC N503, MA-2) | ChannelVolume of each channel |
| MFi 3.0, 3.1, 4.0 (NEC, MA-3/MA-5/MA-7) | MaxGain, and all master volumes in relative mode |

Two control kinds exist: relative increase/decrease in dB, and absolute value (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5). Optional effect-volume adjustment ("Regulate Chorus") exists for MA-7 / MFi 4.0.

### Inputs and outputs

| Item | SMAF packages | MFi(N) packages |
|---|---|---|
| Input file | .mmf, SMAF/MA-2, MA-3, MA-5, MA-7 (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5; GUI drop target takes .mmf, Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 21) | .mld, MFi 2.0, 3.0, 3.1, 4.0 (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 5 and Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 19) |
| Changes written to the output | "Change of volume" and "ATSig change of A0 tag" (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5) | "Change volume" and "date information, support information" (Japanese: 音量を変更 / date 情報、サポート情報) (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 5) |
| Output location (GUI) | folder "MVC-MA7_output" created in the same folder as the input file, same file name (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 22) | same, .mld (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 19) |
| Output location (command line) | file named with -o, extension .mmf required (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) | file named with -o, extension .mld required (read: Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 8) |
| Result log | MVC-MA7_result.txt in the folder of MVC-MA7.exe, written when "Output result to file" is checked (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23). Page 22 spells the name "MVC-MA7_result.text", page 23 and 11 spell it ".txt" (manual inconsistency) | same |
| Overwrite | GUI asks once; command line overwrites silently (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) | same |
| Not-changed parts | Everything not mentioned above is not stated; the manual does not list what else is kept or rewritten. The manual lists no other parameter (velocity, expression, voices, wave/HV/StreamPCM tracks, tempo) as modified. | same |

Environment: Windows XP or 2000, Pentium/Celeron or compatible 266 MHz or faster, 64 MB or more memory, 40 MB or more disk plus space about the total size of the input files (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5). Installation: two files, MVC-MA7.exe and MVC-MA7.ini, in any directory, no installer (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 6).

### Functions and settings

#### Volume setting methods (GUI Table 4-2, command line Table 3-1)

| Method | Meaning | Source |
|---|---|---|
| Relative increase/decrease (dB) | Value in dB added to the existing volume. MA-2: all channel volumes change uniformly, balance kept. MA-3/MA-5: all master volumes change, balance kept. MA-7: MaxGain and all master volumes change, balance kept. "First, change MaxGain within the range of 0dB to -12dB and then change the master volume." | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 14) |
| Absolute value | Volume value in the file replaced by the given value. MA-2: if several volumes exist in the same channel, all are replaced by the given value. MA-3/MA-5: if several master volumes exist, all are replaced. MA-7: MaxGain is replaced (master volume is not touched in absolute mode). Note: replacing multiple volumes by one value can destroy the original balance. | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 14) |

#### Parameter ranges

| Parameter | Range | Unit / steps | Where | Source |
|---|---|---|---|---|
| Relative dB | -60 to 60 | dB (command line: "-60 to 60"; ini DB_VALUE -60.0 to 60.0) | all formats | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) |
| MaxGain absolute (MA-7, MFi 3.x/4.0) | 0 to -12 | dB, "Increase and decrease 0 to -12 in 0.5 steps" (command line) | -mg | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 8) |
| MasterVolume absolute (MA-3/MA-5) | 0 to 127 | MIDI-style value | -mv | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |
| ChannelVolume absolute, SMAF/MA-2 | 0 to 127 | value, per channel | -c1 to -c16, -ca | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |
| ChannelVolume absolute, MFi 2.0 | 0 to 63 | value, per channel | -c1 to -c16 (the MFi C manual lists -c1 to -c16 only, no -ca; the ini has CV_VALUE_ADPCM) | (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 13; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 8) |
| Volume values shown in log, SMAF | Volume 0 to 127; Gain 0 to 24; effect level 1 to 127 | | | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24) |
| Volume values shown in log, MFi | MFi 2.0 0 to 63; others 0 to 127; Gain 0 to 24 | | | (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 22) |
| Default of a missing channel volume | 99 (SMAF/MA-2, in relative mode used as the base value); 63 for MFi 2.0 | | | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 25; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 22) |

MaxGain in the log is shown as 0 to 24 while the user value is 0 to -12 dB (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24). The manual does not state the mapping between the log value and dB. Inference (not stated): 24 equals -12 dB limit with 0.5 dB steps. Example in the absolute figure shows Before Gain 24, After Gain 12 for an MG setting that is not stated (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23).

#### Volume conversion rule (relative mode)

- "When the volume increase and decrease value is designated in dB value, dB conversion to the volume is performed and inverse dB conversion is performed after increasing and decreasing the designated value." (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 14)
- The dB table differs between SMAF/MA-2 and SMAF/MA-3, MA-5, MA-7, so results for the same dB value may differ slightly. For MFi: MFi 2.0 and MFi 3.0/3.1/4.0 use different tables (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 14; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 12).
- The tables and the formula are NOT given in the manual. The example logs give sample points at -12.0 dB (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 20):

| Before | After at -12.0 dB | Format |
|---|---|---|
| 99 (default, inserted) | 51 | SMAF/MA-2 (channel volume 0 to 127) |
| 100 | 51 | SMAF/MA-3, MA-5 |
| 127 | 64 | MA-7, MFi 3.x/4.0 |
| 125 | 62 | MA-7 |
| 123 | 62 | MA-7 |
| 113 | 57 | MFi 3.0/3.1/4.0 |
| 95 | 48 | MFi 3.x/4.0 |
| 80 | 40 | MFi 3.x/4.0 |
| 64 | 32 | MFi 3.x/4.0 |
| 48 | 24 | MFi 3.x/4.0 |
| 32 | 16 | MFi 3.x/4.0 |
| 16 | 8 | MFi 3.x/4.0 |
| 0 | 0 | MFi 3.x/4.0 |
| [63] default inserted | 31 | MFi 2.0 (0 to 63) |
| 50 | 25 | MFi 2.0 |

  These look like value times about 0.5 for -12 dB (not stated; a modelled observation, not a manual rule). The 100 to 51 and 99 to 51 pairs show the table is not a pure x0.5 (observation only).

#### Volume events changed in the file

- SMAF/MA-3, MA-5, MA-7: MasterVolume events (all of them, in every MTR, listed per time point). The log lists several master volume changes at different times (for example 0.000, 30.588, 31.060, 31.528 s) so volume events that occur later in the sequence are all converted in relative mode (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23).
- SMAF/MA-2: ChannelVolume events per channel, shown as "1(MTR1)" i.e. channel(MTR) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24).
- Window detail shows only the first changed volume per channel / first master volume; the log file has all (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 9).
- Time of each changed volume ("Point[sec]") is from the head of the music, 3 decimals, no Start Point correction (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24).
- MasterVolume missing before the first note: error -30 "Can not find MasterVolume." MaxGain missing: error -43 "Can not find MaxGain." (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27). For MFi the -43 description is: MaxGain missing, or missing before the first MasterVolume, or before the first note message (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 23).

#### Missing channel volume (SMAF/MA-2 and MFi 2.0)

| Case | Action | Source |
|---|---|---|
| SMAF/MA-2, channels 1 to 16, no channel volume before first note message | Insert a channel volume with duration 0 at the head of the sequence data and shift Start Point and Stop Point in the Seek & Phrase Info Chunk | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15) |
| SMAF/MA-2, ADPCM channel, none before first note | Insert a channel volume with duration 1 at the Start Point position of the sequence data and shift Stop Point in the Seek & Phrase Info Chunk | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15) |
| Both | Duration in the ATR chunk is adjusted so the position of "End of Sequence" does not change | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15) |
| MFi 2.0 | Insert channel volume with duration 0 at the head of the sequence data. If a note is at the song start, it is inserted right before it; for a drum note the effect of the volume may take time to apply | (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 12) |
| Relative mode, MA-2 | Missing volume computed as "default value 99 plus the dB delta"; log shows "[99]" in Before Volume | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 25) |
| Absolute mode, missing volume | Before Volume is "---" | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24) |
| Absolute mode MA-2, no channel enabled | "Not converted - Not Exist Target Volume" (code 0) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 26) |

#### Regulate Chorus (Distortion/Compressor) (SMAF/MA-7 and MFi 4.0 only)

- Checkbox in GUI (ini REGULATE_CHORUS=ON/OFF); -e on the command line. Added in version 1.1.0 (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 3).
- Purpose: with some effect types the total volume reduction does not reduce the effect output. Enabling the option makes the effect volume follow the total volume. Applicable effects: Distortion, Overdrive, Amp Simulator, Compressor. Recommended when these effects are used (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 12).
- What is changed: the effect SendLevel and Return Level (ChorusSend / Return Level) are changed; the log prints them as "Before Level / After Level" with (R) for Return and (S) for Send, range 1(R) to 127(R) and 1(S) to 127(S). Example at -12.0 dB relative: 64(R) to 32(R) and 127(S) stays 127(S) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23). The channel number and MTR of the changed SendLevel is logged (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24). For MFi 4.0, Audio channels are logged as "channel(trac:A)", e.g. "1(trac0:A)" (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 22).
- Example absolute in MFi 4.0: 64(R) to 32(R), 127(S) to 64(S) (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 21). The formula and which events (e.g., effect set-up exclusive messages) are edited is not stated.
- When the option is not checked the Before/After Level columns are blank (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 24).

#### Main dialog (GUI variants)

| Element | Behaviour | Source |
|---|---|---|
| Title bar | Only "MVC-MA7" shown; file names are not shown because multiple files are batch processed | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 7) |
| System menu (icon or right-click title bar) | Move(M), Close(C), "about MVC-MA7" (version dialog) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 7; Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 8) |
| Close button / Alt+F4 | Ends the application | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 6) |
| Close/Stop button | "Close" while idle; "Stop" during conversion; Stop aborts and returns to "Close" | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 8) |
| List columns | Name (file), Result (OK/NG), Detail | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 9) |
| Detail text | "[MA-2]", "[MA-3]", "[MA-5]", "[MA-7]" (MFi: "[MFi2.0]", "[MFi3.0]", "[MFi3.1]", "[MFi4.0]"); "Not Converted - NotExistTargetVolume" (OK, blue); error text (NG, red); "100->127" conversion info; "Ch1=99" for inserted channel volume (MA-2) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 9; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 9) |
| "Output result to file" checkbox | Writes MVC-MA7_result.txt | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 11) |
| Regulate Chorus (Distortion/Compressor) checkbox | See above | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 12) |
| File counter | "Converting : XX/XXX" during; "Converted /OK/Total : XX/XX/XXX" after (converted count, OK count, all dropped files) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 13) |
| Progress bar | Share of processed files (errors included) of designated files | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 13) |
| Relative button + dB edit box | Enables relative input, disables absolute input; -60 to 60 | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15) |
| Absolute button | Enables absolute inputs, disables relative | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |
| Per-channel enable buttons (MA-2 / MFi 2.0) | Choose channels whose volume is replaced; all disabled at startup | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |
| Channel volume edit (MA-2 / MFi 2.0) | 0 to 127 (MA-2); 0 to 63 (MFi 2.0) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 13) |
| MasterVolume edit (MA-3, MA-5) | 0 to 127 | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |
| MaxGain edit (MA-7 / MFi 3.x, 4.0) | 0 to -12 dB. The figure in the procedure text mentions "-20.0" in one caption while the stated range is 0 to -12 (manual inconsistency) | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16; Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 20) |
| Overwrite Confirmation dialog | Shown if the output file exists; "Yes" overwrites all later files, "No" stops the current processing | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 16) |

Operating procedure (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 19 to Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 22): 1 start MVC-MA7.exe; 2 pick relative or absolute and set values (enable channels for MA-2 / MFi 2.0); optionally tick Regulate Chorus; 3 drag and drop .mmf (or .mld) file(s), multiple allowed; 4 on success the MVC-MA7_output folder is created next to the input file.

#### Initial setting file MVC-MA7.ini ([SETTING] section)

| Key | Range / default in sample | Rules | Source |
|---|---|---|---|
| TARGET_FILE | 0 (SMAF), 1 (MFi) | "Do not change." A wrong value gives message box "Initial file parameter error." | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 17; Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27) |
| DB_VALUE | -60.0 to 60.0, sample 0.0 | Out of range is clamped; invalid or empty gives 0; saved on exit | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 17) |
| MV_VALUE | 0 to 127, sample 100 | invalid or empty gives 0; saved on exit; SMAF only | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 17) |
| MG_VALUE | 0 to -12, sample -12.0 | invalid or empty gives 0; saved on exit | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 18) |
| CV_VALUE1 to CV_VALUE16, CV_VALUE_ADPCM | 0 to 127 (SMAF) or 0 to 63 (MFi), sample 100 | out of range clamped; invalid gives 0; saved on exit | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 18; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 16) |
| REGULATE_CHORUS | ON / OFF, sample ON | last state saved on exit | (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 18) |

(measured: shipped MVC-MA7.ini files in D:/GitHub/edifon-ref/yamaha/Master Volume Converter (MVC)/*/ : SMAF GUI e and j: TARGET_FILE=0, DB_VALUE=0.0, MV_VALUE=100, MG_VALUE=-12.0, CV_VALUE1..16=100, CV_VALUE_ADPCM=100, REGULATE_CHORUS=ON. MFi GUI: TARGET_FILE=1, DB_VALUE=0.0, MG_VALUE=-12.0, CV_VALUE1..16=63, CV_VALUE_ADPCM=63, REGULATE_CHORUS=ON, plus a stray MV_VALUE=100 line at the end. SMAF C (DOS): TARGET_FILE=0, DB_VALUE=0.0, MV_VALUE=100, MG_VALUE=-12.0. MFi C: TARGET_FILE=1, DB_VALUE=0, MG_VALUE=-12.0.) The MFi manual page 15 shows CV_VALUE=100 in its sample while the shipped ini has 63 and the range is 0 to 63 (measured vs read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 15).

### Exact rules the manual states

- Relative and absolute settings are mutually exclusive in the GUI (one button enables one, disables the other) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 15).
- In the command line, relative (-db) wins over absolute (-mg, -mv, -c*) when both are given; for a repeated option the later one wins (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 10).
- MasterVolume of MA-7 is changed only in relative mode (absolute mode replaces only MaxGain) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 14).
- MFi 4.0 / MA-7 effect adjustment: see above.
- The tool does not report or alter: velocity, expression, program/voice, tempo, wave/HV/StreamPCM data. The manual is silent on these (not stated). Only the log entries "MTR7" (MA-7), "MTR5" (MA-3), "MTR6" (MA-5), "MTR1" (MA-2 example) show which MTR is touched (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 23).
- ATSig change of A0 tag (SMAF output) and "date information, support information" (MFi output) are written; the manual does not say what values (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 5; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 5).
- Errors -27 and -28 concern the ATSig: "Illegal ATSig" when for MA-2 an OPDA exists and ATSig exists in CNTI, or for MA-3/MA-5 ATSig exists in CNTI; "Not exist ATSig(A0)" when A0 is missing (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27).

### Command line (MVC-MA7-C.exe, "C" variants, DOS/console)

Syntax: MVC-MA7-C {-i input} {-o output} {-db dB | -mg dB | -mv n | -c1 n ... -c16 n | -ca n} {-l log} {-e} {-h} {-v}. Options in braces can be omitted (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8). The manual does not show the exact order or a complete example command line.

| Switch | Value | Meaning | Source |
|---|---|---|---|
| -i file | path | Input file (SMAF .mmf / MFi .mld). Path over 256 bytes is an error | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) |
| -o file | path | Output file, extension .mmf (SMAF) or .mld (MFi) is mandatory; existing file is overwritten; over 256 bytes is an error | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 8) |
| -db x | -60 to 60 | Relative change in dB | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) |
| -mg x | 0 to -12 in 0.5 steps | Absolute MaxGain (MA-7 SMAF; MFi 3.0/3.1/4.0) | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) |
| -mv n | 0 to 127 | Absolute MasterVolume (MA-3/MA-5) (SMAF only) | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8) |
| -c1 to -c16 n | 0 to 127 (SMAF/MA-2), 0 to 63 (MFi 2.0) | Absolute ChannelVolume of channel 1 to 16 | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 8; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 8) |
| -ca n | 0 to 127 | Absolute ChannelVolume of the ADPCM channel (SMAF/MA-2). Not listed in the MFi C table (page 8 to 9 lists -c1 to -c16) but section 4.2 of the MFi manual refers to "-c1 to -ca" | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 9; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 9) |
| -l file | path | Write log file (over 256 bytes is an error) | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 9) |
| -e | | Effect volume adjustment (MA-7 / MFi 4.0) | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 9) |
| -h | | Print option list | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 9) |
| -v | | Print version, 3 digits, example "MVC-MA7-C Ver.1.1.0 (Dec 12 2005 10:00:00)" | (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 9) |

Rules for a missing or mismatching option (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 10):

| Situation | Behaviour |
|---|---|
| none of -db, -mg, -mv, -c1 to -ca given | relative conversion using INI DB_VALUE |
| -mv given, input is SMAF/MA-2 | warning "Not converted - Not Exist Target Volume" |
| -mv given, input is SMAF/MA-7 | absolute conversion using INI MG_VALUE |
| -mg given, input is SMAF/MA-2 | warning "Not converted - Not Exist Target Volume" |
| -mg given, input is SMAF/MA-3 or 5 | absolute conversion using INI MG_VALUE |
| only -c1 to -ca given, input is SMAF/MA-3 or 5 | absolute conversion using INI MV_VALUE |
| only -c1 to -ca given, input is SMAF/MA-7 | absolute conversion using INI MG_VALUE |
| MFi: only -mg given, input MFi 2.0 | warning "Not converted - Not Exist Target Volume" |
| MFi: only -c1 to -ca given, input MFi 3.0/3.1/4.0 | absolute conversion using INI MG_VALUE |

(read: Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 9 for the MFi rows). The C ini file holds only TARGET_FILE, DB_VALUE, MV_VALUE (SMAF), MG_VALUE. The manual states that for the C variants DB_VALUE is used when -db, -mg, -mv, -c1 to -ca are not given (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 11). Per-channel CV_VALUE keys are not used by the C ini (measured: shipped C ini has no CV_VALUE keys).

Log file format (-l): per input file a block: "IN:<input name>", SMAF kind (for example "SMAF/MA-2", "---" if unknown; MFi "MFi/2.0" etc.), "Result:OK Detail:Converted.(0)" or "Result:NG Error:<text>.(code)", "Data:<yyyy/mm/dd hh:mm:ss>" (spelled "Data" in the manual, the exe format string is "%Y/%m/%d %H:%M:%S" (measured: strings of MVC-MA7-C.exe)), "OUT:<output name>", a separator line of "=" characters, then a table with columns Point[sec], Channel/Track, Action, Before Volume, After Volume, and for MA-7 / MFi 3.x/4.0 also Before Gain, After Gain, and with effect adjustment Before Level, After Level (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 12; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 13). Action text: "Relative(-12.0dB)" or "Absolute". The sample for a failed file prints no OUT line (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 12).

Return value: the conversion result code (table in the next section) is the return value of MVC-MA7-C.exe; per Table 7-1 "Standard Output" carries the conversion result code and "Standard Error" carries the message (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 14; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 15). (measured: the rendered PDF page 14 shows Table 7-1 with only those two rows, no example.) Return value for success is 0 (also for "Not converted"), failures are negative numbers (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 15). Return values for -h and -v are not stated. Whether the process exit code is the negative number as such (for example -12 as 244) is not stated.

### Limits and error messages

File path length limit: over 256 bytes is an error (command line), see error -25 "File path is too long." and the processing is stopped (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27).

OK results (code 0): "Converted." (volume converted); "Not converted - Not Exist Target Volume" (volume not converted; with MA-2 or MFi 2.0 in absolute mode, no channel is enabled) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 26).

NG results, SMAF packages (code, message as printed). The manual's Description column is shifted relative to the Message column from -6 to -24 (for example, -6 "Chunk size error in OPDA." has the description "Tag size in CNTI is incorrect."), the same shift exists in the Japanese editions; so the wording of each description matches the message one row above or below. I list the messages and give the printed descriptions in order (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 26 to Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 15 to Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 16; Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-j/Doc/MVC-MA7-C-SMAF_UM_110.txt, page 15):

| Code | Message | Meaning (as printed, wording in neighbouring row where shifted) |
|---|---|---|
| -1 | Nonsupport Chunk ID. | Unknown chunk ID was found |
| -2 | Nonsupport File ID. | File ID is not MMMD |
| -3 | File size error. | File size error |
| -4 | Not exist CNTIChunk. | CNTI chunk is not present |
| -5 | Chunk size error in CNTI. | CNTI chunk size error |
| -6 | Chunk size error in OPDA. | (printed: Tag size in CNTI is incorrect; wording suggests: OPDA chunk size error) |
| -7 | Nonsupport Chunk ID in OPDA. | (printed: OPDA chunk size error) unsupported chunk ID in OPDA |
| -8 | Tag size error in OPDA. | tag with wrong size in OPDA |
| -9 | Chunk size error in Dch. | Dch chunk size error in OPDA |
| -10 | Chunk size error in Pro. | Pro chunk size error in OPDA |
| -11 | Chunk size error in MTR. | MTR chunk size error |
| -12 | Nonsupport Chunk ID in MTR. | unsupported chunk ID in MTR |
| -13 | Chunk size error in MspI. | MspI (printed as MtsI) chunk size error |
| -14 | Chunk size error in Mtsu. | Mtsu chunk size error in MTR1 to 7 |
| -15 | Chunk size error in Mtsp. | Mtsp chunk size error in MTR1 to 7 |
| -16 | Chunk size error in Mtsq. | Mtsq chunk size error in MTR1 to 7 |
| -17 | Sequence Data Error in Mtsq | Mtsq sequence data error in MTR1 to 7 |
| -18 | Exclusive Message Size Error in Mtsq | Mtsq exclusive message size error in MTR1 to 7 |
| -19 | Sequence data error in Mtsq. | (printed description: ATR chunk size error) |
| -20 | Exclusive message size error in Mtsq. | (printed: GTR chunk size error) |
| -21 | Chunk size error in ATR. | (printed: MSTR chunk size error) |
| -22 | Chunk size error in GTR. | (printed: Incorrect CRC exists) |
| -23 | Chunk size error in MSTR. | (printed: This file is not .mmf file) |
| -24 | File read error. / File write error. | Read/Write of the SMAF file failed (two messages in one row) |
| -25 | File path is too long. | File path name too long; processing is stopped |
| -27 | Illegal ATSig. | MA-2: OPDA exists and ATSig exists in CNTI; MA-3/MA-5: ATSig exists in CNTI |
| -28 | Not exist ATSig(A0). | ATSig(A0) not present |
| -29 | MTR of the different SMAF kind exists. | MTR of a different SMAF kind exists |
| -30 | Can not find MasterVolume. | MasterVolume not present before the first note message |
| -31 | Invalid StartPoint/EndPoint in MspI. | |
| -32 | Invalid StartPoint/EndPoint in AspI. | |
| -33 | Tag size error in CNTI. | |
| -34 | Illegal Exclusive message in Mtsq. | |
| -35 | Chunk size error in Atsq. | |
| -36 | Chunk size error in Awa. | |
| -37 | Sequence data error in Atsq. | |
| -38 | Sequence data error. | general-purpose sequence data error |
| -39 | Chunk size error in AspI. | |
| -40 | Folder open error. | OUTPUT folder open failed |
| -43 | Can not find MaxGain. | MaxGain not present |

Codes -26, -41, -42 do not appear in the SMAF table (not stated). Note that the "-22/-23" printed descriptions suggest the existence of a CRC check and a ".mmf extension" check (CRC wrong; "This file is not .mmf file"); the manual's message text for those two codes is not stated cleanly.

NG results, MFi packages (aligned in the manual) (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 23; Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 24; Master Volume Converter (MVC)/MVC-MA7-C-MFi-N-110-j/Doc/MVC-MA7-C-MFi(N)_UM_110.txt, page 15):

| Code | Message | Meaning |
|---|---|---|
| -24 | File read error. / File write error. | read/write of the MFi file failed |
| -25 | File path is too long. | path too long, processing stopped |
| -30 | Can not find MasterVolume. | MasterVolume missing before the first note message |
| -40 | Folder open error. | OUTPUT folder open failed |
| -43 | Can not find MaxGain. | MaxGain missing, or missing before the first MasterVolume, or before the first note message |
| -44 | No MFi file. | input is not an MFi file |
| -45 | Nonsupport File ID. | file ID is not "melo" |
| -46 | Header size error. | data size abnormal |
| -47 | Chunk size error. | header chunk size abnormal |
| -48 | Illegal number of Tracks. | track count abnormal |
| -49 | Subchunk size error. | |
| -50 | Nonsupport Chunk ID in Track. | track ID is not "trac" |
| -51 | Chunk size error in Track. | |
| -52 | Illegal number of Audio data. | |
| -53 | Nonsupport Chunk ID in Audio data. | audio data ID is not "adat" |
| -54 | Chunk size error in Audio data. | |
| -55 | Nonsupport version of MFi format. | MFi version not supported |

Message boxes (GUI) (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 27; Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 28):

| Message | Meaning |
|---|---|
| Initial file parameter error. | MVC-MA7.ini missing, or TARGET_FILE wrong; the tool does not start without the ini |
| Can not output the result to (path name). | result file cannot be written (name too long, exclusively opened, write-protected media); processing stops |
| Folder open error. | Output folder creation failed; processing stops |
| (path name) has already exist. Overwrite all? Yes/No | overwrite confirmation, shown only once |
| Finished the converting. | shown after processing, regardless of success or error |

(measured: strings of the SMAF MVC-MA7-C.exe also contain messages not in the manual, e.g. "'vers' chunk data is not supported.", "MasterVolume is specified incorrectly.", "AL-ToneSetting parameter(s) specified incorrectly.", "WT-ToneSetting...", "FM-ToneSetting...", "HV-ChannelSetting parameter specified incorrectly.", "AL-ChannelSetting...", "End of track is found at different times.", "Time Base is specified incorrectly.", "Loop setting is invalid.", "Internal buffer overflow.", "RAM size( %d bytes)overflow.", "Average Event Density( %d byte/sec)is out of range.", "Max Event Density( %d byte/sec)is out of range.", "Time code based time is not supported.", "Master Volume is out of range.", "Undefined error occured.". These look like a validation library for SMAF with tone / HV / AL channel settings, but nothing in the manual says they are used by MVC. They indicate the exe parses voice and channel set-up data. The exe contains "Ver1.1.0" and "[MA-%d, A0 = %s]".) The measured strings are only evidence for what text exists in the binary, not for when it is output.

### Differences between variants and versions

| Package | Language | Frontend | Format | Pages | Notes |
|---|---|---|---|---|---|
| MVC-MA7-SMAF-110-e | English | GUI (Win/MVC-MA7.exe) | SMAF MA-2/3/5/7 | 28 | full manual |
| MVC-MA7-SMAF-110-j | Japanese | GUI | SMAF | 26 | same content as e (checked: same ranges, ini, error codes, same description shift); Japanese revision history only says that REGULATE_CHORUS was added to the ini section (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-j/Doc/MVC-MA7-SMAF_UM_110.txt, page 3) |
| MVC-MA7-C-SMAF-110-e | English | console (Dos/MVC-MA7-C.exe) | SMAF | 16 | options -i -o -db -mg -mv -c1 to -c16 -ca -l -e -h -v |
| MVC-MA7-C-SMAF-110-j | Japanese | console | SMAF | 16 | same options; revision 1.1.0 added -e (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-j/Doc/MVC-MA7-C-SMAF_UM_110.txt, page 3) |
| MVC-MA7-MFi-N-110-j | Japanese | GUI | MFi 2.0/3.0/3.1/4.0 for NEC | 24 | no -mv / MV_VALUE use; channel volume 0 to 63 |
| MVC-MA7-C-MFi-N-110-j | Japanese | console | MFi | 15 | options as SMAF C without -mv |

MFi input device table (NEC model, device, MFi version): N902 MA-7 4.0; N901 MA-5 4.0; N900 MA-5 3.1; N506/N253 MA-5 3.1; N505/N252 MA-5 3.1; N2102 MA-3 3.0; N504/N251 MA-3 3.0; N503 MA-2 2.0 (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 5).

Revision history, English SMAF GUI: 1.0.0 (2005/12/19) first release; 1.1.0 (2006/02/17) Regulate Chorus checkbox, REGULATE_CHORUS ini key, changed Figures 7-1/7-2, effect volume in the log (read: Master Volume Converter (MVC)/MVC-MA7-SMAF-110-e/Doc/MVC-MA7-SMAF_UM_110_e.txt, page 3). C SMAF: 1.1.0 added -e (read: Master Volume Converter (MVC)/MVC-MA7-C-SMAF-110-e/Doc/MVC-MA7-C-SMAF_UM_110_e.txt, page 3). MFi GUI 1.1.0 added MFi 2.0 handling, N503, REGULATE_CHORUS (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 3).

The shipped exe files of GUI SMAF e/j and MFi are 253,952 bytes each, dated 2006-02-06, as are the C exes (measured: file listing); this suggests one code base for all six packages with TARGET_FILE switching SMAF/MFi (inference, not stated). Release notes in Doc/*.txt say only "Ver1.1.0 Newly released" (measured).

### Open points

- The dB-to-value and value-to-dB tables are not documented; only the sample points above.
- Exactly which MIDI-level events count as "MasterVolume" in SMAF/MA-3/5/7 (exclusive message?) and "ChannelVolume" (controller 7?) is not stated; the error names (Mtsq, exclusive message) suggest it parses exclusive messages.
- MaxGain value mapping between 0 to -12 dB and the log's 0 to 24.
- How the effect (Regulate Chorus) levels are computed and which parameters are edited.
- Return values for success of -h and -v; exact exit code mapping of negative codes.
- Whether wave/HV/StreamPCM tracks (MA-7 audio) are scaled: not stated. Only the master volume and MaxGain are changed in MA-7; the Audio channel is mentioned only for the effect SendLevel of MFi 4.0 ("trac0:A") (read: Master Volume Converter (MVC)/MVC-MA7-MFi-N-110-j/Doc/MVC-MA7-MFi(N)_UM_110.txt, page 22).
- Batch folder processing: only multi-file drag and drop (GUI); no wildcard or folder statement for the command line.
- Behaviour on Start Point when volume events are inserted in MA-3/5/7 is not stated.

## SMAF Time Controller (STC)

### Purpose

STC-MA7 adjusts the playback time of SMAF/MA-2, SMAF/MA-3, SMAF/MA-5 and SMAF/MA-7 files. Principal functions: SMAF playback time adjustment, SMAF output size adjustment, processing history (log) output (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 4). Console application without GUI; file STC-MA7.exe only (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 5). Manual version 3.1.0 (2006/04/07), revision history lists only 3.0.0 first creation (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 2). Environment: Pentium/Celeron or compatible 400 MHz or over, Windows 2000/XP, 40 MB disk, 64 MB memory (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 4).

The manual does not say it changes tempo, timebase, or note durations: the only stated effects are playback end time (cut), added time-gap (added silence), fade-out via channel volume, deletion of graphic chunks and size-driven shortening.

### Inputs and outputs

| Item | Detail | Source |
|---|---|---|
| Input | SMAF file via -i, or standard input when -i is omitted. Path over 256 bytes is an error | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| Output | SMAF file via -o, or standard output when -o is omitted. Path over 256 bytes is an error | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| Log | tab-delimited text, appended if the file exists; only when -l is given | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| File size limit | 1024 KB (1024k bytes) is the upper limit of a processable file (Japanese: "default 1024k bytes", read: SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 8). Error -32 and -42 mention "512k or 1024k" | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7; SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 8) |
| Return value | error codes of the table below are output as the return value and into the log | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 8) |

### Functions and settings (command line)

Usage line (measured: strings of STC-MA7.exe in the e package): "Usage: STC-MA7 [-t time][-p time]{-i in}{-o out}[-l log][-d][-f [step]][-m size:time]" with help lines "-t time cut time (msec)", "-p time add time (msec)", "-i input", "-o output", "-l logout", "-d delete graphic chunk delete set", "-f fade fade out (& step)", "-m size max size :dec time (byte:msec)", and a version line "STC-MA7 Version 3.1.0.1 : Tues Mar 7 18:00 JST 2006".

| Option | Value | Default | Meaning | Source |
|---|---|---|---|---|
| -t <Playback Time> | milliseconds | If omitted or t=0, 5000 ms is used | Target playback time. Error -10 if less than 0; error -11 if more than the playing time of the input SMAF | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6; SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 8) |
| -p <Time-gap> | milliseconds | If omitted, 5000 ms | Additional time-gap; error -20 if less than 0. The manual does not define where this gap is added (presumably after the end; not stated) | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| -i <path> | path | stdin | input file | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| -o <path> | path | stdout | output file | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| -l <path> | path | no log | Log; per file tab-delimited: input file name, playback time, additional time-gap, fade-out volume number, output file name, output file size, then line feed. On error: the input file name and its error code | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6) |
| -d | switch | off | Graphic chunk automatic deletion: graphic information in input is otherwise an error (-60 "Data including graphic information"); with -d graphic information is ignored (dropped) | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7) |
| -f [Volume Number] | integer | 12 if value not given | Fade-out: volume turned down within the last 5 seconds to the playback end. For MA-2, MA-3, MA-5 and MA-7 channel volume is used: events are inserted per channel, dividing the 5 seconds into the specified number of steps; all existing channel volumes in the fade-out period are deleted. Ignored when the playback time is less than 5 seconds. Error -75 for incorrect step number | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7; SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 8) |
| -m <Max Size(byte)>:<Adjustment Time(msec)> | byte:msec | none | Maximum output size: playback end time is shortened step by step by the Adjustment Time until the size fits. Error if the size cannot be reached even when no further shortening by the adjustment time is possible | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7) |
| -h | switch | | Help display and exit (exit stated in Japanese manual) | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7; SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 8) |
| -v | switch | | Version display and exit | (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7; SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 8) |

Example of the manual figure (page 9, "6 Input Example"; the text file has this section empty, the content is a screenshot) (measured: rendered PDF page 9 of STC-MA7_Um310_e.pdf): a command prompt shows the usage of a different build named "STC-MA7-CB" with extra options: "-c status copy status", "-n rename", "-u upsize limit". The example command "STC-MA7-CB -t 7000 -p 3000 -c 1 -i ramu.mmf -o ramu2.mmf -l log.txt -d -n -f 5 -m 2000:500 -u" and version "STC-MA7-CB Version 3.1.0.0 : Fri Feb 10 17:00 JST 2006". These options (-c, -n, -u) are not described in the text and not in the usage string of the shipped STC-MA7.exe (measured: strings), so they are not supported by the shipped tool as far as measured; the meaning of -c, -n, -u is not stated except the screenshot labels.

### Exact rules the manual states

- The tool sets the playback time of a SMAF file to a given millisecond value; -t default 5000 ms is also used for -t 0 (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 6).
- Time-gap addition and fade-out are separate options; fade-out is always the last 5 seconds before the (new) playback end (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7).
- Fade-out step count default 12 means 5000 ms divided into 12 volume events per channel (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7). The step volumes (curve) are not stated.
- Existing channel volume events inside the fade-out period are deleted (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7).
- Graphic (display) chunks: error unless -d (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7).
- Not stated: tempo, timebase, note durations (notes cut or not at the end), loop points, Start/Stop Point handling, ATR/Seek & Phrase handling, how MA-7 audio (wave, HV, StreamPCM) tracks are cut, how sound-off of held notes at the cut point works, recalculation of CRC.
- The Japanese error -8 note: "but the 2-byte CRC of KDDI is excluded from the error check" (read: SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 9).

### Limits and error messages

Return/log codes (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 8; SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 9):

| Code | Description |
|---|---|
| -1 | Chunk size mismatch |
| -2 | Unknown chunk exists |
| -4 | Incorrect tag size |
| -5 | Incorrect exclusive message size |
| -6 | Incorrect sequence data |
| -8 | Incorrect file size (Japanese: the KDDI CRC 2 bytes are not an error) |
| -9 | Incorrect header chunk (MMMD) |
| -10 | Incorrect playback time designation (less than 0) |
| -11 | Playback time larger than the playing time of the input SMAF |
| -20 | Incorrect additional time-gap designation (less than 0) |
| -30 | Incorrect input file path size (more than 256) |
| -31 | Input file open failed |
| -32 | Input file size exceeded the upper limit (512k or 1024k) |
| -40 | Incorrect output file path size (more than 256) |
| -41 | Output file open failed |
| -42 | Output file size exceeded the upper limit (512k or 1024k) |
| -50 | Incorrect log file path size (more than 256) |
| -51 | Log file open failed |
| -60 | Data including graphic information |
| -70 | Memory reservation failed |
| -71 | File read failed |
| -72 | File write failed |
| -73 | Data with output size designated is incorrect |
| -74 | Output size designation conversion failed |
| -75 | Incorrect designation of fade-out step number |

Codes -3, -7, -12 to -19, -21 to -29, -33 to -39, -43 to -49, -52 to -59 etc. do not exist in the manual. (measured: strings of STC-MA7.exe contain internal messages such as "File Size Error", "Size Error in CNTI", "Size Error in OPDA", "Chunk Size Error in MTR", "Chunk Size Error in MspI", "Sequence Data Error in Mtsu", "Chunk Size Error in Mtsq", "Chunk Size Error in Mtsp", "Chunk Size Error in Mwa", "Chunk Size Error in Mhvs", "Chunk Size Error in Atsq", "Sequence Data Error in ATR", "Chunk Size Error in Awa", "Chunk Size Error in GTR", "Chunk Size Error in MSTR", "Chunk Size Error in Mssq", "Exclusive Message Size Error". The strings "Mwa", "Mhvs" (HV set-up) and "Mssq" show the exe parses wave and HV chunks; consistent with MA-7 audio support. They are evidence of parsing, not of what is edited.)

Size limit: 1024k bytes (read: SMAF Time Controller (STC)/STC-MA7-310-e/Doc/STC-MA7_Um310_e.txt, page 7).

### Differences between variants and versions

The English (3.1.0) and Japanese manuals are the same in content; the Japanese differs by: -d wording "表示系チャンクの自動削除" (display-system chunk automatic deletion) for the graphic chunk, "-h and -v show information and then exit" (English does not say exit), file size limit "default 1024k bytes" and the KDDI CRC note on error -8, and an error table section number reference "7章" (read: SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 7; SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 8; SMAF Time Controller (STC)/STC-MA7-310-j/Doc/STC-MA7_Um310.txt, page 9). Japanese brackets: -t and -p written with [ ] meaning required style in the Japanese usage and { } in English for the others (not interpreted). The shipped files: Dos/STC-MA7.exe (184,320 bytes, 2006-03-15) in both packages, Doc/STC-MA7-e.txt or -j.txt release note ("Ver3.1.0 Newly released") (measured).

### Open points

See "Not stated" list above. Additionally: whether -t is the new total length or the cut position; whether the playback time includes the added gap; what "Time-gap" means in terms of SMAF events (silence appended after the cut point, presumably as extra End-of-sequence time); whether the Japanese "-f [volume 数]" is the number of steps (yes, "Volume 数" = step number per error -75).

## SMF Format Converter (FC10)

### Purpose

FC10 converts a Standard MIDI File of SMF Format 1 into SMF Format 0. "FC10 is a converter application which exchanges SMF Format 1 into SMF Format 0." (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 3). Title: "SMF Format 1 to SMF Format 0 Converter FC10 User's Manual Version 1.0.0", first release 2003/08/26 (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 2).

### Inputs and outputs

| Item | Detail | Source |
|---|---|---|
| Input | one SMF with extension ".mid" (error "Extension is not ".mid"" otherwise). Dropped onto the depressed area of the FC10 window | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 4; SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 6) |
| Output | folder "Output" created in the same place as the input file, SMF Format 0 with the same file name; existing file is overwritten without asking | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 4; SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 7) |
| Success message | "Conversion Successful!!" (English manual) / "Conversion successful !!" (Japanese manual, case differs) | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 4; SMF Format Converter (FC10)/FC10-100-j/Doc/FC10_um100-j.txt, page 4) |
| Batch | Not supported: "Only one SMF can be inputted at once. When multi-files are selected and dropped, only one file in it is converted." | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 7) |
| Installation | no installer, unpack to a place; folder holds manual and exe (Bin/Fc10.exe, 417,792 bytes, 2003-08-22 in both e and j packages) (measured) | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 3) |
| Environment | Windows 98SE, 2000 or XP; Celeron 400 MHz or better; 64 MB; 10 MB free disk | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 3) |
| Window | drop area; power button at lower right ends the program; clicking the FC10 logo shows version information, a blue URL jumps to "SMAF GLOBAL"; clicking the logo again returns | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 4) |
| Display | works with font size 96 dpi (normal); other sizes break the layout, set "small font" | (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 7) |
| Command line | none; no options are described | |

### Functions and settings

There are no settings or options; the tool performs one fixed conversion.

### Exact rules the manual states

(read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 5)

- "FC10 develops all the events of all tracks on one time-axis. Deletion or addition of events are not performed." (merge of all tracks into a single track).
- Events of several tracks on the same channel are merged as they are (for example drum parts split into several tracks). If different program changes exist in several tracks, the later one wins, the voice change may then not be as intended.
- Events at the same time in several tracks: the event from the smaller track number is put first.
- Running status is not used in the output. When the input uses running status, the omitted status bytes are complemented before the tracks are merged. Format 1 to 0 usually gives a smaller file, but the running-status expansion can make it larger.
- Not stated: resolution (division) handling (presumably unchanged), the tempo map and meta events of track 0 (the rule "all events, no deletion or addition" is the only statement; end-of-track handling when several end-of-track events exist is not stated), header changes besides the format number, SysEx and meta-event treatment.

### Limits and error messages

(read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 6; SMF Format Converter (FC10)/FC10-100-j/Doc/FC10_um100-j.txt, page 6)

| Message | Cause and measure |
|---|---|
| Cannot open SMF | reading not permitted or file in use by another application; check attributes |
| Extension is not ".mid" | input is not an SMF or extension wrong |
| Invalid SMF | input data is not SMF or is broken |
| Unsupported SMF | not supported: time management in time-code (SMPTE) format; SMF Format 2 |
| Input file is SMF Format 0 | Format 0 entered; no conversion needed |
| Cannot save SMF | a same-name read-only file exists, or writing to the folder is not permitted |
| Disk space not enough | disk is full |

Supported input therefore: SMF Format 1 with metrical (ticks per quarter note) timing. Format 0 is refused (message), Format 2 is refused, time code division is refused (stated above).

FAQ (read: SMF Format Converter (FC10)/FC10-100-e/Doc/FC10_um100-e.txt, page 7): multi-file drop converts only one file; the output overwrites an existing same-name SMF in Output; font size problem solved by the "small fonts" setting.

### Differences between variants and versions

e and j packages: same version 1.0.0, same exe size (417,792 bytes) (measured). The Japanese manual text equals the English; the Japanese success message is written "Conversion successful !!" (read: SMF Format Converter (FC10)/FC10-100-j/Doc/FC10_um100-j.txt, page 4). Both manuals document only version 1.0.0.

### Open points

- Resolution (ticks per beat) is not mentioned; time code division is rejected.
- No mention of how the file name case or ".MID" uppercase is treated, nor of long paths.
- No log, no batch, no command line.
- No statement about track names, channel-prefix meta events, text meta events or the output track count (a Format 0 file has one track by definition).

## Files shipped under D:/GitHub/edifon-ref/yamaha/ (measured: directory listing)

Master Volume Converter (MVC)/
- MVC-MA7-SMAF-110-e/: Doc/MVC-MA7-SMAF_UM_110_e.pdf, Doc/MVC-MA7-SMAF-e.txt (release note), Win/MVC-MA7.exe (253,952 bytes), Win/MVC-MA7.ini
- MVC-MA7-SMAF-110-j/: Doc/MVC-MA7-SMAF_UM_110.pdf, Doc/MVC-MA7-SMAF-j.txt, Win/MVC-MA7.exe, Win/MVC-MA7.ini
- MVC-MA7-C-SMAF-110-e/: Doc/MVC-MA7-C-SMAF_UM_110_e.pdf, Doc/MVC-MA7-SMAF-e.txt, Dos/MVC-MA7-C.exe (253,952 bytes), Dos/MVC-MA7.ini
- MVC-MA7-C-SMAF-110-j/: Doc/MVC-MA7-C-SMAF_UM_110.pdf, Doc/MVC-MA7-SMAF-j.txt, Dos/MVC-MA7-C.exe, Dos/MVC-MA7.ini
- MVC-MA7-MFi-N-110-j/: Doc/MVC-MA7-MFi(N)_UM_110.pdf, Doc/MVC-MA7-N-j.txt, Win/MVC-MA7.exe, Win/MVC-MA7.ini
- MVC-MA7-C-MFi-N-110-j/: Doc/MVC-MA7-C-MFi(N)_UM_110.pdf, Doc/MVC-MA7-N-j.txt, Dos/MVC-MA7-C.exe, Dos/MVC-MA7.ini

SMAF Time Controller (STC)/
- STC-MA7-310-e/: Doc/STC-MA7_Um310_e.pdf, Doc/STC-MA7-e.txt (release note), Dos/STC-MA7.exe (184,320 bytes, 2006-03-15)
- STC-MA7-310-j/: Doc/STC-MA7_Um310.pdf, Doc/STC-MA7-j.txt, Dos/STC-MA7.exe

SMF Format Converter (FC10)/
- FC10-100-e/: Bin/Fc10.exe (417,792 bytes, 2003-08-22), Doc/FC10_um100-e.pdf
- FC10-100-j/: Bin/Fc10.exe, Doc/FC10_um100-j.pdf

The exe files were not executed; only their byte strings were read (measured).

---

Source root for all (read: ...) markers: D:/GitHub/edifon-ref/text/. Shipped files are under D:/GitHub/edifon-ref/yamaha/. Nothing was executed. Items marked (measured) were obtained by reading shipped binaries or sample files with Python or by comparing text files.

## SMF to SMAF Converter for MA-1 (SSC-MA1)

### Purpose
- Application that converts a Standard MIDI File (SMF) into a SMAF file for terminals with the Yamaha MA-1 chip (YMU757). The SMAF can be played on MA-1 models (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 3).
- Functions: format conversion (load SMF, save SMAF), music-information editing through a dialog, music-information initialization file (defaults), file size check (SMAF size and the size of the equivalent MA-1 file), log file (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 3).
- The manual states the converted SMAF is "approximately a half" of the SMF size (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3).
- Platform: IBM PC/AT compatible, Windows 98 / 98SE / Me (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 3). Shipped binary is a 32-bit Windows executable SscMA1_121.exe (401408 bytes, identical SHA-256 prefix d4040587804877f7 in the -e and -j folders) (measured).

### Inputs and outputs
| Item | File name / extension | Direction | Content | Source |
|---|---|---|---|---|
| Standard MIDI file | *.mid | input | score to convert | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4) |
| SMAF file | *.mmf | output | converted SMAF | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4) |
| Music information initialization file | songinfo.dat | input | text file with default music info; must be in the same directory as the executable | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4) |
| Log file | SscMA-1.log in the table of section 3, SscMA1.log in section 4.3.4 and in the Japanese manual | output | text; opened in append mode; created if absent | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6) |

- Setup: copy the executable to any directory (manual names it "SscMA-1.exe"; the shipped file is SscMA1_121.exe) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4).
- Output file name: the SMF file name with the extension replaced by mmf; saved automatically after the music-information dialog, in the folder implied by the full output path shown in the log (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6). The manual does not say explicitly which folder; the log example shows the same folder as the input (C:\testset1\ene_tr5.mmf) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7).
- Manual does not say whether an existing .mmf is overwritten or prompts.
- SMF format: guideline asks for SMF Format 0 ("the same chunk as XF") (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3). The manual does not say what happens with Format 1 files.

### Functions and settings
Operation: File > Convert (menu), or drag and drop an SMF onto the window; File > Exit or the close box ends the tool (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 5), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7).

On load the tool (a) reads the score, (b) reads XF Information title, player/singer, writer, composer, arranger and writes them into the music info, (c) reads Meta Event 02 copyright into the music info, (d) opens the music-information dialog (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 5).

Music-information dialog (Table 4-1) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6):
| Dialog item | SMAF Contents Info item | Allowed input |
|---|---|---|
| Contents Type (header section) | Contents type | only "incoming melody" can be entered |
| Copy Status | Copy Status | [Save:OK, Copy:OK], [Save:OK, Copy:No] or [Save:No, Copy:No] |
| Vendor | Vendor name | string of 1024 characters or less |
| Carrier | Carrier name | 1024 characters or less |
| Category | Category name | 1024 characters or less |
| Title | Title | 1024 characters or less |
| Artist | Artist name | 1024 characters or less |
| Lyricist | Writer | 1024 characters or less |
| Composer | Composer | 1024 characters or less |
| Arranger | Arranger | 1024 characters or less |
| Copyright(c) | Copyright(c) | 1024 characters or less |
| Creation date | Date of creation | 1024 characters or less (free string, no date format stated) |
| Update date | Date of update | 1024 characters or less (free string) |

- Dialog restricts each field to the stated length (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6).
- Load option: the dialog lets the user designate which four of the 16 SMF channels are converted (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6). The manual gives no further detail of how the four channels are selected in the dialog (checkboxes, list, etc.).

Music-information initialization file songinfo.dat (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 8), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 9):
| Tag | Item | Default | SMF source filled automatically |
|---|---|---|---|
| [CS] | Copy Status | 1 (Save:OK, Copy:No) | none |
| [VN] | Vendor name | NULL | none |
| [CN] | Carrier name | NULL | none |
| [CA] | Category name | NULL | none |
| [ST] | Title | NULL | XF Info title |
| [AN] | Artist name | NULL | XF Info player/singer |
| [WW] | Writer (lyricist) | NULL | XF Info writer |
| [SW] | Composer | NULL | XF Info composer |
| [AW] | Arranger | NULL | XF Info arranger |
| [CR] | Copyright(c) | NULL | Meta Event 02 |
| [CD] | Creation date | NULL | none |
| [UD] | Update date | NULL | none |

Rules of the file (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 9):
- One line per item: tag in square brackets directly followed by the value, e.g. "[ST]This is a title", "[CR]YAMAHA Corporation (C) 2000", "[CS]0".
- Tags are case sensitive; order is free; items may be omitted.
- [CS] is read as a hexadecimal value written with one or two ASCII characters.
- For all items except [CS], a line whose string is longer than the allowed length (1024 characters, see Table 4-1) is ignored.
- If several lines have the same tag, the English manual (v1.21) says the first one is valid; the Japanese manual (v1.10) says the last one is valid. See Differences.
- The file is read only once at start-up and used as the initial values of the dialog (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 8).
- Character encoding of songinfo.dat is not stated. The example contains Japanese text, so it is presumably the system code page (assumption, not in manual).

[CS] mapping to Contents Info Copy Status (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 9):
| songinfo.dat [CS] | SMAF Copy Status value |
|---|---|
| 00 | 00 (Save:OK, Copy:OK) |
| 01 | 01 (Save:OK, Copy:No) |
| 02 | 03 (Save:No, Copy:No) |
| 03 to FF | 00 (Save:OK, Copy:OK) |

### Exact rules the manual states
Conversion rules (chapter 6) and guideline (Gl):

| Topic | Rule | Source |
|---|---|---|
| Channels | Maximum 4 channels in the SMAF. Four designated channels of SMF channel 1-16 are converted; channels beyond four are ignored. SMF should be authored with exactly four channels in total. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3) |
| Polyphony | MA-1 is monophonic, 4 simultaneous tones maximum. Author SMF with mono parts. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3) |
| Note events | A Note On / Note Off pair becomes one SMAF note event. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10) |
| Velocity | SMAF has no velocity. Note On with velocity >= 1 is Note On; Note On with velocity 0 is Note Off. Recommended: Note On velocity 127 and Note Off velocity 0. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 5) |
| Note range | Each MA-1 tone has a fixed three-octave range "C#n to Bn+2" (UM) / "begins with C# and ends with C" (Gl). Selectable windows: C#2-C5, C#3-C6, C#4-C7, C#5-C8. Maximum overall range C#2 to C8. A4 = 440 Hz (note 69). Each GM tone has one fixed window (Appendix A table below), and the tone parameters for all GM 128 tones are built into the tool and written into the SMAF. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 13), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 11) |
| Out-of-range notes | UM: SMAF is created but a warning is shown because MA-1 cannot sound the note. Gl: notes beyond the three octaves "are replaced with pauses". The two statements are not reconciled. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3) |
| Time base | SMAF time base is fixed to 4 ms (format allows 1, 2, 4 or 5 ms). SMF events are first quantized to 24 ticks per beat, then converted to the SMAF time unit. Effective resolution is 24 per beat; authoring SMF at 24 is recommended. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 4) |
| Tempo | SMAF has no tempo; tempo for MA-1 is embedded with an Exclusive Message. The SMF tempo is replaced by the nearest value from the 80-entry table in Appendix D (register value 4 to 242). Author SMF with only those tempi. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 10), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 19), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 4) |
| Leading silence | Silence before the first note is converted to a rest. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 4) |
| Program Change | The SMF program number becomes the SMAF tone number. Program Change not at tick 0 is moved to the head (tick 0). Only the first Program Change per channel is used; the rest are ignored. MA-1 tone parameters matching the GM tone are embedded with an MA-1 Exclusive Message. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 11), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 5) |
| CC#1 Modulation | Converted to standard modulation of SMAF (Control Message #3, vibrato). 0-63 becomes 0 (OFF); 64-127 becomes 127 (ON). Vibrato is ON/OFF only. Received during a note, the tool splits the note at that point and inserts Control Message #3. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 11), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 5), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 10) |
| CC#7 Volume | For each channel, the CC#7 value immediately before the first note is converted with the Appendix C table and inserted at SMAF time 0. If there is none, 127 is inserted at time 0. MA-1 cannot change channel volume during playback (the manual notes SMF/SMAF can, MA-1 cannot). | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 11), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 5) |
| Meta Event 01 Text (XF information) | XF Information header fields are written into Contents Info: Title -> ST, Composer -> SW, Lyricist/writer -> WW, Arranger -> AW, Performer (player/singer) -> AN. The Programmer (music data creator) field has no mapping stated. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 11), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 6) |
| Meta Event 02 Copyright | Content written to Copyright(c); Copy Status set to "Save:OK, Copy:No". | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 12) |
| Meta Event 07 Cue Point | Text "START" inserts Start Point, "STOP" inserts Stop Point in the SMAF. Notes before Start Point / after Stop Point stay in the file, so delete them to reduce size. If only one of the two is present, the other is added automatically: Start at the head time; Stop at the end of sounding of the last note if the last event is a note, or at the event time if the last event is CC#1. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 12), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 6) |
| Other events | Other channel and system messages (aftertouch, pitch bend, etc.) are ignored. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 12) |
| Slur | If a note starts before the previous note ends, the tool shortens the previous note so the overlap becomes 1 tick; MA-1 then plays the two notes legato with no attack on note 2. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 7) |
| Full overlap | Complete overlap of two notes in one channel: do not author in principle (MA-1 is mono); figure 4-2 shows the tool output with 1-tick relationships, text gives no precise rule. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 8) |
| Tie | Same note overlapping in SMF: converted to one note (note 1+2). Do not author in principle. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 9) |
| Size guideline | Convert result is about half of the SMF size. | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3) |

Known value table: Appendix C volume conversion (CC#7 to SMAF volume; "MA-1 volume (dB)" is the resulting attenuation). The PDF text lists columns dB, SMAF value, SMF Control #7 (the SMF column appears twice in the extraction, both columns identical). Derived ranges (measured by parsing the table, not a formula from the manual) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 17), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 18):

| SMF CC#7 | SMAF value | dB |
|---|---|---|
| 127-125 | 127 | 0.00 |
| 124-120 | 122 | -0.75 |
| 119-115 | 116 | -1.50 |
| 114-110 | 112 | -2.25 |
| 109-105 | 107 | -3.00 |
| 104-101 | 102 | -3.75 |
| 100-96 | 98 | -4.50 |
| 95-92 | 94 | -5.25 |
| 91-88 | 90 | -6.00 |
| 87-85 | 86 | -6.75 |
| 84-81 | 82 | -7.50 |
| 80-78 | 79 | -8.25 |
| 77-75 | 76 | -9.00 |
| 74-71 | 72 | -9.75 |
| 70-68 | 69 | -10.50 |
| 67-66 | 66 | -11.25 |
| 65-63 | 64 | -12.00 |
| 62-60 | 61 | -12.75 |
| 59-58 | 58 | -13.50 |
| 57-55 | 56 | -14.25 |
| 54-53 | 54 | -15.00 |
| 52-51 | 51 | -15.75 |
| 50-49 | 49 | -16.50 |
| 48-47 | 47 | -17.25 |
| 46-45 | 45 | -18.00 |
| 44-43 | 43 | -18.75 |
| 42-41 | 41 | -19.50 |
| 40-39 | 40 | -20.25 |
| 38 | 38 | -21.00 |
| 37-36 | 36 | -21.75 |
| 35 | 35 | -22.50 |
| 34-33 | 33 | -23.25 |
| 32 | 32 | -24.00 |
| 31-30 | 31 | -24.75 |
| 29 | 29 | -25.50 |
| 28 | 28 | -26.25 |
| 27 | 27 | -27.00 |
| 26 | 26 | -27.75 |
| 25 | 25 | -28.50 |
| 24 | 24 | -29.25 |
| 23 | 23 | -30.00 |
| 22 | 22 | -30.75 |
| 21 | 21 | -31.50 |
| 20 | 20 | -32.25 |
| 19 | 19 | -33.00 |
| 18 | 18 | -33.75 |
| 17 | 17 | -34.50 |
| 16 | 16 | -36.00 |
| 15 | 15 | -36.75 |
| 14 | 14 | -38.25 |
| 13 | 13 | -39.00 |
| 12 | 12 | -40.50 |
| 11 | 11 | -42.00 |
| 10 | 10 | -43.50 |
| 9 | 9 | -45.75 |
| 8-0 | 8 | -47.25 |

Notes: above SMAF value 36 the dB step between groups is 0.75 dB; below that the dB step is not constant. Rows for -35.25, -37.50, -39.75, -41.25, -42.75, -44.25, -45.00, -46.50 dB exist in the table with no SMAF or SMF value (those dB steps are unused). SMF 0 converts to 8 (-47.25 dB), not to silence. (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, pages 17-18)

Appendix A: tone range window per GM program (1-based program number as printed, "PC") (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 14); the window for each tone is the single ○ in the manual's four columns (positions parsed from the layout of the text, all 128 rows have exactly one mark) (measured):

| PC / name | window | PC / name | window |
|---|---|---|---|
| 1 GrandPno | C#3-C6 | 65 SprnoSax | C#4-C7 |
| 2 BritePno | C#3-C6 | 66 AltoSax | C#3-C6 |
| 3 E.GrandP | C#3-C6 | 67 TenorSax | C#3-C6 |
| 4 HnkyTonk | C#3-C6 | 68 Bari.Sax | C#2-C5 |
| 5 E.Piano1 | C#3-C6 | 69 Oboe | C#3-C6 |
| 6 E.Piano2 | C#3-C6 | 70 Eng.Horn | C#3-C6 |
| 7 Harpsi | C#4-C7 | 71 Bassoon | C#2-C5 |
| 8 Clavi | C#3-C6 | 72 Clarinet | C#3-C6 |
| 9 Celesta | C#5-C8 | 73 Piccolo | C#5-C8 |
| 10 Glocken | C#5-C8 | 74 Flute | C#4-C7 |
| 11 MusicBox | C#4-C7 | 75 Recorder | C#4-C7 |
| 12 Vibes | C#3-C6 | 76 PanFlute | C#4-C7 |
| 13 Marimba | C#4-C7 | 77 Bottle | C#3-C6 |
| 14 Xylophon | C#5-C8 | 78 Shakhchi | C#3-C6 |
| 15 TubulBel | C#3-C6 | 79 Whistle | C#4-C7 |
| 16 Dulcimar | C#3-C6 | 80 Ocarina | C#4-C7 |
| 17 DrawOrgn | C#3-C6 | 81 SquareLd | C#4-C7 |
| 18 PercOrgn | C#3-C6 | 82 SawLead | C#3-C6 |
| 19 RockOrgn | C#3-C6 | 83 CaliopLd | C#3-C6 |
| 20 ChrchOrg | C#4-C7 | 84 ChiffLd | C#3-C6 |
| 21 ReedOrgn | C#4-C7 | 85 CharanLd | C#3-C6 |
| 22 Acordion | C#4-C7 | 86 VoiceLd | C#3-C6 |
| 23 Harmnica | C#4-C7 | 87 FifthLd | C#3-C6 |
| 24 TangoAcd | C#3-C6 | 88 Bass&Ld | C#3-C6 |
| 25 NylonGtr | C#3-C6 | 89 NewAgePd | C#3-C6 |
| 26 SteelGtr | C#3-C6 | 90 WarmPad | C#3-C6 |
| 27 JazzGtr | C#3-C6 | 91 PolySyPd | C#3-C6 |
| 28 CleanGtr | C#3-C6 | 92 ChoirPad | C#3-C6 |
| 29 Mute.Gtr | C#3-C6 | 93 BowedPad | C#3-C6 |
| 30 Ovrdrive | C#3-C6 | 94 MetalPad | C#3-C6 |
| 31 Dist.Gtr | C#3-C6 | 95 HaloPad | C#3-C6 |
| 32 GtrHarmo | C#5-C8 | 96 SweepPad | C#3-C6 |
| 33 AcoBass | C#2-C5 | 97 Rain | C#3-C6 |
| 34 FngrBass | C#2-C5 | 98 SoundTrk | C#3-C6 |
| 35 PickBass | C#2-C5 | 99 Crystal | C#4-C7 |
| 36 Fretless | C#2-C5 | 100 Atmosphr | C#3-C6 |
| 37 SlapBas1 | C#2-C5 | 101 Bright | C#3-C6 |
| 38 SlapBas2 | C#2-C5 | 102 Goblins | C#3-C6 |
| 39 SynBass1 | C#2-C5 | 103 Echoes | C#3-C6 |
| 40 SynBass2 | C#2-C5 | 104 Sci-Fi | C#3-C6 |
| 41 Violin | C#4-C7 | 105 Sitar | C#3-C6 |
| 42 Viola | C#3-C6 | 106 Banjo | C#3-C6 |
| 43 Cello | C#2-C5 | 107 Shamisen | C#4-C7 |
| 44 Contrabs | C#2-C5 | 108 Koto | C#3-C6 |
| 45 TremStr | C#3-C6 | 109 Kalimba | C#3-C6 |
| 46 PizzStr | C#4-C7 | 110 Bagpipe | C#3-C6 |
| 47 Harp | C#3-C6 | 111 Fiddle | C#3-C6 |
| 48 Timpani | C#2-C5 | 112 Shanai | C#3-C6 |
| 49 Strings1 | C#4-C7 | 113 TnklBell | C#3-C6 |
| 50 Strings2 | C#4-C7 | 114 Agogo | C#4-C7 |
| 51 Syn.Str1 | C#4-C7 | 115 SteelDrm | C#3-C6 |
| 52 Syn.Str2 | C#4-C7 | 116 WoodBlk | C#4-C7 |
| 53 ChoirAah | C#3-C6 | 117 TaikoDrm | C#2-C5 |
| 54 VoiceOoh | C#3-C6 | 118 TaikoDrm | C#3-C6 |
| 55 SynVoice | C#3-C6 | 119 Syn.Drum | C#2-C5 |
| 56 Orch.Hit | C#3-C6 | 120 RevCymbl | C#2-C5 |
| 57 Trumpet | C#4-C7 | 121 FretNoiz | C#3-C6 |
| 58 Trombone | C#3-C6 | 122 BrthNoiz | C#3-C6 |
| 59 Tuba | C#2-C5 | 123 SeaShore | C#3-C6 |
| 60 Mute.Trp | C#3-C6 | 124 Tweet | C#3-C6 |
| 61 Fr.Horn | C#3-C6 | 125 Telphone | C#3-C6 |
| 62 BrasSect | C#3-C6 | 126 Helicptr | C#3-C6 |
| 63 SynBras1 | C#3-C6 | 127 Applause | C#3-C6 |
| 64 SynBras2 | C#3-C6 | 128 Gunshot | C#3-C6 |

Counts per window (measured): C#2-C5: 17 tones (basses, cello, contrabass, timpani, tuba, bari sax, bassoon, taiko 117, synth drum 119, reverse cymbal 120); C#3-C6: 81; C#4-C7: 25; C#5-C8: 5 (Celesta 9, Glocken 10, Xylophone 14, Piccolo 73, GtrHarmo 32). Program 118 is also named "TaikoDrm" in the table (as printed), tone 117 and 118 share the name.

Appendix D tempo table: MA-1 register value to actual tempo (BPM) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 19). The manual says the nearest entry to the SMF tempo is chosen; it does not state the rounding rule on ties, or the unit (the column is "actual tempo", presumably quarter notes per minute). Observation (measured/computed): register x tempo is approximately 1750 for all rows, i.e. tempo is roughly 1750 divided by register value (not stated by manual).

| register | tempo | register | tempo |
|---|---|---|---|
| 4 | 437 | 44 | 49 |
| 5 | 364 | 45 | 47 |
| 6 | 312 | 46 | 46 |
| 7 | 273 | 48 | 45 |
| 8 | 243 | 49 | 44 |
| 9 | 218 | 50 | 43 |
| 10 | 199 | 51 | 42 |
| 11 | 182 | 52 | 41 |
| 12 | 168 | 54 | 40 |
| 13 | 156 | 55 | 39 |
| 14 | 146 | 56 | 38 |
| 15 | 137 | 58 | 37 |
| 16 | 129 | 60 | 36 |
| 17 | 121 | 61 | 35 |
| 18 | 115 | 63 | 34 |
| 19 | 109 | 65 | 33 |
| 20 | 104 | 67 | 32 |
| 21 | 99 | 69 | 31 |
| 22 | 95 | 72 | 30 |
| 23 | 91 | 74 | 29 |
| 24 | 87 | 77 | 28 |
| 25 | 84 | 80 | 27 |
| 26 | 81 | 83 | 26 |
| 27 | 78 | 86 | 25 |
| 28 | 75 | 90 | 24 |
| 29 | 73 | 94 | 23 |
| 30 | 70 | 98 | 22 |
| 31 | 68 | 103 | 21 |
| 32 | 66 | 108 | 20 |
| 33 | 64 | 114 | 19 |
| 34 | 62 | 120 | 18 |
| 35 | 61 | 128 | 17 |
| 36 | 59 | 136 | 16 |
| 37 | 57 | 145 | 15 |
| 38 | 56 | 155 | 14 |
| 39 | 55 | 167 | 13 |
| 40 | 53 | 181 | 12 |
| 41 | 52 | 198 | 11 |
| 42 | 51 | 217 | 10 |
| 43 | 50 | 242 | 9 |

Appendix B: XF Information (used for title and name tags) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 15), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 16):
- XF Information is carried in a Text meta event: FF 01 len <text>. Items are separated by the 8-bit colon ":"; missing items are empty; items after the last given may be left out.
- Items in order: (1) header ID "XFln" (XF information header, language specific); (2) language code: L1 = Latin 1 (ASCII 7-bit + ISO 8859-1; English, French, German, Italian, Spanish, Portuguese etc.), JP = Shift-JIS (Japanese). This designates only the code of the information header, not of lyrics; (3) Song Name; (4) Composer; (5) Lyricist (writer); (6) Arranger; (7) Performer (player/singer); (8) Programmer (music data creator).
- Song name rules: alphabet characters are 16-bit (2 byte) characters; reading may be given as hiragana in 8-bit parentheses "(" ")" (no katakana); kana for individual characters in brackets "[" "]"; a slash "/" stands for a carriage return (multi-line title).
- Names: family and given name separated by an 8-bit space; multiple names separated by "/"; reading in parentheses per name.
- Example header: FF 01 len <XFln:JP:title(reading):composer(reading):lyricist(reading)::performer(reading):programmer(reading)> (arranger empty) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 16).

### Command line
- The manual describes no command-line syntax or switches (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 5). Start by double-click or "Run" (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4).
- Shipped executable contains the string /p "%1" (measured: strings in SscMA1_121.exe); this is a typical shell print verb and is not documented. Not verified.

### Limits and error messages
Result output per conversion in the result window and appended to the log (tab separated) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6):
```
IN:<tab><input full path><tab>SMF size = <SMFSIZE>[byte]
OUT:<tab><output full path><tab>SMAF size = <SMAFSIZE>[byte]<tab>MA-1 size = <MA-1SIZE>[byte]
```
Example: SMF 1422 bytes -> SMAF 529 bytes, MA-1 file 810 bytes (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7). MA-1 size is the size of the file when the SMAF is converted to the MA-1 native format (file directly interpretable by MA-1) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 3); the Japanese manual adds that the MA-1 size varies with the SMAF-to-MA-1 converter method (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 3).

| Message | Kind | Meaning / action | Source |
|---|---|---|---|
| "ERROR: The generated SMAF is not converted to the MA-1 format." | error | SMAF created but could not be converted to MA-1 format; may be a tool fault, contact Yamaha | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7) |
| "ERROR: Could not read <input-file name>" | error | SMF could not be read; check name and that it is a valid SMF | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7) |
| "ERROR: Could not save <output-file name>" | error | SMAF write failed; check disk space and write protection | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7) |
| "WARNING: MA-1 can not play one or more notes in the generated SMAF, because of 3 octaves." | warning | note outside the tone's three-octave window; adjust notes in the SMF | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 7) |

Limits: 4 channels; Contents Info strings 1024 characters; 24 ticks/beat effective; time base 4 ms; note window of three octaves within C#2-C8; tempo restricted to 80 values; SMAF size limit not given (depends on carrier) (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.txt, page 3). Manual states no maximum SMF size and no limit on number of notes.

### Differences between variants/versions
| Item | English v1.21 (Um 2001/2/23, Gl 2001/2/26) | Japanese v1.10 (Um and Gl dated 9/2/2001 and 8/2/2001 as printed; likely 9 and 8 February 2001, assumption) | Source |
|---|---|---|---|
| Duplicate tag in songinfo.dat | first line valid | last line valid | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 9), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 9) |
| Executable/log name in the file table | SscMA-1.exe / SscMA-1.log (but section 4.3.4 says SscMA1.log) | SscMA1.exe / SscMA1.log | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 4), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 4) |
| Log text "MA-1 size" | "MA-1 size = " | "MA1 size = " | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 6) |
| Dialog labels | Creation date, Update date | Created Date, Updated Date | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.txt, page 6), (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 6) |
| Extra sentence | none | MA1 file size varies with the SMAFtoMA1 converter method | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 3) |
| Volume table (text layer) | complete: 128 rows | rows for SMF CC#7 21-16 (-31.50 to -36.00 dB) are missing in the extracted text of page 17-18 (measured: parsed row set differs only by these six rows plus a page-number artifact); presumably a PDF text-layer defect, values not verified from the image | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 17) |
| Compass table, tempo table, [CS] table, conversion rules | same values in both (compared by parsing; compass table positions identical) | | (read: SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.txt, page 13) |
| Shipped files | SscMA1_121.exe, Um121-e.pdf, Gl121-e.pdf, LicenseMA1-e.txt | SscMA1_121.exe (same bytes as -e), Um110-j.pdf, Gl110-j.pdf, licenseMA1-j.txt | (measured) |

The shipped exe is v1.21 in both folders (file name) while the Japanese documents are v1.10 (assumption that behavior equals the English v1.21 doc, as the exe is byte-identical).

### Open points
- How the four channels are chosen in the Load option (no screenshot text).
- Treatment of SMF Format 1 files, of multiple tempo changes (only one tempo is embedded? not stated), and of tempo changes mid-song.
- What exactly is embedded in the Exclusive Message (MA-1 tone parameters) and the SMAF chunk layout (Contents Info Chunk, Score Track chunk) are not documented.
- How the SMAF-to-MA-1 size is computed.
- Whether channel 10 (drums) is treated specially; Program Change of channel 10 is not mentioned.
- Pitch bend, aftertouch, CC other than 1 and 7, RPN, SysEx: ignored (stated generically), no list.
- Behavior when the SMF has more than 4 channels and none designated.
- Conflict between UM (warning only) and Gl (replace by rests) for out-of-range notes.
- Shipped file sizes: see the shipped-file list at the end.

## MA-1/2 to MA-7 Converter (LSC-MA7)

Manual: Japanese only, "LSC-MA7 User's Manual", Ver. 1.0.0, 2009/7/29, Yamaha (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 1). LSC stands for Legacy SMAF Converter (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4).

### Purpose
- Converts SMAF/MA-1 and SMAF/MA-2 files into SMAF/MA-7 (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4).
- Runs on Windows XP and Windows Vista; recommended environment: Pentium/Celeron or compatible 266 MHz or faster, 64 MB memory or more, 40 MB or more free disk (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4).
- Shipped as a single exe, LSC-MA7.exe (413696 bytes, 32-bit Windows) (measured: file size). No installer; copy anywhere (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4), (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 5).

### Inputs and outputs
| Item | Rule | Source |
|---|---|---|
| Input format | SMAF/MA-1 or SMAF/MA-2; extension must be ".mmf" | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4), (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 10) |
| Output format | SMAF/MA-7 | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 4) |
| Input method | drag and drop of files onto the main dialog; several files can be processed in one run (progress dialog shows "processed / total") | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 6), (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 9) |
| Output location | folder "OUTPUT" inside the input file's directory (created automatically if missing). The output file name is not stated (presumably same as input name; assumption). | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 6) |
| Overwrite | If a file of the same name exists at the destination, an overwrite confirmation dialog is shown. "Yes (Y)" switches all following processing to overwrite mode; "No (N)" ends processing there. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 9) |

### Functions and settings
There are no conversion options. The UI consists of:
| Element | Function | Source |
|---|---|---|
| Main dialog | title bar shows "LSC-MA7"; Close button (or Alt+F4) ends the application; list view | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 6) |
| List view | columns: Filename (processed file name), Result (OK or NG plus details), Input file path | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 7) |
| System menu (title bar icon or right click) | Restore (R) (only when maximized), Move (M), Size (S), Minimize (N), Maximize (X), Close (C) (Alt+F4), Version Information (A) | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 8) |
| Progress dialog | progress bar (ratio of processed files); input file count (processed / total); success count; failure count; OK button which shows "STOP" while processing and allows aborting, then changes to "OK" and closes the dialog | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 9) |
| Overwrite confirmation dialog | see above | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 9) |

Application ends via title-bar system menu Close, the close button, or Alt+F4 (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 5).

### Exact rules the manual states
The manual gives no mapping tables. The conversion notes (chapter 5) say the converted SMAF/MA-7 may sound different from the original SMAF/MA-1/MA-2 when the original is played on MA-7 (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11):
| Topic | Statement | Source |
|---|---|---|
| Contents info (MA-1, MA-2) | The content information of the source file is NOT carried over to SMAF/MA-7. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| Channel volume during the song (MA-1) | Channel volume in the song is converted as is. In SMAF/MA-1 channel volume does not change during the song, but in SMAF/MA-7 it does; this may cause different sound. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| System-exclusive pitch bend MSB/LSB (MA-2) | MA-2 files using the SysEx pitch bend MSB/LSB message may sound different because of playback specification differences. Note: when an SMF with a pitch bend between note on and off is converted by the MA-2 authoring tool, the SMF note and pitch bend messages become MA-2 SysEx pitch bend MSB/LSB messages. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| Pitch bend range (MA-2) | The MA-2 SysEx pitch bend MSB/LSB messages are converted to MA-7 note messages and pitch bend messages, and the MA-7 pitch bend range is changed to match the width of the pitch change. If the width exceeds 24, it is not supported and the sound differs (this does not produce an error). Larger widths also reduce pitch accuracy. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| Mono / poly mode (MA-1, MA-2) | MA-1 and MA-2 are monophonic, MA-7 is polyphonic; tones with long release can sound different after conversion. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| Display-type SMAF/MA-2 | Display (graphics/text) data is deleted on conversion. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| Tones (MA-1, MA-2) | Tone specification differences between MA-1/MA-2 and MA-7 can make sound differ. The manual does not describe how tones are mapped (no tone table). | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 11) |
| ADPCM volume (MA-2) | Playback specification differences change ADPCM volume; the converter adjusts it, but volume may not match perfectly. The adjustment amount is not stated. | (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 12) |

What is not stated: output chunk structure (e.g. which MA-7 chunk types, "MMMD", "ATR", "Mtsq" and so on), whether MA-2 wave data (ADPCM) is kept as ADPCM or re-encoded, how FM tones (MA-1/MA-2 voice parameter exclusive messages) are converted to MA-7 voices, handling of Optional Data, text/ graphics, loop points, file size effects. Do not infer from the manual.

### Command line
Not described. Start by double-click, shortcut or "Run" (file name specified) (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 5).

### Limits and error messages
Result column of the list view (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 10):
| Message | Meaning |
|---|---|
| "OK: Convert success." | converted normally |
| "NG: File open error." | input file could not be opened |
| "NG: Input file is not SMAF." | input extension is not ".mmf" |
| "NG: Input file size is 0." | input file size is 0 |
| "NG: Input file format is invalid." | extension is .mmf but the content is neither SMAF/MA-1 nor SMAF/MA-2 (so, e.g., an MA-3/5/7 file or other would be rejected; this reading of "MA-3 etc." is an inference) |
| "NG: Output file open error." | output file could not be opened |
| "NG: File write error." | writing the output failed |
| "NG: Convert error." | generic error |
| "NG: Convert Cancel." | overwriting the output file was cancelled (No in the overwrite dialog) |

The text of NG messages above also appears in the executable (measured: strings found in LSC-MA7.exe: "NG: Convert error.", "NG: File open error.", "NG: File write error.", "NG: Input file format is invalid.", "NG: Input file is not SMAF.", "NG: Output file open error."). The executable also contains the undocumented string "Error files :" (measured), presumably a summary line; its use is not documented.

Limits: no file size or length limit is stated in the manual.

### Differences between variants/versions
Only one version, Ver. 1.0.0 (2009/7/29, "newly created") and only a Japanese manual (read: MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.txt, page 2). Shipped files: bin/LSC-MA7.exe and doc/LSC-MA7-UM100.pdf.

### Open points
- Output file name and chunk/format details, tone/voice mapping, ADPCM handling (rate/codec), see "what is not stated" above.
- Whether MA-3 or MA-5 inputs are rejected as "format invalid" (not stated).
- Whether files are converted one by one or in a thread; whether subfolders can be dropped (not stated).

## Wave to SMAF Converter (WSC-MA2)

Manual: "WAVE TO SMAF Converter WSC-MA2 Users Manual", Ver. 2.1.0 (Windows), Ver. 1.0.0 (Macintosh) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 1). Japanese manual is the same text, translated; only differences are listed below.

### Purpose
- Creates SMAF (Synthetic music Mobile Application Format) from existing WAVE data (WAV or AIFF) so that original ringing melodies (voices) can be made for mobile phones (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 4).
- Output can be played on a phone or on a PC with ATS-MA2, ATS-MA3, ATS-MA5 or MidRadio from SMAF GLOBAL (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 7).
- Operation environment, Windows: Windows 2000 or XP, Celeron 400 MHz or faster, 64 MB or more memory, 10 MB or more disk. Macintosh: Mac OS X 10.2 or later, PowerPC G3 500 MHz or faster, 128 MB or more memory, 40 MB or more disk (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 5). No installer; unpack to a suitable place (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 5).
- Windows 98SE support was dropped in 2.0.0 (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 3).

### Inputs and outputs
| Item | Specification | Source |
|---|---|---|
| Input files | WAV file (*.wav) or AIFF file (*.aif) | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6) |
| Format | PCM | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6) |
| Sampling frequency | 4 kHz to 48 kHz (arbitrary value in the range; the converter has a sampling rate converter since 2.0.0) | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1) |
| Bits per sample | 8 bit or 16 bit | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6) |
| Channels | 1 (mono) or 2 (stereo) | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6) |
| Maximum length | about 66 seconds. Longer data: only the first approximately 66 seconds are written to the SMAF (no error). | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6) |
| Minimum length | more than 20 msec; the English manual says "less than 20msec" cannot be handled (the Japanese manual says "20 msec or less") | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 12), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/Wscma2_um210.txt, page 13) |
| Number of files | one at a time; if several are dropped only the file under the mouse cursor is converted | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 13) |
| Output | SMAF file, extension .mmf, same folder and base name as the input; an existing file with the same name is overwritten without confirmation | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 7), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 13) |
| Output audio format | Not stated in the manual (codec, sampling rate selection choices and ADPCM variant are not described). | n/a |

Windows versions: wscma2u.exe (UTF-8 build, 520192 bytes) and wscma2j.exe (Japanese build, 507904 bytes) (measured: file sizes). The release note names the English build "WSC-MA2-Windows version UTF-8, wscma2u.exe, Ver2.1.0" (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1). Mac builds are .dmg images WSC-MA2-SMAF-MAC-101-j/-u (2621440 bytes each; this equals exactly 2.5 MiB and may be a truncated copy; not checked).

Measured on the shipped samples (CoolGuitar.wav, FunkyGuitar.aif and the .mmf results created by the tool, files in Sample/):
- CoolGuitar.wav: RIFF/WAVE, PCM (format 1), 1 channel, 8000 Hz, 16000 bytes/s, block align 2, 16 bit, 67244 bytes total (about 8.4 s).
- FunkyGuitar.aif: AIFF, COMM 1 channel, 33911 sample frames, 16 bit, 80-bit extended sample rate bytes 400B FA00... = 8000 Hz, SSND chunk.
- CoolGuitar.mmf (16966 bytes) and FunkyGuitar.mmf (17123 bytes): file starts "MMMD" with size 16958 / 17115; first sub-chunk "CNTI" (78 / 79 bytes) with class/type bytes 00 01 00 00 00 then a text of tags "M2:" ... "ST:CoolGuitar,CR:YAMAHA CORPORATION,CD:20040531,A0:YW2008,A2:YW20D0,"; then chunk "ATR\0" (a chunk id of ATR followed by a zero byte, 16862 / 17018 bytes) containing sub-chunks "AspI" (16 bytes, content "st:" "sp:" tags), "Atsq" (16 bytes: 01 00 37 7f 01 01 87 1a 87 1b ff 00 00 00 00 00 for CoolGuitar) and "Awa\x01" (16800 / 16956 bytes, ADPCM-like waveform data). This is a MA-2 style layout (content type M2). The exact encoding of the Awa data was not decoded here (open). The tags A0/A2 values (YW2008, YW20D0) are not explained in the manual.
- Conclusion (measured): the Awa chunk of the 8.4 s, 8 kHz mono sample takes about 16.8 kB, about 2 kB/s, i.e. consistent with 4 bits per sample at about 4 kHz or 2 bits at 8 kHz (computed, not stated by the manual).

### Functions and settings
Main dialog (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 8):
- Accepts WAVE data dropped on the icon.
- "about" button opens the Version information dialog (shows version, link to SMAF GLOBAL, close button) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 10).
- Common to all dialogs: move by dragging the title bar; end by the Power button.
- Windows: can be started by double click, "Run", or command prompt (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6).

Option setting dialog (shown when the dropped file meets the conversion requirement) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 8), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 9):
| Item | Range / default | Meaning |
|---|---|---|
| Title information input form | free text; default = input file name without extension | title written into SMAF. Maximum length not stated. |
| Copyright information input form | free text; default not stated (appears empty) | copyright written into SMAF. Maximum length not stated. |
| Copy Status check box "save" | checked = saving to a phone enabled; default not stated | "Whether to make the saving restriction to a mobile phone is set." Added in version 2.0.0 (save enable flag) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 3) |
| Copy Status check box "trans." | checked = secondary transfer phone to phone enabled; default not stated | transfer restriction. Release note: "Transmission enable": file can be transmitted from the phone by mail etc.; "Save disable": file only for preview on the phone (depends on delivery method and phone) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1) |
| Sampling frequency radio buttons | choices depend on the input WAVE; values and default not listed in the text (shown only in a screenshot) | frequency used to store the WAVE in SMAF; lower rate gives smaller data and worse sound |
| clear button | | clears the edit boxes |
| ok button | | fixes the input and starts conversion |
| cancel button | | discards input and returns to the main dialog |

Macintosh: clicking the Title or Copyright part opens a separate input dialog. Menus: WSC-MA2 menu (About WSC-MA2, Hide WSC-MA2, Hide Others, Quit WSC-MA2), File menu (Open: file selection dialog, opens an audio file) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 9), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 11).

Message dialog: completion message with the size of the output SMAF; error message; close button returns to the main dialog (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 10).

### Exact rules the manual states
- Input is converted to the sampling frequency chosen in the radio buttons; the sampling rate converter and stereo-to-mono conversion are built in since 2.0.0 ("Sampling frequency conversion" and "Monophonic conversion" were previously done by the user) (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1).
- Length limit about 66 s; data beyond is dropped ("SMAF is outputted in the play time limitation") (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 3), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6).
- Output name = input name with the extension replaced by .mmf (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 13).
- Notes: the file-size ceiling is carrier/phone specific; if the SMAF exceeds the phone limit, shorten the WAVE (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 7).
- 1.1.0: description of maximum input WAVE size was corrected; Release note 1.1.0: fixed a case where data created by some WAVE editors could not be converted (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 3), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1).
- 2.1.0: fix for message text disappearing when windows were clicked alternately (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1).
- Required display setting: small font (96 dpi); other font sizes break the layout (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 13).
- Not stated: how stereo is mixed to mono, the codec (ADPCM variant) and bit rate of the stored data, and sizes per second. The SMAF "Contents Info" tag set written is not described (see measured sample).

### Command line
- No command-line syntax or switches are described. The manual only says it can be started from "Run" or the command prompt (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 6). Files are given by drag and drop (one file).

### Limits and error messages
(read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 12):
| Message | Cause / measure |
|---|---|
| Cannot open WAV / AIFF file | file read is not permitted or in use by another application |
| Extension is not .wav / .aif | non WAV/AIFF file or wrong extension |
| File name length exceeds limit | absolute path exceeds the character limit (limit value not stated); move or shorten |
| Audio format not supported | input is neither WAV nor AIFF |
| Sampling Frequency not supported | outside 4 kHz to 48 kHz |
| Bits per sample not supported | not 8 or 16 bit |
| Channel count not supported | not 1 or 2 channels |
| Inadequate playtime | playback time shorter than 20 msec (JP: 20 msec or less) |
| Cannot save to SMAF file | same-name read-only file exists or folder not writable |
| Disk space not enough | disk full |
| Audio format not supported (second entry with the same text) | file name cannot be converted because the character code of the name differs from the environment setting (the Japanese manual has a distinct message "ファイル名のエンコードが非対応です。", i.e. file name encoding not supported) |

### Differences between variants/versions
| Item | Details | Source |
|---|---|---|
| Versions | 1.0.0 (2002/12/18) new; 1.1.0 (2003/02/18) size description fixed; 2.0.0 (2004/05/31) WAV format expansion (any rate 4-48 kHz, 8/16 bit, mono/stereo), AIFF support, save-enable flag, SMAF output within the play-time limit, Windows 98SE dropped; 2.1.0 Windows and 1.0.0 Mac (2004/08/02) | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.txt, page 3) |
| English vs Japanese manual | same structure and values; EN error list item "Audio format not supported" appears twice, JP uses a separate "file name encoding not supported" message; EN "less than 20msec" vs JP "20 ms or less"; JP Copy Status labels "保存"/"転送" vs EN "save"/"trans."; JP says the "Run"/command prompt start applies to the Windows version; JP states the save check box means "saving enabled when checked" and transfer check box "transfer enabled when checked" as EN | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/Wscma2_um210.txt, page 13), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/Wscma2_um210.txt, page 9), (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/Wscma2_um210.txt, page 6) |
| Windows exe builds | wscma2u.exe (UTF-8, English) and wscma2j.exe (Japanese) | (read: Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt, page 1), (measured) |
| Sample files | identical in -j and -u: CoolGuitar.mmf (same SHA-256 prefix) | (measured) |

### Open points
- The actual list of selectable sampling frequencies, their default, the encoding (ADPCM type) and the achieved bit rate.
- Maximum title/copyright length; Contents Info tags written; copy-status defaults; exact limit of path length.
- Exact length limit (66 s approx.) in samples; behavior of the cutoff (hard cut or fade).
- Whether the written SMAF is MA-2 only (the tool name and sample content type "M2" suggest it, tag M2 measured).

## Wave to MLD Converter (WMC-MA2 and WMC-MA3-N)

Manuals: Japanese only. WMC-MA2 User's Manual Ver 1.0.0 (2003/05/07) (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 2); WMC-MA3-N User's Manual Ver 1.0.0 (2003/11/20) (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 2).

### Purpose
- Both create an MLD file (.mld) from an existing WAVE (.wav) file: original phone sounds (ring voice, melody, game sound, etc.) (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 3), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 3). The manual does not define the MLD format.
- WMC-MA2 produces files for MA-2 class terminals and WMC-MA3 for MA-3 class terminals (inferred from the tool names, not stated in the manual).
- To play on a phone the .mld must be uploaded to a web site and downloaded from the phone (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 6).
- Environment (both): Windows 98SE, 2000 or XP; Celeron 400 MHz or faster; 64 MB or more memory; 10 MB or more disk; no installer (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 4), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 4).
- Shipped exes (multibyte builds): wmcma2m_N.exe (503808 bytes), wmcma3m_N.exe (507904 bytes) (measured: file sizes).

### Inputs and outputs
| Item | WMC-MA2 | WMC-MA3-N | Source |
|---|---|---|---|
| Input file | WAVE (.wav) | WAVE (.wav) | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 5), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5) |
| Format | not stated explicitly (an "invalid WAVE" error exists) | PCM | (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5) |
| Sampling frequency | 8 kHz or 4 kHz only | 4 kHz <= Fs <= 16 kHz (range) | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 5), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5) |
| Bits per sample | 16 bit | 16 bit | |
| Channels | 1 (mono) | 1 (mono) | |
| Length / size limit | about 16 s at 8 kHz output, about 32 s at 4 kHz output; longer data is truncated (the excess is discarded) | WAVE file size should not exceed about 250 kB; larger data is truncated at the limit | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 5), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5) |
| Minimum length | more than 20 ms ("20 ms or less" cannot be handled) | same | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 10), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 10) |
| Output | .mld, same folder, same base name as the input (title is unrelated to the name); existing file with the same name overwritten | same | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 11), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 8) |
| Files per run | one (only the file under the mouse cursor if several dropped) | same | (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 11), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 11) |

Arithmetic check (computed, not in manual): 16 s x 8000 Hz x 2 bytes = 256000 bytes, 32 s x 4000 x 2 = 256000 bytes, so the MA2 length limits correspond to a source of about 250 kB (250 x 1024 = 256000), the same size limit stated for MA3. The output codec (ADPCM variant, bit depth of the stored waveform) is not stated in either manual.

### Functions and settings
Main dialog: drop WAVE file; "about" button opens the version dialog (URL to support page); title bar drag and Power button common to all dialogs (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 7), (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 9).

Option setting dialog (shown if the file meets the conversion requirement) (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 7), (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 8), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 7), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 8):
| Item | WMC-MA2 | WMC-MA3-N |
|---|---|---|
| Title input | default = file name without ".wav"; free text; max length not stated | same |
| Copyright input | free text; max length not stated | same |
| Protection Availability check box | checked = redistribution NOT allowed; default not stated | same |
| Downsampling check box | present; valid only for 8 kHz input: checked = downsample to 4 kHz; for 4 kHz input the box is disabled and output stays 4 kHz; reduces data size and sound quality | absent |
| clear / ok / cancel | clear empties the input; ok starts conversion; cancel returns to main dialog | same |

Message dialog: completion (shows output file size) or error; close returns to main dialog (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 8), (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 9).

### Exact rules the manual states
- MA2: output sampling rate is 8 kHz or 4 kHz; the length truncation depends on the output sampling rate (16 s at 8 kHz, 32 s at 4 kHz) (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 5).
- MA3: input 4 to 16 kHz, no downsampling option, 250 kB input size ceiling (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5).
- Both: if a phone's file size limit is exceeded, shorten the WAVE (MA2 also says downsampling) (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 6), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 6).
- Neither manual says how the title, copyright and protection flag are stored in the MLD, whether the waveform is stored as ADPCM, nor the MLD structure.

### Command line
None described; started by double click or "Run" / command prompt (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 5), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 5).

### Limits and error messages
Chapter 4 table, translated (read: Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.txt, page 10), (read: Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.txt, page 10):
| Japanese message | Meaning | MA2 | MA3 |
|---|---|---|---|
| WAVE ファイルを開けません | cannot open WAVE file (read not allowed or in use) | yes | yes |
| 拡張子が".wav"ではありません | extension not .wav | yes | yes |
| ファイル名が長すぎます | absolute path too long | yes | yes |
| 不正なWAVE ファイルです | extension .wav but not WAVE format or data broken | yes | yes |
| 対応しないWAVE フォーマットです | does not satisfy the conversion conditions | yes | yes |
| WAVE の再生時間が短すぎます | playback time 20 ms or less | yes | yes |
| ".mld"ファイルを保存できません | same-name read-only file or folder not writable | yes | yes |
| ディスク容量が足りません | disk full; free space and retry | not listed | yes |

### Differences between variants/versions
| Item | WMC-MA2 Ver 1.0.0 (2003/05/07) | WMC-MA3-N Ver 1.0.0 (2003/11/20) |
|---|---|---|
| Sampling rate | exactly 8 kHz or 4 kHz | 4 kHz to 16 kHz inclusive |
| Format statement | not given | PCM stated |
| Length limit | 16 s (8 kHz) / 32 s (4 kHz) | about 250 kB of WAVE |
| Downsampling option | yes (8 kHz to 4 kHz) | none |
| Disk space error | not in the table | in the table |
| Option dialog | has downsampling checkbox | Title, Copyright, Protection Availability only |
| Mention of .mld in text | "MLD file (.mld)" | "MLD file" |
| Other text, environment, steps, FAQ | same | same |

### Open points
- Output MLD codec, sample rate in the file (does MA3 keep 16 kHz?), size per second.
- Whether stereo or 8-bit inputs are rejected with "unsupported format" (implied by the conditions only).
- Behavior on truncation (hard cut, no message).
- Maximum Title and Copyright lengths and encoding.

## Files shipped under D:/GitHub/edifon-ref/yamaha/ for these tools (names and sizes in bytes, from file system listing; nothing executed) (measured)
| Path (relative to yamaha/) | Size |
|---|---|
| MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/bin/LSC-MA7.exe | 413696 |
| MA-1-2 to MA-7 converter (LSC-MA7)/LSC-MA7-j/doc/LSC-MA7-UM100.pdf | 244433 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/LicenseMA1-e.txt | 2507 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_121.exe | 401408 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Gl121-e.pdf | 252239 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-e/SscMA1_Um121-e.pdf | 242825 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/licenseMA1-j.txt | 2078 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_121.exe | 401408 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Gl110-j.pdf | 287043 |
| SMF to SMAF Converter (SSC-MA1)/SSC-MA1-j/SscMA1_Um110-j.pdf | 267437 |
| Wave to MLD Converter/WMC-MA2-N-j/Doc/wmcma2_um100-j.pdf | 208646 |
| Wave to MLD Converter/WMC-MA2-N-j/WMC-MA2_N__multibyte/wmcma2m_N.exe | 503808 |
| Wave to MLD Converter/WMC-MA3-N-100-j/Bin_multibyte/wmcma3m_N.exe | 507904 |
| Wave to MLD Converter/WMC-MA3-N-100-j/Doc/wmcma3_N_um100_j.pdf | 105697 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/WSC-MA2-j-win.txt | 2172 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Doc/Wscma2_um210.pdf | 120633 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Sample/CoolGuitar.mmf | 16966 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Sample/CoolGuitar.wav | 67244 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Sample/FunkyGuitar.aif | 68452 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/Sample/FunkyGuitar.mmf | 17123 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-j/WSC-MA2/wscma2j.exe | 507904 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/WSC-MA2-win-u.txt | 2559 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Doc/wscma2_um210_e.pdf | 224645 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/CoolGuitar.mmf | 16966 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/CoolGuitar.wav | 67244 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/FunkyGuitar.aif | 68452 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/Sample/FunkyGuitar.mmf | 17123 |
| Wave to SMAF Converter/WSC-MA2-SMAF-210-u/WSC-MA2/wscma2u.exe | 520192 |
| Wave to SMAF Converter/WSC-MA2-SMAF-MAC-101-j/WSC-MA2-SMAF-MAC-101-j.dmg | 2621440 |
| Wave to SMAF Converter/WSC-MA2-SMAF-MAC-101-u/WSC-MA2-SMAF-MAC-101-u.dmg | 2621440 |

Notes: SscMA1_121.exe is byte-identical in the -e and -j folders (SHA-256 prefix d4040587804877f7). The CoolGuitar.mmf samples are identical between -j and -u. The Mac .dmg files are exactly 2621440 bytes (2.5 MiB), possibly truncated copies.

---

## SCP-MAX (MMF to MLD): plugin family

Scope: Yamaha SCP-MAX / SCP converter shell plus the converter plugins SCP-MA2-N, SCP-MA3-N, SCP-MA5-N, SCP-MA7-N (Japanese, NEC terminals), SCP-MA2-P, SCP-MA3-L, SCP-MA5-L, SCP-MA5-S (English). Sources are the user manuals (UM) and release note (RN) under text/SCP-MAX (MMF to MLD)/. Page numbers are the "===== page N =====" markers of the text files (printed page numbers match them from page 4 on). Event tables whose text extraction was ambiguous were checked on a rendered image of the PDF (measured: pymupdf render of SCP-MA2-N UM page 19 and SCP-MA5-N UM page 21).

Manuals read in full: SCP-MA7-N UM (24 pages), SCP-MA5-N UM, SCP-MA5-L UM (all text). SCP-MA3-N, SCP-MA2-N, SCP-MA2-P, SCP-MA3-L, SCP-MA5-S were read fully for the parts that differ from the generation reference (line-level diff against the reference manual, then the differing sections read in full) and the shared parts (menus, dialogs, progress dialog) are identical text.

## What the family is

### Host and plugin architecture
- There is no ATS authoring tool host. The host is the standalone converter shell "SCP" (file name SCP.exe in the 2007 N package, SCP-MAX.exe in the 2005/2006 English packages). The manual calls it "the application itself"; it does file input/output, and plugins "convert the data". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt, page 6; read: SCP-MAX (MMF to MLD)/SCP-MA5-L-100-e/Doc/SCP-MA5-L_Plugin_UM100_e.txt, page 6)
- The shell is a Windows application for Windows 2000 / XP, no installer: "copy the files to a suitable location and use them". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, pages 4 and 5)
- A plugin is a Plugin_xxx.dll in the same directory as the exe, with a sub-directory Plugin_xxx\ that holds its converter DLLs and its .ini. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 5)
- Revision history: Ver. 1.0.0 (2004) were standalone applications (SCP-MA5-S: 2004/02/03, MA2-P and MA3-L: 2004/09/10); Ver. 1.1.0 (2005) "overall updated with making application into Plugin"; the 2007 N manuals (1.1.0.1) rename SCP-MAX.exe to SCP.exe, add the Plugin column to the list view and revise the Progress dialog. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt, page 2; read: SCP-MAX (MMF to MLD)/SCP-MA2-P-110-e/Doc/SCP-MA2-P_Plugin_UM110_e.txt, page 2; read: SCP-MAX (MMF to MLD)/SCP-MA5-S-110-e/Doc/SCP-MA5-S_Plugin_UM110_e.txt, page 2)
- Conversion is two-stage: SMAF is first converted to an intermediate form ("Native" for MA-3/MA-5, "SMF (MA-7 intermediate file)" for MA-7), then the intermediate form is converted to MFi. This follows from error texts "Error Convert Native" and "Error Convert SMF / Error Convert MFi v4.0". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt, page 20; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 19)

### Meaning of the letters
| Letter | Meaning per documents | Source |
|---|---|---|
| N | NEC terminals (docomo i-mode). "MFi3.1[NEC/505, 252, 900, 506]", "MFi2.0[NEC/503]", "MFi3.0[NEC/504, 251, 2051 (FOMA), overseas MA-3 terminals]", "MFi4.0[NEC/902 and later]". MA7 manual: "MFi4.0(NEC)(Melody Format for i mode for NEC Ver4.0)". | read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p5; SCP-MA3-N p5; SCP-MA5-N p5; SCP-MA7-N p4 |
| L | LG. SCP-MA5-L creates "MFi including the LG extension messages". The MA3-L and MA5-L manuals do not state a MFi version in the function description, but the error texts say "MFi v3.1" for both. | read: SCP-MAX (MMF to MLD)/SCP-MA5-L-100-e/Doc/SCP-MA5-L_Plugin_UM100_e.txt p5, p17; SCP-MA3-L-110-e/Doc/SCP-MA3-L_Plugin_UM110_e.txt p17 |
| P | Not defined in the manual text. The plugin creates "MFi" from SMAF/MA-2, error text says "MFi2.0". Carrier or vendor is not stated (open point). | read: SCP-MA2-P-110-e/Doc/SCP-MA2-P_Plugin_UM110_e.txt p5, p17 |
| S | Not defined in the manual text. DLL name is CnvMA5MFi_SS.dll, MFi v3.1 in errors. Carrier or vendor not stated (open point). | read: SCP-MA5-S-110-e/Doc/SCP-MA5-S_Plugin_UM110_e.txt p6, p17 |

Plugin name pattern SCP-MA<n>-<letter>: n is the SMAF sound-chip generation (2, 3, 5, 7), the letter the target terminal family. The N generations are packaged together as one release SCP-MA-N Ver 2.1.0 (2007/10/1). The ini caption of the L31 plugin is "L341i <SCP-MA3-L>" (measured: Plugin_L31.ini content), which suggests an LG model name but the manuals do not explain it.

### Generation / variant matrix
| Plugin | Input (SMAF) | Output | Target terminals named | Plugin DLL, folder, ini | Converter DLLs | Default Output sub-folder (Path) | Manual |
|---|---|---|---|---|---|---|---|
| SCP-MA2-N | SMAF/MA-2 | MFi2.0 | NEC 503 | Plugin_N20.dll, Plugin_N20\, Plugin_N20.ini | S2M_N.dll | MA2MFi_N20 | MA2-N UM 1.1.0.1 |
| SCP-MA3-N | SMAF/MA-3 | MFi3.0 | NEC 504, 251, 2051 (FOMA), overseas MA-3 terminals | Plugin_N30.dll | CnvMA3SMAF.dll, CnvMA3MFi_N30.dll | MA3MFi_N30 | MA3-N UM 1.1.0.1 |
| SCP-MA5-N | SMAF/MA-5 | MFi3.1 | NEC 505, 252, 900, 506 | Plugin_N31.dll | CnvMA5SMAF.dll, CnvMA3MFi_N.dll (manual text; the shipped file is CnvMA5MFi_N.dll) | MA5MFi_N31 | MA5-N UM 1.1.0.1 |
| SCP-MA7-N | SMAF/MA-7 | MFi4.0 | NEC 902 and later (release note: N902, N903, N904) | Plugin_SM7_N40.dll, Plugin_SM7_N40\ | CnvMA7MFi_N.dll, CnvMA7SMAF.DLL, CnvMA7SMF.DLL | MA7MFi_N40 | MA7-N UM 1.0.1, RN 2.1.0 |
| SCP-MA2-P | SMAF/MA-2 | MFi2.0 (error text) | not named | Plugin_P20.dll | S2M_P.dll | MA2MFi_P20 (measured: ini) | UM 1.1.0 (2005/03/31) |
| SCP-MA3-L | SMAF/MA-3 | MFi v3.1 (error text) | LG (letter only) | Plugin_L31.dll | CnvMA3SMAF.dll, CnvMA3MFi_L31.dll | MA3MFi_L31 (measured: ini) | UM 1.1.0 (2005/1/08) |
| SCP-MA5-L | SMAF/MA-3 and SMAF/MA-5 | MFi v3.1 incl. LG extension messages | LG | Plugin_L531.dll | CnvMA3SMAF.DLL, CnvMA5SMAF.DLL, CnvMA5MFi_L.dll | MA5MFi_L531 (measured: ini) | UM 1.0.0 (2006/02/27) |
| SCP-MA5-S | SMAF/MA-3 and SMAF/MA-5 | MFi v3.1 | not named | Plugin_S31.dll | CnvMA3SMAF.DLL, CnvMA5SMAF.DLL, CnvMA3MFi_SS.dll (manual text; shipped file is CnvMA5MFi_SS.dll) | MA5MFi_S31 (measured: ini) | UM 1.1.0 (2005/02/22) |

(read: the manual pages named in the table; the Output sub-folder defaults for N come from the ini examples in each N manual, p15-17; "measured" values are from the ini files shipped under yamaha/SCP-MAX (MMF to MLD)/ and cat output.)

Note on SCP-MA3-N / MA3-L / MA5-L / MA5-S: MA3 plugins (N30, L31) accept only SMAF/MA-3 (MTR chunk No = 5). The L531 and S31 plugins carry both the MA-3 and MA-5 SMAF readers, so one plugin accepts both generations. (read: SCP-MA5-L UM p5, p6, p16; SCP-MA5-S UM p5, p6)

## SCP shell (common to all plugins)

### Purpose
Drag-and-drop batch conversion of SMAF files (.mmf) into MFi files (.mld). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, pages 5, 16)

### Inputs and outputs
- Input: SMAF/MA-n file(s) or a folder containing them, dropped on the main window, or one file via File > Open. Multi-file and folder input only through drag and drop. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, pages 5, 7)
- Output folder: "Output" sub-folder of the input file's directory (created if missing), then the plugin Path folder, written as "Output\<Path>(YYYYMMDD)\<input file name>.mld" (YYYYMMDD is the date, example 20070904). The N manuals state this format; the English manuals only say it is output to the folder designated by Path under the Output folder. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 16; read: SCP-MA5-L UM p15)
- Output file name: input file name + ".mld" (the log example shows test.mmf becoming test_scp.mld; the text says "input file name + .mld"; the example suggests an "_scp" suffix, the manual does not explain it). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 16-17)
- Log files (if "Output log file" is checked): Log_YYYYMMDD.txt and Error_YYYYMMDD.txt in the same directory as the output file. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 16)
- Log_YYYYMMDD.txt columns: MA3/MA5/MA2 manuals: in file, in class, in type, out file (example row test.mmf 0x01 0x01 test_scp.mld in N manuals; 0x01 0x32 in the MA5-L manual). MA7 manual: result (Error/OK), in file, in param1 (content class), in param2 (content type), out file, out param1 (MFi version, e.g. 4.0), out param2 (no information, "-"); example rows: "OK test.mmf 0x00 0x39 test_scp.mld 4.0 -" and "Error test2.mmf 0x00 0x00 NO - -". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, pages 16-17; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt, page 18)
- Error_YYYYMMDD.txt: error number, error text, full file path, e.g. "(007)Illegal ContentsType [C:\Data\test.mmf]". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt, page 17)

### Command line
None documented. The manuals describe only drag-and-drop and File > Open. Whether SCP.exe accepts command-line arguments is not stated (open point).

### Functions and settings (shell)
| Item | Range / default | Meaning | Source |
|---|---|---|---|
| File > Open (O) | one file | file dialog to choose the SMAF | read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p7 |
| File > Exit (X) | | exit; also Close button, system menu Close, window close button, Alt+F4 | p5, p7 |
| Option > Plugin Setting (P) | | opens the Plugin Setting dialog | p7 |
| Help > Version Info (A) | | shows version of SCP and plugins | p7 |
| Output log file. check box | default unstated | write the two log files | p6 |
| Close button | | exit | p6 |
| List view | columns Plugin (DLL name; empty if the error occurred before plugin processing), Filename, Code/Message (number in parentheses = index into the error tables). Column Plugin exists only in the 2007 manuals (1.1.0.1 history entry "3.1.2 list view Plugin item added"); the 2005/2006 English list has only file name and Code/Message | p8; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p2, p9 |
| System menu | Move, Size, Minimize, Maximize, Close, Version Information (A); window is resizable | p8 |
| Title bar | only "SCP", because of batch processing no file name is shown | p6 |

### Plugin Setting dialog (columns USE / Caption / Path / Version, buttons OK / Cancel)
| Column | Value | Meaning | Source |
|---|---|---|---|
| Use (called "Convert" in MA2/3/5-N and the English manuals) | ON/OFF, default ON at first start | double-click toggles; ON = plugin converts. State is saved at exit (MA7 manual) and stored in the ini [Use] Valid=ON/OFF (read at start) | read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p9, p15 |
| Caption | text | description of plugin target; double-click opens the plugin extension dialog | p9 |
| Path | output folder name below Output\ | double-click to change. Rejected if longer than 32 bytes or if it contains any of \ / : , ; * ? " < > | | p9 |
| Version | text | double-click opens the plugin extension dialog | p9 |
| OK / Cancel | | confirm / discard | p9 |

### Plugin ini files (all unchanged by default; "no need to rewrite")
Format, e.g. Plugin_SM7_N40.ini: `[Caption] name=<SCP-MA7-N(SMAF -> MFi)>`, `[Path] name=MA7MFi_N40`, `[Use] Valid=ON`. Only the MA7 ini has the [Use] section in the shipped files (measured: the other inis contain only [Caption] and [Path]). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p15; measured: ini files)

### Progress dialog
Shows (numbers refer to the MA7 manual): progress bar; processed files / total input files; enabled plugins / registered plugins; number of outputs possible from enabled plugins; result count (= success + unsupported format + failure); success count; unsupported-format count; failure count; read-failure input files; write-failure output files; plugin-processing failures; a button that reads STOP while processing (aborts) and OK after the end (closes). The English 2005/2006 manuals list a reduced set: progress bar, total file number, successfully processed, unsuccessfully processed, unsupported format (files that failed at interpretation because the SMAF format is wrong), OK/STOP button. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p13-14; read: SCP-MA5-L UM p13)

### Overwrite confirmation dialog
Shown when an output file with the same name exists. Yes (Y): all following files are processed in overwrite mode. No (N): processing ends at that point. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p15)

### Shell message boxes
| Message | Meaning |
|---|---|
| (log file name) can't open. | opening the log file failed |
| (log file name) path length error. | log output path is 260 bytes or longer |
| Folder can't open. | dropped folder cannot be made the current folder |
| Setting for conversion process is not available. | (MA7 manual only) no plugin has Use ON |
(read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p23; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p20)

### Multi-plugin behaviour (release note 2.1.0)
- The N package registers all four plugins (MA-2, 3, 5, 7); default Use is ON for all. Every input file is run through every enabled plugin in the order MA-2, 3, 5, 7. A SMAF/MA-3 file therefore converts successfully in the MA-3 plugin and fails in the MA-2, MA-5, MA-7 plugins. The Progress dialog shows only the result of the last started plugin (MA-7), e.g. "Non Supported Format", while the list view shows e.g. "Not SMAF/MA-2" and "Not SMAF/MA-3". The .mld of the matching plugin is still created in the Output folder. Recommendation: set Use ON only for the plugin needed. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt, page 5; also in the Ver1.1.0 note of SCP-MA-N-210-j.txt, which is a shipped text file, not a manual)
- Character code: default of all N plugins is Shift-JIS. The MA-7 plugin is fixed to Shift-JIS. For overseas terminals, choose the best Code Type in the Information dialog (double-click the plugin row). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt, page 6)

### Common SMAF file errors (file-processing errors, list view numbers)
| No | Text | Meaning |
|---|---|---|
| 1 | Not SMAF file | extension is not .mmf |
| 2 | Not SMAF format | file header is not MMMD |
| 3 | Not SMAF/MA-n format | MTR chunk No wrong. MA-2: "not 1-4"; MA-3: "not 5"; MA-5 plugin N: "incorrect" (MA-5 "No" value not stated); MA-7: "MTR chunk No is not 7"; L/S plugins: "Not SMAF/MA-3 or SMAF/MA-5 format" |
| 4 | Illegal file length | below minimum file size |
| 5 | Illegal ATSig | MA-3/5: ATSig exists in CNTI (so ATSig is not accepted); MA-7 manual: "ATSig does not exist in CNTI" (opposite meaning). Absent in the MA-2 table |
| 6 | Illegal chunk length | chunk size wrong |
| 7 | Illegal Contents Type | content type not a target of processing (which types are accepted is not listed) |
| 8 | Illegal CRC | CRC wrong |
| 9 | Failed in loading of contents info | no CNTI chunk |
| 10 | Failed in loading of optional data | no sub-chunk Dch in OPDA |
| 11 | Failed in loading of track chunk | track chunks missing |
| 12 | Memory allocation error | |
| 13 | File open error | |
| 14 | File load error | |
| 15 | File save error | |
| 16 | File path length error. | path 260 bytes or longer |
| 17 | Folder open error. | output folder problem (access restriction) |
| 27 | Failed in converting of information. | MA-7 only: conversion into output character code failed |
(read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p19; SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p19-20; SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt p18-19; SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p17; SCP-MA2-P UM p16 (no No. 5 row))

### Shared DLL error messages (logged only; MA-3/5/2 manuals)
E01 Can not convert (file cannot be created due to error). E02 Output buffer length error (converted file does not fit in the buffer). E03 Illegal format (invalid format identifier). E04 Illegal function parameter. E05 Illegal event (undefined event). E06 Buffer overflow (temporary buffer). E07 RAM size overflow (used RAM exceeds the limit). E08 Illegal header information. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p20; the MA-7 manual repeats them on p20 for error 703; MA2-N list not read separately: the MA2-N manual p17-18 uses the same structure, E codes not verified there.)

### Recommended environment
- N manuals: Windows XP / 2000; Pentium/Celeron or compatible, 266 MHz or more; 64 MB memory or more; 40 MB free disk or more. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p4)
- English L manual: 400 MHz or faster CPU, 64 MB, 40 MB. (read: SCP-MA5-L UM p5)
- No ATS, no host application, no installer. The user manual states nothing about display information (graphics, text on display) other than "display-system information in SMAF is completely ignored in conversion to MFi" (N manuals, section 1.2, note).

## SCP-MA2-N and SCP-MA2-P (SMAF/MA-2 to MFi2.0)

### Purpose
Create MFi (MFi2.0 per output format line "MFi2.0[NEC/503]" in the N manual) from SMAF supporting the MA-2 chip. "SMAF display-system information is completely ignored" in the MFi. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p5; read: SCP-MA2-P UM p5)

### Inputs and outputs
- Input: SMAF/MA-2, MTR chunk No 1 to 4. Output: .mld, MFi2.0. Target terminal named only for N (NEC 503); P unnamed. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p5, p17)

### Functions and settings
Plugin dialog tabs: Information and Version (no Velocity, no Master Volume tab). Information items (the same mechanism for all plugins: a left check box activates the right-hand edit box or radio buttons; unchecked items are taken from the SMAF):
| Item | Limit | Source tag when unchecked | Notes |
|---|---|---|---|
| Code Type (N manual only) | S-JIS, UTF-8, UCS-2 | | choose per terminal; the text is converted accordingly (MA2-N manual) |
| (P manual: no selection) | | | "All input character strings are converted into UCS-2 and then formed into MFi" |
| Title | 50 bytes | song title (ST) tag | |
| Copyright | 255 bytes | Copyright (CR) tag | |
| Author info | 255 bytes | management group (GR) tag | |
| Protection Availability | radio buttons | transfer enable/disable setting of SMAF | N (Japanese): "ON = redistribution not possible, OFF = possible"; P (English): "ON: redistribution is possible, OFF: not possible". The two manuals state opposite meanings (see Open points) |
There is no Provider info item in MA2-N and MA2-P (it appears first in the MA3 manuals). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p11-13; read: SCP-MA2-P UM p10-11)

### Exact rules the manual states (event correspondence SMAF/MA-2 to MFi)
| SMAF/MA-2 | MFi |
|---|---|
| Note Message, Octave Shift | Note Message (note 1) |
| Bank Select, Program Change | Bank Change, Program Change, Channel Configuration |
| Modulation | Extended Vibrato designation |
| Channel Volume, Expression | Channel Volume |
| Pan | Panpot |
| Pitch Bend | Extended Pitch Bend designation |
| Setup data chunk | Extended FM Tone designation |
| Wave Message | Extended ADPCM Note setting (N manual) / "Extended ADPCM Waveform designation" (P manual) |
| Audio Volume | Extended ADPCM Volume designation |
| Wave data chunk | Extended ADPCM Waveform/Tone designation |
| Option L2 tag, Channel Status | Extended Sync Status |
Note 1: SMAF/MA-2 notes that overlap on the same key in the same channel are merged into one note, "according to MFi specification". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p19, measured on image of the PDF; read: SCP-MA2-P UM p18) The row grouping is read from the image: the right cell of each group of left cells lists all the MFi items. The pairing inside a group (which left item produces which right item) is not stated.

### Limits and error messages (MFi-stage, MA-2)
| No | Text | Meaning |
|---|---|---|
| 101 | S2M_N.dll load error. (P: S2M_P.dll) | DLL load failed |
| 102 (N) / 103 (P) | Error Convert MFi2.0 | conversion from SMAF/MA2 failed |
| 104 (N only) | ADPCM message over error. | ADPCM event exceeds the limit of 150 bytes |
| 105 (N only) | Can not use 4 operator tone. | FM 4-operator tone is used, conversion fails |
(read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA2-N_Plugin_UM1101.txt p18; read: SCP-MA2-P UM p17; N has no 103, P has no 102, 104, 105.)

### Differences N vs P
Code Type selectable (N) vs fixed UCS-2 (P); error numbers 102/104/105 only in N; manual version 1.1.0.1 (2007) vs 1.1.0 (2005); no Plugin column in list view for P. File and plugin names differ (Plugin_N20.dll, S2M_N.dll vs Plugin_P20.dll, S2M_P.dll).

### Open points
Volume or velocity scaling for MA-2, Octave Shift handling, ADPCM sample format or sample-rate limits, MFi size limits: not stated.

## SCP-MA3-N and SCP-MA3-L (SMAF/MA-3 to MFi3.0 or v3.1)

### Purpose
MA-3 SMAF to MFi (NEC 504/251/2051 FOMA/overseas MA-3 with MFi3.0 for N; L creates MFi with MFi v3.1 per error text). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt p5; read: SCP-MA3-L UM p17)

### Inputs and outputs
Input SMAF/MA-3 (MTR chunk No 5). Output .mld in Output\<Path>(YYYYMMDD)\. The MA3-N release note states that MA-3 SMAF converted this way plays as-is on N504 and N251; for N2051 (FOMA) and overseas MA-3 terminals the Velocity conversion option of SCP must be used. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt p4)

### Functions and settings
| Setting | Plugin | Values | Meaning |
|---|---|---|---|
| Code Type | N | S-JIS, UTF-8, UCS-2; default Shift-JIS | output character code |
| Code (L) | L | fixed UTF-8 ("entered character strings are all converted into UTF-8 and output to MFi") | |
| Title / Copyright / Author info / Provider info / Protection Availability | N, L | as in the MA2 table plus Provider info (255 bytes, from SMAF management information (MI) tag when unchecked) | |
| Velocity tab | N only | check box "Velocity Curve 20log -> 40log Curve"; adjusts the velocity curve expression from 20log to 40log | read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt p13 |
| Version tab | N, L | shows plugin version | |
The L manual has two tabs (Information, Version). The release note says that MA-3 and MA-5 NEC terminals have different velocity curves and different WT level adjustment, so the volume can differ even with the same MA chip. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt p4)

### Exact rules the manual states (SMAF/MA-3 to MFi)
| SMAF/MA-3 | MFi |
|---|---|
| Tempo (Master Track) | Tempo |
| Note Message | Note Message (note 1) |
| StreamOn / StreamOff | (also in Note Message cell; no separate mapping stated) |
| Bank Select, Program Change | Bank Change, Program Change, Channel Configuration |
| Modulation Depth | Modulation |
| Channel Volume, Expression | Channel Volume |
| Pan | Panpot |
| Hold1 | Hold1 |
| Data Entry, RPN | Pitch Bend Range |
| Mono mode on | Mono on |
| Poly mode on | Poly on |
| Pitch Bend | Pitch Bend, Fine Pitch Bend-B |
| Master Volume | Max Gain, Master Volume |
| MA-3 Stream PCM Wave panpot | Stream Pan |
| MA-3 Voice (Tone) Parameter Registration | FM Voice designation, Extended WT Voice designation |
| MA-3 Voice Waveform Registration | Extended WT Waveform designation |
| MA-3 Stream PCM Reserve | Stream Number designation |
| Stream wave data chunk | Extended Stream Waveform designation (note 2: 8-bit PCM not supported) |
| Channel Status | Channel Status |
| Contents Type | Pronunciation mode designation |
| ALL Sound Off, Reset All Controller, ALL Note Off, MA-3 Native reset | no corresponding output |
| MA-3 Stream PCM Pair | N: Stream Slave On; L: no corresponding output |
| MA-3 User Event | N: User Event; L: no corresponding output |
| MA-3 FM Basic Waveform Registration | N: Extended FM Basic Waveform; L: no corresponding output |
Events without MFi counterpart are ignored. Note 1: notes overlapping on the same channel and key are concatenated into one note per MFi specification. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt p20-21; read: SCP-MA3-L UM p18)
The row grouping of the N table was read from the text order, where the left items of a group are listed first; the MA5-N table (checked on an image) has the same grouping, so I used it as the model. Where one left item is listed under "StreamOn / StreamOff" the exact pairing is not stated.

### Limits and error messages
| No | Text | Meaning |
|---|---|---|
| 201 | CnvMA3SMAF.dll load error. | |
| 202 | CnvMA3MFi_N30.dll (L: CnvMA3MFi_L31.dll) load error. | |
| 203 | Error Convert Native. | SMAF/MA3 to Native failed |
| 204 | Error Convert MFi v3.0 (L: v3.1). | Native to MFi failed |
| 205 | Warning Convert MFi v3.0 (L: v3.1) | warning; the portion with a problem is ignored "according to the specification of MA-3 authoring tool" and processing continues |
Warnings only in the log (detail of 205):
| Code | Text | Meaning |
|---|---|---|
| W01 | Mono/Poly On in illegal position. | problem in Mono on / Poly on position |
| W02 | Assigned SPCM size exceed the limit. | Stream PCM size above limit 64 kbyte |
| W03 | Nonsupport Sampling Frequency. (under 16kHz) | Fs above the upper limit 16 kHz (text says "under" in the code label) |
| W04 | Nonsupport Sampling Frequency. (over 4kHz) | Fs below the lower limit 4 kHz |
| W05 (L only) | Nonsupport 8bit PCM. | 8-bit PCM is set |
| W06 (L only) | Nonsupport FM Base Wave Setting event. | FM basic waveform is set |
| W07 (L only) | Nonsupport Stream PCM Pair event | Stream PCM Pair is set |
(read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA3-N_Plugin_UM1101.txt p19-20; read: SCP-MA3-L UM p17)
So the usable stream PCM range for MA-3 is 4 kHz to 16 kHz, total Stream PCM size 64 kbyte. Sample bit depth other than the 8-bit restriction is not stated.

### Differences N vs L
N: Code Type selectable, Velocity tab, Stream Slave On, User Event and FM basic waveform mapped, no W05-W07. L: UTF-8 fixed, W05-W07 warnings, these events dropped. N manual 2007 revision; L 2005.

### Open points
Whether SCP-MA3-N applies a velocity formula other than the label "20log to 40log" is not stated. How a MA-3 stream is mapped to MFi note timing is not stated.

## SCP-MA5-N, SCP-MA5-L and SCP-MA5-S (SMAF/MA-5 to MFi3.1)

### Purpose
MA-5 (and, in L and S plugins, also MA-3) SMAF to MFi3.1. N: NEC 505, 252, 900, 506; L: with LG extension messages. Release note: "SMAF/MA-5 converted for N505 and N252 can sound different in volume balance from the original; MA-5 to N900 and N506 plays as-is". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p5; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt p4; read: SCP-MA5-L UM p5)

### Inputs and outputs
- Input: SMAF/MA-5. L/S: SMAF/MA-3 or SMAF/MA-5. Output .mld MFi3.1. (read: SCP-MA5-L UM p15; SCP-MA5-S UM p15)
- Size limits for the output file are not stated in the manuals (only the string limits and the stream/sample limits below).

### Functions and settings
| Setting | N | L | S |
|---|---|---|---|
| Code Type | S-JIS, UTF-8, UCS-2 (default Shift-JIS) | fixed UTF-8 | fixed UTF-8 |
| Title (50 bytes), Copyright (255), Author info (255), Provider info (255), Protection Availability | yes | yes | yes |
| Master Volume tab | yes (check box Regulate Master Volume; slider with left/right buttons; shown in dB / %; range not stated) | no | no |
| Version tab | yes | yes | yes |
Master Volume tab effect: Master Volume adjustment is applied during the MFi conversion. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p12-15; read: SCP-MA5-L UM p10-12; SCP-MA5-S UM p10-12)

### Exact rules the manual states (SMAF/MA-5 to MFi)
| SMAF/MA-5 | MFi |
|---|---|
| Tempo (Master Track) | Tempo |
| Note Message | Note Message, StreamOn / StreamOff |
| Bank Select, Program Change | Bank Change, Program Change, Channel Configuration |
| Modulation Depth | Modulation |
| Channel Volume, Expression | Channel Volume |
| Pan | Panpot |
| Hold1 | Hold1 |
| Data Entry, RPN | Pitch Bend Range |
| Mono mode on | Mono on |
| Pitch Bend | Pitch Bend, Fine Pitch Bend-B |
| Master Volume | Max Gain, Master Volume |
| MA-5 Stream PCM Wave panpot | Stream Pan |
| MA-5 Voice Parameter Registration | FM Voice, Extended WT Voice, AL Voice designation |
| MA-5 Voice Waveform Registration | Extended WT Waveform designation |
| MA-5 Stream PCM Reserve | Stream Number designation |
| AL Voice Channel Registration | AL ch designation |
| Filter Resonance | Filter Resonance |
| Brightness (Briteness) | Filter Brightness |
| Stream wave data chunk | Extended Stream Waveform designation (8-bit PCM not supported) |
| Channel Status | Channel Status |
| Contents Type | Pronunciation mode designation |
| ALL Sound Off, Reset All Controller, ALL Note Off | no corresponding output |
| MA-5 User Event | N: User Event setting; L, S: no corresponding output |
| MA-5 FM Basic Waveform Registration | N: Extended FM Basic Waveform; L, S: no corresponding output |
| HV Note On | N: HV On; L, S: no corresponding output, and a SMAF/MA-5 with HV is treated as a conversion error |
Events with no MFi counterpart are ignored in principle. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p21, checked on image; read: SCP-MA5-L UM p19; read: SCP-MA5-S UM p19)
Contradiction: the N table lists "HV Note On -> HV On" yet the N manual error list has no HV error; L and S manuals say HV is a conversion error (305). The N manual says the MFi version is 3.1; HV On in MFi3.1 is not explained. This is an open point.

The L and S manuals also contain the MA-3 table (same as for SCP-MA3-L).

### Limits and error messages
| No | Text | Meaning | Plugin |
|---|---|---|---|
| 301 | CnvMA5SMAF.dll load error. | DLL load | N, L, S |
| 302 | CnvMA5MFi_N.dll (L: _L.dll, S: _SS.dll) load error | DLL load | N, L, S |
| 303 | Error Convert Native. | SMAF/MA5 to Native failed | N, L, S |
| 304 | Error Convert MFi v.3.1 | Native to MFi failed | N, L, S |
| 305 | HV data chunk is not support. | conversion of data containing HV fails | L, S |
| 306 | 64 voice mode is not supported. | a 64-voice SMAF cannot be converted | N |
| 307 | Waring (L: Warning) Convert MFi v3.1. | warning; the parts concerned are skipped following the MA-5 authoring tool specification | N, L (not listed for S) |
| E01-E08 | see shell section | log only | all |
| W01 (N) / W05 (L) | Nonsupport 8BitPCM | 8-bit PCM stream data present, not supported | N, L |
L and S also list the MA-3 messages 201 and 203 (and L: 5.1.2 table of MA-3 errors), without the MA3 warnings W01-W07 of SCP-MA3-L. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA5-N_Plugin_UM1101.txt p20; SCP-MA5-L UM p17; SCP-MA5-S UM p17)

### Differences between N, L, S
- L and S convert both MA-3 and MA-5 in one plugin; N has separate MA-3 and MA-5 plugins.
- N has the Master Volume tab and maps User Event, FM base waveform and HV On; L and S do not.
- N error 306 and W01 numbering differ from L (W05).
- S has no warning 307 in its tables and no per-error warnings list.
- Character encoding: N selectable, L and S UTF-8.

### Open points
Master Volume range and the dB/percent formula, the MA-5 velocity handling, loop handling, channel mapping, stream PCM limits for MA-5, exact meaning of "Max Gain" and "Fine Pitch Bend-B", Filter parameter ranges: not stated in the manuals.

## SCP-MA7-N (SMAF/MA-7 to MFi4.0, NEC 902 and later)

### Purpose
Convert SMAF/MA-7 ("Synthetic Music Mobile Application Format MA-7") into MFi4.0 (NEC), for NEC 902 and later (release note: N902, N903, N904). Added in release 2.1.0 on 2007/10/1. LED may not light up, as in SMAF. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p4; read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt p4)

### Inputs and outputs
- Input SMAF/MA-7 (MTR chunk No 7). Display-system information in the SMAF is "completely ignored" in MFi. Output .mld, MFi4.0, version value 4.0 in the log. Intermediate SMF form (MA-7 intermediate file). (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p4, p16-19)
- File set: SCP.exe, Plugin_SM7_N40.dll, folder Plugin_SM7_N40\ with CnvMA7MFi_N.dll ("MFi4.0(NEC) -> SMAF/MA converter" in the manual's description, presumably meaning the reverse direction label is a typo), CnvMA7SMAF.DLL (SMAF/MA-7 to SMAF/MA converter), CnvMA7SMF.DLL (SMF/MA-7 to SMAF/MA converter), Plugin_SM7_N40.ini. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p5)

### Functions and settings
Plugin dialog "SCP-MA7-N-SM": Information tab and Version tab. Information:
| Item | Limit | Output tag | Source when unchecked |
|---|---|---|---|
| Code Type | fixed Shift-JIS | | |
| Title | 50 bytes | MFi titl | SMAF song title (ST) tag |
| Copyright | 255 bytes | MFi copy | SMAF Copyright (CR) tag |
| Author info | 255 bytes | MFi auth | SMAF management group (GR) tag, otherwise a half-width space |
| Provider info | 255 bytes | MFi prot | SMAF Management info (MI) tag, otherwise a half-width space |
| Protection Availability | ON = redistribution not allowed, OFF = allowed | MFi sorc | SMAF transfer enable setting |
The Information settings apply to all files processed together. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p10-11)

### Exact rules the manual states
- Audio data: SMAF/MA-7 allows 4-bit ADPCM, 8-bit PCM (2's complement), 8-bit PCM (offset binary), 16-bit PCM (2's complement). MFi4.0 allows only 4-bit ADPCM, so all other audio data is deleted; log warnings M053 "AudioData parameter(s) specified incorrectly." and M058 "Audio data not found for specified ID.". (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p24)
- Audio sampling frequency: SMAF/MA-7 allows 4 kHz to 48 kHz, MFi4.0 only 4 kHz to 16 kHz; audio above 16 kHz is deleted, same warnings M053, M058. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p24)
- Total length limit: warning S008 if the converted TotalLength exceeds 2000 sec. (p20)
- Note numbers 115-127 in SMAF are suppressed (S004). Mono-mode channel: more than one note at the same time, last note kept (S003). Several user events at the same time: last kept (S007). Send level during an audio note is ignored (S005). (p20)
- Parameter-range handling in MFi stage (warnings, level 2): note number of melody or drum instrument out of range (M016, M017), pitch bend range (M018), master volume (M020), user event 0 to 15 (M050), SfxChange ID range 0-31 / 64-95 (M071), velocity (M066), control-change parameter (M070). ToneSetting: unused ToneSetting, WT wave, FM wave and audio data are deleted (M073-M076); tones with the same bank setting: first one wins (M077); fine/coarse tune combinations beyond the limit are deleted (M079). Strings longer than the limit are adjusted (M068). (p21-23)
- Limits stated in the error list: WT(ROM) ID limit 28 (M093), WT ID limit 128 (M094), FM wave data size 1024 samples (M136), HV script size limit (M130, size not stated), tempo range (M124, range not stated), Q00 / Q0F required once (M001-M006, M091).
- Mapping of SMAF/MA-7 events to MFi4.0 events is not given in the MA7 manual (no appendix table). Not stated: channel, drum, pitch bend or volume formulas, loop mapping (Loop start/end exists as error check M096, M097, M140), HV and 3D position mapping (3D position, SFX, HV script appear only in message names).
- Section 7 says event-level checks are performed, but the combination of the generated events is not guaranteed; the generated files must be verified. (p24)

### Limits and error messages
Shell/MFi-stage (list view 700 series):
| No | Text | Meaning |
|---|---|---|
| 701 | CnvMA7SMAF.dll load error. | |
| 702 | CnvMA7MFi_N.dll load error. | |
| 703 | Error Convert SMF. | SMAF/MA-7 to SMF (MA-7 intermediate) failed |
| 704 | Error Convert MFi v4.0. | SMF to MFi v4.0 failed |
| 706 | Warning Convert SMF. | warning during SMAF-to-SMF conversion (text says "from MFi v4.0 to SMF", the original wording) |
| 707 | Warning Convert MFi v4.0. | warning SMF to MFi |
| 709 | CnvMA7SMF.dll load error. | |
(No 705, 708 text; 708 is cited as a number for the warnings S003-S010.) (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA7-N_Plugin_UM101.txt p19-20)

CnvMA7SMAF.DLL errors (map to 703): S001 "Duration / Gatetime is out of range." (length exceeds 4 bytes); S002 "Sampling Frequency is not supported." (audio Fs out of range). Warnings (706, 708): S003 mono-mode multiple notes (last wins); S004 note number 115-127 not supported (suppressed); S005 SendLevel during audio note (ignored); S006 effect setting change during audio note; S007 several UserEvents at the same time (last wins); S008 total length over 2000 sec; S009 guideline violation: SFX change interval 20 ms or less for the same SFX block; S010 guideline violation: 3D movement interval 20 ms or less for the same virtual source. (p20)

CnvMA7MFi_N.DLL errors (map to 703, 704), level 1: M091 Q00/Q0F incorrect; M093 WT(ROM) ID over limit (28); M094 WT ID over limit (128); M096 Loop setting invalid; M097 Loop ID invalid; M099 Note not found; M100 no corresponding NoteOff; M101 invalid AudioPlay-Stop pair; M102 START/STOP not specified; M124 Tempo out of range; M130 HV-Script size over limit; M136 FM-Wave data size over limit (1024 samples); M137 FM-BasicWaveID incorrect; M139 Wave format incorrect; M140 LoopStart/End at the same time; M141 MA7-ToneSetting parameter(s) incorrect; M142 ToneSetting not specified. (p21)

CnvMA7MFi_N.DLL warnings (706, 707): level 3: M001 Q00 not specified; M002 Q0F not specified; M003/M004 Q00/Q0F specified more than once; M005/M006 Q00/Q0F incorrect; M007/M008 START/STOP more than once. Level 2: M016 melody note out of range; M017 drum note out of range; M018 Pitch Bend Range out of range; M020 Master Volume out of range; M022 MonoOn incorrect; M023 PolyOn incorrect; M024 LoopPoint incorrect; M025 duration between notes too short in MonoOn/ALCh; M026 3D Position Info ID not used; M027 3D Information ID out of range; M046 HV-ChannelSetting parameter incorrect; M047 HV-Tone parameter(s) incorrect; M048 HV-Script ID out of range; M050 User Event out of range (0-15); M051 Event size invalid; M052 AudioDataID invalid; M053 AudioData parameter(s) incorrect; M058 Audio data not found for specified ID; M059 3D Position Info parameter(s) incorrect; M061 3D Position Angle out of range; M062 Movetime of 3D position event over limit; M063 AudioStop position changed (20 msec); M064 duration between AudioPlay-Stop too short; M066 Velocity out of range; M067 Optional data invalid; M068 information string over limit, adjusted; M069 FM-Wave data supplemented; M070 ControlChange parameter out of range; M071 SfxChange ID out of range (0-31 / 64-95); M072 ToneSetting not specified; M073 unused ToneSetting deleted; M074 unused WT-WaveSetting deleted; M075 unused FM-WaveSetting deleted; M076 unused AudioData deleted; M077 ToneSetting with similar bank setting deleted (first wins); M078 duration between SfxChange-SendLevel too short; M079 Fine/CoarseTune combination over limit deleted; M080 unknown Marker; M081 unknown CuePoint; M082 SendLevel found between AudioPlay-Stop; M083 SendLevel not 0 at SfxChange. (p21-23) The "level" column values 1, 2, 3 are in the manual's table; their meaning (1 = error, 2 = warning, 3 = lower warning) is not defined.

DLL common errors E01-E08: see shell section (E07 "RAM size overflow" uses the same text). (p20)

### Open points
No event correspondence table for MA-7 is given. No mapping rules for pitch bend, volume or drum notes. Master volume setting absent for MA-7 (there is no Master Volume or Velocity tab in the MA7 manual). Output size limits other than strings and audio are not stated. Whether the plugin writes an MFi file with HV or 3D events is not stated (message names exist: M130 HV-Script, M026 3D).

## Release note SCP-MA-N Ver 2.1.0 (2007/10/1)
- Content: adds the SMAF/MA-7 to MA-7 NEC terminal mld plugin (N902, N903, N904). Ver 1.1.0 (2005/6/21): first release, SMAF MA-2/3/5 to mld for each NEC MA-N terminals. (read: SCP-MAX (MMF to MLD)/SCP-MA-N-210-j/Doc/SCP-MA-N_Plugin_RN210.txt p4)
- Terminals that play converted data as-is: MA-2 to N503; MA-3 to N504, N251; MA-3 to N2051 (FOMA) and overseas MA-3 terminals only when the SCP "Velocity conversion" option is used; MA-5 to N900, N506; MA-5 to N505 and N252 (MA-5), where the volume balance may differ from the original; MA-7 to N902, N903, N904. (p4)
- Reason for the differences: the velocity curve and the WT sound-pressure adjustment differ between the MA-3 and MA-5 NEC terminals. (p4)
- Plugin Use default ON for MA-2/3/5/7, so every file is converted by all four plugins and errors appear; Progress dialog shows only the last plugin. (p5)
- Code Type default Shift-JIS; MA-7 fixed. (p6)

## Files shipped under yamaha/SCP-MAX (MMF to MLD)/ (names and sizes; nothing executed)
SCP-MA-N-210-j/Bin: SCP.exe 303104; Plugin_N20.dll 221184; Plugin_N20/S2M_N.dll 131072; Plugin_N20/Plugin_N20.ini 54; Plugin_N30.dll 217088; Plugin_N30/CnvMA3MFi_N30.dll 151552; Plugin_N30/CnvMA3SMAF.DLL 352256; Plugin_N30/Plugin_N30.ini 56; Plugin_N31.dll 339968; Plugin_N31/CnvMA5MFi_N.dll 278528; Plugin_N31/CnvMA5SMAF.DLL 376832; Plugin_N31/Plugin_N31.ini 54; Plugin_SM7_N40.dll 245760; Plugin_SM7_N40/CnvMA7MFi_N.dll 319488; Plugin_SM7_N40/CnvMA7SMAF.DLL 417792; Plugin_SM7_N40/CnvMA7SMF.DLL 278528; Plugin_SM7_N40/Plugin_SM7_N40.ini 88.
SCP-MA-N-210-j/Doc: SCP-MA-N-210-j.txt 2344; SCP-MA-N_Plugin_RN210.pdf 161631; SCP-MA2-N_Plugin_UM1101.pdf 320401; SCP-MA3-N_Plugin_UM1101.pdf 336982; SCP-MA5-N_Plugin_UM1101.pdf 338450; SCP-MA7-N_Plugin_UM101.pdf 371859.
SCP-MA2-P-110-e/Bin: SCP-MAX.exe 286720; Plugin_P20.dll 217088; Plugin_P20/S2M_P.dll 126976; Plugin_P20/Plugin_P20.ini 54. Doc: SCP-MA2-P_e.txt 382; SCP-MA2-P_Plugin_UM110_e.pdf 229164.
SCP-MA3-L-110-e/Bin: SCP-MAX.exe 286720; Plugin_L31.dll 208896; Plugin_L31/CnvMA3MFi_L31.dll 139264; Plugin_L31/CnvMA3SMAF.DLL 352256; Plugin_L31/Plugin_L31.ini 60. Doc: SCP-MA3-L_e.txt 382; SCP-MA3-L_Plugin_UM110_e.pdf 223448.
SCP-MA5-L-100-e/Bin: SCP-MAX.exe 286720; Plugin_L531.dll 315392; Plugin_L531/CnvMA3SMAF.DLL 356352; Plugin_L531/CnvMA5MFi_L.dll 274432; Plugin_L531/CnvMA5SMAF.DLL 380928; Plugin_L531/Plugin_L531.ini 55. Doc: SCP-MA5-L_e.txt 382; SCP-MA5-L_Plugin_UM100_e.pdf 362354.
SCP-MA5-S-110-e/Bin: SCP-MAX.exe 286720; Plugin_S31.dll 299008; Plugin_S31/CnvMA3SMAF.DLL 352256; Plugin_S31/CnvMA5MFi_SS.dll 270336; Plugin_S31/CnvMA5SMAF.DLL 376832; Plugin_S31/Plugin_S31.ini 54. Doc: SCP-MA5-S_e.txt 382; SCP-MA5-S_Plugin_UM110_e.pdf 236704.
(measured: file listing of the directory; sizes in bytes.) The shipped file names differ from the names in the manuals in two cases: manual lists CnvMA3MFi_N.dll for the N31 plugin but the file is CnvMA5MFi_N.dll; manual lists CnvMA3MFi_SS.dll for S31 but the file is CnvMA5MFi_SS.dll. Plugin_N20.dll etc. exist in the Bin folder next to SCP.exe, while the manuals draw the plugin folder as a sub-folder of the plugin DLL name.

## Open points common to the family
- The manuals describe mapping only as event names (a table), with no numeric formulas for velocity, volume, pitch bend, tempo scaling or timebase. The only numeric conversion option is the MA-3-N velocity curve switch "20log to 40log" and the MA-5-N Master Volume slider.
- Meaning of the letters P and S is not stated; L is inferred from "LG extension messages".
- Protection Availability polarity is contradictory between the Japanese N manuals ("ON = redistribution not possible") and the English L/P/S manuals ("ON = redistribution possible"). Not resolved; test with real data needed (not measured).
- Command-line use, loop handling, drum channel mapping, handling of SMAF text tags beyond ST, CR, GR, MI, and mapping of graphics, HV and stream wave beyond the event names above are not stated. Only the MA-7 manual says display-system information (graphics etc.) is ignored; N-manuals for MA-2/3/5 state the same in section 1.2.
- The L manual's note on 5.1.2 for MA-3 errors lists only 201 and 203 for L and S in the MA-3 section.

---

## Voice library documents (VLF, VLP, VLW, VLA, VLD, VLH, SVL, PLF)

Each library section below follows the same sub-headings. The libraries are voice data for the authoring tools and decorators; the documents are the only description of them in the text folder.

Scope: VLF-MA2, VLF-MA3, VLP-MA3, VLP-MA5, VLW-MA3, VLA-MA5, VLD-MA2, VLD-MA3, VLH-MA5(J), SVL-MA2, PLF-L1, and SMAF Maker 1.20 (no manual in the text folder). The documents are voice maps with no sample data; the actual voice files (.vma, .vm3, .vm5, .spf, .sm3, .hv5) are not in the text folder and were not examined here. Voice lists in this fragment are summarised; flattened per-page name dumps (column assignment lost in the PDF-to-text conversion, so only page and number are reliable) are in D:/GitHub/edifon-ref/scratch/inventory-other-tools/voicelists/ (vlf-ma2_names_flattened.csv, vlf-ma3_names_flattened.csv, vla-ma5_names_flattened.csv, vlp-ma3_names_flattened.csv, vlw-ma3_voice_sizes.csv, svl-ma2_voices.csv).

Common conventions stated across the documents:
- "Pch Origin = 0" or "= 1" states whether the program numbers in the map start at 0 or 1; it differs per document (listed per library).
- Bank MSB numbers: MA-2 normal bank = 122 (#122), MA-2 drum bank / ADPCM bank = 123; MA-3 and MA-5 normal bank = 124, drum bank = 125. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 5) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 5) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- Voice-list files are "Bank unit" data (import into a chosen bank in the authoring tool's Voice List / Voice Map window) or "All" data (whole voice file, opened with the File menu command). A file imported into the wrong bank type is refused ("When Bank differs, it cannot be imported"). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- "FM16 mode": 4-operator FM voice files can only be used in the MA-3 authoring tool's FM16 mode. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)
- Voice-name suffix "P" in PCM libraries marks a PCM-wave voice (RAM wave); in the drum maps a mark "@" means the drum voice reacts to Key Off. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 6)

---

## VLF-MA2 (FM Voice Library for MA-2), version 1.2.0, 2003/12/22

### Purpose
Extends the voice data of the MA-2 authoring tool. Loaded in the VoiceList window of VED-MA2 (or Voice Library) of the MA-2 authoring tool to get voices different from the default voices. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)

### Inputs and outputs
- Files are *.vma voice list files, all "Bank unit" data. They can be loaded into any bank the user chooses and combined with own voices. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)
- All voices are 2-operator FM voices (chosen because 2-op voices allow more simultaneous notes than 4-op voices). (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)
- Three bank sets, same voice name = same content regardless of arrangement: GM Bank Set (arranged along the GM list), Category Bank Set (arranged by instrument category), Ethnic Bank Set (ethnic instruments not in GM). (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)
- Use advice: GM arrangement when a familiar GM layout is wanted; Category arrangement to audition many voices of each series. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)
- File tree (Timbre folder): (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 13)

| Set | Files |
|---|---|
| GMBankSet | NormalBank-1.vma ... NormalBank-5.vma, DrumsBank.vma |
| CategoryBankSet | 01_Pno-Bell-OrgBank.vma, 02_Gtr-BassBank.vma, 03_Str-EnsembleBank.vma, 04_Brs-Rd-PipeBank.vma, 05_Lead-Pad_FXBank.vma, 06_Eth-Perc-SEBank.vma, 07_DrumsBank.vma |
| EthnicBankSet (spelled "EhenicBankSet" in the tree) | ChineseNormalBank.vma |

07_DrumsBank.vma (Category) and DrumsBank.vma (GM) have the same contents. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 13)

### Functions and settings (voice map)
- Normal banks use MSB 122, program 1 to 128 (program 1-based in the printed map); drum bank MSB 123, note numbers 13 to 127 listed (voices occupy notes 15-88). (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 5) (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 9)
- GM Bank Set: NormalBank-1 holds one voice per GM program (e.g. 1 GrandPiano-2, 2 BrightPiano-2, 3 E.GrandPno-2, 17 DrawOrgan-2 ... 128 Gunshot-2); NormalBank-2 to -5 hold variations for the same program number (e.g. program 1: OldPiano, MelloPiano; program 5: E.Piano1-3 .. E.Piano1-6; program 82: Saw.Lead-3, DoubleLead, TinyLead, Mondo; program 121: Seq-1 .. Seq-4; program 128: Gong, Springer, Wizard). (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 5) (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 6)
- Category Bank Set: six normal banks, each MSB 122, named Pno-Bell-Org, Gtr-Bass, Str-Ensemble, Brs-Rd-Pipe, Lead-Pad-FX, Eth-Perc-SE (program 1 to 128 each), plus the drums bank. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 7)
- Drum bank (MSB 123): GM-like key map with distinctive entries: note 15 Hi-Q, 16 WhipSlap, 23 SeqClick L, 24 SeqClick H-2, 25 BrushTapSoft-2, 26 BrushSwirl L-2, 27 BrushSlap-2, 28 BrushSwirl H-2, 29 Snare Roll-2, 30 Castanet-2, 31 Snare L-2, 32 Pla-Stick, 33 BassDrum L-2, 35 AnalogBassDrum, 36 BassDrum H-2, 38 AnalogSnare ... 84 BellTree-2, 85 Ring, 86 ChineseCymbal-3, 87 ChineseCymbal-4, 88 RideCymbal-5; notes 89-127 empty. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 9) (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 10)
- Ethnic bank (MSB 122): "ChineseNormalBank", programs 1-15: Erhu, Pipa, Yangqin, Zheng, Dizi, each in Soft / Normal / Hard (1-3 Erhu, 4-6 Pipa, 7-9 Yangqin, 10-12 Zheng, 13-15 Dizi); programs 16-128 empty. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 11)
- Voice count (measured: count of numbered name tokens in the flattened text, approximate): about 256 entries across GM and Category sets (voices appear in both arrangements). (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 5)

### Exact rules the manual states
- Drum voices in the same-named files of GM and Category sets are identical. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 13)
- Several voice names carry "-2", "-3" suffixes (variants of the default voice of the same name); the manual does not explain the suffix. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 5)

### Command line
None (data library).

### Limits and error messages
None stated. Loading procedure refers to the authoring tool's User's Manual. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4)

### Differences between variants/versions
Only one history entry: 1.2.0 "Newly release". (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 3)

### Open points
No parameter values (operator settings), no licence text, no voice count figure, no explanation of the "-N" suffix.

---

## VLF-MA3 (FM Voice Library for MA-3), version 1.0.0, 2003/1/28

### Purpose
Extends the voice data of the MA-3 authoring tool with 4-operator FM voices; usable in FM16 mode. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)

### Inputs and outputs
- *.vm3 voice list files in two data types: "All" (GMSetAll.vm3, CategorySetAll.vm3) and "Bank" (the rest). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)
- All data type: File menu, "Open MA3 Voice File" (dialog "MA3 voice file / open"), select file, Open. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 4)
- Bank data type: right-click the "BankMSB" column of the Voice List, popup entry "Import from Bank Voice", same open dialog; DrumsBank.vm3 and 07_DrumsBank.vm3 must go to the Drum Bank (MSB 125); a bank mismatch cannot be imported. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 4)
- Both arrangements (GM and Category) exist as FullSet (All) and BankSet (Bank). Same name = same content. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 11)
- File tree: (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 11)

| Folder | Files |
|---|---|
| Timbre/GMBankSet/FullSet | GMSetAll.vm3 |
| Timbre/GMBankSet/BankSet | VoiceBank-1.vm3 ... VoiceBank-7.vm3, DrumsBank.vm3 |
| Timbre/CategoryBankSet/FullSet | CategorySetAll.vm3 |
| Timbre/CategoryBankSet/BankSet | 01_Pno-CP-OrgBank.vm3, 02_Gtr-BassBank.vm3, 03_Str-EnsembleBank.vm3, 04_Brs-Rd-PipeBank.vm3, 05_Lead-Pad_FXBank.vm3, 06_Eth-Perc-SEBank.vm3, 07_DrumsBank.vm3 |

### Functions and settings (voice map)
- Pch Origin = 1. Normal banks MSB 124 (GM set: VoiceBank-1 to -7; Category set: Pno-CP-Org, Gtr-Bass, Str-Ensemble, Brs-Rd-Pipe, Lead-Pad-FX, Eth-Perc-SE), drum bank MSB 125. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 5) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 7)
- GM set, bank VoiceBank-1 holds one voice per GM program (1 GrandPno 2, 2 BrightPno 2, 3 E.GrandP 2 ... 128 Gunshot 2); VoiceBank-2 to -7 hold variants (program 10 has 7: Glocken 2, BellPiano 1-3, MelodicBell, StringBell 1-2; program 11 has MusicBox 2-5 and TinyMusicBox 1-3; program 99: Crystal 2, CrystalBell 1-3, GlassBell). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 5) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 6)
- Pitch-scaled voices (footnotes): *1 voice 117 GranCassa: 50 cent per semitone, #69 = A2; *2 voices 123 Seashore Short and 128 Gunshot 2: 20 cent per semitone; *3 voice 127 Applause 2: 5 cent per semitone. A voice marked "*" is treated as a drum voice by the key-control judging. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 6)
- Drum bank (MSB 125, notes 1-128 listed): voices mostly in notes 16-87, e.g. 16 WhipSlap, 23 Seq Click L, 24 Seq Click H2, 26 Brush Swirl 2 (@), 28 BrushTapSwirl 2 (@), 29 Snare Roll 2 (@), 33 Kick Analog, 35 Kick Analog S, 41/43/45/47/48/50 TomAnalog 6..1, 52 Reverse Cymbal (@), 62-64 CongaAnalog H/M/L, 71/72 Samba Whistle H2/L2 (@), 74 Guiro Long 2 (@), 87 Chinese Cymbal 2. "@" = reacts to Key Off. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 5) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 9) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 10)
- Voice count (measured: numbered name tokens in the flattened text, approximate): about 223 name entries. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 5)

### Exact rules the manual states
- 4-operator FM only; use FM16 mode. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)
- Voices of the same name have the same content regardless of arrangement and data type. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)
- The file-organisation page says "In any vma file" and "DeumsBank.vm3" (typos in the source); the extension used throughout is .vm3. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 11)

### Command line
None.

### Limits and error messages
"When Bank is different, it cannot be imported." (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 4)

### Differences between variants/versions
VLF-MA2: 2-op, .vma, MSB 122/123, Pch origin 1 (map prints 1-128). VLF-MA3: 4-op, .vm3, MSB 124/125, adds "All" data type. (read: SMAF Voice Libraries/VLF-MA2-120-e [FM voice library]/Document/VLF-MA2_v120_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLF-MA3/Document/VLF-MA3_e.txt, page 3)

### Open points
No operator parameters, no voice count, no licence text.

---

## VLP-MA3 (PCM Voice Library for MA-3), version 1.1.2, 2003/7/14

### Purpose
Extends the MA-3 authoring tool with PCM voices ("real sound peculiar to PCM"), imported into the Voice List Window. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 3)

### Inputs and outputs
- *.vm3 files, all Bank-unit data; they cannot be opened with File > "Open MA3 Voice File". (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- Three library kinds: Normal Voice Library (emphasis on real sound, large data), Drum Voice Library (default voices of 4op/2op plus PCM voices), GM Set Library (whole GM set using small waveforms, small data). Suggested use: Normal for melody lines and conspicuous/impact parts; GM Set for backing, wide range, music that needs many PCM voices. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 3)
- Import targets: Normal Voice Library files into Normal Bank (#124), Drum Voice Library files into Drum Bank (#125); GM Set files 01_* to 06_* into #124, 07_* and 08_* into #125. Bank mismatch cannot be imported. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- File tree: (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 18)

| Folder | Files |
|---|---|
| NormalVoiceLibrary | StringEnsemble.vm3, PizzicatoStrings.vm3, Violin.vm3, Timpani.vm3, OrchstraHit1.vm3, OrchstraHit2.vm3, 4op_NormalBank2.vm3, 2op_NormalBank2.vm3 |
| DrumVoiceLibrary/4op_DrumsKit | 4op_Standard2Kit, 4op_LatinKit, 4op_PowerKit, 4op_AnalogKit, 4op_HipHopKit, 4op_SymphonicKit (.vm3) |
| DrumVoiceLibrary/2op_DrumsKit | same six kits with prefix 2op_ |
| GMSetLibrary | 01_Pno-CP-OrgBank, 02_Gtr-BassBank, 03_Str-Ens-BrsBank, 04_Rd-PipeBank, 05_Lead-Pad-FXBank, 06_Eth-Perc-SEBank, 07_4op_DrumsBank2, 08_2op_DrumsBank2 (.vm3) |

### Functions and settings (voice maps)
- Normal Voice Library (Pch Origin = 0): voice names carry the recommended note range in parentheses; "highest Note#" is the note above which pitch no longer rises. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 5)

| File | Voices (program: name(range), highest note) |
|---|---|
| StringEnsemble | 0 Str_Lo(43-56) 66; 1 Str_Lo2(36-56) 77; 2 Str_MLo(55-76) 92; 3 Str_MLo2(48-72) 87; 4 Str_MHi(70-84) 98; 5 Str_Hi(79-92) 101 |
| PizzicatoStrings | 0 Pizz_Lo(48-64) 78; 1 Pizz_Mid(60-77) 80; 2 Pizz_Hi(72-88) 92 |
| Violin | 0 Vln_Lo(36-62) 85; 1 Vln_MLo(58-74) 85; 2 Vln_MHi(70-86) 91; 3 Vln_Hi(80-96) 98 |
| Timpani | 0 Timp_P(41-55) 60 (recommend) |
| OrchestraHit1 | 0 OrHit_Nor(55-72) 85; 1 OrHit_LFi(55-72) 85; 2 BrHit_Stb(55-72) 85; 3 BrHit_LFi(53-65) 85 |
| OrchestraHit2 | 0 VoxHit_1(55-72) 90; 1 VoxHit_2(48-65) 85; 2 DisGt_Hit(57-69) 85 |
| 4op/2op_NormalBank2 (New GM128 Bank) | program 117 MelodTom_P(48-72) 107; 118 Syn.Drum_P(48-84) 90; the other voices are the same as in the 4op default bank |

- Drum kits (note map 13 to 91; voices 15 to 84): Standard Kit (default voices), Standard 2 Kit, Latin Kit, Power Kit, Analog Kit, HipHop Kit, Symphonic Kit. Differences from the standard kit: Standard 2 uses P (PCM) versions of Open Rim Shot, Hand Clap, Tambourine, Shaker; note 15 Hi Q (Standard2, Latin) and note 19 Finger Snap; Latin has Bongo/Conga/Timbale/Guiro/Cowbell P variants; Power: Open Rim 2, Power BD (36), Piccolo SD (38), Power SD (40), Power HH (42); Analog: Analog SD1 (31), Analog BD1 (35), Analog BD2 (36), Analog SD2 (38), Analog SD3 (40), Analog HH-Cls (42), Analog HH-Op (46), Analog Cowbell (56), Scratch H/L (78/79); HipHop: HipHop BD1/BD2 (35/36), HipHop SD1/SD2 (38/40), Open Rim 2 (34); Symphonic: Sym BD Long/Short (35/36), Hand Cymbal (49), Hnd Cmbl Shrt (51). The 4op and 2op kit files have the same contents except the number of operators of the default (FM) voices. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 6)
- GM Set Library (Pch Origin = 0, MSB 124 programs 0-35 in 01, 0-21 in 02, 0-31 in 03, 0-15 in 04, 0-23 in 05, 0-10 and 115-127 in 06): 01 Pno-CP-Org: G.Pno_Lo(43-56) ... TangoAcd(64-84); 02 Gtr-Bass: NylnGt_L ... SynBa2(28-50); 03 Str-Ens-Brs: Vln_M ... SynBrs2(55-72); 04 Rd-Pipe: S.Sax ... Ocarina(65-84); 05 Lead-Pad-FX: SquareLd ... SciFi(60-84); 06 Eth-Perc-SE: Sitar, Banjo, Shamisen, Koto, Kalimba, Bagpipe, Fiddle, Shanai, TnkBel, Agogo, SteelDr (0-10) and 115 WoodB, 116 Taiko, 117 MelodTom, 118 SynDr, 119 ReverseCym, 120 FretNz, 121 BrthNz, 122 Seashore, 123 Tweet, 124 TelRing, 125 Helicptr, 126 Applause, 127 Gunshot (range written "-60-"). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 7) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 9) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 12)
- Pitch-scaled SE voices: *1 115 WoodB: 50 cent/halftone, #69 = F#4; *2 116 Taiko: 50 cent/halftone, #69 = A2; *3 117 MelodTom: 50 cent/halftone, #69 = C#4; *4 118 SynDr, 119 ReverseCym: 50 cent/halftone; *5 122 Seashore, 127 Gunshot: 20 cent/halftone; *6 123 Tweet, 126 Applause: 5 cent/halftone; *7 124 TelRing, 125 Helicptr: 10 cent/halftone. A voice with "*" is treated as a drum voice by the key concept. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 12)
- GM Set drum banks 07/08 (MSB 125): notes 24-84 with P-suffixed PCM voices (e.g. ClosedRimShot P, Hand Clap P, Tambourine P, Cowball P, VibraSlap P, Bongo/Conga/Timbale/Agogo/Cabasa/Maracas/SambaWhistle/Guiro/Claves/Wood Block/Cuica/Triangle P) and default voices elsewhere; 4op and 2op banks identical except operator count. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 13) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 14)
- Voice data size tables (unit Byte; "difference with FM4op", i.e. the change in song data size when the PCM voice replaces the FM 4-op voice): Normal: Str_Lo 2816, Str_Lo2 2583, Str_MLo 3206, Str_MLo2 3740, Str_MHi 3701, Str_Hi 4349, Pizz_Lo 1453, Pizz_Mid 1965, Pizz_Hi 2544, Vln_Lo 207 ... Syn.Drum_P 3758. Drum voices e.g. Hi Q 263, Finger Snap 215, Power BD 941, Hand Cymbal 2853. GM Set per-voice sizes from 28 (Ocarina) up to 1831 (Helicptr), e.g. Sitar 1674, Taiko 1605. Two-tone combined entries given for Guiro S&L P 1364, 2HandCymbals 2836, Scratch H&L 983, Sym BD L&S 2447, Conga H&L P 940, Timbale H&L P 1479, Bongo H&L P 375. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 15) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 16) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 17)

### Exact rules the manual states
- "You can not open more than 128 of PCM voices (waveform data)" when importing into the Voice List window; therefore the whole GM Set Library cannot be read at once. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- Files named 4op_*.vm3 can be used only in FM16 mode. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)
- Numbers in the range brackets are a recommended sound range, not a limit; above the highest Note# the pitch does not rise any more. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 5)
- Two-tone drum voices (e.g. Bongo H&L) exist because two drum voices can share one waveform ("Use of 2 tones Drum Voice"). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 15)

### Command line
None.

### Limits and error messages
128 PCM voices max in the Voice List window; bank mismatch refused. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 4)

### Differences between variants/versions
History: 1.0.2 (2002/9/13) first release; 1.1.0 (2003/1/24) GM Set Library added (8 files), Str_Lo2 and Str_MLo2 added, RR/TL value changes, FingerSnap waveform replaced; 1.1.1 (2003/7/8) updated default voices of 4op/2op NormalBank2 and DrumsKit, EG added to one-shot voices, EG during Hold corrected, loop/end points, TL, EAM/DAM/LFO changes (voices listed in the history), the "Procedure of Import" article deleted; 1.1.2 (2003/7/14) Loop/End point changed where LoopPoint = EndPoint. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLP-MA3/Document/VLP-MA3_v112_e.txt, page 2)

### Open points
Sample rates, bit depths, sample counts and loop settings are not stated. Total voice number not stated (names are listed). No licence text.

---

## VLP-MA5 (PCM Voice Library for MA-5), version 1.0.1, 2003/7/16

### Purpose
Extends the MA-5 authoring tool with PCM drum kits via the VoiceList window. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 3)

### Inputs and outputs
- *.vm5 voice list files, "All" type (4op_AllBank.vm5, 2op_AllBank.vm5, folder All) and Bank-unit type (folders 4op_DrumsKit and 2op_DrumsKit). Bank files can be imported to any bank in the VoiceList window. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 3)
- Files: 4op_/2op_ Standard2Kit, PowerKit, ElectricKit, AnalogKit, JazzKit, BrushKit, OrchestraKit (.vm5); Sample folder: Standard2Kit.mld, PowerKit.mld, ElectricKit.mld, AnalogKit.mld, JazzKit.mld, BrushKit.mld, OrchestraKit.mld (demo songs in .mld format). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 6)
- 4op and 2op kit files are identical except the operator count of the default voices. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 4)

### Functions and settings (drum map, notes 13-91, voices 24-84)
| Note | Standard 2 Kit | Power Kit | Electric Kit | Analog Kit | Jazz Kit | Brush Kit | Orchestra Kit |
|---|---|---|---|---|---|---|---|
| 19 | Finger Snap | - | - | - | - | - | - |
| 29 | Snare Roll P | Snare Roll | Snare Roll | Snare Roll | Snare Roll P | Snare Roll | Snare Roll |
| 35 | Bass Drum M | BD Power M | BD Elect M | BD Analog M | BD Jazz M | BD Jazz M 2 | BD Orch M |
| 36 | Bass Drum H | BD Power H | BD Elect H | BD Analog H | BD Jazz H | BD Jazz H 2 | BD Orch H |
| 38 | Snare M | SD Power M | SD Elect M | SD Analog M | SD Jazz M | Brush Slap P 3 | SD Orch M |
| 40 | Snare H | SD Power H | SD Elect H | SD Analog H | SD Jazz H | Brush Tap P 2 | SD Orch H |
| 41,43,45,47,48,50 | Toms (default) | Tom Power 1-6 | Tom Elect 1-6 | Tom Analog 1-6 | Tom Jazz 1-6 | Tom Brush 1-6 | default toms |
| 42/44/46 | Hi-Hat P variants | default | default | HH Closed/Pedal/Open Analog | HH ... Light | HH ... Brush | default |
| 49,51,57 | default cymbals | default | default | Crash Analog (49) | default | CrashCym 1 Brush, Ride Cym 1 Brush | Hand Cymbal H, HandCym H Short, Hand Cymbal L |
| 62-64 | default | default | default | Conga Analog H/M/L | default | default | default |
Remaining notes (24-28, 30-34, 37, 39, 52-61, 65-84) are the default voices, some P versions (Open RimShot P, Closed RimShot P, Claves P, Cowbell Analog, Jingle Bells P, Brush Tap P etc.). Notes 13-18, 20-23, 85-91 have no voice. "@" voices (26 Brush Swirl, 28 Brush Tap Swirl, 71/72 Samba Whistle, ...) react to Key Off. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 4)

- Markers: "Default voice", "ROM wave use", "Registration of RAM wave is required" (colour-coded in the original; the colours were lost in the text, so which voice is which cannot be read here). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 4)
- RAM sizes of PCM extension voices (unit Byte, same for 4op and 2op kits): Finger Snap 276, Snare Roll P 2048, Castanet P 376, SideStick Analog 76, Brush/hi-hat P voices 14 each (CrashCym 1 Brush, Ride Cym 1 Brush, ChineseCym Brush, Splash Cym Brush, HH Closed/Pedal/Open Light), Open RimShot P 1518, Closed RimShot P 296, Claves P 122, Analog Cowbell 1328, Crash Analog 518, Jingle Bell P 1934; other values (3080, 794, 1162, 1728, 1020, 686, 1670, 2274, 1758, 1172, 520, 1582, 1998, 1990, 1174, 1422, 1820, 1338, 1432, 1438, 3584) appear in the table but their assignment to voices is lost in the text conversion. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 5)

### Exact rules the manual states
- "Total Size" table "expresses RAM size of PCM extension voice" in bytes. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 5)
- Voices with LoopPoint = EndPoint were corrected in 1.0.1. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 2)

### Command line
None.

### Limits and error messages
None stated in this document.

### Differences between variants/versions
1.0.0 (2003/6/11) new; 1.0.1 (2003/7/16) LoopPoint/EndPoint of voices with LoopPoint = EndPoint changed; sample folder renamed. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLP-MA5/Document/VLP-MA5_v101_e.txt, page 2) Compared with VLP-MA3: .vm5, MA-5, kits Electric/Jazz/Brush/Orchestra instead of Latin/HipHop/Symphonic.

### Open points
Sampling rate, bit depth, import bank numbers (no MSB given in this document), colour legend not recoverable from the text.

---

## VLW-MA3 (World Voice Library for MA-3), version 1.1.0, 2004/8/19

### Purpose
Ethnic instruments not in GM, classified by country/area/music tone; imported into the Voice List Window of the MA-3 authoring tool. Contains both FM and PCM voices. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 4)

### Inputs and outputs
- *.vm3 Bank-unit files; not for File > "Open MA3 Voice File". Normal-bank files (**NormalBank.vm3) go to Normal Bank (#124), drum-bank files (**DrumBank.vm3) to Drum Bank (#125). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 5)
- Files: ChineseSet: ChineseNormalBank-1.vm3, ChineseNormalBank-2.vm3, ChineseDrumBank.vm3; JapaneseSet: JapaneseDrumBank.vm3; IndiaSet: IndiaNormalBank.vm3, IndiaDrumBank.vm3. Sample/SMF folder: .mid files (ChineseDrum1-10, Dizi, Erhu, JapaneseDrum1-4, PercussiveBell, Pipa, Souna, Yangqin, Zheng) and, in SM3 subfolder, same-named Stream PCM files .sm3 (ChineseDrum1-10, Dizi, Erhu, JapaneseDrum1-4, PercussiveBell, Pipa, Souna, Yangqin, Zheng). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 11)
- Sample use: SMF samples (about 1 to 4 bars) show how ethnic-instrument expression is directed; read voices first: ChineseNormalBank-1.vm3 to MSB 124 / LSB 2, ChineseNormalBank-2.vm3 to MSB 124 / LSB 3, ChineseDrumBank.vm3 to MSB 125 / Pch 3, JapaneseDrumBank.vm3 to MSB 125 / Pch 4 (Pch origin 1); the .sm3 Stream PCM files must be read with [Stream PCM Assign Map]. Note: the doc says voice-name reading files are included too. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 10)

### Functions and settings (voice map; Pch origin 1)
- Chinese Bank 1 (MSB 124): Erhu 1-19 (with L/M/H note-range variants, ranges in parentheses, e.g. Erhu 5 M(48-72), Erhu 5 H(60-84)), Zheng 1-6, Dizi 1-5, Jinghu 1-3, Banhu 1-2, Titzu 1, Xiao 1-2. Chinese Bank 2: Yangqin 1-11 and Yangqin Trill 1, Pipa 1-6, Chungruan 1, Suona 1-3, Sheng 1-3, PercussiveBell. India Bank: Sitar 1-5, Sarangi 1-2, Santur 1-4, Morsing 1-3, Bansri 1-4 + Bansri Trill 1, Veena 1-3, Pungi 1-4, Shanai 1-2, Tambura 1-6, Sur Bahar 1, Sarod 1. Marker "*": the voice is one octave up. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 6)
- Drum voices (MSB 125, note numbers): Chinese: Bangu, Dagu, Dagu Flam, Paigu Hi/Lo, ClickRim 1-2, Zhongcha 1-3 (Mute/Open), OrientTambourine, Zhongluo, Xiaoluo, Xiaocha 1-5, Giant/Medium Gong, BassDrum&Cymbal, Bangzi, Muyu Hi/MHi/Mid/MLo/Lo, ChineseWoodBlock, Paiban, Ling 1-2. Japanese: Dora 1-2, Dora Thin, Tsuzumi Pon/Pu/Chon/Tsu, Shimetaiko Ten, OrientalDrumMute, Oriental Rim, OrientalMetalRim, Hyoushigi. India: Tabla 1-23, Dholak Ga/Ta/Mu, Mridang 1-5, Madal Da/Din/Ta, Udaku 1-5, Gatham Tap/Hole 1/Hole 2. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 7)
- RAM size table: each voice has Type (F4 = FM 4-op, F2 = FM 2-op, P = PCM) and Total Size in bytes; F4 voices are 30 bytes each. (measured: of 225 listed voices, 50 are F4 and 175 are P, none F2; full list in vlw-ma3_voice_sizes.csv). Examples: Erhu 19 M 4236, Yangqin10M 3788, Sitar 1 H 4668, Tabla 7 136, Muyu Hi 74. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 8) (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 9)

### Exact rules the manual states
- Only ChineseDrumBank.vm3 and JapaneseDrumBank.vm3 are not FM16-only (the sentence says files "except" these can be used only in FM16 mode because FM 4-op voices are recorded). (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 5)
- No more than 128 PCM voices (waveform data) in the Voice List window. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 5)

### Command line
None.

### Limits and error messages
Bank mismatch cannot be imported; 128 PCM voices limit. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 5)

### Differences between variants/versions
1.0.0 (2003/12/9) first; 1.1.0 (2004/8/19) FM16 sentence corrected, voice arrangement changed, new voices added, sizes added, ChineseNormalBank-1/-2 added, file list updated. (read: SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/VoiceLibrary/VLW-MA3/Document/VLW-MA3_v110_e.txt, page 3)

### Open points
Sampling parameters of PCM voices not stated; the Japanese set has only a drum bank; how the .sm3 sample relates to the voices beyond the stated load order is not stated.

---

## VLA-MA5 (AL Voice Library for MA-5), version 1.2.0, 2003/12/25

### Purpose
Voices using the MA-5 "AL" (analog-style filter) section: FM or PCM or noise source plus filter, EG and LFO; imported to Normal Bank (#124) of the MA-5 authoring tool. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 27) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 29)

### Inputs and outputs
- *.vm5 Bank files; "Please importing all data in to Normal Bank (#124)". Names ending _4op are usable only in FM16 mode. 05_Noise, 06_RomDrums, 11_PCM, 14_Bass3 and 15_Bass3LFO are identical in the 4op_Bank and 2op_Bank folders. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 29)
- Files 4op_Bank: 01_Lead_4op, 02_Bass_4op, 03_Synth-SEQ_4op, 04_FX_4op, 05_Noise, 06_RomDrums, 07_GM_4op, 08_Lead2-Bass2_4op, 09_Synth2-SEQ2_4op, 10_FX2_4op, 11_PCM, 12_Lead3_4op, 13_Lead3LFO_4op, 14_Bass3, 15_Bass3LFO (.vm5). 2op_Bank: 01_Lead_2op, 02_Bass_2op, 03_Synth-SEQ_2op, 04_FX_2op, 05_Noise, 06_RomDrums, 11_PCM, 12_Lead3_2op, 13_Lead3LFO_2op, 14_Bass3, 15_Bass3LFO. Sample folder: 20 MP3 demo files (01_Lead_2op.mp3 ... 11_PCM.mp3). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 29)
- Voice names: the actual data voice name has the prefix "A:" in the instrument. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 3)

### Functions and settings (categories and voice counts; Pch origin 0, MSB 124)
| File group | Content |
|---|---|
| Lead (2op 10, 4op 15): | SmartLead, PulseLead, FeedBacker, NoisyLeady, S&H_Lead, HystericLead, S&H_Seq., OrganLead, DriveBrass 1, FluteHorn; 4op: LiteLead 1-3, CrossOver, SquareLead, FunkyLead, ClickLead 1-2, 5thLead, SynBrass 1-3, SynBone, OctSynBrass, DriveBrass 2 |
| Bass (2op 11, 4op 8) | BiyonBass 1-2, SynBass 1-2, CycleBass, FatBass, MogBass, ReverseBass, SweepBass 1, CreamBass, Noise-ism; 4op: FlatBass, PhaseBass, TechnoBass 1-2, SweepBass 2, DigiBass, Tuba, 2003Bass |
| Synth-SEQ | Synth 2op (7), Synth 4op (5), SEQ 2op (5), SEQ 4op (5) |
| FX | 2op (6): OoOuOu, Eternal, Sample&Hold, KaGeRoH, WindyNight, MetalZone; 4op (9): ChinaTown, 5thSweep, EthnicPercus. 1-2, SpaceSignal, ElectroDamage, Horror 1-2, SpaceDust |
| Noise (18) | ShortNoise ... NoiseCycle 1-3 (noise used as source; no waveform data consumption) |
| RomDrums (15) | DeepKick ... SwingCymbal (use ADPCM in ROM [RM0] to [RM4]; no waveform consumption; can be played pitched) |
| GM (07_GM_4op, 128 programs 0-127) | GM arrangement with AL function; voices without useful AL effect keep the default 4op voice or get another voice; bank organisation compared to XG; AL is monophonic, so pad voices may be better used for other purposes; from program 100 on, SE voices are different from GM |
| Lead2 (4op, 16) | Lead 1-8, TechnoLd, AttackLd, OctBrassLd, DirtyBrassLd, KobushiLd, WahLead (OctSawLd described in text, listed in sample) |
| Bass2 (4op) | AnalogBass1-3, DX Bass, LFO Bass |
| Synth2-SEQ2 (4op) | Lockit, BehindSeq., PopUp, HowaHowa, EsEthno, Dimple&Wild, Elephantasy, C_what 1st?/3rd?/5th?/7th?, SEQ: Chu Seq., Mew Seq., TEK Seq., FlogSynth, VideoGame, HitHipPop, HENSHIN, Magma, WaChaKoKo, Perc: SkinPerc, Scratch L, CrossDecay, SpaceShot, Emergency, SFX_Sweep |
| FX2 (4op) | SFX_Space1-5, MarsAttack, CosmoBubble, FutureEngine, ElectricSkunk, Dinosaur, SeaDragon, Virus, GhostOpera, UFO; FX Noise: IrregularAttck, SenkoHanabi |
| PCM (11_PCM) | PCM_MuteGuitar, PCM_Strings, PCM_SynVoice, PCM_Hits, PCM_Trumpet, PCM_Flute, PCM_PanFlute, PCM_HaloPad, SFX_Vibes, Di-Ya, DanceChord, Tech Loop, EL.Pop Loop, FunkE.Gt Loop (PCM source plus filter) |
| Lead3 / Lead3LFO (12, 13) | 2op: PulseLead2, SAW Trump, OctaPulse, MoreANLG, FeedBacks, Clicky, MoreFatLead, 5thLead2; 4op: SyncXLead. Each base voice has 8 variants |
| Bass3 / Bass3LFO (14, 15) | SynBass3, DigiBass2, SquareBass, MogBass2, ModularBass, RoundBass, SubBass, AttackBass; each with 8 variants |
(read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 3) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 5) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 7) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 13) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 19)

- Variant suffixes for Lead3/Bass3 voices: A = attack is slow; Q = resonance is strong; R = release is long; L = LFO is set up (Lead3LFO and Bass3LFO files only). Each voice has 8 variants: base, A, Q, AQ, R, AR, QR, AQR (and the same with L). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 25) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 26)
- Voice map placement for Lead3/Bass3: program 1-8 base voice #1 and variants, 9-16 next voice, etc. (8 programs per base voice, up to program 64 for 2op; SyncXLead variants at 66-73). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 7) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 8)
- A 4op default-voice marker (green in the original) and which GM voices use AL cannot be read in the text. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 5)
- Specific voice notes: TechnoLd has OP4 fixed so that Note#=60 (C3) always sounds; C_what voices use FIX frequency on four operators (chord-like); many voices rely on LFO that is not reset per key-on (CycleBass, FatBass, CycleSeq., CycleOHH). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 20) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 22)
- Voice count (measured: numbered name tokens in text, approximate, incl. variants): about 249 name entries in the text dump; the variant tables for Lead3/Bass3 and LFO variants make the true total larger. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 7)

### Exact rules the manual states (sound design section, page 27)
- Addition method (FM overtones, available in MA-3), subtraction method (filter on a harmonic-rich source) and both combined. For the subtraction method choose a parallel algorithm; 2 operators act as 2 VCO, 4 operators as 4 VCO; more than 30 waveform kinds. Do not mix 4 operators of equal waveform and octave (too loud). FM feedback produces unpleasant digital sound but with the filter becomes pleasant distortion. Always check the balance of filter EG and FM EG. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 27)

### Command line
None.

### Limits and error messages
None stated besides the FM16 restriction for *_4op files. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 29)

### Differences between variants/versions
1.0.0 (2003/3/7) new; 1.1.0 (2003/6/11) mp3 file names changed, 07-11 files added; 1.1.1 (2003/8/7) data only; 1.2.0 (2003/12/25) AL_FullSet_4op/2op.vm5 in ALL folder deleted, folder Sample_mp3 renamed Sample, 12 and 13 (Lead3) and 14, 15 (Bass3) added. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-V230-e/VoiceLibrary/VLA-MA5/Document/VLA-MA5_v120_e.txt, page 2)

### Open points
Filter parameter values, filter types, resonance values, polyphony rules (mono AL) are not tabulated; the doc says AL is monophonic. Some description text in page 19 is incomplete in the text extraction.

---

## VLD-MA2 (Voice Library of Decorator for MA-2), version 1.0.1, 2005/2/10

- Contents: the same voice data as the MA-2 mode of SSD (SMAF Sound Decorator); GM-arranged; all FM 2-operator (type F2). Five categories, each a full 128-program normal bank plus drum bank: BASIC (standard), LUMINOUS (slightly bright and fine), ACID (well-trained), MICROCOMPUTER (TV-game sound features such as reverb), DIGITAL (cyber atmosphere). Voice names are prefixed Ba-, Lu-, Ac-, Mi-, Di-. (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 6) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 7)
- Banks: normal MSB 122, drum MSB 123, Pch origin 1; drum voices notes 24-84 (e.g. Ba-SeqClick H ... Ba-Bell Tree). Bank files only (not loadable by Load (All)); **NormalBank.vma to #122, **DrumBank.vma to #123. (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 5) (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 9)
- Use: load into the Voice Map of the MA-2 authoring tool alongside the tune, to use the same voices as a tune made by the decorator. (read: SMAF Voice Libraries/VLD-MA2-101-e [Voice Library of Decorator]/Doc/VLD-MA2_v101_e.txt, page 4)

## VLD-MA3 (Voice Library of Decorator for MA-3), version 1.0.0, 2004/9/1

- Contents: the voice data used by the MA-3 mode and MA-5 mode of SSD; for the MA-3 / MA-5 authoring tools; *.vm3 Bank files. Five categories: STANDARD, BRIGHT (slightly bright, fine), BITTER (well-trained), REFLECT (echo/reverb features), CYBER. Prefixes St-, Br-, Bi-, Re-, Cy-. Voice type column: F4 (FM 4-op) or P (PCM); e.g. 118 MelodTom is P in all categories; many drum voices are P (Snare L, Bass Drum L/M/H, Hi-Hat, toms, cymbals), Cy- drum set mostly F4. Normal MSB 124, drum MSB 125, Pch origin 1. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 6)
- Rules: normal files **NormalBank.vm3 to #124, drum files **DrumBank.vm3 to #125; files usable only in FM16 mode; no more than 128 PCM voices when importing; not importable with "Open Voice File". (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-V140-e/VoiceLibrary/VLD-MA3/Document/VLD-MA3_v100_e.txt, page 5)
- Japanese variants of both documents exist (VLD-MA2_v101.txt, VLD-MA3_v100.txt) and were not read here; the decorator's own use of the libraries is covered by another fragment.

---

## VLH-MA5(J) (HV [Japanese] Voice Library for MA-5), version 1.0.0, 2003/7/17

Read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt (Japanese text, read directly).

### Purpose
Voice library for the MA-5 "HV (Japanese)" (Human Voice, speech-synthesis) voices. Offered as *.hv5 files readable in the User Voice List of HVTOOL or in the Voice List of the MA-5 authoring tool as HV voices. Lineup: human voices (male, female), animals, non-human creatures, fictitious characters, and instrument-like voices. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 3)

### Inputs and outputs
- Files (Timbre): VLH_01_Def_Man.hv5, VLH_02_WomanChildSinger.hv5, VLH_03_MonsterAnimal.hv5, VLH_04_RobotSynth.hv5. Folder "Sample HV-Script" with one *.hvs sample per voice (named NN_MM_Name.hvs, e.g. 01_17_Dandy.hvs; 61 files listed). Document PDF VLH-MA5_v100.pdf. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 5) (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 6)
- HV voices depend closely on their HV-Script (speaking manner as well as voice quality), so each voice has a sample script. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 3)
- Procedure to hear a voice (HVTOOL): load the .hv5 into the User Voice List; load the HV Script File (.hvs); double-click the voice number (e.g. No.17 Dandy) to open Voice Edit; press Play. Alternatively copy the voice to the Voice Assign Map. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 3)

### Functions and settings (voice map)
Each voice has a name, a "pitch" value and a "dict" flag (m or w). The text does not define these columns; "m"/"w" probably mean man/woman dictionary and pitch values are in cent-like integers or "fixNN" (fixed pitch) (inference, not stated). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 4)
| File | Voices (No.: name, pitch, dict) |
|---|---|
| 01_Def_Man (0-40) | 0 Normal Man* 0 m; 1 Normal Woman* 0 w; 2 Onih-san* 0 m; 3 Oneh-san* 300 w; 4 Boy* 700 w; 5 Girl* 1200 w; 6 RadioVoice Man* 100 m; 7 RadioVoice Woman* 300 w; 8 Hard-boiled* -1200 m; 9 Witch* 0 m; 10 Hanazumari* 0 m; 11 Shitatarazu* 200 m; 12 Water* 0 m; 13 Matian* 0 m; 14 Robot* fix80 m; 15 Synth* 1200 m; 16 heading "MAN"; 17 Dandy -1200 m; 18 Soft -1200; 19 Mr.MA5 -1200; 20 MoguMan -1200; 21 Sushi-ya -800; 22 Hi -800; 23 Bright -700; 24 Bright2 -600; 25 Hanatumami -600; 26 DarkVoiceM -700; 27 FatVoice -500; 28 YoungM1 -500; 29 YoungM2 200; 30 BrightNaniwan 0; 31 PowerfulVoice 0; 32 PrivacyMafia1 -300; 33 PrivacyMafia2 -300; 34 Caster1M 0; 35 Caster2M 180; 36 RadioBaseball 100; 37 OldRadioTalk 200; 38 TelephoneVoice 0; 39 TrainAnnounce -50; 40 InthePool -900 (all m) |
| 02_WomanChildSinger | Woman: (Woman1, Woman2, WomanSenior, WomanGran'Ma, DarkVoiceW, BrightVoiceW, YoungW1, YoungW2, NewsW, NarrationW); Child: Child1boy, Child2girl, Child3girl, Child4girl, Child5girl, AnimeChild, AnimeBaby, AnimeMascot; Singer: SingerMale1, SingerMale2, SingerOhayashi, SingerFemale1, SingerFemale2 |
| 03_MonsterAnimal | Monster: Monster1-2, Beast, Alian1-3; Animal: Cat, Dog, Crow, Duck1-2, Frog1-2, Bird, Monkey; Character1-3 |
| 04_RobotSynth | Robot: Robot2-4, RandomRobot1-2, MuseumRobotM/W; Synth: HV-Synth1-4, Techno1-2, Technology, Electronics, Vocoder1fixed-Vocoder5, Percus |
(read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 4)
Per-voice pitch and dict values for files 02-04 are in the source table but the flattened text does not keep which pitch/dict belongs to which name reliably; see the page. Voices marked "*" (Nos. 0-15 of file 01) are the HV default voices (the same as the 16 voices selectable with program change "k"). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 4)
- Prosodic Volume Enable is ON for all voices. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 4)

### Exact rules the manual states
Only those above. Voice names are one example; the same voice can have a completely different character with another HV-Script. (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 3)

### Command line
None.

### Limits and error messages
None stated.

### Differences between variants/versions
Single release 1.0.0 (2003/7/17, new). (read: SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-V230-j/VoiceLibrary/VLH-MA5(J)/Document/VLH-MA5(J) v100.txt, page 2) Related: the HV (Japanese) voice family exists only for MA-5.

### Open points
Meaning of "pitch" and "dict" columns, HV-Script syntax, number of voices per file (file 01: 41 numbered entries incl. a heading row; others not counted).

---

## SVL-MA2 (Stream Voice Library for MA-2), version 1.0.0, 2003/12/15

### Purpose
ADPCM (stream) voices of ethnic percussion for the MA-2 authoring tool, imported into the "Voice Map" to realise ADPCM sound. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 4)

### Inputs and outputs
- *.vma Bank-unit files: ChineseSet/ChineseSet_1.vma, ChineseSet_2.vma, ChineseSet_3.vma, JapaneseSet/JapaneseSet_1.vma. Importable into any "Drum / ADPCM Bank" (MSB 123); can be combined with other ADPCM. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 4) (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 8)
- Arrange by country/area/music tone; import to match the tune being created. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 4)

### Functions and settings (ADPCM bank, MSB 123, note numbers 0 to 12)
44 voices (measured: count of the table), sampling frequency 8k or 4k, size in bytes (full table in voicelists/svl-ma2_voices.csv). (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 6) (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 7)
| Set | Notes | Voices (Fs) |
|---|---|---|
| Chinese Set_1 | 0-11 | Zhongcha 1-3 Open (8k), Zhongluo 1 Open (4k), Zhongluo 2-5 Open (8k), Xiaoluo 1-3 Open (8k), Xiaoluo 4 Open (4k) |
| Chinese Set_2 | 0-7 | Xiaocha Mute, Xiaocha 1-4 Open (8k), Giant Gong (4k), Medium Gong (8k), BassDrum&Cymbal (8k) |
| Chinese Set_3 | 0-10 | Dagu, Dagu Flam, Paigu, ClickRim 1-2, Bangu, Bangzi, Muyu Hi/Mid/Lo, Ling (all 8k) |
| Japanese Set_1 | 0-12 | Dora 1, Dora 2, Dora Thin, Tsuzumi Pon/Pu/Chon/Tsu, Shimetaiko Ten, OrientalDrumMute, Oriental Rim, OrientalMetalRim, Hyoushigi 1-2 (all 8k) |
Sizes range from 202 bytes (Bangu) to 2971 bytes (Zhongluo 4 Open). (measured from the size table) (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 7)

### Exact rules the manual states
- ADPCM bank data cannot be imported into the Normal Bank (#122). (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 5)
- The sampling frequency of ADPCM used in one music data must be the same: 4 kHz and 8 kHz ADPCM cannot be used in the same tune. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 5)
- Assigning many ADPCM or reading several banks at once can exceed the storage capacity of the MA-2AS (DMB-MA2) and ADPCM may not sound; power on the board again and register only the ADPCM used in the current tune. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 5)

### Command line
None.

### Limits and error messages
No error message text; failure mode is silent ADPCM. (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 5)

### Differences between variants/versions
1.0.0 (2003/12/15) first release. The document titles pages "SVL-MA3" in the header (typo in the source, the library is MA-2). (read: SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/VoiceLibrary/SVL-MA2/Doc/SVL-MA2_v100_e.txt, page 2)

### Open points
ADPCM format details (bits, channel count), the 4k/8k meaning beyond "Fs", and licence text are not stated; the document gives no explicit statement about the capacity in bytes.

---

## PLF-L1 (SMAF/Phrase Library FM for PhraseL1), version 1.1.0, 2003/3/17

### Purpose
Sound-effect phrases (not voices) for PhraseL1 devices, in FM. Title on page 3: "SMAF Phrase SE Library (FM) for PhraseL1". (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 1) (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 3)

### Inputs and outputs
- Data files have the extension .spf (changed from .mmf in 1.1.0); the library was renamed from PLF-MA2 to PLF-L1. (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 2)
- Categories/folders with number of files (the numbers are in the order printed; the list columns are separated by the text conversion): Click 10 (clicking a button, moving a cursor, inputting letters), Start 5, Cancel 5 (Cancel, Warning), Good 3 (winning the game, "Correct" answer), Bad 3 (losing the game, GAME OVER, "Wrong"), Change 5 (change of scene), Window 5 pairs (opening or closing a window menu; Open and Close are pairs, e.g. WindOp1D.spf with WindCl1D.spf), Hit 5 (punching, attacking), Gun 3 (gun sounds, hard punches), Explosion 3 (harder than Hit and Gun), Laser 5 (laser gun for SF game), Jump 6, Metal 5 (metal contacting, mechanical), Signal 5 (data communication), Footstep 4 pairs (Left/Right, e.g. FootSt1L.spf with FootSt1R.spf; more effective as a pair), Loop 7 (count-down by 1 second, roulette; use repeating). The counts and category/use pairing are an inference from the column order (the text conversion lost the table grid). (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 3)

### Functions and settings
None (data library). The number of phrases is the sum of the counts above (inference).

### Exact rules the manual states
- *Op* and *Cl* names are used as a pair; *L and *R names are used as a pair. (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 3)

### Command line
None.

### Limits and error messages
None.

### Differences between variants/versions
1.0.0 (2002/12/5) new; 1.1.0 (2003/3/17) name changed PLF-MA2 to PLF-L1, extension .mmf to .spf. (read: SMAF Voice Libraries/PLF-L1-e/Document/PLF-L1_v110-e.txt, page 2)

### Open points
Duration, voice assignment and sound count per file are not stated; no licence text.

---

## SMAF Maker (yamaha/SMAF Maker/smafmaker120)

All statements here come from files, not from a manual in the text folder. No program was run. Base path: D:/GitHub/edifon-ref/yamaha/SMAF Maker/smafmaker120/.

## Purpose
Application for making fixed-format mobile-terminal contents (business card, greeting card, news release, info/announcement, picture frame, 4-panel manga, e-mail style banner) from a template ("seed file", .sdmx) without SMAF knowledge. The user fills fields (text, images, colours), optionally attaches a performance SMAF (.mmf) as BGM, previews in a built-in terminal emulator, generates a SMAF file and may mail it directly to a mobile phone. Source: Help index.html "SMAF Makerは、携帯端末用コンテンツを作成するためのツール" (read: SMAF Maker/smafmaker120/SMAF Maker/help/index.html; decoded from Shift-JIS).

## Files present (measured: file listing)
| Path | Size | Remark |
|---|---|---|
| Setup.exe 35840, Setup.ini 147, setup.inx 138479, setup.bmp, layout.bin 441, data1.cab 570252, data1.hdr 37165, data2.cab 512, ikernel.ex_ 256259 | | InstallShield-style installer set (names typical of InstallShield; type of setup.inx not examined). Setup.ini: AppName=SMAF Maker, EnableLangDlg=Y, Languages Default=0x0009 (English). 7-Zip cannot open data1.cab ("Is not archive"; measured), so the cabinet payload was not extracted. |
| SMAF Maker/smafmaker.exe | 782336 | main program (PE32, i386, GUI, MFC 4.2 dynamically linked) |
| SMAF Maker/help/*.html | index, help2-1, help3-1..3-4, Lesson1..10, license | Japanese help (Shift-JIS) |
| SMAF Maker/*.sdmx | 2scene, 4sceneBMP, 4scenePNG, AnimeBMP, AnimePNG, card, Frame1, Frame2, GMail, Info1-3, Melody (14 files) | seed files |
| SMAF Maker/*.mmf | 1-6, 5minutes, 5minutes2-11 (16 files, 372 to 2690 bytes) | sample BGM performance SMAF |
| SMAF Maker/*.png, *.bmp | about 90 small images | sample objects |
| SMAF Maker/font/J1112gen.cft | 134680 | bitmap font 11x12 (string "11 x 12 Standard Font" in exe; measured) |

## Inputs and outputs
- Inputs: seed file *.sdmx (file dialog "Seed Files (*.sdmx)"), images PNG (*.png; PNG colour types other than 3, i.e. non-palette PNG, are not supported) and BITMAP (*.bmp; binary bitmaps only; filter in exe also shows *.bms), BGM *.mmf ("SMAF Files (*.mmf)"), transparent colour: in the Windows standard palette #006000 to #1f7f3f is treated as transparent (may differ per seed). The tool has no image or SMAF editing function. (read: SMAF Maker/smafmaker120/SMAF Maker/help/Lesson1.html; measured: exe strings for dialog filters) 
- Output: a SMAF file (.mmf) combining generated graphics (SMAF graphics track) and the BGM; max about 64 kbyte; message "SMAFファイルの最大サイズは64kバイトです" (measured: STR 20081 in smafmaker.exe resources). Message "%dバイトのSMAFを生成しました。" shows the resulting size. (measured: STR 21004). Parameters cannot be saved; the manual warns to generate the SMAF before quitting. (read: help/Lesson9.html)
- Also: e-mail output via the built-in SMTP client (sends the SMAF as attachment to a phone address). (read: help/Lesson10.html)
- Files used by the app: \addrbook.csv (address book, header "Name,E-Mail,Carrior,Organization,Address,Phone,Memo"), \maillog.txt; Windows registry stores the audio output device name. (measured: STR 21017/21018, exe strings; read: help/help3-4.html)
- Install layout from the help: \Program Files\YAMAHA\SMAF Maker with folders seed (*.sdmx), image (*.png, *.bmp), bgm (*.mmf), font. The seeds in this package reference ..\bgm\NN.mmf and ..\image\name.png. (read: help/Lesson2.html; measured: sdmx content)

## Seed file format (.sdmx) (measured, decoded from the sample files)
- Layout: 4 bytes "SEED", 4 bytes big-endian length (= file size minus 8), then the XML text XOR-ed byte by byte with 0x7A (measured: decoding all 14 samples gives readable XML; Shift-JIS text). The decoded files are in scratch: D:/GitHub/edifon-ref/scratch/inventory-other-tools/sdmx_decoded.txt.
- Root `<smaf class="0" type="16" encoding="0">` (exe strings also mention VERSION, TYPE, CLASS, ENCODING attributes and UEV element: "ID attribute in UEV element must be from 0 to 15", "invalid ENCODING attribute format in SMAF element").
- `<head>`: `<import src="..\bgm\1.mmf"/>` (BGM), `<meta name="Copyright" content="YAMAHA 2001"/>`, `<copyright fwd="true" save="true"/>` (allow forward/save, shown in the content-info dialog).
- `<graphics tracknum="0" timebase="100|20" ftype="0" ptype="0" coltype="0">`; `<param type="default|param40" frcol egcol bkcol wpfrcol wpegcol wpbkcol cdn="SS|LL" bkdcol trpcol trp>` (colour sets as #RRGGBB); `<object type="image|bitmap" src name/>`.
- Elements: scenes (`<scene name>`), `<tr time>` (time advance), `<Qbkd color>` (background colour, user editable), `<Qtext name type lftm pos plane>` (user text field), `<Qimg>` (user image object), `<Qrect>` (rectangle with colour/size), `<img>`, `<imgt>` (tiled image), `<bmp>`, `<bmpt>`, `<ovrrd frcol bkcol trp trpcol wpfrcol wpbkcol>` (colour override), `<banner type="horz" dir="seq" stu rtu bkcol span eff inipos dist time>` (scrolling text), `<blink times ontime offtime>`, `<cblink>`, `<move step seq="(ms,x/L,y/L),...">` (coordinate units L, R, S), `<fade dir=in|out type=0,1,2,4,5,7,8,9,10,11 time>`, `<wipe time>`, `<repeat name>`. Positions are given like pos="(64,64)" and "(127/L,10/L)"; lftm = lifetime in ms; plane 1 or 2. Display coordinates in samples are up to 127 (128 x 128 style screen). (measured)
- Seed content duration about 30 s or 5 s (help). Syntax errors: "シードファイルに文法上の誤りがあります" (STR 20014).

## BGM files
Sample .mmf start with "MMMD" + big-endian length, then CNTI (content info) chunk with text like "M2:..,L2:..,ST:..,AN:YAMAHA,CR:YAMAHA 2001,A0:YM....,A2:YM202D," and MTR1..MTR4, Mtsu, Mtsq, MspI chunk names (measured). This indicates MA-2 era (YM20xx code) performance data ("演奏系SMAF"); the tool edits nothing of it.

## Functions (menu, measured from resource 128 and help)
| Menu | Command | Shortcut | Function |
|---|---|---|---|
| ファイル (File) | シードファイルを開く | Ctrl+O | load seed file (ID 57601) |
| | SMAFの生成... | Ctrl+G | generate SMAF; dialog "コンテンツ情報" asks permission flags |
| | SMAFをメール送信... | Ctrl+M | send by mail |
| | アプリケーションの終了 | | exit |
| 編集 (Edit) | オブジェクトの指定... | | object list dialog (replace images) |
| | BGMの指定... | | choose BGM .mmf |
| | アドレス帳... | | address book |
| | 設定... | | mail server settings |
| 再生 (Play) | 再生 / ポーズ / 停止 / 早送り / 巻戻し | | built-in emulator playback; seek in 1-second steps |
| | オーディオデバイス... | | output device select |
| 表示 (View) | ツールバー / シーンバー / マグバー / ボリュームバー / プレイバー / ステータスバー | | toggles |
| | 倍率 x1 x2 x3 x4 | | zoom of terminal window |
| | 前のシーン / 次のシーン | PageUp / PageDown | scene switching |
| | 端末情報... | | terminal info dialog |
| ヘルプ | オンラインマニュアル... / バージョン情報... | | opens help/index.html in the WWW browser (ShellExecute) |
(read: help/help3-2.html; measured: menu resource)

## Dialogs (measured: dialog resources, read: help/help3-4.html, Lesson10.html, help2-1.html)
- オブジェクトリスト: list of objects, [変更] button, OK. PNG object cannot be replaced by BMP and vice versa.
- オーディオデバイスの選択: combo of output devices (waveOut), saved in registry.
- 端末情報 / ディスプレイサイズ: terminal name; display width/height; effective display area (left, top, width, height) via spin boxes; Save/Load buttons for terminal info file.
- コンテンツ情報: checkboxes "携帯電話への保存を許可する" (allow storing in phone) and "他の携帯電話への転送を許可する" (allow forwarding), carrier selection (J-PHONE or KDDI), OK/Cancel. Message STR 20007: files with copyright info set cannot be imported.
- 指定 (colour specification): R/G/B spin boxes with OK/Cancel (colour dialog).
- 設定 (mail): outgoing mail server (SMTP), name, e-mail address, provider name, reply address.
- メール送信: subject, recipient, message, copyright info (store/forward flags), carrier (J-PHONE or KDDI), [送信].
- アドレス帳 and address entry: name, e-mail, carrier (J-PHONE, KDDI), organisation, address, phone, memo; up/down/add/change/delete buttons.
- ダイアルアップネットワーク: dial-up entry list and Connect, when PC is not online (RASAPI32 / RNAUI, measured strings).
- メール送信中: progress and status ("メールサーバに接続中です..." etc.).
- バージョン情報: "SMAF Maker Ver.%d.%02d", Copyright (C) 2001-2002 YAMAHA CORPORATION.

## Limits and error messages (measured from string table, translated)
- 20007 file has copyright information, cannot import; 20008 not a SMAF file; 20009 file not found; 20010 invalid file size, may be broken; 20011 font file not found (installation); 20012 internal error, SMAF could not be generated; 20013 invalid file; 20014 syntax error in seed file; 20015 object could not be loaded, unknown file format; 20019 file other than seed or corrupt; 20020 no seed loaded, cannot generate; 20021 CRC value invalid, file corrupt or tampered; 20081 cannot create SMAF, image or performance data too large; max SMAF size is 64 kbyte; 20083 image or bitmap too small; 20082 cannot create temp file; 20016 mail information not set; 20073-20077 mail errors (unexpected server response, thread creation, no response, disconnected, invalid address; valid forms "name <user@domain.ne.jp>" or the address only); 20078-20080 dial-up network errors; 20000 cannot connect to outgoing mail server; 20001 cannot create SMAF file, check path; 20005 cannot write SMAF, free space; 20006 cannot read terminal info; 20004 cannot open online manual (no browser). Plus WinSock error texts 20023-20072. Exe also contains English strings "Contents Info Chunk is not found", "SMAF Data is broken", "Data Format Error (not SMAF File)", "Unknown Image Format Type(PNG)", "Width:%d is invalid", "Height:%d is invalid", "Unsupported JPEG Format [ID:%d]", "import file may be broken. invalid contents information chunk." (measured). The import of an existing SMAF (reading its Contents Info chunk) is implied by these strings, but the help does not describe it as a user feature.

## PE facts (measured with pefile, no execution)
- smafmaker.exe: machine 0x14c (x86), Windows GUI subsystem, linker 6.0, link time 2002-08-06 01:06:29 UTC, version resource: FileDescription "SMAF Maker Application Program", FileVersion 1, 0, 0, 1, ProductName SMAF Maker, CompanyName YAMAHA CORPORATION., LegalCopyright "Copyright (C) 2001 YAMAHA CORPORATION. All rights reserved.", OriginalFilename SMAFMAKER.EXE. The folder name says 120, and the exe's own string "SMAF Maker Ver.%d.%02d" takes numbers from elsewhere, so the 1.20 label comes from the folder name only. Resource language 1041 (Japanese).
- Imports (static): WSOCK32.dll (gethostbyname, inet_addr, htons etc.; direct SMTP: strings "HELO", "MAIL FROM:", "RCPT TO:", "Content-Type: multipart/mixed; boundary=", "X-Mailer", "Sendmail"), WINMM.dll (waveOutOpen, waveOutWrite, waveOutPrepareHeader, waveOutSetVolume, waveOutGetVolume, waveOutGetNumDevs, waveOutGetDevCapsA, waveOutReset, waveOutClose, timeGetTime), MFC42.DLL, MSVCRT.dll, KERNEL32.dll, USER32.dll, GDI32.dll, SHELL32.dll (ShellExecuteA). Dynamic (strings): RASAPI32.DLL, RUNDLL.EXE RNAUI.DLL,RnaDial, RASPHONE.EXE.
- No MIDI (midiOut*) imports: playback goes through waveOut, so the emulator contains its own sound generator; static libraries inside: libpng (png_* strings), IJG libjpeg DJPEG/cjpeg strings (JPEG decoding messages exist although the help names PNG and BMP only). (measured; the inference about an own sound generator is mine)
- Sections: .text 413696, .rdata 270336, .data 65536, .rsrc 28672 bytes.

## Differences between variants/versions
Only one build (1.20 folder) is present; the sample .sdmx files are dated 2001 in their copyright meta; the help text says 2001; exe link date 2002-08-06.

## Open points
- Version string actually shown in the About box cannot be read without running (STR 10000 is a format; numbers not located). The meaning of seed attributes (cdn SS/LL, ftype, ptype, coltype, tracknum, units /L /R /S) is not documented; the mapping to the SMAF graphics track chunks (display of Mtsu etc.) of the output file was not examined. How the SMAF is assembled with BGM (chunk merge) is not documented here. The supported carriers named are J-PHONE and KDDI (and "J-PHONE PDC" string). The help says use outside Japan is prohibited and reverse engineering is forbidden (read: help/license.html), which should be considered before any further analysis of the executable.

---

## What these tools have in common

This section is a proposal made from the documents alone. It groups the functions of all tools above into a few families a single program can offer, says which old tool contributes what, and ends with a checklist.

### Groups

| Group | What belongs to it | Old tools | Rules to keep from the manuals |
|---|---|---|---|
| 1. Convert between generations | MA-1/MA-2 SMAF to MA-7; SMF to MA-1, MA-2, MA-3, MA-5 SMAF; SMAF to MFi 2.0, 3.0, 3.1, 4.0 | LSC-MA7, SSC-MA1, SSD, SCP-MA2/3/5/7 | Every conversion has a list of things that change sound or are dropped (display data in MA-2 files, content information, SysEx pitch bend, mono to poly, pitch bend range above 24, HV in MFi). A converter must report these, not hide them. |
| 2. Convert between formats | SMF format 1 to 0; SMF to SMAF; SMAF to MFi; hvs to mmf and mld; wave to mmf and mld; PCM to Yamaha ADPCM | FC10, SSC-MA1, SSD, SCP, HVD, WSC, WMC, WSD, ADPCM ACM driver | One input drop target per format, output next to the input in a sub-folder (MVC-MA7_output, OUTPUT, Output, MA7MFi_N40 and so on) and an overwrite policy (the old tools differ: ask, overwrite silently, ask once for all). |
| 3. Adjust loudness | relative change in dB, absolute MasterVolume, MaxGain, per-channel volume, effect (chorus) level, fade-out | MVC (SMAF and MFi), STC fade-out | Which volume carrier applies depends on generation (MA-2: channel volume; MA-3/5: MasterVolume; MA-7: MasterVolume and MaxGain; MFi 2.0: channel volume 0 to 63; MFi 3.x/4.0: MaxGain). Relative and absolute modes are exclusive; a log lists each changed point with before and after values. |
| 4. Trim and retime | cut playback time, add a time gap, fade out the last 5 s in N steps, drop graphic chunks, shorten until a size limit is met | STC | Defaults 5000 ms for -t and -p, fade steps 12, size limit 1024 KB. The manual does not say that tempo or timebase change; tempo tables are documented only for SSC-MA1. |
| 5. Add voices and effects | choose a decorator voice set (five sets per generation), assign voices from a library, simple wave edit (normalize, trim, fade in and out), HV speech with intonation | SSD with VLD-MA2/3, ATS with VLF/VLP/VLW/VLA/VLH, WSD, HVD | A decorator does not compose; it takes finished material (SMF or wave) and adds a voice set, a mix and metadata. Library names and bank/program maps are in the voice library sections. |
| 6. Wave import | import .wav/.aif (8 or 16 bit, mono or stereo, 4 to 48 kHz), resample, fit to size limits, encode to the target codec, embed as a wave chunk or a stream voice | WSC, WSD, WMC, ACM driver, SCAS audio notes | Length and size limits per target: WSC about 66 s; WMC-MA2 about 16 s at 8 kHz or 32 s at 4 kHz, WMC-MA3 about 250 kB; minimum length above 20 ms; WMC input is 16 bit mono. Output codec is not documented for WSC and WMC (see open points). |
| 7. Speech (HV-Script) | edit and validate HV-Script text, intonation, make a script from a recording, wrap into SMAF or MFi, mail it | HVD, Becky plug-in, HV-Script documents | Three dialects: HV#J (Shift-JIS hiragana), HV#G (ASCII romaji), HV#C (ASCII pinyin with tone digits). Language limits are in the HV-Script section. |
| 8. Display and delivery | graphics, text and karaoke tracks, templates with user fields, carrier specific limits and character codes, content-information flags (store, forward), mail delivery | SCAS, SMAF Maker | SCAS has carrier variants (KD, SB, EM, global) that differ in display size, character code and limits. SMAF Maker limits output to 64 kB. |
| 9. Preview and inspect | play any of SMF, SMAF, MFi(N) with the emulator, playlist, graphic view, per-file info | MidRadio, SSD play, SMAF Maker player, SCAS preview | MidRadio plays MFi from NEC phones only; the emulator is MA-7. |
| 10. Libraries and batch | browse voice libraries, apply them, run any converter over many files with a log and result codes | voice libraries, MVC-C, STC | Console tools return result codes and write tab-delimited or fixed-format logs (MVC, STC, SSC-MA1). A batch window with a result list (file, OK/NG, reason) is the common GUI pattern (LSC-MA7, SCP, MVC). |

### Where the documents disagree or are silent

These points affect what Edifon can promise and should be settled by measurement on the emulator or on the corpus, not by reading.

| Point | State |
|---|---|
| MVC dB to value mapping | The manual gives example logs only, no formula or table. Must be measured. |
| STC: tempo, timebase | Not said to change. Output after -t/-p: the manual does not say where the time gap is added. |
| STC options -c, -n, -u | Shown in a screenshot of a different build (STC-MA7-CB); not in the shipped exe's usage string. Not supported by the shipped tool. |
| LSC-MA7 | No mapping tables, no output chunk description, no ADPCM handling description. Must be measured against the real tool output (run on a corpus MA-2 file). |
| SCP: MA-7 to MFi 4.0 | The MA7-N manual has no event correspondence table. MA-2/3/5 manuals have tables. Letters P, S: no document defines them; L is inferred as LG. |
| SCP: Protection Availability | Japanese N manuals and English manuals say opposite things about what ON means. |
| SCP: HV in MA-5 | MA5-N maps HV Note On to HV On; the L and S manuals treat HV as a conversion error. |
| WSC, WMC output | Output codec, sample rate choices and ADPCM variant are not documented (WSC choices only in screenshots). The shipped sample .mmf files can be opened to measure this. |
| SSC-MA1 | English manual: with duplicate songinfo.dat tags the first line wins; Japanese: the last. Out-of-range notes: user manual says warning, guideline says rests. Log name SscMA-1.log or SscMA1.log. |
| SCAS | Available memory range, RGB 3:3:2 or 3:2:2, [+] key 100 ms or 1000 ms, and Display Time range differ between pages or variants. |
| SSD English manual | Error table explanations are shifted by one row for errors 26 to 52; the Japanese pairing is used. |
| MVC error table | Description column shifted against the Message column in the English and Japanese SMAF manuals. Return value format is not shown. |
| ADPCM ACM driver | Format tag and block size are not given in the manual. |
| HV-Script | Numeric mapping of accent, speed and silence to pitch, time and length is not in the documents. Some document tables are printed with errors (flagged in the HV-Script section). |
| SMAF Maker | No manual; help HTML is Japanese, the license forbids reverse engineering and use outside Japan. The installer cabinet could not be opened. |

### Edifon must be able to (checklist)

Convert between generations
- Convert SMAF/MA-1 and MA-2 to MA-7, drop display data of MA-2 files and report it, adjust ADPCM volume, convert SysEx pitch bend to notes plus pitch bend with a matching range (LSC-MA7).
- Convert SMF to SMAF for MA-1, MA-2, MA-3 and MA-5, with volume table, 128-tone note range, tempo table, content information from a songinfo-style file, size check against the MA-1 limit and a log (SSC-MA1, SSD).
- Convert SMAF MA-2, MA-3, MA-5 and MA-7 to MFi 2.0, 3.0, 3.1 and 4.0 as .mld, per terminal family, with the event correspondence tables, a list of dropped items, output sub-folder naming, overwrite handling and a conversion log (SCP).

Convert between formats
- Convert SMF format 1 to format 0 (FC10) and offer format 0 export generally.
- Import any SMF as a linear project and export SMF.
- Convert wave to SMAF (MA-2 ADPCM and later) and wave to MFi (WMC-MA2 8 kHz or 4 kHz, WMC-MA3 4 to 16 kHz), accept WAV and AIFF, 8 or 16 bit, mono or stereo, 4 to 48 kHz, resample, truncate with a warning at the target limit, refuse files of 20 ms or less.
- Encode and decode Yamaha ADPCM (the ACM driver's 4 bit, nine sample rates 8 to 48 kHz, mono and stereo) without installing a Windows driver.
- Wrap HV-Script into SMAF and MFi (HVD), and make an HV-Script from a wave plus hiragana text.

Adjust loudness
- Change volume relative in dB (-60 to 60) or set absolute values: MasterVolume 0 to 127, MaxGain 0 to -12 dB in 0.5 steps, channel volume 0 to 127 (0 to 63 for MFi 2.0), ADPCM channel volume, effect (chorus) level for MA-7 and MFi 4.0; for SMAF and MFi; per generation, with the before and after log (MVC).
- Run the same operation over a folder. A preview before saving is not in MVC (assumed addition; the manual describes no playback in MVC).

Trim and retime
- Cut playback time, add a time gap, fade out the last seconds in a chosen number of steps, remove graphic chunks, and shorten to meet a byte limit in steps of a given time (STC), with a tab-delimited log.
- Simple wave editing (normalize, trim, fade in, fade out) for imported waves (WSD).

Add voices and effects
- Apply a decorator voice set to a tune: five sets for MA-2 (FM 2-operator) and five for MA-3/MA-5 (FM 4-operator plus PCM) from VLD-MA2 and VLD-MA3, and show what changes.
- Browse and load the voice libraries VLF-MA2, VLF-MA3, VLP-MA3, VLP-MA5, VLW-MA3, VLA-MA5, VLH-MA5(J), SVL-MA2, PLF-L1 with their bank and program maps and use them in a project.
- Offer WSD's wave edit functions (normalize, trim, fade in, fade out, no other effects are documented) and its Sample Type choices (the sample type spec sheet) when importing a wave.

Speech
- Edit HV-Script text in all three dialects (HV#J, HV#G, HV#C) with the rhythm marks, events and limits of the language references, edit intonation, play the result, save .hvs.
- Hand an .hvs over as a mail attachment (the Becky plug-in's job) as a plain export, without a mail client plug-in.

Display and delivery
- Author graphics, text and karaoke tracks synchronised to the music (SCAS), keep a project file, import MA-1 to MA-7 sound SMAF, apply carrier profiles (display size, character code, size limits) for KD, SB, EM and global.
- Fill a template ("seed") with user text, images and a BGM and generate a graphic SMAF within 64 kB (SMAF Maker), with content information flags for store and forward.
- Edit content information (title, copyright, permission flags, ATSig A0 tag handling as MVC and SSD write it).

Preview and batch
- Play SMF, SMAF and MFi (the NEC subset) through the emulators, with a playlist (.m7l-like list), graphic bar and a per-file info view (MidRadio).
- Run every conversion as a batch with a result list (file, OK or NG, reason), the old error messages as text, a log file and a console entry point (edifon-cli) with the switches of MVC-C and STC as a guide and nonzero result codes.

### Suggested placement in the program

Assumed, from the groups above, not from any document.
- Convert and Batch window: groups 1, 2, 3, 4 and 6 as one list of operations on a file list, each with a short preview. The same operations as edifon-cli commands.
- Voice and Wave: groups 5 and 6 inside the voice editors and the wave import dialog.
- Speech: group 7 as one editor.
- Display: group 8 as the graphics and karaoke editor plus a template dialog.
- Player: group 9 is the main player; MidRadio features become its list and info views.

### Decisions for the orchestrator

1. MFi (MLD) output: SCP needs terminal-specific rules per family (N, L, S, P). Decide whether MFi export is in scope for all four or for N only (the only family with a manual for all four generations).
2. SMAF Maker: its license forbids reverse engineering and use outside Japan. Decide whether its seed format may be read for compatibility, or whether Edifon only offers its own templates.
3. MVC and LSC-MA7 mapping gaps (above) need measurement before Edifon reproduces them; the reference renderer and the shipped tools' sample outputs are the tools for that.
4. Mac builds (WSC-MA2 .dmg) and DOS/console variants: the console variants map to edifon-cli; the Mac builds need no work.
