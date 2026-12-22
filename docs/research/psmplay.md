# PSMPlayer 5.5: what it does, and what Edifon must cover

Scope: static study of C:/Users/llacker/Downloads/PsmPlay5.5 (PsmPlay5.5.exe, Setting.exe, DATA/*.DAT, psmplay.ini, readmee.txt, "psm key.txt"). Nothing was run. Every statement carries its source.

## 0. How to read the source tags

| Tag | Meaning |
| --- | --- |
| (exe 0xNNNNNN) | read in PsmPlay5.5.exe by disassembly (capstone, 32-bit linear sweep) or as a string / table; address is a virtual address, image base 0x400000 |
| (set 0xNNNNNN) | the same in Setting.exe |
| (res dlg N) | read from a dialog template in the exe resources (RT_DIALOG id N) |
| (DATA/FILE) | read from a file in the DATA folder |
| (web: URL) | found on the web; "snippet" means only the search engine's summary was seen, "fetched" means a page was read in full (a claim, not checked against the program) |
| (assumed) | my inference, not shown by the binary |

Sections 6.7 and 6.8 are measured: the program was run under Wine 9 without registration and its files were read (2026-12-22, exe of 377,856 bytes, SHA-256 a223bf3a...8581, in a second package where it is called Start.exe). Nothing else is "measured". The file-name checks, tables and constants are exact reads. The meaning of a constant is marked (assumed) wherever the name or the value is the only evidence.

## 1. Identity and platform

| Item | Value |
| --- | --- |
| Program | PsmPlayer V5.5, "for Windows 98/Me/XP", "2004, by Umair" (exe 0x438bdf, 0x438ddf, 0x438df7). The readme (Russian, cp1251) calls it "the new English-language version"; so 5.5 is an English-localised build of a Japanese program. |
| Original author | "APO" (web: https://forest.watch.impress.co.jp/article/2002/03/25/psmplayer.html and https://www.vector.co.jp/download/file/win95/net/fh348841.html, fetched). Vector says development stopped, shareware registration ended, last Vector file is 4.42 (psmp442.lzh). |
| Version conflict | A search snippet of Softpedia names 3.80 (April 2007) as latest, which contradicts both Vector (4.42) and this 5.5 build. Softpedia itself returned 403, not read. Unresolved. |
| Build | Borland C++ 5.x, 32-bit Win32 GUI, plain Win32 API, no MFC or OWL (exe 0x437000 "Borland C++ - Copyright 1995 Borland Intl.", "Borland32" 0x4410c8). Own custom button window class "CGBUTTON" (exe 0x440147) and main window class "APWIN", title "PsmPlayer 5" (exe 0x44012e, 0x440134). |
| Files | PsmPlay5.5.exe 377,856 bytes, Setting.exe 203,776 bytes. Imports: KERNEL32, GDI32, USER32, WINMM (sndPlaySoundA, mciSendCommandA, mciGetErrorStringA), SHELL32 (ShellExecuteA, DragQueryFileA), COMDLG32 (open/save dialogs). Setting.exe: ADVAPI32 registry calls and SHELL32 SHChangeNotify. |
| Resources | 18 dialog templates (ids 1 to 18), 22 toolbar bitmaps (BITMAP_PLAY, STOP, PAUSE, OPEN, FLAT, SHARP, MINUS, PLUS, PLAYBACK, PLAYNEXT, PLAYDOWN, PLAYUP, REC, CUT, PROP, CUST1 and the N-prefixed variants, probably the pressed or alternate set), icons, one version resource. No menu resource and no string table: the menu is built at run time from a table (section 3), strings sit in the data segment. |
| Dialog font | ARIAL 9; dialogs 1 and 15 use MS PGothic (res dlg). |
| Japanese text lost | Dialogs 5 and 16 were compiled with Japanese captions turned into question marks (res dlg 5, 16: the bytes are 0x3f). Their captions cannot be recovered from this build; only the English fragments remain. |
| Help | WinHelp file psmplay.hlp (exe 0x437154), readme.txt and homepage.url (exe 0x4376b0, 0x4376bb) are opened from the Help menu. None of the three is in this package. |

## 2. How it plays (answer to question 2)

PsmPlayer has no synthesizer of its own and loads no Yamaha code.

- The import tables list no LoadLibrary. GetProcAddress and GetModuleHandleA come from the Borland start-up (exe 0x4410ac "kernel32.dll", "GetProcAddress"). The string pool contains no ".dll" other than that. (read: exe import table and string dump)
- MIDI playback: every file is first converted in memory to a Standard MIDI File, written to a temporary file (GetTempPathA / GetTempFileNameA imported), and played through the Windows MCI "sequencer" device: MCI_OPEN 0x803 with device name "sequencer" and the temp path (exe 0x430704 to 0x430799, string 0x440150), MCI_PLAY 0x806, MCI_SEEK 0x807, MCI_STOP 0x808, MCI_CLOSE 0x804, MCI_SET 0x80d, MCI_STATUS 0x814 (length and position). A 100 ms timer (SetTimer id 1, exe 0x430825) drives the position display. So the sound is whatever the Windows GM synthesizer (Microsoft GS Wavetable at the time, now the MIDI mapper) makes of the converted MIDI. (read)
- WAV playback: MCI "waveaudio" (exe 0x42f3cf, string 0x440118).
- QCP (.qcp) playback: it starts a helper "PVCONV.EXE" from the program folder with ShellExecute, waits up to 5 s (500 sleeps of 10 ms) for a temporary file, closes the helper window with EnumWindows, then plays the result as WAV (exe 0x4018d9 to 0x401a67; file name strings 0x4370aa to 0x4370dc). PVCONV.EXE is not in this package. By name it is Qualcomm's PureVoice converter (assumed). The type code for .qcp is 0x47 (exe 0x410f6d), and the same check (type == 0x47) gates the helper call (exe 0x4018e9).
- Consequences for the sound: PsmPlayer cannot reproduce a handset's FM or PCM sound. It reproduces notes, programs and controllers on a GM synth. The menu "Create Preview" (section 6) tries to mimic polyphony limits only. (read plus assumed)

## 3. Menus, commands and file handling

### 3.1 Menu table (answer to question 1)

The menu is built by a generic routine from a table of 42-byte entries starting at 0x43e76c: dword parent index, dword flags (0x10 popup, 0x800 separator), dword command id, 30 bytes of text (exe 0x42de10 builder, table dumped at 0x43e76c to 0x43fdbb). The English text is the only text; the UI was translated.

| Menu | Command id (dec) | Text | What it does |
| --- | --- | --- | --- |
| File | 154 | Open (Ctrl+0 as written) | open file, all-melody filter |
| File | 131 | Open created (Ctrl+R) | open the file that was created last |
| File | 101 | Create MIDI | convert to .mid |
| File | 125 | Create WAVE | only copies the temporary WAV made from a loaded WAV/QCP to a name the user picks (exe 0x405aa4: CopyFileA); it does not render MIDI to audio |
| File > Create Feelsound | 103, 102 | Feelsound 32chords, 12chords | .dxm |
| File > Create Imelody | 111, 126, 108, 110, 107, 106, 105, 109, 114, 116, 115, 113, 112 | 40chords(251/504i), 40chords(SO504i), PCM 32chords(633S), PCM 24chords(D211i), PCM 24chords(SO), PCM 16chords(P,D), FM 16chords(N), FM 16chords(F), 4chords(641S), 4chords(641P), 4chords(N,F209i), 3chords(SH821i), 3chords(P,D,SO) | .mld |
| File > Create Au-PMD | 117, 119 | 16chords, 3chords | .pmd |
| File > Create SMAF | 124, 120, 121, 122, 123 | 40chords, 16chords(J-SKY), 16chords(EZweb), 4chords(J-SKY), 4chords(EZweb) | .mmf |
| File | 133 | Create Playlist | save the playlist as .m3u (default name playlist.m3u, exe 0x4375e4) |
| File | 134 | Auto Create Mode | on opening a file convert it at once to the format used last (exe 0x43762c, text "Each time a file is opened it is automatically converted into the format last converted; destination is the folder last saved to"); needs registration level above 3 (exe 0x405b3a) |
| File | 136, 137 | File Properties (Ctrl+P), Exit | |
| Settings | 201 | Reset (key/speed/vol) | back to key 0, speed 1.00, volume 100 %; with Ctrl held it toggles "reset on every file open" (ini autoreset) |
| Settings | 202, 203, 204, 205 | Volume, Instruments, Octave, Drum | dialogs 1, 8, 13, 14 |
| Settings | 251 | Always on top | ini topmost |
| Settings > View Control | 260, 261, 254, 253, 257, 258, 252, 256, 259 | Tool Button, Custom Button, Scrollbar, Display, Karaoke Display, Channel Monitor, Channel Panel, Playlist, Karaoke Scroll(XF/KAR) | show or hide the matching part of the window |
| Settings > Effects Setting | 206, 275, 274, 272, 271, 276, 277 | Effects On, Modulation, Stereo, Hold, PitchBend, PitchBend-Range, Other | bits of ini real, section 7 |
| Settings > Effects Setting | 229, 225, 278, 279, 234 | Stereo Left Max, Priority High Note, Deploy PitchBend, Saving PitchBend (0.5 note), Deploy Tempo | conversion switches, section 6 |
| Settings > Option | 221, 302, 228, 223 | Cut Beg Rest, Cut End Rest, Ins Beg Rest, Ins End Rest | conversion switches |
| Settings > Option | 233 | Channel Settings (Ctrl+W) | dialog 15 |
| Settings > Create Preview | 284, 283, 282, 281, 285 | 3chords(PSG), 4chords(FM), 8chords(FM), 16chords(FM), 12chords(feelsound) | ini midmono 4, 3, 2, 1, 5 |
| Settings > Play-Bug Setting | 305, 307, 301, 304, 222, 303 | Ins GM-Reset, GS-Bank, Exclusive, Ins Top Rest, Ins End Rest, Auto Play (when Drop) | work-arounds applied to the MIDI that is played |
| Play | 151, 152 | Play (Space), Stop (Period) | |
| Play | 161, 162, 163 | Previous Song (Ctrl+B), Next Song (Ctrl+N), First Song (Ctrl+T) | playlist, items start disabled |
| Play | 164 | Cut Part (Ctrl+X) | dialog 4, cut a range out of the song |
| Play | 362, 363, 364, 366, 367, 361 | Loop, Repeat All, Play twice (Loop Check), Intro play, Play Marker Point, Surffle (shuffle) | |
| Play | 365 | Play Clipboard (Ctrl+V) | plays an i-melody text from the clipboard (file name clip.txt, exe 0x4390a6); enabled only when the clipboard holds text (exe 0x404339) |
| Tools | 135 | Send by Outlook (Ctrl+M) | section 5.4 |
| Tools | 255 | Run Setting-Soft | starts Setting.exe |
| Help | 146, 256, 401 | Contents (F1), Readme, About | |

Command ids that are in the dispatcher but not in the menu: 132 (DoCoMo melody mail, internal file type -3), 100 (refresh), 153 and 165 and 155 to 160 (history list entries), 227 (ini waoncompress), 231 (ini vol70per). (exe 0x40449a jump table, indexed id - 0x32)

### 3.2 Toolbar, buttons and window

Toolbar bitmaps (res bitmaps): play, stop, pause, open (eject), flat and sharp (key down, key up), minus and plus (volume down, up), playdown and playup (speed), playback / playnext (previous / next song), rec, cut (scissors), prop (file properties), cust1 and more (custom buttons). A skin folder "bmp" is loaded at run time (strings bmp\play.bmp, stop.bmp, pause.bmp, open.bmp, flut.bmp, sharp.bmp, minus.bmp, plus.bmp, playdown.bmp, playup.bmp, rec.bmp, cut.bmp, prop.bmp, cust%d.bmp at exe 0x43817c to 0x43822c). (read)

Custom buttons: up to 8, each bound to a command from this list (exe 0x4380a0 to 0x4380fb): PLAY, STOP, PAUSE, OPEN FILE, KEY DW, KEY UP, VOL DW, VOL UP, TEMPO DW, TEMPO UP, CONV, CONV RANGE, FILE PROP.; ini custmenu%d. Prompt texts (translated from cp932, exe 0x437712 to 0x43777): "Select the menu to assign", "To reassign press Ctrl+Shift together". (read)

The rec button runs the same conversion as the last "Create ..." command (ini recmode holds that command id, default 101 = Create MIDI; exe 0x4055e8 and neighbours store the id then call the converter). The web agrees that the red record button saves a MIDI (web: search snippet of a Japanese blog, not fetched). (read plus web)

Hint line texts, translated (exe 0x4373bc to 0x437593). They document features:

| Hint (translated) | Feature |
| --- | --- |
| Right-click the display to change its colour | display colour menu, ini dispcolor, entries: off, red, green, yellow, blue, purple, aqua, white, random (exe 0x437378 to 0x437392, popup ids 0x514 to 0x51c) |
| Hover over the picture buttons for an explanation | tooltips |
| Right-click the eject button (4th from left) for the history | recent files list, ini histfile%d, hsfcount |
| The settings software in the Tools menu sets file associations | Setting.exe |
| Karaoke can also be shown through control display in Settings | karaoke window |
| The scissors button cuts out a part of the song | Cut Part |
| Ctrl with the speed buttons doubles the step, Shift gives fine steps | tempo control |
| The [single] button below switches between single and additive selection | channel panel |
| Shift with the numbers below sets or clears all at once | channel panel mute / solo |
| "Play twice" lets you check that a loop joins cleanly | loop check |
| Ctrl with the Reset menu makes it reset at each opened song | autoreset |

### 3.3 Opening files, drag and drop, command line

- Open dialog filters (exe 0x43fdbc to 0x440035): All Melody File, MIDI (*.mid;*.rmi;*.kar), Feelsound (*.dxm), P-Melody (*.als;*.dat), Cyara-Melody (*.cmd), "623P Pana-Melody/EZweb-Melody (*.pmd)", "doti Super-Chakumero (*.mel;*.sml)", imelody (*.mld), SMAF (*.mmf), J-SKY Melody (*.smd;*.smz), Sound (*.wav), PsmPlayer MML (*.mml), Playlist (*.m3u). (read)
- Type detection is by extension, with a few content checks (function exe 0x410b68, strings 0x438ffc to 0x4390a5):

| Extension | Internal type | Extra content check |
| --- | --- | --- |
| .mml, .mmlc | 1 | none |
| .mid, .midi, .rmi, .kar | 2 | none (RIFF RMID and "copy" chunk are handled in the reader, section 6.5) |
| .psm | 3 | none (purpose not found, exe 0x411fb3 area) |
| .dat | 11 | first bytes "AB" else the data is first decoded (exe 0x411b98 to 0x411bfd) |
| .als | 12 | none |
| .dxm | 13 | none (shares the MIDI reader exe 0x41655e) |
| .cmd | 21 | none (Cyara melody, header "MCDF", chunks "CThd" "CTrk", exe 0x43e385 to 0x43e39d) |
| .pmd | 61 if the first 4 bytes are "cmid"; 2 if "MThd"; else 22 | yes |
| .mel, .sml, .mmd | 41 | none |
| .wam | 0 (unsupported) | none |
| .mld | 24, but 0 (unsupported) when the first 4 bytes are EF 41 8B A4 (exe 0x439045) | yes; if the file does not start with "m" ("melo") the data is first decoded (exe 0x411b41 to 0x411b98), which is the i-melody mail text form (assumed) |
| .dlm, .txt | 24 | same as .mld |
| .smd | 53 if first 4 bytes "MMMD", else 51 | yes |
| .smz | 57 if "MMMD", else 52 | yes |
| .mmf | 53 | none |
| .m3u | -1 (playlist) | none |
| .qcp | 71 (0x47) | needs PVCONV.EXE |
| .wav | 72 (0x48) | PCM only (message "It's not a PCM file.") |
| directory | -2 | folder is scanned recursively |
| name equals clip.txt | clipboard | |

- Reader entry points by type (exe 0x411c78 jump table): MLD and PMD(cmid) 0x4174ee; SMAF (.mmf, .smd/.smz with MMMD) 0x41976a; old J-SKY smd/smz 0x41db03; dot-i .mel/.sml/.mmd 0x41d46d; PMD (other) 0x41bca4; Cyara .cmd 0x41cea4; MIDI and DXM 0x41655e; P-melody .als 0x41c5f9 and .dat 0x41ca79; MML 0x41e2ec; WAV/QCP 0x41f460. (read)
- Drag and drop (exe 0x403e8d to 0x403fe6): all dropped files are checked; with Ctrl held, or when dropped on the playlist window, they are appended, otherwise the list is replaced. A folder is searched recursively (exe 0x40128c, FindFirstFileA "%s\*.*"); a .m3u is expanded (exe 0x40107c). Capacity is ini files, default 256, limited to 1..1024 (exe 0x4026fd to 0x402728). After a drop it starts playing unless ini autoplay is 0 (exe 0x403fcb). (read)
- Command line: the parsing of the command line was not located (the Borland start-up passes it to the main window as creation data); file names probably reach the same list code as a drop (assumed). With ini onerun = 1 (default) a second instance finds the first one by EnumWindows over class "APWIN" (exe 0x4015b8 callback, 0x401629 to 0x401644) and hands the file over (assumed from the single-instance pattern; the hand-over message was not traced). No switches such as /convert were found: the only 0x2f and 0x2d compares are in MML and number parsing (exe 0x4151xx, 0x413731). Batch conversion exists only as Auto Create Mode plus a list of dropped files (assumed).

## 4. Formats: open, play, write (answer to question 1)

| Format | Read | Played (via MIDI) | Written | Evidence |
| --- | --- | --- | --- | --- |
| Standard MIDI (.mid, .rmi, .kar, XF karaoke) | yes | yes | yes ("Create MIDI", optional RMID wrapper with a "copy" chunk) | exe 0x43e30e to 0x43e32f, "XFKM" immediate, menu 101 |
| SMAF .mmf (also J-Phone .smd/.smz that start with MMMD) | yes | yes | yes, 5 variants | menu 120 to 124; reader 0x41976a |
| i-melody / MFi .mld (DoCoMo, 1 and 2, including FM and PCM variants) and text i-melody | yes | yes | yes, 13 variants | menu 105 to 116, 126 |
| PMD (au / tu-ka, "cmid" container) | yes | yes | yes, 2 variants ("Au-PMD") | menu 117, 119 |
| Feelsound .dxm (DDI Pocket "feel H") | yes | yes | yes, 2 variants | menu 102, 103 |
| P-Melody .als / .dat (DDI Pocket) | yes | yes | no Create entry | filters, readers 0x41c5f9, 0x41ca79 |
| Cyara melody .cmd | yes | yes | no | filter, reader 0x41cea4 |
| dot-i Super-Chakumero .mel / .sml / .mmd (Astel) | yes | yes | no | reader 0x41d46d |
| J-SKY melody .smd / .smz (older non-SMAF) | yes | yes | no (the "SMAF ... J-SKY" outputs are SMAF) | reader 0x41db03 |
| PsmPlayer MML .mml / .mmlc | yes | yes | no | header keys #TITLE #COPYRIGHT #ARTIST #WORDS #LYRICE #COMPOSE #ARRANGE #GENRE #DATE #START #STOP #TIMEBASE (exe 0x43e294 to 0x43e2e9), reader 0x41e2ec. Own syntax, incompatible with other MML software (web: Impress article, fetched) |
| WAV | PCM only | yes (waveaudio) | only as copy ("Create WAVE") and as audio track inside SMAF / i-melody PCM (menu entries named PCM) | exe 0x405aa4; sample rate table 4000, 8000, 11000, 22050, 44100 Hz at exe 0x43e022; OKI-style 4-bit ADPCM step table (16, 17, 19, 21, 23, 25, 28, 31 ...) at exe 0x43e0d8 used by the encoder at 0x42d9e7 |
| QCP | yes through PVCONV.EXE | yes | no | section 2 |
| .m3u playlist | yes | n/a | yes | menu 133 |
| .psm | extension recognised, purpose not found | | | |

Directions not offered: nothing converts SMAF to MLD or PMD directly in the menus, but any readable format can be opened and then written in any "Create" format, because every file passes through one internal event model (section 6). The readme lists the sources "*.mid *.rmi *.kar *.dxm *.als *.dat *.cmd *.mel *.sml *.mld *.pmd *.mmf *.smd *.smz *.wav *.mml *.m3u" and says all can be converted to SMAF (readmee.txt). (read)

Not found in the binary although web snippets claim them for "PSM Player": MP3 input, SP-MIDI output, MMF to MIDI as a labelled command ("MMF to MID" there is simply open then Create MIDI). The strings "mp3", "SP-MIDI" and "mpeg" are absent from PsmPlay5.5.exe. The claim comes from a HowardForums snippet quoting some tool description (web: https://www.howardforums.com/threads/mmf-to-midi-converter.326043/, snippet, page returned 403) and may describe another program or a later version. (read for absence, web for the claim)

Web statements about the older versions, for orientation (web: Impress article of 2002-03-25 on v2.12, fetched; Vector page v4.42, fetched; esato.com topic 7815 of 2002-07, fetched):
- v2.12 was "mail-ware": sending a survey mail unlocked vibrato and removal of leading rests; a free version had fewer features.
- Output targets named: feelsound (dxm), i-melody (mld), pmd, SMAF (mmf for EZweb and J-Phone), MIDI. Sources named: MIDI, P-Melody (als), dot-i super (mel), J-SKY (smd/smz), WAVE.
- Features named: key, volume and tempo change, seek slider, drag and drop, channel on/off boxes, vibration and LED coupling to a chord channel, copy prohibition, wider note range, velocity, Outlook send, DoCoMo melody mail via clipboard.
- The program's help recommends setting the volume to about 70 to 80 % before converting from MIDI because direct conversion can clip.
- Esato user report: MIDI to MMF worked for a Samsung SGH-T100; the program was an LHA archive.
- A GitHub project (web: https://github.com/wackypack/mtex, fetched) says a script "removes copy guard from PMD ringtones to allow PsmPlayer to convert them to MIDI", which confirms that PMD to MIDI is done and that copy guard blocks it.
Not obtained: the author's page (http://hp.vector.co.jp/authors/VA021917/psmplayer/main.html timed out), its web.archive.org copy (the fetch tool refuses that host), a Japanese blog describing the program (shumi-gatari-blog.com, timed out twice), HowardForums and pcreview threads (403). No author documentation was read.

## 5. Dialogs and per-format options

All options below are in the dialog templates (res dlg N) and their handlers; the mapping of a check box id to an ini key comes from the CheckDlgButton / IsDlgButtonChecked pairs in the handler (exe 0x40b51a, "file settings" handler shared by dialogs 2, 9, 10, 11, 12, 17 and 18). Control ids are 601 + n for check boxes (0x259 + n in code).

### 5.1 File settings dialogs (shown when converting; one per target)

Common fields: Title, Copyright, Software (and Artist for SMAF and DXM) with a Del button each; "Copy Protection"; "Velocity"; "File size limit (byte)" with spin; "Send by Outlook". Defaults of the limits come from ini *Size keys, see section 7.

| Dialog | Target | Specific controls (res dlg) |
| --- | --- | --- |
| 2 "PMD File Settings" | Au-PMD | Copy Protection (601), Velocity (607), "Tempo revision (C4xxS)" (608, pmdtmpc4s), "Insert a 16th rest mark at beginning" (612, pmdtopplus), "Insert download CRC data" (604, dlcrc), "Convert to Format 0 (C309H)" (610, pmdfmt0), "Karaoke text for... (16 Chords)": Karaoke (615) or Ring tone (618), MAX Chords, Time Base |
| 9 "MLD File Settings" | i-melody 16 to 32 chords | Copy Protection, Velocity, file size limit, mail size limit, "Convert for... N F SO D other" radios (701 to 705, "Each model has different settings", ini-free, stored in a model byte), "Coupling Set (N503/210/504i)": VIB Coup. channel (1 to 12), LED Coup. channel (1 to 12), "Use 4 chords Exclusive settings" (611), MAX Chords, Time Base ("Ring tone's Time Base is 120"), "Use high quality WAV (8KHz)" (613), buttons "DoCoMo Mail" and "Send by Outlook" |
| 18 "MLD File Settings" | i-melody 40 chords | as dialog 9 but "CouplingSet(N504i)" with channels 1 to 16, plus "Master Vol(N/SO)" (619, ini N504Vol; "Max= 96 / Def.= 70 / Min= 0") |
| 10 "MIDI File Settings" | MIDI | Title, Copyright, Software, "Copy protection (in MMFPlayer)", "Ring tone Mode", file size limit, Send by Outlook |
| 11 "SMAF File Setting" | SMAF | Title, Artist, Copyright, Software, Copy Protection, Velocity, Max Size, "Vibrator & LED" group (Vibrator on channel n, LED on channel n), "High quality 8 chords (16 chords)" (606, ini mmf4op), "Use 4 chords Exclusive settings", "Kara txt words (per line)" (ini kclen, 1 to 32, "SH 40 chords model uses 240, 480" is a note about time base), "Use high quality WAV (8KHz)", "Save prot." and "Edit prot." (616, 617: save or edit the protection flags of the written file), Time Base |
| 12 "DXM File Setting" | Feelsound | Title, Artist, Copyright, Software, file size limit, group "Chords compression (12 chords)": "Enable chords comp." (605, waoncompress), "Combine all channels" (609, dxmmldmix); "Sim. Time Base" ("It will enhance tempo accuracy") |
| 17 "SMAF File Information" | shown for loaded SMAF | Title, Artist, Copyright, Software, Word, Author, Song, C-date, V-date, each with Del |
| 3 "File Properties" | any loaded file | read-only text plus UPDATE |

Dialog 3 text layout (exe 0x438bf0 to 0x438dc6): Title, Artist, Copyright, Model, Version nn.nn, Copy / Save / Edit Protect, Size "n KB n byte", Tempo (one value or min~max), length in minutes and seconds with milliseconds, "Instru. Use", "Drum Use", "Max Chords", and a per-channel table with columns [Range][Chor][Inst][Volume][Strt~End][Note][Coup]. The same table is the "Channel Monitor". (read)

### 5.2 Playback and edit dialogs

| Dialog | Controls |
| --- | --- |
| 1 Volume Settings | Volume % ("0% will ignore this data"), Velocity %, Master Vol. (1 to 127, 0 default; ini mastervol), 16 per-channel level boxes with the used range "000~000", "Set Vol. by": Volume or Velocity (ini volctlflg, voltovelflg), Enable / Disable dynamic settings, OK, Cancel, Apply, Reset |
| 8 Instrument Settings | "Adj. All", 16 per-channel instrument boxes (range shown, "*" if a channel uses more than one instrument), "Use instru. set", list box of patch names, button "Feelsound patch list" |
| 13 Octave Setting | 16 per-channel octave spinners with the used note range, Apply, Reset |
| 14 Drum set Settings | 64 note buttons (24 and below, 25 to 86, 87 and above), list box of drum names, "[Value] = notes sum", eight slots A to H in a group "Drum num. displayed in Channel monitor" |
| 15 Channel / Compression Settings | "Channel order": 16 boxes with swap buttons, Ctrl+swap moves to first; "Channel chords limit ("0" = default)" per channel; "Use chords compression (3 Chords/FM/feel 12 Chords)" (ini waoncompress); "Combine all channels (feel 12 Chords)" (dxmmldmix); "Override Drum ch." 1 to 16, 0 none (rzmchn); "Disable comp. in ch." two boxes (0 none); "Compress with N th note (when chords over the limit)" (wcomplevel) |
| 4 Convert Range Setting | Start and End counters ("based on Counter"), "Delete the data in selected range", "Fade in effects", "Fade out effects" |
| 5 Convert Settings | "Compress with ..." level plus a second frame with an FM4 section (two numeric values, "1~127 / 0 default" and "0~127"), "Disable comp. in ch." (1 to 16, 0 none) and a drum section ("N/F 120 / 641S 127"). Captions lost (section 1). Handler exe 0x40deb6, uses wcomplevel and waoncompress |
| 16 (title lost) | channel / chords number field ("ch 1~16 / chords 1~64 / 0 off"), three check boxes with notes (mid/mld/pmd, mid/dxm/mld/pmd) and two radio buttons 701/702; read-only text field showing three notes, translated: "Convert in the original order without moving or optimising identical commands", "Convert banks (CC0=0 to 31) to MLD. CC0=0 is the 3-chord voice, CC0=1 is MIDI compatible, PC0=26 only for SFX and the drum channel", "Convert the MLD/PMD play start and stop commands. Specify START to END with MIDI cue points" (exe 0x438f31 to 0x438fbf). Handler exe 0x410446 maps the controls to ini maxwnocut, drambankflg, dramtoneflg, noefficflg and cutpriendflg. Which note belongs to which box was not traced. Opened by a handler at exe 0x4042a8 (a toolbar or keyboard path, not in the menu) only when the registration level is above 1; after OK the handler sends command 0x38 (56) to the main window |
| 7 Melody Mail | To (history combo), Subject, File name, Save |
| 6 About | text, user name |

Registration gating found in the code (exe 0x412609 to 0x412679): a file whose copy flag is 7 or more cannot be converted at all ("It is not convertible with an intention of a maker"); a file with a copy flag from 1 to 6 needs registration level above 5 ("This file has required the copy guard"); with level 3 or lower, "chords compression", "Fade-in/out" and "Deploy PitchBend" are refused ("The following function cannot be used"). Auto Create needs level above 3, dialog 16 and 17 need level above 1. Levels are "Trial Mode", "Registed", "Registed(Pay User)", "Special User" (exe 0x438e3a to 0x438eab); an out-of-date number gives "This Reg. Num is out of date." (read)

### 5.3 Per-target profile (what each Create entry limits)

Function exe 0x410f99 to 0x4115fd sets a profile for the chosen internal type (jump table exe 0x4111bc). Values read from the code (note range as written into 0x4489e5 and 0x4489e6, chords into 0x448b1c; "model" is the byte 0x448b44 that the "Convert for N F SO D other" radios set):

| Menu command | Internal type | Max chords | Note range | Model byte | Default file limit (ini key) | Mail limit | Output dialog |
| --- | --- | --- | --- | --- | --- | --- | --- |
| Create MIDI (101) | 2 | 64 | any | none | none | none | 10 |
| Feelsound 12 (102) | 13 | 12 | | | DxmSize 10240 | | 12 |
| Feelsound 32 (103) | 14 | 32 | | | DxmSize | | 12 |
| Imelody FM 16 N (105) | 24 | 16 | 21 to 119 | 0x11 | Mld2Size 10200 | 498 | 9 |
| Imelody FM 16 F (109) | 28 | 16 | 21 to 119 | 0x21 | Mld2Size | 498 | 9 |
| Imelody PCM 16 P,D (106) | 25 | 16 | 21 to 119 | none | Mld2Size | 498 | 9 |
| Imelody PCM 24 SO (107) | 26 | 24 | 21 to 119 | 0x31 | Mld2Size | 498 | 9 |
| Imelody PCM 32 633S (108) | 27 | 32 | 21 to 119 | none | Mld2Size | 14037 | 9 |
| Imelody PCM 24 D211i (110) | 29 | 24 | 21 to 119 | 0x61 | Mld2Size | 498 | 9 |
| Imelody 40 251/504i (111) | 30 | 40 | 21 to 119 | none | Mld2Size | 498 | 18 |
| Imelody 40 SO504i (126) | 31 | 40 | 21 to 119 | 0x31 | Mld2Size | 498 | 18 |
| Imelody 3 P,D,SO (112) | 35 | 3 | 45 to 107 | none | Mld1Size 5100 | 498 | 9 |
| Imelody 3 SH821i (113) | 36 | 3 | 56 to 107 | none | Mld1Size | 3000 | 9 |
| Imelody 4 641S (114) | 37 | 4 | 45 to 107 | none | Mld1Size | 3000 | 9 |
| Imelody 4 N,F209i (115) | 38 | 4 | 45 to 107 | 1 | Mld1Size | 498 | 9 |
| Imelody 4 641P (116) | 39 | 4 | 45 to 107 | 1 | Mld1Size | 4000 | 9 |
| Au-PMD 16 (117) | 61 | 16 | 21 to 119 | none | PmdSize 20480 | none | 2 |
| Au-PMD (118, not in menu) | 62 | 16 | 21 to 119 | none | PmdSize | none | 2 |
| Au-PMD 3 (119) | 63 | 3 | 45 to 107 | none | PmdSize | none | 2 |
| SMAF 16 J-SKY (120) | 53 | 16 | 1 to 120 | none | JMmfSize 5500 | none | 11 |
| SMAF 16 EZweb (121) | 54 | 16 | 1 to 120 | none | EzMmfSize 20480 | none | 11 |
| SMAF 4 J-SKY (122) | 55 | 4 | 37 to 108 | none | JMmfSize | none | 11 |
| SMAF 4 EZweb (123) | 56 | 4 | 37 to 108 | none | EzMmfSize | none | 11 |
| SMAF 40 (124) | 59 | 40 | any | none | Mmf3Size 11500 | none | 11 |

(read: exe 0x4111bc jump table with the cases decoded at 0x411208 to 0x41157b for chords and note range; limits and dialog ids from the dispatcher exe 0x4126db to 0x41298a). The 498, 3000, 4000 and 14037 numbers are constants stored next to the file-size limit and shown as "Mail size limit (byte)"; their meaning as mail limits follows from the dialog (res dlg 9, 18) and is otherwise assumed. The user's "MAX Chords" input can only lower the maximum, to 16 at most if bit 0x448b1e is set, else 64 (exe 0x41157b to 0x4115b4). If a chosen limit is exceeded the converter lists what was cut and asks to continue: "The number of tones is over %d.", "The number of tracks is over %d.", "The number of channel is over %d.", "Volume is too high so it may distort", "Specification size was exceeded.", "It's not a PCM file.", "WAV is not convertible for this format." in a Warning box (exe 0x412ec5 to 0x4130d3). (read)

### 5.4 Mail

- Send by Outlook (command 135 and the buttons in dialogs): writes "melody.eml" next to the program with X-Unsent: 1, multipart/mixed, a 7-bit iso-2022-jp text part and the melody as a Base64 attachment named from the title (first 8 characters, other characters turned into "_"), then ShellExecute opens it in the mail client (exe 0x412a24 to 0x412b9b, MIME strings 0x43e609 to 0x43e757, Base64 alphabet 0x43e055). The address list is kept in ini mailto%d. (read)
- DoCoMo Mail: puts an i-melody text on the clipboard, with message "Melody mail created on the clipboard" (translated) and "Paste into the mail body"; the domain strings nttpnet.ne.jp, nem.jp, docomo.ne.jp are used for address handling (exe 0x438eb8 to 0x438eda, assumed purpose). The text form is "<MEL=...>" with escapes &lt; &gt; &amp; (exe 0x43e25d to 0x43e275; "<HMEL=" is a second tag). (read)

## 6. Conversion rules as far as the binary shows them (answer to question 3)

A complete trace of the converters was not possible in this pass; what follows is what is established, and what is only suggested by names.

### 6.1 One internal model

Every format is read into one event model with 16 MIDI-like channels, then written by the chosen writer. This follows from one shared profile function and one shared writer front end (exe 0x41259d, called from 26 menu handlers, exe 0x405608 to 0x405a4f). Time is counted in "Counter" units shown in the status line. (read)

### 6.2 Voices: FM tables and GM mapping

The exe carries built-in FM voice tables, each with 128 melodic entries followed by 61 percussion entries (index 128 and up is drum note 24 plus (index - 128)); the lookup returns index + 1, adding 24 for the percussion part (exe 0x41371a to 0x413717 and 0x4134bb).

| Table VA | Record size | Entries | Used for (read: lookup 0x4134bb for types 1 and 2, 0x413690 for types 3 and 4; writer 0x42935a) |
| --- | --- | --- | --- |
| 0x43938c | 12 | 189 | 2-operator FM voices, type 1 |
| 0x439c68 | 12 | 128 | alternate set for type 1, tried second for the same melodic index (exe 0x413537 to 0x413556) |
| 0x43a268 | 22 | 189 | 4-operator FM voices, type 2 |
| 0x43b2a6 | 13 | 128 | type 0 table (writer only) |
| 0x43b926 | 18 | 189 | type 3 |
| 0x43c670 | 34 | 189 | type 4 |

How the tables are used (exe 0x4134bb to 0x413688): when a file carries an FM voice definition (MLD, SMAF, DXM), the bytes of the voice are compared with each record (memcmp of up to the record size). A match gives the GM program (or the drum note). When nothing matches, a second pass compares again after masking one byte per operator (the write "and byte ptr [esi + eax*2 + 1], 0" at exe 0x4135d6). What happens when that also fails was not read. In the other direction (MIDI to a format with FM voices) the writer copies the record at index (program + 104 * drum flag), where drum notes 24 to 84 land at 128 to 188 (exe 0x429342 to 0x429380). The record layouts follow the Yamaha chip voice formats (12 bytes = 2-op with a leading byte and a "01" second byte in the dump of 0x43938c, e.g. "60 01 14 52 f4 3a a0 14 62 f7 00 a0"); matching them to the SMAF voice layouts is a job for the voice specs (assumed). The ini key fmphoneid (default 17 = 0x11, the model byte of "N") probably selects the phone model whose voice set is assumed when reading MLD FM voices (assumed from the equal value).

The three text files in DATA (all read as cp932, one name per line, LF line ends):

| File | Size | Lines | Content |
| --- | --- | --- | --- |
| DATA/DRAMNAME.DAT | 747 bytes | 85 | line number = MIDI note number. Lines 0 to 23 are empty; lines 24 to 84 hold the 61 drum names "SeqClick H" (24), Brush Tap, Brush Swirl L, Brush Slap, Brush Swirl H, Snare Roll, Castanet, Snare L, Sticks, Bass Drum L, Open Rim Shot (34), Acoustic Bass Drum (35), Bass Drum 1 (36), ... Jingle Bell (83), Belltree (84). Spelling errors are in the original ("Electoric Snare", "Loe Tom", "Chinees Cymbal"). It feeds the list box of dialog 14 |
| DATA/MLDNAME.DAT | 1408 bytes | 128 | line number = GM program number 0 to 127; the name of the built-in FM voice that stands for that program, e.g. 0 Piano1, 1 Piano2, 2 StudioPiano, 3 Honky-Tonk, 4 ElectricPiano1, 16 ElectricOrgan1, 24 GutGuitar, 32 WoodBass, 40 Violin, 56 Trumpet, 73 Flute, 124 Phone, 126 Applause, 127 Applause. Many neighbours repeat the same name (the FM set has fewer timbres than GM) |
| DATA/DXMNAME.DAT | 1408 bytes | 128 | byte-identical to MLDNAME.DAT (cmp, read) |

The names appear in the "Feelsound patch list" list box of dialog 8 and the drum list of dialog 14 (res dlg 8, 14; file names built from "%s%sdata\%s", exe 0x437170, 0x43719b to 0x4371b4).

### 6.3 Controllers and note handling

The ini key real is a bit mask of what is kept from the source (menu Effects Setting, exe 0x405f17 to 0x40600e): bit 0 (1) "Other", bit 1 (2) PitchBend, bit 2 (4) Hold, bit 4 (0x10) Stereo (pan), bit 5 (0x20) Modulation, bit 6 (0x40) PitchBend-Range; bit 3 (8) has no menu entry. "Effects On" is checked when the mask is not 0. Default 127 keeps everything. (read)

Switches on the conversion path, with the menu names (variable to ini key from the load sequence exe 0x4070fd to 0x407b00, variable to menu id from the CheckMenuItem calls exe 0x405563 to 0x4067c3):

| ini key (default) | Menu | Meaning (the menu name is the evidence; deeper meaning assumed) |
| --- | --- | --- |
| restcut (1) | Cut Beg Rest | remove silence before the first note |
| endrestcut (0) | Cut End Rest | remove silence after the last note |
| allchreset (0) | Ins Beg Rest | insert a rest at the beginning of every channel |
| makeendrest (0) | Ins End Rest | insert a rest at the end |
| hinote (1) | Priority High Note | when chords exceed the limit, keep the higher notes |
| panleft (0) | Stereo Left Max | pan law: treat pan 0 as full left only |
| bendsepflg (0) | Deploy PitchBend | expand pitch-bend into separate notes or steps for formats without bend |
| bendecoflg (0) | Saving PitchBend (0.5 note) | economical bend: only half-note resolution |
| chgtime (0) | Deploy Tempo | expand tempo changes |
| midmono (0) | Create Preview | mode 1 = 16 chords FM, 2 = 8 chords FM, 3 = 4 chords FM, 4 = 3 chords PSG, 5 = 12 chords feelsound. The profile feature mask is reduced for the mode (exe 0x41186b to 0x4118e3: mask and 0x7a, and 0x20, 0, and 0x3e) so that the played MIDI contains only what that handset class could play |
| mldnote (1) | Velocity box | write velocity with each note (MLD), kept in the profile (exe 0x4116eb, 0x41176a) |
| waoncompress (0), wcomplevel (16), dxmmldmix (0), rzmchn (1) | Channel dialog | chord (waon) compression and merging of channels |
| volctlflg (1), voltovelflg (0) | Volume dialog | whether level changes act on channel volume (CC7) or on note velocity |
| mastervol (0) | Volume dialog | emits a master-volume system exclusive; the function writes bytes "01, vv" after a header (exe 0x421d62 to 0x421dd4); the MIDI constants "7f 7f 04 01" (GM master volume), "41 10 42 12 40 00 04 00" (GS master volume), "43 10 4c 00 00 04 00" (XG master volume) are in the data (exe 0x43e216 to 0x43e22a) |
| vol70per (0) | hidden command 231 | probably scales volume to 70 % (the web help says to use 70 to 80 % to avoid clipping) (assumed) |
| maxwnocut, cutpriendflg, drambankflg, dramtoneflg, noefficflg | dialog 16 | see the notes translated in section 5.2: bank handling CC0 and PC0, original order without efficiency moves, MLD/PMD start and stop commands from MIDI cue points |

The note-count model: "Max Chords" is the maximum simultaneous notes of the target; when the source has more, notes above the limit are dropped by priority (hinote) or compressed (waoncompress: "Compress with Nth note when chords over the limit"). The algorithm is in 6.7.

### 6.4 Time base

| Format | Default time base | Evidence |
| --- | --- | --- |
| MLD | 48 (ini MldBsTime) | exe 0x437ef9, res dlg 9, 18 |
| SMAF | 120 (ini MmfBsTime); note in dialog 11: "SH 40 chords model uses 240, 480" | exe 0x437f17 |
| DXM | 24 (ini DxmBsTime), called "Sim. Time Base", "will enhance tempo accuracy" | exe 0x437f35, res dlg 12 |
| MLD ring tone | 120 ("Ring tone's Time Base is 120", res dlg 9) | |
| Tempo expressed on files | "Tempo revision (C4xxS)" for PMD (pmdtmpc4s) | res dlg 2 |

The SMAF writer clamps the time base by a table of upper limits (exe 0x43dfa4: 1, 2, 4, 5, 1, ..., 10, 20, 40, 50, 60, 70, 80, 90, 100; its use at exe 0x42bdb1 to 0x42bdef searches for the smallest entry that fits 480 / base, assumed purpose). A second table at exe 0x43df8a holds 12 values (109, 131, 154, 178, 204, 231, 260, 291, 324, 358, 395, 433) that look like per-semitone frequency numbers; used at exe 0x413c59, 0x413ecc, 0x413ede (assumed).

### 6.5 SMAF and the other writers: structure seen in the strings

- SMAF writer (exe 0x429264 to 0x42c8b3): chunk 'MMMD', 'CNTI' with optional text tags "L2:" "ST:" "CR:" "AN:" "CA:" "WW:" "SW:" "AW:" "CD:" "VN:" (exe 0x43e511 to 0x43e535) in one variant; a second variant writes 'OPDA' with sub-chunk 'Dch' and two-letter tags ST CR AN CA WW SW AW CD VN (exe 0x43e5cc to 0x43e5ee); score tracks 'MTR' + (track number + 1) or 'MTR\0' when a flag is set, with 'Mtsu' (setup) and 'Mtsq' (sequence); an audio track 'ATR' + 'Atsq' + 'Awa' (PCM audio from WAV); a graphics track 'GTR' + 'Gtsu' + 'Gdpd' (exe 0x42bd0a to 0x42c097, track index 5). The graphics track is fed by the lyric text: the code that splits lyrics into lines of kclen characters (default 20, limit 32, honouring Shift-JIS lead bytes) is at exe 0x42aaa4 to 0x42acc9. So karaoke text from MIDI lyric events, KAR and XF (XFKM) ends up as SMAF text display. (read; the purpose of 'Gtsu'/'Gdpd' as text display is assumed from kclen)
- The mmf4op key selects 4-operator voices for the 16-chord SMAF ("High quality 8 chords (16 chords)", exe 0x42958f, nine uses).
- "Vibrator & LED": the user picks a channel (1 to 12 or 16) whose notes drive vibration or LED in the file ("VIB Coup.", "LED Coup.", ini-free values 0x448b7e, 0x448b7f); the Channel Monitor column "Coup" shows which channel is coupled (res dlg 9, 11, 18; exe 0x40b99a to 0x40c2fa). The readme says "melodies with vibration and LED backlight". How the coupling is encoded in each format was not traced. (read for the controls)
- MLD writer: chunks 'melo', 'sorc', 'titl', 'copy', 'prot', 'date', 'vers', 'note', 'exst', 'cuep', 'trac' (exe 0x43e3bb to 0x43e402), PMD container 'cmid' (exe 0x43e3c0), Cyara 'MCDF' 'CThd' 'CTrk'. Download CRC for PMD (dlcrc, exe 0x425482, 0x425996) and the CRC-16 polynomial 0x1021 helper at exe 0x41345a to 0x41347b.
- MIDI writer: 'MThd' 'MTrk', RIFF 'RMID' wrapper, a "copy" chunk with the text "COPYGARDFILE" for copy-guarded MIDI (exe 0x43e30e to 0x43e32f, code 0x423753 to 0x4237d1); karaoke header "@KMIDI" (exe 0x43e1ea); XF "43 7b 00 58 46 ..." header; GM reset "7e 7f 09 01", GS reset "41 10 42 12 40 00 7f 00 41" (exe 0x43e343 to 0x43e368). The Play-Bug options "Ins GM-Reset", "GS-Bank", "Exclusive", "Ins Top Rest", "Ins End Rest" apply only while building the playback MIDI (the code tests the play-mode flag at 0x448b00 together with the ini value: exe 0x421a41, 0x4222d1, 0x422448).
- Start and stop: the strings "START" and "STOP" (exe 0x43e231, 0x43e237, 0x43e370) are MIDI cue-point / marker names that become the MLD and PMD play start and end commands (matches the note in dialog 16). "Play Marker Point" plays from such a marker.

### 6.6 What is not known

- The bank and program mapping tables beyond the FM voice tables, and the exact rule for tempo deployment and chord compression (it needs registration).
- Whether the reader of SMAF (exe 0x41976a) handles MA-3/MA-5 tracks, the HV chunks or the graphics track. Only the writer was inspected.
- What ".psm", the markers "PThd" / "PTrk" (exe 0x43e1dc, 0x43e1e1, used at 0x414292, 0x41f787, 0x42334a) and the type-3 branch are.
- What is in table 0x43dfe6 (58 bytes, values 0x0e to 0x62) and how ini shamezoflg, fmphoneid, vol70per and the extra bit 8 of real are used.

### 6.7 How a tune is brought under the limits

Probe files, one for each rule, were converted with Create SMAF 16chords(J-SKY) (command 120, an MA-2 file), 40chords
(command 124, an MA-3 file of contents type 0x33, which is the mode of 32 FM notes of 2 operators) and read back.

| Rule | What it does | Evidence |
| --- | --- | --- |
| Too many notes, Priority High Note on (default) | the new note takes the place of the lowest sounding note that is not higher than itself; the taken note ends there, or goes if it starts at the same time. Velocity and channel do not count, so the bass goes first | exe 0x4212d6 to 0x42131d; measured: of 24 notes at once the 16 highest stay, of 48 over six channels the 40 highest |
| the same, switched off | the note of the channel that stands last in the channel order (dialog 15) gives way, when that channel stands after the new note's | exe 0x42131f to 0x421366; measured: the 16 lowest of 24, the first come |
| no such note | a note that has sounded longer than a whole note divided by wcomplevel (16: a sixteenth) gives way, the one that started last first | exe 0x421368 to 0x4213d2, 0x4213e6; measured: a low note 104 ms after 16 high ones is dropped, one after 1 s is played |
| nor such a note | the new note is dropped | exe 0x4213ee; measured |
| Who gets the 16 slots | without chord compression each channel gets as many as its largest chord, in the channel order, until one is left for each channel that follows ("The number of tracks is over 16.") | exe 0x4221cf to 0x4222bb; measured: three channels of 8 notes get 8, 7 and 1 |
| More than 16 voices | the first 16 used stay. A later voice is not written: its channel goes on with the one before, and a drum is left out ("The number of tones is over 16.") | measured |
| 4 operators (mmf4op, box 606) | the same rules with 8 notes and 8 voices | measured |
| File over its size | "Specification size was exceeded.", and after OK the end of the tune is cut off at the event where the size is reached, in the middle of a bar | measured with limits of 1,000 to 5,000 bytes |
| Rest at the start | cut to the tick of the first note (restcut) | measured |
| Volume, pan, modulation | every change is written, also one that changes nothing to the ear; Expression is multiplied into Volume | measured: 128 steps of volume in 1.3 s stay 128 |
| Velocity on MA-2 | an Expression step, written when it differs from the one before; 1 to 7 become step 1, which is silent | measured |
| Pitch bend on MA-2 | steps of about a twentieth of a semitone; with Saving PitchBend only half semitones | measured: 44 and 4 messages for a sweep of two semitones |
| Hold pedal | written for MA-3; left out for MA-2, where the notes break off | measured |
| "Volume is too high so it may distort" | never shown: nothing in this build sets its flag (0x449604) | read |

### 6.8 Compared with Edifon's optimiser

A made-up heavy tune (`tools/dev/heavy_midi.py`): 34 s, 11 channels, 1,648 notes with doubled lead, bass, three pads of six notes, arpeggios, chords
and drums, 4,606 control points, 36 notes at once. "Blips" are notes of half a second or more that were left with 125 ms
or less.

| | Notes | Drums (of 416) | Sounding time of the melodic notes kept | Blips | Bytes |
| --- | --- | --- | --- | --- | --- |
| MA-2, PsmPlayer | 994 | 235 | 32 % | 26 | 45,132 |
| MA-2, Edifon | 1,423 | 408 | 39 % | 7 | 17,902 |
| MA-3, PsmPlayer | 1,648 | 416 | 85 % | 0 | 20,076 |
| MA-3, Edifon | 1,648 | 416 | 85 % | 0 | 15,972 |

Edifon took from it the mode of 32 notes for MA-3 and MA-5, chosen only when the mode of 16 loses much, and the file
sizes of 5.3 as suggestions. It keeps its own choice of notes: with PsmPlayer's the doubled lead of this tune lost 104 of
its 128 notes and the drums nearly half. PsmPlayer's rule for young notes was tried and brought more blips on MA-3
(34 against 13), so it was left out.

## 7. ini keys (answer to question 4)

Both ini files are read with GetPrivateProfileIntA and a bare file name, so Windows looks in the Windows directory (C:\WINDOWS\PSMPLAY.INI); the key text confirms that location (read: "psm key.txt"). The copy shipped as DATA/psmplay.ini is a saved settings file of a previous user, the file next to the exe holds only the registration pair; neither is read from the program folder by the code.

Section "section" (exe 0x4070fd to 0x407b00 load, 0x4090xx save):

| Key | Default | Meaning |
| --- | --- | --- |
| regist, username | 0, empty | registration number and name (key file, section 8) |
| runcount | 0 | number of runs |
| files | 256 | playlist capacity, clamped to 1..1024 |
| introtime | 100 | length of "Intro play", unit probably 0.1 s (assumed) |
| onerun | 1 | single instance |
| topmost | 0 | always on top |
| loopmode | 0 | 1 loop, 2 repeat all |
| recmode | 101 | command id of the last Create command, used by the rec button and Auto Create |
| autoplay | 1 | start playing after a file is dropped or opened |
| autoreset | 0 | reset key, speed, volume at each file |
| exclusive, gmriset (1), gsmode, toprest, endrest | 0 | the Play-Bug items of section 3.1 |
| real | 127 | controller mask, section 6.3 |
| restcut (1), endrestcut, allchreset, makeendrest | | rest handling, section 6.3 |
| midmono | 0 | preview mode 0 to 5 |
| hinote (1), mldnote (1), waoncompress, dxmmldmix, panleft, vol70per, mastervol | | section 6.3 |
| dlcrc (1), pmdfmt0, pmdtmpc4s, pmdtopplus | | PMD options, section 5.1 |
| mmf4op | 0 | SMAF 4-operator voices |
| chgtime, bendsepflg, bendecoflg | 0 | tempo and bend deployment |
| cutpriendflg, maxwnocut, drambankflg, dramtoneflg, noefficflg | 0 | dialog 16 |
| volctlflg (1), voltovelflg (0) | | volume dialog mode |
| wcomplevel 16, rzmchn 1, fmphoneid 17, kclen 20, karaokeflg 1, N504Vol 0, shamezoflg 0 | | section 5, 6 |
| DxmSize 10240, PmdSize 20480, EzMmfSize 20480, JMmfSize 5500, Mmf3Size 11500, Mld1Size 5100, Mld2Size 10200 | | default file size limits in bytes, section 5.3 |
| MldBsTime 48, MmfBsTime 120, DxmBsTime 24 | | default time bases |
| hsfcount, histfile%d | 0 | recent files |
| mailto, mailto%d | | mail addresses |
| LoadDir, SaveDir | | last folders |
| custmenu%d | | command bound to custom button n |
| app%dname, app%dfile | | up to 3 external programs (default name "external soft n" in Japanese, exe 0x438145) started with the current file ("%s" quoted, ShellExecute open, exe 0x406b46) |

Section "control": dispcolor (4), chnpanel (1), display (1), karaoke (0), chmonita (0), playlist (0), counter (1), karaokescroll (1), plusbtnflg (1), custbtnflg (0), filebutton (0), propwith (100): which parts of the window are visible, display colour, width of the property pane. (read: load sequence, names match the View Control items)

Key found only in the shipped DATA ini and not in the 5.5 code: win2000 (left over from an earlier version).

## 8. Setting.exe and the key file (answer to question 4)

- Setting.exe is one dialog "PsmPlayer SETUP" (res dlg 1 of Setting.exe): check boxes to associate file types with psmplay.exe: Pimp [.als], Feelsound [.dxm], Imelody [.mld], New Imelody [.mel/.sml], EZweb [.pmd], J-SKY [.smd/.smz], SMAF [.mmf], Playlist [.mml] (sic, the label says .mml), MIDI [.mid]; "Choose a number: (Files)" (the playlist capacity, ini files); "Use new icons in PSMPlayer"; three rows "App n / File n" for external programs (ini app%dname, app%dfile) with a scroll bar for more rows; buttons OK, Close, Apply, "Edit .INI". A label says "(I Have No Idea What To Put Here)", which is the translator's. (res dlg 1)
- Registration done by Setting.exe (set 0x4081xx to 0x40837b): for each ticked type it writes the extension key, a "<ext>file" type key with a description (Japanese: P-melody file, feelsound file, i-melody file, EZweb melody file, J-SKY melody file, SMAF file, MML file, MIDI file, dot-i super chakumelo), Content Type "Audio/X-Alpha5" for one of them, Shell\open\command = "<folder>psmplay.exe" "%1", DefaultIcon from <folder>bmp\<name>.ico, sets the Explorer FileExts Application value, removes LegacyDisable and EditFlags, and calls SHChangeNotify. (read)
- "psm key.txt" (cp1251, partly Russian): it lists a registration number for each of three levels (Trial, Registered, Special User) and says to create C:\WINDOWS\PSMPLAY.INI with a [section] block holding regist= and username=. It states that these settings were for version 5.0. The numbers are not reproduced here; Edifon has no use for registration. (read)
- readmee.txt (cp1251, Russian): PsmPlayer v.5.5 is "a new English version of a program for playing and creating polyphonic melodies, can make melodies with vibration and LED backlight, converts *.mid *.rmi *.kar *.dxm *.als *.dat *.cmd *.mel *.sml *.mld *.pmd *.mmf *.smd *.smz *.wav *.mml *.m3u to SMAF (*.mmf), can change volume and tempo." (read)

## 9. What users would miss if it were gone

Player: key shift (flat and sharp buttons, display "key n"), volume (display "volume n%"), speed (display "speed n.nn", Ctrl doubles the step, Shift fine steps), reset, seek bar and counter, per-channel on and off with a channel panel and a channel monitor table, karaoke display and scroll for KAR and XF, loop, repeat all, play twice, intro play, marker play, shuffle, playlist with m3u, drag and drop, folder scan, history of opened files, always on top, single instance, colour of the display, custom skin bitmaps, custom buttons, three external program launchers, tooltips and hints.

Converter: one dialog per target with the limits of each handset family, warnings that tell what was cut, copy protection setting, velocity, rest cutting, pitch bend and tempo expansion, vibration and LED coupling, Outlook and melody mail, per-channel volume, instrument, octave and drum edits that are applied to the converted file, cut part with fade, channel order and chord limits per channel, preview of low-polyphony handsets, auto create.

## 10. Edifon must be able to

- Open every format in section 4 (MIDI with RMI and KAR and XF karaoke, SMAF of all generations, MLD in binary and i-melody text form, PMD with "cmid", Feelsound DXM, P-Melody, Cyara, dot-i, old J-SKY, MML text, WAV, M3U) and tell the user plainly when a variant is not supported.
- Write SMAF for 4, 16 (2-op and 4-op) and 40 chord targets, MIDI (with optional RMID copy flag), i-melody MLD (FM, PCM and 3 to 40 chord profiles), Au-PMD and DXM, or state which ones Edifon does not write; MA-2, MA-3, MA-5 and MA-7 output is Edifon's own scope and wider than PsmPlayer's.
- Convert any readable source to any writable target in one step, with a per-target profile of maximum chords, note range, file size limit, mail limit, time base and model (section 5.3) and a visible report of what was cut (tones, tracks, channels, volume, size, PCM).
- Reduce polyphony the way users expect: limit per target and per channel, priority to high notes, optional chord compression ("compress with Nth note"), channel merging, channel reordering, drum channel override.
- Keep or drop controller classes (modulation, pan, hold, pitch bend and range, others) and expand or economise pitch bend, expand tempo changes, cut or insert leading and trailing rests, scale volume or velocity, set a master volume, honour "left max" pan.
- Map FM voice definitions to GM programs and back using voice tables and names (128 melodic plus 61 percussion entries, names from DATA files), for both 2-op and 4-op voices, including drums at notes 24 to 84.
- Handle PCM: WAV (PCM only) to ADPCM audio tracks at 4, 8, 11, 22.05 and 44.1 kHz, with the 8 kHz "high quality" mode; QCP input if a decoder is available.
- Convert lyrics from MIDI, KAR and XF to the SMAF text display track with a per-line character count (default 20, up to 32).
- Set vibration and LED channel coupling for MLD and SMAF, and show the coupling in the channel table.
- Edit title, artist, copyright, software, words, author, song and dates; set copy protection and show a file's copy status. Decide, as a product matter, how to treat copy-guarded files: PsmPlayer refuses by flag level and tier; the web shows users hunting for ways around that.
- Compute download CRC for PMD, honour PMD format 0, tempo revision and the 16th-rest option.
- Play with key shift, tempo, volume, per-channel mute and solo, per-channel instrument and octave override, drum remap, loop modes, intro, markers, shuffle, playlist; reset commands; cut a range with fade in and out; play the clipboard text.
- Create a preview that mimics low-polyphony and PSG or FM handsets (3, 4, 8, 16 chord and 12 chord Feelsound).
- Make mail: .eml with attachment and the i-melody text on the clipboard, honouring mail size limits.
- Drag and drop, folder recursion, command line open, single instance, history, associations (a replacement for Setting.exe), external tool launch, auto convert, last-format convert button, custom toolbar buttons.
- Show per-channel information: note range, maximum chords, instrument, volume range, start and end, note count, coupling; show tempo range, length, instruments and drums used.
- Provide the options of all PsmPlayer dialogs under clear names, and import the old ini where useful (key list in section 7).

Decisions for the orchestrator: (1) copy-guard policy, (2) whether to take PsmPlayer's per-handset profiles (section 5.3) as defaults for Edifon's export presets, (3) whether to derive Edifon's FM-to-GM voice name tables from the DATA files (they contain typos and duplicate names) or rebuild them from the Yamaha voice specs, (4) the five tables at 0x43938c and so on are PsmPlayer's own data from Yamaha-era voice formats; copying them verbatim is a licensing question.
