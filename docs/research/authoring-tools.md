# Yamaha authoring tools: inventory for Edifon

Purpose: record what Yamaha's SMAF/MFi authoring tools could do, so that Edifon omits nothing a user of those tools relied on. This file was assembled from seven per-tool studies of the manuals (text under D:/GitHub/edifon-ref/text/). Source tags: (read: file p.N) means the text of the named document at the page marker "===== page N =====" in that file; (measured) is not used in this file because nothing here was run on the emulator; (assumed) and "inference" mark my or the studies' readings that no document states. Page numbers in tags follow the page markers of the text files, not the printed page numbers. File names are shortened in tags (for example UM-L = ATS-MA5-L_UM_230_e.txt); the head of each tool section names the files.

Verification status. The studies were done by reading the text files. I spot-checked a sample of numbers against the source text (HV-Script limits 30000 bytes and 2097140 ms in HVTool_UM_160_e.txt; file path 260 bytes; 1280 HV voices; 65533 byte karaoke data; UTF-8 only in the MA5-S Code Type; the L/S/N help links) and all matched. The rest is not re-verified line by line. Figures (screenshots, envelope graphs, algorithm drawings) are not in the text files, so slider ranges shown only in pictures, several parameter tables whose row labels were lost in extraction, and the Ctyp values are not recorded; each tool section says where this applies.

## 0. Overview

### 0.1 What the letters mean

The documents never spell the letters out. The best evidence is in the Help menus and URLs (read: ATS-MA5-L_UM_230_e.txt p.15 Help menu "Tools for LG", http://smaf-yamaha.com/tools/lg/; ATS-MA5-S_UM_231_e.txt p.16 "Tools for SAMSUNG", http://smaf-yamaha.com/tools/samsung/; ATS-MA5-N_UM_230.txt p.17 "Tools for NEC"; ATS-MA3-N_UM_120.txt p.22 URL .../jp/tools/nec/tools.html). So the carrier letters are manufacturer variants, not network operators:

| Letter | Reading | Evidence | Status |
| --- | --- | --- | --- |
| none ("SMAF") | Generic Yamaha edition, writes .mmf SMAF | main edition of MA-2, MA-5, MA-7 | read |
| L | LG handsets, writes .mld ("MLD edition") | Help link "Tools for LG" | read (link), inference (meaning) |
| S | Samsung handsets, .mld, Code Type UTF-8 only | Help link "Tools for SAMSUNG" | read (link), inference (meaning) |
| N | NEC handsets, writes .mld ("MLD (Melody Format for N)"); MA-5 N lists handsets N505/N252, N506/N253, N900 | Help link "Tools for NEC", URL path tools/nec; MCP-MA7 manual says only NEC terminal files play correctly | read (link), inference (meaning) |
| P | never explained in the P documents | the MA-2 P documents were searched for it; nothing | unknown (assumed another handset maker, not verified) |
| MFi(N) | MA-7 edition that writes MFi (*.mld) for NEC-type targets; no document names DoCoMo or i-mode | UM130 and MCP-MA7 text | read; the guess "N = NTT DoCoMo" is not supported by the documents |
| Phrase L1 / L2 | L1 is the MA-2/MA-3 generation Phrase tool, L2 the MA-3/MA-5 generation (L2 has MA-3 and MA-5 modes) | Phrase study | read, partly inference |

Orchestrator note: this contradicts the working assumption that N means NTT DoCoMo.

### 0.2 Tools, versions and documents

| Tool | Version in the documents (from file names) | Output | Text folder |
| --- | --- | --- | --- |
| ATS-MA2 SMAF | 1.3.2 (UM 132, GL 100) | .mmf (SMAF, MA-2) | SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e |
| ATS-MA2 P | 1.31 (UM 101) | .mld | .../ATS-MA2-P-131-e |
| ATS-MA2 N | Japanese only | .mld | .../ATS-MA2-N-j |
| ATS-MA3 L | 1.00 | .mld | .../ATS-MA3-SMAF/ATS-MA3-L-100-e |
| ATS-MA3 N | 1.20 (GL 135) | .mld | .../ATS-MA3-N-120-j |
| ATS-MA5 SMAF | 1.4.0 with HVTool 1.6.0 (UM 140 HV) | .mmf | .../ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e |
| ATS-MA5 L | 2.30 | .mld | .../ATS-MA5-L-D320-e |
| ATS-MA5 S | 2.31 | .mld | .../ATS-MA5-S-D231-e |
| ATS-MA5 N | 2.30, with HVTool S 1.40 | .mld (MFi) | .../ATS-MA5-N-D230-j |
| ATS-MA7 SMAF / SMF Multi | 1.60, 1.62 | .mmf and SMF with voice data | .../ATS-MA7-SMAF/ATS-MA7-SMAF-D160-e (UM), D162-j |
| ATS-MA7 MFi(N) | 1.30, 1.31 | .mld | .../ATS-MA7-MFi-N-D130-j, D131-j |
| MCP-MA7 | 1.60 / 1.61 (bundled), 1.62 (standalone, MidRadio folder) | player/checker, no output | MidRadio/MCP-MA7-162-e, SMAF Authoring Tool/ATS-MA7-SMAF/*/Doc/MCP-MA7_* |
| SMAF Phrase Authoring Tool L1 | 1.20 | phrase .spf | SMAF Phrase Authoring Tool/ATS-SMAFPhraseL1-120-e |
| SMAF Phrase Authoring Tool L2 | 1.341 | phrase .spf | .../ATS-SMAFPhraseL2-1341-e |

### 0.3 How every tool is used (the common model)

- All ATS tools are standalone Windows converters and verifiers, not sequencers. The music is written in an outside MIDI sequencer and saved as a Standard MIDI File (SMF); the tool reads the SMF, converts it to the target format, lets the user assign voices, stream waves and other data, and checks size, polyphony and event density against the target chip. After an edit in the sequencer the user presses Reload from SMF. (read: ATS-MA3-L_UM_100_e.txt p.7, p.15; ATS-MA5-L_UM_230_e.txt p.6, p.12; ATS-MA7-SMAF_SMFMulti_UM_160_e.txt p.43 "Normal note event cannot revise over Authoring Tool"; ATS-MA2-SMAF atsma2_um132_e.txt p.12, existing SMAF files can be played but not opened for editing)
- Sound comes from a Yamaha emulator (software) or, in the MA-5 era documents, an MA-5 board (messages mention board, firmware ID and COM port; the manuals also say emulator, so whether the board was still needed is unclear) (read: ATS-MA5-SMAF_UM_140_HV_e.txt p.90-95; ATS-SMAFPL2_UM_1341_e.txt p.2, p.54, p.57).
- MA-7: a Virtual MIDI Device makes the tool a software sound module that a sequencer can play into for audition (read: ATS-MA7-SMAF_SMFMulti_UM_160_e.txt, GL-SMAF p.53; ATS-MA7_IM_120.txt p.7). No live MIDI input path is documented for the older tools (absence of a statement, not a statement of absence).
- Per tool the same four jobs recur: (1) SMF to target conversion with a fixed list of honoured MIDI events, (2) voice assignment and voice editing with a library, (3) stream PCM / audio waves, LED and vibration flags, (4) content information, then save. Later tools add HV scripts (MA-5), effects, 3D, karaoke (MA-7).

---

# 1. Tools, variants and every function

## 1.1 ATS-MA2 (SMAF, P and N editions)


Scope: three Yamaha authoring tool editions for the MA-2 synthesizer LSI: ATS-MA2-SMAF (English UM 1.3.2, GL 1.0.0), ATS-MA2-P (English UM 1.0.1, GL 1.0.0), ATS-MA2-N (Japanese UM 1.0.0, GL 1.0.0), plus the voice libraries SVL-MA2 and VLF-MA2. All statements carry a source tag (read: file p.N). Japanese text was translated by me.

Source short names used in tags:

| Short name | File | Version/date |
|---|---|---|
| um132_e | ATS-MA2-SMAF-132-e/Doc/atsma2_um132_e.txt | UM 1.3.2, 2005/12/20 (um132_e p.1) |
| Gl100_e | ATS-MA2-SMAF-132-e/Doc/atsma2_Gl100_e.txt | GL 1.0.0, 2002/12/16 (Gl100_e p.1) |
| um132_j, Gl100_j | ATS-MA2-SMAF-132-j/Doc/atsma2_um132.txt, atsma2_Gl100.txt | Japanese originals (GL dated 2002/11/21) |
| p_Um101_e | ATS-MA2-P-131-e/Doc/atsma2p_Um101_e.txt | UM 1.0.1, 2004/03/18 (p_Um101_e p.1) |
| p_Gl100_e | ATS-MA2-P-131-e/Doc/atsma2p_Gl100_e.txt | GL 1.0.0, 2003/09/18 (p_Gl100_e p.4) |
| n_Um-j | ATS-MA2-N-j/Doc/atsma2n_Um-j.txt | UM 1.0.0, 2003/05/14 (n_Um-j p.1) |
| n_Gl-j | ATS-MA2-N-j/Doc/atsma2n_Gl-j.txt | GL 1.0.0, 2003/05/15 (n_Gl-j p.4) |
| SVL_e | .../SVL-MA2/Doc/SVL-MA2_v100_e.txt | 1.0.0, 2003/12/15 |
| VLF_e | .../VLF-MA2/Doc/VLF-MA2_v120_e.txt | 1.2.0, 2003/12/22 |

What was not read: the Japanese SMAF UM (um132_j) and Japanese SMAF voice library docs were only spot-checked for differences, not read fully. Screenshots/figures in the PDFs are not in the text (menu images, algorithm drawings, waveform pictures, piano roll images), so exact on-screen layout is not recorded. The file formats of MMF/MLD/VMA are not described in these documents.

---


### 1.1 What each edition is

| Item | ATS-MA2-SMAF | ATS-MA2-P | ATS-MA2-N | Source |
|---|---|---|---|---|
| Purpose | Create SMAF (Synthetic music Mobile Application Format) for synthesizer LSI MA-2, Windows 2000/XP | Author ringing melody for terminals with MA-2 on board, Windows 2000/XP | Create ringing melody files (*.mld, "MLD file") for NEC terminals with MA-2, Windows 2000/XP | um132_e p.6; p_Um101_e p.5; n_Um-j p.5 |
| What the variant letter means as the documents state it | "SMAF" = Synthetic music Mobile Application Format. Output file is .mmf | Letter P is not explained anywhere in the P documents (I searched for Panasonic/Matsushita/NEC: no hit). Output is .mld | N edition is for "NEC terminals" (NEC 端末), output is .mld | um132_e p.6, p.12; p_Um101_e p.11; n_Um-j p.5 |
| Output format name | SMAF (.mmf) | MLD (.mld) | MLD (.mld) | um132_e p.12; p_Um101_e p.11; n_Um-j p.11 |
| Functions listed | SMF to SMAF conversion; SMAF voice edit; SMAF playback; SMF Filter | SMF to MLD conversion; voice edit of MLD; playback of MLD; SMF Filter | same as P (MLD file) | um132_e p.6; p_Um101_e p.5; n_Um-j p.5 |
| Voice operators | 2-operator and 4-operator FM | 2-operator and 4-operator FM | 2-operator only (error "Cannot use 4 operator tone") | um132_e p.65; p_Um101_e p.52; n_Um-j p.39, p.45 |
| Extra editors | Piano Roll dialog, SMAF ADPCM Edit dialog, MA2 ch Map, Type display | none of these | none of these | um132_e p.18-19, p.48-55; p_Um101_e p.8-10 (no such dialogs) |
| Recommended memory | 128 MB (changed from 64k to 128k in 1.3.0 revision note, which reads "64k Æ 128k") | 64 MB | 64 MB | um132_e p.2, p.6; p_Um101_e p.5; n_Um-j p.5 |
| CPU / disk | Pentium/Celeron or compatible 400 MHz+, 40 MB disk | same | same | um132_e p.6; p_Um101_e p.5; n_Um-j p.5 |
| Files of the application | ATS-MA2.exe, M5_EmuHw.dll (hardware emulator), M5_EmuSmw5.dll (middleware emulator), fm_temp.vma (voice library file) | ATS-MA2-P.exe, M5_EmuHw.dll, M5_EmuSmw5.dll, S2M_P.dll (MLD to System Format converter), M2S_P.dll (System Format to MLD converter), fm_temp.vma | ATS-MA2-N.exe, ma2syn.dll (MA-2 emulator), S2M_N.dll, M2S_N.dll, fm_temp.vma (but error texts name fm_temp_n.vma and adpcm_temp_n.vma, see 4.2) | um132_e p.7; p_Um101_e p.6; n_Um-j p.6, p.37-38 |
| Startup restriction | Path must not exceed 250 half-width characters. Only one instance; shared exclusion with ATS SMAF PhraseL1 | One instance ("ATS-MA2 is already running.") | One instance ("ATS-MA2 has already been launched.") | um132_e p.7; p_Um101_e p.6; n_Um-j p.6 |
| Splash skip | Space or Return cancels splash bitmap (added 1.3.0) | same (added 1.0.1) | not stated | um132_e p.2, p.8; p_Um101_e p.2, p.6 |
| Exit | Alt+F4, Close box, File Exit. Impossible while sub dialogs (MA2 Voice Library etc.) are open; error "All sub-windows should be closed before exiting this application." | same | same ("Current window cannot be closed since child windows are open.") | um132_e p.8, p.63; p_Um101_e p.7, p.51; n_Um-j p.7, p.44 |

Notes on the SMAF-edition ADPCM stream voices: ADPCM here is the "stream" wave in MA-2: 4-bit monaural ADPCM at Fs 4 kHz or 8 kHz (um132_e p.65). The documents do not use the word "stream PCM" for the tool; the Stream Voice Library SVL-MA2 title uses "Stream Voice" for ADPCM (SVL_e p.1, p.4).

### 1.2 Main window (ATS-MA2 dialog), SMAF edition

#### File menu

| Command | What it does | Source |
|---|---|---|
| SMF Open | Opens Open dialog, converts chosen SMF to SMAF; if conversion works, Player can play it. Not selectable during playback. Drag and drop of an SMF on the dialog does the same | um132_e p.12 |
| SMF Save | Overwrites SMF saved last with SMF Save As. Saves the SMF after SMF Filter processing. Disabled when SMF Filter was not used | um132_e p.12 |
| SMF Save As | Save As dialog; ".mid" added if no extension. Same filter-only restriction | um132_e p.12 |
| SMAF Open | Opens a .mmf for playback only. It "cannot be re-edited and saved". Not selectable during playback. Drag and drop works | um132_e p.12 |
| SMAF Save | Overwrite with name used in SMAF Save As. Disabled until Save As was used | um132_e p.12 |
| SMAF Save As | Selectable only when the SMF was converted normally. ".mmf" added if no extension | um132_e p.12 |
| Close | Clears all internal data of ATS-MA2 (added in 1.3.0). Not present in P and N file menus | um132_e p.2, p.12 |
| Exit | Closes dialog and application | um132_e p.12 |

P edition file menu: SMF Open, Save SMF, SMF Save As (.mid), mld Open (playback only, no re-edit/save), mld Save, mld Save As (.mld), Exit (p_Um101_e p.11). N edition: same seven items, numbered SMF Open, Save SMF, SMF Save as, mld Open, mld Save, mld Save As, Exit (n_Um-j p.11).

#### Other menus

| Menu | Command | Meaning | Source |
|---|---|---|---|
| Option | Option | Opens Option dialog (3.5): SMF Filter settings | um132_e p.13 |
| Help | Version | Version dialog | um132_e p.13 |
| Help | http://smaf-yamaha.com/ | Opens SMAF official site (English) in the browser | um132_e p.13 |
| Help (P) | http://smaf-yamaha.com/what/other2.htm | Info page about ringing melody authoring apps | p_Um101_e p.12 |
| Help (N) | .../what/other.html (English) and .../jp/what/other.html (Japanese) | same idea | n_Um-j p.12 |

#### Player block

| Control | Behaviour | Range/value | Source |
|---|---|---|---|
| Search | Playback position to head | | um132_e p.13 |
| Rewind / Fast-forward | Move position 1 second | 1 s steps | um132_e p.13-14 |
| Play | Starts playback when playback is possible | | um132_e p.14 |
| Stop | Stops and returns to head | | um132_e p.14 |
| Time display, Play time, position slider | Position and total time; slider returns to 0 at end (in P and N the slider can also be dragged to set the start position) | | um132_e p.14; p_Um101_e p.13; n_Um-j p.13 |
| Repeat check box | Repeat play; cannot be changed during playback | | um132_e p.14 |
| Volume slider/display | Playback volume | 0 to 127 | um132_e p.14 |

#### SMAF Information block (SMAF edition)

| Control | Values | Meaning | Source |
|---|---|---|---|
| Information button | | Opens Information dialog | um132_e p.15 |
| Time Base combo | 4, 5, 10, 20 ms. Default 4 ms | Set before reading the SMF. For ADPCM-only authoring without SMF set before starting. Cannot be changed while editing ADPCM | um132_e p.15 |
| LED combo | NotSync (default), channels 1 to 12 individually, or groups 1-4, 5-8, 9-12 | MA2 channel whose Note drives LED. Refers to the MA2 ch map display. Notes with pitch bend are not synchronized | um132_e p.15 |
| Vibration combo | NotSync (default), 1 to 12, groups 1-4, 5-8, 9-12 | Same, for vibration | um132_e p.15 |

P and N: Time Base 4/5/10/20 ms default 4; LED combo and Vibration combo allow individual channels 1-12 only (no groups mentioned; P text for LED says "from the channel of 1-12"); default NotSync (p_Um101_e p.14; n_Um-j p.14).

#### Library and Convert blocks

| Control | Behaviour | Source |
|---|---|---|
| MA2 Voice Lib button | Opens MA2 Voice Library dialog | um132_e p.16 |
| Reload button | Reads the SMF again and converts again; all internal data under edit are cancelled | um132_e p.16 |
| Size display | Size of converted SMAF in bytes (P/N: size of MLD in bytes) | um132_e p.16; p_Um101_e p.15; n_Um-j p.15 |
| Type display (SMAF only) | FIFO type of the SMAF by channel use per 4 channels: Type0 ADPCM only; Type1 FM channels 1-4 and voice numbers 1-4; Type2 channels 1-8, voices 1-8; Type3 1-12; Type4 1-16 | um132_e p.16 |
| Piano Roll button (SMAF only) | Opens piano roll of voice selected in Voice Assign Map; with no voice selected shows only ADPCM lower part | um132_e p.19 |
| Status bar | Messages like "Open error:", "Conversion has finished successfully:", "Open mmf file successfully:", "Save mmf file successfully:", "Open mid file successfully:", "Save mid file successfully:", "Save error:" | um132_e p.56 |

#### Voice Assign Map list view

Shows the voices used by the converted file. Double-click a row opens the Voice Edit dialog. Columns:

| Column | Meaning | Source |
|---|---|---|
| Piano Roll Color (SMAF only) | Color used in Piano Roll dialog; double-click opens that piano roll | um132_e p.17 |
| Voice No | Registration number | um132_e p.17 |
| Voice Name | | um132_e p.17 |
| BankMSB, BankLSB | Bank Select values | um132_e p.17 |
| Program Change | 1 to 128 | um132_e p.17 |
| Key | Note number 0 to 127 for drum voices | um132_e p.17 |
| Operator | 2 or 4 | um132_e p.17 |
| Assigned MA2 Channel | MA2 channel assigned when playback starts; also shows ADPCM conversion errors | um132_e p.18 |

Rules shown by the list: on preset drum (PC 1-2, MSB 123), notes 0-12 and 92-127 without a voice are conversion errors; notes 13-23 and 85-91 are not errors but shown in red font and are advised to be deleted from the SMF (um132_e p.17). In the N edition notes 85-91 are "not usable" and show "Cannot find the FM data", the note is ignored (n_Um-j p.16, p.46).

Row error messages in the Assigned MA2 Channel column (SMAF): "Cannot open vma file" (ADPCM note not registered in library), "Either 4k Hz ADPCM or 8k Hz ADPCM can be used.", "Program Change is out of range." (PC 0 or 1 used for ADPCM; set #2 to #9). The first two are fixable: double-click the line to open the ADPCM Registration dialog, and after registering the SMF is converted again automatically (um132_e p.18). P: same but reconversion by pressing Reload (p_Um101_e p.17). N: "Cannot find the ADPCM data", "Different sampling rate adpcm data", reconvert via Reload (n_Um-j p.16).

#### MA2 ch Map list view (SMAF only)

Because SMF channels are normally not mapped one to one to SMAF channels, this list shows MA2 channel, LED setting, Vib setting and the voice number used by the channel (during playback only the voice currently set) so LED/vibration can be assigned to a specific voice (um132_e p.18-19).

### 1.3 Information dialog (contents info)

| Field | SMAF edition (um132_e p.20-22) | P and N editions (p_Um101_e p.18-19; n_Um-j p.17-18) |
|---|---|---|
| Contents Class | Fixed 0 (YAMAHA) | not present |
| Contents Type | Fixed 1 (MA-2 ringing melody) | not present |
| Code Type | Latin 1 (ASCII + ISO 8859-1), Shift-JIS, EUC-KR, HZ-GB-2312 (Chinese simplified), Big5, KOI8-R, TCVN-5773:1993, UTF8. The Japanese SMAF UM lists only Latin 1, Shift-JIS, EUC-KR, UTF8 (um132_j p.19), so the two disagree | "ANSI character or UCS2" |
| Copy Status | "savable and transferable" = 0; "savable and untransferable" = 1; "unsavable and untransferable" = 3 (value 2 not offered) | not present |
| Protection Availability | not present | 0 = re-distribution possible, 1 = impossible |
| Vendor name, Carrier name, Category name | free text | not present |
| Song title / Title | Song title | Title, restricted to 50 bytes |
| Artist name, Lyricist, Composer, Arranger | free text | not present |
| Copyright | Copyright (C) text | Copyright, restricted to 256 bytes |
| Managed group by | name of copyright management organization | not present |
| Management Info / Data Info | Management information | Data Info: copyright management info goes between <AUTH> and </AUTH>, example "<AUTH>JASRAC\nX-0X0000\n Composition: YYY</AUTH> conventional string" |
| Creation date / Data Created | Created date | Data Created, format YYYYMMDD (2002/6/21 gives 20020621) |
| Revision date | Modified date | not present |
| OK / Cancel | apply / discard | apply / discard |

Text meta events in the SMF: the authoring guideline says XF information header text (0xFF 0x01) can carry song name, composer, lyricist, arranger, performer, programmer (Gl100_e p.10, p.16-17). In P and N, "Only the setup of a song name can be reflected to the file output" (p_Gl100_e p.14; n_Gl-j p.11, p.20). Copyright can be carried by the Copyright meta event 0xFF 0x02 in P and N (p_Gl100_e p.14; n_Gl-j p.11). The SMAF guideline does not mention meta event 0xFF 0x02 (Gl100_e p.10). It is not stated whether the SMAF tool copies XF header text into the Information dialog fields.

### 1.4 Voice Edit dialog (FM voice editor and audition)

Opened by double-click on a Voice Assign Map row. Edits the FM voice, auditions FM and ADPCM voices. Same parameters in all editions (um132_e p.24-27; p_Um101_e p.21-24; n_Um-j p.20-22). N has 2 operators only (algorithm display shows 1 and 2 only, n_Um-j p.22).

| Parameter | Range | Meaning | Source |
|---|---|---|---|
| Operator tab | per operator | Switches operators 1 to 4 (1 to 2 in N) | um132_e p.24 |
| MULTI | 0-15 | Frequency multiple | um132_e p.24 |
| KSL | 0-3 | Level scaling per octave | um132_e p.24 |
| TL | 0-63 | Envelope level | um132_e p.24 |
| AR | 0-15 | Time from start (-96 dB) to maximum (0 dB); larger is faster. A value of 0 on a carrier operator is not allowed (SMAF: "setting of 0 is restricted"; P: carrier with AR 0 "will not pronounce. Such voice edit is restricted") | um132_e p.24; p_Um101_e p.21 |
| DR | 0-15 | Decay time 0 dB to SL; larger is faster | um132_e p.24 |
| SL | 0-15 | Sustain level / level for switch to release rate | um132_e p.24 |
| RR | 0-15 | Time from key off to silence (-96 dB). Ignored when EGT and SUS are both checked | um132_e p.25 |
| WS | 0-7 | Waveform per operator with waveform picture | um132_e p.25-26 |
| DVB | 0-3 | Vibrato depth | um132_e p.25 |
| DAM | 0-3 | Amplitude modulation depth | um132_e p.25 |
| VIB check | on/off | Apply vibrato to operator | um132_e p.25 |
| EGT check | on/off | On = sustain sound, off = decay sound | um132_e p.25 |
| SUS check | on/off | Sustain on; after note length ends switches to release rate 4 | um132_e p.25 |
| KSR check | on/off | Key scale of rate | um132_e p.25 |
| AM check | on/off | Apply AM to operator | um132_e p.25 |
| LFO | 0-3 | 0 = 1.9 Hz, 1 = 4.2 Hz, 2 = 6.1 Hz, 3 = 7.2 Hz | um132_e p.26 |
| FB | 0-7 | Feedback | um132_e p.26 (range 0-7 also n_Um-j p.22) |
| ALG | 6 algorithms | Operator connection. Cannot switch to an algorithm with a different operator count than the one shown when the dialog opened. To change operator count use ALG in the Voice Library dialog (user voices) | um132_e p.26 |
| Drum Key combo | 0-127 | Actual key a drum voice sounds at. Read-only in this dialog; set in the Voice Library dialog. In P/N "invalid control" in Voice Edit dialog | um132_e p.26; p_Um101_e p.23; n_Um-j p.22 |
| Algorithm display | | Pattern picture; 1-4 are operators 1-4 | um132_e p.27 |
| ADPCM display | | Data format of ADPCM; shown only when opened from an ADPCM row | um132_e p.27 |
| Regist button | | Opens Registration dialog to store the edited voice in the application library | um132_e p.28 |

Keyboard play block (audition): on-screen keyboard (one note per click, scroll by octave), Modulation slider 0-127 (0 vibrato off, 31 = DVB depth, 63 = DVB+1, 95 = DVB+2, 127 = DVB+3), Volume slider (CC7) 3 to 127 in 32 steps, default 127, Velocity slider 3 to 127 in 32 steps, default 127 (um132_e p.28). P says steps of 4 (p_Um101_e p.25).

### 1.5 Registration dialog (store voice into library)

Opened from Regist (Voice Edit) or from Library Registration (ADPCM Edit). Initial Voice Map Entry equals the Voice Assign Map row (um132_e p.29).

| Field | SMAF | P | N | Source |
|---|---|---|---|---|
| Voice Name | up to 16 bytes | not given here (16 bytes in library rename) | | um132_e p.29; p_Um101_e p.35 |
| Bank MSB | normal 122, drum/ADPCM 123 | same | same | um132_e p.29; p_Um101_e p.26; n_Um-j p.24 |
| Bank LSB | normal 2-9 (0-1 preset); drum/ADPCM fixed 0 | text garbled: "set up 0 in a range of 1-9" for normal (preset reason); drum fixed 0 | normal 1-9 (0 preset); drum 0 | um132_e p.29; p_Um101_e p.26; n_Um-j p.24 |
| Program Change | normal 1-128; drum/ADPCM 3-10 (1-2 preset) | normal 1-128; drum 2-10 (text says "1 in the range of 2-10") | normal 1-128; drum 2-10 (1 preset) | um132_e p.30; p_Um101_e p.27; n_Um-j p.24 |
| Note | normal not needed; drum 13-91; ADPCM 0-12 and 92-127 | drum "3-84" as printed | drum 13-84 | um132_e p.30; p_Um101_e p.27; n_Um-j p.25 |

Disagreements: the P manual prints drum Note "3-84" (typo for 13-84 or 24-84 is likely but the text says 3-84); the P guideline says drum notes 24-84 (p_Gl100_e p.12) while P appendix says drum notes 13 to 91 (p_Um101_e p.52). N manual: 13-84 (n_Um-j p.25) vs N guideline 24-84 (n_Gl-j p.10). SMAF UM says 13-91 (um132_e p.30) vs SMAF guideline 13-91 (Gl100_e p.8), consistent.

### 1.6 Option dialog and SMF Filter

| Item | Meaning | Source |
|---|---|---|
| Filter Select Dialog check | When conversion from SMF fails, show a dialog offering SMF Filter instead of ending with an error. Default checked. Some errors cannot be fixed by the filter, then the filter cannot be selected | um132_e p.31 |
| Log Output check | Show Filter Log dialog after filter. In P/N selectable only if Filter Select Dialog is checked | um132_e p.31; p_Um101_e p.28; n_Um-j p.25 |
| OK / Cancel | | um132_e p.31 |

SMF Filter dialog (shown after a failed conversion when the filter is chosen):

| Control | Meaning | Source |
|---|---|---|
| Ch check boxes | Channels to keep. Initially checked with priority for drum channels, then remaining channels in channel number order within the simultaneous pronunciation limit. User may change; OK is disabled if the total exceeds the maximum pronunciation count | um132_e p.32 |
| Ch Reserve text | Channel reserve (equal to number of MA2 channels / maximum simultaneous notes) secured per channel | um132_e p.32 |
| Drum voice classification | "D" on FM drum channel, "DA" on ADPCM channel, blank for normal. Check boxes of ADPCM channels do nothing because all ADPCM channels are deleted by the filter | um132_e p.32 |
| OK / Cancel | Cancel stops filtering | um132_e p.32 |

Effects: "When SMF Filter is used, all voices are changed to FM preset voice. Therefore, all setting of FM user voice/ADPCM voice becomes invalid." (um132_e p.6). The filtered SMF can be saved with SMF Save / Save As (um132_e p.12). Filter Log dialog lists event operations and channel deletions (um132_e p.10, p.33).

### 1.7 MA2 Voice Library dialog

Opened from MA2 Voice Lib button. Edits FM voices, auditions FM and ADPCM voices (um132_e p.35).

#### Menus

| Menu item | Meaning | Source |
|---|---|---|
| File: Load Vma | Replace library voice info from a .vma chosen in Open dialog. Library state is continuously backed up in fm_temp.vma in the same folder as the exe | um132_e p.36 |
| File: Load Wav | Convert a WAV to ADPCM through the ADPCM Registration dialog; works only when an ADPCM cell is selected in the Drum tab | um132_e p.36 |
| File: Save Fm Vma | Save FM voice info to .vma (extension added) | um132_e p.36 |
| File: Save Adpcm Vma | Save ADPCM voice info to .vma | um132_e p.36 |
| File: Exit | Close the dialog | um132_e p.36 |
| Edit: Copy | Holds highlighted cells; several continuous cells allowed | um132_e p.37 |
| Edit: Paste | Pastes held cells to highlighted cell. In P/N the last cell added to the highlight is the upper left reference of the pasted area | um132_e p.37; p_Um101_e p.33; n_Um-j p.29 |
| Edit: Delete | Resets highlighted cells to default voice; user voices only | um132_e p.37 |

#### Voice map tabs

| Tab | Map | Contents | Source |
|---|---|---|---|
| Normal | Bank Select MSB 122 | Columns: Bank Select LSB 0-1 preset (0 = 2-operator GM, 1 = 4-operator GM), 2-9 user; rows: Program Change 1-128. N: only LSB 0 preset, 1-9 user | um132_e p.38, p.65; n_Um-j p.30 |
| Drum | Bank Select MSB 123 | Columns: Program Change 1-2 preset (1 = 2-op drums, 2 = 4-op drums), 3-10 user (FM drum / ADPCM); rows: Note 1-128 (0-127). N: PC 1 preset, 2-10 user | um132_e p.39, p.66; n_Um-j p.31, p.46 |

Operations in the map (um132_e p.39-44):

| Operation | How |
|---|---|
| Move cursor | Arrow keys, or click a voice name |
| Rename voice | Cursor on voice, Return/Enter, type, Return/Enter. Name limit 16 bytes. Preset voices and unassigned ADPCM voices cannot be renamed |
| Select | Shift + arrow keys, or mouse click/drag; cancel with Esc or click on an unselected voice |
| Copy and paste | Ctrl+C, move cursor, Ctrl+V; or drag and drop of the selection. Copy between Normal map and Drum map is impossible |
| Assign ADPCM | Cursor on an ADPCM cell (notes 0-12 and 92-127 of PC 3-10) then Ctrl+W, or double-click the cell. WAV must be 16 bit mono Fs 8000 or 4000 Hz |
| Column file operations | Right-click the LSB header (Normal) or PC header (Drum): sub menus LoadVma and SaveVma, split into FM and ADPCM, to read/write one column to a .vma. Same extension as whole-map files but "only the file which is saved per column can be read" and contents differ |

Voice edit block in the library: same Operator tab, LFO, FB, ALG, Drum Key (0-127, effective only when the cursor is on a user drum voice), algorithm display, ADPCM display, Keyboard play (um132_e p.45-46).

### 1.8 ADPCM Registration dialog (WAV to ADPCM)

| Field | Meaning | Source |
|---|---|---|
| 8k to 4k conversion box | Down-sample 8 kHz data to 4 kHz during ADPCM conversion | um132_e p.47 |
| Voice name text box | Name of the ADPCM voice, up to 16 bytes | um132_e p.47 |
| Input limits | WAV: 16 bit, mono, 4000 or 8000 Hz only; otherwise errors "Cannot load WAVE file. - Sampling Frequency must be 4k / 8k Hz", "Bits per sample must be 16 bit", "WAVE file must be Mono" | um132_e p.58 |
| Start | Double-click on ADPCM cell in Drum tab (PC 3 or higher), or "File Select" button of SMAF ADPCM Edit, or drop a WAV onto the ADPCM piano roll | um132_e p.47, p.50 |

### 1.9 Piano Roll dialog (SMAF only)

| Item | Meaning | Source |
|---|---|---|
| Layout | Upper part: FM voice piano roll of the voice selected in Voice Assign Map (display only, "can not be edited", used as timing guide). Lower part: ADPCM piano roll, one line per ADPCM voice with its name | um132_e p.48 |
| Scale menu | Magnification 20%, 40%, 50%, 100%, 200%, 400%. At 400% editable range up to a maximum of 1000 seconds. Default 100%; automatically 20 to 50% if the SMF is too long for 100% | um132_e p.48 |
| Drag in ADPCM area | Defines a note from start to stop; opens SMAF ADPCM Edit. Overlapping voices are shown in a different color | um132_e p.49 |
| Right-click menu | New (start = click position; stop = data length of registered voice, or TimeBase if no voice), Modify (existing note), Delete (existing note). Double-click in ADPCM area = New | um132_e p.49 |
| Drop WAV on ADPCM area | Opens ADPCM Convert dialog (same as Registration dialog); on success opens ADPCM Edit with start = drop position and stop = start + data length | um132_e p.50 |
| Restrictions | Interval from song start to first note, and from last note to song end, must be at least twice the TimeBase | um132_e p.49 |
| Status bar | Time position in msec and min:sec:msec; key (voice No for ADPCM); for a note under the pointer: start, stop, gate time | um132_e p.50 |

### 1.10 SMAF ADPCM Edit dialog (SMAF only)

Used to create ADPCM notes in a new SMAF or in an SMAF converted from an SMF (um132_e p.10).

| Field | Range / behaviour | Source |
|---|---|---|
| Library radio | Choose voice from MA2 Voice Library: Bank MSB fixed 123, Bank LSB fixed (printed as 123), Program Change 3-10, Note 0-12 and 92-127 | um132_e p.51-52 |
| SMAF ADPCM radio | Choose from voices already in the file, or load a WAV directly | um132_e p.52 |
| ADPCM name combo | Voices used in the file. Max 32 ADPCM voices usable in one file. A voice once designated from Library is registered into the combo and can be used any number of times without the 32 limit | um132_e p.52 |
| File Select button | Opens ADPCM Registration dialog | um132_e p.52 |
| Library Registration button | Opens Registration dialog to put the voice into the library | um132_e p.52 |
| Name, Format | Voice name ("No Name" when unset), format and play time ("No Data" when unset). If note play time is longer than data play time, the sound ends early | um132_e p.53 |
| Play start/stop, position view | Test play of the note (ms and slider) | um132_e p.53 |
| Start Time, Stop Time | Direct input or spin button in steps of TimeBase | um132_e p.54 |
| Gate Time | Spin in TimeBase steps; "restricted to TimeBase*16510 (msec)" | um132_e p.54 |
| Volume | 0 to 127 (per note) | um132_e p.54 |
| Setting Error Information box | Shows problems (see 4.3). OK is disabled while a problem exists | um132_e p.55 |

### 1.11 Version dialog

Shows application version; opened by Help, Version (um132_e p.34; p_Um101_e p.31; n_Um-j p.27).

---


## 1.2 ATS-MA3 (L and N editions)

**MA-3 Authoring Tool (ATS-MA3-L and ATS-MA3-N) inventory for Edifon**

Scope: ATS-MA3-L (English, v1.0.0, 2004/09/30) and ATS-MA3-N (Japanese, v1.2.0, 2004/10/21 UM, 2004/10/25 INT, GL 1.3.5 2004/05/28), the three Japanese simple manuals, the MA volume balance note, voice library documents VLF/VLP/VLW/VLD-MA3. All statements come from the text files; Japanese translated by me.

Source short names used in tags:

| Short name | File |
|---|---|
| INT-L | ATS-MA3-L_INT_100_e (Introduction Guide, L) |
| UM-L | ATS-MA3-L_UM_100_e (User's Manual, L) |
| GL-L | ATS-MA3-MLD(L)_GL_100_e (Contents Authoring Guideline, MLD (L) Edition) |
| VLF-L, VLP-L, VLW-L | VLF-MA3_e, VLP-MA3_v112_e, VLW-MA3_v110_e |
| INT-N | ATS-MA3-N_INT_120 (Japanese Introduction Guide) |
| UM-N | ATS-MA3-N_UM_120 (Japanese User's Manual) |
| GL-N | ATS-MA3-N_GL_135 (Japanese Contents Authoring Guideline, MLD edition) |
| SM-MIDI | simple manual "MIDI から MLD を作る" (MIDI to MLD) |
| SM-STM | simple manual "StreamPCM をアサインする" (assign StreamPCM) |
| SM-VOICE | simple manual "音色を変える" (change voices) |
| VOLBAL | "MA音量バランスについて-ATS" (MA-3, MA-5 volume balance, 2004/04/28) |
| VLD | VLD-MA3_v100 (Japanese only) |
| VLF-N, VLP-N, VLW-N | Japanese versions of the voice library documents |

Reading notes:
- Files not read in full: UM-N pages 63-76 (voice maps) were diffed against UM-L and found identical in content; the FM theory chapter (UM pages 63-67) was skimmed in L only. The pitch bend cent table (GL-N p.30-32) is numeric and is not reproduced.
- The documents never spell out what the letters L and N stand for. What they show: the L edition is titled "MLD (L) Edition" and its help URL is the English smaf-yamaha.com page (read: UM-L p.22); the N edition describes its output as "MLD (Melody Format for N)" (read: INT-N p.5), its help URL path contains "tools/nec" (read: UM-N p.22), and GL-N and VOLBAL name N-series handset models (N2051, N504i, N505i, N252i, N900i, N506i) (read: GL-N p.10, p.39; VOLBAL p.4-5). So N appears to mean a carrier/handset-specific MLD flavour; this is an inference, not a statement of the documents.
- "SMAF" appears in these documents only in VOLBAL (SMAF/MA-3, SMAF/MA-5) and in a few leftover strings of the UM ("Can not open MA1 (SMF) file", "SMAF" in the Warning column) (read: VOLBAL p.3; UM-N p.77, p.81). The tool itself outputs MLD (*.mld), not MMF/SMAF.
- The simple manuals are generic text shared with the MA-5 authoring tool: they say "MA-5 オーサリングツール" and mention *.sm5, *.vm5, VLA-MA5, VLH-MA5(J), HV (read: SM-VOICE p.4-6; SM-STM p.3). They are marked below as MA-5 content where they go beyond MA-3.


### 1.1 What the tool is

| Item | Statement | Source |
|---|---|---|
| Purpose | Application for authoring, correcting and verifying contents for mobile phones; converts SMF to MLD (*.mld), edits voices, edits management information, checks sound on an emulator | (read: UM-L p.2), (read: UM-N p.2) |
| OS | Windows 2000, Windows XP | (read: UM-L p.2) |
| Recommended PC | Pentium/Celeron or compatible, 400 MHz or more; 64 MB RAM or more; 40 MB disk or more | (read: UM-L p.2) |
| Emulator | MA-3 Emulator is software emulating the Yamaha mobile synthesizer LSI MA-3, installed together with the tool, sounds through the PC speaker | (read: INT-L p.4) |
| Sequencer independence | Separate application used with any general MIDI sequencer; sequence editing is done in the user's sequencer, the tool does voices and management information; to hear the SMF in the sequencer a separate MIDI sound source is needed | (read: INT-L p.5) |
| Real-time voice editing | Voice change takes effect in real time while reading the SMF in the event viewer | (read: UM-L p.7) |
| Event viewer | SMF shown as event list or piano roll; piano roll follows playback; music information editable | (read: UM-L p.7) |
| Stream PCM pasting | Reads a Stream PCM file for playback synchronous with the channel sequence and assigns it | (read: UM-L p.7) |
| Synthesis | FM synthesizer and PCM (wavetable) synthesizer | (read: UM-L p.7) |
| Installer | setup.exe, wizard: Setup Wizard, Select Installation Folder, Confirm Installation, Installation Complete; creates desktop shortcut ATS-MA3-L (L) or ATS-MA3-N (N) | (read: UM-L p.9), (read: UM-N p.9) |
| Installer help stubs | AT_Manual_c/e/k.txt in the N installer folder are literally a dummy: "This file is a dummy on-line help file. When you release an authoring tool, you must change to the newest manual" | (read: AT_Manual_e.txt N p.1) |
| Single instance | Starting it twice gives an error "Application is already running" | (read: UM-L p.78) |
| Config file | MA3_AT.ini must exist next to the app and have valid parameters, otherwise startup error | (read: UM-L p.78) |

### 1.2 Package contents

| Item | Meaning | Source |
|---|---|---|
| Doc/UM, GL, INT | User's Manual, Contents Authoring Guideline, Introduction Guide | (read: INT-L p.3) |
| Installer/Setup.exe | setup | (read: INT-L p.3) |
| VoiceLibrary | VLF-MA3 (FM voice library), VLP-MA3 (PCM voice library), VLW-MA3 (World or Ethnic library); N adds VLD-MA3 (Decorator library) | (read: INT-L p.3), (read: INT-N p.4, p.7) |
| Sample/Normal Music | Music_sample.MID and Music_sample.mld | (read: INT-L p.3) |
| Sample/Stream PCM | StreamPCM_sample.MID/.mld, drop.aif, Ha.aif, hen.aif, WaveID List.txt | (read: INT-L p.3) |
| Sample/Wavetable | Wavetable sample.MID/.mld, drop1.aif, Wavetable_e.txt | (read: INT-L p.3) |
| N extras | Doc folder has three simple manuals (MIDI から MLD を作る, 音色を変える, StreamPCM をアサインする); installer folder named Ma3AT in the N guide | (read: INT-N p.4) |

### 1.3 Synthesizer modes (Preference)

| Mode | Contents | Source |
|---|---|---|
| FM16 | Up to 16 FM tones (4-operator; 2-op and 4-op can be mixed, per GL-N) + 8 PCM tones = 24 | (read: GL-L p.6), (read: GL-N p.7) |
| FM32 | Up to 32 FM tones (all 2-operator) + 8 PCM tones = 40 | (read: GL-L p.6), (read: GL-N p.7) |
| Stream PCM | Up to 2 simultaneous in both modes | (read: UM-L p.46) |
| Mode change | Impossible while a song is loaded; close the song, then change | (read: UM-L p.26) |
| Default voices | FM16: default FM voices for Bank MSB 124/125 are all 4-operator; FM32: all 2-operator | (read: GL-L p.6) |
| In FM32, algorithm | Voice must use a 2-op algorithm, set ALG to 0 or 1, otherwise it does not sound correctly | (read: UM-L p.54) |
| Error when 4-op meets FM32 | "Can not assign 4-operator on GM1 mode" when importing/pasting a 4-op voice in FM32 (the message text says GM1 mode, apparently an old name for FM32) | (read: UM-L p.77, p.80) |

### 1.4 Menu bar

#### 1.4.1 File menu (10 commands, same in L and N)

| # | Command | What it does | Shortcut | Source |
|---|---|---|---|---|
| 1 | Open (Add File List)... | Opens/adds an MLD file (*.mld) to the File List | Ctrl+O | (read: UM-L p.18, p.84) |
| 2 | Close | Closes the SMF (*.mid) | | (read: UM-L p.18) |
| 3 | Save | Saves MLD (*.mld) | Ctrl+S | (read: UM-L p.18, p.84) |
| 4 | Save As | Saves MLD under another name (*.mld) | | (read: UM-L p.18) |
| 5 | Import From SMF | Reads an SMF (*.mid), Format 0 or 1 | Ctrl+L | (read: UM-L p.18, p.25, p.84) |
| 6 | Reload from SMF | Re-reads the SMF (used with sequencer round trip) | Ctrl+R | (read: UM-L p.15, p.84) |
| 7 | Open MA-3 Voice File | Opens voice list file (*.vm3), all voices | | (read: UM-L p.18, p.52) |
| 8 | Save MA-3 Voice File | Saves voice list file (*.vm3), all voices | | (read: UM-L p.18, p.51) |
| 9 | Import Voice List (MA-2) | Reads an MA-2 voice list (*.vma) | | (read: UM-L p.18-19) |
| 10 | Exit | Quits the tool | Alt+F4 | (read: UM-L p.18, p.83) |

Import Voice List (MA-2) details: Open dialog, then choose the target voice banks with check boxes in the dialog's Option area. MA-2 Normal Bank voices go into user normal banks 1 to 9 (up to 9 banks); Drum Bank voices into user drum banks 1 to 8 (up to 8 banks). To pick a greyed-out bank, remove the check from the bank already set first. Parameter types differ slightly between MA-2 and MA-3, so voice parameters must be re-set afterwards as needed (read: UM-L p.19).

#### 1.4.2 Edit menu

| Command | What it does | Shortcut | Source |
|---|---|---|---|
| Undo | Cancels the last voice copy operation | Ctrl+Z | (read: UM-L p.20, p.84) |
| Redo | Repeats the previous process | Ctrl+Y | (read: UM-L p.20, p.84) |
| Copy | Copies selection (greyed when nothing selected) | Ctrl+C | (read: UM-L p.20) |
| Paste | Pastes copied contents | Ctrl+V | (read: UM-L p.20) |
| Import from Voice List... | Block import of voices from Voice List to Voice Assign Map | | (read: UM-L p.20) |
| Export to Voice List... | Block export from Voice Assign Map to Voice List | | (read: UM-L p.20) |

Undo/Redo apply to voice copy and paste only (read: UM-L p.13, p.25 "Voice data paste is undone").

#### 1.4.3 View menu: show or hide bars

Control Bar, Volume Bar, Report Bar, Tool Bar, Status Bar, Density Report Bar, Preference Bar (read: UM-L p.20). Each toggled with a check mark (read: UM-L p.16).

#### 1.4.4 Window menu

Cascade, Title (tile), Arrange Icons, Voice Assign Map, Stream PCM Assign Map, Voice List, Mixer, Event Density, Edit Information, Velocity Change, File Access Log, File List, and a list of open windows (read: UM-L p.21). Windows are MDI child windows inside the application window (read: UM-L p.16).

#### 1.4.5 Option menu

| Command | Meaning | Source |
|---|---|---|
| Preference | Opens the Preference dialog | (read: UM-L p.22) |
| Reset | "This function is not available" in the L manual; a confirmation text exists "Send MA-3 Native Reset Message?" | (read: UM-L p.22, p.82) |
| DVA Checker | Opens the maximum polyphony checker | (read: UM-L p.22) |

#### 1.4.6 Help menu

Authoring Tool Help (opens the user's manual), about MA-3 Authoring Tool, MLD Official Website (URL: L http://smaf-yamaha.com/what/other4.html; N http://smaf-yamaha.com/jp/tools/nec/tools.html) (read: UM-L p.22; UM-N p.22).

### 1.5 Bars on the application window

| Bar | Content | Source |
|---|---|---|
| Control Bar | Rewind, Stop, Play, Repeat (Rp), Playback Position Indicator (ms, can type a value), Phrase List (PL, mode Overall or Partial, Partial plays the section between markers), TimeBase (TB, shown as ms per tick), Tempo Control (TC, 70 percent to 130 percent of the data tempo), Key Control (KC, +12 to -12; only channels using Normal bank voices follow it, Drum bank channels do not) | (read: UM-L p.23) |
| Note on Control Bar | Repeat, phrase list mode, tempo control and key control act only inside the tool and are not written to the MLD | (read: UM-L p.23) |
| Volume Bar | MV (Master Volume): shows the maximum master volume in the song; if the SMF has none it is automatically 100. Warning: always put a master volume in the SMF or sequencer and tool volumes will differ | (read: UM-L p.23) |
| Report Bar | RS (RAM Size) in bytes, recalculated at: Voice Edit OK, SMF import, SMF reload, voice paste to Voice Assign Map, import from Voice List, Preference OK, Reserve change in Piano Roll/Stream PCM Edit View | (read: UM-L p.24) |
| Tool Bar | Open, Import from SMF, Reload from SMF, Save, Undo, Redo, Copy, Paste, Voice List, Mixer, Information, Help, Voice Assign Map, Import from Voice List, Export to Voice List, Stream PCM Assign Map | (read: UM-L p.25) |
| Preference Bar | Mode FM16 or FM32 (same as Preference) | (read: UM-L p.26) |
| Density Report Bar | AD (average density, byte/s, one note counts as 6 bytes), MD (max density, byte/s), MDP (position of max density, ms) | (read: UM-L p.26) |
| Status Bar | Hint text ("Ready"), TL (total length: actual playing time from Start point to Stop point, ms, and end position as tick count), SZ (size of the MLD when saved or read) | (read: UM-L p.27) |
| Title bar and system menu | Standard window controls (Restore, Move, Size, Minimize, Maximize, Close Ctrl+F4, Next Ctrl+F6) | (read: UM-L p.17) |

### 1.6 Windows

#### 1.6.1 File List Window
Lists loaded MLD files (File Name, File Path). With a list entry selected, pressing Play does a simple playback (UM-L: "Simple playback"; UM-N: "DirectPlay") (read: UM-L p.28; UM-N p.28). The UM-N revision table says the DirectPlay function was removed from the tool in 1.2.0 (read: UM-N p.6), so the N text is internally inconsistent here.

#### 1.6.2 Score Window (per channel overview of the loaded SMF or MLD)

| Column | Meaning | Source |
|---|---|---|
| Piano Roll / Event List buttons | Open those views | (read: UM-L p.29) |
| CH | Channel number | (read: UM-L p.29) |
| KS (Key Control Status) | Check = key control applied to this channel; default "--" means Normal-bank channels follow key control and Drum-bank channels do not | (read: UM-L p.29) |
| VS (Vibration Status) N only | Check = vibration motor is driven in sync with this channel | (read: UM-N p.29) |
| LED N only | Check = LED is driven in sync with this channel | (read: UM-N p.29) |
| Ctyp (Channel Type) | Click cycles No-C, Melo, No-M, Ryh | (read: UM-L p.29) |
| Mute | Mutes channel; not written to the MLD | (read: UM-L p.29) |
| C (Change flag) | Blue circle if any voice in the channel differs from the Voice List voice with the same bank and program number | (read: UM-L p.29) |
| BM, BL, Pch | Bank select MSB, LSB, program change of the first voice | (read: UM-L p.29) |
| Name | Voice name of the first voice; double-click opens Voice Edit (not possible for built-in ROM voices) | (read: UM-L p.29) |
| STM row (simple manual) | Checkboxes VS, LED, Mute on the Stream PCM row of the Score Window (MA-5 manual text) | (read: SM-STM p.2) |

The meaning of the Ctyp codes No-C, Melo, No-M, Ryh is not explained in any of the files read. Not defined: Ctyp is described only as "Channel Type" in UM-L p.29. (Likely: no category, melody, no melody, rhythm; this is a guess.)

#### 1.6.3 Piano Roll Window

| Element | Meaning | Source |
|---|---|---|
| Pitch scale, Ch1 to Ch16 and All tabs | Part selection; scroll buttons for tabs | (read: UM-L p.30) |
| Zoom buttons | Horizontal and vertical zoom in/out | (read: UM-L p.30) |
| Note bar | Pitch and gate time of each note | (read: UM-L p.30) |
| Controller display | Control changes and pitch bend of the part | (read: UM-L p.30) |
| Stream PCM Edit View | Where Stream PCM is placed (see 1.6.8, Part 2) | (read: UM-L p.30-31) |
| Stream PCM Edit View: Ch | Channel which receives Stream PCM events; initially the lowest-numbered channel without events | (read: UM-L p.31) |
| Stream PCM Reserve button | Sets reserved Stream PCM voices; changes RAM use | (read: UM-L p.31) |
| Track colours | Mono = yellow-green; stereo audio bar = orange; event exists but no wave assigned = grey | (read: UM-L p.31) |
| Stream track edits | Double-click: velocity conversion (N simple manual: Audio Edit dialog, default velocity 100); right-click: delete (cannot be undone, per simple manual); drag: move; drag ends: change length; drag between the two STM lanes: change lane | (read: UM-L p.31; SM-STM p.4) |

#### 1.6.4 Event List Window
Tabs Ch1 to Ch16, Stream PCM, All. Columns Tick, Ch, Type, Value1 (note number / data value / pitch bend value / WaveID), Value2 (gate time of note or Stream PCM), Value3 (velocity of note or Stream PCM) (read: UM-L p.32). The event list is a viewer; no edit operations are described.

#### 1.6.5 Voice List Window
Voice map by bank (Normal and Drum tabs). Columns: Bank M (MSB), Bank L (LSB; for drums shows Pch#), Pch# (voice number; for drums Note#), Instrument (name; double-click opens Voice Edit), Type (F4 = 4 operators, F2 = 2 operators, P = PCM) (read: UM-L p.33). When an SMF is loaded, the matching Voice List voices are assigned as MLD voices (read: UM-L p.33). Right click on Bank M: Import from Bank Voice..., Export to Bank Voice (read: UM-L p.34).
Note: UM-L p.34 table text has the labels inverted ("Import from Bank Voice: Saves voice by Bank unit"); the procedures in p.51-52 show the correct directions. UM-N p.35 has them right.

#### 1.6.6 Voice Assign Map
Shows voices used per channel, tabs ALL and Ch1 to Ch16. Maximum 128 voices over all channels; data using more than 128 voices cannot be read (read: UM-L p.35). Columns: Vo. (count), C (change flag), Bank M, Bank L, Pch, Note, Name, Type, WaveID (PCM RAM voices; ROM drum waveform shows RM0 to RM6), TS[B] (total RAM size of the voice in bytes). N adds columns WS15, WS23, WS31 showing "Used" when an FM voice uses user waveform 15, 23 or 31 (read: UM-N p.36). Voices using built-in ROM are shown in blue (read: UM-L p.35). Right-click menu: Paste Voice List (browse the Voice List and pick a voice), Copy, Paste (read: UM-L p.36); and Import from Voice List, Export to Voice List, Undo, Redo (read: UM-L p.37).

#### 1.6.7 Voice assignment operations

| Operation | How | Source |
|---|---|---|
| Block import | Voice List to Voice Assign Map, same bank position, effective after loading a voice file | (read: UM-L p.50) |
| Block export | Voice Assign Map to Voice List, same bank position, effective when taking voices out of an MLD | (read: UM-L p.50) |
| Single | Copy in Voice List, Paste in Voice Assign Map (or Paste Voice List menu) | (read: UM-L p.51) |
| Preloading | If the voice file is loaded before the SMF, voices for matching Bank Select and Pch are assigned automatically on SMF import | (read: SM-VOICE p.1) |
| Save all | File, Save MA-3 Voice File (*.vm3) | (read: UM-L p.51) |
| Save one bank | Right-click Bank MSB column, Export to Bank Voice, *.vm3 | (read: UM-L p.51) |
| Load all / bank | Open MA-3 Voice File; Import from Bank Voice (bank type must match, else error "Bank Number is different from selected bank") | (read: UM-L p.52, p.77) |
| N: Send Bank Voice Message | Voice List popup (SM-VOICE) sends all registered voices to the emulator; confirmation texts: Normal "total 128 voice", Drum "total 79 voice, Note 13-91" | (read: SM-VOICE p.2; UM-N p.82) |

#### 1.6.8 Stream PCM Assign Map

| Item | Meaning | Source |
|---|---|---|
| Columns | WaveID (corresponds to note number), Fs, Note (0 to 12 and 92 to 110), Wave Type, Pan (double-click opens Stream PCM Wave Panpot dialog), Size | (read: UM-L p.37) |
| Capacity | Up to 32 waves registered, 2 sounds at once (a stereo wave counts as one voice) | (read: UM-L p.37) |
| New / Delete | Right-click in the map, New opens a file dialog | (read: UM-L p.39) |
| Export to Stream PCM File | Saves all waves of the map to a StreamPCM file, extension .sm3 | (read: UM-L p.40) |
| Import from Stream PCM File | Loads such a file; asks for confirmation "Overwriting Stream PCM Assign Map. Export to Stream PCM File?" | (read: UM-L p.40, p.82) |
| Accepted files (UM-L) | 16 bit, 4 kHz to 16 kHz, AIFF or WAVE, monophonic, compressed to 4 bit ADPCM; stereo cannot be registered | (read: UM-L p.38) |
| Accepted files (SM-STM, MA-5 manual) | 16 bit mono and 16 bit stereo, 4 kHz to 16 kHz, both to 4 bit ADPCM; other WAVE gives an error | (read: SM-STM p.1) |
| Wave panpot | Dialog sets pan per wave; SysEx semantics in GL (Clear, PanOFF) | (read: UM-L p.39) |


#### 1.6.9 Mixer
Per channel: Bank MSB, Bank LSB, Prg, Mute, Solo, Vol (display). Balance cannot be changed during playback. Mute and Solo are not written to the MLD (read: UM-L p.41). The simple manual (MA-5 text) says the volume balance can be adjusted in the Mixer (read: SM-MIDI p.3).

#### 1.6.10 Event Density window
Shows event density per unit time converted to MIDI bytes, as a graph with axis "Event Density [byte/s]" and "Measure/Time [Sec]". After SMF import the horizontal axis is measures (beat units); after opening an MLD it is seconds (read: UM-L p.42). The unit width comes from Preference (Event Dens. Width). Use it to find where to cut events when a density error appears (read: UM-L p.27).

#### 1.6.11 Velocity Change dialog

| Field | Values | Meaning | Source |
|---|---|---|---|
| Channel | 1 to 16, STM (Stream PCM); N also ALL (all note events) | Which channel to change | (read: UM-L p.42; UM-N p.43) |
| Rate [%] | 50 to 200 | Change rate of velocity; after typing a value press Enter | (read: UM-L p.42) |
| Curve | "20logto40log", "40logto20log" | Converts velocity between the 20 log curve (MA-3 style) and the 40 log curve (MA-5 style) | (read: UM-L p.42; VOLBAL p.6, p.8) |

#### 1.6.12 Edit Information dialog (management information, written into the MLD header)

| Field | L edition | N edition | Source |
|---|---|---|---|
| Distribute | Sets allow or prohibit of re-distribution | allow or prohibit | (read: UM-L p.43; UM-N p.44) |
| MLD Version | Display only | Display only | (read: UM-L p.43) |
| Code Type | UTF-8 (convert and output) or ANSI (output without conversion) | Shift-JIS, UCS-2 or UTF-8 | (read: UM-L p.43; UM-N p.44) |
| Song Title | Up to 50 half-width characters | same | (read: UM-L p.43) |
| Date Created | 8 half-width digits, example 20040115 (L) / 20030115 (N) | same | (read: UM-L p.43; UM-N p.44) |
| Copyright | Up to 255 half-width characters | same | (read: UM-L p.43) |
| Copyright Management Information | Up to 255 half-width characters | same | (read: UM-L p.43) |
| Data Management Information | Up to 255 half-width characters; the lyric writer's name can be entered here | same | (read: UM-L p.43) |

Not present in these documents: a separate artist, composer, lyricist, or protection or "contents" flags beyond Distribute. Composer and song name can also come from the SMF text meta event (XF Information Header) in the N guideline, see 3.x (read: GL-N p.21, p.28-29). The tool's field list does not show a Composer field, so this route is the only one shown for a composer name.

#### 1.6.13 File Access Log
Lists every file operation and its path; content stays until the application exits (read: UM-L p.44).

#### 1.6.14 Preference dialog

| Setting | Values | Meaning | Source |
|---|---|---|---|
| Mode Setting | FM16, FM32 | Synthesizer mode; only changeable with no song loaded | (read: UM-L p.45) |
| Output Format | display only | | (read: UM-L p.45) |
| Event Dens. Width | 0.1, 0.2, 0.5, 1.0, 1.5, 2.0 s | Reference unit time for event density; density byte/s = Density / Width | (read: UM-L p.45) |
| Pch Origin | 0 or 1 | Whether program numbers are displayed starting at 0 or 1 | (read: UM-L p.45) |
| Note Origin | A3 or A4 for 440 Hz | Display only for EventList and PianoRoll; sounding pitch unchanged | (read: UM-L p.45) |
| Default Directory | folder | Default folder for reading files | (read: UM-L p.45) |

Stream PCM Reserve was removed from the Preference dialog in N 1.2.0 and moved to the Piano Roll Stream PCM Edit View (read: UM-N p.6). The revision list shows a "Preference bar" and "Density report bar" were added in 1.2.0 (read: UM-N p.6).

#### 1.6.15 DVA Checker (maximum polyphony checker)

| Element | Meaning | Source |
|---|---|---|
| Mode: Check over the Max voice | Check button reports where the polyphony of mode FM32 and FM16 is exceeded and how many voices; Time, FM, PCM columns only filled when result is Over | (read: UM-L p.47) |
| Mode: Check the Max Voice Number of Sequence | Reports the position and number of the highest simultaneous voices, Time/FM/PCM always filled | (read: UM-L p.47) |
| Output file | Writes DVAChecker_result.txt into the tool's install folder | (read: UM-L p.47) |
| Result | O.K. or Over | (read: UM-L p.47) |

#### 1.6.16 Keyboard shortcuts

Common: Esc cancel edit, Del delete selected event, Ctrl+F4 close editing window, Ctrl+F6 or Tab switch window, Alt+Tab, Alt+Space, Alt+Hyphen, Alt+F4; Alt+letter menu access; Space = Play/Stop; File menu Ctrl+O/S/L/R; Edit menu Ctrl+C/V/Z/Y (read: UM-L p.83-84).

### 1.7 Voice Edit

#### 1.7.1 Voice banks (what can be edited)

| Voice type | Bank MSB | Bank LSB | Program | Edit | Source |
|---|---|---|---|---|---|
| Normal preset | 124 | 0 | 0 to 127 | No | (read: UM-L p.49) |
| Normal user | 124 | 1 to 9 | 0 to 127 | Yes | (read: UM-L p.49) |
| Drum preset (mixed with PCM) | 125 | 0 | 13 to 91 | No | (read: UM-L p.49) |
| Drum preset (FM only) | 125 | 1 | 13 to 91 | No | (read: UM-L p.49) |
| Drum user | 125 | 2 to 9 | 13 to 91 | Yes | (read: UM-L p.49) |
| N edition user definition | Normal MSB 122/124, LSB 1 to 9; Drum MSB 123/125, LSB 0, Pch 2 to 9 | | | | (read: SM-MIDI p.3) |
| MSB 122, 123 | The N documents also accept 122 (as Normal) and 123 (as Drum/Stream PCM) | | | | (read: GL-N p.13) |

DISAGREEMENT: UM p.49 lists the drum banks by LSB (0, 1, 2-9) with "Program Change 13 to 91" (clearly note numbers), while GL (both editions) says the drum set is selected by Program Change 0 to 9 at LSB 0 (Pch 0 = Default Drum1, 1 = Default Drum2, 2 = User Drum, 3 to 9 user voice) (read: GL-L p.10-11; GL-N p.12-13) and SM-MIDI agrees with GL (LSB 0, Pch 2 to 9 are user drum). The UM table is the odd one out.

Bank-select interpretation (Table 4): MSB 124 or 122 = Normal; LSB 0 default melody, 1 to 9 user melody, 10 to 127 replaced by user melody; MSB 123 or 125 = Drum/Stream PCM, Bank LSB is read as 0 whatever it is; MSB 0 to 121 and 126, 127 depend on the channel: replaced by User-Melody except channel 10, which is replaced by User-Drum1 (read: GL-L p.11; GL-N p.13). SM-MIDI table (N): unspecified bank on channel 10 is replaced by MSB 125, LSB 0, Pch 2; on other channels by MSB 124, LSB 1; for drum banks an unspecified Pch is replaced by Pch 2 (read: SM-MIDI p.1). Also the table marks LSB columns as preset, user and ROM voice, but the row mapping of the ROM column is not readable in the text (not determined).

#### 1.7.2 FM Voice Edit window (double-click a user voice name)

Header and monitor fields:

| # | Field | Values | Meaning | Source |
|---|---|---|---|---|
| 1 | Bank MSB | display | cannot be changed here | (read: UM-L p.53) |
| 2 | Bank LSB | display | | (read: UM-L p.53) |
| 3 | Pch | number | program change of the edited voice, changeable | (read: UM-L p.53) |
| 4 | LFO | 0 to 3 = 1.8, 4.0, 5.9, 7.0 Hz | LFO frequency per voice | (read: UM-L p.53) |
| 5 | Panpot | 0 to 31 (centre 15) | per-voice pan; smaller = left | (read: UM-L p.53) |
| 6 | PE | check | Pan Enable: ignores control-change pan, uses voice panpot | (read: UM-L p.53) |
| 7 | DrumKey | | drum voice only; changes the key the voice really plays | (read: UM-L p.53) |
| 8 | Operator 1 to 4 tabs | | 1-2 or 1-4 shown by algorithm; right-click tab: Copy/Paste operator | (read: UM-L p.53) |
| 9 | Voice No. | | number in Voice Assign Map | (read: UM-L p.53) |
| 10 | Note | | note number of drum voice | (read: UM-L p.53) |
| 11 | Voice Name | text | name (invalid name gives an error on OK) | (read: UM-L p.53, p.80) |
| 12 | Before the Change | switch | listen to voice before editing, press again to return | (read: UM-L p.53) |
| 13 | ALG | algorithms 1 to 4 (figure), "seven types of rows" in the theory chapter | sets 2-op or 4-op | (read: UM-L p.54, p.66) |
| 14 | Op OFF | buttons 1 to 4 | mutes an operator output | (read: UM-L p.54) |

Per operator:

| # | Parameter | Values given in text | Meaning | Source |
|---|---|---|---|---|
| 15 | MULTI | 0=x1/2, 1=x1, 2=x2, 3=x3 ... 9=x9, 10 and 11 = x10, 12 and 13 = x12, 14 and 15 = x15 | frequency multiplier | (read: UM-L p.54) |
| 16 | DT | 0 and 4 = standard; 1 to 3 up; 5 to 7 down (5,6,7 larger deviation, the L text says "upwards" twice but the N text says 5 to 7 shifts down) | detune; scales with MULTI | (read: UM-L p.54; UM-N p.54) |
| 17 | AR | -96 dB to 0 dB time; range of slider not stated | attack rate | (read: UM-L p.55) |
| 18 | DR | | decay to SL | (read: UM-L p.55) |
| 19 | SR | 0 = sustain level held | sustain rate | (read: UM-L p.55) |
| 20 | RR | ignored when SUS is checked | release to -96 dB | (read: UM-L p.55) |
| 21 | SL | | sustain level | (read: UM-L p.55) |
| 22 | TL | | total level | (read: UM-L p.55) |
| 23 | KSL | 0 = 0, 1 = 3.0 dB/oct, 2 = 1.5 dB/oct, 3 = 6.0 dB/oct | level scaling | (read: UM-L p.55) |
| 24 | DAM | 0 to 3 = 1.3, 2.8, 5.8, 11.8 dB | AM depth | (read: UM-L p.55) |
| 25 | DVB | 0 to 3 = 3.4, 6.7, 13.5, 26.8 cent | vibrato depth | (read: UM-L p.55) |
| 26 | FB | 0 to 7 = 0, pi/16, pi/8, pi/4, pi/2, pi, 2pi, 4pi | feedback, modulator-side operator | (read: UM-L p.55) |
| 27 | WS | 29 types (N: 0 to 31 where 15, 23, 31 are user waves) | operator waveform | (read: UM-L p.55; UM-N p.55-56) |
| 28 | XOF | check | ignore key-off | (read: UM-L p.55) |
| 29 | SUS | check | needed for Hold 1 (damper) to work; SR continues after key off | (read: UM-L p.55) |
| 30 | KSR | check | rate key scale on (the text says it enables KSL; likely a text slip) | (read: UM-L p.55) |
| 31 | EAM | check | enables DAM | (read: UM-L p.55) |
| 32 | EVB | check | enables DVB; must be on for MIDI modulation to act | (read: UM-L p.55) |
| 33 N | WS15/23/31 user waves | Load button | takes 1024 samples from a 16 bit mono sound file (WAVE, AIFF) into basic waveform 15, 23 or 31; Clear clears; stored in SRAM | (read: UM-N p.55-56) |

Keyboard monitor: click keys to hear the voice; MV (master volume) and Velocity for monitoring; N also GT [sec] (gate time); scroll buttons shift the range; for drum voices only the edited note key sounds, and the DrumKey Assign switch makes all keys sound (pitch shifted) so the user can find the preferred DrumKey (read: UM-L p.56-57; UM-N p.56-57).

RAM cost of FM: voice parameters 16 byte (2-op) or 30 byte (4-op) per voice, and 2048 byte for each FM basic waveform registered (read: UM-L p.24). Not defined in text: exact numeric ranges (0 to 15, 0 to 63 etc.) of AR, DR, SR, RR, SL, TL.

#### 1.7.3 PCM Voice Edit window

| Field | Values | Meaning | Source |
|---|---|---|---|
| Bank MSB/LSB, Pch, LFO, Panpot (0 to 31), Voice No., Note, Voice Name | as FM | | (read: UM-L p.58) |
| Load Wave File | AIFF or WAVE, 16 bit mono (encoded to 4 bit ADPCM or 8 bit PCM) or 8 bit mono (encoded to 8 bit PCM), sampling frequency up to 48 kHz; stereo rejected; loaded wave is assigned to key note 60 (C) | read PCM wave | (read: UM-L p.59) |
| Detach Wave File | | deletes the loaded wave | (read: UM-L p.59) |
| AR | -48 dB to 0 dB | attack (note PCM differs from FM, which uses -96 dB) | (read: UM-L p.59) |
| DR, SR, RR, SL, TL, DAM, DVB, XOF, SUS, EAM, EVB, PE | as FM | | (read: UM-L p.59-60) |
| RM | check | ROM or RAM waveform; ROM = pick one of 7 ROM waveforms by Wave ID (drum waves 0 Bass Drum, 1 Snare Drum, 2 Tom Tom, 3 Hi-Hat Closed, 4 Hi-Hat Open, 5 Ride Cymbal, 6 Crash Cymbal per UM-L p.76); RAM = loaded file. Turning RM on with a file loaded asks "Sound file will be detached automatically" | (read: UM-L p.60, p.76, p.82) |
| Wave ID | | management number of the stored PCM waveforms (several can be held) | (read: UM-L p.60) |
| Fs | Hz; 0 = no sound | frequency when C key (note 60) is played; changing it changes pitch; use the recommended Fs list | (read: UM-L p.60) |
| Wave Name | | name of waveform | (read: UM-L p.60) |
| LP | sample number | loop point; also shows wave height at LP (4 bit ADPCM: loop point; 8 bit PCM: loop point + 1) | (read: UM-L p.60) |
| EP | sample number | end point and loop end; wave height shown at (4 bit ADPCM: end point - 1; 8 bit PCM: end point) | (read: UM-L p.60) |
| Keyboard monitor | MV, Velocity, N: GT | as FM | (read: UM-L p.60-61; UM-N p.60) |

Fs note: the N version states "The value 0 means no sound" and "For MIDI modulation EVB must be on" (read: UM-N p.60). Loaded wave RAM cost: size of data part (plus 1 if odd), 14 byte per PCM voice (read: UM-L p.24).

LP/EP automatic adjustment (when opening PCM Voice Edit with unfixed values): message "Automatically operated - Loop and/or End Point adjusted according to PCM mode", examples for 2000 samples. 4 bit ADPCM: if loop and end both >= samples then both = samples - 1 (LP 2000/EP 2000 becomes 1999/1999); only LP out of range then LP = EP; only EP out of range then EP = samples - 1. 8 bit PCM: both >= samples - 1 then both = samples - 2 (2000/2000 becomes 1998/1998); LP only: LP = EP; EP only: EP = samples - 1 (LP1500/EP2001 becomes 1500/1999) (read: UM-L p.62).

OK button checks (cause of the "Can not close Voice Edit" errors): loop and end point range; EG check for one-shot waves (see Part 3.6) (read: GL-L p.27; UM-L p.80).

### 1.8 Voice maps shipped with the tool (native defaults)

- Normal voice map: 128 GM-order program names for preset bank (124/0), user banks 124/1 to 124/9 are "User, assignable (F2, F4 or P)" (read: UM-L p.68-71). FM16 default voices are F4, FM32 default voices F2.
- Programs 115 to 127 (WoodBlo, TaikoDrm, MelodTom, Syn.Drum, RevCymb, then Seashore, Tweet, Telphone, Helicptr, Applause, Gunshot; asterisks are printed on 115 to 119 and 122 to 127) are "treated as drum voice by key control judging", i.e. not transposed by Key Control. Footnotes give a pitch step per semitone: 50 cent (WoodBlo with #69 = F#4, TaikoDrm #69 = A2, MelodTom #69 = C#4, Syn.Drum, RevCymb), 20 cent (Seashore, Gunshot), 5 cent (Tweet, Applause), 10 cent (Telphone, Helicptr) (read: UM-L p.69). FretNoiz and BrthNoiz carry no asterisk in the printed map.
- Drum maps: Note 24 to 84 named drum instruments; in FM16 the default kit uses PCM (P) for kick, snares, toms, hi-hats and cymbals and F4 for the rest, preset kit 1 (125/1) is all FM (F4/F2) (read: UM-L p.72-73). Notes marked @ react to key off. Exclusive groups: Key 42/44/46, 71/72, 73/74, 78/79, 80/81 (read: UM-L p.72).
- Built-in ROM mode: "MA-3 GM Level1 Normal Voice MAP (built-in ROM Mode)" 128 voices, all F2, listed under bank MSB 0 / LSB 0 and 1-127; ROM drums under MSB 0 (read: UM-L p.74-75). Voices from ROM cannot be opened in Voice Edit.

### 1.9 Differences between the L and N editions (as the documents show)

| Topic | L (English, 1.0.0) | N (Japanese, 1.2.0 UM / 1.3.5 GL) | Source |
|---|---|---|---|
| Output | MLD (L) | MLD for N (Melody Format for N) | (read: GL-L p.1; INT-N p.5) |
| Shortcut icon | ATS-MA3-L | ATS-MA3-N | (read: UM-L p.9; UM-N p.9) |
| Help URL | smaf-yamaha.com/what/other4.html | smaf-yamaha.com/jp/tools/nec/tools.html | (read: UM-L p.22; UM-N p.22) |
| Libraries | VLF, VLP, VLW | plus VLD-MA3 | (read: INT-N p.4) |
| Score Window VS and LED columns | absent | present | (read: UM-L p.29; UM-N p.29) |
| Channel status meta (VS/LED) | absent | FF 7F 14 43 02 00 04 + 16 bytes | (read: GL-N p.23) |
| Code Type | UTF-8, ANSI | Shift-JIS, UCS-2, UTF-8 | (read: UM-L p.43; UM-N p.44) |
| User FM waveforms | no mention | WS15/23/31 loadable (1024 samples) | (read: UM-N p.55) |
| Keyboard monitor gate time (GT) | absent | present | (read: UM-N p.56) |
| Velocity Change channel list | 1 to 16, STM | 1 to 16, STM, ALL | (read: UM-L p.42; UM-N p.43) |
| Stream pair SysEx, user event SysEx, text meta, ignored CC list | absent | present | (read: GL-N p.18-26) |
| Note-on range text | 0 to 114 | 0 to 127, sound 21 to 114 | (read: GL-L p.9; GL-N p.10) |
| Velocity <= 10 forbidden | absent | stated | (read: GL-N p.10) |
| Pitch bend table, repeat noise note, XF header, vib/LED note | absent | present | (read: GL-N p.28-39) |
| Stream sampling limits note | absent | ADPCM max 16 kHz, PCM max 8 kHz, min 4 kHz | (read: GL-N p.27) |
| Bank MSB accepted | 124, 125 | 122, 124 and 123, 125 | (read: GL-L p.11; GL-N p.13) |
| Extra errors | | 127th wave, MIDI device, basic waveform, delete confirmations | (read: UM-N p.79-82) |
| Help text | Help opens UM | UM-N revision: DirectPlay removed in 1.2.0 | (read: UM-N p.6) |
| Revision of volume | | VOLBAL describes MA-3 vs MA-5 volumes for MLD_N | (read: VOLBAL p.4-8) |


## 1.3 ATS-MA5 SMAF edition (with HVTool)


Scope: Yamaha MA-5 Authoring Tool, English "SMAF edition" with HV (Humanoid Voice) support, manual Ver.1.4.0 (2005/9/30), plus guidelines, HVTool, SimpleProcedure texts and voice library docs.

Source tags used below, written as (read: <tag> p.N); N is the "===== page N =====" marker of the text file.

| Tag | File |
|---|---|
| UM | ATS-MA5-SMAF_UM_140_HV_e.txt (User's Manual 1.4.0, 98 pages, read fully except the voice-name tables on p.82-88, which were only skimmed) |
| AT133 | ATS-MA5-SMAF 1.3.3.14/Installer/AT_Manual_e.txt (same manual, Ver.1.3.3, 2004/11/15, 92 pages; compared line by line with UM) |
| INT | ATS-MA5-SMAF_INT_140_e.txt (Introduction Guide 1.4.0) |
| IM | ATS-MA5-SMAF_IM_100_e.txt (Installation manual 1.0.0) |
| GL5 | ATS-MA5-SMAF_GL_140_HV_e.txt (Contents Authoring Guideline for MA-5 AT, 1.4.0) |
| GL3 | ATS-MA3-SMAF_GL_160_e.txt (Contents Authoring Guideline for MA-3 AT, 1.6.0) |
| HVT | HVTool_UM_160_e.txt (HV Tool User's Manual 1.6.0) |
| HSG | HV-Script_GL_100_e.txt (only headline limits used; covered in another study) |
| SP-MIDI, SP-VC, SP-STM, SP-HV, SP-AL | SimpleProcedure/MIDI_to_SMAF, Voice_Change, StreamPCM_Assign, HVScript_Assign_v2, ALVoice_Use |
| VLD, VLF, VLP3, VLP5 | VLD-MA3_v100_e, VLF-MA3_v100_e, VLP-MA3_v112_e, VLP-MA5_v101_e |

Reading notes. The text files are PDF extractions; figures are missing, so screen layouts, slider ranges shown only in pictures, and list contents drawn as images are not available. The manual is a machine-like translation with typos; where a typo changes meaning it is flagged. Variant letters such as L, N, P, S in the tool names belong to other editions (ATS-MA5-L/N/S) that are covered by others; this edition is "ATS-MA5-SMAF" (INT p.1). Inside this edition's documents the "variant" vocabulary is: AT mode MA-3 / MA-5; contents mode FM16 / FM32 / ALL64; SMAF/MA-3 and SMAF/MA-5 file kinds; "Phrase L1 / Phrase L2" file kinds (appear only in messages); HV language letters J/G (HVT, HSG). See PART 1 section 1.2.

---


### 1.1 What the tool is

- MA-5 Authoring Tool authors, corrects and verifies contents for portable terminals; converts SMF (Standard MIDI File) to SMAF (Synthetic Mobile Application Format), edits voices, edits management information, and verifies voice generation with an "MA-5 emulator" (read: UM p.2).
- OS: Windows 2000 / XP; CPU 800 MHz or more; 64 MB RAM; 40 MB disk (read: UM p.2). Installed with setup.exe wizard (Next, folder, Confirm, Close); desktop shortcut "ATS-MA5-SMAF" created; program file MA-5_AT.exe in the Exe folder (read: UM p.10-11; IM p.3-4).
- It is not a sequencer. A separate general-purpose MIDI sequencer (example: Yamaha XGworks) makes the SMF; the tool does voices, stream wave pasting, HV, management info and conversion (read: UM p.7; INT p.6; SP-MIDI p.1).
- Delivered package layout: Doc, Installer, HVTool (HVTool.exe), Sample (NormalMusic, SMAFHV, StreamPCM), VoiceLibrary (VLA-MA5 AL, VLF-MA3 FM, VLP-MA3 PCM, VLP-MA5 PCM, VLW-MA3 ethnic, VLD-MA3 decorator), SimpleProcedure (read: INT p.4).
- A hardware or emulator back end is implied: start-up errors mention "MA-5 board", Firmware ID 0 or 1, COM port change, MIDI device in use by another application, firmware upgrade/downgrade prompts (read: UM p.90, 94, 95). The 1.4.0 manual says "MA-5 emulator" for verification (read: UM p.2); the board is not otherwise explained in the text.
- Version history of this edition: 1.0.0 2003/04/25 first release; VLD-MA3 added and GUI changed in 1.3.3 (2004/11/4); HV functions added in 1.3.3; 1.4.0 (2005/9/30) added Karaoke scoring section setting, New file, Transpose, editing of default bank voices (read: UM p.5-6; INT p.2). Korean HV-Script support was discontinued in 1.4.0 (read: INT p.2).

### 1.2 Modes and variants as the documents define them

| Item | Values | Meaning | Source |
|---|---|---|---|
| AT Mode | MA-3 Mode / MA-5 Mode | MA-3 mode makes contents for MA-3 chips and cannot read SMAF made in MA-5 mode. MA-5 mode makes MA-5 contents, can read SMAF from the MA-3 tool, and saves MA-5 file format even when the target was MA-3 | (read: UM p.62) |
| Contents Mode (FM mode) | FM16 / FM32 / ALL64 (ALL64 only in MA-5 mode) | FM16: 2-op, 4-op FM and PCM voices; FM32: 2-op FM and PCM; ALL64: 2-op FM 32 notes plus PCM 32 notes, no AL, no StreamPCM, no HV. Cannot be changed while a music file is loaded; close the file first | (read: UM p.23, 62) |
| File kinds | SMAF/MA-3, SMAF/MA-5 (.mmf); Phrase L1 / Phrase L2 | Messages: "Can not open SMAF Phrase L2 in L1 mode"; "Phrase L1 voice file. Can not import BankM:125 Pch#1 bank voice" when a Phrase L1 voice file is loaded in Phrase L2 mode. The documents never define L1/L2 beyond this | (read: AT133 error list; UM p.93) |
| HV Type / HV language | HV#J (Japanese, Shift-JIS), HV#G (Global, ASCII); Korean removed in 1.4.0 | "HV Type" field shows language depending on the OS; HV#G is converted to Japanese HV by the tool when played and saved | (read: UM p.24, 63; HSG p.5; INT p.2) |
| XF info header language | L1 (Latin-1), JP (Shift-JIS), KR (EUC-KR) | Language of the text meta event info header | (read: GL5 p.36) |
| Code Type (contents info) | Shift-JIS, Latin-1, EUC-KR, UTF-8 | Character code of information strings; Language field editable only for UTF-8 | (read: UM p.60) |

### 1.3 Application window, bars and menus

Bars can each be shown or hidden from the View menu: Control, Volume, Report, Tool, Status, LED/MTR, Density Report, Preference, HV, Contents Information (read: UM p.12, 16). Menu bar can be dragged (read: UM p.12).

#### 1.3.1 File menu (read: UM p.15)

| Command | Key | What it does |
|---|---|---|
| New | | Creates a new file. A SMAF containing StreamPCM or HV can be made without reading an SMF (added 1.4.0) |
| Open (Add File List)... | Ctrl+O | Opens a SMAF (*.mmf) into the File List window. MA-3 mode opens SMAF/MA-3 only; MA-5 mode opens SMAF/MA-3 and SMAF/MA-5 |
| Close | | Closes an SMF (*.mid) or SMAF (*.mmf) |
| Save | Ctrl+S | Saves .mmf; MA-3 mode saves SMAF/MA-3, MA-5 mode saves SMAF/MA-5 |
| Save As... | | Saves .mmf under another name (same mode rule) |
| Import From SMF... | Ctrl+L | Loads an SMF (*.mid) |
| Reload from SMF... | Ctrl+R | Reloads an SMF (*.mid); used after editing the SMF in the sequencer |
| Export to SMF... | | Saves .mid; only the events listed in the guideline are output; works even if the file has no note events |
| Open Voice File | | Loads voice file: MA-3 mode *.vm3; MA-5 mode *.vm3 and *.vm5 |
| Save Voice File | | Saves voice file: MA-3 mode *.vm3; MA-5 mode *.vm3 or *.vm5 |
| Exit | | Quits |

Rules: a file with no note event is treated as an error and cannot be saved as SMAF, but "Export to SMF" still works (read: UM p.15). Tool bar import only supports SMF Format 0 and 1 (read: UM p.22; SP-MIDI p.2).

#### 1.3.2 Edit menu (read: UM p.16)

| Command | Key | What it does |
|---|---|---|
| Undo | Ctrl+Z | Reverts the last voice paste in Voice Assign Map |
| Redo | Ctrl+Y | Re-applies an undone paste |
| Copy | Ctrl+C | Copies selected voices from Voice List or Voice Assign Map (grey when nothing selected) |
| Paste | Ctrl+V | Pastes copied voices at the target location |
| Import from Voice List... | | For voices registered in Voice Assign Map, takes the voice with the same Bank M/L and Pch# from Voice List into the map |
| Export to Voice List... | | Puts the Voice Assign Map voice into Voice List at the same Bank M/L and Pch#. Cannot export to the preset voice bank area |

#### 1.3.3 Window menu (read: UM p.17)

Cascade, Tile ("Title" in text), Arrange Icons, Voice Assign Map, Stream PCM Assign Map, HV Extend Voice Map (MA-5 mode only), HV-Script Assign Map (MA-5 mode only), Voice List, Mixer, Event Density, STM Size, Edit Information, Velocity Change, File Access Log, File List, Transpose, and a list of open windows.

#### 1.3.4 Option menu and Help menu (read: UM p.18)

| Item | Meaning |
|---|---|
| Option > Preference | Opens Preference dialog (see 1.6) |
| Option > Reset | "This function is not available" (but p.96 has a message "Reset MA-5 board?" for it) |
| Option > DVA Checker | Opens the maximum-simultaneous-voice checker (see 1.7) |
| Help > Authoring Tool Help | Shows the user's manual |
| Help > about MA-5 Authoring Tool | Version box |
| Help > YAMAHA SMAF GLOBAL / SMAF ENTERTAINMENT | Web links (smaf-yamaha.com) |

#### 1.3.5 Control bar (read: UM p.19)

| Control | Values | Meaning |
|---|---|---|
| Rewind / Stop / Play | | Transport; Space = start/stop (read: UM p.97) |
| Repeat (Rp) | on/off | Repeat playback, tool only |
| Playback position | ms, typed directly | Position display and entry |
| Phrase List (Ph) | Overall / Partial | Overall plays whole piece; Partial plays only the section between markers |
| TimeBase (TB) | display only | Time of 1 tick in ms |
| Tempo Control (TC) | 70% to 130%, default 100 | Playback tempo scaling, tool only |
| Key Control (KC) | -12 to +12, default 0 | Transposes channels that use Normal bank voices; drum bank channels ignore it. Tool only |

Repeat, Phrase List mode, Tempo and Key control are valid only inside the tool and are not written to the SMAF (read: UM p.19).

#### 1.3.6 Volume bar and Report bar (read: UM p.20)

| Item | Meaning |
|---|---|
| Set | Memorises up to five master-volume presets in slots A to E; "Default" is fixed MV=100 |
| Setting | Selects a slot |
| MV (Master Volume) | Value from the master-volume event placed just before the first note; if SMF has none, the value just before the first note is shown; on Import/Reload the last value stored by Set is applied; typed directly. Master volume is written to file as Universal Master Volume sysex (read: GL5 p.26) |
| RS (RAM Size) | Total RAM bytes of the piece; recalculated on Voice Edit OK, SMF Import, SMF Reload, voice paste to Voice Assign Map, import from Voice List, Preference OK, HV setting change in Score Window, change of the Reserve setting in Piano Roll/Stream PCM edit view |

#### 1.3.7 Tool bar (read: UM p.22)

19 buttons: New, Open, Import from SMF, Reload from SMF, Save, Undo, Redo, Copy, Paste, Voice List, Mixer, Information, Help, Voice Assign Map, Import from Voice List, Export to Voice List, Stream PCM Assign Map, HV Extend Voice Map, HV-Script Assign Map.

#### 1.3.8 LED/MTR bar, Preference bar, HV bar, Contents Information bar

| Bar | Fields | Source |
|---|---|---|
| LED/MTR | Operation check lamp blinks with notes of channels flagged LED/VIB. LED blink setting: Default (No Blink), 18, 16, 12, 8, 4 Hz. MTR (vibration motor) blink setting: Default (No Blink), 2.25, 2.0, 1.5, 1.0, 0.5 Hz. Polling interval 0.1 s. Valid only in the tool, not saved in SMAF | (read: UM p.23) |
| Preference bar | AT Mode and Contents Mode switches (same as Preference dialog) | (read: UM p.23) |
| HV bar | HV check box (enables HV creation/editing); HV Type display | (read: UM p.24) |
| Contents Information bar | Copy Status and Edit Status settings (see 1.6) | (read: UM p.24) |

#### 1.3.9 Density Report bar and Status bar (read: UM p.25-27)

| Field | Meaning |
|---|---|
| AD | Average event density, bytes/sec. Warning above 500 byte/s, AD cell blinks red |
| MD | Maximum event density, bytes/sec. Warning above 1000 byte/s, MD and MDP cells blink red |
| MDP | Position of the maximum density, ms |
| STM | Maximum StreamPCM unit bytes per second; shown on save |
| TL | Total length: playing time from Start Point to Stop Point, ms, and end position in ticks |
| SZ | SMAF size on save or load |
| Status text | Help text for item under the mouse, "Ready" otherwise |

While AD, MD or MDP blinks red, saving as SMAF is blocked (read: UM p.25). Byte cost per event: Note 6, Control change 3, Program change 2, Pitch bend 3, Exclusive message (data bytes + 2 for F0 and F7) (read: UM p.25; GL5 p.32). The density window width (unit time for conversion) is set in Preference (0.1, 0.2, 0.5, 1.0, 1.5, 2.0 s) (read: UM p.63).

### 1.4 Windows

#### 1.4.1 File List window (read: UM p.28-29)
Columns File Name, File Path. Accepts drag and drop of one or several .mmf files. Select a row and press Play on the Control bar for "Direct Play" (plays a SMAF without loading it for editing). Files are added from File>Open or Tool bar Open; p.29 names a third route, "Open from Voice List", but its text is garbled in the extraction (unclear).

#### 1.4.2 Score window (read: UM p.30-31)
One row per MIDI channel with these columns.

| Column | Meaning |
|---|---|
| Piano Roll / Event List buttons | Open those views |
| CH | Channel number |
| KS | Key Control status; MA-5 mode, only for HV channel: whether key control applies to the HV channel |
| VS | Vibration sync on/off for the channel, saved in SMAF |
| LED | LED sync on/off for the channel, saved in SMAF |
| Ctyp (Channel Type) | Click cycles No-C, Melo, No-M, Ryh. The manual does not expand these abbreviations (assumption: no class, melody, no melody, rhythm; not stated) |
| HV | MA-5 mode only; marks the channel as HV channel. Hidden unless the HV check box is on. A channel without a NOTE cannot be designated (the 1.4.0 text says a channel without notes "can be designated" in one line and 1.3.3 says it cannot; see PART 4). Must be set before AL |
| AL | MA-5 mode; makes the channel an AL (Analog Like filter) voice channel; all voices on it become monophonic |
| Mute | Mutes channel, not saved |
| C (change flag) | Blue circle if any voice on the channel differs from the Voice List voice with the same bank and program number |
| BM / BL / Pch | Bank MSB, LSB, program at head of channel |
| Name | Voice name; double-click opens Voice Edit (ROM built-in voices cannot be opened) |
| Karaoke button | Opens Karaoke setting dialog |
| Stream PCM Edit button | Opens Piano Roll in Stream PCM Edit View |
| HV Sequence Edit button | Opens Piano Roll in HV Sequence Edit View |
| Cue point column | Right-click to set Start point, Stop point, Rehearsal mark |
| Karaoke scoring section column | Right-click to set up to 16 sections |

#### 1.4.3 Cue points and karaoke scoring sections (read: UM p.32-33, 38-40)
- Cue points (StartPoint, StopPoint, Rehearsal Mark) are made by right-click in the tick display area, can be dragged, and double-click opens a dialog to type a tick position. Rules: cannot be created without a note event; StartPoint cannot be placed or moved after StopPoint; StopPoint cannot be before StartPoint (read: UM p.32).
- Karaoke scoring sections: up to 16 (P0 to Pf), dragged at their corners, double-click to type START/STOP ticks. In the Event List they appear as "Karaoke(P0)START" etc. (read: UM p.33, 39).
- Karaoke Setting dialog: Karaoke Channel (melody channel(s) for scoring, several selectable); Karaoke Option Data with File Name, Size, Load, Clear, OK, Cancel; option data up to 64 K bytes (read: UM p.40); loading a file larger than 65533 bytes gives an error (read: UM p.92).
- In SMF these are meta events (see PART 3, 3.8): channel designation and section START/STOP (read: GL5 p.24-25). Written to the MD tag of the Optional Data Chunk for the channel designation and to the Phrase List for sections (read: GL5 p.24-25). SMF import may auto-adjust sections with a warning (read: UM p.93).

#### 1.4.4 Piano Roll window (read: UM p.34-37)
Part tabs [Ch1 to Ch16] and [All], scroll, horizontal and vertical zoom, note bars, controller and cue point lane, karaoke section lane (right-click add/delete, up to 16), Stream PCM Edit View, HV Sequence Edit View.
- Stream PCM Edit View: Channel selector ("Ch": the channel that receives the stream event; initial choice is a channel without events), Stream PCM Reserve (reserved voices, see RAM), two lanes STM Ch1 and Ch2 (upper/lower). Tracks: not assigned (grey), stereo (orange and yellow, two levels), mono (yellow-green). Drag a wave from Stream PCM Assign Map to the lane; move by drag, change length by dragging an edge, double-click to change velocity (default 100, per SP-STM p.4), right-click to delete (not recoverable; SP-STM p.4). Events can be moved between the two STM channels (read: UM p.36; SP-STM p.4).
- HV Sequence Edit View: drag an HV-Script from HV-Script Assign Map onto the HV track; the drop position becomes the note start. Double-click an HV note bar to edit the script, drag to move, right-click to delete. Requires at least one HV channel (read: UM p.34, 37; GL5 p.31). Import of a Multi HV-Script file auto-assigns scripts to HV tracks whose IDs match (read: SP-HV p.6).

#### 1.4.5 Event List window (read: UM p.38)
Tabs [Ch1 to Ch15], [Stream PCM], [All] (the manual says Ch1~15 here and Ch1~16 in AT133). Columns Tick, Ch, Type, Value1 (CC data / pitch bend / note number / WaveID), Value2 (note gate time / stream gate time), Value3 (velocity of note or stream).

#### 1.4.6 Voice List window (read: UM p.41-46)
Tabs Normal, Drum, HV.
- Normal: Bank M, Bank L, Pch#, Instrument (name; double-click opens Voice Edit; green background = has AL parameters), Type (F4 4-op, F2 2-op, P PCM).
- Drum: Bank M, Pch#, Note#, Instrument, Type.
- HV (MA-5 mode only): 10 banks x 128 voices = 1280 HV voices; columns Bank #, Voice#, Instrument; double-click opens HV Voice Edit (read: UM p.43).
- Right-click voice: Copy, Paste (also Edit menu and tool bar).
- Right-click Bank M/L/Pch#: Import from Bank Voice... and Export to Bank Voice... (the UM text swaps the descriptions on p.44; p.45-46 show correct direction); in HV tab Import from HV User Voice File and Export to HV User Voice (.hv5).
- Open Voice File (all voices) and Save Voice File (all voices) in File menu; per-bank load/save in the right-click menu.
- Voice list "Send Bank Voice Message": sends a whole bank to the emulator; confirmation says 128 voices (normal) or 79 voices, notes 13-91 (drum) (read: UM p.95; SP-VC p.2).
- When an SMF is loaded, Voice List entries with matching bank/program are applied as SMAF voices; if a voice file was loaded before the SMF, voices are assigned automatically (read: UM p.41; SP-VC p.1).

#### 1.4.7 Voice Assign Map (read: UM p.47-49)
Voices used by the piece, per channel (tabs ALL, Ch1-16). A piece using more than 128 voices cannot be read; "Number of assigned voices exceeded 128. Can not output excess voices" warning on save (read: UM p.47, 93).

| Column | Meaning |
|---|---|
| Vo. | Count of voices used |
| C | Blue circle if different from Voice List voice of same bank/program |
| Bank M, Bank L, Pch, Note | Addressing; Note for drum voices |
| Name | Double-click opens Voice Edit; in MA-5 mode Note field green = AL channel voice with Enable AL, light green name = AL channel without Enable AL |
| Type | F4, F2, P |
| AL | AL voice in use |
| WaveID | WaveID for PCM RAM voices; RM0 to RM6 for ROM drum waves |
| TS[B] | RAM bytes of this voice |
| WS15, WS23, WS31 | "Used" if the FM voice uses that user basic waveform |

Right-click menu: Import from Voice List, Export to Voice List, Undo, Redo. Voice-name right-click: Paste Voice List (pick a voice from a menu of the Voice List), Copy, Paste. Preset voices on the map can be edited, and the edited data pasted into the user area of Voice List; export of voices with preset bank numbers is refused (read: UM p.48-49, 94). Preset: Normal MSB 124/LSB 0, Drum MSB 125/LSB 0/Pch 0,1. User: Normal 124/LSB 1 to 9, Drum 125/LSB 0/Pch 2 to 9 (read: UM p.48). Export refusal text: Normal 124/0/Pch 0-127, Drum 125/Pch 0-1/Note 13-91 (read: UM p.94).

#### 1.4.8 Stream PCM Assign Map (read: UM p.50-52)
- Up to 32 waves (Wave ID 1 to 32), 2 simultaneous voices, stereo counted as one wave. Columns WaveID, Wave Type, Fs, Note, Pan, Size, S/M.
- Right-click blank: New (opens a sound file) / Delete. Right-click title area: Import from Stream PCM File (.sm3 in MA-3 mode, .sm3/.sm5 in MA-5 mode per UM p.52; SP-STM p.3 says only .sm5 selectable in MA-5 mode) and Export to Stream PCM File (.sm5; SP-STM p.3: .sm3 in MA-3 mode).
- Pan column double-click opens Stream PCM Wave Panpot dialog; default on load: mono = pan 64, stereo = PanOff (stereo playback). Options Clear and PanOFF are defined in the guideline (read: UM p.52).
- Note numbers: Bank MSB 125 drum/stream channel; note 0 to 12 = Wave ID 1 to 13; note 92 to 110 = Wave ID 14 to 32; notes 13 to 91 are drum instruments (read: UM p.50; GL5 p.13). The Piano Roll shows the Wave ID automatically if an SMF already contains stream notes (read: UM p.36).
- Acceptable source files (AIFF or WAVE): see PART 3 table 3.5.

#### 1.4.9 HV Extend Voice Map (MA-5 only; read: UM p.53-54)
Up to 16 extend voices (Pch# 0 to 15). Columns Pch#, Voice Name; double-click opens HV Voice Edit. Right-click: Delete, Copy, Paste; title area: Import from HV Extend Voice File..., Export to HV Extend Voice File... (.hv5 per HVT p.15).

#### 1.4.10 HV-Script Assign Map and HV-Script Edit window (MA-5 only; read: UM p.54-57)
- Map holds up to 64 scripts; columns ID (equals note number), HV-Script name, HV-Script content. Right-click blank: New; filled: Delete, Copy, Paste; title area: Import from Multi HV-Script File, Export to Multi HV-Script File (.hs5; SP-HV p.5-6 also writes .hv5 and .hvs5, inconsistent).
- Edit window fields: name box (filled from the file name when a file is opened), Open (.hvs), Save (.hvs), MV (default 100), Play (needs an HV channel), OK (register), Cancel, script input box, and the Optimize group: Add Header (adds "HV#" header), Add Copyright (adds "##" line with Save/Edit/Trans flags), Save check ("Not Savable"), Edit check ("Not Editable"), Trans. check ("Not Transferable"), Adjust (converts long vowel and silent symbols to 2-byte characters, merges rhythm symbols, removes newlines), Optimize button runs the checked actions. If none of Save/Edit/Trans is ticked, Add Copyright removes the copyright information (read: UM p.56-57).
- A header "HV#*" must exist or the script cannot be confirmed or played (read: SP-HV p.3). The manual recommends HV-Tool or "HV-Script Decorator" (Japanese and Chinese only) for authoring scripts (read: SP-HV p.3, 6).

#### 1.4.11 Other windows
| Window | Contents | Source |
|---|---|---|
| Mixer | Per channel Bank MSB, Bank LSB, Prg, Mute, Solo, Vol; balance cannot be changed during playback; Mute/Solo not saved | (read: UM p.58) |
| Event Density | Graph of bytes/s over measure (SMF import) or seconds (SMAF open); unit width from Preference | (read: UM p.58) |
| STM Size | Graph of stream PCM bytes/s over time | (read: UM p.59) |
| Velocity Change | Channel 1-16, STM, or ALL; Rate 50 to 200 %; Curve "20logto40log" or "40logto20log" (converts between the MA-3 20log and MA-5 40log velocity curves) | (read: UM p.59; GL5 p.6) |
| Edit Information | see 1.5 | (read: UM p.60) |
| File Access Log | Operation and file path of each file operation, kept until the application ends | (read: UM p.61) |
| Transpose | Channel (1-16 or ALL) and -12 to +12; reflected in the SMAF file (unlike Key Control); not for channels without notes, HV channels or drum channels | (read: UM p.61) |

### 1.5 Edit Information (contents information dialog; read: UM p.60)

| No | Field | Notes |
|---|---|---|
| 1 | Contents Class | displayed (value list not given) |
| 2 | Contents Type | displayed (value list not given) |
| 3 | Code Type | Shift-JIS, Latin-1, EUC-KR, UTF-8 |
| 4 | Language | settable when code type is UTF-8 |
| 5 | Vendor name | text |
| 6 | Carrier name | text |
| 7 | Category name | text |
| 8 | Song title | text |
| 9 | Artist name | text |
| 10 | Lyricist | text |
| 11 | Composer | text |
| 12 | Arranger | text |
| 13 | Copyright | text |
| 14 | Management group | name of the copyright management group |
| 15 | Management info. | text |
| 16 | Creation date | date and time |
| 17 | Revision date | date and time |

Related: an SMF can feed the fields through text meta events using the XF information header (title, composer, lyricist, arranger, performer, programmer; items separated by colon, "/" for line break or several names, space between family and given name) and copyright meta event (read: GL5 p.21, 36-37). Warning "Can not output Information to SMF. Invalid Information." on Export to SMF (read: UM p.93). "Contents Code Type is not supported" warning for unsupported code types (read: UM p.93). The tool signature chunk "ATSig" is checked on open: vendor, version, magic code; warnings when made by another tool, lower or upper version, or absent (read: UM p.93).

### 1.6 Preference dialog (Option > Preference; read: UM p.62-63)

| No | Item | Values | Meaning |
|---|---|---|---|
| 1 | AT Mode | MA-3 / MA-5 | see 1.2 |
| 2 | Contents Mode | FM16 / FM32 / ALL64 | see 1.2; locked while a file is loaded |
| 3 | Output Format | display | shows output format |
| 4 | Copy Status | check boxes Edit, Save, Trans | Allows editing / saving / transfer of the content on the terminal; Edit must be ticked for Edit Status to be valid |
| 5 | Edit Status | check boxes Edit, Save, Trans | Copy status of secondary works edited with the terminal's editing application |
| 6 | Emulator Playback Frequency | 48 kHz (default), 44.1, 32, 22.05 kHz | Emulator sampling rate |
| 7 | HV Check Box | on/off | Enables paste, edit, play of HV. Not allowed in ALL64. Must be on before reading an SMF that should contain HV. HV state follows the SMAF when an SMAF is re-opened |
| 8 | Event Dens. Width | 0.1, 0.2, 0.5, 1.0, 1.5, 2.0 s | Unit time for density conversion (bytes/s = density / width) |
| 9 | Pch Origin | 0 or 1 | Program change numbering base |
| 10 | Note Origin | A3 or A4 for 440 Hz | Display only for Event List and Piano Roll |
| 11 | Default Directory | Input, Output, Sound Files, Voice Files | Default folders |
| 12 | HV Type | display | Language by OS |

Note: the MA-3 guideline mentions a Preference master-volume setting (Default = 100, or 0 to 127) (read: GL3 p.23); the 1.4.0 manual shows no such field in Preference and describes MV on the Volume bar instead (read: UM p.20).

### 1.7 DVA Checker (read: UM p.63)
Mode: "Check over the Max voice" reports where the simultaneous-voice limit of each mode (FM32, FM16, ALL64) is exceeded, with Time (ms), FM and PCM counts, Result "O.K." or "Over"; "Check the Max Voice Number of Sequence" reports the position and count of the maximum regardless of result. Optional output to DVAChecker_result.txt in the tool's install folder.

### 1.8 Voice Edit windows (read: UM p.65-81)

Opened by double-clicking a user voice name (not ROM voices). Common: Bank MSB (read-only), Bank LSB, Pch, Voice No, Voice Name, LFO frequency, Panpot, keyboard monitor (click keys; All Sound Off; MV; Velocity; scroll buttons), "Before the Change" toggle (FM tab) to hear the old voice.

#### 1.8.1 FM voice (read: UM p.65-69)

| Parameter | Range / values | Meaning |
|---|---|---|
| LFO | 0: 1.8 Hz, 1: 4.0 Hz, 2: 5.9 Hz, 3: 7.0 Hz | LFO frequency |
| Panpot | 0 to 31 (center 15) | Voice pan |
| PE | check | Ignore MIDI pan, use voice panpot |
| DrumKey | note | Drum voices only: key that triggers the voice; DrumKey Assign switch lets keyboard click set it |
| ALG | algorithm 0 to 7; 0 and 1 are the 2-op algorithms (stated for FM32); 2 to 7 presumably 4-op (inferred from figure groups 0-1, 2-3, 4-5, 6-7) | Sets 2-op or 4-op. In FM32 mode a non-2-op algorithm does not sound; use 0 or 1 |
| Op OFF | buttons 1 to 4 | Mute operator output |
| MULTI | 0 = x1/2, 1 to 9 = x1 to x9, 10-11 = x10, 12-13 = x12, 14-15 = x15 | Frequency multiplier |
| DT | 0 and 4 standard; 1-3 up, 5-7 | Detune (scaled by MULTI) |
| AR, DR, SR, RR, SL, TL | numeric (ranges not given in text) | Envelope. SR=0 holds the sustain level. RR ignored when SUS checked |
| KSL | 0: 0, 1: 3.0 dB/oct, 2: 1.5 dB/oct, 3: 6.0 dB/oct | Level scaling |
| DAM | 0: 1.3, 1: 2.8, 2: 5.8, 3: 11.8 dB | AM depth |
| DVB | 0: 3.4, 1: 6.7, 2: 13.5, 3: 26.8 cents | Vibrato depth |
| FB | 0 to 7 = 0, pi/16, pi/8, pi/4, pi/2, pi, 2pi, 4pi | Feedback, modulator operator only |
| WS | 29 waveforms (0-14, 16-22, 24-30 fixed; 15, 23, 31 user) | Operator waveform |
| WS15/23/31 | load 1024 samples of 16-bit mono WAVE/AIFF; Load, Clear | User basic waveform; shared between voices; clearing removes it from all voices; check Voice Assign Map first |
| XOF | check | Ignore key-off |
| SUS | check | Hold 1 (damper) keeps SR running after key-off; needed for MIDI hold to work |
| KSR | check | Rate key scale |
| EAM, EVB | check | Enable AM / vibrato (EVB must be on for MIDI modulation to work) |

Voice Edit on OK checks that a basic waveform is loaded when WS15/23/31 is chosen on operator 1 to 4 ("Can not close Voice Edit. Please load basic waveform") (read: UM p.92). Op tabs 1 to 4 have copy/paste. Waveform list is a figure (read: UM p.68).

#### 1.8.2 PCM voice (read: UM p.70-74)

| Parameter | Range / values | Meaning |
|---|---|---|
| Load Wave File | mono AIFF/WAVE, 8 or 16 bit, up to 48 kHz | 16-bit is converted to 4-bit ADPCM, 8-bit stays 8-bit PCM. Waveform is mapped to note 60 (C) |
| Detach Wave File | | Removes the wave |
| AR, DR, SR, RR, SL, TL | numeric | Envelope as FM |
| DAM, DVB, XOF, SUS, EAM, EVB, PE | as FM | |
| RM | ROM / RAM | ROM: choose one of 7 ROM waves via Wave ID (RM0 to RM6); RAM: loaded wave |
| Wave ID | | Management number of the loaded waves; up to the PCM wave count |
| Fs | Hz | Frequency when note 60 is played; changing it changes pitch; "does not pronounce if the value is 0" |
| Wave Name | | Name; shown after reopening Voice Edit |
| LP | sample number | Loop point (4-bit ADPCM peak shown at loop point, 8-bit at loop point +1) |
| EP | sample number | End point/loop end (4-bit at end point -1, 8-bit at end point) |

LP/EP automatic control when a voice is opened: for N samples, 4-bit ADPCM one-shot (LP=EP) or LP/EP >= N becomes LP=EP=N-1; only LP out of range makes LP=EP; only EP out of range makes EP=N-1. 8-bit PCM: one-shot or out-of-range becomes N-2, only EP out of range becomes N-1 (read: UM p.74). Message "Loop/End Point is adjusted automatically" (read: UM p.94). The MA-3 guideline gives the validity ranges: 4-bit 0<=LP<=N-1, 1<=EP<=N; 8-bit 0<=LP<=N-2, 0<=EP<=N-1; LP beyond EP is an error; LP=EP with wave value of 1000 or more (16-bit scale) on the following sample plus (XOF=1 and SR<=1), or (XOF=1, DR=0, SL!=0), or (XOF=0 and RR<=1) is an error (read: GL3 p.31). The same three envelope errors appear as OK-time and conversion-time errors in the UM (read: UM p.90, 92).

#### 1.8.3 AL voice (MA-5 mode only; read: UM p.75-79; SP-AL p.1-4)

AL = "Analog Like": filter and LFO added to FM, PCM or Noise voices. Tab appears only for a voice in a channel marked AL. A voice used by several channels cannot get AL (SP-AL p.1). Enable AL is checked by default (SP-AL p.1). Max 16 AL voices per piece: "Can not check AL enable. Number of AL voice exceed 16" (read: UM p.92; GL5 p.11).

| Parameter | Meaning | Source |
|---|---|---|
| Group | ON: all program-change voices on the AL channel share one AL parameter set; OFF: per voice. Paste on a Group voice changes AL parameters of all voices, FM/PCM params only for the pasted voice | (read: UM p.76) |
| Enable AL | on/off | (read: UM p.76) |
| Source | FM, PCM or Noise | (read: UM p.76) |
| Resonance | 0 to 31 | (read: UM p.76; SP-AL p.3) |
| Filter EG | Fc0 (key-on cutoff), FAR (attack rate), Fc1 (attack end), FDR (decay rate), Fc2 (decay end), FSR (sustain rate), Fc3 (key-off start), FRR (release rate), Fc4 (release); graph dragging of Fc0-Fc4 changes rates | (read: UM p.76-77) |
| Key Follow | cutoff rises with pitch | (read: UM p.76) |
| LFO | Enable, Reset (initial phase reset; no effect in S&H mode), Mode, Freq 0 to 7, Depth 0 to 7 | (read: UM p.77; SP-AL p.3) |
| Freq FIX 1 to 4 | per operator: Enable, Key, Fine (fixed operator frequency); values are recalculated when OK is pressed, so re-opened values may differ while sound is equal | (read: UM p.78) |

AL channel is mono; polyphonic notes on an AL channel give unexpected sound (read: SP-AL p.1). AL channel is any channel except those using Normal 124/LSB 0 or Drum 125/LSB 0/Pch 0,1 presets (read: SP-AL p.1).

#### 1.8.4 HV voice (MA-5 mode only; read: UM p.80-81; HVT p.21-23)

| Parameter | Range | Meaning |
|---|---|---|
| Voice No. / Pch# | HV Voice List: voice number fixed; HV Extend Voice Map: Pch# changeable | |
| Basic Voice Num | 0 male default, 1 female default | Base for all HV voices |
| Pitch Shift | -8192 to 8191 cent | |
| Fixed Pitch | 0 to 48000 Hz (enable check) | |
| Prosodic Volume Enable | check | Obey volume-shift events in script |
| Voice Name | HVT: max 16 half-width characters | |
| MV | 0 to 127, default 100 | |
| HV-Script ID, HV-Script display, Assigned Pch No. | 0 to 15 | Test script used while editing; Pch# must equal the script's program number or the edited voice is not heard |
| Play / Stop | | |
| Formant 1 to 8: Level | -64 to 63 dB, default 0 | |
| Formant 1 to 8: Freq | -8192 to 8191 cent, default 0 | |
| WS | 0-14, 16-22, 24-30; 15/23/31 unusable (OK disabled) | Formant waveform |
| LFO | 2.08, 4.17, 6.25, 12.50 Hz | |
| AM | checkbox + +/-4.5, 9.0, 13.5, 18.0 dB | Formant level modulation |
| VB | checkbox + +/-240, 480, 960, 1440 cent | Formant frequency modulation |
| Clear | | Returns the 8 formants to default |

The 16 default voices K0 to K15 are listed in HSG p.23 (Normal Man, Normal Woman, Onih-san, Oneh-san, Boy, Girl, Radio Voice Man/Woman, Hard-boiled, Witch, Hanazumari, Shitatarazu, Water, Martian, Robot, Synth; pitch shifts such as 300, 700, 1200, -1200 cent; Robot fixed pitch 80 Hz) (read: HSG p.23).

### 1.9 HV Tool (separate program, HVTool_*.exe; read: HVT p.5-26)
- Purpose: verify HV playback, edit scripts, edit HV voice parameters; Win2000/XP, 10 MB disk (read: HVT p.2).
- Main dialog: Control area (Play, Stop, Default Pch# Default 0-15 or Extend 0-15, MV), sub-dialog buttons (Word Library, Word Assist), HV-Script file area (header edit box, Open .hvs, Save as .hvs or .mmf; saving HV#G data as SMAF added in 1.5.1), Add menu area (height accent symbols ' ^ _ $; strength accent < >; accent clear / = &; rhythm of clause @ ! ; : +; clause punctuation , . * ?; control strings V volume, pitch C1 to B3, speed S0 to S99, W1 to W5, L0/L1, voice K or X 0 to 15), Add Header, Script Clear, Add Copyright, Optimize (with Remain Linefeed and Insert Punctuation options; Insert Punctuation splits clauses over 100 bytes), HV Voice List area: Voice Assign List 16 voices (.hvp file) and User Voice List 128 voices (.hv5), Word Library dialog (Multi HV-Script .hs5 or word library .txt), Word Assist dialog for HV#G (consonant/vowel/length/accent sliders, Step/Slur) (read: HVT p.8-20).
- Limits: HV-Script max 30000 bytes; playback time max 2097140 ms; clause max 100 bytes (read: HVT p.25).

### 1.10 Voice libraries (read: INT p.8; VLD p.4-6; VLF p.3-4; VLP3 p.3-4; VLP5 p.3)

| Library | Content | Import rules |
|---|---|---|
| VLF-MA3 | FM extension voices, all 4-op, use in FM16 mode; GM-order and category-order sets, "All" file (GMSetAll.vm3, CategorySetAll.vm3) via Open Voice File; bank files via Import from Bank Voice; DrumsBank to MSB 125 | Bank must match or import fails |
| VLP-MA3 | PCM voices: Normal Voice Library (String Ensemble, Pizzicato, Violin, Timpani, Orchestra hit etc., each with a recommended note range and highest note), Drum Voice Library (Standard, Standard 2, Latin, Power, Analog, HipHop, Symphonic kits), GM Set Library (01-06 to Normal 124, 07-08 to Drum 125) | 4op_*.vm3 only in FM16 mode; more than 128 PCM waves cannot be opened so the whole GM Set cannot be loaded at once |
| VLP-MA5 | PCM library for MA-5 mode (.vm5, All files and 4op/2op DrumsKit banks; kits Standard, Standard 2, Power, Electric, Analog, Jazz, Brush, Orchestra) | use in MA-5 mode |
| VLA-MA5 | AL parameter voices | (doc not in this folder) |
| VLW-MA3 | ethnic voices | (doc not in this folder) |
| VLD-MA3 | Decorator voices from SMAF Sound Decorator: five sets STANDARD, BRIGHT, BITTER, REFLECT, CYBER, GM order, bank files .vm3: Normal to MSB 124, Drum to MSB 125; FM16 only (4-op); Pch origin 1 | cannot go through Open Voice File; max 128 PCM waves |

---


## 1.4 ATS-MA5 L, S and N editions



Scope: ATS-MA5-L (English, UM/GL/INT/IM 2.3.0 / 1.0.0), ATS-MA5-S (English, UM/GL/INT 2.3.1, IM 1.0.0), ATS-MA5-N (Japanese, UM 2.3.0, GL 2.3.0, INT 2.2.1, HVTool_S UM 1.4.0, MFi/Multi GL 1.3.0, two simple manuals) plus voice libraries VLA-MA5, VLP-MA5, VLH-MA5(J). Translations from Japanese are mine. Page tags are the "===== page N =====" markers of the text files.
Source short names: L-UM, L-GL, L-INT, L-IM, S-UM, S-GL, S-INT, N-UM, N-GL, N-INT, N-HVT (HVTool_S_UM_140), N-MFi (MFi_Multi_Gl_130), N-SM-AL (simple manual "use AL voice"), N-SM-HV (simple manual "assign HV-Script"), VLA-e, VLP-e (English libs, L folder), VLA-j, VLP-j, VLH-j (Japanese libs, N folder). SMAF-UM = ATS-MA5-SMAF_UM_140_HV_e (read only for comparison).

### 1.1 What the letters L, S, N mean (as the documents state it)

The documents never spell out the letters. What they do state:

| Variant | Title wording | Target shown by the documents | Output container | Source |
|---|---|---|---|---|
| ATS-MA5-L | "MA-5 Authoring Tool (ATS-MA5-L MLD edition)", UM "(ATS-MA5-L Edition)", GL "< MLD (L) Edition >" | Help menu item "Tools for LG (Website)" with URL http://smaf-yamaha.com/tools/lg/ | MLD file (*.mld) | (read: L-INT p.1), (read: L-GL p.1), (read: L-UM p.15) |
| ATS-MA5-S | "(ATS-MA5-S MLD edition)", GL "< MLD (S) Edition >" | Help menu item "Tools for SAMSUNG" with URL http://smaf-yamaha.com/tools/samsung/ | MLD file (*.mld) | (read: S-INT p.1), (read: S-GL p.1), (read: S-UM p.16) |
| ATS-MA5-N | INT "(ATS-MA-5 MLD_N edition)", UM "(MFi edition)" | Help menu item "Tools for NEC" (NEC tool web page); Mobile Type switch uses handset names N505/N252, N506/N253, N900 | The UM and error texts say "MFi file" (UM p.14 "Save: saves in MFi file format"); the INT and GL say MLD. Extension is not stated in what I read. | (read: N-INT p.1), (read: N-UM p.1), (read: N-UM p.17), (read: N-UM p.56) |
| ATS-MA5-SMAF (comparison only) | UM "(ATS-MA5-SMAF Edition)" Ver 1.4.0 | none read | SMAF file; AT-Mode switch between MA-3 and MA-5 | (read: SMAF-UM p.1, p.7) |

Reading: L = the build addressed to the LG terminal makers' site, S = Samsung site, N = NEC terminals (handset names in the Mobile Type list). This is an inference from the Help menu links and handset names; the letter expansion itself is not written in the files I read. L and S manuals are word-for-word the same except for the items in 1.2.

Other names the documents use:
- MLD = the MA-5 container format "MLD format (*.mld)" (read: L-UM p.2). MFi = the NTT DoCoMo i-mode melody format; the N tool writes "MFi" and the MFi/Multi guideline speaks of "MFi Ver3.1 files" (read: N-MFi p.4). SMAF = the container of the SMAF variant. The L manual still has the word "SMAF" in two places (File>New: "SMAF including StreamPCM can be created without reading SMF", read: L-UM p.12, p.18; File List: "A SMAF file can be dropped", p.22) although it saves MLD. Documentation leftover from the SMAF variant.
- "ATS" = tool without the MA-5 hardware board (the manual marks board-only items "(ATS ni wa arimasen)", meaning "not in ATS"); N-UM marks toolbar and menu items "(not in ATS)" (Send All Message, Send Assigned Voice Message, Send Stream PCM Wave Message, Send HV Extend Voice Message, Send HV-Script Assign Map, BS board status, Send ... in popups) (read: N-UM p.22-23, p.25, p.35, p.40, p.42-43). The retail tool is therefore "authoring tool software" with a built-in MA-5 emulator; the manuals still carry text from a board-attached version (error "Exit application. As board not found", firmware up/downgrade dialogs) (read: N-UM p.86, p.91; L-UM p.72, p.74, p.76). S removed the board errors and firmware dialogs (see 1.2).
- "Phrase L1 / Phrase L2" appears only in error and warning texts ("Can not open MLD Phrase L2 in L1 mode", "Phrase L1 voice file. Can not import BankM:125 Pch#1 bank voice") (read: L-UM p.71, p.75). It is a mode of a voice or file, not the variant letter. Unexplained in these documents.

### 1.2 Differences between L, S, N and the SMAF variant

| Topic | L (2.3.0) | S (2.3.1) | N (2.3.0, UM) | SMAF (1.4.0) | Source |
|---|---|---|---|---|---|
| Output | MLD | MLD | MFi (UM wording) / MLD (INT, GL) | SMAF | L-UM p.12; N-UM p.14; SMAF-UM p.7 |
| Target terminals (selector) | none in tool (Help link LG) | none (Help link Samsung) | Preference "Mobile Type": N505/N252, N506/N253, N900 | AT-Mode MA-3 / MA-5 | N-UM p.56; SMAF-UM p.7 |
| HV (Humanoid Voice) | not in menus | File>New text "StreamPCM or HV"; Transpose excludes "HV channel" (text leftover, no HV bar/preference in S) | full (HV bar, HV channel, HV Sequence Edit, HV-Script Assign Map, HV Extend Voice Map, HV voice list/edit) only in N900 mode | full, MA-5 mode only | S-UM p.13, p.19, p.43; N-UM p.23, p.41-47, p.73-75; N-UM p.56 |
| Max voices FM16 / FM32 (no AL) | 16+16+2=34 / 32+16+2=50 | same | with HV 16+16+2+1=35 / 32+16+2+1=51 (MA-5 modes) | same as N for MA-5; MA-3 mode 16+8+2=26 / 32+8+2=42 | L-UM p.6; N-GL p.8; SMAF-UM p.7 |
| ALL64 mode (32 FM + 32 PCM, no AL, no stream) | yes | yes | not offered (N preference lists FM16, FM32 only; voice-map TOC still says "FM32, ALL64") | yes | L-UM p.43; N-UM p.56, p.5 |
| Preset (handset built-in) voices | tool offers "preset" bank 124/0, drum 125/0,1 (not editable) | same | preset voices prohibited; use tool default voices (GL 1.2.1) | not read | L-UM p.46; N-GL p.7 |
| Velocity curve | 40log(vel/127) | same | 40log (N-GL says MA-3 tool MLD edition used 20log) | not read | L-GL p.9; N-GL p.7 |
| Stereo Stream PCM | yes | yes | yes (not in MFi/Multi playback) | yes | L-UM p.37; N-GL p.7; N-MFi p.7 |
| Information fields | Title (50), Date Created (8), Author info (255), Provider info (255), Code Type display UTF-8 | Song Title (50), Date Created, Information (255), Data Management Information (255); Code Type "Only UTF-8 can be selected" | Song title, Data Created, Copyright, Info, Data Management Info, Code Type Shift-JIS / UCS-2 / UTF-8 | not read | L-UM p.41; S-UM p.42; N-UM p.54 |
| Board errors / firmware dialogs | present | removed | present | not read | L-UM p.72-76; S-UM p.72-77; N-UM p.86-91 |
| GL "User Event" SysEx (F0 43 79 06 7F 10 data F7, interrupt number 0-15, for Java games) | present | deleted in 2.3.1 | present | not read | L-GL p.8, p.21; S-GL p.4 |
| GL title meta event FF 01 "XFln:JP:title:::::" Shift-JIS | absent in L list | absent | present | not read | N-GL p.10, p.21 |
| Karaoke scoring section (cue point setting column) | L-UM p.23 item 16 "Cue Point Setting Column" (Start/Stop point); the word karaoke does not appear in L | S revision history says "Karaoke Scoring section setting column was added" (2.3.0) | start/stop/Q00/Q0F | SMAF-UM p.8 "Karaoke Scoring Section Setting Function" | S-UM p.5; N-UM p.27-28; SMAF-UM p.8 |
| Tool bar | 17 items | same | 24 items incl. Send buttons "(not in ATS)" | not read | L-UM p.18; N-UM p.22-23 |

Version history facts: L-UM 2.3.0 2006/3/1 "Newly Released" (L-UM p.5). S-UM history: 2.1.0 2004/03/08, 2.2.1 2004/11/02, 2.3.0 2005/09/30, 2.3.1 2006/04/20 (S-UM p.5-6). N-UM: 2.1.1 2004/04/26 (MobileType 505i/900i, HV, stream paste on piano roll, Voice select edit on assign map, SMF Format 1, play list multi-song playback, velocity curve convert, help open, voice edit on any SMF without Bank Select), 2.2.1 2004/11/05 (Export to SMF, MobileType N505/N252 N506/N253 N900, VLD-MA3 added, GUI change, LED/MTR lamp, save voices as vm3/vm5, HV channel needs a note, HV Sequence Edit View), 2.3.0 2005/11/08 (New, Start/Stop/Q00/Q0F insert/delete, HV toggle on note-less channels, Stream PCM Edit / HV Sequence Edit buttons, All Sound Off, multi-file drop into File List, Transpose, default voices editable on Voice Assign Map but not exportable to Voice List) (read: N-UM p.6).

### 1.3 Installation, environment, start

| Item | Value | Source |
|---|---|---|
| OS | Windows 2000, Windows XP | (read: L-UM p.2), (read: N-UM p.2) |
| CPU / memory / disk | Pentium, Celeron or compatible 400 MHz or more; 64 MB or more; 40 MB or more | (read: L-UM p.2), (read: N-UM p.2) |
| Installer | setup.exe: Setup Wizard, Next, Select Installation Folder, Confirm Installation, Installation Complete, Close; desktop shortcut "ATS-MA5-L" / "ATS-MA5-S" / "ATS-MA5-N" | (read: L-IM p.3-4), (read: L-UM p.8), (read: N-UM p.10) |
| Start | double-click MA-5_AT.exe in the Exe folder or the shortcut; startup screens appear in order | (read: L-UM p.9) |
| Startup errors | application already running; MA5_AT.ini not found; illegal parameter in MA-5_AT.ini | (read: L-UM p.72) |
| Package contents (L) | Doc (UM, GL, IM, INT, release note), setup.exe, Sample (NormalMusic, StreamPCM), VoiceLibrary VLA-MA5 (AL), VLF-MA3 (FM), VLP-MA3 (PCM), VLP-MA5 (PCM), VLW-MA3 (Ethnic) | (read: L-INT p.3) |
| Package contents (S) | same, StreamPCM sample folder placed beside NormalMusic | (read: S-INT p.4) |
| Package contents (N) | Doc (UM, GL, MFi/Multi GL, INT, HV-Script description, HV-Tool description, 5 simple manuals), Setup.Exe, HV-TOOL, Sample, VoiceLibrary VLF-MA3, VLP-MA3, VLA-MA5, VLP-MA5, VLW-MA3, VLH-MA5(J) (HV voices), VLD-MA3 (decorator) | (read: N-INT p.4) |
| Architecture | PC with MIDI sequencer, GM synth and keyboard (real-time MIDI, SysEx) feeding SMF into the Authoring Tool, which holds the MA-5 emulator and writes MLD; voice libraries feed the tool | (read: L-INT p.4) |

The tool does not create sequences. "MA-5 Authoring Tool is independent application software that is used together with general-purpose MIDI sequencer" (read: L-UM p.6). Functions listed by the INT/UM introductions: Stream PCM pasting, real time voice edit, event viewer (score, event list, piano roll in sync during playback), edit of music information, creation of various voices, AL parameter filters (read: L-INT p.4-6), plus in N: HV create/edit (read: N-INT p.6).

### 1.4 Application window and bars (all variants unless marked)

| Element | Contents / values | Source |
|---|---|---|
| Menu bar | File, Edit, View, Window, Option, Help | (read: L-UM p.12) |
| Control bar | Rewind, Stop, Play, Repeat (Rp), playback position (ms, direct input), Phrase List (Ph: Overall = whole song, Partial = section between markers), TimeBase (TB, ms per tick), Tempo Control (TC) 70% to 130%, default 100, Key Control (KC) +12 to -12 default 0; KC applies only to channels using a Normal bank, not to Drum bank. Repeat, Ph, TC, KC work only inside the tool and are not written to the file | (read: L-UM p.16) |
| Volume bar | MV: shows the maximum Master Volume in the song; 100 if the data has none; display only (N) | (read: L-UM p.16), (read: N-UM p.19) |
| Report bar | RS (RAM size, bytes) and RS (for JAVA). Recomputed at: Voice Edit OK, SMF import, SMF reload, voice paste to Voice Assign Map, import from Voice List, Preference OK, change of Stream PCM Reserve in Piano Roll / Stream PCM Edit View, (N) HV setting change in Score window. N: value above 8192 gives a warning and red blinking background | (read: L-UM p.17), (read: N-UM p.20-21) |
| Tool bar | New, Open (Add File List), Import from SMF, Reload from SMF, Save, Undo, Redo, Copy, Paste, Voice List, Mixer, Information, Help, Voice Assign Map, Import from Voice List, Export to Voice List, Stream PCM Assign Map. Works with SMF Format 0 and 1. N adds HV Extend Voice Map, HV-Script Assign Map, Send buttons | (read: L-UM p.18), (read: N-UM p.22-23) |
| LED/MTR bar | LED blink: Default (No Blink), 18, 16, 12, 8, 4 Hz. MTR (motor): Default (No Blink), 2.25, 2.0, 1.5, 1.0, 0.5 Hz. Polling period 0.1 s. N: ON:OFF ratio 1:1; "operates only in the authoring tool, not reflected in the file; handset behaviour depends on the handset" | (read: L-UM p.19), (read: N-UM p.23, p.56) |
| Preference bar | Contents Mode (FM16 / FM32 / ALL64); N adds Mobile Type. Mode cannot be changed while a file is loaded; close the file first | (read: L-UM p.19), (read: N-UM p.23) |
| HV bar (N only) | HV check box: enables creating and editing HV data | (read: N-UM p.23) |
| Density report bar | AD average density, MD max density, MDP position (ms) of max. Warning when AD > 500 byte/s (AD cell blinks red) or MD > 1000 byte/s (MD and MDP blink red). While red the file cannot be saved | (read: L-UM p.20) |
| Status bar | status text ("Ready"), TL total length (ms, Start Point to Stop Point; end position in ticks), SZ size of the saved file, (N, not in ATS) BS board status | (read: L-UM p.21), (read: N-UM p.25) |
| System menu / title bar | restore, move, size, minimize, maximize, close (Alt+F4 or Ctrl+F4), next window (Ctrl+F6) | (read: L-UM p.11) |

### 1.5 Menu commands

#### File menu
| Command | Action | Source |
|---|---|---|
| New | Create a new file without SMF. L: "SMAF including StreamPCM"; S: "StreamPCM or HV"; N: "MFi file including StreamPCM and HV" | (read: L-UM p.12), (read: S-UM p.13), (read: N-UM p.14) |
| Open (Add File List) (Ctrl+O) | Open an MLD (L, S) or MFi (N) file into the File List window; several can be registered; Direct Play possible | (read: L-UM p.12), (read: N-UM p.14) |
| Close | Close the current file (L text says "Closes a SMF file (*.mid)") | (read: L-UM p.12) |
| Save (Ctrl+S) | Save as MLD (L, S) / MFi (N). N: a file without note events is an error and cannot be saved by Save or Save As | (read: L-UM p.12), (read: N-UM p.14) |
| Save As | Save under another name | (read: L-UM p.12) |
| Import From SMF (Ctrl+L) | Load an SMF (*.mid), Format 0 or 1 | (read: L-UM p.12) |
| Reload from SMF (Ctrl+R) | Reload the SMF; if the file contains Stream PCM events a confirmation about updating is shown; N: "HV Note events exist in SMF. Do you overwrite HV Sequence Edit View?" | (read: L-UM p.12), (read: N-UM p.93) |
| Export to SMF | Save as SMF (*.mid). Only the events listed in the Contents Authoring Guideline are written. Files with no note events can still be exported. Information can fail to export ("Can not output Information to SMF. Invalid Information.") | (read: L-UM p.12), (read: L-UM p.75) |
| Open Voice File | Load MA-3 voice file (*.vm3) or MA-5 voice file (*.vm5); confirmation "Overwriting Voice List. Save the changed voice parameters?" | (read: L-UM p.12, p.76) |
| Save Voice File | Save all voices as *.vm3 (MA-3) or *.vm5 (MA-5) | (read: L-UM p.32) |
| Exit | Quit. Prompts "Exist editing document. Save the document?" / "Exist editing parameter. Save the voice parameter?" | (read: L-UM p.75) |

#### Edit menu
| Command | Action | Source |
|---|---|---|
| Undo (Ctrl+Z) / Redo (Ctrl+Y) | Undo or redo voice paste in the Voice Assign Map only | (read: L-UM p.13) |
| Copy (Ctrl+C) / Paste (Ctrl+V) | Copy voices selected in Voice List or Voice Assign Map and paste at the target | (read: L-UM p.13) |
| Import from Voice List... | Pull the voice with the same Bank (M/L) and Pch# from Voice List into the Voice Assign Map | (read: L-UM p.13) |
| Export to Voice List... | Push the Voice Assign Map voice to the same Bank/Pch# in Voice List. Not allowed to the preset bank: warning "Can not export to Voice List. Normal Voice = BankMSB 124 / BankLSB 0 / Pch 0-127; Drum Voice = Bank MSB 125 / Pch# 0-1 / Note# 13-91" | (read: L-UM p.13, p.75) |

#### View menu
Toggle check marks for Control Bar, Volume Bar, Report Bar, Tool Bar, Status Bar, LED/MTR Bar, Density Report Bar, Preference Bar (N adds HV Bar) (read: L-UM p.13), (read: N-UM p.15).

#### Window menu
Cascade, Tile ("Title" in text), Arrange Icons, Voice Assign Map, Stream PCM Assign Map, (N: HV Extend Voice Map, HV-Script Assign Map), Voice List, Mixer, Event Density, Edit Information, Velocity Change, File Access Log, File List, Transpose (L, S; in N the Transpose dialog exists per revision history but the Window menu table has no entry), list of open windows (read: L-UM p.14), (read: N-UM p.16).

#### Option and Help menus
| Command | Action | Source |
|---|---|---|
| Option > Preference | Preference dialog (1.8) | (read: L-UM p.15) |
| Option > Reset | "This function is not available" (L); "does not work in ATS" (N). Confirmation text in list: "Send MA-5 Native Reset Message?" | (read: L-UM p.15), (read: N-UM p.17) |
| Option > DVA Checker | Opens DVA checker (1.12) | (read: L-UM p.15) |
| Help > Authoring Tool Help | Opens the User's Manual | (read: L-UM p.15) |
| Help > about MA-5 Authoring Tool | Version dialog | (read: L-UM p.15) |
| Help > Tools for LG / Tools for SAMSUNG / Tools for NEC | Opens vendor tool web page; N also "SMAF ENTERTAINMENT" web page link | (read: L-UM p.15), (read: S-UM p.16), (read: N-UM p.17) |

#### Shortcut keys (read: L-UM p.77-78)
Esc cancel edit; Del delete selected event; Ctrl+F4 close edit window; Ctrl+F6 or Tab next edit window; Alt+Tab, Alt+Space, Alt+hyphen, Alt+F4 as Windows; Alt+letter menu access; Space = Start/Stop; Ctrl+O open, Ctrl+S save, Ctrl+L import SMF, Ctrl+R reload SMF, Ctrl+C, Ctrl+V, Ctrl+Z, Ctrl+Y.

### 1.6 Windows

#### File List window (read: L-UM p.22)
Lists loaded MLD files (File Name, File Path). Multi-file drag and drop (since 2.3.0). Select a file and press Play = "Direct Play" without SMF import. Open via File menu, Tool bar or a right-click New in the list. Delete asks "Do you want to delete this file?" (read: L-UM p.76). N shows the same for MFi files and calls the delete confirmation "Play List" (read: N-UM p.92).

#### Score window (read: L-UM p.23; N-UM p.26-27)
| Column | Meaning | Values / rules |
|---|---|---|
| Piano Roll, Event List buttons | open the two viewers | |
| CH | channel number 1 to 16 | |
| KS | Key Control status: tick = KeyControl applies to this channel | default "--": Normal-bank channels follow KC, Drum-bank channels never. N: KS settable only for channels set as HV channel (it then decides if KeyControl applies to HV) |
| VS | vibration synchronised with the channel data | check box; for Stream PCM use the STM row |
| LED | LED synchronised with the channel data | check box; for Stream PCM use the STM row |
| Ctyp (Channel Type) | click cycles No-C, Melo, No-M, Ryh | channel type attribute (the manuals do not explain the four values) |
| HV (N, N900 mode, HV bar on) | make this channel the HV channel; note bars grey out; must be set before AL check | can be set on channels with no notes |
| AL (Analog Like) | make the channel an AL voice channel; all voices on it become monophonic. Then tick "Enable AL" in AL Voice Edit | AL voices max 16 |
| Mute | silence the channel in the tool | not saved |
| C (Change Flag) | blue circle when the voice differs from the Voice List voice with the same bank and program (any voice of the channel) | |
| BM, BL, Pch, Name | Bank MSB, Bank LSB, program, name of the first voice. Double-click the name to open Voice Edit (not possible for built-in ROM voices) | |
| STM / Stream PCM Edit | opens Piano Roll in Stream PCM Edit View | |
| HV Sequence Edit (N) | opens Piano Roll in HV Sequence Edit View | |
| Cue point column | right-click: set, move, delete cue points | see below |

Cue points (read: L-UM p.24; N-UM p.28): right-click on the tick area of the Score window; drag to move; double-click opens a dialog to type the position in ticks. Rules: no cue point can be created if the file has no note event; Start Point cannot be placed after Stop Point and Stop Point not before Start Point. N dialog handles Start/Stop Point and Q00/Q0F (playback start/end position markers). Warning "Cue Point is adjusted automatically" when positions or phrase marks were wrong (read: L-UM p.75).

Stream PCM VS and LED: ticking VS or LED on the STM row opens the "Channel Status" window; available only after at least one Stream PCM is assigned in the song (read: L-UM p.25). N-UM p.28 same.

#### Piano Roll window (read: L-UM p.25; N-UM p.29)
Part tabs Ch1-16 and All, scroll, horizontal and vertical zoom, pitch display, note bars (pitch and gate), controller display (CC, pitch bend, cue points). Stream PCM Edit View: two lanes (upper/lower) because 2 voices max; drag a wave from Stream PCM Assign Map onto the lane, double-click a stream bar for velocity conversion, right-click to delete, drag to move, drag the edge to change length; fields: Ch (channel that receives stream events; initial = lowest-numbered channel with no events), Stream PCM Reserve button (number of reserved voices, changes RAM), grey bar = event without wave, yellow-green = mono, orange = stereo (read: L-UM p.26). N adds HV Sequence Edit View (pink bar assigned, grey unassigned; double-click bar = edit script; drag to move; right-click Delete) (read: N-UM p.31).

#### Event List window (read: L-UM p.27; N-UM p.32)
Tabs Ch1-16, Stream PCM, All (N also HV). Columns Tick, Ch, Type, Value1 (CC data / bend value / note number / WaveID), Value2 (note or stream gate time), Value3 (note or stream velocity).

#### Voice List window (read: L-UM p.28-32; N-UM p.45-51)
| Tab | Columns | Notes |
|---|---|---|
| Normal | Bank M, Bank L, Pch#, Instrument, Type (F4 = 4 operator, F2 = 2 operator, P = PCM) | AL-parameter voices have green background; double-click a user voice opens Voice Edit |
| Drum | Bank M, Pch#, Note#, Instrument, Type | |
| HV (N, N900) | Bank #, Voice#, Instrument | 10 banks x 128 voices = 1280 HV voices; copy to HV Extend Voice Map to use (read: N-UM p.47) |
Operations: right-click voice, Copy / Paste; right-click Bank MSB column: "Import from Bank Voice..." (load a bank file) and "Export to Bank Voice..." (save a bank), file types .vm3 / .vm5; HV tab: "Import from HV User Voice File" / "Export to HV User Voice" (.hv5). Whole-list load/save via File > Open Voice File / Save Voice File. Importing a bank checks that Bank numbers match ("Can not import from file. Bank Number is different from selected bank.") (read: L-UM p.71). Note: in L-UM the two right-click item descriptions are swapped (Import described as saving) (read: L-UM p.31).

#### Voice Assign Map (read: L-UM p.33-35)
Lists the voices used by each channel (tabs ALL, Ch1-16). Columns: Vo. (count), C change flag, Bank M, Bank L, Pch, Note, Name, Type, AL, WaveID (RAM PCM voice; ROM drum voice shown "RM0 to RM6"), TS[B] total size in bytes; N adds WS15, WS23, WS31 columns ("used" when the FM voice uses that user waveform) (read: N-UM p.33-34). Maximum 128 voices over all channels; data using more cannot be read. Right-click name: Copy, Paste, "Paste Voice List" (choose a voice through the menu tree). Right-click status: Import from Voice List, Export to Voice List, Undo, Redo. Default (preset) voices placed on the map can be edited (new in 2.3.0) but cannot be exported to the Voice List; copy them to a user bank instead (read: L-UM p.34-35).

#### Stream PCM Assign Map (read: L-UM p.36-38; N-UM p.36-40)
Registers up to 32 waves, two sounding at once (stereo wave = one wave ID but occupies both). Columns: WaveID, (N: WaveName, first 16 characters, half-width alphanumerics only), Fs (Hz), Note (0-12 and 92-110), Wave Type, Pan, Size (bytes), S/M. Right-click: New (open a sound file), Delete, Import from Stream PCM File (.sm3, .sm5), Export to Stream PCM File (writes .sm5), warns "Overwriting Stream PCM Assign Map. Export to Stream PCM File?" Double-click the Pan cell: Stream PCM Wave Panpot dialog; automatic default: mono file Panpot=64, stereo file PanOff.

#### HV Extend Voice Map and HV-Script Assign Map (N only, N900 mode)
| Window | Facts | Source |
|---|---|---|
| HV Extend Voice Map | 16 extended voices (Pch# 0 to 15), Delete / Copy / Paste; double-click opens HV Voice Edit; file Import/Export "HV Extend Voice File" (*.hvp) | (read: N-UM p.41-42) |
| HV-Script Assign Map | up to 64 scripts (ID 0 to 63 = note number); columns ID, HV-Script name, HV-Script; right-click blank row: New; existing rows: Delete, Copy, Paste; Import/Export "Multi HV-Script File" (*.hs5) | (read: N-UM p.42-43) |
| HV-Script Edit dialog | HV Script Name; Open (.hvs); Save (.hvs); MV master volume (default 100); Play (not possible if no HV channel is set); OK registers into the map; Cancel; HV Script text box; Add Header (adds header beginning "HV#"); Add Copyright (adds block beginning "[##" with independent Save / Edit / Trans. prohibition flags; if none is ticked, existing copyright block is removed); Adjust (converts voiced-kana forms to "ba..bo", converts long-vowel and silence symbols to 2-byte, trims unneeded characters, merges repeated prosody marks, removes line feeds); Optimize button executes header, copyright and adjust | (read: N-UM p.44) |

#### Mixer (read: L-UM p.39), Event Density (p.39), Velocity Change (p.40), Edit Information (p.41), File Access Log (p.42), Transpose (p.42), Preference (p.43), DVA Checker (p.44), About (p.45)
| Window | Fields and values |
|---|---|
| Mixer | per channel Bank MSB, Bank LSB, Prg, Mute, Solo, Vol; balance cannot be changed during playback; Mute/Solo not written to file |
| Event Density | bar graph of byte/s; unit time = Preference "Event Dens. Width"; x axis Measure (beats) after SMF import, seconds after opening a file |
| Velocity Change | Channel 1 to 16, STM (stream), ALL; Rate 50 to 200 %; Curve "20logto40log" or "40logto20log"; N: type a value then Enter |
| Edit Information | see 1.7 |
| File Access Log | log of file operations with path, kept until the application ends |
| Transpose | channel (or ALL) and shift +12 to -12; only normal channels; channels without note events not selectable; drum channel not shifted; S: also excludes HV channel; "Setting of Transpose is reflected to the file" |
| DVA Checker | "Check over the Max voice" mode: lists where the polyphony of the chosen mode (FM32, FM16, ALL64) is exceeded (Time ms, FM count, PCM count, Result O.K. / Over); "Check the Max Voice Number of Sequence": position and count of the maximum always shown; option to write DVAChecker_result.txt in the install folder |

#### Preference dialog (read: L-UM p.43; N-UM p.55-56)
| Item | Values | Meaning |
|---|---|---|
| Contents Mode | FM16, FM32, ALL64 (N: FM16, FM32) | FM16: 2-op, 4-op and PCM voices, AL possible. FM32: 2-op and PCM only. ALL64: 2-op + PCM, neither AL nor Stream PCM. Cannot change while a file is open |
| Output Format | display only | depends on the tool format |
| Emulator Playback Frequency (L, S) | 48 kHz (default), 44.1, 32, 22.05 kHz | playback rate of the emulator |
| LED Blink / MOTOR Blink (N preference; L/S in the bar) | see 1.4 | |
| HV check box (N) | on/off | enable HV paste/edit/play; "set HV on before reading an SMF that should use HV" |
| Mobile Type (N) | N505/N252 (no HV, internal 505i), N506/N253 (no HV, internal 900i), N900 (HV, internal 900i) | selects the target handset family |
| Event Dens. Width | 0.1, 0.2, 0.5, 1.0, 1.5, 2.0 s | unit time for density; density = bytes / width |
| Pch Origin | 0 or 1 | program numbers shown starting at 0 or 1 |
| Note Origin | A3 or A4 for 440 Hz | display only in Event List and Piano Roll; sound unchanged |
| Default Directory | any folder | start folder for file dialogs |

#### Voice bank map (read: L-UM p.46)
| | Normal preset | Normal user | Drum preset | Drum preset | Drum user |
|---|---|---|---|---|---|
| Bank MSB | 124 | 124 | 125 | 125 | 125 |
| Bank LSB | 0 | 1 to 9 | 0 | 1 | 2 to 9 |
| Program | 0-127 | 0-127 | 13-91 (as printed; these are drum note numbers) | 13-91 | 13-91 |
| Voice edit | impossible | possible | impossible | impossible | possible |
| Types | mixed with PCM | | FM only | | |
The same page of L-UM p.34 gives the drum presets as "Bank MSB 125, LSB 0, Pch#=0,1" and user drum as "Pch#=2 to 9", i.e. the table above mixes LSB and program columns. The GL Table 8 gives the drum set selection by program: 0 Default Drum1, 1 Default Drum2, 2 User Drum, 3-9 user voice, 10-127 displaced to User Drum (read: L-GL p.16).

### 1.7 Contents information (Edit Information dialog)
| Field | L | S | N | Source |
|---|---|---|---|---|
| Distribute / Distribution | allow / prohibit re-distribution | same | same | (read: L-UM p.41), (read: N-UM p.54) |
| Version | MLD Version (display) | MLD Version | MFi / MLD Version (display) | |
| Code Type | display "UTF-8" | selectable, "only UTF-8" | Shift-JIS, UCS-2 or UTF-8 | (read: S-UM p.42), (read: N-UM p.54) |
| Title | up to 50 half-width characters ("Title") | "Song Title" same limit | Song title | |
| Date Created | exactly 8 half-width digits, example 15 Jan 2004 = 20040115 | same | Data Created | |
| Copyright (field 6, unlabelled in L/S) | text | text | Copyright | |
| Author info / Information | up to 255 half-width | "Information" | "Info" (copyright management information) | |
| Provider info / Data Management Information | up to 255 half-width; can hold the lyric writer's name | same | Data Management Info | |
N note: line breaks in text may display wrongly on some handsets (read: N-UM p.54). GL meta events: FF 02 copyright text (ASCII in N GL); N only: FF 01 song title "XFln:JP:<title>:::::" in Shift-JIS (read: N-GL p.21).

### 1.8 Voice edit windows
Opened by double-click on a user voice name in Voice List or Voice Assign Map (not for built-in ROM voices). Common header: Bank MSB (not changeable), Bank LSB, Pch (changeable), Voice No (assign map index), Voice Name, N adds "Channel No." (channel to which edit parameters are streamed for real-time monitoring), "Before the Change" toggle (hear the old sound), OK / Cancel, on-screen keyboard (click to audition; scroll buttons; All Sound Off; MV master volume; Velocity; for drum voices only the edited note key sounds, DrumKey Assign switch makes all keys sound and the key chosen becomes the DrumKey).

#### FM voice (read: L-UM p.50-53; N-UM p.59-63)
| Parameter | Values | Meaning |
|---|---|---|
| LFO | 0: 1.8 Hz, 1: 4.0, 2: 5.9, 3: 7.0 | per voice LFO frequency |
| Panpot | 0..15..31 | left-right |
| PE | check | voice panpot overrides CC10 |
| DrumKey | note | key actually sounded by a drum voice |
| ALG | algorithm; 2-op or 4-op by algorithm; FM32 needs 2-op: set ALG 0 or 1 | N figure labels algorithms 0,1 / 2,3 / 4,5 / 6,7; L labels 1 to 4 |
| Op OFF 1-4 | per operator mute | |
| MULTI | 0:1/2, 1:1, 2:2, 3:3, 4:4, 5:5, 6:6, 7:7, 8:8, 9:9, 10-11:10, 12-13:12, 14-15:15 | frequency multiplier |
| DT | 1-3 up, 5-7 down (L text says both up, N says 5-7 down), 0 and 4 centre; scaled by MULTI | detune |
| AR, DR, SR, RR, SL, TL | numeric sliders (range not printed); SR=0 holds the sustain level; RR ignored when SUS is ticked | EG; AR measured from -96 dB (FM) |
| KSL | 0: 0, 1: 3.0, 2: 1.5, 3: 6.0 dB/octave | level scaling |
| DAM | 0:1.3, 1:2.8, 2:5.8, 3:11.8 dB | AM depth |
| DVB | 0:3.4, 1:6.7, 2:13.5, 3:26.8 cent | vibrato depth |
| FB | 0..7 = 0, pi/16, pi/8, pi/4, pi/2, pi, 2pi, 4pi | feedback, modulator side only |
| WS | L: 29 types; N: 32 types (waveforms 15, 23, 31 are user-loaded) | operator waveform |
| WS15/23/31 | load a 16-bit mono WAVE/AIFF, 1024 samples are taken | user base waveform; shared by all voices that use it; Clear removes it everywhere; 2048 bytes RAM each; error if WS 15/23/31 chosen without a loaded wave ("Please load basic waveform") |
| XOF | ignore KeyOff | |
| SUS | with Hold1 on, SR continues after KeyOff | must be ON for Hold1 to work |
| KSR | rate key scaling | |
| EAM / EVB | enable AM / vibrato | EVB must be ON for modulation CC to work |

#### PCM voice (read: L-UM p.55-59; N-UM p.64-69)
| Parameter | Values | Meaning |
|---|---|---|
| Load Wave File / Detach Wave File | L: monaural AIFF or WAVE, 8 or 16 bit, up to 48 kHz; 16-bit converted to 4-bit ADPCM (INT adds: 16-bit may be encoded to 8-bit PCM). N text: 16 bit up to 16 kHz, playback up to 16 kHz, (but same N error table accepts up to 48 kHz) | file assigned to note 60 (C key, middle), Fs shown for that key |
| AR (from -48 dB in L, -96 dB in N text), DR, SR, RR, SL, TL | as FM | EG |
| DAM, DVB, XOF, SUS, EAM, EVB, PE | as FM | |
| RM | ROM / RAM | ROM: choose one of 7 ROM waves by Wave ID (Bass Drum, Snare Drum, Tom Tom, Hi-Hat Closed, Hi-Hat Open, Ride Cymbal, Crash Cymbal); RAM: use loaded wave. Tick RM with a wave loaded: wave detached automatically (confirmation) |
| Wave ID | number among waves stored | |
| Fs | pitch of the wave at note 60; editing changes pitch | warning if <1500 or >48000 Hz (N): "Please check pitch of actual playing sound. Fs of PCM wave is adjusted automatically" |
| Wave Name | label; shown in Wave ID field after reopening Voice Edit | |
| LP, EP | loop point, end point; peak value shown beside; EP = 0 does not sound (N) | LP=EP means one-shot |
| LP/EP automatic control | on opening, out-of-range values are rounded: 4-bit ADPCM with N samples: LP and EP >= N set both to N-1; only LP out of range: LP=EP; only EP out of range: EP=N-1. 8-bit PCM: threshold N-1, both set to N-2, EP=N-1 | message "Automatically operated. Loop and/or End Point adjusted according to PCM mode" (read: L-UM p.59) |

#### AL voice (read: L-UM p.60-63; N-UM p.70-72; N-SM-AL p.1-4)
Available only on a voice assigned to a channel with AL ticked in Score window; all voices of such a channel are mono; at most 16 AL voices (error "Number of AL voice exceed 16"); a voice used by several channels cannot take AL (N-SM-AL p.1). Fields: Group (ON = all voices of the AL channel share one AL parameter set; Paste affects only AL part), Enable AL, Source (FM / PCM / Noise; Noise edited via PCM tab), Resonance 0 to 31 (N-SM-AL p.3), Filter EG graph with points Fc0 (key-on cutoff), FAR, Fc1, FDR, Fc2, FSR, Fc3 (key-off cutoff, also the value moved by CC74), FRR, Fc4, Key Follow, LFO Enable, LFO Reset (ignored in S&H mode), LFO Mode (Triangle or Sample and Hold), LFO Freq and Depth 0 to 7, Freq.FIX 1 to 4 (per operator: enable, Key, Fine). Freq.FIX values are recomputed on OK, so reopened values differ slightly but sound is the same (read: L-UM p.63). Switching Source to Noise or AL Enable with a wave loaded: confirmation "Sound file will be detached automatically".

#### HV voice (N, N900) (read: N-UM p.73-75; N-HVT p.18-21)
| Parameter | Range |
|---|---|
| Pch# (from HV Extend Voice Map) or Voice No. (from HV Voice List) | 0 to 15 / 0 to 127 |
| Basic Voice Num | 0 = male default, 1 = female default |
| Pitch Shift | -8192 to 8191 cent |
| Fixed Pitch (check) and frequency | 0 to 48000 Hz |
| Prosodic Volume Enable | follow volume changes in script |
| HV-Script ID, Assigned Pch No. (0-15), Play | audition the voice with a script whose program change matches |
| MV | 0 to 127, default 100 |
| Formant 1 to 8: Level, Freq | -64 to 63 dB (default 0), -8192 to 8191 cent (default 0); drag points on graph |
| WS | 0-14, 16-22, 24-30 (15, 23, 31 disabled; OK button blocked) |
| LFO | 2.08, 4.17, 6.25, 12.50 Hz |
| AM depth (check) | +-4.5, 9.0, 13.5, 18.0 dB |
| VB depth (check) | +-240, 480, 960, 1440 cent |
| Clear | reset all 8 formants |
| Voice name (HVTool) | up to 16 half-width characters |

### 1.9 File types
| Extension | Meaning | Where | Source |
|---|---|---|---|
| .mid | Standard MIDI File, Format 0 recommended, Format 1 accepted (converted internally to 0, "perfect conversion is not guaranteed"); import, reload, export | all | (read: L-GL p.6) |
| .mld | MA-5 MLD content file (L, S output); File>Open reads it; Direct Play | L, S | (read: L-UM p.12) |
| MFi file | N output per UM wording; extension not printed in the pages I read | N | (read: N-UM p.14) |
| .vm3 / .vm5 | MA-3 / MA-5 voice list file, whole list or by bank. A .vm3 saved from MA-5 mode triggers auto adjustment of Fs and LP/EP and AL Noise -> preset voice | all | (read: L-UM p.32), (read: L-UM p.76) |
| .sm3 / .sm5 | Stream PCM file (import reads .sm3 and .sm5, export writes .sm5) | all | (read: L-UM p.38), (read: N-UM p.40) |
| .wav / .aif | sound sources for Stream PCM and PCM voice (AIFF, WAVE) | all | (read: L-UM p.37) |
| .hvs | HV-Script text file | N | (read: N-UM p.44) |
| .hs5 | Multi HV-Script file (64 scripts) | N | (read: N-UM p.43) |
| .hvp | HV extend voice file (16 voices) | N | (read: N-UM p.42) |
| .hv5 | HV user voice file (bank of voices) | N | (read: N-UM p.50) |
| DVAChecker_result.txt | polyphony check output | all | (read: L-UM p.44) |
| MA5_AT.ini | tool initialisation file; missing or bad = startup error | all | (read: L-UM p.72) |
| M5N | internal format named in errors "Can not export to M5N" (RAM overflow) | all | (read: L-UM p.72) |


## 1.5 ATS-MA7 SMAF / SMF Multi edition



Scope and source tags. Tool: "MA-7 Authoring Tool" (installer name "YAMAHA ATS-MA7-SMAF", package ATS-MA7-SMAF Ver.1.6.0, 2006/11/10). Tags: (read: UM160e p.N) = ATS-MA7-SMAF_SMFMulti_UM_160_e; GL-SMAF = ATS-MA7_SMAF_GL_160_e; GL-SMF = ATS-MA7_SMF_GL_160_e; IM100 = ATS-MA7_IM_100 (Japanese only, no English file); ATSe = MA7ATS_e; UM160j / UM162j = Japanese user manuals; HV-GL100e / HV-JP203e = HV-Script docs; MCP160e = MCP-MA7 manual. Page numbers are the page markers (they equal the printed page numbers). "Inference" marks my own reading, not a document statement. Folder: text/SMAF Authoring Tool/ATS-MA7-SMAF/.

### 1.1 What the tool is

| Item | Statement | Source |
|---|---|---|
| Purpose | Application for authoring, correcting and verifying content for mobile phones. Converts SMF and/or WAVE audio into SMAF (Synthetic Music Mobile Application Format), edits voices, edits management information, adds sound effects, assigns effect parameters and 3D positioning parameters. Also creates "SMF with voice information" for the SMF-Multi format used by game applications | (read: UM160e p.2) |
| Target chip | Yamaha MA-7 synthesizer LSI for mobile phones; the tool contains an "MA-7 emulator" | (read: GL-SMAF p.6; UM160e p.17 Option>Reset "Resets the MA-7 emulator") |
| OS (160) | Windows XP, Windows 2000; Pentium 4 2.0 GHz or faster; 256 MB RAM; 300 MB disk | (read: UM160e p.2) |
| OS (162, Japanese) | Windows 2000 removed, Windows Vista added; Pentium 4 2 GHz+, Pentium M 1 GHz+ (Vista column lists Pentium 4 2.4 GHz+ and 512 MB+); 300 MB disk | (read: UM162j p.2) |
| Package contents | MA7ATS.pdf, Doc (release note, installation manual, SMAF GL, SMF GL, user's manual, HV-Script CN/GL/JP specs, MCP-MA7 manual), Installer\Setup.exe, Sample (sample files), VirtualMIDI-driver | (read: ATSe p.1) |
| Install | Run Installer\Setup.exe (wizard "YAMAHA ATS-MA7-SMAF"), choose folder, "Everyone" or "Just me" (default Just me). Virtual MIDI driver (YVMIDIInstaller.exe) only needed when a sequencer is used together with the tool; not needed standalone | (read: IM100 p.3-7) |
| MIDI device | To hear the MA-7 emulator from a sequencer, the Virtual MIDI driver is required; use port "0" of the Virtual MIDI Device | (read: UM160e p.9; GL-SMAF p.9) |
| Recommended sequencers | Yamaha SOL, SOL2, XGWorks ST | (read: GL-SMAF p.7; GL-SMF p.7) |
| Template MIDI files named | all_meta_exclusive.mid (meta/sysex entry examples), format1_template.mid (Format 1 template with an event in every track) | (read: GL-SMAF p.17, p.44) |
| Companion player | MCP-MA7 "Contents Player" (shortcut "SMAF-Player-S"): plays *.mid and *.mmf on the MA-7 emulator, list stored as *.m7l, tempo/key control, LED/vibrator display, Multi Play bar for SMF; *.m7p can be listed but not played; double click of *.mid or *.m7p starts the Authoring Tool | (read: MCP160e p.4-7) |
| Release history of the UM | 1.0.0 2005/12/27 first; 1.5.1 2006/04/25 (Wide/DRC bar, Karaoke, Replace SMF, Seek slider, Device Control bar); 1.5.1.1 Type Setting dialog text; 1.6.0 2006/11/09 (Window Layout, Mixer adjustment mode, Import/Export from Library, All Sound Off) | (read: UM160e p.6) |

### 1.2 Modes: SMAF versus "SMF (Multi)"

The Type Setting dialog appears at start-up; only "Format Type" can be changed there. (read: UM160e p.11)

| Field | Values | Meaning | Source |
|---|---|---|---|
| MA Type | "MA-7" (display only) | chip family | (read: UM160e p.11) |
| Format Type | "SMAF" or "SMF" | SMAF creates *.mmf; "SMF" creates "SMF (Multi)" i.e. SMF with voice data for game use | (read: UM160e p.11) |
| Format Sub Type | "Generic" (display only in the dialog); Preference says the letter shown depends on the license; GL says change it according to the target mobile carrier | carrier variant | (read: UM160e p.11, p.78; GL-SMAF p.11) |
| Contents Type | "Normal" (display only) | only one tone generation mode exists | (read: UM160e p.11, p.8) |

How SMF output differs from SMAF output in this tool:

| Aspect | SMAF mode | SMF (Multi) mode | Source |
|---|---|---|---|
| Output file | *.mmf (Export to SMAF) | *.mid with voice information (Export to SMF) | (read: UM160e p.10, p.15) |
| Saved data | "entire effect setups can be saved together" | "some data cannot be saved except Voice, Mixer, and some effect setups" | (read: UM160e p.10) |
| Input SMF format | Format 0 or Format 1. Internal model: Format 1 with 33 tracks (1 master + 16 Normal + 16 Audio) | Format 0 only | (read: GL-SMAF p.10; GL-SMF p.9) |
| Setup measure | Position before Start Point (cue marker "START"); if none, Start Point is inserted before first note automatically | Strict recipe: SMF Format 0, tick 0 has tempo 240, beat 1/4 and "GM1 System ON", real tempo at beginning of second measure after that, real beat at second measure; playback starts from second measure. Otherwise tool puts setup measure at time zero and shifts first measure to second | (read: GL-SMAF p.10, p.35; GL-SMF p.9) |
| Audio tracks (stream PCM), note 0-12/92-110 | Supported (16 audio tracks, 2 simultaneous) | Not in applicable events; drum notes valid 13..91 only | (read: GL-SMAF p.10, p.22; GL-SMF p.16) |
| HV, 3D, Karaoke, SFX change events, text and copyright meta, Start/Stop cue, 3D path CC 4FH, Audio panpot sysex | Supported | Not listed in the SMF GL event table (ignored: "MIDI events not described in this table are ignored") | (read: GL-SMAF p.21; GL-SMF p.15) |
| GM System ON/OFF sysex | Not in SMAF table | GM1 ON, GM1 OFF, GM2 ON are handled; tool erases all GM System messages in the music and inserts "GM1 System ON" | (read: GL-SMF p.15, p.29) |
| ROM voice assignment | Replaced by RAM voice in ATS-MA7-SMAF (Table 4 note *5: "does not go for ATS-MA-7-SMAF") | same note: generated SMF has no voice properties for ROM voices, timbre depends on sound generator, except ATS-MA7-SMAF | (read: GL-SMAF p.25; GL-SMF p.19) |
| RAM limit | 16,382 bytes, error when exceeded | 16 kbytes (16,382 bytes) by tool; at playback RAM is reserved in 4 kbyte units | (read: GL-SMAF p.53; GL-SMF p.34) |
| Total length after conversion | 20 msec to 2000 sec; outside is error | same; "prohibits the conversion to SMF" | (read: GL-SMAF p.52; GL-SMF p.33) |
| Time base | fixed to 4 ms when converting to SMAF | not stated in SMF GL | (read: UM160e p.9; GL-SMAF p.10) |
| Event density, SMAF size | Density limit blocks SMAF save; file size > 2 MB not reliably playable | not stated for SMF | (read: UM160e p.23; GL-SMAF p.52) |

Note: the SMF mode letter "SMF" in the Type Setting dialog is described as "SMF (Multi)" only; the documents never define the word "Multi" beyond "SMF-Multi format for game applications" and "SMF with voice information" (read: UM160e p.2, p.11).

### 1.3 Application window, bars and menus

Multiple projects can be open at once; copy and paste works between projects. Bars (except Status Bar) can be dragged to rearrange; View menu shows or hides them. (read: UM160e p.12)

#### File menu (read: UM160e p.15)
| # | Command | What it does |
|---|---|---|
| 1 | New | new MA-7 Project File (*.m7p) |
| 2 | Open... | open *.m7p; load "ALL" (Contents + Library), "Contents" only or "Library" only |
| 3 | Save | save *.m7p |
| 4 | Save As... | save *.m7p under another name (Japanese UM: can save Contents and Library separately) (read: UM160j p.17) |
| 5 | Import | submenu: SMF (*.mid), SMAF (*.mmf), voice file (*.vm5/*.vm7) |
| 6 | Export | submenu: SMF (*.mid), SMAF (*.mmf), voice file (*.vm7) |
| 7 | Exit | quit |
| 8 | Import SMF... | import *.mid |
| 9 | Replace SMF | import *.mid while choosing per setting group "Replace" or "Retain"; an ALL button toggles all radio buttons at once. Karaoke was added to this dialog in 1.5.1 (read: UM160e p.6). The list of groups is in a figure and not in the text |
| 10 | Import Voice File | *.vm5/*.vm7 |
| 11 | Export to SMF... | save *.mid |
| 12 | Export to SMAF... | save *.mmf |
| 13 | Export to Voice File | save *.vm7 |

Project file *.m7p: "Project File Function is a new function of MA-7 Authoring Tool": a group of files holding each song's voice data, 3D data, effect data (and HV data per Japanese text) including directory names. (read: UM160e p.15; UM160j p.17)

#### Edit, View, Window, Option, Help
| Menu | Items | Source |
|---|---|---|
| Edit | Undo, Redo, Copy, Paste (Copy/Paste grayed when nothing selected) | (read: UM160e p.16) |
| View | Toolbar, Status Bar, Volume Bar, Transport Bar, Preference Bar, Contents Information Bar, HV Bar, Device Control Bar, RAM Size Report Bar, Event Density Report Bar, Peak Meter Bar, Track View Bar; Contents sub-menu with tabs Information, Tr. Status, Voice, Audio, HV Voice, HV-Script, Effect, Karaoke; "Docking Contents Window" detaches the front tab into its own window | (read: UM160e p.16) |
| Window | Cascade, Tile, Arrange (icons), Layout, Mixer, Library/Contents toggles, list of active windows | (read: UM160e p.17) |
| Window > Layout | "Setting" dialog saves window positions in up to 5 patterns (A to E): choose layout number by check box, [Set] saves, [Clear] returns to default, name can be set; "Default" and "A-E" switch layouts | (read: UM160e p.17) |
| Option | Preference... (dialog p.78), Reset (resets MA-7 emulator) | (read: UM160e p.17) |
| Help | About MA-7 Authoring Tool, link to "Yamaha SMAF GLOBAL" web site | (read: UM160e p.18) |
| System menu (title bar icon) | Restore, Move, Size, Minimize, Maximize, Close (Alt+F4 / Ctrl+F4) | (read: UM160e p.13) |

The 1.5.1 history says a "Wide/DRC bar" was added, but the 1.6.0 View menu does not list it and the 1.6.0 GL says the Wide and DRC parameter sections were deleted (read: UM160e p.6, p.16; GL-SMAF p.5).

#### Bars
| Bar | Items, values | Source |
|---|---|---|
| Tool Bar | New, Open, Save, Import SMF, Replace SMF, Export to SMF, Export to SMAF, Copy, Paste, Undo, Redo, SendAll (send all registered parameters to the emulator at once), About | (read: UM160e p.19) |
| Volume Bar | Setting (Default, A to E) with Set (store); Output Mode Headphone or Speaker ("unless set correctly the 3D effect may not appear"); Peak Gain: -12 to 0 dB | (read: UM160e p.19) |
| Transport Bar | Rewind, Stop, Play, Repeat (Rp), position indicator in beat format (editable), Phrase List (Ph, active when SMF has rehearsal marks), Seek slider (draggable during playback), Playback Frequency 48 kHz / 44.1 kHz / 32 kHz / 22.05 kHz for the emulator | (read: UM160e p.20) |
| Device Control Bar | Tempo Control TC 25 to 400 % (list, applied immediately); Key Control KC -12 to +12 semitones; both "not inherited in SMAF". LED lamp (display) and LED Blinking Cycle: Default (no blink) / 18 / 16 / 12 / 8 / 4 Hz. Vib. lamp and Vib. cycle: Default (no blink) / 2.25 / 2.0 / 1.5 / 1.0 / 0.5 Hz | (read: UM160e p.20) |
| Contents Information Bar | Copy Status and Edit Status check boxes: Edit (Editable), Save (Savable), Trans. (Transferable) | (read: UM160e p.21) |
| Preference Bar | display of MA Type, Format Type, Format Sub Type, Contents Type | (read: UM160e p.21) |
| RAM Size Report Bar | RS[B] total RAM in bytes, Calc. button. Updated on: Voice Edit OK, SMF import, voice paste into Contents voice list, Import from Voice List, Preference OK, Calc. | (read: UM160e p.22) |
| HV Bar | HV Type: language chosen from the OS | (read: UM160e p.23) |
| Event Density Report Bar | Calc.; AD average density; MD max density; MDP max density position (ms); STM max stream PCM unit bytes (bytes/sec; 1 Hz = 1 byte/sec; shown only when saved as SMAF; 0 when no stream PCM; not shown for "Direct Play") | (read: UM160e p.23) |
| Peak Meter Bar | log or linear scale, update period, peak level of digital output | (read: UM160e p.24) |
| Status Bar | message area; TL total length (start point to end point, with whole sequence length in brackets; no start point means head of data, no end point means last data); SZ size of the SMAF when saved or imported; copyright | (read: UM160e p.24) |

### 1.4 File types opened and saved

| Extension | Meaning | Operation | Source |
|---|---|---|---|
| *.m7p | MA-7 Project File: whole working set (contents + library) | New/Open/Save/Save As | (read: UM160e p.15) |
| *.mid | Standard MIDI File (Format 0 or 1 for SMAF; Format 0 for SMF GL) | Import SMF, Replace SMF, Export to SMF | (read: UM160e p.15; GL-SMF p.9) |
| *.mmf | SMAF file | Import, Export to SMAF | (read: UM160e p.15) |
| *.vm7 | MA-7 voice bank file (normal and drum voice banks) | Import/Export bank voice file, Export to Voice File | (read: UM160e p.30-31) |
| *.vm5 | MA-5 legacy voice file, import only | Import Voice File | (read: UM160e p.15) |
| *.sm7 / *.sm5 | Audio File (all audio list waveforms); sm5 legacy import | Audio list Import/Export | (read: UM160e p.33, p.50) |
| *.wav | WAVE source for voice waveform or audio; converted to 4-bit ADPCM, 8-bit PCM or 16-bit PCM | New in Wave/Audio list | (read: UM160e p.32-33) |
| *.sf7 | Effect parameter file (ALL, SFX1 only or SFX2 only) | Import/Export Effect Parameter file | (read: UM160e p.48) |
| *.csv | 3D Event CSV (3D pattern) ; also voice+wave parameter CSV text export from selected voices | 3D Pattern Edit Open/Save; "Export text file from Selected Voice" | (read: UM160e p.67, p.30) |
| *.hvp / *.hv5 | Bank HV Voice file / All HV Voice file | Import/Export Bank HV Voice File | (read: UM160e p.34, p.51) |
| *.hs5 | Multi HV-Script file (all scripts) | Import/Export Multi HV-Script File | (read: UM160e p.35, p.52) |
| *.hvs | single HV-Script file | HV-Script Edit dialog open/save/play | (read: UM160e p.77) |
| (any) | Karaoke Option Data, 1 to 65533 bytes, any file format | Karaoke tab File Load | (read: UM160e p.54) |
| *.m7l | MCP-MA7 playlist (player, not the tool) | MCP | (read: MCP160e p.4) |

Inconsistency: Library HV Voice tab says Import loads *.hv5 or *.hvp and Export saves *.hv5 only; Contents HV Voice tab says Export saves *.hvp (read: UM160e p.34, p.51).

### 1.5 Library window and Contents window

Library window (stores libraries) has 7 tabs: Information, Voice (Normal/Drum/Voice Wave radio buttons), Audio, HV Voice, HV-Script, 3D Pattern, Effect. Contents window (what the song uses) has tabs Voice, Effect, Audio, HV Voice, HV-Script, Information, Tr Status, Karaoke, plus Track View. (read: UM160e p.25-26, p.38)

Voice registration to contents is automatic: when an SMF is loaded the tool reads Bank Select and Program Change; matching Library voices are copied to the Contents window; if Bank/Program is inappropriate a substitution table (GL Table 4) adds or changes them; when the SMF is reloaded, voices no longer used are deleted automatically. (read: UM160e p.83; GL-SMAF p.12)

#### 1.5.1 Library: Information tab (default information) (read: UM160e p.27)
Double click a cell to edit (combo box per item). 18 items:
| # | Item | Meaning |
|---|---|---|
| 1 | Contents Class | set/displayed |
| 2 | Contents Type | set/displayed |
| 3 | Code Type | code type of the information output to the SMAF Optional Data Chunk; combo box |
| 4 | Language Type | language of the text when Unicode is chosen as Code Type |
| 5 | Language Carrier | shown as "-" |
| 6 | Vender's Name | text |
| 7 | Carrier's Name | text |
| 8 | Category Name | text |
| 9 | Song Title | text |
| 10 | Artist's Name | text |
| 11 | Words by | lyricist |
| 12 | Composed by | composer |
| 13 | Arranged by | arranger |
| 14 | Copyright | text |
| 15 | Copyright Managed by | manager group |
| 16 | Management Information | text |
| 17 | Data Created | date |
| 18 | Data Revised | revision information |
The text lists no value lists for Code Type or Contents Class; those are in a pop-up menu figure only. The Contents Information tab (7.3.8) shows the same Item/Data list for the song and is editable. (read: UM160e p.53)

#### 1.5.2 Voice tab (Library) (read: UM160e p.28-32)
| Sub-tab | Columns / behavior |
|---|---|
| Normal Voice | BankMSB = 124 fixed; BankLSB 0 to 9; PCh# 0 to 127; On/Off check (send all checked voices to the emulator; voices used by an imported SMF are checked automatically; unchecking sends delete); Type F4 (FM 4 operator), F2 (FM 2 operator), P (PCM); Voice Name (green background when voice uses Filter EG "AL"); double click or Enter opens Voice Edit dialog |
| Drum Voice | BankMSB = 125 fixed; PCh# 0 to 9; Note# 0 to 127; On/Off; Type; Voice Name |
| Voice Wave | per-128 waveform list; Wave ID 0 to 127, or FM Basic Waveform WS15 / WS23 / WS31; Wave Name; Wave Type; Size; Wave ID 66 and above hold sample waveforms initially |
| Pop-up 1 | Copy, Paste (multi-select by drag; paste outside list does nothing) |
| Pop-up 2 (on title) | Send Bank Voice Message (send arbitrary bank), Send Selected Voice Message, Import Bank Voice File (extended voice per bank), Export Bank Voice File (*.vm7), Export text file from Selected Voice (CSV of voice and wave parameters; refused if total size exceeds 4096 bytes or an FM voice uses WS15/23/31), Select Voice (Bank), Cancel Select Voice (ALL), Cancel Select Voice (Bank) |
| Voice Wave pop-up | New (opens Open dialog; no overwrite onto an occupied ID, delete first), Delete (confirmation; error if a voice uses it), Copy Ctrl+C, Paste Ctrl+V, List of used Voice |

#### 1.5.3 Audio tab (Library and Contents) (read: UM160e p.33, p.49-50)
| Column | Meaning |
|---|---|
| Audio ID | corresponds to note number; up to 32 waveforms |
| Audio Name | name |
| Fs[Hz] | sampling frequency |
| Note | note number; selectable values 0 to 12 and 92 to 110 (shown even when unregistered) |
| Audio Type | 4bit ADPCM, 8bit PCM or 16bit PCM, decided at load time by Preference "16bit PCM Audio File Conversion" |
| Binaural | ON for pre-processed 3D audio that must pass through without effect |
| Size | waveform size |
| S/M | Stereo or Mono (stereo can be registered in contents list) |
Pop-up: New, Delete, Copy, Paste; title pop-up: Send Audio Message (confirmation, all waveforms to emulator), Import from Audio File (*.sm7/*.sm5), Export to Audio File (*.sm7).

#### 1.5.4 HV Voice and HV-Script tabs (read: UM160e p.34-35, p.51-52, p.75-77)
| Item | Value | Source |
|---|---|---|
| HV Voice library | Bank# 0 to 9, Voice# 0 to 9, name (renamed only in HV Voice Edit dialog) | (read: UM160e p.34) |
| HV Voice (contents) | PCh# 0 to 15; New/Delete/Copy/Paste; Send HV Voice Message; Import/Export Bank HV Voice File (*.hvp) | (read: UM160e p.51) |
| HV-Script library | up to 640 scripts; Bank# 0 to 9; ID 0 to 63 (ID = note number); name displays 16 one-byte characters; edit dialog not available during playback | (read: UM160e p.35) |
| HV-Script (contents) | ID list, up to 64 scripts; New/Delete/Copy/Paste; Send HV-Script Message (all to emulator); Import/Export Multi HV-Script File (*.hs5) | (read: UM160e p.52) |
| HV Voice Edit dialog | Pch#, Voice Name, Basic Voice Num, Pitch Shift (cent from basic voice), Fix Pitch (fixed pitch in Hz), Prosodic Volume Enable, Formant 1 to 8: graph, level (dB from basic voice), freq (cent from basic voice), WS (waveform), LFO freq, AM depth ON/OFF, VB depth ON/OFF, Clear graph, HV-Script select/view per ID. Edits/plays HV Extended Voice (*.hvp). Numeric ranges not in text | (read: UM160e p.75) |
| HV-Script Edit dialog | Edit box, name, voice type insert at head, optimize (keep line feeds option), auto-insert "S99.S" when a paragraph reaches the 100 byte limit, buttons inserting symbols: ' ^ _ $ (pitch up/down on onset/rhyme), < > (volume up/down), / and = (clear accent), [@ ! ; : +], v (volume), pitch, absolute pitch, speed, L1 (unify syllable length), W (pitch gradient), K (voice type), echo effect, flat/wobble pronunciation, silences (1 space, 2 spaces, with accent/volume change); open/save *.hvs; play, stop, loop, playback volume; add copyright text at script head; add save, edit and transfer restriction information | (read: UM160e p.76-77) |

#### 1.5.5 3D Pattern tab and Effect tab (library) (read: UM160e p.36-37)
3D Pattern list: up to 64 patterns (No. 1 to 64), pattern No. 38 and above hold sample patterns initially; pop-up New/Delete/Copy/Paste; Patch button (Patch Edit dialog; works while real-time playback is performing). Effect list: preset effects in leftmost column (not editable), nine editable user areas to the right; green = reverb type (SFX1), blue = chorus type (SFX2); each row has one "Base type", paste only between same Base type; pop-up Copy/Paste/Send; "Effect Off" button; Effect Block Chart with SFX1/SFX2 buttons.

#### 1.5.6 Contents window specifics
| Tab | Function | Source |
|---|---|---|
| Voice | switch Voice / Voice Wave; Channel filter "ALL" or Ch1 to Ch32; No. (up to 128 voices displayed); C (change flag, blue circle if the voice differs from library voice of same bank); Bank M, Bank L, Pch, Note Number, Name; Type F4/F2/P; AL (Filter EG used); Multi (1 to 5 blocks used, "---" unused, FM shows unused); Wave ID (0 to 127 user, RM0 to RM28 ROM, or "---"; multi-bank lists IDs comma separated); WS15/WS23/WS31 "Used"; TS[B] RAM bytes per voice (shared waveforms not deduplicated, so sum can differ from report bar). Pop-up 1: Copy, Paste, Import from Library/Voice List, Export to Library/Voice List, Paste from Library/Voice List. Pop-up 2: Send Assign Voice Message (all registered voices), Import from / Export to Library/Voice List (whole list at once) | (read: UM160e p.45-47) |
| Effect | Effect Block Diagram; SFX1 (reverb type) and SFX2 (chorus type) rows showing ID, Name, ParamID, Type; Delete, Copy, Paste, Paste from Library/Effect List; Send Effect Message; Import Effect Parameter file (ALL or SFX1 or SFX2); Export (ALL or SFX1 or SFX2) *.sf7 | (read: UM160e p.48) |
| Audio | as library Audio list | (read: UM160e p.49-50) |
| HV Voice, HV-Script | see 1.5.4 | (read: UM160e p.51-52) |
| Information | per-song copy of Item/Data list | (read: UM160e p.53) |
| Track Status | per track 1 to 32 columns: KS (key control), VS (vibration sync), LED-R, LED-G, LED-B, Solo, Mute, HV (HV channel). The manual text for LED-G and LED-B says "LED-R" (typo) | (read: UM160e p.53) |
| Karaoke | Guide Channel check box per track (scoring reference melody); Option Data: file name, size, Load (1 to 65533 bytes, any format), Clear | (read: UM160e p.54) |

#### 1.5.7 Track View (read: UM160e p.39-43)
| Element | Behavior |
|---|---|
| Track View bar | Event position (Measure:Beat:Tick, typed entry allowed); View Filter dialog (choose tracks/events shown); 3D Enable check box (decides export of 3D events); Edit 3D Patch button (disabled if 3D Enable is off); Div (tick resolution of loaded file) |
| Scale | Start point (drag; playback starts here; measure before it is the setup measure), Cursor (red), measure and beat scale, End point (drag), Zoom |
| Master Track | three tracks: 3D (events sorted ID0 to ID3; right-click: Split 3D Pattern, Joint 3D Pattern, Edit 3D Pattern, Paste from Library/3D Pattern), Effect (SFX1 events above, SFX2 below; "Add Effect Setting Change"), Karaoke (up to 16 scoring sections Karaoke[P0] to [PF], ribbon drawn by "Add new Karaoke Scoring section", drag ends to resize; exclude musical breaks) |
| Normal track | note events green; HV notes lime; normal note events cannot be edited in the tool; HV notes draggable, show HV-Script ID#; right-click "Add Note Event" (needs a registered HV-Script) and "Add 3D Setting Change" |
| Audio track | blue events with Audio ID#; draggable; "Add Note Event" (needs registered audio) and "Add 3D Setting Change". Pasting audio creates note events automatically; length can be changed |
| Edit operations | Cut, Copy, Paste, Delete, Undo, Redo on: 3D Pattern, 3D Movement, SFX Setting Change, Karaoke Guide Evaluation Interval, 3D Path Setting Change, HV Note, Audio Note; Split/Join for 3D patterns (read: GL-SMAF p.15) |

#### 1.5.8 Mixer (read: UM160e p.80)
Per channel: MSB, LSB, PCh (first values), Pan (at song start), D / R / C send level sliders (Dry, Reverb SFX1, Chorus SFX2), Send Mute (temporarily nulls effect by muting send levels of all tracks), Send Clear (sets send level 0 for all tracks), channel Mute, Solo, Volume. Adjustment Mode: "Only Setup Measure (Legacy)" (mixer events written at the start of the song), "To Last Measure" (shows the maximum value of the song and reflects the change over all events), "No Adjust" (sliders masked). Slider Movement: individual or All. Mixer-set values are written as events at song start (read: UM160e p.44).

#### 1.5.9 Preference dialog (read: UM160e p.78-79)
| Section | Setting | Values |
|---|---|---|
| 1 MA Type | target MA type | selection |
| 2 Format Type | display | SMAF/SMF |
| 3 Format Sub Type | display, depends on license | - |
| 4 Contents Mode | display or switch | Normal |
| 5 HV Type | display, from OS | language type |
| 6 Contents Information | Copy Status and Edit Status each with Save / Trans. / Edit check boxes (the explanatory labels in the manual are shifted and inconsistent) | on/off |
| 7 Blink Control | LED cycle, Vib. cycle | as Device Control Bar |
| 8 Pch# Origin | program number display | 0 or 1 (Voice Edit dialog shows 0..127 for origin 0, and "0..128" for origin 1 per the manual) |
| 9 Note Origin (440Hz) | which key is A 440 Hz | A3 or A4 (keyboard note 60 = C3) |
| 10 Event Density | width of the unit time for density | 0.1 s, 0.2 s, 0.5 s, 1.0 s, 1.5 s, 2.0 s |
| 11 16bit PCM Audio File Conversion | conversion when loading a 16-bit file for voice or audio | 16bitPCM to 4bitADPCM, to 8bitPCM, or to 16bitPCM |
| 12 Input/Output Folder Path | folder memory | Individual (each function remembers its folder) or Common |

### 1.6 Voice Edit dialog (FM and PCM) (read: UM160e p.55-65)
Sections: A (common header: Bank MSB, Bank LSB read-only, Pch#, Voice No., Voice Name editable; Bank LSB not shown for drum voices), B (FM or PCM parameters), C (keyboard monitor). A voice with Bank Select LSB 0 (normal) or Program Change 0 (drum) cannot be edited (read: UM160e p.83).

| Group | Parameters (the manual gives few numeric ranges; those given are noted) | Source |
|---|---|---|
| B-1 FM common | LFO frequency; Panpot per voice; Drum Key (actual key of a drum voice); Channel Pan Off (CC10 ignored, voice panpot used); ALG 0 to 7 (0 and 1 are 2-operator, 2 to 7 are 4-operator); algorithm diagram; Op.OFF 1 to 4 (mute operators) | (read: p.57) |
| B-2 Filter EG (all voice types) | enable; Fc0 key-on, Fc1 attack end, Fc2 decay end, Fc3 key-off, Fc4 release cutoff; FAR/FDR/FSR/FRR change rates; XOF ignore key off; SUS hold1 valid; Key Follow; LFO enable, mode, reset, freq, depth; Resonance. Formerly "AL" | (read: p.58) |
| B-3 Operator (per operator, 20 items) | TL, SL, AR, DR, SR, RR, XOF, SUS, KSR, EAM, EVB, MULTI, DT, KSL, DAM 0 to 3 (1.3 / 2.8 / 5.8 / 11.8 dB), DVB 0 to 3, FB (feedback, modulator side only), WS (FM basic waveform) | (read: p.59) |
| B-4 Freq. FIX | per operator 1 to 4: enable, Key, Fine (available in all FM voices in MA-7) | (read: p.60) |
| B-5 PCM Wave Assign | Bank1 to Bank5 Wave ID and four Border Notes between banks (multi-bank: keyboard split into up to 5 blocks); "---" when no Wave ID | (read: p.61) |
| B-6 PCM element | Element tabs 1 to 5; LFO, Panpot, Channel Pan Off; waveform display; Fs (playback frequency at C(60)); LP loop point; EP end point (4-bit ADPCM: 1 <= EP <= sample count and >= LP; 8-bit and 16-bit PCM: 0 <= EP <= sample count - 1 and >= LP; EP 0 may produce no sound; LP/EP editable only when a Wave ID is set or RM is checked) | (read: p.62) |
| B-7 PCM Filter EG | same as B-2 | (read: p.62) |
| B-8 Amplitude EG | TL, SL, AR, DR, SR, RR, XOF, SUS, KSR, EAM, EVB, KSL, KSO, DAM, DVB (labels FAR/FDR/FSR/FRR in the table are manual errors) | (read: p.63) |
| B-9 Pitch EG (PCM only) | enable; PEG0 key-on, PEG1 attack end, PEG2 decay end, PEG3 key-off, PEG4 release pitch amounts; PAR/PDR/PSR/PRR rates; XOF, SUS | (read: p.64) |
| C keyboard | click keyboard to audition (C-1 to G9 via scroll; default C2 to D6 shown; note 60 = C3), MV master volume, Mod, Vel, "before the change" switch (hear unedited voice), Element 1 to 5, Drum Key assign key, All Sound Off (stops sound of the selected track) | (read: p.65) |

Voice type letters: F4 = FM 4-operator, F2 = FM 2-operator, P = PCM (read: UM160e p.29). Appendix types also use ROM, RAM, Noise, WT (read: UM160e p.91-92). EG parameter values change with the rate rules in Part 3.

### 1.7 Effects, 3D, Karaoke, HV in the tool
#### Effects (read: UM160e p.7, p.37, p.44, p.74)
Two effectors: SFX1 reverb system, SFX2 chorus system and variation system, used simultaneously for one content, connected in serial or parallel (the connection setting is not described in text). Parameters can be changed during playback via Effect track events (SFX Setting Change sysex). Channel send levels: CC90 Dry, CC91 Reverb (SFX1), CC93 Chorus (SFX2). Effect Edit dialog: Base Type, Bank, Effect Name, base-type specific Parameters, SFX1 Return and Pan, SFX2 Return, Pan and "To Reverb" (send level SFX2 to SFX1), Send button. Library flow: Effect library, copy to contents Effect tab, Mixer sets send levels at song start, SFX change events on the Effect track mid-song.

#### 3D (read: UM160e p.7, p.66-73)
Four virtual sound generators ID0 to ID3; per-channel output path: LR (wide stereo), ID0..ID3, or Binaural (audio only; other channels set to Binaural behave as LR). Path cannot be changed during a song in the UM ("Be sure to set at the head of the song") but the SMAF GL says it can be changed if a 3D Initial Path Setting message reserves resources at the start (disagreement, see Part 4). Patch Edit dialog: CH 1 to 16, choose LR or ID0 to ID3, 3D initial position (default all 1 m in front), Send. 3D Pattern Edit dialog: name, View Filter (ID ALL, ID0 to ID3), Open/Save CSV, event list (time signature column, Meas, Beat, Tick, ID, Dist, Azimuth, Elevation; icons for current event and XZ/XY view on/off; max 256 points per ID), edit controls (Time M.B.T., Setting Type 3D Position or TimeSignature (library only), Spherical or Cartesian tabs, Set button for Cartesian, Add/Update/Delete, Undo/Redo), position viewer (XZ and XY, drag points, index numbers, trajectory lines, axis reverse X/Y/Z, zoom radius 0.05, 1, 2, 4, 6, 8, 10 or 12.75 m, default 12.75), Send (to board), Patch, OK/Cancel (Cancel asks to confirm when edited; Esc, Alt+F4, X count as Cancel). Ranges in Part 3.

#### Karaoke (read: UM160e p.42, p.54; GL-SMAF p.39)
Guide Channel assignment (one or more tracks, application dependent), scoring sections P0 to Pf on Karaoke track, Option Data file 1 to 65533 bytes. Same settings via native meta events.

#### HV (read: UM160e p.43, p.84; GL-SMAF p.13, p.49)
Mark one track as HV channel (Tr.Status HV check, or HV Channel Setting meta event); put HV notes (note 0..63 = HV-Script ID 0..63); register HV-Scripts in Contents HV-Script tab and HV extended voices in HV Voice tab. Not pronounced unless the script is registered; without extended voice registered it speaks in voice K0.

### 1.8 Information embedding (read: UM160e p.85, p.87; GL-SMAF p.16, p.54-55)
Text meta event (FF 01) with XF Information Header "XFln:<lang>:Song Title:Composer:Lyricist:Arranger:Performer:Programmer" and Copyright Notice (FF 02) are taken into the Information tab. Mapping: Song Name to Song Title, Composer to Composed by, Lyricist to Words by, Arranger to Arranged by, Performer to Artist's Name, Copyright Notice to Copyright. Language codes: L1 (Latin 1, ASCII + ISO 8859-1), JP (Shift-JIS), KR (ISO-2022-KR). Song name rules: use full-width characters for alphabet, yomigana in full-width hiragana inside single-byte parentheses, ruby in single-byte brackets, "/" for line breaks; composer names separated by space (first/last) and "/" (multiple); control characters of the XF header (comma, [, /) are treated as plain characters in Texts. Only one Text and one Copyright event, at top of the setup measure.


## 1.6 ATS-MA7 MFi edition and MCP-MA7



Scope note. This file covers (A) the MFi variant of the Yamaha MA-7 Authoring Tool ("ATS-MA7-MFi", manual title "MA-7 オーサリングツール ユーザーズマニュアル (MFi_N 版)") and (B) MCP-MA7, the contents player bundled with it. Documents are Japanese (MFi variant) and English (MCP-MA7 SMAF/standalone). Translation is mine. The SMAF/SMF Multi variant of the same tool is covered in another study; comparisons to it below come from a limited look at the English SMAF UM (se: ATS-MA7-SMAF_SMFMulti_UM_160_e) and are marked.

Source keys used in tags:

| key | file | version/date |
|---|---|---|
| UM130 | ATS-MA7-MFi(N)_UM_130 (MFi_N edition user's manual) | cover says Ver.1.3.0, 2006/11/13; its revision table lists 1.6.0 (typo-like mismatch) (read: UM130 p.1, p.7) |
| UM131 | ATS-MA7-MFi_N__UM_131 | Ver.1.3.1, 2008/03/25 (read: UM131 p.1) |
| GL130 | AT-MA7_MFi_GL_130 (content production guideline, MFi edition) | Ver.1.3.0, 2006/11/10 (read: GL130 p.1) |
| IM100 / IM120 | ATS-MA7_IM_100 / _120 (install manual) | 1.0.0 2005/12/16; 1.2.0 2008/03/25 (read: IM120 p.1) |
| PKG | MA7ATS.txt (package contents) | Ver.1.3.0, 2006/11/20 (read: PKG p.1) |
| MCPm160 / MCPm161 | MCP-MA7_ATS-MFi_UM_160 / 161 (Japanese) | 1.6.0 2006/11/10; 1.6.1 2008/03/25 |
| MCPe160 | MCP-MA7_ATS-SMAF_UM_160_e (English, SMAF edition) | 1.6.0 2006/11/07 |
| MCPe162 / MCPj162 | MidRadio MCP-MA7_UM_162_e / MCP-MA7_UM_162 (standalone player manual) | 1.6.2 2007/12/06 |
| se | ATS-MA7-SMAF_SMFMulti_UM_160_e (another study's document, used only for contrast) | 1.6.0 |

Page numbers are the "===== page N =====" markers in the text files.

### 1.1 What the MFi variant is

| item | statement | source |
|---|---|---|
| Purpose | Application to create, edit and verify content for mobile terminals. Converts SMF (Standard MIDI File) and WAVE files to the MFi format, with voice editing, effect (reverb/chorus type) assignment, effect parameter creation and 3D positioning | (read: UM130 p.2) |
| Target chip | Yamaha mobile sound LSI MA-7; the guideline says the tool converts SMF written to the guideline into the "carrier format" | (read: GL130 p.6) |
| What "MFi" is in these documents | The documents never spell out the word; they call it "MFi format" and write the file extension *.mld. The tool "creates, plays and saves" MFi from an imported SMF | (read: UM130 p.2, p.11) |
| What "N" means | MCP-MA7 manuals say "MFi: only files for NEC mobile terminals can be played correctly" and "MFi(N)". So N in "MFi_N" / "MFi(N)" is the NEC flavour of MFi. The manuals do not mention NTT DoCoMo or i-mode anywhere (grep of UM130, GL130, MCP files found no such word) | (read: MCPm160 p.2, p.4; MCPe162 p.2, p.4; UM130 cover p.1) |
| Terminal hint | GL130 mentions "terminals in N902 mode" have no LED RGB support; LED must be set all-on or all-off for them | (read: GL130 p.25) |
| Name of the tool in start menu | Shortcut icon "ATS-MA7-MFi" | (read: UM130 p.11) |
| Package | Package called "ATS-MA7-MFi-N"; contents: MA7ATS.pdf, Doc (release note, install manual, MFi guideline, UM, Japanese HV-Script format spec, MCP-MA7 UM), Installer/Setup.exe, Sample (sample files), VirtualMIDI-driver | (read: PKG p.1) |
| Environment | Windows XP / Windows 2000 (UM130) ; Windows XP / Vista (UM131, 2000 removed). CPU Pentium 4 2 GHz+ (UM130) ; UM131: Pentium 4 2 GHz, Pentium M 1 GHz or compatible, with 256 MB RAM and Pentium 4 2.4 GHz with 512 MB (the extracted layout pairs CPU lines and memory lines; pairing is my reading). Free disk 300 MB | (read: UM130 p.2; UM131 p.2) |
| Multiple projects | Several song projects can be open at once; copy and paste between them | (read: UM130 p.12, p.15) |
| Install | Run Setup.exe (wizard: Next, destination folder, Install, Finish). Virtual MIDI driver (YVMIDIInstaller.exe) only needed if a sequencer is used with the tool | (read: IM120 p.3-8) |

#### Variant letters and names

| letter / name | meaning as stated | source |
|---|---|---|
| MFi | carrier format output of this tool, extension .mld | (read: UM130 p.11, p.15) |
| MFi(N), MFi_N | MFi for NEC terminals (inferred from the MCP wording "only NEC terminal files play correctly") | (read: MCPm160 p.2) |
| MA-7 | the sound LSI the tool emulates; "MA-7 Emulator" is the engine inside the tool and MCP | (read: UM130 p.2, p.18; MCPm160 p.2) |
| MFi-MA5 | predecessor mentioned as comparison baseline ("changes from MFi-MA5") | (read: UM130 p.8-9) |
| ATS | Authoring Tool Software; GL130 p.35 says "ATS version" simulates 3D by pan and volume | (read: GL130 p.35) |
| F4 / F2 / P | voice Type column: 4-operator FM, 2-operator FM, PCM | (read: UM130 p.29, p.47) |
| ROM / RAM / Noise (in voice map) | voice-map "Type" for GM list entries: F4, ROM, RAM, Noise (explanation not given in text) | (read: UM130 p.89) |
| SFX1 / SFX2 | two effect units: SFX1 reverb type, SFX2 chorus/variation type | (read: UM130 p.8, p.37) |
| KS / VS / LED | per-track key control, vibration sync, LED sync | (read: UM130 p.52, p.82) |
| HV | the voice-synthesis ("HV") channel/voice/script feature | (read: UM130 p.73-74, p.81) |
| TC / KC | Tempo Control / Key Control | (read: UM130 p.20) |
| RS / AD / MD / MDP / STM / TL / SZ | RAM size, average density, max density, max density position, stream PCM, total length, MFi size (status readouts) | (read: UM130 p.22-24) |

#### Differences versus the SMAF variant (contrast with se, limited check)

| aspect | MFi variant | SMAF/SMF Multi variant | source |
|---|---|---|---|
| Output file | MFi *.mld only | SMAF *.mmf and SMF (Multi) | (read: UM130 p.15) vs (read: se p.15) |
| Startup | goes directly to the main window (manual shows no dialog) | Type Setting dialog (MA type "MA-7", Format Type SMAF or SMF, sub type "Generic", contents type "Normal") | (read: UM130 p.11) vs (read: se p.11) |
| Content information | 8 items: Protection Availability, MFi Version, Code Type, Title, Date Created, Copyright, Author info, Provider info | many items: Contents Class, Contents Type, Code Type, Language Type, Language Carrier, Vender's Name, Carrier's Name, Category Name, Song Title, Artist's Name, Words by, Composed by, Arranged by, Copyright, Copyright Managed by, ... | (read: UM130 p.27) vs (read: se p.27) |
| Import | SMF, MFi (*.mld), voice files | SMF, SMAF (*.mmf), voice files | (read: UM130 p.15) vs (read: se p.15) |
| Header bar label | "Preference bar: Format Type / Format Sub Type / Contents Mode" | same idea | (read: UM130 p.21) |
| Timebase | 4 ms fixed on MFi conversion | not checked | (read: UM130 p.10) |
| Max tempo etc. | see Part 3 (UM and GL disagree) | not checked | (read: UM130 p.10; GL130 p.10) |
| Link to HV | Japanese HV-Script format spec HV-Script_JP supplied | not checked | (read: PKG p.1) |

### 1.2 ATS-MA7-MFi (the authoring tool)

#### 1.2.1 Main window, bars, windows

| element | content | source |
|---|---|---|
| Application window | holds Library window and Contents window, plus Voice Edit, 3D Pattern Edit, Patch Edit, Effect Edit, HV Voice Edit, HV-Script Edit, Preference, Mixer, About dialogs. Bars are movable and can be hidden except Status Bar | (read: UM130 p.12, p.25) |
| Library window (library storage data) | 7 tabs: Information (Default Information), Voice, Audio, HV Voice, HV-Script, 3D Pattern, Effect | (read: UM130 p.26) |
| Contents window (data used in this content) | 7 tabs: Voice, Effect, Audio, HV Voice, HV-Script, Information, Tr. Status; plus Track View | (read: UM130 p.38) |
| Bars | Toolbar, Status Bar, Volume Bar, Transport Bar, Preference Bar, HV Bar, Device Control Bar, RAM Size Report Bar, Event Density Report Bar, Peak Meter Bar, Track View Bar (only when Contents window selected) | (read: UM130 p.16) |
| Docking Contents Window (View menu) | detaches the front tab from Contents window | (read: UM130 p.16) |
| Title bar / system menu | standard Windows (restore, move, size, minimize, maximize, close). Title bar shows current file name | (read: UM130 p.13) |

#### 1.2.2 Menus

| menu | command | what it does | source |
|---|---|---|---|
| File | New | new MA-7 project file (*.m7p). Many projects open at once | (read: UM130 p.15) |
| File | Open... | opens *.m7p; can load ALL (contents and library), Contents only, or Library only | (read: UM130 p.15) |
| File | Save / Save As... | saves *.m7p; Save As can split into Contents or Library information | (read: UM130 p.15) |
| File | Import | submenu: SMF (*.mid), MFi (*.mld), voice file (*.vm5 / *.vm7) | (read: UM130 p.15) |
| File | Export | submenu: SMF (*.mid), MFi (*.mld), voice file (*.vm7) (the listed submenu items below are Export MFi... and Export Voice File; whether an SMF export item exists is not shown) | (read: UM130 p.15) |
| File | Import SMF... | reads SMF (*.mid) | (read: UM130 p.15) |
| File | Replace SMF | reads SMF; per category of tool setting choose Replace or Retain; ALL button sets all at once | (read: UM130 p.15) |
| File | Import Voice File | reads *.vm5 / *.vm7 | (read: UM130 p.15) |
| File | Export MFi... | writes MFi (*.mld) | (read: UM130 p.15) |
| File | Export Voice File | writes *.vm7 | (read: UM130 p.15) |
| File | Exit | quit | (read: UM130 p.15) |
| Edit | Undo / Redo / Copy / Paste | Copy greyed when nothing selected | (read: UM130 p.16) |
| View | Toolbar, Status Bar, Volume Bar, Transport Bar, Preference Bar, HV Bar, Device Control Bar, RAM Size Report Bar, Event Density Report Bar, Peak Meter Bar, Track View Bar | show/hide, check mark when active | (read: UM130 p.16) |
| View | Contents > Information, Tr. Status, Voice, Audio, HV Voice, HV-Script, Effect; Docking Contents Window | show/hide tabs | (read: UM130 p.16) |
| Window | Cascade, Tile, Arrange (icons at bottom) | arrange windows | (read: UM130 p.17) |
| Window | Layout > Setting... | save window positions, max 5 patterns A to E; check box selects layout, Set saves, Clear resets, layouts can be named | (read: UM130 p.17) |
| Window | Layout > Default, A-E | restore initial or saved layout | (read: UM130 p.17) |
| Window | Mixer | show/hide Mixer window | (read: UM130 p.17) |
| Window | Library/Contents | show/hide those windows | (read: UM130 p.17) |
| Window | List of Active Windows | choose active window, check mark on active | (read: UM130 p.17) |
| Option | Preference... | opens Preference dialog | (read: UM130 p.18) |
| Option | Reset... | resets the MA-7 emulator | (read: UM130 p.18) |
| Help | About MA-7 Authoring Tool... | version dialog | (read: UM130 p.18, p.78) |
| Help | Yamaha SMAF GLOBAL | opens the Yamaha SMAF Global web site | (read: UM130 p.18) |

Project file *.m7p: "a database newly introduced with the MA-7 authoring tool": one setting file holding per-song voice data, 3D data, effect data, HV data, with the read-in file names including directory (read: UM130 p.15).

#### 1.2.3 File types

| extension | meaning | read/write | source |
|---|---|---|---|
| *.mid | Standard MIDI File (format 0 or 1) | import (File > Import SMF, Replace SMF) | (read: UM130 p.11, p.15; GL130 p.10) |
| *.mld | MFi, final product | import and export (Export MFi...) | (read: UM130 p.11, p.15) |
| *.m7p | MA-7 project file (SMF, voice, 3D, effect settings, PCM wav together) | open/save | (read: UM130 p.11, p.15) |
| *.vm5 / *.vm7 | voice file (extended voice bank; MA-5 and MA-7 forms) | import both, export *.vm7 only | (read: UM130 p.15, p.30) |
| *.sm5 / *.sm7 | Audio File (wave list) | import "*.sm7/5", export *.sm7 | (read: UM130 p.33) |
| *.sf7 | Effect Parameter file (SFX1 and/or SFX2) | import/export, ALL or one SFX | (read: UM130 p.48) |
| *.hvp | Bank HV Voice file (HV extended voice) | import/export | (read: UM130 p.34, p.50, p.73) |
| *.hv5 | All HV Voice (all banks) | import (AllHVVoice) and export | (read: UM130 p.34) |
| *.hs5 | Multi HV-Script file (many scripts) | import/export | (read: UM130 p.35, p.51) |
| *.hvs | single HV-Script file | open/save in HV-Script Edit | (read: UM130 p.74) |
| *.csv | 3D Pattern file (3D Event CSV) | open/save in 3D Pattern Edit; format in GL130 p.34-35 | (read: UM130 p.65; GL130 p.34) |
| *.csv (voice text) | text export of selected voices' voice and wave parameters | "Export text file from Selected Voice..." | (read: UM130 p.30) |
| *.wav | sound file to register as voice wave (4-bit ADPCM / 8-bit PCM / 16-bit PCM) or audio (4-bit ADPCM) | import into lists | (read: UM130 p.32, p.33) |
| *.m7l | MCP-MA7 list file (not an authoring file) | MCP only | (read: MCPm160 p.10) |
| all_meta_exclusive.mid, format1_template.mid | template SMF with all meta/exclusive messages; template for format 1 | supplied (Sample) | (read: UM130 p.83; GL130 p.31) |

#### 1.2.4 Toolbar, volume bar, transport, device control, preference bar

| control | values | meaning | source |
|---|---|---|---|
| Toolbar buttons | New, Open, Save, Import SMF..., Replace SMF, Export to MFi..., Copy, Paste, Undo, Redo, SendAll, About | SendAll sends all parameters registered in contents to the emulator in one go | (read: UM130 p.19) |
| Volume bar: Setting | Default, A, B, C, D, E | loads saved volume setting | (read: UM130 p.19) |
| Volume bar: Set | - | saves current values into selected Setting | (read: UM130 p.19) |
| Output Mode | Headphone / Speaker | wrong choice may suppress 3D effects | (read: UM130 p.19) |
| Peak Gain | -12 to 0 dB | maximum volume | (read: UM130 p.19) |
| Transport: Rewind, Stop, Play | - | - | (read: UM130 p.20) |
| Repeat (Rp) | check | repeat play | (read: UM130 p.20) |
| Playback Position Indicator | beat format, editable | sets position | (read: UM130 p.20) |
| Phrase List (Ph) | list of phrases set for playback | choose play target | (read: UM130 p.20) |
| Seek slider | - | shows/sets position, usable during playback | (read: UM130 p.20) |
| Playback Frequency | 48 kHz / 44.1 kHz / 32 kHz / 22.05 kHz | emulator playback rate | (read: UM130 p.20) |
| Tempo Control (TC) | 25 to 400 % | playback speed only, not written to MFi | (read: UM130 p.20) |
| Key Control (KC) | -12 to +12 semitones | not written to MFi | (read: UM130 p.20) |
| LED blink | Default (No Blink), 18, 16, 12, 8, 4 Hz | LED lamp blink period for monitoring | (read: UM130 p.20) |
| Vib vibration | Default (No Blink), 2.25, 2.0, 1.5, 1.0, 0.5 Hz | MTR lamp period | (read: UM130 p.20) |
| Preference bar | Format Type, Format Sub Type, Contents Mode | display (Format Type and Contents Mode switchable) | (read: UM130 p.21) |
| HV bar | HV Type | shows OS-dependent language | (read: UM130 p.23) |
| Peak Meter bar | Log / Linear switch, refresh interval, meter of digital output peak | - | (read: UM130 p.24) |
| Status bar | message area, TL (total length from start point to end point, with total of whole sequence in parentheses), SZ (MFi size when saved as MFi or when an MFi is read), copyright text | - | (read: UM130 p.24) |

#### 1.2.5 Report bars (limit checking)

| bar | field | meaning | source |
|---|---|---|---|
| RAM size | Calc., RS [B] | estimated voice RAM at SMF level; updated on Voice Edit OK, SMF import, Voice Paste into contents Voice list, Import from Voice List, Preference OK, Calc. | (read: UM130 p.22) |
| Event density | Calc., AD [Byte/s], MD [Byte/s], MDP [ms], STM [Byte/s] | AD = average over song; MD = peak in unit window; MDP = its position; STM = largest stream PCM unit bytes, shown only when saved to MFi, computed as sampling frequency with 1 Hz = 1 Byte/s, 0 if no stream PCM | (read: UM130 p.23) |
| Event density limit | AD > 500 Byte/s or MD > 1000 Byte/s | cell blinks red, saving to MFi is refused | (read: UM130 p.23; GL130 p.37) |
| Event size estimate | note event 6 B, control change 3 B, program change 2 B, pitch bend 3 B, exclusive = data size + 2 (F0, F7) | basis for density | (read: UM130 p.23; GL130 p.37) |
| Density window | Preference > Event Density width: 0.1 s, 0.2 s, 0.5 s, 1.0 s, 1.5 s, 2.0 s | unit time for density | (read: UM130 p.23, p.76) |

#### 1.2.6 Library window tabs

| tab | columns / fields | operations | source |
|---|---|---|---|
| Information | Items: Protection Availability (redistribution allowed or forbidden), MFi Version (display), Code Type (combo, code type of the Information written into the MFi), Title, Date Created, Copyright, Author info, Provider info. Edit by double click | default information to apply to new content | (read: UM130 p.27) |
| Voice > Normal Voice | BankMSB (fixed 124), BankLSB (0 to 9), PCh# (0 to 127), On/Off check, Type (F4/F2/P), Voice Name (green background when Filter EG (AL) in use) | double click or Enter opens Voice Edit; right click: Copy/Paste (multi-select by drag; paste at start position) | (read: UM130 p.29) |
| Voice > Normal Voice popup 2 | Send Bank Voice Message..., Send Selected Voice Message..., Import from Bank Voice File..., Export to Bank Voice File... (*.vm7), Export text file from Selected Voice... (csv; NG if total size exceeds 4096 bytes or WS15/23/31 used), Select Voice (Bank), Cancel Select Voice (ALL), Cancel Select Voice (Bank) | bulk send to emulator | (read: UM130 p.30) |
| Voice > Drum Voice | BankMSB (fixed 125), PCh# (0 to 9), Note# (0 to 127), On/Off, Type, Voice Name | same popups; paste is refused if destination falls outside the list | (read: UM130 p.30-31) |
| On/Off check | checked voices are sent to emulator; auto-checked for voices used in the SMF on import; checking sends register, unchecking sends delete | - | (read: UM130 p.29) |
| Voice > Voice Wave | combo "ID: 0-127 / FM: Basic Wave"; Wave ID (WT 0..127; FM basic WS15, WS23, WS31); Wave Name; Wave Type; Size | popup: New (open dialog; cannot overwrite a used ID, Delete first), Delete (confirmation; error if a voice still uses the wave), Copy Ctrl+C, Paste Ctrl+V, List of used Voice. Default sample waves are present from Wave ID 66. Wave IDs are shown 128 at a time | (read: UM130 p.32) |
| Audio | Audio ID (equal to note number; maximum 32 waves), Audio Name, Fs [Hz], Note, Audio Type (4bit ADPCM), Binaural, Tempo, Pitch, Size, S/M | New (stereo allowed), Delete, Copy, Paste; column-title popup: Send Audio Message..., Import from Audio File... (*.sm7/5), Export to Audio File... (*.sm7) | (read: UM130 p.33) |
| HV Voice | Bank# (0 to 9), Voice# (0 to 127), Name (read-only here; edit in HV Voice Edit) | double click opens HV Voice Edit; Copy/Paste; Import Bank HV (*.hv5 AllHVVoice, *.hvp BankHVVoice), Export Bank HV (*.hv5) | (read: UM130 p.34) |
| HV-Script | Bank# (0 to 9), ID (0 to 63), Name (16 half-width characters shown); at most 640 scripts | New, Delete, Copy, Paste; Send HV-Script Message (confirm, sends all), Import/Export Multi HV-Script File (*.hs5). No editing during playback | (read: UM130 p.35) |
| 3D Pattern | Patch button (opens Patch Edit), No. (1 to 64), Name (edit in 3D Pattern Edit); max 64 patterns; patterns from No. 38 on are shipped as presets | New, Delete, Copy, Paste | (read: UM130 p.36) |
| Effect | Effect Off button, block diagram, SFX1 and SFX2 slots, bank grid: left column presets (green background reverb type, blue background chorus type, not editable), 9 editable user cells to the right on the same base type (initialised from the preset) | Copy, Paste (only within the same base type row), Send | (read: UM130 p.37) |

#### 1.2.7 Contents window tabs

| tab | columns / fields | operations | source |
|---|---|---|---|
| Voice (Voice list) | Channel filter (ALL, Ch1 to Ch32), No. (count; up to 128 voices shown), C (change flag, blue circle when different from library voice with same bank/program), Bank M, Bank L, Pch, Note Number, Name, Type (F4/F2/P), AL (Filter EG), Multi (1 to 5 = number of multi-bank elements, --- unused or FM), Wave ID (user 0..127, ROM RM0..RM28, --- unused; multi-bank lists all separated by commas), WS15, WS23, WS31 ("used"), TS [B] (RAM size of this voice, ignores sharing so the sum can differ from the RS bar) | double click edits; popup 1: Copy, Paste, Import from Library/Voice List, Export to Library/Voice List, Paste from Library/Voice List; popup 2 (column title): Send Assign Voice Message... (sends all registered voice parameters), Import from Library/Voice List... (bulk, confirmation), Export to Library/Voice List... (bulk) | (read: UM130 p.46-47) |
| Voice Wave | same columns as library Voice Wave; FM basic waves shown as 16 bit PCM | New obeys Preference "16bit PCM Audio File Conversion" | (read: UM130 p.45-46) |
| Effect | block diagram; SFX1 (reverb type) and SFX2 (chorus type) lists with ID/Name/ParamID/Type | Delete, Copy, Paste, Paste from Library/EffectList; column popup: Send Effect Message..., Import Effect Parameter file (ALL) / (SFX1) / (SFX2) (*.sf7), Export likewise | (read: UM130 p.48) |
| Audio | as library Audio list; Note settable 0 to 12 and 92 to 110, always displayed even if no wave | same as library | (read: UM130 p.49) |
| HV Voice | PCh# 0 to 15, Voice Name | New, Delete, Copy, Paste; Send HV Voice..., Import/Export Bank HV (*.hvp) | (read: UM130 p.50) |
| HV Script | ID (max 64 registered), Name, Script text | New, Delete, Copy, Paste; Send HV-Script Message, Import/Export Multi HV-Script (*.hs5) | (read: UM130 p.51) |
| Information | Item/Data of content information, editable | - | (read: UM130 p.52) |
| Tr. Status | Track 1 to 32; checkboxes KS, VS, LED, Solo, Mute, HV | KS: apply key control to this channel; VS: sync vibration; LED: sync LED; Solo/Mute: monitor only; HV: make the channel an HV channel | (read: UM130 p.52) |

Note an inconsistency inside UM130: the library HV-Script tab says 640 scripts with ID 0 to 63 and banks 0 to 9 (p.35), while the contents HV-Script tab says at most 64 (p.51), and the library HV Voice tab shows bank 0 to 9 x voice 0 to 127 (p.34) while the contents HV Voice list shows PCh# 0 to 15 (p.50). Reading: library holds 10 banks of 64 scripts; a content uses one bank of 64 scripts and 16 HV voices (my interpretation).

#### 1.2.8 Track View (Contents window)

| element | content | source |
|---|---|---|
| Track view bar | event position (measure:beat:tick, editable), View Filter button (choose events shown), 3D enable status (controls whether 3D-related events are exported), Edit 3D Patch button (disabled when 3D is off), Division display (tick) when SMF/MFi imported | (read: UM130 p.39) |
| Scale | start point (drag to move; measures before it are setup measures for pan, volume, voice), red cursor, measure numbers, beat ticks, stop point (drag), zoom | (read: UM130 p.40) |
| Master track | two lanes: 3D (events per ID0 to ID3 top to bottom) and Effect (SFX1 upper, SFX2 lower, with IDs). Right-click menu per lane | (read: UM130 p.41-42) |
| 3D lane operations | Split 3D Pattern, Joint 3D Pattern, Edit 3D Pattern (opens 3D Pattern Edit), Add 3D Event, Paste from Library/3D Pattern (map library IDs to real IDs); Cut/Copy/Paste/Delete with Undo/Redo | (read: UM130 p.41, p.82) |
| Effect lane operation | Add Effect Setting Change (only appears after effect parameters are registered in Contents Effect tab) | (read: UM130 p.42, p.81) |
| Normal track | note events green; notes on HV-designated tracks are HV events shown yellow-green carrying the HV-Script ID; ordinary notes cannot be edited in the tool; HV events can be dragged; right-click Add Note Event (needs script registered) and Add 3D Setting Change | (read: UM130 p.43) |
| Audio track | note events blue showing Audio ID; drag to move; right-click Add Note Event (needs audio registered) and Add 3D Setting Change | (read: UM130 p.43) |

#### 1.2.9 Voice Edit window (FM and PCM)

Opened by double click on a voice. Ranges are mostly not printed in the text (sliders); only listed ranges are quoted. Voice Edit sections: A common, B FM or PCM parameters, C keyboard monitor.

| section | parameter | values / meaning | source |
|---|---|---|---|
| A | Bank MSB, Bank LSB (not shown for drum), Pch# (0..127 or 1..128 depending on Preference Pch Origin 0 or 1), Voice No., Voice Name (editable) | Bank MSB/LSB not changeable here | (read: UM130 p.54) |
| B-1 FM | LFO frequency, Panpot, Drum Key (drum voice only: which key sounds), Channel Pan Off (ignore CC10 and use voice pan), ALG 0 to 7 (0,1 two-operator; 2 to 7 four-operator), algorithm picture, Op.OFF buttons 1 to 4 (mute operators) | - | (read: UM130 p.55) |
| B-2 Filter EG (time-varying low pass, formerly "AL") | enable; graph with Fc0 to Fc4 and rates FAR, FDR, FSR, FRR (graph points draggable); XOF (ignore key off), SUS (hold1 valid); Fc0 key-on cutoff, Fc1 attack-end, Fc2 decay-end, Fc3 key-off, Fc4 release; Key Follow; LFO Enable (when off LFO depth is 0; previous Freq/Depth/Mode remembered on re-enable), LFO Mode, Reset (initial phase), LFO Freq, LFO Depth; Res. (resonance) | (read: UM130 p.56) |
| B-3 Operator (per operator 1 to 4) | EG graph; TL (smaller = louder), SL, AR (attack, larger = faster), DR, SR, RR, XOF, SUS, KSR (rate scaling on/off), EAM (AM on), EVB (vibrato on), MULTI (frequency multiple), DT (detune), KSL (level scaling), DAM 0 to 3 = 1.3 dB, 2.8 dB, 5.8 dB, 11.8 dB, DVB 0 to 3, FB (feedback, modulator only), WS (FM basic wave) | (read: UM130 p.57) |
| B-4 Freq FIX (op 1 to 4) | Enable, Key (fixed frequency key), Fine; Key and Fine unavailable when off | (read: UM130 p.58) |
| B-5 PCM Wave Assign | Bank1..Bank5 Wave ID (--- if none) and Border Note between neighbouring banks (selectable only outside other ranges): up to 5 key blocks (multi-bank) | (read: UM130 p.59) |
| B-6 PCM Element 1..5 | per element settings; LFO, Panpot, Channel Pan Off; wave display, Fs (playback frequency at note 60 / C key; change shifts pitch), LP (loop point), EP (end point; 0 = silent) | EP limits: 4-bit ADPCM 1 <= EP <= samples and >= LP; 8-bit PCM and 16-bit PCM 0 <= EP <= samples-1 and >= LP; LP/EP editable only when a Wave ID is set | (read: UM130 p.60) |
| B-7 PCM Filter EG | same as B-2 | - | (read: UM130 p.60) |
| B-8 PCM Amplitude EG | TL, SL, AR, DR, SR, RR, XOF, SUS, KSR, EAM, EVB, KSL, KSO (level-scaling key offset), DAM 0..3, DVB 0..3 | - | (read: UM130 p.61) |
| B-9 Pitch EG | enable; graph PEG0..PEG4 and rates PAR, PDR, PSR, PRR; XOF, SUS | - | (read: UM130 p.62) |
| C keyboard | monitor keyboard C-1 to G9, default view C2 to D6; MV (master volume), Mod, Vel for monitoring; "Before the change" switch (hear unedited sound); Element 1-5 select; Drum Key; Drumkey Assign Key (pitch of drum voice); All Sound Off (stops current sound of Track# channel) | (read: UM130 p.63) |

Restriction: voices with Bank Select LSB 0 (normal) and Program 0 (drum) cannot be edited (read: UM130 p.80).

#### 1.2.10 3D Pattern Edit, Patch Edit

| item | values | meaning | source |
|---|---|---|---|
| Virtual sources | 4 (ID0 to ID3) per content | each can have its own movement | (read: UM130 p.8, p.64) |
| Name | text | pattern name | (read: UM130 p.65) |
| View Filter | ID ALL, ID0..ID3 | filter event list | (read: UM130 p.65) |
| Open/Save | 3D Event CSV file | - | (read: UM130 p.65) |
| Event list | Time Signature (only in Library window), Meas, Beat, Tick, ID, Dist, Azimuth, Elevation; icons for current event and XZ/XY view visibility; Add/Update/Delete; max 256 points per ID | - | (read: UM130 p.66) |
| Setting Type | 3D Position or TimeSignature (library window only); time signature numerator/denominator | - | (read: UM130 p.67) |
| Spherical input | ID 0..3; Distance 0 to 12.75 m, default 1.00, step 0.05; Azimuth -180 to 177 deg, default 0, step 3; Elevation -90 to 90 deg, default 0, step 3 | - | (read: UM130 p.68) |
| Cartesian input | X -12.75..12.75 m (left-right), Y same (up-down), Z same, default Z 1.00 (front-back), step 0.05; Set button converts to spherical and clamps | - | (read: UM130 p.68) |
| Views | XZ and XY views, draggable points, solid line trajectory, index numbers; Axis Reverse X/Y/Z; Index View NO/Line; Zoom radius 0.5/1/2/4/6/8/10/12.75 m | - | (read: UM130 p.69-70) |
| Send | sends current 3D position to emulator | - | (read: UM130 p.70) |
| Undo/Redo | event edit history | - | (read: UM130 p.69) |
| OK/Cancel | OK enabled after an edit; Cancel asks to discard; X, Alt+F4, Esc count as Cancel | - | (read: UM130 p.70) |
| Patch Edit | channels CH1 to 16 (Normal and Audio) to LR, ID0, ID1, ID2, ID3; initial position of each virtual source (default all 1 m in front); Send | LR = ordinary stereo with wide-stereo possible downstream | (read: UM130 p.71) |
| Binaural route | audio-only route that bypasses 3D and wide; recommended for pre-encoded audio | not in Patch table of UM; stated in feature text | (read: UM130 p.8; GL130 p.7) |

#### 1.2.11 Effect Edit, HV Voice Edit, HV-Script Edit, Preference, Mixer

| window | items | source |
|---|---|---|
| Effect Edit (SFX1 reverb type, SFX2 chorus type) | Base Type, Bank, Effect Name, Parameters (per base type), Return (output level), Pan; SFX2 also To Reverb (send from SFX2 to SFX1); Send to emulator. Two effects can run in parallel or in series | (read: UM130 p.72) |
| HV Voice Edit (*.hvp) | Pch# No., Voice Name, Basic Voice Num, Pitch Shift (cent), Fixed Pitch (Hz), Prosodic Volume Enable, 8 formants each with Freq (cent shift), Level (dB shift), WS (source wave), LFO frequency, AM depth on/off, VB depth on/off; formant graph clear button; HV-Script select/display (ID) to audition | (read: UM130 p.73) |
| HV-Script Edit (*.hvs) | edit box; script name; symbol buttons: pitch up at word head ('), pitch up during sound (^), pitch down at head (_), down during ($), volume up (<) / down (>), clear pitch accent (/), clear volume accent (=), clear all (&), @ ! ; : accent shapes, + random pitch, V volume, scale and absolute pitch symbols, S speed, L1 unify length, W prosody degree, K voice quality, echo on selection; base voice quality (head); Optimize, Optimize keeping line breaks, Optimize with automatic "S99.S" insertion to respect 100-byte phrase limit; long vowel (-, ~), silence insertions (1 or 2 units, with accent/volume down/up variants); Open/Save *.hvs; Play, Stop, Loop, play volume; add copyright text at head; restrict: no save, no re-edit, no transfer | (read: UM130 p.74) |
| Preference | Section 1 Format Type (display); 2 Contents Mode (display/switch); 3 Format Sub Type (target terminal info, display); 4 HV Type (OS language); 5 Blink Control LED and Vib; 6 Pch# Origin 0 or 1; 7 Note Origin (440 Hz) A3 or A4; 8 Event Density unit time 0.1/0.2/0.5/1.0/1.5/2.0 s; 9 16bit PCM Audio File Conversion: 16bitPCM to 4bitADPCM, to 8bitPCM, to 16bitPCM (audio is fixed 4bitADPCM); 10 Input/Output Folder Path: Individual (per function last folder) or Common | (read: UM130 p.75-76) |
| Mixer | per channel: MSB, LSB, PCh (first bank/program of each channel), Pan (start of song), D, R, C (start-of-song Dry, Reverb (SFX1), Chorus (SFX2) send levels), Send Mute (mute all send levels, temporary) and Send Clear (set all reverb and chorus send to 0), Mute, Solo, Volume. Adjustment Mode: Only Setup Measure (Legacy) = write mixer values as events at song start; To Last Measure = show maximum in song and apply the change to all events; No Adjust = no volume adjustment (sliders masked). Slider Movement: Each or All | (read: UM130 p.77) |
| About | version info | (read: UM130 p.78) |

### 1.3 MCP-MA7 (contents player)

Identity. "MCP-MA7 (Contents Player) is an application to preview the contents files for mobile phones; playback can be checked on the MA-7 Emulator" (read: MCPe160 p.2). Three document families exist:

| manual | what it describes | source |
|---|---|---|
| MCPm160 / MCPm161 (Japanese, "for ATS-MA7-MFi") | player bundled with the MFi authoring tool: plays SMF and MFi (NEC terminals only) | (read: MCPm160 p.2, p.4) |
| MCPe160 (English, "ATS-MA7-SMAF") | player bundled with SMAF authoring tool: plays SMF and SMAF | (read: MCPe160 p.2, p.4) |
| MCPe162 / MCPj162 (standalone, MidRadio folder) | player with its own installer (setup.exe, InstallShield): plays SMF, SMAF, MFi(N), Photo Mixer m3f and mqf; shows file information and SMAF graphic data | (read: MCPe162 p.2, p.4) |

#### 1.3.1 Playable files

| extension | type | in which manual | source |
|---|---|---|---|
| mid | SMF | all | (read: MCPm160 p.4; MCPe160 p.4; MCPe162 p.4) |
| mld | MFi (NEC terminal files only play correctly) | MFi manual, standalone | (read: MCPm160 p.4; MCPe162 p.4) |
| mmf | SMAF | SMAF manual, standalone | (read: MCPe160 p.4; MCPe162 p.4) |
| m3f | Photo Mixer (SMAF/MA-3 QQ-VGA) | standalone only | (read: MCPe162 p.4) |
| mqf | Photo Mixer (SMAF/MA-3 Q-VGA) | standalone only | (read: MCPe162 p.4) |
| m7l | list file (names and paths of listed files) | list save/open | (read: MCPm160 p.10) |
| m7p | MA-7 authoring project file: may be registered in list but cannot be played; double click on a listed SMF or m7p starts the Authoring Tool and opens it | MFi and SMAF manuals | (read: MCPm160 p.7; MCPe160 p.7) |

#### 1.3.2 Windows, bars, menus

| element | content | source |
|---|---|---|
| Main window | title bar (name of current list file), menu bar, toolbar, transport bar, volume bar, device control bar, multi play bar (MFi/SMAF manuals), 3D resource assign bar (MFi manual only), graphic bar and information bar (standalone only), status bar, list view. Bars rearrangeable except status bar | (read: MCPm160 p.6; MCPe162 p.6) |
| Start | start menu or desktop shortcut; in SMAF manual the entry is called "SMAF-Player-S", in standalone "MCP-MA7" | (read: MCPe160 p.5; MCPe162 p.5) |
| Play steps | drop one or many files on list; press Play (space key also starts/stops, MFi and SMAF manuals); file plays; SMAF with graphics also shows graphics (standalone) | (read: MCPm160 p.5; MCPe162 p.5) |
| List view columns/commands | FileName (click title to sort), FilePath (click to sort), Add (or drop), Delete/Del (or drag out of window), Up, Down, Seq1 to Seq4 (register selected file to Sq1..Sq4; valid when Multi Play is on; targets SMF and MFi) | (read: MCPm160 p.7) |
| File menu | New (asks to save when list is being edited), Open... , Save, Save As..., Exit (list files *.m7l) | (read: MCPm160 p.10) |
| Edit menu | Add, Del/Delete, Up, Down | (read: MCPm160 p.10) |
| View menu | Tool Bar, Volume Bar, Transport Bar, Device Control Bar, Multi Play Bar, 3D Resource Assign Bar, Status Bar (MFi manual); Status Bar, Information Bar, Graphics Bar replace the last three in standalone | (read: MCPm160 p.11; MCPe162 p.11) |
| Help menu | About MCP-MA7...; standalone also "Yamaha SMAF GLOBAL" web link | (read: MCPm160 p.11; MCPe162 p.11) |
| Toolbar | New, Open, Save, Up, Down, About | (read: MCPm160 p.12) |
| Volume bar | Setting (Default, A to E), Set, Output Mode (Headphone / Speaker), Peak Gain: fixed 0 dB (MFi/SMAF 1.6.0) ; standalone 1.6.2: Setting, Set and Peak Gain marked "not available in this tool", Peak Gain range given as -12 to 0 dB | (read: MCPm160 p.12; MCPe162 p.12) |
| Transport bar | Rewind, Stop, Play, play-mode list (Play a song once / Repeat a song / Play list once / Repeat list), Phrase List (MFi manual: Play All / Play Partially; SMAF manual: "Play All" always), Seek slider (usable during playback), Playback Frequency 48 / 44.1 / 32 / 22.05 kHz | (read: MCPm160 p.13; MCPe160 p.13) |
| Device control bar | Tempo Control TC: 25 to 400 % (MFi/SMAF 1.6.x) ; 70 to 130 % in standalone 1.6.2 ; Key Control KC: -12 to +12 semitones ; LED lamp + LED flash period (Default (No Blink), 18, 16, 12, 8, 4 Hz) ; Vib lamp (MTR) + Vib period (Default (No Blink), 2.25, 2.0, 1.5, 1.0, 0.5 Hz). Changes apply immediately during play and are not written into content | (read: MCPm160 p.13; MCPe162 p.13) |
| Multi Play bar | Multi Play toggle (normal vs multi playback mode), checkbox per Sq1..Sq4 (checked sequences start with the Play button), Sq1..Sq4 show assigned file names; number keys 1 to 4 (not numeric keypad) start the sequences. Targets SMF and MFi (MFi manual) / SMF (SMAF manual) | (read: MCPm160 p.14; MCPe160 p.14) |
| 3D Resource Assign bar (MFi manual) | in multi play mode assign sequences to the four virtual sources: ID#0..ID#3 each choose OFF/Sq1/Sq2/Sq3/Sq4; Set button confirms and reloads changed sequences. A multi-played MFi that uses 3D needs its virtual sources secured per sequence, so the user must know each sequence's 3D usage beforehand | (read: MCPm160 p.14) |
| Information bar / Status bar (standalone) | Title, Copyright, Date of the file, shown during playback | (read: MCPe162 p.14) |
| Graphic bar (standalone) | graphic data of SCAS-SMAF (display-type SMAF) files during playback | (read: MCPe162 p.14) |
| Status bar | message area and "Copyright(c) Yamaha Corporation" | (read: MCPm160 p.15) |
| MIDI input | none described in any MCP manual read (no mention of Virtual MIDI, live input, or recording) | (read: MCPm160, MCPe160, MCPe162 whole text, grep) |
| Checks performed | none beyond playback: no validation, size, or density report in MCP text (those are authoring-tool functions) | (read: MCPm160 p.4) |
| Environment | MFi/SMAF 1.6.0: XP, 2000, Pentium 4 2 GHz, 256 MB, 300 MB disk; 1.6.1 / SMAF 1.6.2: Vista added, 2000 removed, 512 MB for Pentium 4 2.4 GHz; standalone 1.6.2: XP/2000/Vista, 40 MB disk | (read: MCPm160 p.2; MCPm161 p.2; MCPe162 p.2) |


## 1.7 SMAF Phrase Authoring Tool L1 and L2



Source tags: (read: <file> p.N) where N is the "===== page N =====" marker. Short names used: um-L1 = ATS-SMAFPhraseL1_um120-e (User's Manual 1.2.0, 2003/09/22); gl-L1 = ATS-SMAFPhraseL1_Gl100-e (Ringing Melody Authoring Guidelines, 1.0.0); fsg-L1 = FSG-ATSSPL1-e (First Step Guide); ins-L1 = ATS-SMAFPhraseL1_insGl100-e (Installation Guide 1.0.0); um-L2 = ATS-SMAFPL2_UM_1341_e (MA-5 Authoring Tool User's Manual 1.3.4.1, 2006/11/28); gl-MA3 = ATS-MA3-SMAFP_GL_324_e (MA-3 Contents Authoring Guideline, SMAF/Phrase Edition 3.2.4); gl-MA5 = ATS-MA5-SMAFP_GL_194_e (MA-5 Contents Authoring Guideline, SMAF/Phrase Edition 1.9.4). Japanese files were not read (cross-check not done). Where the text is my inference it is marked "inferred".

### 1.1 What a SMAF Phrase is (as the documents state it)

- SMAF = Synthetic music Mobile Application Format. "SMAF/Phrase" is a content type made for the Yamaha mobile synthesizer LSIs (MA-2 and later), produced from a Standard MIDI File (SMF) (read: um-L1 p.5; um-L2 p.2).
- It is a "ringing melody" format: the L1 guideline is titled "Ringing Melody Authoring Guidelines" and its data is "ringing melody contents for MA-2" (read: gl-L1 p.1, p.4). The L1 First Step Guide says data must be "as small as possible for mobile phone", so there are more limitations than for a general MIDI file (read: fsg-L1 p.3).
- Content identity in the file header: Contents Class = 0 (YAMAHA), Contents Type = 240 (SMAF/Phrase), both fixed in the L1 tool (read: um-L1 p.17). An ordinary SMAF opened in the Phrase tool is rejected with "Contents Type of the read SMAF data is not 1" style checks (an ordinary SMAF has Contents Type 1; inferred from the error text) (read: um-L1 p.47).
- File extensions: SMAF/Phrase is saved as .spf; L1 can also read .mmf and .spf; SMF is .mid (read: um-L1 p.11, p.46; um-L2 p.12).
- Structure limits of one Phrase file (the "phrase" is a small voice-and-note stream, not a full song):
  - L1 (MA-2 era): max 4 channels (parts), max 4 simultaneous tones, time base fixed 20 ms, no drum kit, no ADPCM, no LED/vibration channel, 16 UserEvents for sync callbacks (read: fsg-L1 p.3; gl-L1 p.4, p.13).
  - L2 tool, MA-3 mode "Phrase L1" and MA-5 mode "Phrase L2": one Phrase file holds max 4 channels, each monophonic by default, so 4 tones per file; up to 4 Phrase files can play at the same time, so 16 tones in total (read: gl-MA3 p.5; gl-MA5 p.5). The tool splits a 16-channel SMF into up to 4 files of 4 channels each (read: gl-MA3 p.5; um-L2 p.23).
  - Phrases can be sounded together by the application on the handset, which is why the L2 tool has "Phrase1 to 4" tabs and per-phrase RAM counters P1RS to P4RS (read: um-L2 p.16, p.24).
- Terminology note that differs between documents: the L1 tool (ATS-SMAFPhraseL1) targets MA-2 hardware (ma2syn.dll is an "MA-2 Emulator"; the guideline compares itself with ATS-MA2) (read: ins-L1 p.4; gl-L1 p.13) but um-L1 also says "MA-x after MA-2" (read: um-L1 p.5). The later L2 tool uses "L1" for MA-3 content ("SMAF/Phrase L1" = MA-3 terminals, gl-MA3 p.4) and "L2" for MA-5 content (gl-MA5 p.4). So "Phrase L1" names a family covering MA-2/MA-3 era content; "Phrase L2" is the MA-5 content. L1 voice files (.vma) and L2 voice files (.vm3/.vm5) are different formats (read: um-L1 p.32; um-L2 p.12).

### 1.2 How the Phrase tools differ from ordinary ATS (ATS-MA2-SMAF and general authoring tools)

| Aspect | Ordinary ATS-MA2-SMAF (as stated in L1 documents) | ATS-SMAFPhraseL1 | Source |
|---|---|---|---|
| Output | Full SMAF (.mmf) music with stream/ADPCM, LED, vibration | SMAF/Phrase (.spf), 4 parts | (read: um-L1 p.11; gl-L1 p.13) |
| TimeBase | 4, 5, 10 or 20 ms selectable | fixed 20 ms | (read: gl-L1 p.13) |
| Channels / tones | more (not stated in L1 docs) | 4 channels and 4 tones max, regardless of 2-op or 4-op | (read: gl-L1 p.13) |
| Vibration / LED sync channel | settable | cannot be set | (read: gl-L1 p.13) |
| ADPCM | usable | not usable; UserEvent used instead | (read: gl-L1 p.13) |
| Drum channel min note | 13 | 16 (notes 0 to 15 are UserEvents) | (read: gl-L1 p.13) |
| Drum kit | drum kit | none; one voice per drum note, each uses a channel | (read: fsg-L1 p.3) |
| Shared files | | Can be installed into the same folder as ATS-MA2-SMAF and share fm_temp.vma (voice library), so both apps share Voice Library info | (read: ins-L1 p.4) |
| Single instance | | Only one ATS-PL1 or ATS-MA2 may run at once ("ATS-MA2 is already running.") | (read: um-L1 p.6) |

Other points:
- The tool is independent of any sequencer. User makes the SMF in a general MIDI sequencer, then converts, edits voices and management info in the Phrase tool (read: um-L2 p.6).
- L1 lets you convert an "ordinary" SMF only when the SMF Filter is used; a guideline-conforming SMF converts directly (read: um-L1 p.5, p.52).

### 1.3 L1 versus L2

| Item | ATS-SMAFPhraseL1 (ATS-PL1) | ATS-SMAFPhraseL2 ("MA-5 Authoring Tool", ATS-PhraseL2.exe) | Source |
|---|---|---|---|
| Version of manual | 1.2.0, 2003/09/22 | 1.3.4.1, 2006/11/28 | (read: um-L1 p.1; um-L2 p.1) |
| Target chip | MA-2 (emulator ma2syn.dll) | MA-3 (L1 mode) and MA-5 (L2 mode); explicitly no MA-2 | (read: ins-L1 p.4; um-L2 p.6) |
| Mode switch | none | AT Mode L1 (MA-3) / L2 (MA-5); changeable only at start-up or with no file open | (read: um-L2 p.17, p.37) |
| FM mode | none | Contents Mode FM16 (2op, 4op, PCM) or FM32 (2op, PCM); not changeable while music data is loaded | (read: um-L2 p.37) |
| Input SMF | Format 0 only | Format 0 or 1 | (read: gl-L1 p.4; gl-MA3 p.5; um-L2 p.17) |
| Bank Select MSB | 122 normal, 123 drum | 124 normal, 125 drum/stream PCM; 122/123 auto-replaced so MA-2 SMFs work | (read: gl-L1 p.5; gl-MA3 p.10) |
| Volume event | Channel Volume CC7 plus velocity converted to Expression | Expression CC11 only (CC7 not in list) | (read: gl-L1 p.6, p.8; gl-MA3 p.13) |
| Voice types | FM 2op, FM 4op | FM 2op, FM 4op, PCM (RAM/ROM wave, MA-5 mode only) | (read: um-L2 p.26, p.44) |
| Phrase split | none | CV column splits channels into Phrase 1 to 4 | (read: um-L2 p.22, p.23) |
| Voice file | .vma | .vm3 (MA-3), .vm5 (MA-5) | (read: um-L1 p.32; um-L2 p.12) |
| SMF filter | yes | none documented | (read: um-L1 p.28, p.29; um-L2 p.12 to 14) |
| Density/RAM checks | file size only in status | RAM counters, density bars, 256000 byte and 2000000 ms limits | (read: um-L2 p.16, p.18, p.53) |
| Event viewer | none | Score, Piano Roll, Event List windows | (read: um-L2 p.22 to 25) |
| Hardware | software emulator | manual speaks of "MA-5 board", COM port, firmware ID, MIDI device | (read: um-L2 p.54, p.57, p.58); see Part 4 |

### 1.4 ATS-SMAFPhraseL1 (ATS-PL1)

#### 1.4.1 Files and environment
| Item | Value | Source |
|---|---|---|
| Files | ATS-PL1.exe (main), S2PL1.dll (SMAF to Phrase converter), phr2phr.dll (Phrase to Phrase converter), ma2syn.dll (MA-2 emulator), fm_temp.vma (voice library file) | (read: ins-L1 p.4; um-L1 p.6) |
| Install | Self-extracting ATS-PL1_zip.exe; default dir C:\Program Files\YAMAHA\ATS-MA2; choose NO on overwrite to reuse the ATS-MA2-SMAF files; no installer, no shortcut, no uninstaller (delete files manually) | (read: ins-L1 p.4) |
| OS / CPU / RAM / disk | Windows 2000 or XP; Pentium/Celeron-class 400 MHz or more; 64 MB; 40 MB | (read: um-L1 p.5) |
| Path limit | Path of ATS-PL1.exe must not exceed 250 half-width characters | (read: um-L1 p.6) |
| Exit | Alt+F4, Close button, or File > Exit; cannot exit while sub dialogs (Voice Library etc.) are open ("All sub-windows should be closed before exiting this application") | (read: um-L1 p.7, p.46) |
| Backup | Voice library state is backed up at any time in fm_temp.vma next to ATS-PL1.exe; if missing/broken, delete or rename it and a new one with Preset voices only is created when Voice Library starts | (read: um-L1 p.32, p.42) |
| adpcm_temp.vma | An error "Cannot load adpcm_temp.vma" exists, a leftover from the ATS-MA2 code base; no ADPCM function in L1 | (read: um-L1 p.42; gl-L1 p.13) |

#### 1.4.2 Main dialog (ATS-PL1)
Window map: ATS-PL1 dialog opens SMAF Information (3.2), Voice Library (3.9), SMAF Voice Edit (3.3, by double-click on a Voice Assign Map row), Option (3.5), SMF Filter (3.6), Filter Log (3.7), Version (3.8); Voice Registration (3.4) opens from Voice Edit (read: um-L1 p.8, p.9).

File menu
| Command | What it does | Source |
|---|---|---|
| SMF Open | Opens a .mid, converts it to SMAF/Phrase; player can play it if conversion succeeds. Not selectable while playing. Drag and drop of an SMF onto the dialog does the same | (read: um-L1 p.11) |
| SMF Save | Overwrites the SMF saved last with SMF Save As. Only available after SMF Filter was used | (read: um-L1 p.11) |
| SMF Save As | Save As dialog, adds ".mid" if extension omitted. Only available after SMF Filter was used (it saves the filtered SMF) | (read: um-L1 p.11) |
| Phrase Open | Opens a .mmf/.spf SMAF/Phrase. An ordinary SMAF gives a read error. File can be played but "cannot be re-edited and saved". Not selectable during play. Drag and drop works | (read: um-L1 p.11) |
| Phrase Save | Overwrites file saved last with Phrase Save As; unavailable if Save As not yet used | (read: um-L1 p.11) |
| Phrase Save As | Save As dialog, adds ".spf" if extension omitted; only enabled when the SMF converted normally | (read: um-L1 p.11) |
| Exit | Closes the app (Alt+F4) | (read: um-L1 p.11) |

Option menu: Option opens the Option dialog. Help menu: Version (version dialog) and a link to http://smaf-yamaha.com/ (SMAF official site) (read: um-L1 p.11, p.12).

Player block
| Control | Behaviour | Source |
|---|---|---|
| Search | Return to head | (read: um-L1 p.12) |
| Rewind / Fast-forward | Move in 1 second steps | (read: um-L1 p.12) |
| Play / Stop | Stop also returns position to head | (read: um-L1 p.12, p.13) |
| Time display, Playback time, Position slider | Elapsed time, total time, position; reset to 0 at end | (read: um-L1 p.13) |
| Repeat check box | Repeat play; cannot be changed during play | (read: um-L1 p.13) |
| Volume slider/display | 0 to 127 | (read: um-L1 p.13) |
| First play after SMF open | Data is analysed and converted first; seconds for simple data, "a few minutes" for complex data | (read: fsg-L1 p.2) |

SMAF Information block and Convert block
| Control | Behaviour | Source |
|---|---|---|
| Information button | Opens SMAF Information dialog | (read: um-L1 p.14) |
| Time Base combo | Fixed 20 msec for SMAF/Phrase | (read: um-L1 p.14) |
| Voice Lib button | Opens Voice Library dialog | (read: um-L1 p.14) |
| Reload | Re-reads the SMF and converts again | (read: um-L1 p.14) |
| Size display | Size in bytes of the converted SMAF/Phrase | (read: um-L1 p.15) |
| Type display | FIFO type (channel use) per 4 channels: Type1 = FM 2op voices only; Type2 = uses FM 4op voices | (read: um-L1 p.15) |
| Status bar | Messages: "Conversion has finished successfully", "Open mid file successfully", "Save spf file successfully", "Open error", "Save error" etc. | (read: um-L1 p.16, p.41) |

Voice Assign Map list view (main dialog): shows voices used by the converted data; double-click a row to open SMAF Voice Edit (read: um-L1 p.15).
| Column | Meaning | Source |
|---|---|---|
| Voice No | Registration number | (read: um-L1 p.15) |
| Voice Name | Name | (read: um-L1 p.15) |
| BankMSB / BankLSB | Bank select values | (read: um-L1 p.15) |
| Program Change | 1 to 128 | (read: um-L1 p.16) |
| Key | 0 to 127 (value in parentheses if keys count from 1) | (read: um-L1 p.16) |
| Operator | 2 or 4 | (read: um-L1 p.16) |
| Assigned Channel | Channel assigned when play started | (read: um-L1 p.16) |
| Red font | Drum notes without a valid voice (notes 16 to 23 and 85 to 91 of preset drum) play but should be deleted from the SMF; notes 92 to 127 are conversion errors | (read: um-L1 p.15) |

Preset drum (BankSelect MSB 123, PC 1 to 2): Notes 0 to 15 are processed as UserEvent (read: um-L1 p.15).

#### 1.4.3 SMAF Information dialog (L1)
| Field | Values | Meaning | Source |
|---|---|---|---|
| Contents Class | 0 (YAMAHA) fixed | | (read: um-L1 p.17) |
| Contents Type | 240 (SMAF/Phrase) fixed | | (read: um-L1 p.17) |
| Contents Code Type | Latin 1 (ASCII + ISO 8859-1); Shift-JIS; EUC-KR; HZ-GB-2312 (Chinese simplified); Big5 (Chinese traditional); KOI8-R (Russian etc.); TCVN-5773:1993 (Vietnamese); UTF8 | Character code of text fields | (read: um-L1 p.17) |
| Copy Status | "savable and transferable" = 0; "savable and untransferable" = 1; "unsavable and untransferable" = 3 | Copy protection flag in file | (read: um-L1 p.18) |
| Vendor, Carrier, Category | text | Vendor, carrier and category names | (read: um-L1 p.18) |
| Title, Artist (singer/performer), Lyricist, Composer, Arranger | text | Song info | (read: um-L1 p.18, p.19) |
| Copyright | text | | (read: um-L1 p.19) |
| Managed By | text | Copyright management organization | (read: um-L1 p.19) |
| Management Info | text | | (read: um-L1 p.19) |
| Date Created, Date Modified | text | | (read: um-L1 p.19) |
| OK / Cancel | accept / discard | | (read: um-L1 p.19) |
The note says re-conversion happens for every edit, so the newest file can always be auditioned (read: um-L1 p.52).

#### 1.4.4 Option dialog and SMF Filter (L1)
| Item | Meaning | Source |
|---|---|---|
| Filter Select Dialog check box | If conversion has problems, show the SMF Filter confirmation dialog instead of closing as an error. Default checked. Some errors cannot be filtered (such as "Input file is not SMF", marked with * in the manual), then no filter choice appears | (read: um-L1 p.28, p.46) |
| Log Output check box | Show the Filter Log dialog with analysis/conversion result (events changed, channels deleted) | (read: um-L1 p.28, p.30) |
| SMF Filter dialog: Ch check box | Per MIDI channel, uncheck to remove channel from conversion. Initial checks are given to channels in numeric order within the total Channel Reserve 4. OK is disabled if the total exceeds the max simultaneous count | (read: um-L1 p.29) |
| Ch Reserve text | Channel reserve count (equals channel number and max polyphony) secured per channel | (read: um-L1 p.29) |
| Drum voice classification text | "D" = ordinary drum channel; "UE" = channel containing UserEvent notes 0 to 15 or notes 92 to 127 that cannot be assigned in UserVoice (PC 3 to 10); blank = FM normal. UE channels are finally deleted by the filter, so checking them is limited | (read: um-L1 p.29) |
| OK / Cancel | Cancel stops filter processing | (read: um-L1 p.29) |
Effect of SMF Filter: "all voices are changed to FM preset voice", so all FM user voice settings and all User Event settings become invalid (read: um-L1 p.5). The filtered SMF can be saved with SMF Save (read: um-L1 p.11). Rough procedure: prepare SMF, set options, convert, filter dialog on error, voice edit, information edit, play, save (read: um-L1 p.52).

#### 1.4.5 SMAF Voice Edit dialog (L1)
Opened by double-click on a Voice Assign Map row. Edit and audition FM voices (read: um-L1 p.20).
| Parameter | Range / behaviour | Source |
|---|---|---|
| Operator tab | Operators 1 to 4 (or 1 to 2 per algorithm) | (read: um-L1 p.21) |
| MULTI | 0 to 15, frequency multiplier | (read: um-L1 p.21) |
| KSL | 0 to 3 level scaling per octave | (read: um-L1 p.21) |
| TL | 0 to 63, envelope level | (read: um-L1 p.21) |
| AR | 0 to 15, time from -96 dB to 0 dB, larger is faster | (read: um-L1 p.21) |
| DR | 0 to 15, 0 dB to Sustain Level, larger is faster | (read: um-L1 p.21) |
| SL | 0 to 15, sustain level (or level where DR hands to RR in decay mode) | (read: um-L1 p.21) |
| RR | 0 to 15, key off to -96 dB; ignored when both EGT and SUS are checked | (read: um-L1 p.22) |
| WS | 0 to 7 waveform per operator | (read: um-L1 p.22, p.23) |
| DVB | 0 to 3 vibrato depth | (read: um-L1 p.22) |
| DAM | 0 to 3 AM depth | (read: um-L1 p.22) |
| VIB, EGT, SUS, KSR, AM check boxes | vibrato on; EGT checked = sustain sound, unchecked = decay sound; SUS = sustain-on and release rate becomes 4 when the pronunciation length ends; key scale of rate; AM on | (read: um-L1 p.22) |
| LFO | 0 to 3 = 1.9, 4.2, 6.1, 7.2 Hz | (read: um-L1 p.23) |
| FB | 0 to 7 feedback | (read: um-L1 p.23) |
| ALG | 6 algorithms; cannot change operator count here (2op vs 4op); change in Voice Library | (read: um-L1 p.23, p.24) |
| Drum Key combo | actual key sounded; not editable here; set in Voice Library, range 0 to 127 | (read: um-L1 p.23) |
| Keyboard play | click keys to audition the voice under the map cursor; scroll per octave; Modulation slider 0 to 127 (0 off; 31 DVB; 63 DVB+1; 95 DVB+2; 127 DVB+3); Volume slider CC7 32 steps from 3 to 127 default 127; Velocity slider 32 steps 3 to 127 default 127 | (read: um-L1 p.25) |
| Regist button | opens Registration dialog to store the voice in the Voice Map | (read: um-L1 p.25) |

Registration dialog: Voice Name; Bank MSB (122 normal, 123 drum); Bank LSB (normal 2 to 9, since 0 to 1 are presets; drum fixed 0); PC (normal 1 to 128; drum 3 to 10 since 1 to 2 are preset); Note (drum 16 to 91; not needed for normal) (read: um-L1 p.26, p.27).

#### 1.4.6 Voice Library dialog (L1)
| Item | Behaviour | Source |
|---|---|---|
| File > Load Vma | Replaces the library from a .vma file | (read: um-L1 p.32) |
| File > Save Fm Vma | Saves FM voices to .vma (extension added if omitted) | (read: um-L1 p.32) |
| File > Exit | Closes dialog | (read: um-L1 p.32) |
| Edit > Copy / Paste / Delete | Copy highlighted cells (multi-cell ok), paste, Delete resets User voices to default; copy between Normal and Drum not possible | (read: um-L1 p.32, p.36) |
| Normal tab | Map for BankSelect MSB 122: columns LSB 0 to 1 preset, 2 to 9 user; rows PC 1 to 128 | (read: um-L1 p.33) |
| Drum tab | Map for MSB 123: columns PC 1 to 2 preset, 3 to 10 user; rows Note 1 to 128 | (read: um-L1 p.33) |
| Voice operation | Arrow keys move cursor; Enter renames (16 bytes max, presets not renamable); Shift+arrows or mouse drag selects, Esc cancels; Ctrl+C / Ctrl+V copy/paste; drag and drop; right-click row header gives per-column Load/Save Vma (a per-column .vma has a different content from the whole-map .vma) | (read: um-L1 p.34 to 38) |
| Voice Edit block | Same as Voice Edit dialog plus working ALG and Drum Key (0 to 127; only for user drum voice) | (read: um-L1 p.39, p.40) |

#### 1.4.7 L1 preset voices (read: um-L1 p.48 to 51)
- Normal: MSB 122; LSB 0 = 2op GM128 voices (GrandPno ... Gunshot), LSB 1 = 4op GM128 voices; LSB 2 to 9 user (User1 to User128). Preset names and parameters cannot be changed.
- Drum: MSB 123, LSB 0; PC 1 = 2op preset drums, PC 2 = 4op preset drums, PC 3 to 10 user drums. Notes 0 to 15 UserEvent; 16 to 91 FM drum voices; 92 to 127 unusable. Preset drum note names listed run roughly from note 24 (SeqClick H) up to about 84 (the list is split across columns; the page was only partly legible in text).


# 2. Workflow from a Standard MIDI File to a finished file, per tool

Common to every tool: the SMF must be prepared for the tool (Format 0 is the only fully supported format; the MA-3 and later tools also accept Format 1 and redistribute tracks; MA-2 insists on Format 0), only the events in the guideline's table are honoured and all others are ignored, and every edit of the music is made in the external sequencer followed by Reload. The per-tool subsections below give the exact event tables, the SMF filter, voice assignment, stream wave assignment, LED and vibration, HV, content information and save options.

## 2.1 ATS-MA2 (SMAF, P and N editions)


### 2.1 Rough procedure (as the manual states it)

| Step | Action | Source |
|---|---|---|
| 1 Prepare SMF | Make an SMF following the Ringing Melody Authoring Guidelines (GL) or use an ordinary SMF as it is | um132_e p.69 |
| 2 Setting | If SMF follows the GL it converts without problems. If it is an ordinary SMF, enable SMF Filter in Option | um132_e p.69 |
| 3 Convert | Open SMF from File menu or drop it on the main dialog | um132_e p.69 |
| 4 SMF Filter | If an error occurs and filter use was enabled, a dialog asks whether to use the filter | um132_e p.69 |
| 5 Voice edit | Open Voice Edit from Voice Assign Map and edit FM/ADPCM voices | um132_e p.69 |
| 6 SMAF info | Set Time Base, LED, Vibration, Information fields | um132_e p.69 |
| 7 Playing | "SMAF is re-converted for every edit operation", so the newest SMAF can always be played | um132_e p.69 |
| 8 Save | Save the finished SMAF (.mmf) | um132_e p.69 |

The same eight steps appear in P (MLD, p_Um101_e p.56) and N (MLD, n_Um-j p.50).

### 2.2 Detailed SMF to SMAF flow with rules

1. Format: only SMF Format 0 is accepted (Gl100_e p.4). Errors: "Format of SMF must be format0" and "SMF is invalid" (more than one track, bad chunk size, bad chunk ID) (um132_e p.62-63).
2. Set Time Base before opening the SMF (um132_e p.15). Choose 4, 5, 10 or 20 ms; small values give finer timing but more data (Gl100_e p.11).
3. Tempo: the tempo in the SMF is applied; tempo changes during the song are supported; if no tempo, quarter note = 120 (Gl100_e p.4, p.9). Gl100_e p.4 also contains the sentence "Tempo cannot be changed once the data is converted into the ringing melody contents", which conflicts with the next lines saying tempo can change during play and with Set Tempo support on p.9.
4. Setup events at the very start (1:1:0) of each used MIDI channel: Channel Reserve (CC55) required, Bank Select MSB/LSB then Program Change (Gl100_e p.4-5). Order in P/N guideline: ChannelReserve, BankSelectMSB, BankSelectLSB, ProgramChange; required are ChannelReserve and ProgramChange; the rest take defaults (p_Gl100_e p.6; n_Gl-j p.5). In N the converter also errors "No BankSelectMSB/LSB" (n_Um-j p.40-41).
5. Honoured MIDI events (see Part 3.2): Bank Select MSB/LSB, Program Change, CC7 volume, CC1 modulation, CC10 pan, Note On/Off, CC6 data entry (RPN 0:0 only), CC101/100 RPN, Pitch Bend, Set Tempo, Text, Cue Point START/STOP (Gl100_e p.4-10). Everything else raises "Control Change is not supported" or a similar warning (Gl100_e p.4; um132_e p.58).
6. Conversion maps MIDI notes to MA2 channels using Channel Reserve (Part 3.5). Velocity of Note On is converted to Expression messages (Gl100_e p.8).
7. Errors are shown in a dialog with position aa:bb:cc (measure:beat:tick) where relevant (um132_e p.60).
8. If conversion fails and SMF Filter is enabled, the filter dialog offers channel selection. It forces all voices to FM presets (Part 1.6).
9. After a successful conversion the Voice Assign Map fills; the user opens each voice, edits FM parameters, registers into the library, assigns ADPCM, sets contents info, LED/vibration, checks size, plays, saves .mmf.

### 2.3 Voice assignment path

| Path | What happens | Source |
|---|---|---|
| Preset FM | Bank 122/LSB 0 = 2-op GM-order 128 voices, LSB 1 = 4-op; drum 123/PC1 = 2-op kit, PC2 = 4-op kit | um132_e p.65-68 |
| User FM voice | Normal: MSB 122, LSB 2-9, PC 1-128 (SMAF). Drum user voice: MSB 123, PC 3-10, note 13-91, with a Drum Key (0-127) set in the library | um132_e p.65-66 |
| Edit per file | Voice Edit changes the FM parameters of a voice used in this file; Regist copies it into the application library for reuse | um132_e p.9, p.28-29 |
| Library files | .vma voice list files can be loaded whole or per bank column (Part 1.7). VLF-MA2 and SVL-MA2 are such libraries | VLF_e p.4; SVL_e p.4 |
| ADPCM voices | Drum bank PC 3-10, notes 0-12 and 92-127, created from WAV. Max 32 per SMAF | um132_e p.66 |
| Conversion errors | If the SMF names a user program not in the library the voice is the default/non-sounding voice: error "Non-sounding voice is assigned" | um132_e p.64 |

### 2.4 Stream (ADPCM) wave assignment and triggering

1. Prepare WAV: 16 bit mono 8000 or 4000 Hz (um132_e p.43).
2. In MA2 Voice Library Drum tab choose an ADPCM cell (PC 3-10, note 0-12 or 92-127) and Ctrl+W or double-click, give a name (max 16 bytes), optionally down-sample 8k to 4k (um132_e p.43, p.47).
3. Put Note On/Off on those note numbers on a drum channel (BankSelectMSB 123) in the SMF. Velocity 1-127 is ignored (fixed volume); velocity 0 is Note Off (Gl100_e p.12).
4. Control volume with Channel Volume, at least 1 TimeBase before the Note On and 1 TimeBase between consecutive channel volume events; do not share the MIDI channel with FM drum voices because channel volume would affect both (Gl100_e p.12).
5. All ADPCM in one file must have the same Fs (all 8 kHz or all 4 kHz) (Gl100_e p.12; um132_e p.62).
6. Timing limits between events (Part 3.4). Violations produce the aa:bb:cc errors (um132_e p.61).
7. Alternative without SMF: set Time Base first, open Piano Roll, drag notes in the ADPCM area, drop WAV files, use SMAF ADPCM Edit for start/stop/gate/volume (um132_e p.15, p.48-55).
8. In the SMF Filter all ADPCM channels are deleted (um132_e p.32).

### 2.5 LED and vibration

Set in the main dialog: LED combo and Vibration combo name an MA2 channel (not an SMF channel). The MA2 ch Map shows which voice is on which MA2 channel. Playback of these terminal functions cannot be heard in the tool; documents call the effect "synchronous function" and say it depends on the phone supporting it (Gl100_e p.14). Details in Part 3.6.

### 2.6 HV script assignment

No HV script, haptic or scripting assignment appears in any ATS-MA2 document read (English SMAF, P, N manuals, guidelines, voice library docs; searched for HV, haptic, script: 0 whole-word hits). Not applicable to this tool family.

### 2.7 Save options

| Option | SMAF | P / N | Source |
|---|---|---|---|
| Output file | .mmf | .mld | um132_e p.12; p_Um101_e p.11 |
| Compression / format choices | No compression, no format choice, no file size limit field is offered in the dialogs | same | whole UM (not found) |
| Filtered SMF | Can be saved as .mid | same | um132_e p.12 |
| Library | .vma whole FM, whole ADPCM, or per column | same | um132_e p.36, p.44 |
| Automatic backup | fm_temp.vma (FM voices); adpcm_temp.vma created when ADPCM data is loaded | N: fm_temp_n.vma, adpcm_temp_n.vma | um132_e p.36, p.56-57; n_Um-j p.37-38 |
| Re-edit of saved file | Not possible. SMAF/MLD open is playback only | same | um132_e p.12 |

---


## 2.2 ATS-MA3 (L and N editions)


### 2.1 Official flow (L and N)

1. Prepare the environment: commercially available PCM data tool and MIDI sequencer in addition to the authoring tool (read: INT-L p.6).
2. Collect/edit PCM data in a commercial editor; save as WAV or AIFF (read: INT-L p.6).
3. Author the SMF in any sequencer, saved as SMF Format 0 (Format 1 is converted internally but "not guaranteed"; N simple manual says Format 0 or 1 are accepted and other formats cannot be converted) (read: INT-L p.6; GL-L p.6; SM-MIDI p.2).
4. Import into the tool, edit voices, paste Stream PCM, edit management information (read: INT-L p.6).
5. Verify the sound in the emulator; if not complete, loop back (read: INT-L p.6).
6. Save as MLD (read: INT-L p.6).

### 2.2 Step by step in the tool

| Step | Action | Detail and rules | Source |
|---|---|---|---|
| 1 | Create SMF in sequencer | Use only the MIDI events of the guideline; others are ignored. Insert at least one note event, otherwise conversion can fail (GL-N). Put a master volume SysEx in. Start channels with Bank Select then Program Change | (read: GL-L p.8; GL-N p.10; UM-L p.23) |
| 2 | Choose voices in the SMF | User voice (editable) must be specified by Bank Select; preset voices need no bank specification | (read: SM-MIDI p.1) |
| 3 | Load voice libraries | Optional. Voice list files (*.vm3) opened before the SMF are auto-assigned on import | (read: SM-VOICE p.1) |
| 4 | Set FM mode | Preference or Preference Bar, with no song open | (read: UM-L p.26) |
| 5 | File, Import from SMF (Ctrl+L) | File dialog (*.mid), conversion, then Score Window appears. Import runs checks: event density (warnings above 500 average and 1000 maximum byte/s), RAM size, note 115-127 ignored, overlapping notes tied | (read: UM-L p.11, p.81) |
| 6 | Press Play (Space) | Sequence: song read to Score Window, checked, converted, sent to MA-3 emulator, playback bar shown | (read: UM-L p.12) |
| 7 | Edit voices | see 2.3 | |
| 8 | Add Stream PCM | see 2.4 | |
| 9 | LED / vibration | N: tick VS and LED per channel or STM row, or set by SMF meta event (GL-N 3.6.6) | (read: UM-N p.29; GL-N p.23) |
| 10 | Edit Information | Distribute, Code Type, title, date, copyright, management information | (read: UM-L p.43) |
| 11 | Volume balance | Mixer, Velocity Change, master volume | (read: UM-L p.41-42) |
| 12 | Check polyphony, density | DVA Checker, Event Density window | (read: UM-L p.47, p.42) |
| 13 | File, Save As | Save dialog; file saved as MLD (*.mld). Save also fails when errors in 3.x below occur | (read: UM-L p.15) |

### 2.3 Voice assignment workflow

1. SMF carries Bank Select MSB/LSB and Program Change per channel; on import each used (bank, program, and for drums note) combination becomes an entry in the Voice Assign Map (max 128) (read: UM-L p.35).
2. Default content of the Voice List is the preset bank voices; a loaded voice file fills the bank entries (read: UM-L p.33; SM-VOICE p.1).
3. To change a voice: in Voice List right-click, Copy; in Voice Assign Map right-click the target voice name, Paste (or Paste Voice List and pick from the menu) (read: UM-L p.13, p.36).
4. To edit: double-click the voice name in Voice List or Voice Assign Map; only user banks are editable; preset and ROM voices are not (read: UM-L p.29, p.49).
5. Edited voices in the Voice Assign Map are only reflected into the Voice List with Export to Voice List; saving a voice file saves the Voice List only (read: SM-VOICE p.5).
6. Voice List voices differing from the map's voices show the blue C flag (read: UM-L p.29).
7. Drum voice: per note number, the program (kit) selects the set; the user can replace a note's instrument by pasting from Voice List drum tab (read: UM-L p.33-34).
8. Library import: Bank files go into Voice List by right click, Import from Bank Voice; Normal bank files only into bank 124, drum files only into 125; wrong bank is refused (read: VLF-L p.4; VLP-L p.4; VLW-L p.5).
9. Key Control and voices: voices of program numbers 115 to 127 are treated as drum voices (no key control) (read: UM-L p.69).
10. Per-voice RAM cost shown in TS[B] (read: UM-L p.35).

### 2.4 Stream PCM workflow (WAV to MLD)

1. Load an SMF with no MIDI events, or one containing Stream notes (Bank MSB 125, notes 0 to 12 and 92 to 110) (read: UM-L p.31).
2. Open Piano Roll; if notes for Stream exist, the WaveID for the note appears automatically (read: UM-L p.31).
3. Register WAVE data in Stream PCM Assign Map (right click in blank area, New, choose file; or load an existing *.sm3). Wave data should have an optimised sampling frequency beforehand; note numbers must match WaveIDs when the SMF already holds Stream notes (read: UM-L p.31, p.14).
4. Drag and drop from the map onto Stream PCM Edit View; event created at drop point; two lanes (Upper/Lower) because the maximum is two simultaneous voices (read: UM-L p.14, p.31).
5. The tool inserts a program change at tick 0 for the channel automatically when Stream notes are inserted (N: "ストリームPCMのノート･イベントが挿入された場合は、そのチャンネルの先頭(0 tick)にプログラム・チェンジを自動挿入") (read: GL-N p.12, p.14).
6. Set a Stream wave pan by double-clicking the Pan cell (Stream PCM Wave Panpot dialog) (read: UM-L p.39).
7. Adjust with drag (move), end-drag (length), double-click (velocity, default 100 in the simple manual), right-click (delete) (read: UM-L p.31; SM-STM p.4).
8. Reserve count: Stream PCM Reserve button in Edit View (0, 1 or 2; costs 0, 1024, 2048 bytes RAM) (read: UM-L p.24, p.31).
9. Save the wave collection as *.sm3 (Export to Stream PCM File) for reuse; sample SMFs for VLW-MA3 ship with matching .sm3 files and must be read in the Stream PCM Assign Map (read: UM-L p.40; VLW-L p.10).
10. Reloading an SMF that holds Stream events asks "Stream PCM events exist in SMF. Do you overwrite Stream PCM Edit View?" (read: UM-L p.82).
11. Sample sets: "Sound file (AIFF/WAVE) ... encoding-processed (compressed) StreamPCM"; the N guideline limit: ADPCM at most 16 kHz, PCM at most 8 kHz, lower limit 4 kHz both (read: GL-N p.27). UM and error messages only allow 4 bit ADPCM streams; an error "8bit PCM stream audio exist" blocks saving (read: UM-L p.78). Disagreement between GL-N p.27 (mentions PCM streams at 8 kHz) and UM (only ADPCM accepted); no mixing rule is documented.

Stereo Stream: the Stream wave pair system exists in N (SysEx 08H) so that two waves (e.g. left/right) start together; for stereo streams the reserved voice count must be 1 (read: GL-N p.25; GL-L p.20). The L edition does not have a pair message; GL-L says only "When designating a Stereo Stream, be sure to designate 1" (read: GL-L p.20).

### 2.5 Sequencer plus tool loop

Run both; load the same file in each; edit in sequencer; save as SMF Format 0 or 1 without changing folder or file name; click SMF Reload button or File, Reload from SMF; play (read: UM-L p.15).

### 2.6 Which MIDI events are honoured (SMF filter)

Only the events in Table 2 are used; everything else is ignored (read: GL-L p.8; GL-N p.9). The table, with N-only rows marked:

| Event | Bytes | Range / default | Rule | Source |
|---|---|---|---|---|
| Note On | 9n kk vv | L: kk 0 to 114, N: kk 0 to 127; velocity 1 to 127, 0 = Note Off | Normal channel plays 21 to 114; notes 0 to 20 and 115 to 127 ignored. Drum/Stream channel notes 0 to 12, 92 to 110 start Stream PCM. N: do not use velocity 10 or below (some handsets e.g. N2051 may not sound) | (read: GL-L p.9; GL-N p.10) |
| Note Off | 8n kk vv | velocity ignored | Gate time under 1 tick is treated as 1 tick, but Stream PCM under 1 tick is dropped. Same note overlapping in the same channel: one sound until the last note off. Notes of about 10 ms or less may not sound (quantization) | (read: GL-L p.9-10) |
| Program Change | Cn pp | 0 to 127, default 0 | Put right after Bank Select at channel start; mid-song change affects only the next note; not allowed while sounding in mono mode | (read: GL-L p.10) |
| Bank Select | Bn 00 mm, Bn 20 ll | MSB 124 or 125 (N also 122, 123), LSB 0 to 127, default 0/0 | latest message wins; MSB 125 makes the channel Drum/Stream PCM | (read: GL-L p.11) |
| Modulation | Bn 01 vv | 0 to 127, default 0 | vibrato depth multiplier: 0 off, 1-31 x1, 32-63 x2, 64-95 x4, 96-127 x8 of the voice DVB; invalid on Stream/drum notes | (read: GL-L p.12) |
| Channel Volume | Bn 07 vv | default 100; gain dB = 20 log(vv^2 / 127^2) | invalid on Drum/Stream notes (use velocity for streams) | (read: GL-L p.13) |
| Panpot | Bn 0A vv | default 64; L = 20 log cos(pi/2 vv/127), R = 20 log sin(...) | valid for Stream notes; avoid two settings at the same time | (read: GL-L p.13) |
| Expression | Bn 0B vv | default 127; Exp dB = 20 log(vv^2/127^2) | invalid on Drum/Stream notes | (read: GL-L p.14) |
| Hold 1 | Bn 40 vv | 0 to 63 off, 64 to 127 on; default 0 | needs SUS on in the voice; put damper on 10 ms before note off; invalid on drum/stream | (read: GL-L p.14) |
| Data Entry, RPN | Bn 06/26, Bn 64/65 | default 127/127 for RPN | | (read: GL-L p.15) |
| Pitch Bend Sensitivity | RPN 0/0 + data entry | MSB 0 to 24 (semitones), LSB fixed 0, default 2/0 | N: MSB=0 makes later pitch bend ignored; bend value holds, so reset bend first | (read: GL-L p.15; GL-N p.18) |
| Mono Mode ON | Bn 7E 01 | | channel to mono (legato); invalid on drum/stream; do not set during a note; "simultaneous" means 1.5 ms or less | (read: GL-L p.16) |
| Poly Mode ON | Bn 7F 00 (the L text body says 7F 01, table says 7F 00) | | no mode changes mid-song | (read: GL-L p.8, p.16) |
| Pitch Bend | En ll mm | centre 0/64 | N: bend steps in multiples of 256 over -8192 to 8191, table in GL-N p.30-32 | (read: GL-L p.16; GL-N p.20) |
| Tempo | FF 51 03 | 20 to 255 quarter notes per minute; out of range clamped | tempo changes allowed; default 120; cannot be changed in tool after import | (read: GL-L p.7, p.17) |
| Marker Q00 / Q0F | FF 06 03 51 30 30 / 46 | pair | play start and end for partial mode; absent = start and end of song; saved MLD is always whole-song mode | (read: GL-L p.17; GL-N p.22) |
| Copyright | FF 02 | text | becomes MLD Copyright | (read: GL-L p.17; GL-N p.21) |
| Cue Point START / STOP | FF 07 05 START / FF 07 04 STOP | | START = time 0; data after STOP ignored; one pair; STOP after last note off | (read: GL-L p.18; GL-N p.22) |
| Master Volume SysEx | F0 7F 7F 04 01 ll mm F7 | default 100, LSB ignored | recommended: raise to the maximum that does not clip | (read: GL-L p.19) |
| Stream Wave Panpot SysEx | F0 43 79 06 7F 0B id cc dd F7 | id 1 to 32; cc 0 = set, 1 = clear all, 2 = pan off (0 dB); pan 0 to 127 | once received, channel pan is off for that stream; not to change during note | (read: GL-L p.20) |
| Stream Pronunciation Number SysEx | F0 43 79 06 7F 07 dd F7 | dd 0 to 2 | limits simultaneous streams; 0 frees RAM when no stream is used | (read: GL-L p.20) |
| N only: Text meta | FF 01 | XF Information Header (title, composer) | converted to MLD header items | (read: GL-N p.21, p.28) |
| N only: Channel status | FF 7F 14 43 02 00 04 + 16 bytes | per channel value: 0 VS off LED off, 1 VS off LED on, 2 VS on LED off, 3 both on | sets vibration and LED per channel 1 to 16 | (read: GL-N p.23) |
| N only: Stream PCM Pair SysEx | F0 43 79 06 7F 08 CL No1 No2 F7 | CL 0 = pair, 1 = release; WaveIDs 1 to 32 | note on/off of one wave triggers both, simultaneous start guaranteed | (read: GL-N p.25) |
| N only: User Event SysEx | F0 43 79 06 7F 10 id F7 | id 0 to 15 | interrupt marker for Java or games; no effect on playback; keep 100 ms between user events | (read: GL-N p.26) |
| Explicitly invalid (N list) | All Sound Off Bn 78, Reset All Controllers Bn 79, All Notes Off Bn 7B, XF rehearsal mark | | no effect in the MLD tool | (read: GL-N p.18-19, p.30) |

Tracks: the 16 MIDI channels are put into four MLD tracks: 1-4, 5-8, 9-12, 13-16; no "inside omission" of tracks is allowed, so use channel 1 upward to save size (read: GL-L p.6).
Channel attribute: channel 10 is Drum, others Normal unless set by Bank Select (read: GL-L p.7).
Time base: fixed 48; tick_MLD = tick_SMF * 48 / timebase_SMF; SMFs whose time base is not divisible by 48 are not guaranteed (read: GL-L p.7).

### 2.7 Save and file types

| File | Extension | Role | Source |
|---|---|---|---|
| Standard MIDI File | .mid | input (Format 0 or 1) | (read: UM-L p.18) |
| MLD file | .mld | output, also readable (Open adds to File List); Save, Save As | (read: UM-L p.18) |
| MA-3 voice file | .vm3 | all voices (File menu) or one bank (Voice List popup) | (read: UM-L p.51) |
| MA-2 voice list | .vma | import only | (read: UM-L p.19) |
| Stream PCM file | .sm3 | collection of Stream waves (map export/import) | (read: UM-L p.40) |
| Sound files | .aif, .wav (AIFF/WAVE) | Stream PCM source, PCM voice source, FM user wave source (N) | (read: UM-L p.38, p.59; UM-N p.55) |
| DVA check output | DVAChecker_result.txt | in install folder | (read: UM-L p.47) |
| .vm5, .sm5 | MA-5 tool only | named in the simple manuals; MA-3 reads vm3 and sm3 only | (read: SM-VOICE p.5; SM-STM p.3) |
| MA3_AT.ini | settings | required at startup | (read: UM-L p.78) |

Save options: the tool shows no compression, "contents code" or similar option dialog. The only output-affecting settings are Preference Output Format (display only), mode FM16/FM32, Edit Information, Distribute and Code Type. Protection or copy control beyond Distribute (allow/prohibit) is not mentioned. No MMF/SMAF output exists in these tools (read: UM-L p.15, p.43, p.45).

### 2.8 Volume handling in the workflow (N manual set)

- MA-3 and MA-5 differ: on MA series FM is the reference and WT (wavetable) and STREAM are raised 12 dB; MA-3 does it in software inside one volume setting (MasterVolume + Velocity), clipping when above -12 dB; MA-5 does it in hardware with no restriction (read: VOLBAL p.4).
- Velocity curve: MA-3 20 Log(x/127), MA-5 40 Log(x/127) (read: VOLBAL p.4).
- Per target: SMAF/MA-3 20 log, +12 dB SW; SMAF/MA-5 40 log, +12 dB HW; MLD/domestic MA-3 (N504) 20 log, stream 20 log, SW; MLD MA-5 N505, N252: velocity 40 log, stream velocity 20 log, SW; MLD overseas/FOMA MA-3: velocity 40 log, stream 20 log; MLD N900, N506 and later: 40 log both, HW (read: VOLBAL p.7).
- Conversion cases: MLD/N504i to N505i (velocity 20 to 40 log for FM/WT); MLD/N504i or SMAF/MA-3 to SMAF/MA-5 (velocity conversions for FM/WT and stream plus emulate the +12 dB SW limit); MLD/N505i to SMAF/MA-5 (stream velocity and +12 dB limit) (read: VOLBAL p.8).
- Yamaha recommends authoring to MA-5 spec in future (SMAF-MA5 / MLD N900, N506) and to confirm on real handsets (read: VOLBAL p.6-7).
- Velocity Change dialog with curves 20logto40log and 40logto20log implements this conversion (read: UM-N p.43).


## 2.3 ATS-MA5 SMAF edition (with HVTool)


### 2.1 Overall flow (read: INT p.9; SP-MIDI p.1-3)
1. Arrange environment: this tool plus a PCM/audio editing tool, a MIDI sequencer, a MIDI keyboard (read: INT p.9).
2. Collect/edit PCM data; save WAV or AIFF (read: INT p.9).
3. Author an SMF in the sequencer following the guideline; save as SMF Format 0 or 1 only (read: GL5 p.7; SP-MIDI p.2).
4. In the tool: set AT mode and contents mode, tick HV if needed, then open the SMF.
5. Edit voices, paste stream PCM, assign HV scripts, set VS/LED, edit information.
6. Check RAM, density, STM size, DVA and total length; verify by playback.
7. Save as .mmf. Iterate: re-edit the SMF in the sequencer and use Reload from SMF (Ctrl+R).

### 2.2 SMF to finished SMAF/MMF, step by step

| Step | Action | Rule / limit | Source |
|---|---|---|---|
| 1 | Start tool; Option > Preference: AT Mode MA-3 or MA-5; Contents Mode FM16/FM32/ALL64; tick HV before reading SMF if the piece will carry HV | Contents Mode cannot change while a file is open; HV check unavailable in ALL64 | (read: UM p.23, 62-63) |
| 2 | File > Import From SMF (Ctrl+L) | Format 0 or 1 only. Must contain at least one note event. Channel 10 is a drum channel unless bank select says otherwise | (read: GL5 p.7-8; UM p.15) |
| 3 | Score window opens. Check VS and LED boxes per channel | Stored as Channel Status | (read: SP-MIDI p.3; GL5 p.23) |
| 4 | Open Voice List and Voice Assign Map; optionally load voice files or a library; copy from Voice List and paste on the Voice Assign Map voice; or double-click a user voice to edit | Only user voices (bank rules below) are changeable. Voice List entries are applied by bank and program | (read: SP-VC p.1-4) |
| 5 | Stream PCM: open Piano Roll > Stream PCM Edit View; register WAVE files in Stream PCM Assign Map (New), drag waves to STM Ch1/Ch2; set Reserve | Max 32 waves, 2 simultaneous; bytes/s limit | (read: SP-STM p.1-2; UM p.36) |
| 6 | HV: tick HV bar, tick HV on the channel in Score window, open HV-Script Assign Map, New, type or open a .hvs script, OK; drag the script from the map to the HV sequence track and move it to its time | MA-5 mode only; HV channel must hold at least one note | (read: SP-HV p.1-4; UM p.37) |
| 7 | AL: tick AL on channel; open voice from Voice Assign Map; AL tab; set filter | MA-5 mode, not ALL64; max 16 AL voices | (read: SP-AL p.1) |
| 8 | Karaoke: set channel and scoring sections; cue points | 16 sections | (read: UM p.32-40) |
| 9 | Edit Information dialog | | (read: UM p.60) |
| 10 | Preference: Copy Status / Edit Status flags | | (read: UM p.62) |
| 11 | Optional: Velocity Change, Transpose, Mixer mute/solo for audition | | (read: UM p.58-61) |
| 12 | Verify: Density bars, STM bar, RS in Report bar, DVA Checker, playback with Control bar | Red blinking AD/MD/MDP blocks save | (read: UM p.20-26, 63) |
| 13 | File > Save / Save As (.mmf). Optionally Save Voice File (.vm3/.vm5) and Export to Stream PCM File and Multi HV-Script File to reuse assets | Conversion errors listed in PART 3, 3.7 | (read: UM p.15) |

### 2.3 MIDI events that are honoured (SMF filter)

The tool uses only the events below and ignores everything else; Export to SMF outputs only these (read: GL5 p.9; UM p.15). The guideline says SMF with other events is "not guaranteed" (read: GL5 p.5). Defaults are what the tool assumes when absent.

| Event | Bytes | Range / default | Behaviour | Source |
|---|---|---|---|---|
| NoteOn | 9n kk vv | note 0-114 (A=69 is 440 Hz); vel 0 = NoteOff | Velocity curve 40log(vel/127) dB in MA-5 (20log in MA-3). Notes 0-12 and 92-110 on drum/stream channel start stream PCM. On HV channel note 0-63 = HV-Script ID. Notes 115-127 are dropped with a warning. Same note overlapping in one channel is not guaranteed; simultaneous notes are offset by about 115 microseconds | (read: GL5 p.10-11; UM p.93) |
| NoteOff | 8n kk vv | velocity ignored | Ignored on HV channel | (read: GL5 p.11) |
| Program Change | Cn pp | 0-127, default 0 | Ignored on HV channel (HV voice chosen in script). Do not change program while the channel sounds ("Program Change is specified at the timing of sounding notes" conversion error). Tool auto-inserts it at tick 0 when stream notes are added in Piano Roll | (read: GL5 p.11; UM p.89) |
| Bank Select | Bn 00 mm / Bn 20 ll | default 0/0 | See bank table below. Ignored on HV channel. Last one on the time axis wins | (read: GL5 p.12-13) |
| Modulation | Bn 01 | 0 off; 1-31 x1; 32-63 x2; 64-95 x4; 96-127 x8 of voice vibrato depth | invalid for stream notes, HV | (read: GL5 p.14) |
| Channel Volume | Bn 07 | default 100; gain = 20 log(v^2/127^2) | invalid for stream notes; valid for HV | (read: GL5 p.14) |
| Panpot | Bn 0A | default 64; L = cos, R = sin law | valid for stream and HV | (read: GL5 p.15) |
| Expression | Bn 0B | default 127 | | (read: GL5 p.15) |
| Hold 1 | Bn 40 | 0-63 off, 64-127 on, default 0 | Does not work on stream notes, AL filter, HV; voice needs SUS on. Do not place NoteOff and Hold on the same tick | (read: GL5 p.16) |
| Filter Resonance | Bn 47 | default 64, relative to voice | Meaningful for AL voices; invalid on drum/stream, HV | (read: GL5 p.16) |
| Brightness | Bn 4A | default 64 | Cutoff relative shift, effective at Fc3 sustain stage; invalid on drum/stream, HV | (read: GL5 p.17) |
| Data Entry | Bn 06 / 26 | | RPN only; ignored after NRPN | (read: GL5 p.17) |
| RPN | Bn 64 ll / 65 mm | default 127/127 | Only Pitch Bend Sensitivity (0/0): MSB 0 to 24 semitones, default 2 | (read: GL5 p.18) |
| All Sound Off | Bn 78 00 | | | (read: GL5 p.18) |
| Reset All Controllers | Bn 79 00 | Modulation 0, Expression 127, Hold 0, RPN 127/127, pitch bend center, velocity 64; Program, Bank, Volume, Pan not reset | Place before Start point | (read: GL5 p.19) |
| All Note Off | Bn 7B 00 | | Ignored on HV; unreliable on WT voices in ALL64 (do not use) | (read: GL5 p.19, 35) |
| Mono Mode On | Bn 7E 01 | only before first note | Legato; invalid on drum/stream; two note-ons at same tick keep only the last | (read: GL5 p.20) |
| Pitch Bend | En ll mm | center 0/64 | invalid on stream notes; valid on HV | (read: GL5 p.20) |
| Tempo | FF 51 03 | 10 to 1000 quarter notes per minute; default 120; tempo changes inside music are honoured | Cannot change tempo after import | (read: GL5 p.8, 21) |
| Text | FF 01 | XF info header | Becomes info items | (read: GL5 p.21) |
| Copyright | FF 02 | | Becomes Copyright of Optional Data Chunk | (read: GL5 p.21) |
| CuePoint START/STOP | FF 07 05 "START" / FF 07 04 "STOP" | START at or before first NoteOn, STOP after last NoteOff, as a pair | Start/Stop Point | (read: GL5 p.22) |
| XF rehearsal mark | FF 7F 04 43 7B 02 rr | Intro, Ending, A to E map to Phrase List PI, PE, PA, PB, PS (Sabi), PK, PR | Between START and STOP; terminals usually ignore | (read: GL5 p.23) |
| Channel Status | FF 7F 14 43 7B 02 00 04 ss x16 | 0 none, 1 LED, 2 VS, 3 both | Per channel VS/LED | (read: GL5 p.23) |
| AL channel | FF 7F 06 43 02 01 01 cc dd | cc 0-15, dd fixed 1 | Place at tick 0 before program change | (read: GL5 p.24) |
| HV channel | FF 7F 06 43 02 01 02 cc dd | cc 0-15, dd fixed 1 | Same as mono; one NoteOn per tick; tick 0 recommended | (read: GL5 p.24) |
| Karaoke channels | FF 7F 06 43 02 01 05 ch1 ch2 | bitmask for ch15..0 | Saved in MD tag | (read: GL5 p.24) |
| Karaoke sections | FF 7F 05 43 02 01 06 00/01 | 16 sections P0..Pf, no overlap | To Phrase List | (read: GL5 p.25) |
| Master Volume | F0 7F 7F 04 01 ll mm F7 | default 100 | final stage; raise to the clip limit | (read: GL5 p.26) |
| Stream PCM wave panpot | F0 43 79 06 7F 0B ii cc dd F7 | WaveID 1-32; cc 0 set, 1 clear, 2 pan off | Per wave pan; not changeable while sounding | (read: GL5 p.27-28) |
| User event | F0 43 79 06 7F 10 dd F7 | dd 0-15 | For Java/game; at least 100 ms spacing | (read: GL5 p.27) |

MA-3 guideline differences: Poly Mode On (Bn 7F 00) is listed; Filter Resonance, Brightness, AL and HV items are not (Karaoke and rehearsal marks are in both); MA-3 has a Stream PCM Pair sysex F0 43 79 06 7F 08 CL No1 No2 F7 (pair two waves so one note triggers both) that GL5 does not list (read: GL3 p.17, 24). In MA-3, pitch bend sensitivity MSB=0 disables bend (read: GL3 p.15).

#### Bank select applicability (read: GL5 p.12-13; SP-MIDI p.1, 3; UM p.48)

| MSB | LSB / Pch | Result |
|---|---|---|
| 122 or 124 (normal; 122 is mapped to 124 for MA-2 SMFs) | LSB 0 | Preset voice (ROM) |
| 124 | LSB 1 to 9 | User voice (editable) |
| 124 | LSB 10 to 127 or unspecified | LSB replaced with 1 |
| 123 or 125 (drum/stream; 123 mapped to 125) | LSB 0, Pch 0 and 1 | Preset drum kits |
| 125 | LSB 0, Pch 2 to 9 | User drum |
| 125 | Pch 10 to 127 | Pch replaced with 2 |
| Other MSB (0-121, 126, 127) or none | | On channel 10 becomes MSB 125/LSB 0/Pch 2; on other channels MSB 124/LSB 1 |
14-bit values: 124/0 = 15872 up to 124/9 = 15881; 125/0 = 16000 (read: GL5 p.12). Bank MSB 125 makes a drum/stream channel; channel 10 without bank select is drum (read: GL5 p.8). Normal bank channels take key control, drum bank channels do not (read: GL5 p.13).

#### Key control status rules (read: GL5 p.35)
Key control OFF when: bank MSB is only 125 followed by program change; or channel 10 lacks MSB 124/122; or there are no note events. Otherwise "non-appointed".

### 2.4 Voice assignment path
1. Voice List (per bank, 128 programs or drum notes) is the library; Voice Assign Map is what the piece uses (read: SP-VC p.1).
2. "C" blue circle shows differences between map and list (read: UM p.30, 47).
3. Replace: copy in Voice List, paste on map voice, or "Paste Voice List" menu from the map. Edit: double-click voice, edit, OK. Push edits back with Export to Voice List so Save Voice File includes them (read: SP-VC p.2-5).
4. Save: Save Voice File (all) or Export to Bank Voice File (per bank). Voice file types .vm3 (MA-3) and .vm5 (MA-5); in MA-5 mode choose by file type (read: SP-VC p.5).
5. Drum assignment: drum voices are addressed by note (13 to 91 editable; list notes 24 to 84 populated in presets); DrumKey sets which key triggers a voice (read: UM p.42, 65, 69, 85-86).
6. Real-time voice edit: voices are sent to the emulator while editing, and Send Bank Voice Message sends a bank (read: INT p.5, 7; UM p.95).
7. Copying 4-op voice into FM32 map is refused: "Can not paste voice parameter. Can not assign 4 operators on GM1 mode" (read: UM p.92).
8. Saving .vm3 from MA-5 mode: Fs and LP/EP may be auto-adjusted and AL Noise voice is replaced with a preset voice, both with warnings (read: UM p.94).

### 2.5 Stream PCM assignment and triggering
1. Register wave: Stream PCM Assign Map > New, sound file AIFF or WAVE (read: UM p.51). Stereo is stored as one Wave ID (read: UM p.51).
2. Fs must be prepared beforehand (tool shows errors outside range). Tool converts to 4-bit ADPCM or 8-bit PCM per file bit depth (see 3.5).
3. Drag onto STM Ch1 or Ch2 lane; the tool writes note events on a channel without notes using bank MSB 125 and the note number of the Wave ID (0-12 or 92-110) plus Program Change and Bank Select at tick 0 (read: GL5 p.11, 13; UM p.36).
4. Velocity per event (double-click) sets level; channel volume and expression do not apply to stream notes, only velocity (read: GL5 p.14). Panning: either channel pan CC (shared if two waves sound in one channel, changeable while sounding) or per-wave Stream Wave Panpot sysex (individual, not changeable while sounding) (read: GL5 p.28).
5. Maximum simultaneous voices set by Reserve (0, 1 or 2); sounding more than reserved is not guaranteed (read: GL5 p.28; UM p.21).
6. Per-channel VS/LED for stream notes: click VS/LED in the STM field of Score window; at least one wave must be assigned for the control to be active (read: UM p.35).
7. Save/Reuse: Export to Stream PCM File (.sm3 / .sm5) for a set of up to 32 waves (read: SP-STM p.3).

### 2.6 LED and vibration
- Per channel VS and LED check boxes on Score window; written as Channel Status events (read: GL5 p.23). Stream notes use a separate STM channel-status window (read: UM p.33, 35).
- Playback check lamps and blink rates exist only in the tool (read: UM p.23).
- Guideline: apply to channels that do not sound notes continuously, e.g. a track of only hi-hat; short gate times and short note gaps may not be visible because of the motor response; test on a phone (read: GL5 p.32).

### 2.7 HV script assignment
Steps: MA-5 mode; HV check; HV on a channel; Piano Roll HV sequence view shows; create scripts in HV-Script Assign Map; drag to sequence; move to time; scripts correspond to note numbers 0 to 63 = script IDs; note intervals of different HV notes at least 100 ms; no more than 100 bytes per clause; cannot be saved otherwise (read: UM p.37, 55, 89; GL5 p.10, 30). HV channel is mono-like (no two NoteOns at the same tick). HV check box cannot be toggled when RAM is already over (read: GL5 p.31). SMF with HV notes: HV Sequence Edit View asks to overwrite on Reload (read: UM p.96).

### 2.8 Save options and output
- Saved .mmf format follows AT mode (SMAF/MA-3 or SMAF/MA-5) (read: UM p.15).
- No compression or format selection dialog exists in the manual; the only format choices are AT mode, Contents Mode, Copy/Edit status flags, and the time base chosen at conversion (GL says 4/5/10/20 ms, GL5 p.8; GL3 p.6) but no field for it is documented in UM (the Control bar TB is display only; read: UM p.19).
- Stream wave encoding is chosen automatically by input bit depth (see 3.5); no selector is documented.
- Export to SMF writes back guideline events only (read: UM p.15).
- Total length after conversion must exceed 20 ms and not exceed 2,000,000 ms; SMAF size not over 256000 bytes (read: UM p.89; GL3 p.31).
- File path max 260 bytes; file name (without extension) max 59 bytes (read: UM p.89).

---


## 2.4 ATS-MA5 L, S and N editions


### 2.1 Overall flow stated by the INT guides
Prepare environment (commercial PCM editor, MIDI sequencer, MIDI keyboard) -> collect and edit PCM data (WAV or AIFF) with a separate tool -> author the SMF in your sequencer (Format 0 recommended) following the Contents Authoring Guideline -> read the SMF into the tool, edit voices, paste Stream PCM (and HV in N) -> audition -> if not complete loop back -> Save as MLD (MFi in N) (read: L-INT p.7), (read: N-INT p.9). Existing PCM data or MIDI data may skip steps.

### 2.2 SMF to finished file, step by step (L/S; N differences marked)
| Step | Action in tool | Rules and limits | Source |
|---|---|---|---|
| 0 | Before importing: choose Contents Mode in Preference bar (FM16, FM32, ALL64; N also Mobile Type, HV check box) | cannot change with a file open; N: tick HV before reading an SMF that carries HV | (read: L-UM p.19), (read: N-UM p.56) |
| 1 | File > Import From SMF (Ctrl+L), or File > New for a file without SMF | Format 0 or 1; importing computes RAM size and event density; density over 1000 / 500 byte/s refuses ("Can not convert. Max Event Density must be under 1000 byte/s") | (read: L-UM p.17, p.75) |
| 2 | Score window shows channels; set VS, LED, AL (and HV in N), Ctyp, Mute per channel | AL channels mono; HV before AL | (read: L-UM p.23), (read: N-UM p.26) |
| 3 | Voices: Voice Assign Map shows every voice used (max 128). Assign from Voice List by Import from Voice List (same bank and program), by Copy/Paste, or by "Paste Voice List" menu on the name. Load a voice library .vm5 into Voice List first (File > Open Voice File or right-click Bank MSB > Import from Bank Voice) | libraries import into Normal bank 124 (VLA); drum kits as bank files | (read: L-UM p.34, p.47-49), (read: VLA-e p.29) |
| 4 | Edit voices: double-click the name in Voice Assign Map or Voice List -> Voice Edit (FM, PCM, AL tabs). Real-time audition with "Channel No." (N) and on-screen keyboard | built-in ROM voices cannot be opened; default voices editable in the Voice Assign Map but not exportable | (read: L-UM p.23, p.34) |
| 5 | Drum voices: edit per note in Drum tab or assign map; PCM drums are RAM waves (RM unticked, load wave) or one of the 7 ROM waves | drum notes 13-91; user drum banks LSB 2-9 | (read: L-UM p.46, p.56) |
| 6 | Stream PCM: open Stream PCM Assign Map, right-click New, choose WAVE/AIFF (Fs optimised in advance); or Import from Stream PCM File. Then in Piano Roll > Stream PCM Edit View drag waves onto the upper/lower lane; set Reserve; set wave pan | see 2.4 | (read: L-UM p.26) |
| 7 | (N) HV: see 2.5 | | (read: N-UM p.31) |
| 8 | Cue points: right-click tick area, set Start and Stop point (N also Q00 / Q0F) | Start before Stop | (read: L-UM p.24) |
| 9 | Contents information: Window > Edit Information | see 1.7 | (read: L-UM p.41) |
| 10 | Check: Report bar RS vs 8192, Status bar SZ vs 256000 bytes, Density bar AD/MD, DVA Checker for polyphony, Event Density window to locate overloaded spots. Control bar TC/KC for trial only | | (read: L-UM p.17, p.20, p.44) |
| 11 | File > Save (Ctrl+S) as MLD (MFi in N); File > Save Voice File for the voice list; File > Export to SMF to round-trip | Save refused while AD/MD red; N Save refused with no note events | (read: L-UM p.20), (read: N-UM p.14) |

### 2.3 Which MIDI events the tool honours (SMF filter)
Only these events are read; "all other events are ignored; there is no event that must be designated" (read: L-GL p.8).
| Event | Status | Handling | Source |
|---|---|---|---|
| Note On | 9n kk vv | normal channel keys 21-114; 0-20 and 115-127 ignored; drum channel: 13-91 drum, 0-12 and 92-110 Stream PCM, 111-127 ignored; vel 0 = Note Off; velocity curve 40*log(vel/127) dB | (read: L-GL p.9) |
| Note Off | 8n kk vv | velocity ignored; gate under 1 tick treated as 1 tick, but Stream gate under 1 tick is ignored; do not overlap the same note in one channel | (read: L-GL p.9) |
| Bank Select | Bn 00 mm, Bn 20 ll | default 0/0; melody MSB 124 LSB 0-9, drum MSB 125 LSB 0; MSB 0-121 and 126-127 are replaced by User Melody (User Drum1 on channel 10); MSB 122, 124 normal; MSB 123, 125 drum/stream with LSB read as 0; last message wins; MSB 125 makes the channel drum/stream | (read: L-GL p.10) |
| Modulation | Bn 01 vv | default 0; 0 off, 1-31 x1, 32-63 x2, 64-95 x4, 96-127 x8 of the voice's vibrato depth; invalid for stream notes; N: not valid on HV channel | (read: L-GL p.11), (read: N-GL p.14) |
| Channel Volume | Bn 07 vv | default 100; gain = 40*log(vv/127); invalid for stream notes; stream waves are balanced by velocity | (read: L-GL p.12) |
| Pan | Bn 0A vv | default 64; L gain 20log(cos(pi/2*vv/127)), R gain 20log(sin(...)); L: invalid for stream notes; N-GL: also valid for stream notes (disagreement); do not set pan twice at the same time on a channel (the last is dropped) | (read: L-GL p.12), (read: N-GL p.15) |
| Expression | Bn 0B vv | default 127; gain 40*log(vv/127); invalid for stream notes | (read: L-GL p.13) |
| Hold 1 | Bn 40 vv | 0-63 off, 64-127 on; default 0; invalid for stream notes; put damper-on 10 ms or more before note-off; voices need SUS | (read: L-GL p.13) |
| Data Entry | Bn 06 mm, Bn 26 ll | for RPN only | (read: L-GL p.14) |
| RPN | Bn 64 ll, Bn 65 mm | only pitch bend sensitivity (RPN 0/0); data MSB 0-24 semitones, LSB fixed 0; default 2 | (read: L-GL p.14) |
| Mono Mode On | Bn 7E 01 | slur (legato); ignored on drum channel; not during note on; no simultaneous notes within 1.5 ms | (read: L-GL p.15) |
| Poly Mode On | Bn 7F 00 | default poly; not during note on | (read: L-GL p.15) |
| Filter Brightness | Bn 4A vv | default 64; moves Fc3 cutoff while in sustain state of the filter EG | (read: L-GL p.15) |
| Filter Resonance | Bn 47 vv | default 64 | (read: L-GL p.15) |
| Program Change | Cn pp | default 0; insert after the bank select at the head of every channel; takes effect on next Note On; forbidden during sound in mono mode; error if a program change falls between Note On and Note Off | (read: L-GL p.16) |
| Pitch Bend | En ll mm | MSB only is interpreted; invalid for stream notes | (read: L-GL p.17) |
| Tempo | FF 51 03 | range 20 to 255, out-of-range clamped; default quarter = 120; tempo changes supported | (read: L-GL p.17) |
| Playback start/end | FF 06 03 "Q00" / "Q0F" | must be inserted as a pair; absent -> head and end of song; unnecessary for terminal content (Samsung note in L and S) | (read: L-GL p.17) |
| Cue points | FF 07 05 "START" / FF 07 04 "STOP" | Start inserted after set-up bar; events after STOP ignored; not during Note On | (read: L-GL p.18) |
| Copyright | FF 02 len text | copyright text | (read: L-GL p.18) |
| AL channel | FF 7F 06 43 02 01 01 ch flag | ch 0-15, flag 1; first one in time wins; place at time 0; AL channel mono | (read: L-GL p.19) |
| Channel Status | FF 7F 14 43 02 00 04 cs*16 | per channel 0 none, 1 LED, 2 VS (vibration), 3 both | (read: L-GL p.19) |
| HV channel (N) | FF 7F 06 43 02 01 02 ch flag | channel becomes HV only; usable notes 0-63; wins over AL on the same channel | (read: N-GL p.22) |
| Title (N) | FF 01 "XFln:JP:" title ":::::" | Shift-JIS | (read: N-GL p.21) |
| Master Volume | F0 7F 7F 04 01 ll mm F7 | default 100; gain 40*log(mm/127); LSB ignored; missing master volume = 40*log(76/127) = -9 dB (L text drops the minus sign) | (read: L-GL p.20), (read: N-GL p.23) |
| User Event (L, N) | F0 43 79 06 7F 10 data F7 | interrupt number 0-15 for Java games; 16 or more ignored | (read: L-GL p.21) |
| Stream PCM Wave Panpot | F0 43 79 06 7F 0B id cl data F7 | id 1-32; cl 0 set, 1 clear all, 2 pan off (0 dB); data 0-127; overrides channel pan from then on; cannot change between note on and note off | (read: L-GL p.21-22) |
| Stream PCM voice count | F0 43 79 06 7F 07 data F7 | 0-2; 0 frees LSI RAM when no stream; stereo needs 1 | (read: L-GL p.21) |
Channel mapping: MIDI channels 1-16 become four MLD tracks (1-4, 5-8, 9-12, 13-16); empty leading tracks are still written, so start at channel 1 to save size (read: L-GL p.6). Time base fixed 48: MLD tick = SMF tick * 48 / SMF time base (read: L-GL p.7). Channel 10 is drum unless bank select says otherwise (read: L-GL p.7). SMF Format 1 is merged to Format 0 internally.

### 2.4 Stream PCM (PCM/ADPCM wave) assignment and triggering
1. Wave ID to note map: Bank MSB 125 channel; note 0-12 = Wave ID 1-13; notes 13-91 drum; notes 92-110 = Wave ID 14-32. Any program change; map is fixed (read: L-GL p.11), (read: L-UM p.36).
2. Register waves in the Stream PCM Assign Map (max 32). Source AIFF/WAVE 16-bit mono 4-24 kHz (L, S) or 16-bit stereo 4-12 kHz, both encoded to 4-bit ADPCM (read: L-UM p.37). N: both 4 to 16 kHz (read: N-UM p.38). Errors reveal also an 8-bit PCM path (8-bit needs >= 4 kHz; stereo 8-bit must be exactly 4 kHz; mono ADPCM must be under 16 kHz) (read: L-UM p.73). Stereo takes two consecutive wave IDs; ID 32 cannot take a stereo wave ("Can not assign stereo sound file. Over Wave ID (ID 1-31)").
3. Triggering: either write notes with the stream note numbers in the SMF (note on = start, note off or gate = end; velocity = volume of that wave; channel CC7, CC11, pan, CC1, hold, pitch bend do not act on them), or drop the wave onto the Stream PCM Edit View lane (up to two lanes) and drag/resize it. A gate under 1 tick is ignored.
4. Voice count: Reserve button 0 / 1 / 2 voices, RAM cost 0 / 1024 / 2048 bytes; SysEx 07 limits count; two simultaneous streams max, stereo = both (read: L-UM p.17), (read: L-GL p.21).
5. Pan: channel pan shares one value for all streams; per-wave pan via Stream PCM Wave Panpot dialog or SysEx 0B; mono default 64, stereo default PanOff.
6. VS / LED on the STM row open Channel Status for stream channels.
7. Save: Export to Stream PCM File writes all waves to .sm5 for reuse.

### 2.5 HV (N900 mode) script assignment (read: N-SM-HV p.1-7; N-UM p.31)
1. SMF: make one MIDI channel for HV with at least one note (note 0 recommended; note number = HV-Script ID 0-63; no bank or program needed; velocity ignored; note off ignored because HV has no key-off, the note only sets the start position). Format 0 or 1.
2. Tool: tick HV on the HV bar or Preference (works only in MA-5 mode); Score window shows an HV column.
3. Import SMF; tick HV on that channel (notes grey out; if only HV channels exist, playback is not possible yet); open Piano Roll: HV Sequence shows.
4. HV-Script Assign Map: right-click blank cell > New; HV-Script Edit dialog; script must start with header "HV#J" (type it or Add Header + Optimize; a script with no header is not recognised); or open an existing .hvs (made with HV-TOOL or HV-Script Decorator); OK registers.
5. Drag the script to the HV Sequence lane (appears as a note bar) and move it to sync; IDs that match an existing HV sequence note are assigned automatically on Import from Multi HV-Script File (.hs5).
6. Voices: HV Voice List (10x128) copy to HV Extend Voice Map (16 slots, program 0-15); script selects voice by program change inside the script; edit voices in HV Voice Edit, audition with the script id (program numbers must match) (read: N-UM p.74).
7. Channel behaviour: HV channel is mono; later script cuts earlier; usable CC: channel volume, pan, expression, pitch bend sensitivity (RPN) and pitch bend; others ignored (read: N-GL p.28-29). VS and LED can sync to script playback (read: N-GL p.28).
8. Limits: note interval on HV channel at least 100 ms; one segment max 100 bytes (read: N-UM p.84, p.89), (read: N-HVT p.23).
HV-Script text format and symbols are in the HV-Script specification, not read here. HVTOOL_S offers symbol buttons (height accent ' ^ _ $, strength accent < >, clear / = &, rhythm @ ! ; : +, clause punctuation , . * ?, control strings V (volume), Pitch C1-B3, Speed S0-S99, W1-W5, L0/L1, Voice K/X 0-15) (read: N-HVT p.9-12).

### 2.6 Voice assignment through libraries and drum assignment
- Voice libraries are .vm5 (or .vm3) voice-list files; all-voice type goes in File > Open Voice File; bank-unit type goes in right-click Bank MSB > Import from Bank Voice and can be put in any bank (read: VLP-e p.3).
- VLA-MA5: import all data into Normal Bank 124; *_4op files only in FM16 mode (read: VLA-e p.29).
- Voice type per slot is shown in Voice List Type column (F4, F2, P). FM16 mode lets default melody voices be 4-op, FM32 mode makes the defaults 2-op (read: L-GL p.27).
- Drum assignment: per note in the Drum tab (bank 125). VLP-MA5 drum kits (Standard 2, Power, Electric, Analog, Jazz, Brush, Orchestra) replace notes 24-84 of Default Drum1 by PCM voices; the files exist as 4-op and 2-op sets (read: VLP-e p.4, p.6).
- Voices with "@" in the drum map react to KeyOff (note 26, 28, 29, 71, 72 in the printed default maps); exclusive groups: 42/44/46, 71/72, 73/74, 78/79, 80/81 (read: L-GL p.28-29).
- Voice change flow of the simple manual set (voice change page) is in the SMAF folder, not read here.

### 2.7 LED and vibration
Per channel check boxes VS and LED in Score window, or SysEx/meta "Channel Status" in the SMF; applies to the channel's notes, and for Stream PCM through the STM row; on an HV channel they follow script playback. Recommendation: use a channel that is silent part of the time, e.g. a hi-hat only channel; short gates and short note gaps may not show on a vibration motor; notes outside the sounding range do not drive the outputs and a warning appears ("out-of-range note exists in the designated channel for synchronization"); check on a real handset (read: L-GL p.24). Blink rates in LED/MTR bar are tool-only (read: N-UM p.56). MFi/Multi mode forbids LED and motor sync (read: N-MFi p.6).

### 2.8 Save options and format choices
No compression or format dialog exists in the pages read. Choices that exist: file type on Save (MLD/MFi), Save As, Save Voice File vm3 or vm5 (file type selector in Save dialog, N p.50), Export to Stream PCM File (.sm5), Export to SMF, Export to Voice list, Export to Bank Voice, HV file exports (.hvp, .hs5, .hv5, .hvs). Compression is implicit: PCM voices 16-bit -> 4-bit ADPCM; Stream PCM -> 4-bit ADPCM; "Output Format" in Preference is display only. Code type (N): Shift-JIS, UCS-2, UTF-8.


## 2.5 ATS-MA7 SMAF / SMF Multi edition


### 2.1 End-to-end: SMF to finished SMAF (read: UM160e p.11, p.82-85; GL-SMAF p.10-16)
| Step | Action | Rule or detail | Source |
|---|---|---|---|
| 0 | Author the SMF in a sequencer | Format 0 or 1; tracks are redistributed on import, so plan track layout (Part 2.2); Virtual MIDI port 0 to hear the emulator; use setup measure | (read: GL-SMAF p.9-10) |
| 1 | Start tool, Type Setting dialog, choose "SMAF" (or "SMF" for SMF Multi); set Format Sub Type for the target carrier | Sub Type is license dependent | (read: UM160e p.11; GL-SMAF p.11) |
| 2 | File > Import SMF (or Replace SMF to keep chosen settings) | Voices, bank and program mapped via Table 4; unused voices removed on re-import | (read: UM160e p.83) |
| 3 | Check voices in Contents Voice tab | Edit via Voice Edit dialog; copy from Library; Import/Export between Library and Contents voice list | (read: UM160e p.47) |
| 4 | Register waveforms | Voice Wave tab (voice PCM waveforms, Wave ID 0 to 127) and Audio tab (stream audio, 32 IDs). Choose 16-bit conversion in Preference first | (read: UM160e p.32, p.79) |
| 5 | Audio notes | Either paste audio onto Audio track via "Add Note Event", or put Drum/Audio bank notes in the SMF (MSB 125, PC 0..9, notes 0 to 12 and 92 to 110), import, then register the wave data in the Audio tab | (read: GL-SMAF p.12, UM160e p.83) |
| 6 | HV | Assign HV channel, add HV notes, register HV-Script and HV voice | (read: UM160e p.84) |
| 7 | Effects | Make sure send levels exist (Mixer or CC91/93), copy effect to Effect tab, add mid-song changes on Effect track | (read: UM160e p.84) |
| 8 | 3D | Paste 3D pattern on 3D track, set paths in Patch dialog; reserve resources at head | (read: UM160e p.85; GL-SMAF p.47) |
| 9 | Track Status | KS (only for HV channels), VS, LED-R/G/B; Solo and Mute are not reflected in exported SMAF | (read: UM160e p.85) |
| 10 | Karaoke | Guide channel, scoring sections, option data | (read: UM160e p.54) |
| 11 | Information | Fill Information tab or embed via SMF Text/Copyright; set Contents Information Bar flags Edit/Save/Trans. | (read: UM160e p.21, p.85) |
| 12 | Verify | Watch RAM size bar (<= 16,382 B), event density bar (AD <= 500, MD <= 1000 B/s), STM stream rate, Total Length 20 ms to 2000 s, file size <= 2 MB; audition with Transport and Mixer; Reset emulator if needed | (read: UM160e p.22-23; GL-SMAF p.52-53) |
| 13 | File > Export to SMAF (*.mmf) | Save blocked while density/RAM/length error exists; Save *.m7p to keep project | (read: UM160e p.22-23) |

SMF Multi variant: choose "SMF" in step 1; import Format 0 SMF laid out per the SMF GL setup measure (tick 0: tempo 240, 1/4 beat, GM1 System ON), assign voices, mixer and effects, then Export to SMF; HV/3D/audio/Karaoke are not in the SMF event table (read: GL-SMF p.9, p.15).

### 2.2 SMF import details
#### Track distribution (read: GL-SMAF p.43-44; UM160e p.9)
Internal model is Format 1 with 33 tracks: Track 1 Master (all system messages), Tracks 2 to 17 Normal 1 to 16 (channel bits set to 0..F), Tracks 18 to 33 Audio 1 to 16.
| Input | Handling |
|---|---|
| Format 0 | System messages of channels collected into master; channel messages of channels 1 to 16 go to tracks 2 to 17 one by one; audio-related messages of each channel copied onto tracks 18 to 33 (note events are moved). Notes 0..12 and 92..110 on a Drum/Audio track (Bank MSB 125, PC 0..9) become Audio notes; effective Control Changes are also copied to Audio track. CC of the original track is shared by Drum and Audio (read: UM160e p.83) |
| Format 1 | System messages from tracks 1 to 33 go to the master track; channel messages of track 1 are discarded; tracks 2 to 33 stored as is; tracks 34 and later are discarded; CC in tracks 18 to 33 act only for the matching Audio track. Tracks without events are left-justified out by SOL/SOL2/XGWorks ST, so give every track an event (use format1_template.mid) |
| Channel/track exception | When SMF Format 1 is loaded, channel messages in the 11th and 27th track are interpreted as channel 9 (0 origin) (read: GL-SMAF p.25 *4) |

#### MIDI events honoured (SMAF GL Table 2, p.21; everything else is ignored)
| Group | Events |
|---|---|
| Notes | NoteOff 8n, NoteOn 9n (velocity 0 = NoteOff, vv=1 mute, level 40 log(vv/127) dB); note release velocity ignored |
| Control Change | 00/20 Bank Select, 01 Modulation, 06/26 Data Entry, 07 Channel Volume, 0A Panpot, 0B Expression, 40 Hold1, 47 Filter Resonance, 4A Brightness, 4F 3D Path (SMAF only), 5A Dry send, 5B Reverb send, 5D Chorus send, 65/64 RPN, 78 All Sound Off, 79 Reset All Controllers, 7B All Note Off, 7E Mono Mode On |
| Others | Program Change, Pitch Bend |
| Meta | Text FF01, Copyright FF02, Start/Stop cue FF07 "START"/"STOP", Track End FF2F, Tempo FF51, Time signature FF58, Native meta FF7F 43 02 02 ... (Channel Status 03H, HV Channel 1AH, 3D Initial Path 22H, Karaoke Guide Channel 2CH, Karaoke Scoring Section 2DH) |
| Sysex | Universal: Master Volume, Master Fine Tune, Master Coarse Tune. Native 43 79: Audio Panpot 0BH, User Event 10H, 3D Movement 29H, SFX Setting Change 2AH |
| SMF GL differences | Adds GM1 System ON/OFF and GM2 System ON; no 4FH CC, no Text/Copyright/Start/Stop meta, only Channel Status native meta, only User Event native exclusive |

### 2.3 Voice assignment (voice editor, libraries, drum assignment)
| Topic | Rule | Source |
|---|---|---|
| Normal voice | Bank MSB 124 (or 122, 121 mapped), LSB 0 to 9 are user/RAM banks, Program 0 to 127; Table 4 maps ROM-designated voices to LSB 10 / PC 10 in the MA-7 map and then, in ATS-MA7-SMAF, ROM voices are replaced by RAM voices (inference from Table 4 "10 ... ROM" rows and note *5) | (read: GL-SMAF p.24-25) |
| Drum voice | Bank MSB 125 (or 123), PC 0 to 9 select drum set; note 13..91 are drum voices; note 0..12 and 92..110 on a drum channel are Audio | (read: GL-SMAF p.22, p.24) |
| Default bank | channel 10 (index 9): MSB 125 LSB 0; others MSB 124 LSB 1; unspecified bank handled at the event of the first note in the channel | (read: GL-SMAF p.24-25) |
| 14-bit forms | 124/0..9 = 15872..15881; 125/0 = 16000 | (read: GL-SMAF p.25) |
| Channel attribute | Normal or Drum switched by Bank Select; without Bank Select channel 10 is Drum, others Normal; HV channels can be set on any track | (read: UM160e p.9) |
| Program Change | must follow Bank Select; voice change takes effect at Program Change | (read: GL-SMAF p.24, p.34) |
| Library to Contents | Copy/Paste between windows; "Import from Library/Voice List" updates a contents voice from library voice list; "Export to Library" reverse; "C" flag shows contents voice differs from library | (read: UM160e p.46-47) |
| Send | "On/Off" check boxes and Send commands push voices to the emulator; unchecking sends delete | (read: UM160e p.29) |

### 2.4 Stream PCM / ADPCM waves ("Audio") and triggering
| Item | Rule | Source |
|---|---|---|
| Trigger | Audio plays by NoteOn of notes 0 to 12 / 92 to 110 on a Drum/Audio channel (Bank MSB 125, LSB 0..9), or by Audio track notes in the tool; Audio ID corresponds to note number; NoteOff of such note ends the audio | (read: GL-SMAF p.22; UM160e p.33) |
| Formats | 4-bit ADPCM, 8-bit PCM, 16-bit PCM; mono or stereo; 16-bit sources converted per Preference | (read: UM160e p.33, p.79) |
| Rate limit | 24 kByte per second max; see Part 3 table | (read: UM160e p.50) |
| Polyphony | max 2 audio sounds at once; a third waits for the stop of earlier sound | (read: GL-SMAF p.50) |
| Panpot | per-wave panpot by native sysex 43 79 08 7F 0B ID CL Data (CL 0 set, 1 clear all wave panpot back to channel panpot, 2 off = 0 dB); Channel Panpot (CC10) otherwise; sorted before a note at same time | (read: GL-SMAF p.41) |
| Not applicable to Audio | Modulation, Channel Volume, Expression, Hold1, Resonance, Brightness, RPN, pitch bend, tuning ("Not applicable on Audio"); Dry/Reverb/Chorus send do apply | (read: GL-SMAF p.26-34, p.51) |
| NoteOff delay | audio stop may lag; match wave length to gate time or place NoteOff at a low-level point; test on real phones | (read: GL-SMAF p.50) |
| All Sound Off / All Note Off | keep >= 20 ms after the last audio NoteOn | (read: GL-SMAF p.31-32) |
| Binaural | flag on audio for pre-encoded 3D audio | (read: UM160e p.33) |

### 2.5 LED and vibration (read: UM160e p.53, p.85; GL-SMAF p.37, p.51)
Per track in Tr.Status: VS, LED-R, LED-G, LED-B (three color LED), also set by Channel Status meta event (value = VS 20H + LED-B 10H + LED-G 08H + LED-R 04H, 32 entries for 16 normal + 16 audio tracks, size 36). Use on channels with sparse notes, or a track holding only one instrument such as hi-hat; short gate times or short note gaps make vibration invisible; verify on real device. Blink and vibration rates for emulator preview: Device Control Bar (not stored in SMAF).

### 2.6 HV script assignment (read: UM160e p.84; GL-SMAF p.13, p.49; HV-GL100e p.4-5, p.14)
1. Mark HV channel (Tr.Status HV or meta 43 02 02 1A Ch 01, one track per content). 2. Add HV notes (0..63) or paste via Add Note Event. 3. Register script in Contents HV-Script tab (from library by copy or New). 4. Register extended voices in HV Voice tab if the script switches voice beyond default K0..K15. Header "HV#G" (Global, ASCII) must be converted to Japanese HV ("HV#J") by the tool for playing and saving; G is only valid on the tool during playback (HV-GL100e p.4, p.5). Cancelling an HV track leaves no voice, so delete all notes on it first (GL-SMAF p.49).

### 2.7 Contents information and protection
Contents Information Bar flags Copy Status and Edit Status each with Edit/Save/Trans. (Editable, Savable, Transferable) (read: UM160e p.21). HV-Script dialog can also stamp save/edit/transfer restriction info into scripts (read: UM160e p.77). Code Type decides encoding of the Optional Data Chunk text; Language Type applies if Unicode is chosen (read: UM160e p.27). Save options such as compression, bit rate or format choices are not described in these documents except the 16-bit PCM conversion in Preference.

### 2.8 Changes from 160 to 162 (read: UM162j p.2, p.7; UM160j)
Japanese UM 1.6.2 (2008/03/25) only changes the recommended operating environment: Windows 2000 removed, Windows Vista added, CPU/memory figures revised. A line-by-line comparison of UM162j against UM160j found no other text change except figure/label markers. The installation manual 1.2.0 (2008/03/25) removes Windows 2000 text and aligns installer steps with the current installer ([Change...], [Install], [Finish]) (read: IM_120 in D162-j p.2, p.4-6). The package list is the same, still Ver 1.6.2 (read: D162-j MA7ATS p.1). No English 162 files exist in this folder.


## 2.6 ATS-MA7 MFi edition and MCP-MA7


Workflow as the MFi manuals describe it, from an SMF to a finished MFi (*.mld). Steps are my ordering of facts stated in UM130 ch.8 and GL130 ch.5 to 7.

### 2.1 Prepare the SMF in an external sequencer

| step | what the documents say | source |
|---|---|---|
| Recommended sequencers | Yamaha SOL, SOL2, XGWorks ST (the guideline spells "Yahama") | (read: GL130 p.7) |
| Connect sequencer to emulator | install the Virtual MIDI Device; UM130 says port 0 can be used, GL130 says port 0 or 1 (disagreement) | (read: UM130 p.10; GL130 p.9) |
| Format | SMF format 0 or 1. The tool holds data internally as a 33-track format 1 | (read: UM130 p.10; GL130 p.10) |
| Channels | 16 MIDI channels plus 16 audio tracks | (read: UM130 p.10; GL130 p.10) |
| Setup measures | everything before the START meta event (or, per UM130, before the first note if no start position) is setup; all setup messages must come before it; playback applies setup then starts from START. GL130 says if no start position exists one is inserted at song start | (read: UM130 p.10; GL130 p.10, p.24) |
| Tempo | see disagreement table below; no tempo change after import in the tool; default 120 if none; tempo changes inside the song supported | (read: UM130 p.10; GL130 p.10) |
| Channel attribute | normal channel or drum channel set by bank select; default: channel 10 drum, others normal; with Preference HV Type set, any channel can be an HV channel | (read: UM130 p.10; GL130 p.10) |
| Notes required | "always put note events"; MIDI events not listed in GL130 Table 2 are ignored | (read: GL130 p.11) |
| Empty tracks | SOL/SOL2/XGWorks ST drop tracks without events and pack the rest; give every track at least one event as in format1_template.mid | (read: GL130 p.31) |
| Template | all_meta_exclusive.mid shows how to enter every meta and exclusive message | (read: UM130 p.83) |
| Entering messages in a sequencer | master track: Insert > Meta Event > type "Specific sequencer-Meta Event" then bytes (e.g. 43H 02H 02H 1AH 00H 01H); other tracks: list window; size bytes added automatically in the recommended sequencer | (read: UM130 p.83-84) |

#### Disagreements between documents

| topic | UM130 | GL130 | source |
|---|---|---|---|
| Tempo valid range | 5BH 8DH 80H (quarter = 10) to 00H EAH 60H (quarter = 1000); mapping unclear: those hex values as microsecond/quarter checked: 5B8D80H = 6,000,000 us per quarter = 10 BPM, 00EA60H = 60,000 us = 1000 BPM; GL: 2DC6C0H = 3,000,000 us = 20 BPM, 03971EH = 235,294 us = 255 BPM (my arithmetic) | 2DH C6H C0H (quarter = 20) to 03H 97H 1EH (quarter = 255) | (read: UM130 p.10; GL130 p.10) |
| Virtual MIDI port | port 0 | port 0 or 1 | (read: UM130 p.10; GL130 p.9) |
| Start position absent | first note event bounds the setup | tool inserts START at song start | (read: UM130 p.10; GL130 p.10) |
| RAM figure | 16,382 Byte | 16,382 byte | consistent (read: UM130 p.22; GL130 p.37) |
| Version numbers | UM130 cover 1.3.0 but revision table row 1.6.0 | GL 1.3.0 | (read: UM130 p.1, p.7) |
| Tempo control range (MCP) | MFi/SMAF MCP 25 to 400 % | standalone MCP 1.6.2 70 to 130 % | (read: MCPm160 p.13; MCPe162 p.13) |
| Normal voice LSB | list shows LSB 0 to 9, voice map prints a second map at LSB 10 | Table 4 also refers to LSB 10 and 0 to 9 | (read: UM130 p.29, p.89; GL130 p.14) |

### 2.2 Import into the tool

| step | detail | source |
|---|---|---|
| Open tool | start menu or desktop icon ATS-MA7-MFi, main window shows | (read: UM130 p.11) |
| Import SMF | File > Import SMF... (or toolbar). Replace SMF re-imports while keeping or replacing selected categories of settings | (read: UM130 p.15, p.19) |
| Track allocation, format 0 | system messages (meta, exclusive) of all channels go to track 1 (Master); channel messages to tracks 2..17 (Normal 1..16), one channel each; audio-related messages are copied (note messages moved) to tracks 18..33 (Audio 1..16) | (read: GL130 p.30-31) |
| Track allocation, format 1 | system messages of tracks 1..33 gathered to Master; channel messages of track 1 discarded; tracks 2..33 kept as is; tracks 34 and up discarded; channel number in status byte rewritten per track (Normal tracks 0H..FH, Audio tracks 0H..FH); tracks 11 and 27 get channel 9 (drum) | (read: GL130 p.14, p.30-31) |
| Audio notes in format 0 | on a drum and audio track (bank MSB 125, program 0 to 9) notes 0 to 12 and 92 to 110 become audio note events on the audio track; applicable control changes also copied; control changes of the original track are shared between drum and audio | (read: UM130 p.80) |
| Audio in format 1 | tracks 18 to 33 map to audio tracks 1 to 16; their control changes are dedicated to that audio track | (read: UM130 p.80) |
| Voice registration | on import, bank select and program change are checked; voices found in the Library are copied into the Contents Voice tab automatically; unsuitable bank/program are supplemented or changed by the replacement table (GL130 Table 4); voices no longer used after re-import are deleted automatically | (read: UM130 p.80; GL130 p.14) |
| Voice check flags | voices used in SMF get On/Off check automatically; checked voices are sent to the emulator | (read: UM130 p.29) |
| XF information | text meta "XFln:JP:Song Title:Composed by:Words by:Arranged by:Artist's Name:" in master track and Copyright Notice meta are imported into Information; mapping SMF Song Name = Song Title, Composer = Composed by, Lyricist = Words by, Arranger = Arranged by, Performer = Artist's Name, Copyright notice = Copyright(c) | (read: UM130 p.82, p.85) |
| Project reload | project file may be read as ALL, Contents only or Library only | (read: UM130 p.15, p.80) |

### 2.3 Which MIDI events are honoured (SMF filter)

Events outside Table 2 are ignored (read: GL130 p.11). Values outside stated ranges: do not set (read: GL130 p.13); the converter issues warnings and ignores or clamps (see Part 3 message table).

| event | bytes | honoured behaviour | source |
|---|---|---|---|
| Note off | 8nH kk vv | key off; drum bank notes 0..12 and 92..110 mean audio stop; ignored on HV channel; velocity ignored | (read: GL130 p.12) |
| Note on | 9nH kk vv | key on; vv=0 is note off; Vol[dB] = 40*log(vv/127), vv=1 mute; drum bank notes 0..12, 92..110 start audio; on HV channel notes 0..63 start HV-Script, velocity ignored | (read: GL130 p.12) |
| Note ranges | normal 21..114 (115 and up deleted), drum voices 13..91, audio 0..12 and 92..110 | - | (read: GL130 p.12) |
| Note notes | tuning differs by program number (see UM voice list); two simultaneous notes: later one is delayed; overlapping same-key notes merge first on to last off (MFi rule) | - | (read: GL130 p.12) |
| CC0 / CC32 | Bank select MSB/LSB, 0..127; use as a pair; bank 124 normal, 125 drum | defaults ch10: MSB125 LSB0, others MSB124 LSB1 (as printed) | (read: GL130 p.13) |
| CC1 | modulation depth, default 0; scales vibrato depth: 1..31 x1, 32..63 x2, 64..95 x4, 96..127 x8; not for audio/HV | - | (read: GL130 p.15) |
| CC6 / CC38 | data entry for RPN | - | (read: GL130 p.16) |
| CC7 | channel volume, default 100, Gain = 40*log(vv/127), 0 = mute; use at song start for mixing balance; audio responds (new in MA-7) | - | (read: GL130 p.16, p.8) |
| CC10 | pan, default 64; Lch = 20*log(cos(pi/2*vv/127)), Rch = 20*log(sin(...)) | - | (read: GL130 p.16) |
| CC11 | expression, default 127, 40*log(vv/127); for expressive volume changes inside the song | - | (read: GL130 p.17) |
| CC64 | hold1 (damper), 0..63 off, 64..127 on, default off; only for voices with SUS; not audio/HV | - | (read: GL130 p.17) |
| CC71 | filter resonance, default 64, relative; effective range -3 dB to 20.25 dB, clamped; not audio/HV | - | (read: GL130 p.17) |
| CC74 | filter brightness (cutoff), default 64, relative; effective 8 to 8184, clamped; not audio/HV | - | (read: GL130 p.18) |
| CC79 | 3D route change per channel: 0 LR, 2 3D#0, 3 3D#1, 4 3D#2, 5 3D#3 (others become 0); a sounding note is muted when this arrives; default 0; also settable in tool | - | (read: GL130 p.18) |
| CC90 / CC91 / CC93 | dry / reverb (SFX1) / chorus (SFX2) send, percent = vv/127*100; defaults 127, 40, 0; do not set while audio is sounding | - | (read: GL130 p.18-19) |
| CC100 / CC101 | RPN LSB / MSB; table: 0/0 pitch bend sensitivity, 0/1 fine tune, 0/2 coarse tune; default 127/127 | - | (read: GL130 p.19) |
| RPN 0,0 | pitch bend sensitivity, MSB 0..24 semitones (cent unit 100), LSB 0 fixed, default 2 | not for audio | (read: GL130 p.20) |
| RPN 0,1 | fine tune, 100/8192 cent steps, 00/00 = -8192, 40/00 = 0, 7F/7F = +8191; cent = 100*(((mm*128+ll)-8192)/8192) | not audio | (read: GL130 p.20) |
| RPN 0,2 | coarse tune, 100 cent steps, 00H -64, 40H 0, 7FH +63; LSB ignored | not audio | (read: GL130 p.21) |
| Tuning limit | fine, coarse, master fine, master coarse are merged with pitch bend; combined value must stay within +/-2400 cent else tuning is ignored and only pitch bend converts | - | (read: GL130 p.20-22) |
| CC126 | mono mode on: 7EH 01H; valid only before the first note of that channel; ignored for drum; slur (legato) while mono; warning if notes too close | - | (read: GL130 p.22) |
| Program change | CnH pp 0..127; put it after the bank select; normal channel selects voice, drum channel selects drum set | - | (read: GL130 p.22) |
| Pitch bend | EnH ll mm, default sensitivity 200 cent, centre mm/ll 64/0, cent-linear curve; not audio | - | (read: GL130 p.22) |
| Meta: loop start/end | text meta FF 06 ... "xLSTy" start, "xLSPy" end; x = loop count 00..15 (00 infinite), y = loop ID 00..03 (four loops); settings at loop end persist when jumping back except tempo, so repeat per-loop settings right after loop start | - | (read: GL130 p.23) |
| Meta: play start/end | text meta "Q00" start, "Q0F" end for partial play mode; pair required; default start 0, end song end | - | (read: GL130 p.23) |
| Meta: start/stop position | marker FF 07 "START" and "STOP"; one pair per song; START defines setup measures and overrides setup measures; settable in tool | - | (read: GL130 p.24) |
| Meta: end of track | FF 2F 00; data after it ignored; first one valid | - | (read: GL130 p.24) |
| Meta: tempo | FF 51 03 hh mm ll; default 500,000 us | - | (read: GL130 p.24) |
| Meta: time signature | FF 58 04; affects only setup measure grid, not sound | - | (read: GL130 p.24) |
| Native meta 43 02 02 03 | channel status: 32 bytes Ch0..Ch31 (Ch0..15 normal, 16..31 audio), size 36 fixed; bits Vib 32, LED-B 16, LED-G 8, LED-R 4; place in setup measure, once, at song start; default 0; also settable in tool | - | (read: GL130 p.25) |
| Native meta 43 02 02 1A | HV channel setting: Ch 0..15, vv 1 = HV channel, 0 = none; size 6; setup measure, once | - | (read: GL130 p.26) |
| Native meta 43 02 02 22 | 3D initial route: 32 bytes route per channel (0 LR, 2..5 3D#0..3), reserves virtual sources; size 36; setup measure, once | - | (read: GL130 p.26) |
| Universal exclusive | master volume 7F 7F 04 01 ll hh (hh used, Gain = 40*log10(hh/127), default 100); master fine tune 7F 7F 04 03 ll mm (default 64/0); master coarse tune 7F 7F 04 04 00 vv (default 64) | master tunes not for audio | (read: GL130 p.27) |
| Native exclusive 43 79 06 7F 10 vv | user event 0..15, one per time instant, others ignored | - | (read: GL130 p.28) |
| Native exclusive 43 79 08 7F 29 | 3D move: ID 0..3; distance mm = D0<<21 + D1<<14 + D2<<7 + D3 (1000 = listener distance); Azm 4..124 -> deg = (Azm-64)*3; Elv 34..94 -> deg = (Elv-64)*3; move time T0..T3 always 0 (tool derives from event spacing); linear motion updated every 20 ms; keep 20 ms or more between moves for the same source and from start/stop points | - | (read: GL130 p.28) |
| Native exclusive 43 79 08 7F 2A | SFX change: ID 0..31 selects SFX1 Param0..31, 64..95 selects SFX2 Param0..31; out of range deleted; default SFX1 0, SFX2 64; 20 ms spacing rule | - | (read: GL130 p.29) |

### 2.4 Voice assignment (voice editor, libraries, drum assignment)

| step | detail | source |
|---|---|---|
| Banks | Normal voices MSB 124, LSB 0 to 9 (LSB 0 default/ROM voices, 1..9 user, per Table 5 layout "default voice / user voice"); Drum voices MSB 125, program 0 to 9 (0 default, user beyond) | (read: UM130 p.29-30; GL130 p.15) |
| 14-bit equivalents | for sequencers that sum MSB/LSB: 124/0 = 15872 .. 124/9 = 15881, 125/0 = 16000 | (read: GL130 p.15) |
| Voice sources | GM level 1 list of 128 normal voices and a GM drum kit (Standard Kit) come as defaults (types F4, ROM, RAM, Noise); user voices are authored as FM (2 or 4 operator) or PCM with Voice Edit | (read: UM130 p.89-90) |
| Library to Contents | copy from Library Voice tab to Contents Voice tab (Copy/Paste, or Paste from Library/Voice List); contents voices can be exported back (Export to Library/Voice List) | (read: UM130 p.47, p.80) |
| Edit | double click voice name; not possible for LSB 0 normal voices and program 0 drum voices | (read: UM130 p.80) |
| Drum voices | each drum note number holds its own voice (Note# 0..127 in list; Voice Edit has Drum Key to set actual key) | (read: UM130 p.30, p.55, p.63) |
| PCM wave | register WAVE files in Voice Wave list (Wave ID 0..127, ROM waves RM0..28), then reference from PCM voice Wave Assign; multi-bank up to 5 key blocks via border notes; max 8 multi-bank voices per content | (read: UM130 p.32, p.59; GL130 p.7) |
| Bank import/export | Import/Export Bank Voice File (*.vm7) | (read: UM130 p.30) |
| Send | Send Bank / Selected Voice Message sends to the emulator for listening | (read: UM130 p.30) |

### 2.5 Audio (stream PCM / ADPCM) assignment and triggering

| step | detail | source |
|---|---|---|
| Channel | the audio must be sounded on a drum-and-audio bank channel: Bank MSB 125 and program 0..9 | (read: UM130 p.80) |
| Note | enter an audio note (0..12 or 92..110); note number equals Audio ID | (read: UM130 p.33, p.80) |
| Wave | register the sound file in Contents Audio tab (4-bit ADPCM, Fs 4000 to 16000 Hz, mono or stereo, up to 32 waves) | (read: UM130 p.33, p.50) |
| Place in tool | Audio track: right-click Add Note Event inserts an audio note for a registered wave; drag to move; length editable | (read: UM130 p.11, p.43) |
| Stop | note off in the same range is the stop; unpaired play/stop is an error "Invalid AudioPlay-Stop pair." | (read: GL130 p.12, p.39) |
| Pan of audio | native exclusive "audio pan" (example bytes 43 79 08 7F 0B 00 00 7F: Wave ID 0, pan 127; field layout inferred from the example) affects audio only; in format 0 it is moved to audio track | (read: UM130 p.80, p.88) |
| Limits | at most 2 audio sounding; a third stops the earliest | (read: GL130 p.36) |
| Audio and 3D | pre-encoded audio on 3D/LR routes gives wrong effect; assign non-pre-encoded audio to 3D/LR, pre-encoded to the binaural route; binaural only available for audio channels | (read: GL130 p.7) |
| Per-audio flags | Binaural ON passes through effects (e.g. preprocessed 3D data), Tempo and Pitch columns define behaviour on API tempo/pitch change commands | (read: UM130 p.33) |

### 2.6 Effects, 3D, LED/vibration, HV

| area | steps | source |
|---|---|---|
| Effects | 1) put send levels in SMF (CC91 default 40 works without action, CC93 default 0 so chorus is inaudible until set); 2) copy effect parameters from Library Effect tab to Contents Effect tab; 3) if the level must change in the song use CC; for start-of-song level use Mixer D/R/C; 4) change effect mid-song by right-click on master track Effect lane > Add Effect Setting Change; 5) mid-song change can cause noise: set send level to 0, wait 50 ms, change, then stay silent 50 ms | (read: UM130 p.81; GL130 p.33) |
| 3D | 1) enable 3D by master-track 3D initial route (native meta 22) so resources are reserved at song start; otherwise later routes output as LR; 2) paste a 3D pattern from the Library (Paste from Library/3D Pattern) or Add 3D Event; 3) assign channels to ID0..3 with Patch; 4) switch routes during the song via Add 3D Setting Change on a normal or audio track (a sounding note is cut, so silence it first) | (read: UM130 p.82; GL130 p.33-34) |
| LED / vibration | Tr. Status KS/VS/LED check per track, or the channel status native meta in the SMF; use channels that rest between notes (e.g. hi-hat-only track); short gate times may not show vibration; check on a real terminal | (read: UM130 p.82; GL130 p.36) |
| HV | 1) mark a channel HV in SMF (native meta 1A) or in Tr. Status; 2) in Contents HV-Script tab register scripts (copy from Library or New); 3) register needed HV extended voices in HV Voice tab; 4) place HV notes: either enter notes 0..63 in the SMF (note N triggers script ID N) or use Add Note Event on the HV track; missing script means silence; missing extended voice means K0 voice; 5) delete the HV track notes before removing HV status (otherwise voices are not assigned); 6) HV note-on spacing at least 100 ms (warning below) | (read: UM130 p.43, p.81; GL130 p.12, p.35) |
| Contents info | fill the Information tab: Protection Availability, Code Type, Title, Date Created, Copyright, Author info, Provider info; or provide XF text and copyright meta in SMF | (read: UM130 p.27, p.82) |

### 2.7 Verify and export

| step | detail | source |
|---|---|---|
| Listen | Play in tool (emulator); GL130 stresses always check sound; 3D is simulated by pan and volume in ATS so test on a handset; Wide and DRC parameters are not available in ATS | (read: GL130 p.30, p.35, p.38) |
| Report bars | RS must be <= 16,382 B (else error, no play, no save); AD <= 500 and MD <= 1000 Byte/s (else red, no save); STM readout; TL/SZ | (read: UM130 p.22-24; GL130 p.37) |
| Total length | converted total length of 20 ms or less is an error | (read: GL130 p.37) |
| Export | File > Export MFi... (or toolbar Export to MFi...) writes *.mld; no compression, size-limit, or version dialog is described; warnings listed in Part 3 may appear; Solo/Mute are not reflected in exported MFi; TC/KC not reflected | (read: UM130 p.15, p.19, p.20, p.82) |
| Save project | Save *.m7p (all settings plus library), keep for later re-import of an edited SMF with Replace SMF | (read: UM130 p.15) |
| Play on MCP-MA7 | add the .mld to MCP-MA7 list and press Play; NEC handset files only play correctly | (read: MCPm160 p.2, p.5) |


## 2.7 SMAF Phrase Authoring Tool L1 and L2


### 2.1 L1: SMF to finished SMAF/Phrase (ATS-PL1)
| Step | Action | Source |
|---|---|---|
| 1 | Make an SMF in any sequencer: Format 0, extension .mid/.MID, resolution about 1/24 to 1/16 of a beat is the guide for short conversion time; watch the amount of pitch bend/controller data | (read: fsg-L1 p.3) |
| 2 | Insert required events per channel at 1:1:0: Channel Reserve CC55, Bank Select MSB/LSB, Program Change; add notes; optional Volume, Modulation, Pan, Pitch Bend, RPN/Data Entry, Tempo, Text, START/STOP cue points | (read: gl-L1 p.4 to 10) |
| 3 | Start ATS-PL1, File > SMF Open or drag and drop; first conversion happens on first play | (read: fsg-L1 p.1, p.2; um-L1 p.11) |
| 4 | On conversion errors, SMF Filter dialog (if enabled) lets you choose which channels survive; filter forces all voices to FM presets | (read: um-L1 p.5, p.28, p.29) |
| 5 | Audition with Player; Repeat check box | (read: fsg-L1 p.2) |
| 6 | Edit voices: double-click a Voice Assign Map row, change FM parameters, Regist into Voice Library as user voices (normal LSB 2 to 9, drum PC 3 to 10) | (read: um-L1 p.20 to 27) |
| 7 | Fill SMAF Information (title etc., code type, copy status) | (read: um-L1 p.17 to 19) |
| 8 | Each edit re-converts; replay to check | (read: um-L1 p.52) |
| 9 | File > Phrase Save As, .spf | (read: um-L1 p.11) |

#### MIDI events honoured by L1 (gl-L1; events not listed cannot be used and "a warning will be issued" (read: gl-L1 p.4))
| Event | Rule | Source |
|---|---|---|
| Channel Reserve CC#55 (0xBn 0x37 ss) | Mandatory per used channel, at 1:1:0. Normal channel: number of MA2 channels reserved (usually max simultaneous notes of that channel; more than needed allows long release). ss=1 monophonic mode (slur possible); ss>=2 polyphonic (no slur); ss=0 channel ignored. Drum channel: number of different drum notes used (not sounded together). Total over channels must be 4 or less. Tool reports "Channel Reserve should be xx" for drums | (read: gl-L1 p.4, p.5; um-L1 p.44, p.46) |
| Bank Select MSB CC0 / LSB CC32 | Mandatory. MSB 122 (0x7A) normal with LSB 0 to 9; MSB 123 (0x7B) drum with LSB 0. Default MSB 122 LSB 0 on ch 1 to 9, 11 to 16; ch 10 defaults MSB 123 LSB 0 | (read: gl-L1 p.5) |
| Program Change | Mandatory after Bank Select at start. Normal: 0 to 127 (the guide lists "pp 0 to 127" for normal and "0 to 9" for drum). Mid-song PC not accepted while channel is sounding. Normal channels: 2op to 4op or 4op to 2op change prohibited; same operator count OK. Drum channel: no PC or Bank Select after start | (read: gl-L1 p.5; um-L1 p.44) |
| Channel Volume CC7 | 0 to 127; effective in steps of 4 (0 to 3 = silence, 4 to 7 = -47.95 dB ... 124 to 127 = 0 dB; default 96 to 99 = -4.34 dB) | (read: gl-L1 p.6) |
| Modulation CC1 | 0 off; 1 to 31 as voice; 32 to 63 DVB+1; 64 to 95 DVB+2; 96 to 127 DVB+3 (max DVB 3). Only works on voices with VIB on | (read: gl-L1 p.6) |
| Pan CC10 | 0 to 127, center 64, usable during notes; dB table given | (read: gl-L1 p.7) |
| Note Off 0x8n | Mandatory. Normal notes 13 to 108, drum notes 16 to 91, UserEvent notes 0 to 15; velocity ignored | (read: gl-L1 p.8) |
| Note On 0x9n | Mandatory. Velocity 1 to 127 converted to Expression messages in front of the note (table in dB); velocity 0 = Note Off. Varying velocity per note increases file size. A small velocity on the very first note can cause a click; abrupt velocity changes change attack tone | (read: gl-L1 p.8, p.9) |
| Data Entry MSB CC6 | 0 to 24, only RPN 0:0 pitch bend sensitivity, default 2. LSB CC38 ignored | (read: gl-L1 p.9) |
| RPN MSB CC101 / LSB CC100 | Only (0:0) supported; must be set before Data Entry | (read: gl-L1 p.9) |
| Pitch Bend 0xEn | Range per Data Entry. Large data growth, especially if Channel Reserve >= 2 (pitch bend inserted for all reserved channels); not allowed on drum channels. No Note On at 0 TimeBase after a bend | (read: gl-L1 p.9; um-L1 p.43) |
| Set Tempo (FF 51 03) | Honoured. Statements differ, see Part 4 | (read: gl-L1 p.4, p.9) |
| Text (FF 01) | XF information header "XFln" language specific: song name, composer, lyricist, arranger, performer, programmer; items separated by ":"; "/" separates multiple lines or names; terminals do not interpret control symbols ( [ / so they show as plain characters. Languages L1, JP, KR (EUC-KR), HZ, B5, CY (KOI8-R), VN | (read: gl-L1 p.10, p.14, p.15) |
| Cue Point START / STOP (FF 07 05 "START", FF 07 04 "STOP") | START at or before first Note On, STOP at or after last Note Off; capitals only. On repeat, play returns STOP to START, so PC/Volume/Pan before START are not re-executed; put controller state after START or repeat the initial state before STOP | (read: gl-L1 p.10) |
| UserEvent | Note On of drum bank notes 0 to 15 means UserEvent 0 to 15 (callback synchronised with playback, e.g. for apps); Note Off length about 8th/16th note; no two UserEvents at the same time; overlaps are errors | (read: gl-L1 p.11; um-L1 p.45) |

Not usable: Hold, Expression (as authored controller), Aftertouch (poly pressure and channel pressure) (read: fsg-L1 p.3; um-L1 p.44).

#### Cautions (gl-L1)
- Gate time: 1 to 16511 time bases (x 20 ms, max 330.220 s) (read: gl-L1 p.11).
- Slur only in monophonic mode: start next note-on before previous note-off, overlap at least 1 gate time unit; no slur on drum channel (read: gl-L1 p.11).
- Program Change when release of a previous note remains can give unintended sound; insert after decay (read: gl-L1 p.12).
- Avoid consecutive identical volume/pan/modulation/PC events on silent channel (data growth only) (read: gl-L1 p.12).
- 4-operator voice at Program Change 1 or GrandPiano (MSB122 LSB1 PC1) may corrupt other parts or add noise; copy to another user program, or satisfy both: insert all first Program Changes at the head before START, and make the number of channels using 2op voices even (read: gl-L1 p.12).
- Drum part trick: the tool assigns drum notes automatically and prefers channels per sounded drum voice, so 3 drum voices use 3 of the 4 parts; reduce the instrument count in the drum pattern. Non-drum parts: Program Change can swap voices in one channel when notes are not simultaneous (read: fsg-L1 p.3).
- Timing: SMF resolution to tick-per-time-base table for 480 ticks per quarter note, e.g. tempo 120 gives 20 ms = 8 ticks at tempo 50? (the table printed as tempo/tick pairs: 20/20 ... 200 columns not recoverable from the text; see Part 4) (read: gl-L1 p.15).

### 2.2 L2: SMF to finished SMAF/Phrase (MA-5 Authoring Tool)
| Step | Action | Source |
|---|---|---|
| 1 | Start ATS-PhraseL2.exe (installer setup.exe creates a desktop shortcut ATS-PhraseL2). Choose AT Mode (L1 MA-3 or L2 MA-5) and Contents Mode (FM16/FM32) on the Preference bar while no file is open | (read: um-L2 p.7, p.8, p.17, p.37) |
| 2 | File > Import from SMF (Ctrl+L) loads a .mid (Format 0 or 1); Reload from SMF (Ctrl+R) re-imports | (read: um-L2 p.12, p.17, p.60) |
| 3 | Score Window lists each channel with BM/BL/Pch/voice name; set CV (1, 2, 3, 4 or blank) to route each channel to Phrase 1 to 4 | (read: um-L2 p.22, p.23) |
| 4 | Voice Assign Map: check voices (max 128 in total), replace voices by Copy/Paste, "Paste Voice List", Import/Export from/to Voice List, double-click name for Voice Edit (FM or PCM) | (read: um-L2 p.26 to 28) |
| 5 | Load voice libraries (.vm3/.vm5) via Open Voice File; library products VLF-MA3, VLP-MA3, VLP-MA5, VLW-MA3 are bundled | (read: um-L2 p.6, p.32) |
| 6 | PCM voices: load a WAV/AIFF in PCM Voice Edit (MA-5 mode only), set loop/end point and envelope | (read: um-L2 p.44) |
| 7 | Check RAM per phrase (P1RS..P4RS), density bar, size (SZ), total length (TL) | (read: um-L2 p.16, p.18, p.19) |
| 8 | Fill Edit Information; set Copy/Edit status | (read: um-L2 p.35, p.37) |
| 9 | Play (space bar) with Repeat, tempo/key controls (tool only, not saved) | (read: um-L2 p.15, p.59) |
| 10 | File > Save / Save As (Ctrl+S) writes .spf; Export to SMF writes .mid with only the events of the SMF Authoring Guideline | (read: um-L2 p.12, p.60) |
Saving is blocked while AD, MD or MDP is blinking red (density limit exceeded) (read: um-L2 p.18).

#### MIDI events honoured by L2 (read: gl-MA3 p.7; gl-MA5 p.7; "ignores other events", "no event that must be designated" in gl-MA5; gl-MA3 says a note event must be present)
| Event | Rule | Source |
|---|---|---|
| Note On | Notes 0 to 114 (A 440 Hz = 69); MA-3: velocity ignored; MA-5: velocity 0 = Note Off, gain = 40*log(vv^2/127^2). For drum channels in MA-5: SMAF note = SMF note + 2 (and -2 back) to reconcile with GM drum map. An SMF without note events cannot convert. Two notes at same time: later one sounds 115 microseconds later. Same note overlapping on same channel is tied into one note | (read: gl-MA3 p.8; gl-MA5 p.8) |
| Note Off | Velocity ignored. All sounding notes are note-off'ed at the end of the music (long release can ring beyond end; turn off repeat when checking) | (read: gl-MA3 p.8; gl-MA5 p.9) |
| Program Change | 0 to 127, initial 0, at tick 0 after bank select; insert mid-song only when channel silent. MA-3: only 4 voices per music; MA-5: up to 16 voices per music; excess must be resolved in the tool | (read: gl-MA3 p.9; gl-MA5 p.9) |
| Bank Select | MSB 124 normal / 125 drum (122/123 replaced for MA-2 SMF). Other MSB: channel 10 becomes 125, other channels 0 (MA-5 guide) or 124 per MA-3 table. Initial 124/0, channel 10 (n=9) 125/0. Bank 14-bit values: 124 LSB0 to 9 = 15872 to 15881; 125/0 = 16000. A program change must follow; latest Bank Select wins. Use Pch 1 as user voice in L1 (MA-3) mode | (read: gl-MA3 p.10, p.11; gl-MA5 p.10, p.11) |
| Modulation CC1 | 0 to 7 off; 8 to 31 x1; 32 to 63 x2; 64 to 95 x4; 96 to 127 x8 of voice DVB | (read: gl-MA3 p.12; gl-MA5 p.12) |
| Pan CC10 | 0 to 127, default 64; L gain 20*log(cos(pi/2*vv/127)), R gain 20*log(sin(...)). Avoid at same time as Note On (noise from volume interpolation) | (read: gl-MA3 p.12; gl-MA5 p.13) |
| Expression CC11 | Default 127; Gain = 20*log(vv^2/127^2) in MA-3 text, 40*log(...) in MA-5 text. "Only this event is the volume controllable event with SMAF/Phrase" (MA-3) | (read: gl-MA3 p.13; gl-MA5 p.13) |
| Data Entry CC6/CC38, RPN CC100/101 | RPN 0/0 pitch bend sensitivity MSB 1 to 24 half tones, LSB fixed 0, default 2/0; else ignored; RPN initial 127/127 | (read: gl-MA3 p.13, p.14; gl-MA5 p.14) |
| Channel Reserve CC55 | 0 to 16, default 1; guarantees polyphony for that channel by keeping that many channels; normal channel: when exceeded the first note is muted and the newest sounds; drum channel: first-come note numbers up to reserve count are kept, others dropped. Must be at tick 0. If notes get routed to channel 10 and no bank/PC is specified, the voice is a drum voice, so specify bank and PC for normal use | (read: gl-MA3 p.14; gl-MA5 p.15) |
| Pitch Bend | center 64/00 (as printed), default range +/-2 semitones; set range with RPN 0/0 | (read: gl-MA3 p.15; gl-MA5 p.15) |
| Tempo | Valid range 5BH 8DH 80H (quarter = 10) to 00H EAH 60H (quarter = 1000); changes during the music supported; cannot change tempo after the SMF is loaded; default 120 | (read: gl-MA3 p.5, p.15; gl-MA5 p.5) |
| Text FF01 | XF info header converted into Optional Data Chunk fields | (read: gl-MA3 p.15) |
| Copyright FF02 | Becomes Copyright in Optional Data Chunk | (read: gl-MA3 p.15) |
| User Event | SysEx F0 43 79 06 7F 10 ID F7, ID 0 to 15 (16 kinds, for JAVA/game apps); no effect on playback; spacing at least 100 ms from previous User Event | (read: gl-MA3 p.16; gl-MA5 p.17) |
Time base: 1 tick = 20 ms, fixed (read: gl-MA3 p.5; gl-MA5 p.5). Channels 1 to 16 usable, format 0 or 1 (read: gl-MA3 p.5).

Notes that reveal rules:
- Slur: second note must start before the first ends; tool shortens first note to overlap 1 tick; played as legato. Fully contained notes should not be created (read: gl-MA3 p.17; gl-MA5 p.18).
- Do not put notes at the same time as Pan/Expression; insert Note at least 22 ms after the volume event (read: gl-MA3 p.19; gl-MA5 p.22).
- Repeat playback: start of music may be delayed up to 20 ms at repeat (read: gl-MA3 p.19; gl-MA5 p.22).
- Mono-mode channel: avoid several Note Ons at the same instant (duration 0); last wins but volume is lower (read: gl-MA3 p.19).
- Conversion error if total size exceeds 256000 bytes (read: gl-MA3 p.19; gl-MA5 p.24; um-L2 p.53).
- Extended drum voices at the same note number but different program numbers can occupy only one voice per Phrase; re-assign to different notes and change SMF notes (read: gl-MA5 p.12).
- PCM tone range: pronounceable 1500 Hz to 48000 Hz; 48000 to 96000 Hz plays at 48000 Hz; above 96000 Hz not guaranteed (read: gl-MA5 p.22).

### 2.3 Voice assignment path (L2)
- Voice Assign Map (Window > Voice Assign Map): rows for ALL or per channel Ch1 to 16 or Phrase 1 to 4; columns Vo., C (blue circle = differs from Voice List voice with same bank/Pch), Bank M, Bank L, Pch, Note, Name, Type (F4, F2, P), WaveID (or "RM 0 to 6" for ROM drum waves), TS (RAM bytes), and 1 to 16 phrase-number cells per channel. Max voices per same phrase number: L1 (MA-3) mode 4, L2 (MA-5) mode 16 (read: um-L2 p.26). Up to 128 voices total; data with more cannot be loaded (read: um-L2 p.26).
- Right click: Paste Voice List (pick any voice of the library), Copy, Paste, Import from Voice List, Export to Voice List, Undo, Redo (read: um-L2 p.27, p.28).
- Voice List Window: Normal tab (Bank M, Bank L, Pch#, Instrument, Type) and Drum tab (Bank M, Pch#, Note#, Instrument, Type; voices with AL parameters shown in green). Right-click Bank MSB field: Import from Bank Voice / Export to Bank Voice (per bank file) (read: um-L2 p.29 to 33).
- Bank voice send: "Send Bank Voice Message? (total 128 voice)" for Normal bank; "(total 79 voice) Note: 13 - 91" for Drum bank (read: um-L2 p.58). A note in the right-click menu says that real-time play right after "Send Assigned Voice Message" may not sound right, wait a while (read: um-L2 p.28).
- Score Window Mute column silences a channel and is not written to the SMAF (read: um-L2 p.22). Control bar tempo/key control, repeat and playback mode are only for the tool and are not written (read: um-L2 p.15).

#### 2.3.1 Bank/Program conversion on save and reload (read: gl-MA5 p.11, p.12)
| Case | Tool | In file | Reloaded |
|---|---|---|---|
| Phrase L1 | BM124 BL0 ch10 | Pch 2 (EXVO) | BM124 BL1 Pch 0, extend normal voices numbered from Pch 0 |
| Phrase L1 | BM125 Pch1 note 45 | Pch 3 (EXVO) | BM124 BL1 Pch 1 (drum voice becomes normal voice) |
| Phrase L2 | BM124 BL0 Pch 10 | BS 1 Pch 0 | BM124 BL1 Pch 0 |
| Phrase L2 | BM125 Pch1 Note 45 | BS 129 Pch 0 Note 47 | BM125 Pch 2 Note 45 |
Also: when written as Phrase L1, user voices are numbered from Pch 0 in channel order; default voices use LSB 10 (read: gl-MA3 p.11).

### 2.4 L2 PCM and wave assignment (MA-5 mode)
- PCM Voice Edit: Load Wave File takes a mono AIFF or WAVE of up to 48 kHz, 16-bit PCM; it is converted to 4-bit ADPCM and assigned to note 60 (C); other keys shift pitch (example: 24000 Hz sample plays at 24000 Hz on note 60) (read: um-L2 p.44, p.45). Detach Wave File removes it (read: um-L2 p.45).
- Errors: stereo file not supported; sampling over 48 kHz error; 8-bit PCM source not supported ("Must be 16-bit PCM"); more than 128 waves; WaveID 127 cannot be used (read: um-L2 p.55, p.57).
- RM selects ROM or RAM waveform: ROM gives 7 waveforms by Wave ID: 0 Bass Drum, 1 Snare Drum, 2 Tom Tom, 3 Hi-Hat Closed, 4 Hi-Hat Open, 5 Ride Cymbal, 6 Crash Cymbal (read: um-L2 p.45, p.52).
- Wave ID, Fs (Hz at note 60; changing it changes pitch), Wave Name (shown in Wave ID list after reopening Voice Edit), LP (loop point), EP (end point) (read: um-L2 p.45, p.46).
- LP/EP auto-correction (message "Loop / End Point is adjusted automatically") on SMAF open, voice file read, PCM Voice Edit open (read: um-L2 p.47, p.58): ADPCM: if LP or EP >= sample count, both = sample-1; if only LP out of range, LP = EP; if only EP out of range, EP = sample-1. 8-bit PCM: threshold sample-1, one-shot result sample-2 (examples in manual: samples 2000: LP=EP=2000 becomes 1999 (ADPCM) or 1998 (8-bit)).
- Checks at OK/save (read: gl-MA5 p.24; um-L2 p.53, p.54): ADPCM 0<=LP<=n-1, 1<=EP<=n; 8-bit 0<=LP<=n-2, 0<=EP<=n-1; LP after EP is an error; if LP=EP and the sample level at that point is 1000 or more (16-bit scale) and (XOF=1 and SR<=1) or (XOF=1, DR=0, SL!=0) or (XOF=0 and RR<=1), error.
- Loop-end hazard (read: gl-MA5 p.23): with no loop (LP = EP) the hardware keeps reading the last value, which stays after note-off for XOF=1 with SR=0 or XOF=0 with RR=0, and many loud overlapping notes then distort; set loop-end level to 0 or let the envelope end before the loop end (Table 8 in the guideline, partly legible only).
- PCM voice parameters: AR/DR/SR/RR/SL/TL, DAM, DVB, XOF, EAM, EVB, PE (pan enable), LFO, Panpot (0..15..31) (read: um-L2 p.44, p.45). PCM AR starts at -48 dB, FM AR at -96 dB (read: um-L2 p.41, p.45).
- Stream PCM (as in full SMAF) is not part of Phrase; Bank 123/125 is labelled "Drum/StreamPCM" in the bank table, and the Velocity Change dialog offers "STM (Stream PCM)" as target (read: gl-MA3 p.10; um-L2 p.34). No stream wave placement UI is documented in these Phrase manuals. No LED/vibration/HV script assignment is documented in them either, apart from an "HV" check box mentioned in a warning (read: um-L2 p.57).

### 2.5 L2 menus and bars (complete as documented)
File menu (read: um-L2 p.12)
| No | Command | Function |
|---|---|---|
| 1 | Open (Add File List)... | Opens .spf into File List (L1 mode: MA-3 files; L2 mode: MA-3 and MA-5 files) |
| 2 | Close | Closes SMF/SMAF (*.mid/*.spf) |
| 3 | Save | Saves .spf (L1: SMAF/MA-3; L2: SMAF/MA-3/5) |
| 4 | Save As | Same under a new name |
| 5 | Import from SMF | Loads .mid |
| 6 | Reload from SMF | Reloads .mid |
| 7 | Export to SMF | Writes .mid, only events defined in the SMF Authoring Guideline |
| 8 | Open Voice File | .vm3 (L1) or .vm3 and .vm5 (L2) |
| 9 | Save Voice File | .vm3 / .vm5 |
| 10 | Exit | |

Edit menu (read: um-L2 p.13): Undo (voice parameters changed by paste in Voice Assign Map), Redo, Copy, Paste (voices in Voice List or Voice Assign Map), Import from Voice List, Export to Voice List.
View menu: toggles Control Bar, Report Bar, Tool Bar, Status Bar, Density Report Bar, Preference Bar, Contents Information Bar; bars except Status Bar are draggable (read: um-L2 p.9, p.13).
Window menu: Cascade, Tile ("Title" in text), Arrange Icons, Voice Assign Map, Voice List, Event Density, Edit Information, Velocity Change, File Access Log, File List, list of active windows (read: um-L2 p.14).
Option menu: Preference (opens Preference dialog), Reset (initialises the emulator; asks "Reset MA-5 board?") (read: um-L2 p.14, p.58).
Help menu: Authoring Tool Help, about MA-5 Authoring Tool, SMAF Official Website (http://smaf-yamaha.com/) (read: um-L2 p.15).

Control bar (read: um-L2 p.15): Rewind, Stop, Play, Repeat (Rp), Playback Position indicator (ms, direct typing allowed), TimeBase (TB) showing ms per tick. The note says Repeat, Phrase List playback mode, Tempo Control and Key Control are valid only in the tool and not reflected into SMAF files.
Tool bar (read: um-L2 p.17): Open, Import from SMF, Reload from SMF, Save, Undo, Redo, Copy, Paste, Voice List, Information, Help, Voice Assign Map, Import from Voice List, Export to Voice List. Applies to SMF Format 0 and 1.
Preference bar: AT Mode, Contents Mode combos (read: um-L2 p.17).
Contents Information bar: Copy Status and Edit Status check boxes (read: um-L2 p.18).
Report bar: P1RS to P4RS RAM size in bytes per Phrase; voice cost: FM2op 16 bytes, FM4op 30 bytes, PCM 14 bytes per voice; flashing red warning when RAM exceeds 1.75 kbyte (printed "1.75-kbyte (1792-kbyte)"); updated when Voice Edit OK, SMF import/reload, voice paste, Preference OK, Phrase assign change; shows "RS[B]:" when no file is open (read: um-L2 p.16).
Density Report bar: AD (average density; one note counts 6 bytes) warning above 500 byte/s; MD (max density) warning above 1000 byte/s; MDP (position of max density); AD/MD/MDP blink red in status bar and saving is blocked; bytes per event: Note 6, Control Change 3, Program Change 2, Pitch Bend 3, SysEx = data bytes + 2 (read: um-L2 p.18, p.19).
Status bar: status text, TL (total length in ms from Start Point to Stop Point), SZ (size of SMAF when saved or loaded) (read: um-L2 p.19).
Event Density window: density in byte/s over time; X axis measure (SMF import) or seconds (SMAF open) (read: um-L2 p.34).
Velocity Change dialog: Channel (1 to 16, STM, or ALL), Rate 50 to 200 percent (Enter after typing), Curve "20-log to 40-log" or "40-log to 20-log" (read: um-L2 p.34).
File Access Log window: log of file operations and paths, kept until the app is closed (read: um-L2 p.36).
File List window: lists .spf files (name, path); selecting one and pressing Play does "Direct Play" (open from tool bar, File menu, or Voice List popup "New") (read: um-L2 p.20, p.21).
Score window: Piano Roll and Event List buttons; Ch, Mute, C (blue dot when voice differs from Voice List), BM, BL, Pch, Name (double-click opens Voice Edit), CV (read: um-L2 p.22).
Piano Roll: tabs Ch1 to 16, Phrase1 to 4, All; scroll, horizontal/vertical zoom, interval display, note bars, controller display (read: um-L2 p.24).
Event List: Tick, Ch, Type, Value1 (CC data / bend value / note number), Value2 (gate time for notes), Value3 (velocity for notes) (read: um-L2 p.25). The L2 summary also says it "allows to perform an editing of music information" (read: um-L2 p.6).
Edit Information window (read: um-L2 p.35): fields: Contents Class (display), Contents Type (display), Vendor name, Carrier name, Category name, Song Title, Artist name, Lyricist, Composer, Arranger, Copyright (C), Management group, Management Info., Creation Date, Revision Date, Phrase info., Code Type (Shift-JIS, Latin-1, EUC-KR, UTF-8), Language (selectable when UTF-8). Warning: new lines may not display properly on some devices.
Preference window (read: um-L2 p.36, p.37)
| Item | Values | Meaning |
|---|---|---|
| AT Mode | L2 (MA-5) / L1 (MA-3) | L2 mode reads MA-3 files (saving an MA-3 SMAF in MA-5 mode writes MA-5 format); L1 mode cannot read files made in MA-5 mode |
| Contents Mode | FM16 / FM32 | FM16 allows 2op, 4op, PCM; FM32 allows 2op and PCM; not changeable while music is open |
| Output Format | display only | depends on tool type |
| Copy Status | check boxes | see below |
| Edit Status | Edit, Save, Trans | copy status of secondary works edited on the handset; Edit must be checked to make the Save/Trans boxes valid |
| Emulator Playback Frequency | 48 kHz default; 44.1, 32, 22.05 kHz | set at emulator init; greyed when a file is open |
| Event Dens Width | 0.1, 0.2, 0.5, 1.0, 1.5, 2.0 s | density = bytes / width |
| Pch Origin | 0 or 1 | program numbers start at 0 or 1 |
| Note Origin | A3 or A4 | whether 440 Hz is shown as A3 or A4; display only |
| Default Directory | Input/Output, Sound/Voice File | default folders |
Note: FM mode switches to the setting stored in a SMAF file when it is read, so reading a SMAF before an SMF can change the mode (read: um-L2 p.37).
Shortcuts (read: um-L2 p.59, p.60): Esc cancel, Del delete event, Ctrl+F4 close window, Ctrl+F6 or Tab next window, Alt+F4 close app, Space start/stop, Ctrl+O Open, Ctrl+S Save, Ctrl+L Import from SMF, Ctrl+R Reload from SMF, Ctrl+C/V copy/paste, Ctrl+Z undo, Ctrl+Y redo.
System menu / title bar standard functions (restore, move, size, minimize, maximize, close, next window) (read: um-L2 p.10).
About window shows version, Contents Class, Firmware ID (read: um-L2 p.38).

#### 2.5.1 L2 FM voice edit parameters (read: um-L2 p.39 to 43)
| Parameter | Meaning / range |
|---|---|
| Bank MSB, Bank LSB, Pch | display of edited voice location |
| LFO | 0 to 3 = 1.8, 4.0, 5.9, 7.0 Hz |
| Panpot | 0..15..31, left to right; PE check box = voice pan overrides CC pan |
| Drum Key | actual key for drum voice only |
| Operator 1 to 4 tabs | right-click: copy/paste an operator |
| Voice Name, Voice No., Note | name; number in Voice Assign Map; "Note" designates the channel that receives the voice parameter during edit (real-time audition); "Before the Change" (text duplicates operator description, apparently a manual typo) |
| ALG | algorithms 0 to 7 (figure pairs 0,1; 2,3; 4,5; 6,7); selects 2op or 4op |
| Op.OFF 1 to 4 | mute an operator output |
| MULTI | 0..15 maps to multiplier 1/2, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 10, 12, 12, 15, 15 |
| DT | 0 and 4 neutral; 1 to 3 up, 5 to 7 down; scaled by MULTI |
| AR, DR, SR, RR, SL, TL | envelope; SR 0 holds sustain level; RR ignored if SUS checked |
| KSL | 0: 0; 1: 3.0 dB/oct; 2: 1.5 dB/oct; 3: 6.0 dB/oct (as printed) |
| DAM | 0 to 3 = 1.3, 2.8, 5.8, 11.8 dB |
| DVB | 0 to 3 = 3.4, 6.7, 13.5, 26.8 cents |
| FB | feedback, modulator-side operators only |
| WS | 0 to 7 waveforms (modulation index list 0, pi/16, pi/8, pi/4, pi/2, pi, 2pi, 4pi) |
| XOF | ignore Key Off |
| KSR, EAM, EVB | rate scaling, AM on (enables DAM), vibrato on (enables DVB; must be ON for MIDI modulation to act) |
| Keyboard | scroll, DrumKey Assign switch (drum voice: choose which key sounds it), Velocity (L2/MA-5 mode only), Key display |
Ranges of most numeric fields (MULTI, AR, ...) are not printed in um-L2; L1 gives 0 to 15 / 0 to 3 / 0 to 63 (read: um-L1 p.21).

#### 2.5.2 L2 preset voice maps (read: um-L2 p.48 to 52)
- Native Normal map: MSB 124, preset in LSB 0, LSB 1, 2, 8, 9 (the layout text says "Default" and "User Assignable" and listing is ambiguous), user assignable LSB 3 to 7 (page header). 128 GM-like names, Type F4 for all in FM16 mode. Some programs treated as drum for key control: *1 Pch 115 WoodBlok (50 cent/halftone, #69 = F#4), *2 116 TaikoDrm (#69 = A2), *3 117 MelodTom (#69 = C#4), *4 118 SynDrum, 119 RevCymbl (50 cent), *5 122 Seashore, 127 Gunshot (50 cent), *6 123 Tweet, 126 Applause (5 cent), *7 124 Telphone, 125 Helicptr (10 cent per halftone) (read: um-L2 p.49).
- Native Drum map: MSB 125, Pch 3 to 8 user; notes 24 to 84 (Seq Click H ... Bell Tree); type P (PCM, from ROM waves) for kicks, snares, toms, hi-hats, cymbals in FM16; all F2 in FM32; "@" marks voices that react to KeyOff; mutual exclusion groups: 42/44/46, 71/72, 73/74, 78/79, 80/81 (use exclusive allotment for user voices at these notes) (read: um-L2 p.50, p.51).


# 3. Capabilities and limits by chip

## 3.1 Headline table (each number is quoted from the per-tool tables below; check the page tags there)

| Item | MA-2 | MA-3 | MA-5 | MA-7 |
| --- | --- | --- | --- | --- |
| Output container | .mmf (SMAF edition), .mld (P, N) | .mld (L, N) (SMAF edition of MA-3 content is made by the MA-5 SMAF tool in MA-3 mode) | .mmf (SMAF), .mld (L, S, N) | .mmf, SMF with voice data (Multi), .mld (MFi edition) |
| FM and PCM polyphony | 16 notes of 2-op FM; at most 8 4-op voices; 32 operators total (ma2 Gl100_e p.4, um132_e p.56) | FM16: 16 (4-op or 2-op) + 8 PCM + 2 stream; FM32: 32 (2-op) + 8 PCM + 2 stream (UM-L p.46; GL-L p.6) | FM16 16/FM32 32 plus PCM 16 plus 2 stream plus 1 HV; ALL64: 32 FM + 32 PCM, no stream, no HV; AL takes one voice (UM p.7) | 32 FM + 32 PCM + 2 audio + 1 HV (UM160e p.8; GL-SMAF p.8) |
| Voice types | 2-op, 4-op FM (N: 2-op only); ADPCM voices (4-bit, 4 or 8 kHz) | FM 2-op, 4-op (FM16 only), PCM (4-bit ADPCM, 8-bit) | adds AL (analog-like filter) voices (max 16) and HV voices (voice synthesis) | FM 2/4-op with filter, PCM with multi-bank (5 blocks) and pitch EG, ROM voices; HV |
| Voice/wave memory | not stated in the MA-2 documents | 8176 bytes (UM-L p.24) | 8192 bytes (UM p.21) | 16,382 bytes (UM160e p.22) |
| Stream PCM / audio | ADPCM channel notes 0-12 and 92-127, 32 voices (31 in N), one sampling rate per file | 32 waves, 2 at once, 4-16 kHz (conflicting, see tables) | 32 waves, 2 at once, bandwidth 12 kB/s (MA-5) / 8 kB/s (MA-3) (conflicts recorded) | 32 audio IDs, 2 at once, total 24 kB/s, ADPCM 4-48 kHz mono, PCM 8/16 bit, stereo (UM160e p.50) |
| Time base | 4, 5, 10, 20 ms (default 4) | fixed 48 ticks per quarter in MLD (GL-L p.7) | 4 ms in the SMAF; GL5 says 4/5/10/20 selectable but no UI in the manual | fixed 4 ms (UM160e p.9) |
| Event density | not stated | 500 B/s average, 1000 B/s peak; note = 6 bytes (GL-L p.25; UM-L p.27) | same, blocks saving (UM p.22-26) | same, window 0.1 to 2.0 s (UM160e p.23) |
| File size | P: about 10 KB as a rough standard (p_Gl100_e p.6) | no number in the MA-3 L/N documents; MA-3 SMAF GL says 256000 bytes (GL3 p.31 via the MA-5 study) | 256000 bytes (UM p.89; GL3 p.31) | about 2 MB, above not normally played (GL-SMAF p.52); the MFi (N) variants in the MFi study have their own limits |
| Total length | gate time up to 66.044 s per note at 4 ms | not stated | 20 ms to 2,000,000 ms (UM p.89) | 20 ms to 2000 s (GL-SMAF p.52) |
| Tempo | tempo changes supported | 20 to 255 (GL-L p.7) | 10 to 1000 default 120 (MA5 study) | 10 (or 4) to 1000; UM and GL disagree (UM160e p.9, GL-SMAF p.4) |
| Effects, 3D | none | none | none (HV only) | SFX1 reverb, SFX2 chorus, 3D with 4 sources |
| LED, vibration | flagged per MA-2 channel; terminal modes only in the Japanese GL | per channel flags | per channel flags, preview blink | Track Status LED R/G/B bits, VS |

Wave memory is not given for MA-2 and not for the MA-3 file in the documents read; do not invent it. Each cell is only as good as the page tag in the per-tool table.

## 3.2 Recommended and forbidden things that recur in all guidelines

- Do not put a volume, pan or expression message within 22 ms of a note-on (MA-3 and later) or noise or a lost attack results; hold on at least 10 ms before note off (MA-3 L) (read: GL-L p.22, p.14; GL-SMAF p.51).
- Mono mode: no notes within 1.5 ms of each other; Mono Mode On only before the first note (read: GL-L p.16; GL-SMAF p.33).
- Note numbers: normal 21 to 114 (MA-3/5), drum 13 to 91, stream/audio 0-12 and 92-110 (MA-3 L/N, MA-5 L), notes above 114 deleted in MA-7 (read: L-GL p.9; GL-SMAF p.22).
- Do not use Pitch Bend or velocity-varying notes lightly: both increase size (read: ma2 Gl100_e p.8-9; GL-L p.27).
- Hardware must be tried: all guidelines say to check the sound on real handsets (read: GL-L p.24-26; GL-SMAF p.43, p.49).
- Master volume: raise to just below digital clipping, default 100 (MA-3 L) (read: GL-L p.19).

## 3.3 ATS-MA2 (SMAF, P and N editions)


### 3.1 Capability table by edition (guidelines)

| Item | SMAF edition | P edition | N edition | Source |
|---|---|---|---|---|
| Max simultaneous notes | 16 (all 2-operator); fewer with 4-operator voices | 16 (2-op) | 16 | Gl100_e p.4; p_Gl100_e p.5; n_Gl-j p.5 |
| Operators | 2 and 4 | 2 and 4 | 2 only | um132_e p.65; n_Um-j p.45 |
| Operator budget | 4-op and 2-op voices total at most 32 operators; more than eight 4-op voices cannot be assigned | 2-op voices up to 16; only 4-op up to 8 | 2-op voices up to 16, 32 operators | um132_e p.56; p_Gl100_e p.5; n_Um-j p.37 |
| MIDI channels | any of 16 | all 16 | all 16 | Gl100_e p.4; p_Gl100_e p.5; n_Gl-j p.5 |
| Preset voices | Normal 128 x 2 (2-op/4-op); drum kits 2 | Normal 128 x 2; drum 61 x 2 | Normal 128 (2-op); drum 61 | um132_e p.65-66; p_Gl100_e p.5; n_Gl-j p.5 |
| User normal voices | LSB 2-9, PC 1-128 | same | LSB 1-9 | um132_e p.38; n_Um-j p.30 |
| User drum/ADPCM columns | PC 3-10 | PC 3-10 (appendix p.53); registration text says 2-10 | PC 2-10 | um132_e p.39; p_Um101_e p.53, p.27; n_Um-j p.31 |
| Note range normal | 13-108 | 21-108 | 21-108 (guideline); error text says 13-108 | Gl100_e p.8; p_Gl100_e p.12; n_Gl-j p.10; n_Um-j p.42 |
| Note range FM drum | 13-91 (preset drum names exist for 24-84) | 24-84 | 24-84; notes 85-91 unusable | Gl100_e p.8; p_Gl100_e p.12; n_Gl-j p.10; n_Um-j p.46 |
| Note range ADPCM | 0-12, 92-127 | 0-12, 92-127 | 0-12, 92-127 (guideline prints "9 2 to 2 7" garbled) | Gl100_e p.8; p_Gl100_e p.12; n_Gl-j p.10 |
| ADPCM format | 4-bit mono, Fs 4 kHz or 8 kHz, not mixed in one file | same | same | um132_e p.65; Gl100_e p.12 |
| Max ADPCM voices per file | 32 | 32 | 31 | um132_e p.66; p_Um101_e p.53; n_Um-j p.46 |
| ADPCM sequence capacity | no such limit stated | not stated | "ADPCM sequence data" limit 150 bytes internal; one NoteOn about 4 bytes; about 30 to 40 NoteOns; error "ADPCM Message Over Error" | n_Um-j p.44; n_Gl-j p.17 |
| Timebase | 4, 5, 10, 20 ms, default 4 | same (combo) | same (combo) | Gl100_e p.11; p_Um101_e p.14; n_Um-j p.14 |
| Gate time | 1 to 16511 x TimeBase (4 ms gives 66.044 s). UM ADPCM Edit says TimeBase*16510 | Max 66.044 s | Max 66.044 s | Gl100_e p.11; um132_e p.54, p.60; p_Gl100_e p.15; n_Gl-j p.13 |
| ADPCM size at max gate | 66.044 s = 264 kbytes at 8 kHz, 132 kbytes at 4 kHz | not stated | not stated | Gl100_e p.11 |
| File size guidance | none | "not exceeding 10 K bytes as a rough standard" | none | p_Gl100_e p.6 |
| Default channel volume | 99 (the table shows 96-99 = -4.34 dB "default") | 99 | 99 | Gl100_e p.6; p_Gl100_e p.6; n_Gl-j p.6 |
| Default pan | 64 centre | 64 | 64 | Gl100_e p.7; p_Gl100_e p.6 |
| Default bank | MSB 122 LSB 0, channel 10 = MSB 123 LSB 0 | same | same | Gl100_e p.5; p_Gl100_e p.6; n_Gl-j p.6 |
| Master volume | not defined | Universal SysEx F0 07 7F 7F 04 01 aa bb F7, aa = 0, bb 0-127, default 127, controls FM and ADPCM | not listed | p_Gl100_e p.13 |
| Voice name length | 16 bytes | 16 bytes | 16 bytes | um132_e p.29, p.39; p_Um101_e p.35; n_Um-j p.31 |
| Wave memory | not stated in these documents. SVL warns the sum of ADPCM sizes may exceed the "storage capacity of MA-2AS (DMB-MA2)" board and data may not sound | not stated | not stated | SVL_e p.5 |
| Chip-level numbers for MA-3, MA-5, MA-7 | outside this assignment | | | |

Wave memory, polyphony per voice type beyond the above, and recommended volumes beyond the GL volume/pan tables are not given for MA-2 in these documents.

### 3.2 MIDI events honoured (SMAF guideline unless marked)

| Event | Range / rule | Source |
|---|---|---|
| Channel Reserve CC55 (0xBn 0x37 ss) | Required at 1:1:0 of every used channel. Normal channel: number of MA2 channels reserved (max simultaneous notes; larger value allows long release voices); 1 = monophonic (slur possible); 2 or more = polyphonic (no slur); 0 = channel ignored. Drum channel: number of different note types used (even if never simultaneous). Wrong drum value gives message "Channel Reserve should be xx" | Gl100_e p.4-5 |
| Bank Select MSB (CC0) | 122 normal, 123 drum | Gl100_e p.5 |
| Bank Select LSB (CC32) | 0-9 for MSB 122; 0 for MSB 123 | Gl100_e p.5 |
| Program Change | Normal: 0-127. Drum: 0-9 (drum kit number). Must follow Bank Select at the start of channel. Mid-song changes are not accepted while the channel sounds. Operator count must not change across mid-song change (2-op to 4-op and 4-op to 2-op prohibited). Drum channel program change mid-song prohibited | Gl100_e p.5 |
| Channel Volume CC7 | 0-127 but only 32 effective steps (table: 0-3 = minus infinity, 4-7 = -47.95 dB, ..., 124-127 = 0 dB, steps of 4) | Gl100_e p.6 |
| Modulation CC1 | 0-127 but five levels: 0 vibrato off; 1-31 as voice; 32-63 DVB+1; 64-95 DVB+2; 96-127 DVB+3 (capped at +3). Only effective on voices that have vibrato enabled | Gl100_e p.6 |
| Pan CC10 | 0-127, centre 64, table of L/R attenuation in dB in 1.5 dB-type steps; usable mid-song and during a note | Gl100_e p.7 |
| Note Off | note ranges per voice type; velocity ignored | Gl100_e p.8 |
| Note On | velocity 1-127 converted to Expression messages (same dB table as volume); velocity 0 = Note Off. Ignored in ADPCM part. Varying velocity per note inflates the file. Small velocity at the first note can cause a click; large changes of velocity can change attack tone | Gl100_e p.8-9 |
| Data Entry MSB CC6 | 0-24, bend range for RPN 0:0, default 2 | Gl100_e p.9 |
| Data Entry LSB CC38 | ignored | Gl100_e p.9 |
| RPN MSB/LSB CC101/100 | only 0 and 0 (bend sensitivity); must be sent before Data Entry | Gl100_e p.9 |
| Pitch Bend | allowed on normal channels (not on drum channels). Greatly increases data. With Channel Reserve of 2 or more, bend data is also written for channels that do not need it | Gl100_e p.9; um132_e p.59 |
| Set Tempo (FF 51 03) | tempo changes in song supported | Gl100_e p.9 |
| Text meta (FF 01) | XF information header language-specific items (Part 1.3) | Gl100_e p.10, p.16 |
| Cue Point START / STOP | FF 07 05 "START" and FF 07 04 "STOP", capital letters. START at or before the first Note On, STOP at or after the last Note Off. On repeat the song jumps from STOP to START, so control events placed before START are not executed again; put them after START or restate the first program change just before STOP | Gl100_e p.10 |
| After touch (poly/channel) | not supported (error) | um132_e p.59 |
| Other control changes | not supported (error "Control Change is not supported") | um132_e p.58 |

P and N additions: setup section from measure 1 up to START where ChannelReserve, Bank Select, Program Change, MasterVolume (P only), ChannelVolume, ChannelPan, Modulation go (p_Gl100_e p.6; n_Gl-j p.5); Copyright meta event FF 02 (p_Gl100_e p.14; n_Gl-j p.11); START default is head of first measure if absent; then insert the setup messages at 1:1:0 with duration 0 (p_Gl100_e p.6; n_Gl-j p.6). In the SMAF GL the START/STOP restrictions are as above (Gl100_e p.10).

### 3.3 Channel/voice assignment rules (P guideline; N has a subset)

| Rule | Source |
|---|---|
| 4-operator voice notes can only be assigned to MA2 channels 1, 2, 3, 4, 9, 10, 11, 12; once assigned, channels up to the channel number +4 become unusable. Eight 4-op notes use all channels | p_Gl100_e p.17 |
| 2-operator voice notes can go to every channel 1-16 | p_Gl100_e p.17 |
| Assignment order: 4-op drum, 4-op normal, 2-op drum, 2-op normal | p_Gl100_e p.17 |
| Drum channel: number of distinct notes = Channel Reserve; voice found from note number; notes numbered by order of first appearance | p_Gl100_e p.17 |
| Normal channel: MIDI channels in ascending order; notes assigned inside the reserved channels in order of appearance, skipping channels that are sounding; if all busy, conversion error and Channel Reserve must be raised | p_Gl100_e p.17-18 |
| N edition: order is drum notes first, then normal notes; drum notes numbered from channel 0 in order of appearance, same note number stays on same channel | n_Gl-j p.15 |
| Total voices = number of program changes on normal channels + kinds of notes on drum channels | p_Gl100_e p.5 |

### 3.4 ADPCM timing limits (all three editions)

| Rule | Source |
|---|---|
| Time between events at least 1 TimeBase; first event at least 1 TimeBase from song head (1:1:0) | Gl100_e p.12; p_Gl100_e p.20; n_Gl-j p.17 |
| Note Off to next Note On at least 2 TimeBase | Gl100_e p.12 |
| Last Note Off of the song to first Note On at least 2 TimeBase (repeat joins the song end to start); keep START-to-first-Note-On plus last-Note-Off-to-STOP at 2 TimeBase or more | Gl100_e p.12 |
| START counts as an event: no channel volume or Note On at the same time. START to channel volume or Note On: 2 TimeBase in SMAF GL p.13, 1 TimeBase in P/N | Gl100_e p.13; p_Gl100_e p.20; n_Gl-j p.18 |
| Channel volume followed by channel volume: 2 TimeBase in SMAF/P GL; 1 TimeBase in the N example | Gl100_e p.13; p_Gl100_e p.20; n_Gl-j p.18 |
| ADPCM notes of different voices must not overlap in time (one ADPCM voice at a time) | um132_e p.64 |

The documents disagree on START to event and volume-to-volume spacing between SMAF, P and N (see rows above).

### 3.5 Pan and volume tables

SMAF guideline channel volume steps: 0-3 minus infinity, 4-7 -47.95, 8-11 -42.49, 12-15 -37.10, 16-19 -33.00, 20-23 -29.67, 24-27 -26.91, 28-31 -24.49, 32-35 -22.38, 36-39 -20.51, 40-43 -18.82, 44-47 -17.27, 48-51 -15.84, 52-55 -14.53, 56-59 -13.31, 60-63 -12.19, 64-67 -11.11, 68-71 -10.10, 72-75 -9.14, 76-79 -8.25, 80-83 -7.38, 84-87 -6.56, 88-91 -5.79, 92-95 -5.04, 96-99 -4.34 (default), 100-103 -3.63, 104-107 -2.98, 108-111 -2.34, 112-115 -1.71, 116-119 -1.13, 120-123 -0.56, 124-127 0 dB (Gl100_e p.6). Same in P and N (p_Gl100_e p.10; n_Gl-j p.8).

Pan: tables of L and R attenuation per vv; examples centre 64 region about -3.0/-3.0 dB (SMAF: vv 58-70; P/N: 58-69), vv 0 and 127 are minus infinity on one side (Gl100_e p.7; p_Gl100_e p.11; n_Gl-j p.9). Boundary rows of the SMAF and P/N tables differ slightly (SMAF has separate rows for vv 1, 2, 3, 71, 95; P/N group pairs). Edifon should take the P/N or SMAF table per edition rather than assume equality.

### 3.6 LED and vibration synchronization

| Rule | Source |
|---|---|
| Both functions work only if the phone supports them. LED and vibration follow the Gate time of notes on the chosen channel | Gl100_e p.14 |
| Selectable channel: vibration 1-12; LED 1-12 plus the ADPCM channel (SMAF GL). Japanese GL writes channels 0-11 | Gl100_e p.14; Gl100_j p.18-19 |
| Notes using pitch bend on the synchronized channel give no LED and no vibration | Gl100_e p.14; um132_e p.15 |
| Short gate time or short gap between notes may make effect or stop invisible (vibration motor response) | Gl100_e p.14 |
| Long silence on the channel means no vibration or LED during it; choose a channel with notes throughout the song | Gl100_e p.14 |
| Choosing channel 9, 10, 11, 12 or 9-12 for vibration may fail when 4-operator voices occupy 4 channels or more; use 1-4 or limit 4-op channels to 3 | Gl100_e p.14 |
| Japanese SMAF GL only: two terminal modes. Mode 1: vibrate/light during gate time. Mode 2 vibration: pattern from HW/LW, LW 0-3 = 200, 300, 400, 600 ms; HW 0-3 = 400, 600, 800, 1000 ms; minimum vibration time guarantee selectable 50, 100, 150, 200 ms. Mode 2 LED: blink at 4, 8, 12, 16 or 18 Hz. The English GL has no mode text. These modes are not editable in the tool UI (no control in UM) | Gl100_j p.18-19 |
| P/N: LED and vibration can follow MA2 channels 1-12; to know the MA2 channel one must compute assignment from Channel Reserve (normal voice sync needs Channel Reserve 1; example drum reserve 5 occupies MA2 channels 1-5 so MIDI channel 1 normal is MA2 channel 6) | p_Gl100_e p.17-18; n_Gl-j p.15-16 |

### 3.7 Other documented cautions

| Caution | Source |
|---|---|
| Program change while the previous release still sounds gives unintended sound; insert after decay | Gl100_e p.14 |
| Do not repeat channel volume/pan/modulation/program change on a silent channel; no effect and more data | Gl100_e p.14 |
| 4-operator GrandPiano at BankSelect 122/LSB 1/PC 1 (and 4-op voice on user PC 1) can break other parts or add noise; copy it to another PC; workaround: first program changes before START and an even count of 2-op channels | Gl100_e p.15 |
| Slur: monophonic (Channel Reserve 1), overlap a Note On of a different note before the previous Note Off, overlap at least one gate-time unit; not on drum channels | Gl100_e p.11 |
| XF header control symbols ( ) [ ] / are shown as plain characters on phones | Gl100_e p.10 |
| N edition XF header: only Song Name is written to the file; language and other items are invalid; examples use kana readings in parentheses and ruby in square brackets | n_Gl-j p.20-21 |

### 3.8 Tick per TimeBase table (SMAF GL p.17)

For a sequencer at 480 ticks per quarter note. TimeBase 4 ms: tempo 20 gives 1 tick, 40 gives 2, 100 gives 4, 200 gives 7. TimeBase 5 ms: 20 gives 1, 100 gives 4, 200 gives 8. TimeBase 10 ms: 20 gives 2, 100 gives 8, 200 gives 16. TimeBase 20 ms: 20 gives 4, 100 gives 16, 200 gives 32 (Gl100_e p.17). P and N give a single table (tempo 20 to 200, 1 to 7 ticks; matches the 4 ms column) (p_Gl100_e p.23; n_Gl-j p.22).

### 3.9 Preset voice lists

Normal bank (MSB 122, LSB 0 = 2-op, LSB 1 = 4-op): 128 GM-order names from GrandPno (PC 1) to Gunshot (PC 128), 8-character names (um132_e p.67). Drum bank (MSB 123, LSB 0, PC1 = 2-op, PC2 = 4-op): named notes 24 SeqClick H to 84 Belltree, 61 notes (um132_e p.68). The P and N appendices have the same lists (p_Um101_e p.54-55; n_Um-j p.48-49); N says LSB 0 only and drum PC 1 only.

### 3.10 Voice libraries

| Library | Contents | Source |
|---|---|---|
| VLF-MA2 v1.2.0 (FM voice library) | All voices 2-operator FM, because 2-op voices give more simultaneous notes than 4-op. Loadable into any bank via the voice list window ("VED-MA2 [VoiceList window]" or Voice Library). Three sets: GM Bank Set (NormalBank-1 to NormalBank-5 on MSB 122, DrumsBank on MSB 123), Category Bank Set (six normal banks Pno-Bell-Org, Gtr-Bass, Str-Ensemble, Brs-Rd-Pipe, Lead-Pad-FX, Eth-Perc-SE and a DrumsBank), Ethnic Bank Set (ChineseNormalBank: Erhu, Pipa, Yangqin, Zheng, Dizi each Soft/Normal/Hard, PC 1-15). Voices of the same name are identical across set types. Sample files Classic1.mmf, Fusion1.mmf, Latin1.mmf, MusicBox1.mmf, World1.mmf, China1.mmf list the voices they use; China1 uses velocity to switch Soft/Normal/Hard | VLF_e p.4-14 |
| SVL-MA2 v1.0.0 (Stream Voice Library) | ADPCM ethnic percussion banks: ChineseSet_1, ChineseSet_2, ChineseSet_3, JapaneseSet_1 (.vma). Bank-unit files for any Drum/ADPCM bank; cannot be imported into Normal bank (#122). Fs 4k or 8k per voice (mostly 8k; Zhongluo 1 Open, Xiaoluo 4 Open and Giant Gong are 4k), sizes from 202 bytes (Bangu) to 2971 bytes (Zhongluo 4 Open). 4k and 8k cannot be mixed within one music piece. Loading two or more banks may exceed the board storage; re-power the board and register only what the piece needs | SVL_e p.4-8 |

Because three SVL voices are 4 kHz and the rest 8 kHz, a set cannot be used in full in one file unless converted; the manual itself repeats the 4k/8k exclusion twice (SVL_e p.5, p.6).

---


## 3.4 ATS-MA3 (L and N editions)


### 3.1 Chip capability (MA-3 as seen through the tool)

| Item | Value | Source |
|---|---|---|
| Chip | Yamaha mobile synthesizer LSI MA-3 | (read: GL-L p.5) |
| MIDI channels | 16, packed into 4 MLD tracks of 4 channels | (read: GL-L p.6) |
| Max simultaneous voices FM16 mode | FM 16 + PCM (WT) 8 + Stream 2 | (read: UM-L p.46) |
| Max simultaneous voices FM32 mode | FM 32 + PCM 8 + Stream 2 | (read: UM-L p.46) |
| Total counted in guideline | 24 voices (FM16) and 40 voices (FM32), FM + PCM | (read: GL-L p.6) |
| WT (PCM) polyphony vs stream reserve | no stream: 8; stream voices 1: 7; stream voices 2: 6 (the L text prints "1" twice; the N text prints the same sentence structure; logic implies the third line is for 2) | (read: GL-L p.23; GL-N p.34) |
| FM voice types | 2-operator (F2), 4-operator (F4), PCM (P); 4 operators exist, all identical, 4 algorithms shown in the dialog (theory chapter: seven kinds of rows) | (read: UM-L p.33, p.54, p.66) |
| Voice type per bank | FM16: 2op, 4op and PCM; FM32: 2op and PCM | (read: UM-L p.26) |
| FM LFO | 4 frequencies 1.8 / 4.0 / 5.9 / 7.0 Hz | (read: UM-L p.53) |
| Operator waveforms | 29 types (N: 32 slots, 3 user slots 15, 23, 31 from SRAM, 1024 samples) | (read: UM-L p.55; UM-N p.55-56) |
| PCM voice encodings | 4 bit ADPCM, 8 bit PCM; source 16 bit or 8 bit mono, Fs up to 48 kHz (min 4 kHz accepted per error text) | (read: UM-L p.59, p.79) |
| PCM playback frequency | 1.5 kHz to 48 kHz (above 48 kHz up to 96 kHz plays as 48 kHz; beyond 96 kHz not guaranteed); by key: clamps to 1.5 / 48 kHz; by pitch bend or LFO: below 1.5 kHz still plays, above 48 kHz unpredictable (aliasing) | (read: GL-L p.23, p.25) |
| Stream PCM | up to 32 waves registered; 2 simultaneous (stereo wave = 1); 16 bit source mono (UM) converted to 4 bit ADPCM; 4 to 16 kHz | (read: UM-L p.37-38) |
| ROM waves | 7 drum waveforms: Bass Drum, Snare Drum, Tom Tom, Hi-Hat Closed, Hi-Hat Open, Ride Cymbal, Crash Cymbal (WaveID 0 to 6) | (read: UM-L p.76) |
| Wave memory (RAM) | 8176 bytes total for the whole song's voices and waves | (read: UM-L p.24) |
| Time base | fixed 48 ticks per quarter note | (read: GL-L p.7) |
| Tempo | 20 to 255, default 120 | (read: GL-L p.7, p.17) |
| Pitch bend sensitivity | 0 to 24 semitones, default 2 | (read: GL-L p.15) |
| Panpot | channel pan 0 to 127 (default 64); voice pan 0 to 31 | (read: GL-L p.13; UM-L p.53) |
| Master volume | 0 to 127, default 100 | (read: GL-L p.19) |

### 3.2 RAM accounting (8176 bytes)

| Item | Bytes | Source |
|---|---|---|
| FM 2-op voice parameters | 16 per voice | (read: UM-L p.24) |
| FM 4-op voice parameters | 30 per voice | (read: UM-L p.24) |
| PCM voice parameters | 14 per voice | (read: UM-L p.24) |
| PCM waveform | byte size of data, +1 if odd, per waveform | (read: UM-L p.24) |
| FM basic (user) waveform | 2048 per waveform | (read: UM-L p.24) |
| Stream PCM reserve | 0 (none), 1024 (1 voice), 2048 (2 voices) | (read: UM-L p.24) |
| Error | "Can not convert. DLL: RAM size overflow" if above 8176 | (read: UM-L p.77) |

VLP data size tables give the difference in bytes against the FM version, e.g. Str_Lo +2816, Violin Lo +207 (read: VLP-L p.15).

### 3.3 Content limits

| Limit | Value | Source |
|---|---|---|
| Program change types per song (melody) | 127 or fewer ("total of program change types") | (read: GL-L p.25) |
| Note number types per song (drum) | 128 or fewer | (read: GL-L p.25) |
| Voice Assign Map entries | 128 total; more cannot be read | (read: UM-L p.35) |
| PCM waves per voice list | 128 (error "Numbers of Wave exceed 128") | (read: UM-L p.79) |
| PCM waves in Voice Assign Map | 32 (error "Number of Wave exceed 32") | (read: UM-L p.79) |
| N: WaveID 127 | cannot be assigned ("Can not assign the 127th wave") | (read: UM-N p.79) |
| Average event density | 500 byte/s (error/warning above) | (read: GL-L p.25) |
| Max (momentary) event density | 1000 byte/s | (read: GL-L p.25) |
| Event byte weights | Note 6, Control change 3, Program change 2, Pitch bend 3, SysEx = data bytes + 2 | (read: UM-L p.27) |
| Save blocked | when the density references are exceeded the tool "cannot save" per GL, but UM lists them as "Can not assure contents" (error) at save and "Can not convert" (warning) on import; wording differs | (read: GL-L p.25; UM-L p.77, p.81) |
| File path | 260 bytes maximum | (read: UM-L p.77) |
| Song title | 50 half-width chars | (read: UM-L p.43) |
| Copyright, copyright management, data management info | 255 half-width chars each | (read: UM-L p.43) |
| Velocity | N: avoid 10 or lower | (read: GL-N p.10) |
| Gate time | under 1 tick is raised to 1 tick; notes of about 10 ms or less may vanish; Stream under 1 tick ignored | (read: GL-L p.9-10) |
| Volume vs note spacing | leave at least 22 ms between any volume/pan message and a note on (see formula: ticks = tempo * ms * division / 60000; example tempo 160, division 480, 22 ms = 28 ticks) | (read: GL-L p.22; GL-N p.33-34) |
| Damper vs note off | damper on at least 10 ms before note off | (read: GL-L p.14) |
| Mono mode | no simultaneous (1.5 ms or less) notes; save error if polyphony exceeded in mono | (read: GL-L p.16, p.23) |
| Stream pronunciation number SysEx | 0 to 2 | (read: GL-L p.20) |
| User event spacing (N) | 100 ms minimum between user events | (read: GL-N p.26) |
| Delta time in MLD | 1 byte, over 255 uses NOP events, so sparse songs grow; example: SMF 82 bytes with two notes 10/20/30/40 measures apart (ch16 only) becomes MLD 392/516/632/756 bytes, 50 measures gives an error (output buffer insufficient) | (read: GL-L p.27) |
| Ending/loop noise (N guideline) | for repeated ringtones, end the song silent or set the same channel volume at start and end; avoid program change mid-song for voices with small release rate; otherwise noise on handsets other than N2051 | (read: GL-N p.39) |
| File size limit | Not stated anywhere as a number in these documents (only SZ display and RAM limit) | not documented |
| Recommended volumes | Master volume: raise to maximum without digital clipping; default 100 | (read: GL-L p.19) |

### 3.4 Recommended Fs list for PCM voices (Hz)

The table is every multiple of 375 Hz from 4125 Hz up to 48000 Hz (4125, 4500, 4875, 5250, 5625, 6000, ... 9750, 10125, ... 46125, 46500, 46875, 47250, 47625, 48000; 4125 = 11 x 375). Using Fs values outside the list may shift the pitch (read: GL-L p.24; GL-N p.35). Table 24000 Hz is on the list.

### 3.5 Voice library facts (what they hold and rules)

| Library | Version/date | Content | Rules | Source |
|---|---|---|---|---|
| VLF-MA3 | 1.0.0 2003/1/28 | FM voices, all 4-operator; GM-ordered banks (VoiceBank-1 to 7, DrumsBank) and category banks (01_Pno-CP-Org ... 06_Eth-Perc-SE, 07_Drums) plus GMSetAll.vm3 and CategorySetAll.vm3 | FM16 mode only; Bank files import into any bank of the right MSB (drums into 125); "All" files via Open MA3 Voice File | (read: VLF-L p.3-4, p.11) |
| VLP-MA3 | 1.1.2 2003/7/14 | PCM voices: Normal Voice Library (String Ensemble, Pizzicato, Violin, Timpani, Orchestra Hit 1 and 2 ...), Drum Voice Library (Standard, Standard 2, Latin, Power, Analog, HipHop, Symphonic kits), GM Set Library (01 to 08 files; 4op and 2op drum banks) with small data size | Bank data only (not Open MA3 Voice File); Normal to 124, Drum to 125; files named 4op_ only in FM16; cannot open more than 128 PCM waveforms at once, so the whole GM Set cannot be loaded at once; the voice names in parentheses give recommended note range and "highest Note#" above which pitch no longer rises | (read: VLP-L p.3-5) |
| VLW-MA3 | 1.1.0 2004/8/19 (L) 2004/8/5 (N) | Chinese (Erhu, Yangqin, Zheng, Dizi, Pipa, Suona ... ), Japanese drums, India (Sitar, Sarangi, Santur, Tabla ... ) FM and PCM | Normal to 124, Drum to 125; FM 4-op files only in FM16 except ChineseDrumBank and JapaneseDrumBank; 128 PCM limit; sample SMFs with .sm3 files | (read: VLW-L p.4-5, p.10-11) |
| VLD-MA3 (N only) | 1.0.0 2004/9/1 | Decorator library; 5 categories: STANDARD, BRIGHT, BITTER (hard), REFLECT (spatial), CYBER (cyber digital); each GM voice in 5 variants named St-, Br-, Bi-, Re-, Cy- | FM16 only (4-op voices); 128 PCM limit; Normal 124 and Drum 125; written for MA-3 and MA-5 tools | (read: VLD p.4-7) |

Library parameter-file extension is .vm3 throughout (bank type files). Library docs also tell that library voices carry hold-effective EG and fixed Fs values (revision history) (read: VLP-L p.2).

### 3.6 PCM voice authoring guideline (end of waveform behaviour)

When there is no loop (loop point = loop end), the MA-3 hardware keeps reading the last waveform value, so after note off the value persists if XOF = 1 and SR = 0 (or long), or XOF = 0 and RR = 0 (or long); with many loud note-ons overlapping, distortion occurs and grows each time such a voice is played. Cure: make the wave level 0 at the loop end or shape the envelope so the sound has decayed before the loop end (read: GL-L p.26).

Table (loop end wave level and XOF/DR/SR/RR/SUS settings): one-shot or chopped wave with level 0 at loop end: any settings fine; level not 0 and XOF on with DR/SR not 0 and SUS off: may be a problem, adjust DR and SR so sound is gone before loop end; XOF off: use RR not 0 and short; sustaining waves with loop: no problem; decaying looped waves: no problem (read: GL-L p.26, Table 9).

OK-button checks (identical in L and N): 4 bit ADPCM 0 <= LP <= N-1, 1 <= EP <= N; 8 bit PCM 0 <= LP <= N-2, 0 <= EP <= N-1; LP > EP is an error; if LP = EP and a neighbouring sample (previous for ADPCM, next for PCM) has 16 bit height of 1000 or more, and (XOF = 1 and SR <= 1) or (XOF = 1 and DR = 0 and SL != 0) or (XOF = 0 and RR <= 1), it is an error (read: GL-L p.27; GL-N p.38).

### 3.7 Error and warning messages that reveal rules

| Message (short) | Rule revealed | Source |
|---|---|---|
| Can not import from SMF file. Can not assign 4-operator on GM1 mode | In FM32 mode no 4-op voices from bank 124 in the SMF | (read: UM-L p.77) |
| Can not import from file. Bank Number is different from selected bank | bank files go to their own MSB | (read: UM-L p.77) |
| Can not convert. DLL: RAM size overflow | 8176 byte limit | (read: UM-L p.77) |
| Can not save File. File path exceed 260byte | path length | (read: UM-L p.77) |
| Can not assure contents. Max Event Density must be under 1000bytes/s; Average must be under 500bytes/s | density limits | (read: UM-L p.77) |
| Can not save file. Mono mode is used and the maximum number of simultaneous notes is exceeded | polyphony counted with mono | (read: UM-L p.77) |
| Can not save file. 8bit PCM stream Audio exist | Stream must be ADPCM | (read: UM-L p.78) |
| Can not convert. Program Change is specified at the timing of sounding notes | no program change between note on and note off | (read: UM-L p.78) |
| PCM voice setting error: Invalid Loop point / End point; SR <= 1 and XOF; DR = 0, SL != 0 and XOF; RR <= 1 and XOF not checked | PCM loop and EG rules of 3.6 (also as "Can not close Voice Edit" variants) | (read: UM-L p.78, p.80) |
| Can not open sound file. Stereo sound file is not supported | PCM voice wave must be mono (Stream in UM too) | (read: UM-L p.79) |
| Sampling Frequency not supported (Must be over 4kHz / under 16kHz / under 48kHz) | Stream 4 to 16 kHz (ADPCM); PCM voice up to 48 kHz; min 4 kHz in voice edit | (read: UM-L p.79) |
| Can not close Voice Edit. Please load wave file or check 'RM' | PCM voice needs wave or ROM | (read: UM-L p.80) |
| Can not close Voice Edit. Please load basic waveform (N) | FM voice using WS 15/23/31 must have the waveform loaded | (read: UM-N p.80) |
| Can not clear. This basic waveform is used (N) | cannot clear a used user waveform | (read: UM-N p.80) |
| There are FM basic waves already. Do you overwrite assigned FM basic wave? (N) | user waveform slot overwrite confirmation | (read: UM-N p.82) |
| Can not open MIDI device. MIDI device is used another application (N) | tool uses a MIDI device during playback (the N manual lists errors and a COM port warning, i.e. a hardware MA-3 board path existed) | (read: UM-N p.79, p.81) |
| Automatically operated. The overlapping note was tied | overlapping notes in a channel are tied | (read: UM-L p.81) |
| Note Message (#115-127) is ignored | notes above 114 dropped | (read: UM-L p.81) |
| More than one Note messages found on the same duration in a mono mode channel. Only the last Note message will be accepted | mono-mode same-tick notes | (read: UM-L p.81) |
| FM voice setting error: Invalid wave style Setting - Set wave style '0' automatically (N) | repairs bad WS on load | (read: UM-N p.81) |
| Size of the Stream Data exceed the limit; Sampling fq exceed the limit | Stream data size limit exists but the number is not stated | (read: UM-L p.81) |
| Overwriting Voice List. Save the changed voice parameters? | shown when opening a voice file, doing Import from Bank Voice or opening Preference | (read: UM-L p.82) |
| Exit application. Unexpected problem is occurred | generic crash text | (read: UM-L p.80) |


## 3.5 ATS-MA5 SMAF edition (with HVTool)


### 3.1 Chip modes, polyphony and voice types (UM/INT/GL5 tables agree)

| Mode | AL | FM | PCM (WT) | Stream PCM | HV | Total | Source |
|---|---|---|---|---|---|---|---|
| MA-3 FM16 | no | 16 | 8 | 2 | no | 26 | (read: UM p.7; INT p.6) |
| MA-3 FM32 | no | 32 | 8 | 2 | no | 42 | (read: UM p.7; INT p.6) |
| MA-5 FM16, no AL | 0 | 16 | 16 | 2 | 1 | 35 | (read: UM p.7; GL5 p.7) |
| MA-5 FM32, no AL | 0 | 32 | 16 | 2 | 1 | 51 | (read: UM p.7; GL5 p.7) |
| MA-5 ALL64 | not usable | 32 | 32 | 0 | 0 | 64 | (read: UM p.7; GL5 p.7) |
| MA-5 FM16 with AL | 1 | 15 | 15 | 2 | 1 | 34 | (read: UM p.7; GL5 p.8) |
| MA-5 FM32 with AL | 1 | 31 | 15 | 2 | 1 | 50 | (read: UM p.7; GL5 p.8) |
| MA-5 ALL64 with AL | not usable | 32 | 32 | 0 | 0 | 64 | (read: UM p.7) |

- MA-3 guideline wording: FM32 = up to 32 2-op FM + 8 PCM (40); FM16 = 16 4-op + 8 PCM (24) (read: GL3 p.6). Stream not counted there.
- FM16 can use 4-op and 2-op; FM32 and ALL64 only 2-op (read: GL5 p.7).
- Overflow rule: the tool silences earlier notes in favour of later ones (read: GL5 p.7).
- PCM voice count per piece: "16 notes with FM16/FM32 and 32 notes with ALL64 (with a size limitation)" (read: UM p.7); INT p.6 says "16 in FM32 mode and 32 in ALL64". AL voices: at most 16 per piece (read: GL5 p.11).
- Default FM voices: FM16 mode presets are 4-op (type F4) for all normal voices; FM32 presets are 2-op (F2) (read: UM p.82-84; GL3 p.6). Drum bank presets mix PCM (P) and FM (F4/F2) (read: GL5 p.11; UM p.85-86).
- 64-voice mode: "FM32 tone + WT32 tone, 2-operator FM only; Stream PCM and AL not usable" (read: GL5 p.6).
- Velocity curve MA-5 = 40log (vel/127) dB, MA-3 = 20log, widening dynamic range (read: GL5 p.6, 10).
- Mono voice mode: AL and HV channels behave as mono (read: GL5 p.24).

### 3.2 Memory and file size limits

| Item | Value | Source |
|---|---|---|
| RAM (voice/wave memory) MA-3 | 8176 bytes total; exceeding gives error and the music cannot play | (read: UM p.21) |
| RAM MA-5 | 8192 bytes total | (read: UM p.21) |
| Warning blink threshold | 8176 (MA-3) / 8192 (MA-5); but conversion warning text says "over 8176" for MA-5 trial calc | (read: UM p.21, 93) |
| FM 2-op voice | 16 bytes | (read: UM p.21) |
| FM 4-op voice | 30 bytes | (read: UM p.21) |
| PCM voice parameters | 14 bytes | (read: UM p.21) |
| AL + FM2op / FM4op / PCM / Noise | 16 / 30 / 14 / 14 bytes | (read: UM p.21) |
| PCM waveform | size of data section (+1 if odd) per wave | (read: UM p.21) |
| FM user basic waveform | 2048 bytes per waveform | (read: UM p.21) |
| Stream PCM reserve | 0 / 1024 (1 voice) / 2048 (2 voices) bytes | (read: UM p.21; GL5 p.28) |
| Max SMAF file size | 256000 bytes | (read: UM p.89; GL3 p.31) |
| Max total length | 2,000,000 ms | (read: UM p.89) |
| Min total length | 20 ms (error if 20 ms or less) | (read: UM p.89; GL5 p.35) |
| Voices in Voice Assign Map | 128 | (read: UM p.47) |
| PCM waves per voice list | 128 ("Numbers of Wave Exceed 128", WaveID 127 is rejected as "127th wave") | (read: UM p.91) |
| HV scripts | 64 (IDs 0-63); HV extend voices 16; HV voice list 10 banks x 128 | (read: UM p.43, 53, 54) |
| Stream waves | 32 | (read: UM p.50) |
| Karaoke option data | 64 KB (error text 65533 bytes) | (read: UM p.40, 92) |
| Karaoke sections | 16 | (read: UM p.31) |
| HV-Script size | 2147483647 bytes in GL5; HVTool limit 30000 bytes; clause 100 bytes (105 with trailing bytes of a character/number); HV note spacing 100 ms | (read: GL5 p.30; HVT p.25) |
| HV playback time | 2097140 ms (HV Tool) | (read: HVT p.25) |
| Event density | average <= 500 bytes/s, max <= 1000 bytes/s; cannot save above | (read: GL5 p.32; UM p.25) |
| Stream PCM bytes/s | MA-5 12 kB/s; MA-3 8 kB/s (error text on p.89 says 8 K byte/s) | (read: UM p.26; GL5 p.29; GL3 p.27) |
| PCM voice pitch range | 1500 Hz to 48000 Hz playback frequency; above 48 kHz up to 96 kHz clipped to 48 kHz; above 96 kHz not guaranteed | (read: GL5 p.33) |
| Recommended Fs for PCM voices | 4125, 4500, ... steps of 375 Hz up to 48000 Hz (MA-3 guideline only; absent in GL5) | (read: GL3 p.29) |
| Wave read | mono up to 48 kHz; Fs outside 1500..48000 is auto-adjusted with warning | (read: UM p.71, 94) |
| Time base choices | 4 / 5 / 10 / 20 ms when converting to SMAF | (read: GL5 p.8; GL3 p.6) |
| Tempo range | 10 to 1000 (quarter notes/min), default 120 | (read: GL5 p.8) |
| Max AL voices | 16 | (read: UM p.92) |
| Notes | 0 to 114 valid; 115-127 dropped | (read: GL5 p.10; UM p.93) |
| Volume vs note | keep note at least 22 ms after a volume/pan/expression/master volume change | (read: GL5 p.32) |
| User event spacing | at least 100 ms | (read: GL5 p.27) |

### 3.3 Rate/level semantic ranges
LFO, KSL, DAM, DVB, FB values: PART 1.8.1. HV: PART 1.8.4. AL: PART 1.8.3. Recommended volumes: Channel Volume default 100, Expression default 127, Master volume default 100; guideline advises raising final master volume to the highest value that does not clip (read: GL5 p.14-15, 26).

### 3.4 Forbidden and recommended things (guideline)

| Item | Rule | Source |
|---|---|---|
| SMF format | 0 or 1 only | (read: GL5 p.7) |
| Note events | at least one required | (read: GL5 p.11) |
| Program change during sound | not accepted; place it when channel is silent | (read: GL5 p.11) |
| Same-note overlap in one channel | not guaranteed | (read: GL5 p.11) |
| Mono Mode | only before first note; no mid-song change | (read: GL5 p.20) |
| Simultaneous note-ons in mono/AL/HV channel | do not; last wins and level may be low | (read: GL5 p.35) |
| All Note Off in ALL64 | do not use | (read: GL5 p.35) |
| Hold with NoteOff same tick | avoid | (read: GL5 p.16) |
| Reset All Controllers | put before Start point | (read: GL5 p.19) |
| START/STOP | one pair, START at/before first note, STOP after last NoteOff; controllers before START are re-read on repeat | (read: GL5 p.22) |
| AL voice | use only on AL-designated channel; otherwise sounds unfiltered; Noise may be unexpected | (read: GL5 p.29) |
| AL / HV channel meta | at tick 0, before program change | (read: GL5 p.24) |
| PCM user waveform | with LP=EP (no loop), hardware holds the last value; avoid XOF=1 with SR=0 or XOF=0 with RR=0, or long decays with a non-zero last sample; set the wave level at loop end to 0 or end the envelope before the loop end | (read: GL5 p.34; GL3 p.30) |
| 8-bit stream waves | may be noisy; check by listening | (read: GL3 p.27) |
| Volume/Note spacing | 22 ms | (read: GL5 p.32) |
| HV notes | 100 ms apart; do not use S, L, W control strings in a long vowel; use full-width letters in control strings if possible | (read: GL5 p.30) |
| Vibration/LED | pick a rhythmic track | (read: GL5 p.32) |
| MIDI keyboard during playback (MA-3 board) | do not play; playback stops | (read: GL3 p.32) |

### 3.5 Stream PCM source formats

| Source | Allowed Fs | Stored as | Source |
|---|---|---|---|
| Mono 8-bit | 4 to 8 kHz (12 kHz in MA-5, as per parentheses) | 8-bit PCM | (read: UM p.51) |
| Mono 16-bit | 4 to 16 kHz (24 kHz parenthesis) | 4-bit ADPCM | (read: UM p.51) |
| Stereo 8-bit | 4 to (8 kHz) | 8-bit PCM | (read: UM p.51); SP-STM p.1 says 4 kHz to (6 kHz) |
| Stereo 16-bit | 4 to 8 kHz (12 kHz parenthesis) | 4-bit ADPCM | (read: UM p.51) |

Parentheses are described as "value in MA-5 mode" in SP-STM p.1. Error messages: Fs must be over 4 kHz (8-bit); under 8 kHz for mono 8-bit or stereo 4-bit; under 16 kHz for mono 4-bit; stereo 8-bit must be exactly 4 kHz; Voice Edit waves under 48 kHz (read: UM p.91). Bytes per second per wave: 4-bit mono Fs/2 kB/s; 8-bit mono Fs kB/s; 4-bit stereo Fs kB/s; 8-bit stereo 2xFs kB/s; sum of overlapping waves must not exceed 12 kB/s (MA-5) or 8 kB/s (MA-3) (read: GL5 p.29; UM p.26). Example in the manual: Fs 8 kHz ADPCM stereo plus Fs 6 kHz PCM mono = 14 kB/s, cannot save (read: GL5 p.29).

### 3.6 Voice and drum maps
- FM16 normal map: 128 GM-order names (GrandPno ... Gunshot), preset LSB 0 type F4, user banks LSB 1 to 9; entries 115-119, 122-127 have per-halftone cent offsets for pitched effects (50, 20, 5, 10 cent per halftone), treated as drum voices for key control (read: UM p.82-83). FM32 normal map same names type F2 (read: UM p.84).
- Drum map: notes 24 to 84 populated in the FM listing (Seq Click H, Brush Tap ... Bell Tree), types P (PCM) or F4; the manual's titles for 5.1.4, 5.1.6, 5.1.7 are duplicates and partly mislabelled (read: UM p.85-88).
- PCM drum waves in ROM: 7 (RM0 to RM6) (read: UM p.47, 71).
- Voice libraries listed in 1.10.

### 3.7 Errors and warnings that reveal rules (UM p.89-96)

| Message (shortened) | Rule revealed | Source |
|---|---|---|
| Can not convert. File size of SMAF out of range (256000) | size cap | (read: UM p.89) |
| Total Length out of range (2,000,000 msec) | length cap | (read: UM p.89) |
| File path exceed 260 byte; file name exceed 59 byte | path/name caps | (read: UM p.89) |
| Max Event Density must be under 1000; Average under 500 | density caps | (read: UM p.89) |
| Size of Stream PCM (total %u byte/s) out of range | stream bandwidth cap | (read: UM p.89) |
| DLL: Total length is less than 20 msec | min length | (read: UM p.89) |
| Program Change specified at the timing of sounding notes | no PC between NoteOn and NoteOff | (read: UM p.89) |
| HV Note interval of 100 ms is required on HV channel | HV spacing | (read: UM p.89) |
| PCM voice setting error: Invalid Loop point / End point; SR<=1 and XOF; DR=0, SL!=0 and XOF; RR<=1 and XOF not checked | PCM envelope sanity rules | (read: UM p.90) |
| Can not open MA1 (SMF) file | text misnames the format | (read: UM p.89) |
| Can not import from file. Bank Number is different from selected bank | bank files only import into same bank | (read: UM p.89) |
| Illegal chunk in SMAF; Code Type ignored; ATSig mismatches | container parsing rules | (read: UM p.93) |
| Note Number 115-127 not supported (ignored) | note range | (read: UM p.93) |
| Overlapping note was tied | overlapping same-note messages are tied on conversion | (read: UM p.93) |
| More than one Note on the same duration in a mono channel: only last accepted | mono rule | (read: UM p.93) |
| RAM size overflow / Can not assign sound file. RAM size exceeded | RAM cap | (read: UM p.91, 93) |
| Stereo sound file is not supported (Voice Edit) | PCM voices are mono only | (read: UM p.91) |
| Can not assign stereo sound file. Sound file already assigned; Over Wave ID (ID 1-31) | suggests a stereo wave occupies two consecutive slots although p.51 says it counts as one wave (inference; unresolved) | (read: UM p.91, 51) |
| Can not assign the 127th wave | WaveID 127 not allowed | (read: UM p.91) |
| Karaoke grading section adjusted automatically | | (read: UM p.93) |
| Can not paste voice parameter. 4 operators in GM1 mode | 4-op into FM32 refused | (read: UM p.92) |
| Can not close Voice Edit: load wave file or check RM / load basic waveform | OK blocked until valid | (read: UM p.92) |
| Can not close clear. Basic waveform is used | shared user wave | (read: UM p.92) |
| Maximum length of a segment in HV-Script must be under %u bytes (100) | clause cap | (read: UM p.92) |
| Can not convert HV-Script. Invalid file format | header must parse | (read: UM p.92) |
| Number of assigned voices exceeded 128 (HV check box off may cause it) | voice cap | (read: UM p.93) |
| Fs of PCM adjusted when under 1500 or over 48000 | | (read: UM p.94) |
| Upgrade/Downgrade firmware prompts; AS board not found; MA5_AT.ini not found; application already running | start-up | (read: UM p.90, 95) |
| Overwriting prompts for Voice List, Stream PCM Assign Map, HV Extend Voice Map, HV-Script Assign Map; delete confirmations | | (read: UM p.96) |

### 3.8 File types

| Extension | Meaning | Source |
|---|---|---|
| .mid | Standard MIDI File format 0/1; import, reload, export | (read: UM p.15) |
| .mmf | SMAF; MA-3 or MA-5 kind per mode | (read: UM p.15) |
| .vm3 / .vm5 | Voice file (all voices or one bank); MA-3 / MA-5 | (read: UM p.45-46) |
| .sm3 / .sm5 | Stream PCM file (set of up to 32 waves) | (read: UM p.52; SP-STM p.3) |
| .hvs | HV-Script text file | (read: UM p.56) |
| .hs5 | Multi HV-Script file (up to 64) | (read: UM p.55) |
| .hv5 | HV extend voice file (HV Tool also uses it for the 128-voice user voice file) | (read: UM p.46; HVT p.15-16) |
| .hvp | HV extension voice file in HV Tool Voice Assign List | (read: HVT p.14) |
| .txt | Word Library file (HV Tool) | (read: HVT p.18) |
| DVAChecker_result.txt | DVA checker output | (read: UM p.63) |
| MA5_AT.ini | tool settings | (read: UM p.90) |
| AIFF / WAVE | PCM and stream wave input | (read: UM p.51, 71) |

### 3.9 Shortcuts (read: UM p.97-98)
Ctrl+O Open; Ctrl+S Save; Ctrl+L Import SMF; Ctrl+R Reload SMF; Ctrl+C/V copy/paste; Ctrl+Z/Y undo/redo; Del deletes selected event; Esc cancels editing; Ctrl+F4 closes window; Ctrl+F6 or Tab switches window; Space start/stop; Alt+letter menus.

### 3.10 Guideline differences between GL3 (MA-3) and GL5 (MA-5)
| Topic | MA-3 | MA-5 | Source |
|---|---|---|---|
| Velocity curve | 20log | 40log | (read: GL5 p.6) |
| Stream wave bytes/s | 8 kB/s | 12 kB/s | (read: GL3 p.27; GL5 p.29) |
| Stream stereo | no | yes | (read: GL5 p.6) |
| Stream pair message | yes | not listed | (read: GL3 p.24) |
| AL, HV, 64-tone mode | no | yes | (read: GL5 p.6) |
| RAM | 8176 | 8192 | (read: UM p.21) |
| Poly mode on message | listed | not listed | (read: GL3 p.17) |
| Max file size 256000 | stated | not stated in GL5 (UM error says it applies) | (read: GL3 p.31; UM p.89) |
| Recommended Fs list | yes | no | (read: GL3 p.29) |
| Rehearsal marks / karaoke | yes | yes | (read: GL3 p.19-22) |

---


## 3.6 ATS-MA5 L, S and N editions


### 3.1 Capability tables from the guidelines (MA-5 chip)
Simultaneous sound generation. Text: "FM 16 mode can use a total of 34 voices, FM 32 mode 50, ALL64 mode 64" (read: L-GL p.6).
| Mode | FM synth | WT (PCM) synth | Stream | HV | Total | Source |
|---|---|---|---|---|---|---|
| FM16 (no AL) | 16 | 16 | 2 | - | 34 | (read: L-GL p.6) |
| FM32 (no AL) | 32 | 16 | 2 | - | 50 | (read: L-GL p.6) |
| ALL64 (no AL) | 32 | 32 | 0 | - | 64 | (read: L-GL p.6) |
| FM16 with AL channel | AL 1 + FM 15 | 15 | 2 | - | 33 | (read: L-GL p.7) |
| FM32 with AL channel | AL 1 + FM 31 | 15 | 2 | - | 49 | (read: L-GL p.7) |
| ALL64 with AL | cannot use AL | | | | 64 | (read: L-GL p.7) |
| N: FM16 (no AL) | 16 | 16 | 2 | 1 | 35 | (read: N-GL p.8) |
| N: FM32 (no AL) | 32 | 16 | 2 | 1 | 51 | (read: N-GL p.8) |
| N: FM16 with AL | 1 + 15 | 15 | 2 | 1 | 34 | (read: N-GL p.9) |
| N: FM32 with AL | 1 + 31 | 15 | 2 | 1 | 50 | (read: N-GL p.9) |
| SMAF variant MA-3 mode (comparison) | 16 / 32 | 8 | 2 | - | 26 / 42 | (read: SMAF-UM p.7) |
Rules: FM16 allows 4-op and 2-op voices; FM32 and ALL64 only 2-op (read: L-GL p.6). Overload: the tool silences the older notes (last-come priority). If any channel uses mono mode, authoring of a file exceeding the maximum is prohibited with error "over the maximum number of voices" (read: L-GL p.24). PCM synth "maximum 16 notes (FM16/FM32) or 32 notes (ALL64), with a size limitation" (read: L-UM p.6).

Voice types by voice kind (read: L-UM p.28, p.65):
| Kind | Detail |
|---|---|
| FM 2-op (F2), FM 4-op (F4), PCM (P) | Type column; 4-op only in FM16; 2-op in FM32; user slots marked "A" = F2/F4/P assignable |
| AL | filter (and LFO) added to FM, PCM or Noise; mono; 1 voice slot of the synth when used (see AL rows) |
| Noise | AL source |
| ROM drum waves | 7: Bass Drum, Snare Drum, Tom Tom, Hi-Hat Closed, Hi-Hat Open, Ride Cymbal, Crash Cymbal (read: L-UM p.70) |
| Stream PCM | 4-bit ADPCM, 32 waves, 2 voices |
| HV (N) | 1 voice, script driven speech synthesis, basic voices male/female, 8 formants, 16 extension voices in the map, 1280 in the list |
Default voice map: Melody = GM Level 1 conformity, 128 FM voices, bank MSB 124 LSB 0 (read: L-GL p.27). Default Drum1 = drum notes 24-84 with 21 PCM voices (Snare L/M/H, Bass Drum L/M/H, Floor Tom L/H, Hi-Hat Closed/Pedal/Open, Low/Mid L/Mid H/High Tom, Crash 1/2, Ride 1/2, Chinese, Splash) and the rest FM; Default Drum2 = all FM (read: L-GL p.28-29). In the printed Melody map, program numbers 115-127 marked *1 to *7 are treated as drum voices by key control with cent/halftone offsets (*1 50 cent, #69 = F#4; *2 50 cent, #69 = A2; *3 50 cent, #69 = C#4; *4 50 cent; *5 20 cent; *6 5 cent; *7 10 cent) (read: L-UM p.65). Which numbers carry which mark: 115 *1, 116 *2, 117 *3, 118 *4, 119 *4, 122 *5, 123 *6, 124 *7, 125 *7, 126 *6, 127 *5 (read: L-UM p.65).

### 3.2 Limits table (every number with its page)
| Item | Value | Source |
|---|---|---|
| Total RAM in the chip | 8192 bytes; tool errors above; conversion warning "RAM size overflow" tested against 8176 bytes | (read: L-UM p.17), (read: L-UM p.75) |
| RAM cost: FM 2-op voice | 16 bytes (AL+FM2op 16) | (read: L-UM p.17) |
| RAM cost: FM 4-op voice | 30 bytes (AL+FM4op 30) | same |
| RAM cost: PCM voice | 14 bytes (AL+PCM 14, AL+Noise 14) | same |
| RAM cost: PCM waveform | data bytes, +1 if odd | same |
| RAM cost: FM user base waveform | 2048 bytes each | same |
| RAM cost: Stream reserve | 0 / 1024 / 2048 bytes | same |
| Max file size | 256000 bytes ("Can not convert. File size of MLD is out of range (256000byte)"; MFi in N) | (read: L-UM p.71), (read: N-UM p.83) |
| File path | 260 bytes | (read: L-UM p.71) |
| File name (N) | 59 bytes without extension | (read: N-UM p.84) |
| Minimum total length | 20 ms ("Total length is less than 20(msec)", worded as after conversion to MFi) | (read: L-UM p.71) |
| Event density | max 1000 byte/s, average 500 byte/s; costs: note 6, CC 3, program change 2, pitch bend 3, SysEx data + 2 | (read: L-GL p.24), (read: L-UM p.20) |
| Voices per song | melody: 127 program change kinds; drum: 128 note kinds; Voice Assign Map 128 voices; file cannot be read if more (warning "Number of assigned voices is exceed 128. Can not output excess voices.") | (read: L-GL p.24), (read: L-UM p.33, p.75) |
| Wave IDs | Voice List 128 (message "Numbers of Wave Exceed 128"), Voice Assign Map 32 ("Number of Wave exceed 32") | (read: L-UM p.73) |
| AL voices | 16 | (read: L-UM p.74) |
| Stream PCM waves | 32, 2 simultaneous | (read: L-UM p.36) |
| Stream sampling | L/S: mono 4-24 kHz, stereo 4-12 kHz (table) but error texts say mono ADPCM must be under 16 kHz and Voice Edit PCM max 48 kHz; N table 4-16 kHz both | (read: L-UM p.37, p.73), (read: N-UM p.38) |
| PCM voice file Fs | L: up to 48 kHz; N: up to 16 kHz in text, errors at >48 kHz or <4 kHz, warning <1500 or >48000 | (read: L-UM p.56), (read: N-UM p.64, p.87, p.90) |
| Note ranges | normal 21-114; drum 13-91; stream 0-12 and 92-110 | (read: L-GL p.9) |
| Tempo | 20-255; default 120 | (read: L-GL p.7) |
| Time base | 48 fixed | (read: L-GL p.7) |
| Tracks | 4 tracks, 4 channels each; no empty leading track | (read: L-GL p.6) |
| Pitch bend sensitivity | 0-24 semitones, default 2 | (read: L-GL p.14) |
| Key control range | +12 to -12 (normal channels only) | (read: L-UM p.16) |
| Tempo control | 70-130 % | (read: L-UM p.16) |
| Velocity Change rate | 50-200 % | (read: L-UM p.40) |
| Transpose | +12 to -12 | (read: L-UM p.42) |
| Title | 50 half-width; Date Created 8; Information 255; Management info 255 | (read: L-UM p.41) |
| Panpot (voice) | 0-31 | (read: L-UM p.50) |
| Volume timing | no note within 22 ms after a volume/pan/expression/master/stream-pan message (tick = tempo * ms * division / 60000; example 160 BPM, division 480 -> 28 ticks); a song that fades in must not start a note at time 0 with low volume; also first note after Start Point | (read: L-GL p.23), (read: N-GL p.26) |
| Mono / AL simultaneity | notes within 1.5 ms treated as simultaneous: last one kept | (read: L-GL p.15, p.23) |
| Hold1 | damper-on at least 10 ms before note-off | (read: L-GL p.13) |
| HV (N) | script IDs 0-63; 16 extension voices; 1280 list voices; segment 100 bytes; note spacing 100 ms | (read: N-UM p.41-47, p.84, p.89) |
| MFi/Multi playback | see 3.4 | (read: N-MFi p.4-7) |

Disagreements inside or between the documents (kept as written):
- L-GL p.12 says Pan is invalid for stream/drum notes 0-12 and 92-110; N-GL p.15 says valid. (read: L-GL p.12), (read: N-GL p.15)
- Stream PCM sampling: table 4-24 kHz mono (L/S p.37, p.38) versus error text "Must be under 16k Hz" (L p.73) versus N table 4-16 kHz.
- PCM voice file: L-UM p.56 "up to 48 kHz"; N-UM p.64-65 "up to 16 kHz" while N-UM p.87 still has the 48 kHz error.
- RAM: 8192 (UM) vs 8176 (conversion warning).
- Voice bank table (L-UM p.46) vs text (p.34) for drum preset bank: see 1.6.
- N HV support: UM p.56 table HV only for N900; GL p.7 and p.5 say "N900 / N506 mode" support HV.
- Drum2 exclusive group "Key#81, #81" typo in L-GL p.29 vs "#80, #81" in Drum1.
- L-UM p.12 describes File>New as creating "SMAF"; the file is MLD.
- S-UM p.43 mentions "HV channel" although no HV controls exist in S (leftover).
- Pitch Bend: channel number printed "0 to 16 (0H to FH)", a typo for 0 to 15 (read: L-GL p.17).
- Note Off key range: L-GL p.9 "0 to 127 (0H to 72H)", N-GL p.11 "0 to 114".
- DT 5-7: L-UM p.51 says upward; N-UM p.60 says downward.
- PCM AR reference level: -48 dB (L-UM p.56) vs -96 dB (N-UM p.65).

### 3.3 Recommended and forbidden things (guideline sections)
Recommended: Format 0 SMF; start on MIDI channel 1; insert program change right after the bank select at every channel head; set Master Volume; use Q00/Q0F pair or none; use AL voices only on the AL channel and design for mono; keep fades off time 0; set pairs of loop/end points near zero crossings with balanced positive and negative values; verify on a real handset; set stream count to 0 when no stream is used; use channel with sparse notes for vibration/LED; for one-shot PCM use EG: AR=15, DR=0, SL=0, SR=0, RR=15, XOF=0 and set note-off at wave end; end waves with zeros (two zeros for 8-bit, eight for 4-bit ADPCM) and fade out; check consecutive sample magnitudes under 1000 at the loop point (read: L-GL p.6-26).
Forbidden or not guaranteed: SMF not following the guideline; events outside Table 4; bank/program outside the voice map; overlapping same note on one channel; simultaneous notes in mono mode (1.5 ms); program change during sounding notes (error); Mono-On or Poly-On during a note; cue point during a note; AL on a non-AL channel (unfiltered sound, Noise may be unexpected); AL-channel setting after time 0; two AL or HV settings (first wins); EG settings that never close in one-shot: XOF=1 with SR<=1, XOF=1 with DR=0 and SL!=0, XOF=0 with RR<=1 (these are also hard errors on save/close); Hold1 with the same DC issue; preset (handset) voices in N (prohibited by N-GL p.7).

### 3.4 MFi/Multi playback constraints (N-MFi, version 1.3.0, 2003-10-03)
MFi/Multi = two MFi Ver 3.1 files played together (BGM plus effects). Halved resources (read: N-MFi p.4-7):
| Item | Constraint |
|---|---|
| MIDI channels | 1-8; move the drum channel from 10 and mark it with Bank MSB 123 at the channel head |
| Voice banks | melody MSB 122, LSB 0-2 (default, user, user), program 0-127; drum MSB 123, program 0-2 (Drum1, Drum2, User) |
| LSI RAM | 2560 bytes (FM 2-op 16, 4-op 30, WT voice 14, WT wave data size (+1 if odd); stream waves not counted) |
| Stream wave ID | 1-16 (keys 0-12 and 92-94 usable; 95-110 not guaranteed); reserve 1 or 2; more than 2 concurrent streams across the two files cuts the earlier |
| WT wave ID | 0-15 |
| FM mode | FM16 only |
| LED / motor sync | not available |
| AL | not usable; AL channel designation ignored |
| Processing period | 20 ms; notes of 20 ms or less may not sound; make the loop join smooth |
| Start/end position | ignored; do not insert |
| Stereo stream, HV | not usable |

### 3.5 Voice libraries
| Library | Content | Facts | Source |
|---|---|---|---|
| VLA-MA5 v1.2.0 (2003/12/25) | AL voices, 4-op and 2-op sets: Lead, Bass, Synth-SEQ, FX, Noise, RomDrums, GM (07), Lead2-Bass2, Synth2-SEQ2, FX2, PCM, Lead3, Lead3LFO, Bass3, Bass3LFO; sample mp3 per file | vm5 files: 4op_Bank 01-15 (15 files), 2op_Bank 01-06, 11-15; import all into Normal Bank 124; *_4op.vm5 only in FM16 mode; 05, 06, 11, 14, 15 identical in both banks. Suffix letters on 2-op Lead3/Bass3 names: A attack slow, Q resonance strong, R release long, L LFO set (each base voice has 8 variants of A, Q, R combinations) | (read: VLA-e p.2, p.25-26, p.29) |
| VLP-MA5 v1.0.1 (2003/7/16) | PCM drum kits Standard 2, Power, Electric, Analog, Jazz, Brush, Orchestra, as 4-op and 2-op sets; All files (4op_AllBank.vm5, 2op_AllBank.vm5) and bank files; samples as .mld; a per-voice RAM size table in bytes (page 5; the text extraction loses the name-to-size pairing, so I give no single values) | all-voice type vs bank-unit type | (read: VLP-e p.3-6) |
| VLH-MA5(J) v1.0.0 (2003/7/17) | Japanese HV voices in 4 .hv5 files: 01 Def_Man (41 voices, first 16 marked * = HV default voices equal to the 16 voices selectable by program change "k"), 02 WomanChildSinger, 03 MonsterAnimal, 04 RobotSynth; each voice has a sample .hvs; table columns pitch (cent or fixed Hz) and dict (m or w) | load .hv5 in HVTOOL User Voice List or the tool's Voice List; Prosodic Volume Enable is on for all voices | (read: VLH-j p.3-6) |
Other libraries (VLF-MA3 FM, VLP-MA3 PCM, VLW-MA3 ethnic, VLD-MA3 decorator) are named in the INT guides but their documents are not in the folders assigned to me (read: L-INT p.6), (read: N-INT p.8).
VLA-MA5 note on technique: the manual explains the addition method (FM), the subtraction method (filter on rich waveforms) and both (read: VLA-e p.27).

### 3.6 Error, warning and confirmation messages that reveal rules (L-UM p.71-76; N-UM p.83-93)
| Message (shortened) | Rule revealed |
|---|---|
| Can not open MA1(SMF) file. Illegal file format | file extension or format unsupported |
| Can not open MLD file. Can not open MLD Phrase L2 in L1 mode | files of a higher phrase level cannot be opened in L1 mode |
| Can not convert. File size of MLD is out of range (256000byte) | size limit |
| Can not save File. File path exceed 260byte | path limit; N adds name limit 59 bytes |
| Can not assure contents. Max/Average Event Density | 1000 / 500 byte/s |
| Can not convert. Total length is less than 20 ms | minimum length |
| Can not convert. Program Change is specified at the timing of sounding notes | no PC between note on and off |
| PCM voice setting error: Invalid Loop point / End point / SR<=1 and XOF / DR=0, SL!=0 and XOF / RR<=1 and XOF not checked | PCM EG and loop rules; same at Voice Edit close |
| Can not export to M5N. RAM size overflow | RAM |
| Can not assign sound file. RAM size overflow (total %u byte) | RAM at assignment |
| Can not open sound file. Stereo sound file is not supported | stereo wave not allowed in Voice Edit PCM |
| Sampling Frequency not supported (over 4k / under 16k / must be 4k / under 48k) | wave limits |
| Can not assign stereo sound file. Sound file already assigned / Over Wave ID (ID 1-31) | stereo uses two consecutive IDs |
| Can not paste voice parameter. Can not assign 4 operator on GM1 mode | 4-op voices cannot be pasted in a 2-op mode |
| Can not close Voice Edit. Please load wave file or check RM / load basic waveform / invalid LP or EP / EG settings | Voice Edit OK validates |
| Can not check AL enable. Number of AL voice exceed 16 | AL voice count |
| Note Number (115-127) in MLD is not supported. Note Message ignored | note range |
| More than one Note messages found on the same duration in a mono mode channel. Only the last Note message will be accepted | mono filter |
| FM voice setting error: Invalid wave style Setting. Set wave style 0 automatically | auto repair |
| Size of the Stream Data exceed the limit / Sampling fq exceed the limit | stream size and rate warnings |
| Can not assure of contents. HV Note interval of 100(ms) is required (N) | HV spacing |
| The Maximum length of a segment in HV-Script must be under 100 bytes (N); HV-Script header missing: can not convert | HV rules |
| Can not open MIDI device. MIDI device is used another application (N) | tool uses a MIDI device for auditioning; "System has been changed to use COM%d" shows a serial connection fallback |
| Sampling Frequency and Loop/End Point is adjusted automatically; AL Noise Voice is changed into Preset Voice | .vm3 export compatibility down-conversion |
| Send Bank Voice Message? (total 128 voice) / (total 79 voice, Note 13-91) | bank = 128 normal programs or 79 drum notes (13 to 91) |


## 3.7 ATS-MA7 SMAF / SMF Multi edition


### 3.1 Chip and content capacities
| Item | Value | Source |
|---|---|---|
| Tone generation mode | only "Normal": 32 (FM) + 32 (PCM) + 2 (Audio) + 1 (HV) (the doc calls this tone generation mode; reading as simultaneous voice slots is an inference). Earlier text about 128 voices deleted | (read: UM160e p.8; GL-SMAF p.8, p.4) |
| Voice allocation | DVA dynamic voice allocation over all parts | (read: GL-SMAF p.33) |
| MIDI channels | 16 channels plus 16 Audio tracks; up to 2 audio tracks sound at once | (read: GL-SMAF p.10) |
| Voice types | FM 2-operator (F2), FM 4-operator (F4), PCM (P); ROM voices (mix of FM and PCM); algorithms 0 to 7 | (read: UM160e p.29, p.57; GL-SMAF p.34) |
| PCM multi-bank | up to 5 key blocks per voice; up to 8 multi-bank voices per content | (read: UM160e p.7; GL-SMAF p.8) |
| New in MA-7 versus MA-5 | SFX1/SFX2, 3D effect, fine/coarse tune (master and channel), PCM multi-bank and Pitch EG; Filter in all voices; Freq-fix in all FM voices; better operator EG, amplitude EG and pitch bend resolution | (read: UM160e p.7-8) |
| Deleted versus MA-5 | filter-channel designation; audio reserve setting (audio memory no longer shared with voice parameters) | (read: UM160e p.8; GL-SMAF p.9) |
| Wave library | Wave ID 0 to 127; ROM waves RM0 to RM28 (29 waves, appendix p.93); FM basic waveforms WS15/WS23/WS31 are 16-bit PCM listed | (read: UM160e p.32, p.45, p.47, p.93) |
| Voice RAM | 16,382 bytes for voice parameters and waveforms; shared waveform counted once; FM basic waveform registration 2048 per waveform; PCM data size (odd sizes +1 byte). Per-voice parameter bytes printed in the table: 22, 38 (2-op FM), 42, 58 (4-op FM), 14, 40, 30, 40 (PCM without/with PEG); the row mapping was lost in the text layer | (read: UM160e p.22) |
| Total RAM display | RS[B]; exceed gives an error; playback and file saving disabled | (read: UM160e p.22) |
| Time base | fixed 4 ms when converting to SMAF | (read: UM160e p.9) |
| Total length | 20 ms to 2000 s | (read: GL-SMAF p.52) |
| SMAF size | max to evaluate with tool: 2 MB (printed "2 Bytes", evident typo); above 2 MB not normally playable | (read: GL-SMAF p.52) |
| Event density | Average Density 500 B/s, Max 1000 B/s; blink red and block saving as SMAF. Sizes: Note event 6, Control Change 3, Program Change 2, Pitch Bend 3, sysex data size + 2 bytes. Unit time selectable 0.1 to 2.0 s. GL table lists NoteOn 3 + NoteOff 3 | (read: UM160e p.23; GL-SMAF p.52) |
| Events per file | one Text, one Copyright, one Channel Status, one HV Channel, one 3D Initial Path, one Karaoke Guide Channel event, all on the setup measure; one Start and one Stop cue; one user event active at once | (read: GL-SMAF p.35-39, p.41) |
| Sysex length | very long (about 1 kbyte) exclusive messages break the Virtual MIDI Device; avoid | (read: GL-SMAF p.53) |
| Tempo | valid Set Tempo 5BH 8DH 80H (UM: quarter note 10; GL: "4") to 00H EAH 60H (quarter note 1000); default 120; tempo change allowed. 5B8D80h = 6,000,000 us which is 10 bpm (my calculation) | (read: UM160e p.9; GL-SMAF p.10) |
| Playback frequency of emulator | 48, 44.1, 32, 22.05 kHz | (read: UM160e p.20) |
| Karaoke | 16 scoring sections (P0 to Pf), non-overlapping; option data 1 to 65533 bytes | (read: GL-SMAF p.39; UM160e p.54) |
| HV | 1 HV track per content; 64 scripts per content (IDs 0..63); library 640; clause max 100 bytes (up to 105 with trailing bytes); script max 2147483647 bytes; HV notes at least 100 ms apart; default voices K0 to K15 | (read: GL-SMAF p.49; UM160e p.35, p.52; HV-GL100e p.14) |
| 3D | 4 virtual sound generators; 64 library patterns; 256 points per ID; position update every 20 ms; min 20 ms between position changes of same source | (read: UM160e p.36, p.68; GL-SMAF p.42, p.47) |
| Effects | 2 effectors; 32 params per SFX (IDs 0 to 31 SFX1, 64 to 95 SFX2); 9 user effect slots per row in library | (read: GL-SMAF p.42; UM160e p.37) |
| User event | 0 to 15 | (read: GL-SMAF p.41) |
| Track View/Tr.Status | 32 tracks | (read: UM160e p.53) |

### 3.2 MIDI value tables
| Message | Range, initial value, formula | Source |
|---|---|---|
| Note number | Normal 0 to 114; Drum voices 13 to 91; Audio 0 to 12 and 92 to 110; HV 0 to 63; 115 and above deleted | (read: GL-SMAF p.22) |
| Velocity | 0 = off; Vol[dB] = 40 log(vv/127); vv=1 mute | (read: GL-SMAF p.22) |
| Bank Select | Initial: ch10 MSB125 LSB0, others MSB124 LSB1 | (read: GL-SMAF p.24) |
| Modulation | initial 0; depth multiplier 0 off, 1 to 31 x1, 32 to 63 x2, 64 to 95 x4, 96 to 127 x8 of voice vibrato depth; not on Audio and HV | (read: GL-SMAF p.26) |
| Channel Volume | initial 100; 40 log(vv/127), 0 = mute; not Audio | (read: GL-SMAF p.26) |
| Panpot | initial 64; L = 20 log cos(pi/2 vv/127), R = 20 log sin(...); 127 mutes L, 0 mutes R | (read: GL-SMAF p.27) |
| Expression | initial 127 | (read: GL-SMAF p.27) |
| Hold1 | 0..63 off, 64..127 on; initial off; not Audio, HV | (read: GL-SMAF p.27) |
| Filter Resonance | initial 64 relative; effective -3 to 20.25 dB | (read: GL-SMAF p.28) |
| Filter Brightness | initial 64 relative; effective cutoff 8 to 8184 | (read: GL-SMAF p.28) |
| 3D Path CC79 (4FH) | 0 = LR, 2..5 = 3D#0..#3; others become 0; changing during a note mutes that note | (read: GL-SMAF p.28) |
| Dry / Reverb / Chorus send | initial 127 / 40 / 0; % = vv/127 x 100; Dry also governs binaural output | (read: GL-SMAF p.29) |
| RPN | 0/0 pitch bend sensitivity (data 0..24 semitones, default 2, LSB ignored), 0/1 fine tune (100/8192 cent, 40H/00H centre), 0/2 coarse tune (100 cent steps, -64..+63, 40H centre); initial RPN 127/127 | (read: GL-SMAF p.30-31) |
| Combined pitch | Pitch Bend + Fine + Coarse + Master Fine + Master Coarse limited to +-3 octaves | (read: GL-SMAF p.31) |
| Mono Mode On | only before the first note of the channel; notes then slur; retrigger when voice stolen by DVA | (read: GL-SMAF p.33) |
| Reset All Controller | resets modulation 0, expression 127, hold 0, RPN null, pitch bend centre, key velocity 64; place before Start Point | (read: GL-SMAF p.32) |
| Master Volume | sysex 7F 7F 04 01 ll hh; ll ignored; 40 log10(hh/127); initial 100 | (read: GL-SMAF p.40) |
| Master tune | fine: ... 04 03 ll mm; coarse: ... 04 04 00 vv; initial 40H centre | (read: GL-SMAF p.40) |
| Setup order | place volume/pan changes not at the same time as a note (noise or lost attack); leave gap | (read: GL-SMAF p.51) |

### 3.3 Audio (stream) rate limits (read: UM160e p.50; GL-SMAF p.50)
| Type | Fs allowed | Byte/s formula (GL) |
|---|---|---|
| 4-bit ADPCM mono | 4000 to 48000 Hz | Fs/2 |
| 8-bit PCM mono | 4000 to 24000 Hz | Fs |
| 16-bit PCM mono | 4000 to 12000 Hz | Fs x 2 |
| 4-bit ADPCM stereo | 4000 to 24000 Hz | Fs |
| 8-bit PCM stereo | 4000 to 12000 Hz | Fs x 2 |
| 16-bit PCM stereo | 4000 to 6000 Hz | Fs x 4 |
Total of overlapping audio must stay at or under 24 kB/s. Example in GL: 14 kHz 4-bit ADPCM stereo (14 kB/s) overlapping 12 kHz 8-bit mono (12 kB/s) is 26 kB/s and cannot be saved. Out-of-range files are an error, unplayable and disabled for registration.

### 3.4 3D value ranges (read: UM160e p.70; GL-SMAF p.42, p.48)
| Parameter | Range | Step | Default |
|---|---|---|---|
| Distance | 0 to 12.75 m (0 to 12750 mm) | 0.05 m | 1.00 m |
| Azimuth | -180 to 177 deg | 3 deg | 0 |
| Elevation | -90 to 90 deg | 3 deg | 0 |
| X, Y, Z (Cartesian) | -12.75 to 12.75 m | 0.05 m | X 0, Y 0, Z 1.00 |
| ID | 0 to 3 | | |
| Time (CSV) | Meas 1..99999, Beat 1..99999, Tick 0..99999; Division 12 to 960 | | |
| Time signature (CSV) | upper 1 to 64, lower 2/4/8/16/32 | | |
3D Movement sysex: distance mm = D0 x 2097152 + D1 x 16384 + D2 x 128 + D3 (each 0..127), listener is 1000; Azm effective 4..124 with angle = (Azm-64) x 3; Elv effective 34..94 with angle = (Elv-64) x 3; T0..T3 movement time always interpreted as 0 and set by the tool from the interval to the last event; movement is straight; initial D 1000 mm, Azm 64, Elv 64 (read: GL-SMAF p.42). CSV format: line 1 division; line 2 header "3D ID,Meas,Beat,Tick,Distance,Azimuth,Elevation,TimeSig."; comma delimiters; ASCII; minus allowed; distance rounded to 50 mm, angles to 3 deg; 4/4 assumed on first measure; time signature between measures moves to next measure (read: GL-SMAF p.48).

### 3.5 Recommended values, forbidden and recommended practice
| Item | Statement | Source |
|---|---|---|
| Setup | all setup messages before Start Point; Start Point priority over setup measure definition | (read: GL-SMAF p.10, p.35) |
| Same note same time | two notes of same note number at once lag and may drop level | (read: GL-SMAF p.22) |
| PCM loop end residue | waveform level at loop end should be 0, or envelope must reach silence before loop end; Table 9: one-shot with 0 level free; one-shot non-zero level needs XOF off, RR non-zero (short) or DR/SR non-zero; continuous loop OK with SR 0 and RR non-zero; decay with loop OK | (read: GL-SMAF p.45) |
| FM waveforms | basic waveform numbers 1, 2, 3, 5, 9, 10, 11, 13, 14, 17, 18, 19, 21, 22, 25, 26, 27, 29, 30 are positive-only: distortion/noise if used heavily | (read: GL-SMAF p.46) |
| Filter EG | low cutoff or strong resonance leaves DC after NoteOff; rate must be 31 for adjacent equal levels | (read: GL-SMAF p.46) |
| Pitch EG (PCM) | rate must be 0 for adjacent equal levels | (read: GL-SMAF p.46) |
| SFX change | set relevant send level to 0 before the change, insert change message 50 ms later, no sound for 50 ms after; at least 20 ms between SFX changes of the same block and 20 ms from start/end point | (read: GL-SMAF p.46) |
| 3D | mute notes before path change; reserve resources via 3D Initial Path message at head, otherwise LR is used; at least 20 ms between position events of same source; pre-3D'd audio must not go through 3D or LR path, use Binaural | (read: GL-SMAF p.7, p.47) |
| ATS-MA7-SMAF emulation | 3D movement is simulated by panpot and volume to cut load; check on a phone | (read: GL-SMAF p.49) |
| Audio and send levels | send level or SFX change during audio notes triggers warning text "Guideline violation. - Send level exists during audio note." and "Guideline violation. - Effect setting change exists during audio note." | (read: GL-SMAF p.51) |
| HV | warning when HV Note-On spacing under 100 ms; warning when a clause exceeds 101 bytes; do not use S, L, W during long-vowel marks; alphabet in control sequences full-width | (read: GL-SMAF p.49) |
| Key Control | KC status OFF for channels where MSB is only 125 then Program Change, or channel 10 without MSB 124/122, or channels with no notes (recognised as Drum or Stream PCM); else unspecified | (read: GL-SMAF p.52) |
| Default sends | Reverb default 40 makes SFX1 audible by default; Chorus default 0 means SFX2 inaudible until set | (read: GL-SMAF p.14) |
| Real-device check | repeated advice to verify sound on real handsets (event density, audio NoteOff, vibration, LED) | (read: GL-SMAF p.43, p.50-52) |
| SMF GL (RAM) | RAM reserved in 4 kbyte units: 5 kB file reserves 8 kB, 2 kB reserves 4 kB, 4 kB reserves 4 kB, so 16 kB may not be fully usable | (read: GL-SMF p.34) |
| SMF GL GM reset | do not put GM System ON/OFF in the music; volume may differ from sequencer; after GM1 ON: MaxGain 76 (-9 dB), MasterVolume 127, bank 0x79/0x00 (non drum) and 0x78/0x00 (drum) as printed, Poly on, volume 100, pan 64 etc. | (read: GL-SMF p.29) |

### 3.6 Voice list facts (read: UM160e p.91-93)
GM Level 1 Normal Voice Map, MSB 124: 128 programs per bank. LSB 0 table: mostly F4 (FM 4-op); ROM type for GrandPno, BritePno, Trem.Str, Strings1, Strings2, MelodTom; RAM for Pizz.Str, Timpani, Orch.Hit, WoodBlok, Syn.Drum; "Noise" for Seashore, Helicptr, Applause. The second table (printed "LSB 10", ROM map) shows the same programs with those RAM entries as F4. Drum map (MSB 125, PC 1 and PC 10 "Standard Kit") notes 24 to 84, types F4 or ROM; Castanet (30) RAM or WT, Wood Block H/L (76, 77) RAM or F4. ROM Wave Map 0 to 28: Kick, Snare, TOM, Hi-Hat Closed, Hi-Hat Open, Ride, Crash, Open Rim Shot, Closed Rim Shot, Snare Roll, Hand Clap, Tambourine, Cowbell, Vibraslap, Bongo, Conga Mute, Conga Open, Timbale, Guiro, Cuica Mute, Cuica Open, Shaker, Piano C2, Piano E3, Piano G4, Piano E5, Strings G2, Strings G4, Strings C5. Revision 1.6.0 changed the ROM type of drum No.30 Castanet (read: UM160e p.6).


## 3.8 ATS-MA7 MFi edition and MCP-MA7


The MFi documents give no per-chip comparison table (only MA-7). The GL130 is the only guideline for this variant. "No value in documents" means I searched UM130, GL130 and MCP texts and found none (grep for KB, kbyte, file size, DoCoMo, i-mode).

### 3.1 MA-7 sound engine as used by the MFi variant

| item | value | source |
|---|---|---|
| Chip | Yamaha MA-7 mobile sound LSI | (read: GL130 p.6) |
| Simultaneous voices | FM 32 (regardless of operator count), PCM 32, Audio 2, HV 1; UM130 writes it as "32(FM)+32(PCM)+2(audio)+1(HV)" | (read: GL130 p.8; UM130 p.9) |
| Old FM16 / FM32 sounding modes | abolished; only the Normal mode remains | (read: GL130 p.8; UM130 p.9) |
| MIDI channels | 16 (plus 16 audio tracks); internal 33 tracks | (read: UM130 p.10) |
| Audio streams at once | max 2; a third cuts the earliest (same limit as MA-5 and earlier) | (read: GL130 p.9, p.36; UM130 p.9) |
| Voice types | 4-operator FM, 2-operator FM, PCM (with optional pitch EG), PCM multi-bank (5 key blocks), ROM waves, HV voice, audio | (read: UM130 p.8, p.29, p.59) |
| FM algorithms | 0 to 7: 0 and 1 are 2-operator, 2 to 7 are 4-operator | (read: UM130 p.55) |
| FM features | filter EG on all voices, frequency fix on all voices, finer operator EG resolution | (read: UM130 p.9; GL130 p.8) |
| PCM features | amplitude EG finer, pitch bend finer, filter on all voices, pitch EG, multi-bank (max 8 multi-bank voices per content) | (read: UM130 p.8-9; GL130 p.7) |
| Effects | two effect blocks per content (SFX1 reverb type, SFX2 chorus/variation type), series or parallel, switchable during the song; per channel sends Dry/Reverb/Chorus | (read: GL130 p.7; UM130 p.8) |
| SFX parameter sets addressable | SFX1 Param 0..31, SFX2 Param 0..31 (IDs 0..31 and 64..95) | (read: GL130 p.29) |
| 3D | 4 virtual sources per content; per channel route LR (wide stereo), ID0..3, binaural (audio only, no 3D, no wide); route changes mid-song allowed but resources must be reserved at song start | (read: UM130 p.8; GL130 p.7, p.34) |
| 3D update rate | position updated every 20 ms; linear movement | (read: GL130 p.28) |
| Tuning | master fine, master coarse, per channel fine and coarse; sum with pitch bend limited to +/-2400 cent | (read: GL130 p.20-22) |
| Timebase | fixed 4 msec when converted to MFi | (read: UM130 p.10) |
| Division of imported SMF | shown in Track View bar in ticks; 3D CSV division range 12 to 960 | (read: UM130 p.39; GL130 p.34) |
| Pitch bend sensitivity | 0 to 24 semitones; default 2 semitones (200 cent) | (read: GL130 p.20, p.22) |
| Playback rates in emulator | 48, 44.1, 32, 22.05 kHz | (read: UM130 p.20) |

### 3.2 Memory and size limits

| limit | value | what happens | source |
|---|---|---|---|
| Voice RAM | 16,382 Byte total for the content (MA-7 chip RAM) | over limit: error, no playback, no file save | (read: UM130 p.22; GL130 p.37) |
| RAM accounting | tool sums sizes per voice: FM and PCM parameter sizes listed in the manual (extracted table: 22, 38, 42, 58 for FM entries; PCM entries 14, 40, 30, 40 with/without pitch EG); waveform data size added once per distinct wave (odd sizes +1 byte); FM basic wave 2048 per wave; the PCM multi-bank counts each element as one voice; sharing of the same wave among voices counted once | (read: UM130 p.22) |
| Reading of the parameter table | the text extraction loses the row labels; I cannot say which FM row is with or without filter; the PCM rows read "PEG なし 14", "PEG あり 40", "PEG なし 30", "PEG あり 40" (extraction order, ambiguous) | (read: UM130 p.22) |
| Per-voice TS column | shown per voice, ignoring wave sharing | (read: UM130 p.47) |
| Voices registered in contents list | up to 128 shown | (read: UM130 p.46) |
| Multi-bank PCM voices | 8 per content, 5 blocks each | (read: GL130 p.7) |
| Voice wave IDs | user 0 to 127; ROM RM0 to RM28 (29 ROM waves); FM basic waves WS15, WS23, WS31 | (read: UM130 p.32, p.47; GL130 p.39) |
| Audio waves | up to 32 (Audio ID equals note number 0..12, 92..110 = 32 notes) | (read: UM130 p.33, p.49) |
| Audio sampling rate | 4-bit ADPCM mono and stereo, 4000 to 16000 Hz; out of range cannot be registered (error); higher rate raises playback load | (read: UM130 p.50; GL130 p.36) |
| Voice wave type | 4-bit ADPCM, 8-bit PCM, 16-bit PCM | (read: UM130 p.32) |
| Voice CSV export | refused if total size over 4096 bytes or WS15/23/31 used | (read: UM130 p.30) |
| HV-Script | one phrase (between phrase delimiters) max 100 bytes; warn at 101 or more; up to 105 allowed if the 100th byte starts a double-byte symbol or a symbol with number; total script limit 2147483647 bytes; 64 IDs per content (0..63), 640 in library (10 banks) | (read: GL130 p.35-36; UM130 p.35, p.51) |
| HV note spacing | at least 100 ms between different HV note-ons | (read: GL130 p.35) |
| 3D | 4 sources, 256 points per ID, 64 library patterns, CSV division 12..960, Meas 1..99999, Tick 0..99999 | (read: UM130 p.36, p.66; GL130 p.34-35) |
| Event density | average 500 Byte/s, instantaneous max 1000 Byte/s; save refused | (read: UM130 p.23; GL130 p.37) |
| Total length | must exceed 20 ms | (read: GL130 p.37) |
| Exclusive length | ~1 kbyte exclusive can break the Virtual MIDI Device; avoid | (read: GL130 p.37) |
| MFi file size cap | no value in documents; SZ readout only | (read: UM130 p.24) |
| Layouts | 5 window layouts A to E | (read: UM130 p.17) |
| Loops | 4 loop IDs, count 00..15 (00 infinite) | (read: GL130 p.23) |
| User events | 0 to 15 | (read: GL130 p.28) |

### 3.3 Defaults and ranges (control values)

| control | default | range | source |
|---|---|---|---|
| Bank select MSB | 0 (ch10: 125) | 0..127 (use 124 or 125) | (read: GL130 p.13) |
| Modulation | 0 | 0..127 | (read: GL130 p.13) |
| Channel volume | 100 | 0..127 | (read: GL130 p.13) |
| Pan | 64 | 0..127 | (read: GL130 p.13) |
| Expression | 127 | 0..127 | (read: GL130 p.13) |
| Hold1 | 0 | 0..127 (64+ on) | (read: GL130 p.13) |
| Filter resonance / brightness | 64 / 64 | 0..127 | (read: GL130 p.13) |
| 3D route | 0 | 0, 2..5 | (read: GL130 p.13) |
| Dry / Reverb / Chorus send | 127 / 40 / 0 | 0..127 | (read: GL130 p.13) |
| RPN LSB/MSB | 127/127 | LSB 0..2, MSB 0 | (read: GL130 p.13) |
| Pitch bend | centre | 14-bit | (read: GL130 p.22) |
| Tempo default | 120 BPM (500,000 us) | see disagreement table | (read: UM130 p.10; GL130 p.24) |
| Master volume | 100 | 0..127 | (read: GL130 p.27) |
| 3D distance | 1000 mm | 0 to 12,750 mm in 50 mm steps | (read: GL130 p.28, p.34-35) |
| 3D azimuth / elevation | 0 / 0 deg | -180..177 / -90..90 in 3 deg steps | (read: UM130 p.68; GL130 p.35) |

Recommended volume values: no dedicated recommended-volume table exists in these documents. Guidance is only: channel volume at song start for mixing, expression for in-song dynamics (read: GL130 p.17); do not put a volume event at the same time as a note (read: GL130 p.37).

### 3.4 Forbidden or recommended practices (GL130 chapter 7)

| topic | rule | source |
|---|---|---|
| Observe table | content outside the guideline is not guaranteed; always audition | (read: GL130 p.6, p.30) |
| PCM voice level residue | without loop (loop point = loop end), the hardware keeps outputting the last sample value after the end; if XOF=1 with SR=0 (or long decay) or XOF=0 with RR=0 (or long), the level stays after note-off; repeated hits sum up and distort. Make loop-end level 0 or let the envelope die before loop end (Table 9: one-shot waves with end level 0 are free; non-zero end with decay-type needs DR/SR adjusted so sound ends before loop end, RR short, etc.) | (read: GL130 p.32) |
| FM waveform bias | basic waves 1, 2, 3, 5, 9, 10, 11, 13, 14, 17, 18, 19, 21, 22, 25, 26, 27, 29, 30 are biased to the plus side; heavy use distorts and gives noise | (read: GL130 p.33) |
| Filter EG | low cutoff or large resonance leaves DC after note-off, distortion; for PCM filter EG, equal levels between neighbours need rate 31 | (read: GL130 p.33) |
| Pitch EG | PCM pitch EG equal neighbour levels need rate 0 | (read: GL130 p.33) |
| SFX change | set reverb/chorus send to 0 first, insert the change 50 ms later, do not sound for 50 ms after; spacing >= 20 ms for same SFX and from START/STOP | (read: GL130 p.29, p.33) |
| 3D route change | a sounding note is muted, so mute before change | (read: GL130 p.33) |
| 3D resource | must be declared at song head (before play start) else LR | (read: GL130 p.34) |
| 3D CSV | line1 Division 12..960; line2 header "3D ID,Meas,Beat,Tick,Distance,Azimuth,Elevation,TimeSig."; comma delimited ASCII; blank lines skipped; missing 4/4 assumed; non-digits error except leading minus on azimuth/elevation; time signature fraction written with "_"; distance rounded to 50 mm, angles to 3 degrees; out of range handled per column table (3D ID 0..3 else 0; Meas 1..99999, Beat 1..99999, Tick 0..99999 else event ignored; Distance 0..12750 clamped; Azimuth -360..360 mapped to -180..177; Elevation -360..360 mapped to -90..90; TimeSig numerator 1..64 and denominator 2/4/8/16/32 else ignored); a time signature mid-measure moves to next measure | (read: GL130 p.34-35) |
| ATS 3D | ATS reproduces 3D with pan and volume only, so it differs from a real handset | (read: GL130 p.35) |
| HV | do not use S, L, W inside long-vowel symbol; use upper-case control letters; delimiters include "?" and "*"; clause limits above | (read: GL130 p.35-36) |
| Vibration/LED | use sparse channels; vibration needs long enough gate; check by playing | (read: GL130 p.36) |
| Volume vs note | no volume event at the same time as a note (master volume, channel volume, expression, pan): noise or lost attack; leave a short gap | (read: GL130 p.37) |
| Event density | keep low; confirm on handset | (read: GL130 p.37) |
| Same-key overlapping notes | first on to last off becomes one note | (read: GL130 p.12) |
| Loop interior | settings changed inside loop persist into repeat; re-set after loop start | (read: GL130 p.23) |
| Wide parameters (not in ATS) | 13 presets: SP TypeA LOW/MID/WIDE, SP TypeB LOW/MID/WIDE, Thru (mono speaker), HP TypeA LOW/MID/WIDE, HP TypeB LOW/MID/WIDE; yamaha standard, may differ from real handsets | (read: GL130 p.38) |
| DRC parameters (not in ATS) | 4 presets: NORMAL (7 dB..1 dB x6 dB: top 7 dB compressed to 1 dB then +6 dB), (7dB..1dB)x6dB variant lowers input 6 dB then compresses and restores, (11dB..1.6dB)x9dB input -9.4 dB, (14dB..2dB)x12dB input -12 dB; three listed for SMW Ver.1.6.0 and later | (read: GL130 p.38) |

### 3.5 Error and warning messages (conversion to MFi)

Errors abort conversion (read: GL130 p.39).

| message | rule revealed | source |
|---|---|---|
| Assigned WT-Wave size exceeded the limit. | converted WT wave size over limit | (read: GL130 p.39) |
| FM-BasicWaveID is specified incorrectly. | bad FM basic wave ID | (read: GL130 p.39) |
| FM-Wave data size exceeded limit(1024 sample). | FM basic wave max 1024 samples | (read: GL130 p.39) |
| HV-Tone parameter(s) specified incorrectly. | HV voice parameter problem | (read: GL130 p.39) |
| ID for WT exceeds the specified limit(128). | wave ID max 128 entries (0..127) | (read: GL130 p.39) |
| Invalid AudioPlay-Stop pair. | audio start/stop not paired | (read: GL130 p.39) |
| Loop ID is invalid. | loop ID over limit | (read: GL130 p.39) |
| Note not found. | no valid sounding event: at least one note needed | (read: GL130 p.39) |
| Q00 / Q0F are specified incorrectly. | play start/end order reversed | (read: GL130 p.39) |
| Loop setting is invalid. | loop event inside a note's on-to-off span | (read: GL130 p.39) |
| START/STOP is specified incorrectly. | start/stop order reversed | (read: GL130 p.39) |
| There is no corresponding NoteOff. | note on/off not paired | (read: GL130 p.39) |
| Wave format is specified incorrectly. | unsupported WT wave format | (read: GL130 p.39) |
| ID for WT(ROM) exceeds the specified limit(28). | ROM wave ID max 28 | (read: GL130 p.39) |
| HV-Script size exceeded limit. | script too long | (read: GL130 p.39) |
| LoopStart/End found at same time. | same-ID loop start and stop at the same time | (read: GL130 p.39) |
| MA7-ToneSetting parameter(s) specified incorrectly. | wave needed by a voice is not set | (read: GL130 p.39) |

Warnings: conversion continues; the quoted action is taken (read: GL130 p.39-41).

| message | action | source |
|---|---|---|
| 3D Information ID is out of range. | ignore settings of that ID | (read: GL130 p.39) |
| 3D Position Angle is out of range. | clamp into range | (read: GL130 p.39) |
| 3D Position Info ID specified incorrectly. | ignore invalid 3D channel setting | (read: GL130 p.39) |
| 3D Position Info parameter(s) specified incorrectly. | ignore the 3D position setting | (read: GL130 p.41) |
| Audio data not found for specified ID. | ignore that play command | (read: GL130 p.39) |
| AudioData parameter(s) specified incorrectly. | ignore unsupported audio attribute data | (read: GL130 p.39) |
| AudioDataID is invalid. | ignore audio setting | (read: GL130 p.39) |
| Changed position (20msec) of AudioStop event. | audio length too short; lengthened to over 20 ms | (read: GL130 p.40) |
| Duration between AudioPlay-Stop is too short. | ignore the play | (read: GL130 p.40) |
| Duration between two notes is too short, in MonoOn. | ignore later note | (read: GL130 p.40) |
| HV-ChannelSetting parameter specified incorrectly. | HV channel count over limit, ignore | (read: GL130 p.40) |
| HV-Script ID is out of range. | ignore script | (read: GL130 p.40) |
| LoopPoint is specified incorrectly. | ignore loop of that ID | (read: GL130 p.40) |
| Master Volume is out of range. | set to maximum | (read: GL130 p.40) |
| MonoOn is specified incorrectly. | ignore Mono On | (read: GL130 p.40) |
| Movetime of 3D position event exceeded limit. | ignore | (read: GL130 p.40) |
| Note number of melody instrument is out of range. | ignore note | (read: GL130 p.40) |
| Optional data is invalid. | ignore text info | (read: GL130 p.40) |
| PolyOn is specified incorrectly. | ignore | (read: GL130 p.40) |
| SfxChange ID is out of range. | ignore | (read: GL130 p.40) |
| Supplemented FM-Wave data. | too few samples; pad with zeros | (read: GL130 p.40) |
| Tempo is out of range. | nearest in-range value | (read: GL130 p.40) |
| User Event is out of range. | ignore | (read: GL130 p.40) |
| Velocity is out of range. | audio note velocity clamped to maximum | (read: GL130 p.40) |
| Q00 is not specified. | start set to time 0 | (read: GL130 p.40) |
| Q00 is specified incorrectly. | start earlier than START: ignore | (read: GL130 p.41) |
| Q00 is specified more than once. | first wins | (read: GL130 p.40) |
| Q0F is not specified. | end set to track end | (read: GL130 p.40) |
| Q0F is specified incorrectly. | end after STOP: ignore | (read: GL130 p.41) |
| Q0F is specified more than once. | first wins | (read: GL130 p.41) |
| START / STOP is specified more than once. | first wins | (read: GL130 p.41) |
| Regulated information string that exceeded limit. | text info over the (unstated) size limit is truncated | (read: GL130 p.41) |
| Event size is invalid. | event with unexpected size ignored | (read: GL130 p.41) |
| Note number of drum instrument is out of range. | ignore note | (read: GL130 p.41) |
| ControlChange parameter is out of range. | ignore that CC | (read: GL130 p.41) |
| Pitch Bend range is out of range. | set to maximum | (read: GL130 p.41) |
| Deleted ToneSetting data with similar bank setting. | duplicate bank voice settings: first wins | (read: GL130 p.41) |
| Unused ToneSetting deleted. | unused voice setting removed | (read: GL130 p.41) |
| Unused Audio Data deleted. | unused audio removed | (read: GL130 p.41) |
| Unused WT-WaveSetting deleted. | unused wave removed | (read: GL130 p.41) |
| Unused FM-WaveSetting deleted. | unused FM basic wave removed | (read: GL130 p.41) |
| Unknown Marker found. / Unknown CuePoint found. | unknown marker / cue ignored | (read: GL130 p.41) |
| Duration between SfxChange-SendLevel is too short. | warning only, check sound | (read: GL130 p.41) |
| SendLevel is not 0 at SfxChange setting. | warning only | (read: GL130 p.41) |
| SendLevel setting found between AudioPlay-Stop. | warning only | (read: GL130 p.41) |
| Deleted Fine/CoarseTune that exceeded limit. | tuning ignored | (read: GL130 p.41) |
| HV note spacing under 100 ms | warning displayed (message text not listed) | (read: GL130 p.35) |
| HV-Script phrase over 100 bytes | warning displayed by tool | (read: GL130 p.36) |

### 3.6 Voice and wave tables shipped

| item | content | source |
|---|---|---|
| GM Level 1 normal map | MSB 124 LSB 0, 128 programs; Type column F4 mostly; ROM: GrandPno, BritePno, Trem.Str, Strings1, Strings2; RAM: Pizz.Str, Timpani, Orch.Hit, WoodBlok, Syn.Drum; Noise: Seashore, Helicptr, Applause | (read: UM130 p.89) |
| Second map at LSB 10 | printed on p.89 (content not further explained) | (read: UM130 p.89) |
| Drum map | MSB 125 Pch# 1 Standard Kit, notes 24 (Seq Click H) to 84 (Bell Tree) etc., with types F4, ROM, RAM | (read: UM130 p.90) |
| ROM wave map | WaveID 0 Kick, 1 Snare, 2 TOM, 3 Hi-Hat Closed, 4 Hi-Hat Open, 5 Ride, 6 Crash, 7 Open Rim Shot, 8 Closed Rim Shot, 9 Snare Roll, 10 Hand Clap, 11 Tambourine, 12 Cowbell, 13 Vibraslap, 14 Bongo, 15 Conga Mute, 16 Conga Open, 17 Timbale, 18 Guiro, 19 Cuica Mute, 20 Cuica Open, 21 Shaker, 22 Piano C2, 23 Piano E3, 24 Piano G4, 25 Piano E5, 26 Strings G2, 27 Strings G4, 28 Strings C5 | (read: UM130 p.91) |
| Default samples | sample waves from Wave ID 66; sample 3D patterns from No. 38 | (read: UM130 p.32, p.36) |

### 3.7 Changes versus MFi-MA5 and version history

| item | content | source |
|---|---|---|
| Added | effects SFX1/SFX2; 3D effect; fine/coarse tune and master tunes; PCM multi-bank; PCM pitch EG | (read: UM130 p.8) |
| Changed | single Normal sounding mode; filter on every voice; frequency fix on all FM voices; operator EG and amplitude EG finer; pitch bend finer; audio gets channel volume | (read: UM130 p.9; GL130 p.8) |
| Removed | filter channel designation message; audio reserve setting (audio and voice RAM are separate memories now) | (read: UM130 p.9; GL130 p.9) |
| UM131 | only change: recommended environment (Windows 2000 removed, Vista added, CPU/RAM lines) | (read: UM131 p.7) |
| GL130 history | 1.0.0 2005/05/31; 1.1.0 2005/10/12; 1.2.0 2006/04/10; 1.3.0 2006/11/10 (adds FM output bias note and ATS 3D note) | (read: GL130 p.4-5) |
| MCP history | MFi 1.6.0 first edition 2006/11/10; 1.6.1 2008/03/25 env change; standalone 1.5.10 2006/09/12, 1.6.2 2007/12/06 Vista | (read: MCPm160 p.3; MCPm161 p.3; MCPe162 p.3) |


## 3.9 SMAF Phrase Authoring Tool L1 and L2


### 3.1 Capability table by tool/chip (each number carries its source)
| Item | L1 tool (MA-2) | L2 tool, L1 (MA-3) mode | L2 tool, L2 (MA-5) mode | Source |
|---|---|---|---|---|
| Parts per Phrase file | 4 | 4 (monophonic each) | 4 (monophonic each) | (read: fsg-L1 p.3; gl-MA3 p.5; gl-MA5 p.5) |
| Simultaneous tones per file | 4 (2op and 4op mixed still 4) | 4 | 4 | (read: gl-L1 p.4; gl-MA3 p.5; gl-MA5 p.5) |
| Phrases playable at once | not stated | 4 files, 16 tones | 4 files, 16 tones | (read: gl-MA3 p.5; gl-MA5 p.5) |
| Voices per music/phrase | 4 voices in use (limit also 32 operators total, at most eight 4op voices) | 4 voices per phrase number | 16 voices per phrase number | (read: gl-L1 p.13; um-L1 p.41; gl-MA3 p.9; um-L2 p.26; gl-MA5 p.9) |
| Total voices in Voice Assign Map | not stated | 128 | 128 | (read: um-L2 p.26) |
| Voice types | FM 2op, FM 4op | FM 2op, 4op (no PCM edit window) | FM 2op, 4op, PCM (RAM or ROM wave) | (read: um-L1 p.15; um-L2 p.44) |
| FM mode | n/a | FM16 (2op, 4op, PCM) or FM32 (2op, PCM) | same | (read: um-L2 p.37) |
| Operators per voice | 2 or 4 | 2 or 4 | 2 or 4 | (read: um-L1 p.16; um-L2 p.40) |
| Default voice type for bank 124/125 | | FM16: 4op; FM32: 2op | same | (read: gl-MA3 p.5; gl-MA5 p.5) |
| FM algorithms | 6 in L1 UI (figure shows patterns) | 0 to 7 (8) | 0 to 7 | (read: um-L1 p.23; um-L2 p.40) |
| Time base | 20 ms fixed | 20 ms fixed (1 tick) | 20 ms | (read: um-L1 p.14; gl-MA3 p.5; gl-MA5 p.5) |
| SMF format | 0 only | 0 or 1 | 0 or 1 | (read: gl-L1 p.4; gl-MA3 p.5) |
| Wave memory (RAM for voice parameters) | | warning at 1792 bytes (1.75 kbyte) per phrase RAM counter; voice cost 16/30/14 bytes | same | (read: um-L2 p.16) |
| PCM wave count | none | none (PCM edit not shown) | up to 128 waves (WaveID, 127 unusable); sources up to 48 kHz 16-bit mono | (read: um-L2 p.44, p.55) |
| PCM stored format | | | 4-bit ADPCM or 8-bit PCM (LP/EP rules for both) | (read: um-L2 p.45, p.47) |
| Max file size | none printed; size shown in bytes | 256000 bytes | 256000 bytes | (read: gl-MA3 p.19; gl-MA5 p.24; um-L2 p.53) |
| Max total length | gate time 330.22 s per note | 2,000,000 ms ("cannot assure contents") | same | (read: gl-L1 p.11; um-L2 p.53) |
| Event density | | AD 500 B/s, MD 1000 B/s warnings; blocks save | same | (read: um-L2 p.18) |
| Gate time | 1 to 16511 x 20 ms | not stated | not stated | (read: gl-L1 p.11) |
| Normal note range | 13 to 108 | 0 to 114 (note 115 to 127 ignored with a warning) | 0 to 114 | (read: gl-L1 p.8; gl-MA3 p.8; um-L2 p.57) |
| Drum note range | 16 to 91 (0 to 15 UserEvent) | 24 to 84 for preset drum map; drum bank send covers notes 13 to 91 | same | (read: gl-L1 p.8; um-L2 p.50, p.58) |
| UserEvent | notes 0 to 15 of drum bank | SysEx F0 43 79 06 7F 10 ID F7, 16 kinds, 100 ms apart | same | (read: gl-L1 p.11; gl-MA3 p.16) |
| Tempo range | not stated | quarter = 10 to 1000 | same | (read: gl-MA3 p.5) |
| Pitch bend sensitivity | 0 to 24 (Data Entry), default 2 | 1 to 24 half tones, default 2 | same | (read: gl-L1 p.9; um-L1 p.43; gl-MA3 p.14) |
| Vibrato modulation | 5 levels: off, DVB, DVB+1, +2, +3 | x1, x2, x4, x8 | same | (read: gl-L1 p.6; gl-MA3 p.12) |
| LFO frequencies | 1.9, 4.2, 6.1, 7.2 Hz | 1.8, 4.0, 5.9, 7.0 Hz (L2 manual) | same | (read: um-L1 p.23; um-L2 p.40) |
| Volume control | CC7 and velocity to Expression | Expression only | Expression only | (read: gl-L1 p.6, p.8; gl-MA3 p.13) |
| Pan | CC10, table in dB | CC10, cos/sin law | same | (read: gl-L1 p.7; gl-MA3 p.12) |
| Slur | mono mode (reserve 1) | mono; tool makes 1 tick overlap | same | (read: gl-L1 p.11; gl-MA3 p.17) |
| LED / vibration sync | no | not in the Phrase manuals | not in the Phrase manuals | (read: gl-L1 p.13) |
| Emulator playback rate | | 48 kHz default (44.1, 32, 22.05 selectable) | same | (read: um-L2 p.37) |
| Text encodings | 8 listed code types | Shift-JIS, Latin-1, EUC-KR, UTF-8 | same | (read: um-L1 p.17; um-L2 p.35) |
| File name limits | | 59 bytes (without extension), path 260 bytes | same | (read: um-L2 p.53) |
| ROM wave | none | none | 7 drum waves | (read: um-L2 p.52) |
| Recommended volumes | CC7 default 96 to 99 = -4.34 dB; velocity maps to dB table | Expression default 127 = 0 dB, set max to get max volume | same | (read: gl-L1 p.6; gl-MA3 p.13) |

### 3.2 Per-chip text (not tables)
- MA-3 SMAF/Phrase guideline: "the maximum of four channels in one file", 1 tone each, so 4 tones; up to 4 files at a time, 16 tones (read: gl-MA3 p.5).
- MA-5: same structure, 16 voices per music (read: gl-MA5 p.9).
- MA-3 note velocity is ignored; MA-5 interprets velocity (gain 40*log) (read: gl-MA3 p.8; gl-MA5 p.8). Disagreement flagged in Part 4.

### 3.3 Errors and warnings that reveal rules
L1 (read: um-L1 p.41 to 47)
| Message | Rule |
|---|---|
| Cannot assign a 4-operator tone | More than eight 4-op voices |
| Cannot assign a 2-operator tone | 4op plus 2op must total 32 operators or less |
| Cannot assign a drum channel | Channels used up; check operators/combination |
| Bank Select MSB incorrect | Only 122 or 123 |
| Bank Select LSB out of range | 0 to 9 for MSB 122; 0 for MSB 123 |
| Control Change not supported | Only listed CCs |
| Program Change out of range on drum channel | Use 0 to 9 (message text) |
| Cannot assign a normal/drum tone | Too many normal voices; too many different drum notes |
| Channel Reserve is not specified / specified more than once | Exactly one per used channel |
| Channel Reserve must equal assigned drum tones | Value shown in message |
| Data Entry out of range | 0 to 24 |
| Cannot assign 4-op and 2-op on same channel | No operator count change by PC |
| Cannot assign a normal channel | Reserve total exceeds assignable channels |
| Pitch Bend not supported on drum channel | |
| After Touch not supported | Poly pressure and channel pressure |
| Program/Bank Select on drum channel incorrect | prohibited during play |
| RPN LSB/MSB must be 0 and must be specified before Data Entry | RPN 0:0 only |
| Program Change specified incorrectly on normal channel | PC inside a note or none before the first note |
| User Events are overlapped | Move one |
| Gate Time is 0 / too long | Must be >= 1 time base; max 16511 x time base |
| Notes are overlapped | Identical notes overlapping |
| Cannot assign Note in the channel | Exceeds Channel Reserve at that moment |
| Note Number out of range on normal channel | 13 to 108 |
| Number of used channels exceeded the limit (4) | Total reserve <= 4 |
| Note On has no Note Off | Damaged SMF |
| Input file is not SMF / Format must be format0 / SMF is invalid | One track only, chunk checks |
| START / STOP specified incorrectly | START before first Note On, STOP after last Note Off |
| Extension is not .mid / .mmf / .spf | Allowed extensions |
| Version of SMAF Phrase L1 must be 1; Time Base must be 20 msec | |
| SMAF is invalid | data size 0, Contents Class not 0, Contents Type not 1 |
| No note message in SMF; SMAF file has no Note / Tone | |
| Non-sounding voice is assigned | |
| vma file is invalid; cannot load/open/save vma; cannot load S2PL1.dll, phr2phr.dll, ma2Syn.dll, fm_temp.vma; cannot create fm_temp.vma | installation integrity |
L2 (read: um-L2 p.53 to 58)
| Message | Rule |
|---|---|
| File size of SMAF is out of range (256000 bytes) | hard limit on play/save |
| Total Length of SMAF is out of range (2000000 msec) | contents not guaranteed |
| File path exceed 260 bytes; file name exceed 59 byte | name limits |
| Cannot open SMAF Phrase L2 in L1 mode | MA-5 files not readable in MA-3 mode |
| Can not assign 4 operator on GM1 mode | 4op bank 124 in GM32-defined SMF |
| PCM voice setting errors: invalid Loop point; invalid End point; SR <= 1 and XOF checked; DR = 0, SL != 0 and XOF checked; RR <= 1 and XOF not checked | shown with Bank MSB/LSB, Pch, Note, voice name |
| Can not close Voice Edit (several variants) | same PCM checks at OK |
| Can not close Voice Edit. Please load wave file or check RM | PCM voice needs a wave or ROM |
| Can not export to M5N: RAM size overflow / unexpected | M5N is an export target (format not described) |
| Can not assign sound file: RAM size overflow; Numbers of Wave Exceed 128; stereo not supported; Sampling Frequency must be under 48 kHz | wave rules |
| Can not assign the 127th wave | WaveID 127 unusable |
| Can not open MIDI device | in use by another application (Preference OK) |
| Cannot open application: already running; MA5_AT.ini not found/illegal | single instance; ini file |
| Exit: AS board not found / not supported (firmware ID other than 0 or 1; ID 1 unsupported) | board required at start |
| Warnings | non-supported chunk; Contents Code Type not supported; ATSig information (created by other tool/version, illegal magic code, not found); note numbers 115 to 127 ignored; bank number of voice file auto-adjusted; overlapping notes tied; multiple notes at duration 0 in mono channel, only last kept; cannot output Information to SMF; Phrase L1 voice file BM125 Pch1 cannot be imported in Phrase L2 mode; more than 128 voices cannot be output; 8-bit PCM not supported; Fs of PCM adjusted when 1500 or less, or 48000 or more |
| Verifications | firmware older/newer than application (upgrade/downgrade); Send Bank Voice Message; Reset board; sound file will be detached when RM turned on; overwrite Voice List when opening voice file or Preference; drum voice selected more than once; delete file from Play List |


# 4. Pain points visible in the manuals

## 4.1 Cross-tool summary (drawn from the per-tool lists below)

| # | Pain point | Seen in | Design input for Edifon |
| --- | --- | --- | --- |
| 1 | No note editing: every musical change goes through an external sequencer and a Reload; edits of voice assignments and stream waves survive only if file and folder names do not change | all ATS (MA3-L UM p.15, MA7 UM160e p.43) | Edit notes in the program and keep the SMF round trip only as import and export |
| 2 | Existing SMAF/MLD files could not be opened for editing in MA-2 (play only) | MA-2 um132_e p.12 | One project model that opens any MMF |
| 3 | Raw hex for meta events and SysEx (HV channel, Channel Status, 3D initial path, karaoke); the user types bytes into the sequencer | MA-7 UM160e p.86-88 | Forms that write the same bytes |
| 4 | Channel Reserve (CC55) must be computed by hand; the tool only reports the correct number after an error | MA-2, Phrase L1 | Compute it automatically |
| 5 | SMF filter that destroys user voices (all become presets, ADPCM channels deleted) | MA-2 um132_e p.6, p.32; Phrase L1 um p.5 | Never destructive; show what it changes |
| 6 | Voice List and Voice Assign Map (Library and Contents) are two stores with manual synchronisation (Import, Export, change flag) | MA-3, MA-5, MA-7 | One store with a clear scope (song / library) |
| 7 | Arbitrary-looking counts: 128 voices in the map but 32 PCM waves, 128 in the list; 127 program changes; 16 AL voices; 32 audio IDs tied to note numbers 0-12 and 92-110 | MA-3, MA-5, MA-7 | Show limits where they bite, explain them |
| 8 | Event density blocks saving, using a coarse byte model (note = 6 bytes) and the user must delete events by looking at a density window | MA-3 to MA-7 | Live density graph with the culprit events highlighted |
| 9 | RAM per voice display ignores shared waveforms, so rows do not sum to the bar; parameter size table unreadable | MA-5, MA-7 | Correct accounting, itemised |
| 10 | Stream PCM: external resampling needed, conflicting documented rate limits, WaveID tied to a note number | MA-3 to MA-7 | In-tool conversion to allowed ADPCM range; one rule set |
| 11 | Tool-only settings that are not saved (TC, KC, Solo, Mute, Repeat) next to saved ones (Transpose) | MA-5, MA-7 | Mark clearly what is saved |
| 12 | Mode switches that require the file to be closed first (FM16/FM32, HV on) | MA-3, MA-5 | Allow switching with a conversion report |
| 13 | HV scripts need another tool (HVTool, HV-Script Decorator, Japanese and Chinese only) | MA-5 | HV editor inside the program |
| 14 | Documents contradict each other (tempo 10 vs 4 vs 20-255, Stream rate 12 vs 8 kB/s, hv5 vs hvp, port 0 vs 0 or 1) | all | The emulator is the judge; record measured values in docs/spec |
| 15 | Hardware-era assumptions: board, firmware ID, COM port in messages; one instance only; 250/260 byte path limits | MA-2, MA-5, Phrase | Drop them |
| 16 | Undo covers only voice paste (MA-3, MA-5); stream event delete not recoverable | MA-3 to MA-5 | Full undo |
| 17 | Compatible output must still be checked on handsets; 3D and Wide/DRC are only approximated by ATS | all | Use Yamaha's emulator exactly and say what is simulated |
| 18 | Contents info typed by hand into dialogs although the SMF may carry it (XF header, copyright meta); code pages differ by edition | MA-2 to MA-7 | Import from the SMF by default |

Per-tool lists follow as 4.2 to 4.8.

## 4.2 ATS-MA2 (SMAF, P and N editions)


Visible in the manuals themselves; each is a manual statement, not a user survey.

| # | Pain point | Evidence |
|---|---|---|
| 1 | Existing SMAF/MLD files cannot be opened for editing; only playback. Any change requires going back to the SMF | um132_e p.12; p_Um101_e p.11; n_Um-j p.11 |
| 2 | SMF Filter destroys user voices: all voices become FM presets and all ADPCM channels are deleted | um132_e p.6, p.32 |
| 3 | The conversion is strict: every channel needs Channel Reserve, Bank Select and Program Change in the SMF; the user must edit the SMF in an external sequencer (SMF Format 0 only) | Gl100_e p.4-5; um132_e p.58-59, p.62 |
| 4 | Channel Reserve must be computed by hand; for drums the tool only tells the number after an error ("Channel Reserve should be xx") | Gl100_e p.5 |
| 5 | Contents info is typed in a dialog; the SMAF guideline lets the SMF carry XF header text but the manual never says the tool copies it into the dialog; P/N take only the song name from the XF header | um132_e p.20-22; p_Gl100_e p.14 |
| 6 | Arbitrary-looking limits: 32 ADPCM voices (31 in N); 16 note polyphony and 32 operators; max 8 4-op voices; 16-byte voice names; 50-byte title (P/N); 256-byte copyright (P/N); N ADPCM sequence 150 bytes (about 30 to 40 notes) | um132_e p.56, p.66; n_Um-j p.46; p_Um101_e p.18 |
| 7 | Gate time cap 66.044 s at 4 ms; text says 16511 in some places and 16510 in the ADPCM Edit dialog | Gl100_e p.11; um132_e p.54, p.60 |
| 8 | ADPCM timing rules (1 and 2 TimeBase gaps, START/STOP rules) produce many error messages and need manual spacing in the SMF; the repeat wrap rule forces a gap between last Note Off and first Note On | Gl100_e p.12-13; um132_e p.61 |
| 9 | ADPCM velocity is ignored; only Channel Volume (with spacing rules) controls ADPCM level per note; ADPCM and FM drums on the same MIDI channel share channel volume | Gl100_e p.12 |
| 10 | All ADPCM in one file must have the same sample rate; the SVL library mixes 4k and 8k voices | Gl100_e p.12; SVL_e p.6 |
| 11 | Register ADPCM only through WAV files of 16 bit mono 4/8 kHz; no resampling of other rates (only 8k to 4k) | um132_e p.43, p.47, p.58 |
| 12 | Velocity expressed as many Expression events inflates file size; pitch bend greatly increases size, especially with Channel Reserve of 2 or more | Gl100_e p.8-9; p_Gl100_e p.6 |
| 13 | Velocity changes can create click or attack tone changes because the Expression change takes time | Gl100_e p.8-9 |
| 14 | LED/vibration can be mapped only to an MA2 channel, so the user must compute where a MIDI channel lands (4-op placement rules, drum priority) | p_Gl100_e p.17-18; um132_e p.18 |
| 15 | Vibration channels 9-12 can fail with 4-op voices; effect cannot be previewed on a phone; only the Japanese GL lists terminal modes, the tool UI has no mode selector | Gl100_e p.14; Gl100_j p.18 |
| 16 | 4-operator voice at PC 1 may break other parts; requires workarounds | Gl100_e p.15 |
| 17 | Drum map cursor and Voice map editing is key/mouse only; copy not allowed between Normal and Drum maps; column files can only be loaded back as column files | um132_e p.41, p.44 |
| 18 | ALG cannot change operator count inside the Voice Edit dialog; must go to library dialog; Drum Key not editable there | um132_e p.26 |
| 19 | Voice edits are per file; library registration is a separate step through the Registration dialog | um132_e p.9, p.28-29 |
| 20 | Only one instance at a time; cannot exit with sub dialogs open; path length limit 250 characters; shared with another tool (ATS SMAF PhraseL1) | um132_e p.7-8 |
| 21 | Piano roll for FM is display only; ADPCM notes edit with spin buttons in TimeBase steps; ADPCM wave length is not trimmed | um132_e p.48, p.53 |
| 22 | Register ranges in manuals are inconsistent (PC 2 or 3 start, note range 3-84, 13-84, 24-84, 13-91, ADPCM PC 3-10 vs 2-9 vs 0-9); the UI uses 1-based program numbers while MIDI uses 0-based | um132_e p.18, p.30, p.65-66; p_Um101_e p.27; n_Um-j p.25, p.46 |
| 23 | File name inconsistency in N: file list says fm_temp.vma, errors say fm_temp_n.vma and adpcm_temp_n.vma | n_Um-j p.6, p.37 |
| 24 | Typos in captions (Careation date in the SMAF UM contents list, Registoration/Chamge in N) make exact strings unreliable | um132_e p.3; n_Um-j p.15 |
| 25 | Maintenance of multiple editions: three editions with different ranges and different files; nothing explains the P edition | Part 1 |
| 26 | Voice library installation depends on another tool name in docs (VED-MA2) and loads .vma per bank by hand | VLF_e p.4 |

---


## 4.3 ATS-MA3 (L and N editions)


Only items visible in the documents are listed.

| # | Pain point | Evidence | Source |
|---|---|---|---|
| 1 | The tool does no sequencing at all; every musical edit needs an external MIDI sequencer, saved as SMF, then Reload from SMF; "do not change folder and file name" so the reload works | Event list and piano roll are viewers; round-trip procedure | (read: UM-L p.15, p.7) |
| 2 | SMF must be authored to a strict profile; events not on the list are silently ignored (no warning is described), and at least one note is required (N) | "ignores the events except those in the table"; "SMF without note events may not work normally" | (read: GL-L p.8; GL-N p.10) |
| 3 | Format 0 only is truly supported; Format 1 conversion "not guaranteed" | | (read: GL-L p.6) |
| 4 | Time base must be 48 or divisible by 48 | otherwise "not assured" | (read: GL-L p.7) |
| 5 | Tempo cannot be changed after SMF import | | (read: GL-L p.7) |
| 6 | Channel-to-track packing without gaps: using only channel 9 or 16 still writes empty tracks and can bloat the file or overflow the output buffer | | (read: GL-L p.6, p.27) |
| 7 | 1-byte delta time plus NOP events enlarges sparse songs; output buffer is sized from the SMF size so legitimate songs can error out | 82-byte SMF to 756 byte MLD, 50 measures gives error | (read: GL-L p.27) |
| 8 | Volume and pan messages must be separated 22 ms from notes; otherwise noise or lost attack; fade-in songs need notes at least 22 ms after time 0 | | (read: GL-L p.22) |
| 9 | Hardware quirks pushed on the author: damper-on 10 ms before note-off, mono mode 1.5 ms simultaneity, same-time pan messages lost | | (read: GL-L p.14, p.16, p.13) |
| 10 | Tick/ms conversion done by hand with a formula | formula in the guideline | (read: GL-L p.22) |
| 11 | Rigid RAM limit 8176 bytes shared by all voices, PCM waves, FM user waves (2048 each) and stream reserve (1024 to 2048); an error but not an automatic fix | | (read: UM-L p.24) |
| 12 | Stream PCM: only mono 16 bit source in UM (stereo rejected), 4 to 16 kHz (GL-N also says PCM streams top out at 8 kHz), only 2 at once, 32 total; stereo must be done with a pair and reserve 1 | | (read: UM-L p.38; GL-N p.25, p.27) |
| 13 | Stream delete cannot be undone (simple manual) and Undo/Redo covers voice copy/paste only | | (read: SM-STM p.4; UM-L p.13) |
| 14 | Event density limits expressed in bytes per second (500 average, 1000 peak) which the user must reduce by deleting events with the density window; the exact threshold semantics differ between GL ("cannot be saved") and UM ("can not assure contents" and "Can not convert" on import) | | (read: GL-L p.25; UM-L p.77, p.81) |
| 15 | Voice limits are counts of distinct program changes (127) and notes (128), with a failure mode of "voices are not pronounced" | | (read: GL-L p.25) |
| 16 | Maximum 128 voices in the Voice Assign Map; PCM waves 128 in Voice List and only 32 in the map (the 128 vs 32 split has no explanation) | | (read: UM-L p.35, p.79) |
| 17 | Library import: libraries must be imported bank by bank into the right MSB, not through Open Voice File; whole GM Set cannot be read because of the 128 PCM limit | | (read: VLP-L p.4) |
| 18 | Voice editing is possible only in user banks; the user must first set the bank in the SMF (sequencer) to unlock editing, so a bank decision must be made before the tool | | (read: UM-L p.13, p.49) |
| 19 | Voice edit synchronisation is manual: Import/Export to Voice List must be pressed to move edits between Voice List and Voice Assign Map; voice files store only the Voice List | | (read: SM-VOICE p.2, p.5) |
| 20 | The FM edit window exposes raw chip parameters (AR, DR, RR, TL with unstated ranges, 4 algorithms, WS), and DVB/DAM tied to EVB/EAM check boxes; hold1 needs SUS, modulation needs EVB: easy to get silent effects | notes in the manual | (read: UM-L p.55, p.60) |
| 21 | PCM voice constraints: Fs must be chosen from 375 Hz grid else pitch gap; loop/end point rules; EG/wave-height error on OK; adjustments done silently ("Loop/End Point is adjusted automatically") | | (read: UM-L p.60, p.62; GL-L p.24, p.27) |
| 22 | FM32 mode requires 2-op algorithm (ALG 0 or 1), FM16 vs FM32 chosen only with no song open, and libraries made for FM16 cannot be used in FM32 | | (read: UM-L p.26, p.54; VLF-L p.3) |
| 23 | Odd limits that look arbitrary: song title 50, others 255 half-width characters; date as 8 digits typed by hand; EndPoint ranges differ between 4 bit and 8 bit; tempo 20 to 255; panpot 0 to 31 vs 127 | | (read: UM-L p.43; GL-L p.27) |
| 24 | Text in the manual conflicts with itself: Poly Mode ON is 7F 00 in the table and 7F 01 in the section; wrong WT polyphony line (two lines for stream voices 1); panpot "left end (vv=127)" vs "(vv=0)"; the Voice List popup labels inverted in the L table; the error text "Can not open MA1 (SMF) file" is a leftover of another format; sampling error says "over 46Hz" (4 kHz in the cause); DT 5 to 7 shown as "upwards" twice in L | | (read: GL-L p.8, p.13, p.16, p.23; UM-L p.34, p.79, p.54) |
| 25 | Preview needs the correct target: tool volumes (20 log vs 40 log) differ per handset; the user must convert velocities by hand with Velocity Change or by editing the SMF and "confirm on real handsets" | | (read: VOLBAL p.5-8) |
| 26 | Vibration and LED hints: effect depends on motor response; short gates or short gaps give no effect; "confirm on a handset" (N) | | (read: GL-N p.33) |
| 27 | Repeat playback noise: song start/end channel volume or program changes can click on handsets; workaround is to split channels or match volumes (N) | | (read: GL-N p.39) |
| 28 | Pitch bend resolution on MLD is in steps of 256 over -8192 to 8191, so a smooth bend in the SMF is quantised; a table is provided to help pick values (N) | | (read: GL-N p.20, p.30) |
| 29 | Documentation split: bank/program mapping must be assembled from UM voice lists, GL tables and simple manuals; the UM drum bank table disagrees with GL; the ROM column of the SM-MIDI table is unreadable in the text | | (read: UM-L p.49; GL-L p.11) |
| 30 | Simple manuals describe a different tool (MA-5), so steps and file types (.vm5, .sm5, HV tab, AL) are not for MA-3 | | (read: SM-VOICE p.1, p.4) |
| 31 | Help menu points to an external web site that is not part of the package; "Reset" command is not available; File List "DirectPlay" removed | | (read: UM-L p.22; UM-N p.6) |


## 4.4 ATS-MA5 SMAF edition (with HVTool)


Everything below is visible in the documents.

1. Round trips through an external sequencer. All note and controller editing is outside the tool; the tool only reloads (Ctrl+R). Editing and voice assign loops require switching programs; Reload overwrite prompts exist for HV (read: UM p.7, 96).
2. Mode locks. Contents Mode (FM16/32/ALL64) cannot change with a file open; HV must be ticked before reading the SMF; HV is toggled by opening SMAF files (read: UM p.23, 63). HV check cannot be toggled when RAM is over (read: GL5 p.31).
3. Tiny fixed memory. 8176 or 8192 bytes total RAM, with 14 to 30 bytes per voice and 2048 bytes per user FM waveform; 1024 per reserved stream voice. Users must watch the RS number manually (read: UM p.21).
4. Arbitrary-looking limits: 128 voices on the map; WaveID 127 refused; stereo stream uses ID 1-31; 64 HV scripts; 16 AL voices; 16 HV extend voices; 100-byte clauses; 100 ms HV and user event spacing; 22 ms between volume change and note; 20 ms minimum length; 59-byte file names; 260-byte path (read: UM p.47, 89, 91-92; GL5 p.27-32).
5. Preset/user bank complexity: bank rules with silent remapping (LSB unknown becomes 1; Pch becomes 2; MSB 122/123 mapped), preset voices editable but not exportable, "Cannot export to preset voice bank area" (read: GL5 p.12; UM p.49, 94).
6. Pitch and PCM correctness is the user's job: LP/EP auto-correction, loop-end hold behaviour, XOF/SR/RR combinations that distort, valid frequency range 1500 to 48000 Hz and recommended Fs steps (MA-3 doc only) (read: UM p.74; GL5 p.34; GL3 p.29).
7. No conversion setting for time base. GL says 4/5/10/20 ms can be chosen, but the manual documents no place to choose (read: GL5 p.8; UM p.19).
8. Conflicting stream limits: 12 kB/s in text, "(8 K byte/s)" in the error message; stereo 8-bit upper Fs 8 kHz (UM table) vs 6 kHz (SimpleProcedure) vs "Must be 4 kHz" (error) (read: UM p.26, 51, 89, 91; SP-STM p.1).
9. Manual inconsistencies: Reset menu "not available" but a Reset confirmation exists; Voice list right-click Import/Export descriptions swapped on UM p.44; section numbers 4.3.2.3.x; two sections titled "FM32 mode" for drum list; HV channel designation text contradictions (1.3.3 vs 1.4.0); Karaoke 64K vs 65533; Multi HV-Script extension written as .hs5, .hv5, .hvs5; HV Tool .hvp vs .hv5 for the same file type; typo "over 100 (Byte/s)" in density warning; "MA1" in error text (read: UM p.18, 44, 85-88, 89, 93; SP-HV p.5-6; HVT p.14-15).
10. Hardware dependency in the messages (board, firmware ID, COM port, MIDI device) while the intro speaks of an emulator; only one tool instance allowed (read: UM p.90-95).
11. Many settings are display-only or tool-only (Repeat, Tempo, Key control, Mute, Solo, LED/MTR lamp) and are not saved, so users must remember what is persistent. Transpose is persistent but Key Control is not, with similar names (read: UM p.19, 23, 58, 61).
12. HV workflow needs another tool: HV-Script creation is recommended in HV Tool or HV-Script Decorator (Japanese and Chinese only); in the main tool the script box is plain text (read: SP-HV p.3, 6).
13. The AL filter is limited to channels flagged in SMF or Score, monophonic only, one channel per voice, 16 total; AL on a voice shared by channels is impossible (read: SP-AL p.1; UM p.75).
14. Voice libraries cannot be imported through Open Voice File when stored as bank files; bank must match; more than 128 PCM waves refuses import; 4-op libraries only in FM16 (read: VLD p.5; VLP3 p.4).
15. Wave Name not shown until Voice Edit reopened; Freq FIX values change after OK; user basic waveform deletion affects all sharing voices (read: UM p.67, 72, 78).
16. Undo/redo only covers voice paste in the Voice Assign Map; Stream PCM event deletion is "not recoverable"; delete is immediate (read: UM p.16; SP-STM p.4).
17. Velocity Change 50 to 200 % and curve choice are the only bulk edit; there is no quantize or note edit.

---


## 4.5 ATS-MA5 L, S and N editions


Only what the documents themselves show.

| # | Pain point | Evidence | Source |
|---|---|---|---|
| 1 | No sequence editing inside the tool; every musical change needs the external sequencer, then Reload from SMF. Reload with Stream PCM events asks for confirmation; N reload with HV notes overwrites HV Sequence Edit View | tool is "independent application used together with a general-purpose MIDI sequencer" | (read: L-UM p.6, p.12), (read: N-UM p.93) |
| 2 | SMF must be pre-shaped by hand: Format 0 only guaranteed; first bank select and program change on every channel; Master Volume set by hand because otherwise sequencer and tool volume differ (default -9 dB); markers Q00/Q0F in pairs; AL/HV channel meta at time 0; stream notes by magic numbers (0-12, 92-110) | guideline rules | (read: L-GL p.6, p.16-20), (read: L-UM p.16) |
| 3 | Channel layout wastes bytes: four 4-channel tracks, empty lower tracks written; advice "use channel 1 first" | guideline | (read: L-GL p.6) |
| 4 | Hard, arbitrary-looking limits with manual workaround: event density 1000 / 500 byte/s with note counted as 6 bytes, user must cut events by reading the Event Density window; file blocked from saving while the bar blinks; 22 ms gap between volume and note; 1.5 ms mono rule; 10 ms damper rule; 127 programs and 128 drum notes; 128 voices in the map; 16 AL voices; RAM 8192 bytes; file 256000 bytes | density bar notes and error list | (read: L-UM p.20), (read: L-GL p.23-24) |
| 5 | Mode switch needs the file closed: FM mode (and in N Mobile Type, HV setting) must be chosen before reading SMF | preference notes | (read: L-UM p.19, p.43), (read: N-UM p.56) |
| 6 | Polyphony is checked after the fact in a separate DVA Checker, not live; overload silently steals the older notes, or blocks creation in mono mode | DVA checker text, guideline | (read: L-UM p.44), (read: L-GL p.24) |
| 7 | Voice list vs voice assign map are two stores with a manual sync: Change flag, Import/Export per bank, default voices editable on the map but not exportable to the list (must be pasted into a user bank), export to preset bank refused | warning text | (read: L-UM p.34-35, p.75) |
| 8 | Voice Edit "OK" is a gate: invalid LP/EP, EG that never closes (XOF/SR/RR/DR/SL combinations), missing base waveform for WS15/23/31 all produce errors; PCM LP/EP values are silently rounded on open | error list, auto control | (read: L-UM p.59, p.74) |
| 9 | FM user base waveforms are shared; Clear removes it from every voice that uses it; must be checked in the Voice Assign Map before saving | N UM warning | (read: N-UM p.61) |
| 10 | Freq.FIX values change on reopening Voice Edit; Wave Name does not show until Voice Edit is reopened | notes in manual | (read: L-UM p.57, p.63) |
| 11 | AL: only on a channel flagged AL, mono, not usable in ALL64, voice must belong to one channel only (N-SM-AL), max 16 AL voices; AL voice used elsewhere sounds unfiltered | guideline and simple manual | (read: L-GL p.23), (read: N-SM-AL p.1) |
| 12 | Stream PCM: WaveID is tied to a note number; if the SMF already has stream notes the waves must be registered to the matching IDs by hand; only two sounds at once, stereo uses both; sampling rate must be optimised beforehand in an external tool; conflicting documented limits (24 kHz vs 16 kHz); stereo cannot sit on ID 32 | stream sections | (read: L-UM p.26, p.37, p.73) |
| 13 | Mute, Solo, Repeat, Phrase mode, TC, KC, LED/MTR blinking are tool-only, not saved; balance in Mixer cannot be changed during playback | notes | (read: L-UM p.16, p.39), (read: N-UM p.56) |
| 14 | Verification of vibration, LED, one-shot DC offset and loops must be done on a real handset; the tool cannot show motor response | guideline | (read: L-GL p.24-26) |
| 15 | N: handset-dependent preset voices were forbidden; HV only in N900 mode (UM) while GL says N506 also; HV script authoring needs separate tools (HV-TOOL, HV-Script Decorator) and a separate HV-Script specification | N docs | (read: N-GL p.7), (read: N-SM-HV p.7) |
| 16 | N HV channel: needs a placeholder note in the SMF; HV must be enabled before the SMF is read; the HV check is hidden unless Preference or HV bar is ticked; a script without "HV#J" header is silently not recognised; Play button does not work without HV channel | N manuals | (read: N-UM p.27, p.44), (read: N-SM-HV p.4) |
| 17 | MFi/Multi content cannot be authored as one setting: must stay within 8 channels, 2560 bytes, no AL/HV/LED/stereo, FM16 only; the tool does not offer a "Multi mode" check (only guideline text) | N-MFi | (read: N-MFi p.4-7) |
| 18 | Documentation defects that hide rules: UM and GL disagree (see 3.2), SMAF/MLD naming mixed, dead features (Reset, Send*), board-era dialogs, import/export descriptions swapped, voice bank table mixing LSB and program | various | (read: L-UM p.12, p.15, p.31, p.46) |
| 19 | Info text: Date Created must be exactly 8 half-width characters typed by hand; line feeds in information may display wrongly on some handsets | UM | (read: L-UM p.41), (read: N-UM p.54) |
| 20 | Cue point creation needs at least one note; events after Stop Point are discarded; Start Point cannot be placed after Stop Point | UM and GL | (read: L-UM p.24), (read: L-GL p.18) |
| 21 | Windows 2000 / XP only; single instance only ("Application is already running"); MIDI device can be taken by another application | system text | (read: L-UM p.2, p.72), (read: N-UM p.86) |


## 4.6 ATS-MA7 SMAF / SMF Multi edition


Everything below is visible in the documents; none is my opinion of the tool beyond what the text shows.

### 4.1 Rules that need another tool or manual byte entry
| Pain point | Evidence | Source |
|---|---|---|
| Normal (melodic) note events cannot be edited in the tool; only HV and Audio notes can be moved | "Normal note event cannot revise over Authoring Tool" | (read: UM160e p.43) |
| A separate sequencer is needed for composition; tool is converter/verifier. Sequencer must support hex meta and sysex entry | HV channel, Channel Status, 3D initial path, Karaoke setup entered as raw hex "43 02 02 1A 00 01" in XGWorks; "meta-event cannot be input depending on sequencer application" | (read: UM160e p.86-88; GL-SMAF p.17-19) |
| Virtual MIDI driver needed to audition from a sequencer; very long sysex (about 1 kbyte) breaks it | | (read: GL-SMAF p.53) |
| Tracks without events are removed by the sequencer, shifting tracks; must supply a template | | (read: GL-SMAF p.44) |
| Verification on real handsets required | "Be sure to check the actual sound"; ROM voices replaced; 3D simulated | (read: GL-SMAF p.43, p.49) |
| Emulator must be fed by Send commands (On/Off check, Send Audio/Effect/HV/Voice/3D) | many "Send ... Message" items in menus; SendAll on toolbar | (read: UM160e p.19, p.29-50) |

### 4.2 Arbitrary-looking or fragile limits
| Limit | Evidence | Source |
|---|---|---|
| Event density 500 / 1000 B/s blocks saving, with cost model per event (note 6 bytes) | | (read: UM160e p.23) |
| RAM 16,382 bytes hard error, per-voice display ignores shared waveforms so sums differ | | (read: UM160e p.22, p.47) |
| 24 kB/s stream ceiling; only 2 audio voices; stereo halves the rate range | | (read: UM160e p.50) |
| Only 32 audio IDs, and audio ID is tied to note numbers 0..12 and 92..110, which removes those notes from drum use | | (read: UM160e p.49; GL-SMAF p.22) |
| One HV track per content, 64 scripts per content versus 640 in library | | (read: GL-SMAF p.13; UM160e p.35, p.52) |
| Note numbers above 114 silently deleted | | (read: GL-SMAF p.22) |
| Mono Mode only before the first note; Pitch bend/tune combined +-3 octaves | | (read: GL-SMAF p.31, p.33) |
| 3D: 256 events per ID, 20 ms spacing; azimuth/elevation in 3 degree steps; distance in 5 cm steps | | (read: UM160e p.68, p.70) |
| HV Note-On spacing 100 ms; clause 100 byte; header excluded; half-width long vowel counts as 2 bytes | | (read: GL-SMAF p.49) |
| Audio must be deleted before re-registering; Wave ID cannot be overwritten; delete refused if a voice uses it | | (read: UM160e p.32, p.46) |
| Bank Select LSB 0 normal voice and PC 0 drum voice not editable | | (read: UM160e p.83) |
| Library On/Off check and the voice banks are limited to BankLSB 0 to 9 / PC 0 to 9 | | (read: UM160e p.29-30) |
| Effects: default Chorus send 0 makes SFX2 silent unless the user sets CC93 or the Mixer | | (read: UM160e p.84) |
| Setting changes cause noise (SFX change needs send=0, 50 ms wait) and volume/pan events at same time as notes remove attack | | (read: GL-SMAF p.46, p.51) |
| CSV voice export refuses sets over 4096 bytes or WS15/23/31 FM voices | | (read: UM160e p.30) |
| Audio file conversion choice is global (Preference), not per file | | (read: UM160e p.79) |

### 4.3 Disagreements and errors between or inside documents
| Topic | Statement A | Statement B | Source |
|---|---|---|---|
| Minimum tempo | UM: "quarter notes of 10" for 5BH 8DH 80H | GL-SMAF and GL-SMF: "(quarter notes of 4)" (revision 1.3.0 "Modified minimum ... as 4"); the hex value equals 10 bpm by calculation | (read: UM160e p.9; GL-SMAF p.4, p.10; GL-SMF p.9) |
| Setup measure without Start Point | UM: position before first note event is used | GL-SMAF: Start Point inserted before the first note automatically | (read: UM160e p.9; GL-SMAF p.10) |
| Changing output path in a song | UM: "output path cannot be set during a song. Be sure to set at the head" | GL-SMAF: can be changed, but insert 3D Initial Path Setting at start | (read: UM160e p.7; GL-SMAF p.7) |
| 3D Initial Path example bytes | Spec code is 22H | Example shown (UM and GL-SMAF) is the same bytes as Channel Status (03H ...) and UM labels it "Time Signature of Meta Event" | (read: GL-SMAF p.19, p.38; UM160e p.88) |
| Master Coarse Tune example | Spec 7F 7F 04 04 00 vv | example uses 04 03 00 7F | (read: GL-SMAF p.20, p.40; GL-SMF p.14, p.30) |
| SMAF size | "up to 2 Bytes" | "exceeds 2 MBytes ... not normally played back" | (read: GL-SMAF p.52) |
| Density table reference | refers to "Table-8" | actual table is Table 10 | (read: GL-SMAF p.52) |
| HV file extension | Library: export *.hv5 | Contents: export *.hvp | (read: UM160e p.34, p.51) |
| LED-G/LED-B description | text says LED-R for all three | | (read: UM160e p.53) |
| Copy/Edit status labels in Preference | labels appear shifted | | (read: UM160e p.79) |
| Pch# origin 1 | "0 to 128" printed | 0..127 range elsewhere | (read: UM160e p.56) |
| "Wide/DRC bar" | added in 1.5.1 history | absent from 1.6.0 View menu; GL says Wide and DRC sections deleted | (read: UM160e p.6, p.16; GL-SMAF p.5) |
| SFX Setting Change note | note text copies "interval of 3D position change" | | (read: GL-SMAF p.42) |
| .mld version | several events "ignored on .mld version" (All Sound Off, Reset All Controller, All Note Off, Audio Panpot) and "sound differs when a project file saved by .mld version is used"; ".mld" is not defined in these documents | | (read: GL-SMAF p.26-27, p.31-32, p.41) |
| Audio fields | "Audio ID up to 32" vs list column Audio IDs shown by note | consistent but derived: 13 + 19 = 32 notes (inference) | (read: UM160e p.33, p.49) |
| Typos | "Dray send level", "Bitch Bend", "PRN number" | | (read: GL-SMAF p.23, p.34, p.30) |

### 4.4 Workflow friction
Separate Library and Contents windows each with seven or eight tabs and many context menus; voices travel by Copy/Paste or Import/Export between them. Track Status duplicates settings that also exist as meta events. Solo and Mute not saved. TC/KC not saved. Mixer has three adjustment modes whose effect differs (events at head vs whole song). Many dialogs offer "Send" because the emulator is a separate device model. 3D pattern CSV round-trip is strict and returns Format Error on stray characters (read: GL-SMAF p.48).


## 4.7 ATS-MA7 MFi edition and MCP-MA7


Only what the documents themselves show.

| # | pain point | evidence | source |
|---|---|---|---|
| 1 | Authoring depends on an external sequencer plus a Virtual MIDI driver; the tool edits parameters, not notes | "Ordinary note events cannot be edited in the authoring tool"; Virtual MIDI Device needed to use a sequencer; only HV and audio notes can be placed in Track View | (read: UM130 p.43; IM120 p.7; UM130 p.10) |
| 2 | SMF must be built to the tool's track rules | format 0 and format 1 are redistributed to 33 tracks; format 1 track 1 channel messages dropped, tracks 34+ dropped; tracks 11 and 27 rewritten to channel 9; sequencers drop empty tracks so a dummy event is needed | (read: GL130 p.14, p.30-31) |
| 3 | Special settings must be typed as raw hex into sequencer meta and exclusive events | channel status "43H 02H 02H 03H 00H 20H 04H ..." 36 bytes; HV channel "43H 02H 02H 1AH 00H 01H"; 3D initial route 37-byte lines; master volume/tune and user event, 3D move and SFX change exclusives listed as hex; a template file is provided to help | (read: UM130 p.83-88) |
| 4 | Contradictory numbers between UM and GL | tempo range (10 to 1000 vs 20 to 255), Virtual MIDI port (0 vs 0 or 1), setup-bar rule, UM130 version labels | (read: UM130 p.10; GL130 p.9-10) |
| 5 | Tempo cannot be changed after import | "After importing the SMF the tempo cannot be changed" | (read: GL130 p.10) |
| 6 | Arbitrary-looking hard caps | 32 audio waves/notes (0..12, 92..110), 2 simultaneous audio, 16 audio tracks, 128 voices in contents list, 8 multi-bank voices, 5 multi-bank blocks, 4 virtual sources, 64 3D patterns, 256 points per source, 64 HV-Scripts per content, 5 window layouts | (read: UM130 p.33, p.46, p.36, p.66, p.51, p.17; GL130 p.7, p.36) |
| 7 | Event density limit blocks saving at 500 Byte/s average or 1000 Byte/s peak using a coarse byte estimate (6 B per note etc.), with a user-chosen window of 0.1 to 2.0 s | red cell and no MFi save | (read: UM130 p.23, p.76) |
| 8 | RAM limit 16,382 B hard error stops playback and saving; the per-voice TS column does not add up to the bar because sharing is ignored; parameter size table is hard to read | - | (read: UM130 p.22, p.47) |
| 9 | Registered waves cannot be overwritten | "Overwriting a registered Wave ID is not possible; register after Delete"; same for Audio ID; delete refused with error if a voice still uses the wave | (read: UM130 p.32-33) |
| 10 | Some voices are locked | LSB 0 normal and program 0 drum voices cannot be edited; copy to a user bank first | (read: UM130 p.80) |
| 11 | Library and Contents duplication | two parallel windows with separate lists, change flag "C" compares them, import/export between them, project can be loaded as contents only or library only | (read: UM130 p.46, p.15) |
| 12 | Audio and PCM constraints needing another tool | only 4-bit ADPCM audio at 4 to 16 kHz; sound files outside it are rejected, so conversion must be done elsewhere; 16-bit PCM voice waves can be converted to 4/8/16-bit by a global preference only | (read: UM130 p.50, p.76) |
| 13 | HV scripting is manual and constrained | 100-byte clause limit (optimizer inserts "S99.S"); delete HV notes before turning HV channel off; HV note spacing 100 ms; no editing HV list during playback | (read: UM130 p.35, p.74; GL130 p.35-36) |
| 14 | Mid-song effect change and 3D route change are noisy and must be hand-protected | zero send, wait 50 ms, change, stay silent 50 ms; route change mutes the note | (read: GL130 p.33) |
| 15 | 3D must be reserved at the head of the song | otherwise route silently falls back to LR | (read: GL130 p.34) |
| 16 | Emulation is not the handset | ATS fakes 3D with pan/volume; Wide and DRC parameters absent in ATS; "always check on a handset" | (read: GL130 p.35, p.38) |
| 17 | Defaults that mislead | ReverbSend default 40 makes reverb audible unasked, ChorusSend default 0 hides chorus; default bank for non-drum channels printed as LSB 1 | (read: UM130 p.81; GL130 p.13) |
| 18 | Monitoring settings not carried to file | TC, KC, Solo, Mute not reflected in MFi; KS may not be changeable for some destinations | (read: UM130 p.20, p.82) |
| 19 | MCP-MA7 limits | MFi plays correctly only for NEC terminal files; no MIDI input; peak gain fixed or unavailable; Seq/3D resource assignment for multi play requires prior knowledge of each file's 3D usage | (read: MCPm160 p.2, p.12, p.14) |
| 20 | 3D CSV format strict | any non-comma separator is a Format error; header line mandatory; time-signature events mid-measure are moved | (read: GL130 p.34-35) |
| 21 | Export options not visible | no compression, size, or version choices for MFi are documented; the Information tab shows MFi Version as display only; Format Sub Type shown but its values not listed | (read: UM130 p.27, p.21, p.75) |
| 22 | Obsolete platform | Windows XP/2000 (Vista from 2008), 256-512 MB RAM, Pentium 4 | (read: UM131 p.2) |
| 23 | Garbled or ambiguous text in manual | Bank Select table 4 and RAM size table lose structure in the text; "Selection N" figure labels; Export menu row mentions SMF export that sub-list does not show | (read: GL130 p.14; UM130 p.22, p.15) |


## 4.8 SMAF Phrase Authoring Tool L1 and L2


All items stay with what the documents show.
- Only the SMF Filter in L1 saves you from an unconforming SMF, and it throws away all FM user voices and UserEvents ("all voices are changed to FM preset voice") (read: um-L1 p.5). Nothing like it in L2.
- L1 requires a specially prepared SMF: Format 0, Channel Reserve CC55 at 1:1:0 on every channel (a control not in any standard sequencer; drum value must be set to the count the tool prints in its error), explicit Bank Select and Program Change; the user must iterate with error messages (read: gl-L1 p.4, p.5; um-L1 p.43, p.44).
- Drum handling is awkward: no drum kit, each drum note takes one of only 4 channels, so a normal beat of kick, snare, hi-hat consumes 3 of 4 (read: fsg-L1 p.3). Authors must reduce drum instruments.
- Arbitrary-looking limits: normal notes 13 to 108 (L1) versus 0 to 114 (L2); drum notes 16 to 91 (L1); gate time 16511 units; Volume works only in steps of 4 (0 to 3 are all silence) (read: gl-L1 p.6, p.8, p.11).
- Large and unexpected data growth from velocity (converted to Expression messages before each note) and from pitch bend on multi-channel reserve (read: gl-L1 p.8, p.9).
- Hidden hardware quirks the author must work around: click on first low-velocity note; 22 ms spacing between volume events and notes; 100 ms spacing for user events; repeat gap up to 20 ms; note-offs at the end can cut or extend releases (read: gl-L1 p.8; gl-MA3 p.8, p.16, p.19).
- 4-operator voice at Program Change 1 corrupts other parts unless two conditions are met (read: gl-L1 p.12).
- Program change not allowed to switch between 2op and 4op voices; none on drum channels (read: gl-L1 p.5).
- L1 read-back: Phrase Open can play but cannot re-edit or save a SMAF/Phrase; the only way back to the data is through the SMF. Save SMF is available only after the filter was used (read: um-L1 p.11).
- Installation: no installer, shortcut or uninstaller in L1; max path 250 characters; one instance only; dialogs must be closed before exit (read: ins-L1 p.4; um-L1 p.6, p.7, p.46).
- First conversion can take "a few minutes" for complex data, and every edit reconverts (read: fsg-L1 p.2; um-L1 p.52).
- L2 "Note" field and "Before the Change" appear in the manual with wrong descriptions (duplicate of the operator tab text) and "(p.)" blank references appear, so some behaviour is not documented (read: um-L2 p.26, p.40).
- Cross-version incompatibility: MA-5 files cannot be opened in MA-3 mode; voice files .vma, .vm3, .vm5 differ; a Phrase L1 voice file's BM125 Pch1 bank cannot be imported in Phrase L2 mode; drum voices turn into normal voices when saved as Phrase L1; extended drum voices on the same note but different program numbers are limited to one per phrase (read: um-L2 p.37, p.57; gl-MA5 p.11, p.12).
- Channel splitting for 4 phrases is done by a CV column by hand; a blank CV blocks play and save (read: um-L2 p.23). The SMF must be limited to 128 voices overall (read: um-L2 p.26).
- File naming/size limits: 59 byte file names, 260 byte paths, 256000 byte files (read: um-L2 p.53).
- Check boxes and values such as Copy Status 0/1/3 are exposed as raw numbers or flags; no explanation of what the handset does with Edit Status (read: um-L1 p.18; um-L2 p.37).
- Contents depend on emulation: "actual sound by mobile phone may differ slightly from the sound by your PC" (read: fsg-L1 p.1).
- Needs another tool for the MIDI part: SMF authoring in a separate sequencer; PCM library products (VLF-MA3, VLP-MA3, VLP-MA5, VLW-MA3) described in other manuals (read: um-L2 p.6).
- L2 manual refers to the MA-5 board, AS board, firmware ID, COM port and MIDI device, i.e. real hardware, while the introduction mentions "MA-5 Emulator"; it is unclear from these manuals whether the tool works without the board (read: um-L2 p.2, p.54, p.57, p.58). Unsure.

### Disagreements between documents
| Topic | Statement A | Statement B | Source |
|---|---|---|---|
| Tempo in L1 | "Tempo cannot be changed once the data is converted"; also "Tempo can be changed during the music play" | Set Tempo section: "Tempo changes during the song are also supported" | (read: gl-L1 p.4, p.9) |
| Expression in L1 | First Step Guide: Hold and Expression cannot be used | Guideline: Note On velocity is converted into Expression messages automatically; CC7 Volume is the author-facing control | (read: fsg-L1 p.3; gl-L1 p.8) |
| LFO Hz | L1: 1.9, 4.2, 6.1, 7.2 | L2: 1.8, 4.0, 5.9, 7.0 | (read: um-L1 p.23; um-L2 p.40) |
| Velocity | MA-3: key velocity ignored | MA-5: velocity gives gain 40*log(vv^2/127^2); MA-3 and MA-5 Expression formulas also differ (20*log vs 40*log) | (read: gl-MA3 p.8, p.13; gl-MA5 p.8, p.13) |
| Drum Program Change | Guideline: drum pp 0 to 9 | Voice map: drum PC 1 to 10; error text "Use 0~9" | (read: gl-L1 p.5; um-L1 p.26, p.43) |
| Bank Select default / replace | MA-3 note: channel 10 default 125 | MA-5: initial 125/0 for channel 9 (zero-based) and 124/0 otherwise; non-124/125 MSB goes to 0 on other channels | (read: gl-MA3 p.11; gl-MA5 p.10, p.11) |
| Voices per music | MA-3 guide: 4 voices per music | um-L2: 4 per phrase number in MA-3 mode | (read: gl-MA3 p.9; um-L2 p.26) |
| SMF Open error | Tool list says it needs .mid only | "Cannot open SMAF file" text says extension must be .mmf | (read: um-L1 p.42, p.47) |
| Ordinary SMAF Content Type | L1 fixed 240 | error text: "Contents Type ... is not 1" for read SMAF | (read: um-L1 p.17, p.47) |
| Pitch bend sensitivity | L1: 0 to 24 | L2: 1 to 24 | (read: gl-L1 p.9; gl-MA3 p.14) |
| KSL | L1 says 0 to 3 per octave | L2 table gives dB values 0, 3.0, 1.5, 6.0 for 0 to 3 (non-monotonic as printed) | (read: um-L1 p.21; um-L2 p.41) |
| Korean text code | tool lists EUC-KR | guidelines list ISO-2022-KR for XF header in MA-3/MA-5 and EUC-KR in L1 guideline | (read: gl-MA3 p.20; gl-L1 p.14) |
| 1.75 kbyte | "1.75-kbyte (1792-kbyte)" unit typo | | (read: um-L2 p.16) |

Not recoverable from text: the tick-per-time-base table (gl-L1 p.15), the L1 waveform images (um-L1 p.23), algorithm figures (um-L1 p.24; um-L2 p.40), bank tables column-to-preset mapping (gl-MA3 p.10, gl-MA5 p.10, um-L2 p.48), Table 8 PCM voice guideline layout (gl-MA5 p.23).


## 4.9 Not covered

The documents do not describe the on-disk MMF/MLD structure, compression or save options (beyond the info fields), the MA-7 effect parameter lists, or the Code Type values (figures only).


# 5. Edifon must be able to

Consolidated list, grouped by area. Tags in brackets name the tool families that need the item (MA2, MA3, MA5, MA7, MFi, PH for Phrase, MCP). Detail with page tags is in the per-tool lists at the end of this chapter. Items where the documents disagree are marked (decide) and listed in the per-tool disagreement tables.

## 5.1 File
- Open SMF Format 0 and 1; redistribute to the target track layout (MA-3 4 tracks x 4 channels; MA-7 master track + 16 normal + 16 audio tracks, drop track 34+ and Format 1 track-1 channel data, treat the 11th and 27th track as channel 9); say why a file is refused; drag and drop; Reload after external edits keeping voice, stream, HV and info assignments. [MA2 MA3 MA5 MA7 MFi PH]
- Read and write .mmf SMAF for MA-2 (2-op/4-op, ADPCM), MA-3, MA-5, MA-7; read and write the .mld edition output of L, S, N, P, MFi(N) editions; open files made by the old tools for editing (the MA-2 tool could not). [all]
- Phrase (.spf) read and write, including the MA-3 and MA-5 phrase profiles and the SMF Filter. [PH]
- Save the filtered or converted SMF back out as .mid. [MA2 PH MA7 SMF Multi]
- Project file with contents and library separately loadable; several projects open with copy and paste between them; window layout presets and setting presets. [MA7]
- Voice files (.vma, .vm3, .vm5, .vm7), wave/audio banks (.sm3, .sm5, .sm7), effect files (.sf7), HV files (.hvs, .hs5/.hv5/.hvp, decide), 3D CSV, Karaoke option data (1 to 65533 bytes, decide the 64 KB mismatch). [MA3 MA5 MA7]
- Voice libraries of Yamaha (VLF, VLP, VLA, VLW, VLD, SVL, VLH) with the bank-must-match import rule. [all]
- Output limits as errors: 256000 bytes, 20 ms minimum length, 260 byte path, 59 byte name, 128 voices. [MA3 MA5]

## 5.2 Sequence
- Honour exactly the documented MIDI event set per target and ignore the rest, with initial values and ranges (Channel Reserve CC55 for MA-2, Bank Select substitution tables, Pitch Bend sensitivity RPN, Master Volume SysEx, cue points START/STOP, Q00/Q0F partial-play markers, loop meta, user events, channel status, HV channel, 3D initial path, karaoke channel and sections). [all]
- Velocity treatment: MA-2 velocity to Expression with a 32-step table; MA-3 20log vs MA-5/MA-7 40log curves; Velocity Change 50 to 200 %; Transpose -12..+12 saved in file versus Key Control playback only. [MA2 MA3 MA5 MA7]
- Tempo range and time base per target (4/5/10/20 ms for MA-2); the MA-5 time base choice is only in the guideline (decide). [MA2 MA5 MA7]
- Sequencing inside the program (the old tools had none); piano roll, event list, controller lane, cue lane. [MA3 MA5 MA7]

## 5.3 Voices
- Voice Assign Map with bank, program, name, type, assigned channel, errors, change flag, Paste Voice List, Import/Export to the voice list; default voices editable but not saved into presets. [all]
- FM editor for 2-op and 4-op (algorithms, 4 operators, EG, KSL, DAM/DVB, FB, MULTI, DT, XOF, SUS, KSR, EAM/EVB, waveforms WS with 3 user waveforms of 1024 samples, LFO, pan) plus keyboard audition and before/after compare; MA-7 additions: filter EG, resonance, key follow, Freq FIX in all FM voices, operator mute, 8 algorithms. [MA2 MA3 MA5 MA7 PH]
- PCM voice editor (ADPCM 4-bit, 8-bit and 16-bit as per target, Fs, LP and EP with auto-correction and the three envelope error rules, ROM waves RM0-28 in MA-7, multi-bank 5 blocks, pitch EG). [MA3 MA5 MA7 PH]
- AL editor (group, source FM/PCM/Noise, resonance, filter EG, key follow, LFO), max 16, mono channel rule. [MA5]
- Drum assignment: MA-2 drum column PC 3-10, notes 13-91; MA-3/5 drum bank 125; per-note drum voices and DrumKey. [all]
- Preset names for GM and drum sets; 16-byte name limit in MA-2. [MA2]
- RAM estimator per voice and total, using the byte formulas of each chip. [MA3 MA5 MA7 PH]

## 5.4 Waves (stream PCM, audio, ADPCM)
- Wave map up to 32 ids with mono/stereo, per-wave pan, note mapping (0-12 and 92-110), export/import of wave sets. [MA3 MA5 MA7]
- Stream editor: two lanes, reserve 0-2, drag, resize, velocity, delete; MA-2 ADPCM note editor with start/stop/gate/volume spin fields and overlap highlight. [MA2 MA3 MA5 MA7]
- Rate and bandwidth checks per format (formulas in the MA-5 and MA-7 tables); decide the conflicting limits; convert any WAV in the tool to the allowed 4/8 kHz 16-bit mono (MA-2) or ADPCM range. [all]

## 5.5 Effects and sound design
- MA-7: SFX1/SFX2 library (presets and 9 user slots), editor, mid-song change with the 50 ms protection; mixer D/R/C sends; 3D patterns, patches and moves, CSV with the strict format. [MA7 MFi]
- Modulation, expression, hold, pan, tuning (fine/coarse, master) combined within +-3 octaves. [MA7]

## 5.6 HV
- HV channel flag, HV track, script map (IDs 0-63), script editor with symbol palette, clause check (100 bytes), spacing check (100 ms), header HV#J / HV#G conversion, HV voice editor (8 formants), word library; HV only in MA-5 mode and ATS-MA5 N on N900 (decide N506). [MA5 MA7]

## 5.7 Content information
- Info fields per edition (MA-2 SMAF 17 fields, P and N: title 50 bytes, copyright 256 bytes, Protection 0/1; MA-5/7: class, type, code type, language, vendor, carrier, category, title, artist, lyricist, composer, arranger, copyright, management info, created, revised), code pages (Shift-JIS, Latin-1, EUC-KR, UTF-8, UCS2 by edition), Copy/Edit/Save/Transfer status flags, import from XF header and copyright meta. [all]

## 5.8 Output and device control
- LED and vibration per channel with preview blink (LED 4-18 Hz, MTR 0.5-2.25 Hz in MA-5), terminal modes (Japanese MA-2 GL only), karaoke guide channel and 16 sections. [MA2 MA5 MA7]
- Player behaviour of MCP-MA7: file list, repeat, seek, tempo % (25-400 in bundled, 70-130 standalone, decide), key -12..+12, playback frequency 48/44.1/32/22.05 kHz, peak meter, multi-play of 4 sequences with 3D resources. [MCP MA7]
- Virtual MIDI input for auditioning from an external sequencer. [MA7]

## 5.9 Checking
- Live meters: RAM, event density (AD, MD, MDP), STM bar, total length, size, with save blocking and the exact error texts as rules; DVA checker (polyphony per mode) with text output; density window 0.1 to 2.0 s. [MA3 MA5 MA7]
- Rule messages: reproduce the error catalogue of each tool as rules with causes (see the per-tool error tables). [all]
- Edition profiles: choose target (MA-2 / 3 / 5 / 7, carrier edition) and apply that profile's limits, modes (FM16/FM32/ALL64), note ranges and bank tables. [all]

## 5.10 Detail checklists per tool

### 5.10.1 ATS-MA2 (SMAF, P and N editions)


#### 5.1 Checklist

| # | Requirement | Based on |
|---|---|---|
| 1 | Open SMF Format 0 (and drag and drop); report non-format-0 and invalid SMF; ideally also convert format 1 | um132_e p.12, p.62 |
| 2 | Save/open the output container (.mmf for SMAF; .mld for P/N) and re-open it for editing (the originals could not) | um132_e p.12 |
| 3 | Save the (filtered) SMF back as .mid | um132_e p.12 |
| 4 | Time Base choice 4, 5, 10, 20 ms, default 4, set before conversion; Reload to convert again | um132_e p.15-16 |
| 5 | Conversion with Channel Reserve (CC55), Bank Select MSB 122/123 and LSB, Program Change, CC7, CC1, CC10, Note On/Off, RPN 0:0 with CC6, Pitch Bend (not on drums), Tempo, Text, Cue Point START/STOP | Gl100_e p.4-10 |
| 6 | Velocity to Expression conversion with the 32-step dB table, suppressing unchanged values | Gl100_e p.8 |
| 7 | Reproduce all checks and messages with position aa:bb:cc (see Part 1 and the error list below) | um132_e p.56-64 |
| 8 | SMF Filter mode: channel checklist, priority to drums, limit by maximum polyphony, D/DA classification, log output, forcing presets and removing ADPCM; also compute Channel Reserve automatically | um132_e p.32-33 |
| 9 | Voice Assign Map with voice number, name, MSB, LSB, PC, key, operators, assigned MA2 channel, errors, red markers for undefined notes, piano roll color | um132_e p.17-18 |
| 10 | Type (FIFO type 0-4) display and size display | um132_e p.16 |
| 11 | MA2 ch Map with LED and vibration setting per MA2 channel; LED/vibration channel selection 1-12 and groups 1-4, 5-8, 9-12; note: no sync on pitch-bend notes | um132_e p.15, p.18-19 |
| 12 | FM voice editor with all parameters and ranges (Part 1.4), algorithm display for 2-op and 4-op, waveform display, keyboard audition with modulation/volume/velocity sliders | um132_e p.24-28 |
| 13 | Voice library with Normal and Drum maps, preset (read-only) and user voices, copy/paste/delete, rename (16 bytes), drag and drop, per-column and whole-map .vma load/save for FM and ADPCM, backup file, rebuild of preset-only library when corrupt | um132_e p.36-46, p.56 |
| 14 | Read VLF-MA2 and SVL-MA2 .vma banks (GM, category, ethnic; Chinese/Japanese ADPCM sets) | VLF_e p.4; SVL_e p.4 |
| 15 | ADPCM: import 16 bit mono 4/8 kHz WAV, 8k to 4k option, 4-bit ADPCM encode, 32 voices per file, one sampling frequency per file, assign to Drum PC 3-10 notes 0-12 and 92-127 | um132_e p.43, p.47, p.66 |
| 16 | ADPCM note editor: piano roll with scale 20-400% (up to 1000 s), drag to create, new/modify/delete, WAV drop, start/stop/gate/volume fields with TimeBase steps, overlap highlighting, edit-time error text | um132_e p.48-55 |
| 17 | ADPCM-only authoring with no SMF | um132_e p.15, p.48 |
| 18 | Validate ADPCM timing rules (1 and 2 TimeBase gaps, START/STOP rules, wrap rule) and gate time limit | Gl100_e p.12-13 |
| 19 | Contents info: SMAF fields (Class 0, Type 1, Code Type list, Copy Status 0/1/3, vendor, carrier, category, title, artist, lyricist, composer, arranger, copyright, managed group, management info, created, revised) and P/N fields (Code Type ANSI/UCS2, Protection 0/1, Title 50 B, Copyright 256 B, Data Info with <AUTH>, Data Created YYYYMMDD) | um132_e p.20-22; p_Um101_e p.18-19 |
| 20 | Import XF information header (XFln) and Copyright meta event text into info fields | Gl100_e p.16-17; p_Gl100_e p.14 |
| 21 | Playback with repeat, volume 0-127, seek, 1-second step, time display | um132_e p.13-14 |
| 22 | Re-convert automatically after each voice/info edit so playback is current | um132_e p.69 |
| 23 | Edition profiles: SMAF (2/4-op, 13-91 drums, ADPCM PC 3-10, 32 ADPCM), P (note ranges 21-108/24-84, master volume SysEx, 10 KB guidance), N (2-op only, ADPCM PC 2-10, 31 ADPCM, 150-byte ADPCM sequence limit, notes 85-91 unusable) | Part 3.1 |
| 24 | Operator budget checks: 16 notes of 2-op, 8 of 4-op, 32 operators, 4-op channels only on 1-4 and 9-12 with +4 exclusion, assignment order | um132_e p.56; p_Gl100_e p.17 |
| 25 | Model the START/STOP repeat semantics so that events before START are not re-run | Gl100_e p.10 |
| 26 | Warn on size, pitch bend cost, velocity expression cost, 66.044 s gate limit | Gl100_e p.8-11; p_Gl100_e p.6 |
| 27 | Status messages for open/save/convert success or failure | um132_e p.56 |
| 28 | Preserve preset voice names and drum names (GM order, 128 and 61 names) | um132_e p.67-68 |
| 29 | Optionally lift limits that were only tool restrictions (open existing SMAF for edit, multiple instances, path length) | um132_e p.7, p.12 |
| 30 | Check unknowns before building: wave memory budget for ADPCM, LED/vibration terminal modes (Japanese GL), chip-specific limits are not in these documents | SVL_e p.5; Gl100_j p.18 |

#### 5.2 Error and warning catalogue (rules revealed)

SMAF edition (um132_e p.56-64), grouped.

| Group | Message (abridged) | Rule |
|---|---|---|
| Cannot | Cannot assign a 4-operator tone | more than eight 4-op voices |
| Cannot | Cannot assign a 2-operator tone | 4-op plus 2-op voices must total 32 operators or less |
| Cannot | Cannot load fm_temp.vma / adpcm_temp.vma, Cannot create ... | library backup file broken; delete or rename and restart the library, a preset-only file is rebuilt |
| Cannot | Cannot find ADPCM data in vma file | song uses PC/key with no ADPCM data |
| Cannot | Cannot assign a drum channel | channels used up |
| Cannot | Cannot open SMAF file !! | extension not .mmf, ContentsClass not 0, ContentsType not 1, or not SMAF |
| Cannot | Cannot open SMF / vma / WAVE; Cannot save vma/SMF/SMAF | file in use or read-only |
| Cannot | WAVE: sampling frequency must be 4k/8k; 16 bit; mono | WAV input rule |
| MidiCh | Bank Select MSB incorrect | 122 or 123 only |
| MidiCh | Bank Select LSB out of range | 0-9 for 122; 0 for 123 |
| MidiCh | Control Change not supported; After Touch not supported; Pitch Bend not supported on drum channel | event rules |
| MidiCh | Program Change out of range on drum channel | 0-9 |
| MidiCh | Cannot assign a normal/drum tone or normal channel | too many voices or reserve exceeds available channels |
| MidiCh | Channel Reserve not specified / specified more than once / must equal number of assigned drum tones | CC55 rules |
| MidiCh | Program Change not specified / incorrect on normal or drum channel | PC rules, no PC during sound, none on drum mid-song |
| MidiCh | Cannot assign 4-operator and 2-operator on same channel | operator count changes on program change |
| MidiCh | Data Entry out of range (0-24); RPN LSB/MSB must be 0 / not specified | RPN rules |
| aa:bb:cc | Gate Time is 0; Gate Time too long (above 16511 x TimeBase) | gate limits |
| aa:bb:cc | Notes are overlapped (same note), overlapped on ADPCM channel | overlap |
| aa:bb:cc | Cannot assign Note in the channel | exceeds Channel Reserve |
| aa:bb:cc | Note Number out of range on normal channel (13 to 108) | note range |
| aa:bb:cc | Note On / Channel Volume specified incorrectly on ADPCM; 2 TimeBase from Note Off to Note On; STOP incorrect | ADPCM timing |
| Others | Not enough Memory; adpcm_temp.vma invalid or read-only; Either 4k or 8k only; Note On has no Note Off; Extension is not .mid/.mmf; SMAF/SMF invalid; Format of SMF must be format0; SMAF has no Note/Tone; WAVE invalid; All sub-windows must be closed; Player failed to load/play; SMF Filter failed; START/STOP incorrect; START incorrect (Note On before START); STOP incorrect (Note Off after STOP); No note message in SMF; Program Change out of range on ADPCM channel (use 2-9); Non-sounding voice is assigned; vma file is invalid | as named |

ADPCM edit-time messages (um132_e p.64): "ADPCM tone is not assigned", "The number of assigned ADPCM tones is out of range" (max 32), "Either 4kHz ADPCM or 8kHz ADPCM can be used", "Notes are overlapped on ADPCM Channel", "Time interval of 2 Time Base is required from Note Off to the next Note On", "Note is specified incorrectly on ADPCM Channel" (start/stop wrong or outside the displayed piano roll time range).

P edition list is almost identical; differences: references to S2M_P.dll/M2S_P.dll ("Cannot load S2M_P.dll and/or M2S_P.dll"), mld terms, "Cannot convert to mld file", "mld file is invalid", "No note message in mld file"; no SMAF-info errors (p_Um101_e p.45-51). N edition: adds "Cannot use 4 operator tone", "No BankSelectMSB / No BankSelectLSB", "Cannot find the FM data" (notes 85-91), "Illegal ProgramChange of the adpcm data", "ADPCM Message Over Error" (150 bytes), "No Effective MIDI data" (n_Um-j p.37-44).

#### 5.3 Open questions for the other studies

| Question | Why open |
|---|---|
| What does letter P stand for? | Never stated in the P documents (checked UM and GL text) |
| Exact on-disk MMF/MLD/VMA structure | Not described in these manuals |
| Terminal modes of LED/vibration | Only in Japanese GL (Gl100_j p.18-19); English GL omits them |
| Real wave memory of MA-2 | Only "storage capacity of MA-2AS (DMB-MA2)" mentioned (SVL_e p.5), no number |


### 5.10.2 ATS-MA3 (L and N editions)


Checklist derived from the MA-3 tools. "Needed" means a user could rely on it; items from the N edition are marked N.

#### 5.1 Input and conversion

- [ ] Import SMF Format 0 and Format 1 (Format 1 merged to 0), time base conversion to 48 ticks (read: GL-L p.6-7).
- [ ] SMF filter: honour exactly the event set of 2.6; ignore others; warn about ignored ones (the original does not warn) (read: GL-L p.8).
- [ ] Note range handling: 21 to 114 sounding on normal channels, 115 to 127 dropped with warning; Stream notes 0 to 12 and 92 to 110 on drum channels (read: GL-L p.9; UM-L p.81).
- [ ] Gate time: min 1 tick; overlapping same notes tied with a note; short notes warning (read: GL-L p.9-10; UM-L p.81).
- [ ] Channels 1 to 16 packed into 4 tracks; warn about wasted tracks (read: GL-L p.6).
- [ ] Tempo clamp 20 to 255; tempo changes; default 120 (read: GL-L p.7).
- [ ] Bank Select MSB 124/125 (N 122/123) with LSB rules and replacement rules for out-of-range banks (read: GL-L p.11; GL-N p.13).
- [ ] Program change rules: no PC during a sounding note in mono; auto PC at tick 0 when Stream notes inserted (read: GL-L p.10; GL-N p.12).
- [ ] CC set: modulation (x1/x2/x4/x8 table), volume, pan, expression, hold1, RPN 0 pitch bend sensitivity (0 to 24), mono/poly, pitch bend; ignore all-sound-off, reset-all-controllers, all-notes-off (N) (read: GL-L p.12-16; GL-N p.18-19).
- [ ] Meta: tempo, copyright, cue point START/STOP, marker Q00/Q0F (partial play), text meta XF header for title and composer (N) (read: GL-L p.17-18; GL-N p.21, p.28-29).
- [ ] SysEx: master volume, Stream wave panpot, Stream count, N: Stream pair, user event (read: GL-L p.19-20; GL-N p.25-26).
- [ ] Channel status meta (N) for vibration and LED per channel with 4 states (read: GL-N p.23).
- [ ] Export MLD with the 1-byte delta-time plus NOP encoding and report resulting size (SZ) (read: GL-L p.27; UM-L p.27).
- [ ] Open and re-save an existing MLD; MLD list with quick play (read: UM-L p.28).
- [ ] Reload from SMF while keeping assigned voices and Stream events (with confirmation) (read: UM-L p.15, p.82).

#### 5.2 Voices

- [ ] Voice List and Voice Assign Map model with bank/program/note keys; ALL and per-channel views; max 128 voices; blue ROM voices; change flag (read: UM-L p.33-35).
- [ ] Banks: normal preset 124/0, user 124/1 to 9, drum 125 preset kits and user kits 2 to 9; drum notes 13 to 91 (read: UM-L p.49).
- [ ] Copy, paste, paste-from-list menu, block import/export between list and map, Undo/Redo for those (read: UM-L p.20, p.36-37).
- [ ] Voice files .vm3 all and per bank; open and import with bank type check; MA-2 .vma import to user banks 1 to 9 and drum 1 to 8 (read: UM-L p.19, p.51-52).
- [ ] FM editor with all 32 listed parameters per voice or operator including algorithm, operator mute, copy/paste operator, listen to before-the-change, keyboard monitor with MV, velocity, N gate time (read: UM-L p.53-57).
- [ ] FM user waveforms WS15/23/31 from 1024 samples of a 16 bit mono file (N) (read: UM-N p.55).
- [ ] FM16 vs FM32 mode behaviour including 2-op restriction of ALG (read: UM-L p.54).
- [ ] PCM editor: load 16/8 bit mono AIFF/WAV up to 48 kHz, ADPCM 4 bit or 8 bit PCM encoding, root key note 60, Fs, loop point LP, end point EP, LP/EP auto adjust with message, EG, LFO, pan with PE, ROM/RAM selection with 7 ROM waves (read: UM-L p.59-62).
- [ ] Validation of OK button rules (loop range, one-shot EG check, wave height 1000 rule) (read: GL-L p.27).
- [ ] RAM size calculator with all costs of 3.2 and live display, 8176 limit (read: UM-L p.24).
- [ ] Voice library import for the VLF/VLP/VLW/VLD style .vm3 banks and sample .sm3 files (read: VLP-L p.3-4).
- [ ] Display of Pch Origin 0 or 1 and Note Origin A3 or A4 options (read: UM-L p.45).
- [ ] Drum features: DrumKey, key off marks (@), exclusive groups (42/44/46, 71/72, 73/74, 78/79, 80/81) (read: UM-L p.72).
- [ ] Key control exemption for voices flagged as drum-like (programs 115 to 127) (read: UM-L p.69).

#### 5.3 Stream PCM and effects

- [ ] Stream PCM Assign Map with 32 waves, WaveID, Fs, Note, Wave type, pan, size; import/export collection .sm3 (read: UM-L p.37-40).
- [ ] Convert 16 bit WAV/AIFF 4 to 16 kHz to 4 bit ADPCM; reject stereo or accept as pair per N; checks on Fs (4 kHz min, 16 kHz max for ADPCM), size warnings (read: UM-L p.38, p.79).
- [ ] Stream PCM edit view: two lanes, drag and drop placement, move, resize, lane change, velocity dialog, delete, colours for mono, stereo and unassigned (read: UM-L p.31).
- [ ] Reserve count 0 to 2 with RAM effect and the SysEx output; WT polyphony 8, 7, 6 consequence (read: GL-L p.20, p.23).
- [ ] Per-wave pan with set, clear, off; channel pan alternative with its restrictions (read: GL-L p.20-21).
- [ ] Stream pair (N) (read: GL-N p.25).
- [ ] Vibration and LED per channel and per stream lane (N) (read: UM-N p.29; SM-STM p.2).
- [ ] User events 0 to 15 with 100 ms spacing rule (N) (read: GL-N p.26).

#### 5.4 Management information

- [ ] Fields: Distribute allow/prohibit, MLD version (display), Code Type (L: UTF-8 or ANSI; N: Shift-JIS, UCS-2, UTF-8), Song Title (50), Date Created (8 digits), Copyright (255), Copyright Management Information (255), Data Management Information (255, lyricist) (read: UM-L p.43; UM-N p.44).
- [ ] SMF text/copyright meta feeds these fields (read: GL-N p.21).

#### 5.5 Checking and playback

- [ ] Emulator of the MA-3 sound engine with FM16/FM32, PCM 8 voices, 2 streams, play/stop/rewind/repeat, tempo 70 to 130 percent, key control -12 to +12 (not saved), phrase list modes Overall/Partial, jump to position in ms (read: UM-L p.23).
- [ ] Mixer: mute, solo (not saved), volume display (read: UM-L p.41).
- [ ] Channel mute and Ctyp (channel type) column; define the Ctyp codes (undefined in the manual) (read: UM-L p.29).
- [ ] DVA Checker: FM32 and FM16 polyphony overflow location plus sequence maximum, with text export (read: UM-L p.47).
- [ ] Event density report (AD, MD, MDP), density graph, selectable width 0.1 to 2.0 s, error thresholds 500 / 1000 byte/s with byte weights (read: UM-L p.26-27, p.42, p.45).
- [ ] Velocity Change: channels, STM, ALL, 50 to 200 percent, curves 20 log to 40 log and reverse (read: UM-L p.42).
- [ ] Master volume default 100; level metering advice (read: UM-L p.23; GL-L p.19).
- [ ] Event list and piano roll viewers with synchronised playback bar (read: UM-L p.30-32).
- [ ] File access log (read: UM-L p.44).
- [ ] Warnings and confirmations list in 3.7, including overwrite confirmations before voice-list changes (read: UM-L p.81-82).
- [ ] Preferences: mode, density width, origins, default directory (read: UM-L p.45).
- [ ] Shortcut keys of 1.6.16 (read: UM-L p.83-84).

#### 5.6 Things the old tool did not do and Edifon should decide on

- A numeric file size limit is not stated in these documents; Edifon needs the carrier limits from other documents.
- The Ctyp channel type values, exact ranges of FM envelope parameters, and the ROM voice bank mapping are not documented here.
- No MMF/SMAF output, compression choice, protection or "contents info" beyond the Edit Information fields exist in these tools; those come from other tools in the inventory.
- No composer/artist field exists in Edit Information (only via XF text meta in N).
- HV (voice synthesis script) is not part of MA-3; it appears only in the shared simple manual as an MA-5 tab ("HV") and a library VLH-MA5(J), together with AL parameters and VLA-MA5 (read: SM-VOICE p.4, p.6).


### 5.10.3 ATS-MA5 SMAF edition (with HVTool)


Checklist. Items marked (conflict) need a decision because documents disagree.

#### Files and conversion
- [ ] Import SMF format 0 and 1; refuse others with the stated reason; reload SMF while keeping voice and stream assignments.
- [ ] Export SMF containing only the honoured events; allow export of files without notes.
- [ ] Read and write .mmf as SMAF/MA-3 and SMAF/MA-5; open MA-3 files in MA-5 mode; reject MA-5 files in MA-3 mode; tolerate unknown chunks and ATSig mismatches with warnings; write a tool signature.
- [ ] New empty project that holds only stream PCM and/or HV.
- [ ] Drag and drop to open several .mmf; direct play from a file list.
- [ ] Read and write .vm3/.vm5, .sm3/.sm5, .hvs, .hs5, .hv5 (and .hvp); read library files per bank with the bank-must-match rule.
- [ ] Mode set: MA-3 / MA-5, FM16 / FM32 / ALL64, with the polyphony and feature table in 3.1; enforce HV, AL, stream disabled in ALL64.
- [ ] Time base choice 4/5/10/20 ms (explicit UI that the old tool lacked).
- [ ] Output limits: 256000 bytes, 20 ms to 2,000,000 ms, 260/59 byte path/name, with the same errors.

#### MIDI handling
- [ ] Honour exactly the event set in section 2.3 including defaults, ranges and invalid-on-drum/stream/HV exceptions; ignore the rest.
- [ ] Bank select remapping table (122/123 to 124/125, LSB to 1, Pch to 2, channel 10 default drum), 14-bit bank values, key control status rules.
- [ ] Tempo 10-1000, default 120; tempo not editable after import.
- [ ] Cue point, XF rehearsal mark to phrase list, channel status, AL and HV channel designation, karaoke channels and 16 sections, master volume, stream pan, user event.
- [ ] Note range 0-114, drop 115-127; tie overlapping same notes; mono-mode last-note rule; 115 microsecond note stagger.
- [ ] Velocity curve 40log (MA-5) vs 20log (MA-3) and a Velocity Change dialog with rate 50-200% and the two curves.
- [ ] Transpose -12..+12 saved in file; Key Control -12..+12 playback only; drum channels excluded.

#### Voices
- [ ] Voice List (Normal, Drum, HV tabs) and Voice Assign Map with C flag, TS bytes, WS15/23/31 usage, WaveID column, AL colours; 128-voice cap.
- [ ] Copy/paste/undo/redo; Paste Voice List; import/export between list and map; preset voices editable but not exportable to preset banks.
- [ ] Voice file open/save all or per bank; send bank to emulator/audition.
- [ ] FM editor with all parameters in 1.8.1 (algorithm, 4 operators, 29 waveforms plus 3 user waveforms of 1024 samples, LFO, KSL, DAM, DVB, FB, MULTI, DT, XOF, SUS, KSR, EAM, EVB, PE, DrumKey) and keyboard audition and "before the change" compare.
- [ ] PCM editor: load mono AIFF/WAV up to 48 kHz, 16-bit to 4-bit ADPCM, 8-bit PCM, LP/EP rules with auto-correction and the three envelope error rules, ROM/RAM, Fs, Wave ID, note 60 mapping, ROM waves RM0-6.
- [ ] AL editor (Group, Enable, Source FM/PCM/Noise, Resonance 0-31, filter EG with graph, key follow, LFO Freq/Depth 0-7, Reset, Mode, Freq FIX 1-4), 16-voice cap, mono channel rule.
- [ ] HV voice editor (basic voice, pitch shift, fixed pitch, 8 formants, WS, LFO/AM/VB, test script) and the 16 default voices.
- [ ] Voice libraries VLF, VLP, VLA, VLW, VLD loading and the bank-rules.

#### Stream PCM, LED, vibration
- [ ] Wave map up to 32 ids, mono and stereo, pan per wave (default 64 mono, PanOff stereo), export/import wave sets.
- [ ] Two-lane stream editor with reserve 0-2, drag, resize, move across lanes, velocity edit, delete.
- [ ] Bandwidth check 12 kB/s (MA-5) / 8 kB/s (MA-3) with the per-format byte formulas; accept the documented Fs ranges (conflict on stereo 8-bit upper Fs and on error text).
- [ ] Per-channel VS and LED flags, stream channel-status, blink rate preview (LED 4-18 Hz, MTR 0.5-2.25 Hz).

#### HV
- [ ] HV bar/mode, HV channel flags, HV sequence track, script map of 64 with ID = note 0-63, 100 ms spacing, 100-byte clause check, header required, copyright flags (Not Savable/Editable/Transferable), Optimize/Adjust, Multi HV-Script files, HV#J and HV#G (converted to J on save), word library and word assist (HVTool functions).

#### Management info
- [ ] Edit Information fields 1-17 (class, type, code type, language, vendor, carrier, category, title, artist, lyricist, composer, arranger, copyright, management group, management info, creation date, revision date), Shift-JIS/Latin-1/EUC-KR/UTF-8, XF text header import (L1/JP/KR), Copy/Edit status flags Edit/Save/Trans.

#### Checks and diagnostics
- [ ] Live RAM size (RS) with the byte formulas in 3.2 and 8176/8192 limits.
- [ ] Density report AD/MD/MDP with byte costs per event, width 0.1-2.0 s, red warning and save block; density and STM graphs.
- [ ] DVA checker per mode with text output.
- [ ] All messages in 3.7 as rules, with their causes; confirmation dialogs for overwrite and delete.
- [ ] Event list, piano roll with controller and cue lane, mixer (mute, solo, vol), file access log, karaoke dialog with option data up to 64 KB.
- [ ] Preferences: emulator playback frequency 48/44.1/32/22.05 kHz, Pch origin 0/1, Note origin A3/A4, default directories, density width.
- [ ] Shortcuts in 3.9.


### 5.10.4 ATS-MA5 L, S and N editions


Checklist derived from PART 1 to PART 3. Items tagged (L/S), (N), or (all).

#### 5.1 Project and file handling
- [ ] Import SMF Format 0 and Format 1 (convert 1 to 0), reload from SMF while keeping voice, stream and HV assignments; export to SMF with only guideline events; allow export of files with no notes. (all)
- [ ] Open and save the MA-5 content file (MLD for L/S, MFi for N) with size check 256000 bytes, path 260 bytes, N file name 59 bytes, total length at least 20 ms; refuse or warn exactly where the originals did. (all)
- [ ] Create new files without an SMF (stream-only, HV-only). (all)
- [ ] File list with multi-file drop and Direct Play; play list of several songs; delete from list. (all)
- [ ] Read and write voice files .vm3 and .vm5 (whole list and per bank), stream files .sm3/.sm5, and for HV .hvs, .hs5, .hvp, .hv5. (all / N)
- [ ] Recent/default directory setting; file access log. (all)

#### 5.2 Score, channel and event model
- [ ] 16 channels in four 4-channel tracks; channel types Ctyp (No-C, Melo, No-M, Ryh); per channel KS, VS, LED, AL, HV, Mute, Solo; change flag vs voice list. (all)
- [ ] Honour only the guideline event set and its ranges (note 21-114 / drum 13-91 / stream 0-12, 92-110, velocity curve 40log, CC 0/32, 1, 7, 10, 11, 64, 6/38, 100/101, 126, 127, 74, 71, PC, PB MSB only, tempo 20-255 clamp, Q00/Q0F, START/STOP, FF 02, AL channel, HV channel, channel status, master volume, user event, stream wave pan, stream count, title (N)); ignore the rest; fixed time base 48 with tick conversion. (all)
- [ ] Mono mode (legato), poly mode, 1.5 ms rule, program change during note error, Hold 1 with SUS, pitch bend sensitivity RPN, modulation depth steps x1/x2/x4/x8. (all)
- [ ] Piano roll (zoom, part tabs, controller lane, note bars, playhead sync), event list with Tick, Ch, Type, Value1-3, score view. (all)
- [ ] Cue point editing (Start/Stop, Q00/Q0F in N), with the creation rules. (all)
- [ ] Velocity change (channel, STM, ALL; 50-200 %; two curves); Transpose (+12 to -12 normal channels only); key control +12 to -12 and tempo 70-130 % for audition. (all)
- [ ] Mixer: bank, program, mute, solo, volume per channel. (all)
- [ ] Event density meter with AD / MD / MDP, widths 0.1-2.0 s, 500 / 1000 byte/s save block. (all)
- [ ] Polyphony check (DVA Checker) with both modes and text output; live indicator preferable. (all)
- [ ] RAM size report (RS and RS for Java), 8192 bytes, per-voice TS column. (all)

#### 5.3 Voices
- [ ] Voice banks: normal 124 (LSB 0 default, 1-9 user), drum 125 (program 0 Drum1, 1 Drum2, 2-9 user), bank-select replacement table, default GM level 1 melody map, Drum1/Drum2 maps, "@" key-off voices, exclusive groups. (all)
- [ ] Voice Assign Map (max 128 voices, per channel view), Voice List (normal, drum, HV), copy/paste, paste-from-list menu, import/export to list, bank import/export, undo/redo. (all)
- [ ] FM editor: 2-op and 4-op algorithms (FM32 restricted to 2-op), all operator parameters and tables (MULTI, DT, KSL, DAM, DVB, FB, WS 29+3 user waves, XOF, SUS, KSR, EAM, EVB), LFO 4 values, panpot 0-31 with PE, DrumKey, operator copy/paste, Op OFF, before/after toggle, on-screen keyboard with MV and velocity. (all)
- [ ] User FM base waveform load (1024 samples, 16-bit mono), shared usage tracking and 2048 byte cost. (all)
- [ ] PCM editor: load mono AIFF/WAV 8/16 bit, ADPCM/PCM encoding, ROM wave choice (7), RAM, Wave ID, Fs at note 60, LP/EP with automatic rounding rules for 4-bit and 8-bit, EG validity checks, one-shot DC checks. (all)
- [ ] AL editor: Group, Enable, Source FM / PCM / Noise, resonance 0-31, Fc0-Fc4 and four rates with graph, key follow, LFO (Triangle, S&H; enable, reset, freq 0-7, depth 0-7), Freq.FIX 1-4 with Key and Fine, 16 AL voice cap, AL channel mono behaviour, CC74 and CC71 control. (all)
- [ ] Voice library import (VLA, VLP kits, VLF, VLW, VLD, VLH) with the same file semantics; both all-voice and bank-unit data types; 4-op sets only in FM16. (all)

#### 5.4 Stream PCM
- [ ] Assign map of 32 waves with ID to note mapping, Fs, size, mono/stereo, pan; New/Delete; import/export stream file. (all)
- [ ] Decode WAV/AIFF 16-bit and 8-bit paths, encode to 4-bit ADPCM, rate rules per variant, stereo as two IDs (not at 32), warnings for size and rate. (all)
- [ ] Stream lanes: upper and lower, drag, move, resize, velocity edit, delete; reserve 0/1/2 with RAM 0/1024/2048; stream VS and LED. (all)
- [ ] Wave pan (set, clear, off) as SysEx and as map field; channel pan interaction; stereo playback with count 1. (all)

#### 5.5 HV (N)
- [ ] HV channel flag (placeholder note), HV Sequence lane (IDs 0-63), HV-Script assign map (64) with edit dialog (header, copyright flags, adjust, optimize, 100-byte segments, 100 ms spacing), HV voice list (10 x 128), HV Extend Voice Map (16), HV voice editor (basic voice 0/1, pitch shift, fixed pitch, prosodic volume, 8 formants, WS, LFO, AM, VB), play with script ID. (N)
- [ ] HV channel behaviour: mono, later script cuts earlier, allowed controls only (volume, pan, expression, pitch bend, bend sensitivity), VS/LED sync with script, total voices 35 / 51 (34 / 50 with AL). (N)
- [ ] Mobile Type switch with its HV availability rule; reconcile N900 vs N506 conflict explicitly. (N)

#### 5.6 Contents information and output
- [ ] Information dialog: Distribute allow/prohibit, version display, code type (UTF-8; Shift-JIS and UCS-2 in N), title 50, creation date 8 digits, copyright, information 255, data management 255 (lyricist). (all)
- [ ] Output Format selection per target; Mobile Type; Contents Mode FM16 / FM32 / ALL64 with polyphony tables and RAM models. (all)
- [ ] MFi/Multi check mode that enforces the halved resources (8 channels, 2560 bytes, ids, FM16 only, no AL/HV/LED/stereo, no Q00/Q0F). (N)

#### 5.7 Audition and emulator
- [ ] Software emulation of FM, PCM, AL filter, stream, (HV) with emulator rate 48 / 44.1 / 32 / 22.05 kHz; real-time voice edit audition; LED and motor blink simulation (rates in 1.4); repeat; start/stop; phrase list overall/partial. (all)
- [ ] Preference: Pch Origin 0/1, Note Origin A3/A4, density width, default directory. (all)

#### 5.8 Validation messages to reproduce
- [ ] All rule-bearing errors in 3.6 with conditions: density, RAM, size, path, total length, PC during note, EG checks, LP/EP, WS15/23/31, AL 16, wave limits, stereo ID, 4-op paste in 2-op mode, mono same-time notes, note range 115-127, voice count over 128. (all)
- [ ] Improvements the originals lacked (suggested by the pain points, not stated as features): live polyphony and density display, a single voice store, merging the list and map, automatic fixes for EG and loop errors, a guideline conformance check at import with per-event report.


### 5.10.5 ATS-MA7 SMAF / SMF Multi edition


Checklist derived from Parts 1 to 4. "Doc" column is where the requirement comes from.

#### 5.1 Files and projects
| # | Requirement | Doc |
|---|---|---|
| 1 | Open Standard MIDI File Format 0 and 1 (track redistribution: master track, 16 normal tracks, 16 audio tracks, discard track 34+, discard Format 1 track-1 channel data, 11th/27th track as channel 9) | GL-SMAF p.43-44, p.25 |
| 2 | Read and write SMAF *.mmf (import and export), and write SMF with voice data (SMF Multi) | UM160e p.15 |
| 3 | Project file holding contents + library (voices, waves, audio, HV, 3D, effects, information), with separate load of Contents or Library and separate save | UM160e p.15; UM160j p.17 |
| 4 | Multiple documents open, copy/paste between them | UM160e p.12 |
| 5 | Import legacy voice banks (vm5, vm7), export vm7; audio banks sm5/sm7; effect files sf7; HV voice hv5/hvp; Multi HV-Script hs5; script hvs; 3D CSV; voice CSV export; Karaoke option data blob (1..65533 B) | UM160e p.15, p.30-35, p.48, p.54, p.67 |
| 6 | Replace-versus-retain SMF re-import preserving chosen groups | UM160e p.15 |
| 7 | Window layout presets (5), settings presets (default + A to E) | UM160e p.17, p.19 |

#### 5.2 SMF conversion rules
| # | Requirement | Doc |
|---|---|---|
| 8 | Honour the event set in 2.2 and ignore everything else, with the stated defaults | GL-SMAF p.21-41 |
| 9 | Apply Bank Select substitution (Table 4), 14-bit bank notation, drum/audio note split (13..91 drum, 0..12/92..110 audio), default drum channel 10 | GL-SMAF p.24-25 |
| 10 | Setup measure and Start/End point handling; Track End; time base 4 ms; tempo range; total length 20 ms to 2000 s | UM160e p.9; GL-SMAF p.10, p.35, p.52 |
| 11 | SMF Multi mode: Format 0 recipe (tick 0 tempo 240, 1/4, GM1 System ON), GM reset handling, reduced event set | GL-SMF p.9, p.15, p.29 |
| 12 | Information from XF header text and copyright meta; languages L1/JP/KR; one-time events | GL-SMAF p.35, p.54 |

#### 5.3 Voices
| # | Requirement | Doc |
|---|---|---|
| 13 | Normal and Drum voice libraries (MSB 124 LSB 0..9 x 128, MSB 125 PC 0..9 x notes) with default GM maps and ROM map semantics | UM160e p.29-30, p.91 |
| 14 | FM editor: 2-op and 4-op, algorithms 0 to 7, per-operator EG/modulation/waveform/Freq FIX, LFO, panpot, Filter EG, resonance, key follow, operator mute | UM160e p.57-60 |
| 15 | PCM editor: wave assign with up to 5 multibank blocks and border notes, elements, Fs/loop/end limits, amplitude EG, filter EG, pitch EG, drum key | UM160e p.61-65 |
| 16 | Voice wave list 0..127 with WS15/23/31 and ROM waves, 4-bit ADPCM/8-bit/16-bit import with conversion, delete-protection when in use | UM160e p.32, p.45 |
| 17 | RAM estimator with the per-voice byte table, shared waveform counting, 16,382 limit, update triggers, per-voice TS display | UM160e p.22, p.47 |
| 18 | Keyboard audition, before/after compare, all sound off; voice CSV export | UM160e p.65, p.30 |
| 19 | Library to Contents copy/import/export of voices with change flag | UM160e p.46-47 |
| 20 | Warn on PCM loop-end residue, positive-only FM waveforms, filter/pitch EG rate rules | GL-SMAF p.45-46 |

#### 5.4 Audio and effects
| # | Requirement | Doc |
|---|---|---|
| 21 | Audio list of 32 IDs mapped to notes 0..12, 92..110; mono/stereo; ADPCM/PCM8/PCM16; binaural flag; per-wave panpot | UM160e p.49; GL-SMAF p.41 |
| 22 | Enforce stream byte-rate limit (24 kB/s with overlap summation) and 2-voice audio polyphony; warnings on send level / SFX change during audio | UM160e p.50; GL-SMAF p.50-51 |
| 23 | Audio note placing on track view (add, move, resize), automatic note creation on paste | UM160e p.39, p.43 |
| 24 | SFX1/SFX2 library (presets + 9 user slots per type), editor with Base type, Return, Pan, To Reverb, serial/parallel connection, 32 params each; mid-song change events with the 50 ms / 20 ms rules | UM160e p.37, p.74; GL-SMAF p.42, p.46 |
| 25 | Mixer: channel volume, pan, D/R/C sends, mute, solo, adjustment modes, send mute/clear | UM160e p.80 |
| 26 | CC defaults: Dry 127, Reverb 40, Chorus 0; send level percentages | GL-SMAF p.29 |

#### 5.5 3D, HV, Karaoke, device control
| # | Requirement | Doc |
|---|---|---|
| 27 | 3D patch (LR/ID0..3, initial positions), 3D pattern editor with spherical and Cartesian entry, 256 points per ID, CSV import/export with the stated rounding, split/join, time signature events, position viewer | UM160e p.66-73; GL-SMAF p.48 |
| 28 | 3D Initial Path reservation at song head; path change mid-song with mute; Binaural for audio only | GL-SMAF p.38, p.47 |
| 29 | HV: track assignment (one), HV notes 0..63, HV-Script editor with symbol palette, 100-byte clause checks, G to J header conversion, HV voice editor with 8 formants, 100 ms spacing check | UM160e p.75-77; GL-SMAF p.49; HV-GL100e p.5 |
| 30 | Karaoke guide channel bit mask, up to 16 scoring sections, option data | GL-SMAF p.39 |
| 31 | Track status: VS, LED R/G/B per track, KS for HV; Channel Status meta; preview blink settings | UM160e p.53; GL-SMAF p.37 |
| 32 | Preview helpers: tempo control 25 to 400 %, key control -12..+12, playback rate selection, peak gain, peak meter, headphone/speaker output mode | UM160e p.19-20, p.24 |

#### 5.6 Verification and export gates
| # | Requirement | Doc |
|---|---|---|
| 33 | Meters: RAM, event density (AD, MD, MDP, STM), total length, size; block save on violation | UM160e p.22-24 |
| 34 | Contents flags Edit/Save/Trans for Copy and Edit status; information fields (18 items), code type and language type | UM160e p.21, p.27 |
| 35 | Per-event editing for 3D pattern, 3D movement, SFX change, Karaoke interval, 3D path change, HV note, audio note with cut/copy/paste/delete/undo/redo | GL-SMAF p.15 |
| 36 | Decide, with Yamaha spec owners, behaviours the documents leave unclear: tempo minimum (10 vs 4), path change mid-song, RAM table row mapping, Code Type values, Format Sub Type letters, Replace SMF groups | Part 4.3 |

#### 5.7 Not covered by these documents
Specific bytes of the SMAF *.mmf container, compression/save options, exact numeric ranges of FM and PCM voice parameters (figures only), effect parameter lists per base type, sub type letters, Code Type list, and the definition of ".mld version" are not in the text I read. Figures (images) were not visible in the text files.


### 5.10.6 ATS-MA7 MFi edition and MCP-MA7


Checklist, derived from Parts 1 to 4. "Must" means a user of this tool relied on it; "should" means convenience; items about MFi are only relevant if Edifon targets that format.

#### 5.1 Input and project

- [ ] Import SMF format 0 and 1; redistribute to 16 normal + 16 audio tracks plus master with the format 0/1 rules, drop tracks above 33 and track-1 channel messages (GL130 p.30-31). (must)
- [ ] Import an existing MFi (*.mld) back into the editor (UM130 p.15). (should)
- [ ] Import/export project database (m7p-like) with whole-contents, library-only, contents-only loading (UM130 p.15). (must)
- [ ] Replace SMF: re-import an edited SMF while keeping or replacing each class of settings (UM130 p.15). (must)
- [ ] Multiple projects open, copy/paste between them (UM130 p.12). (should)
- [ ] Read XF text and copyright meta from SMF into content information (UM130 p.82). (must)
- [ ] Voice file import (vm5, vm7) and export (vm7); audio list (sm5/sm7), effect (sf7), HV (hv5, hvp, hs5, hvs), 3D (csv) files (Part 1.2.3). (must for libraries)

#### 5.2 SMF interpretation

- [ ] Honour exactly the event set of GL130 Table 2 with listed defaults and ranges and ignore everything else (Part 2.3).
- [ ] Bank select replacement table, default bank/drum behaviour, program change after bank, mono-mode before first note, loop meta (4 IDs, count 0..15), Q00/Q0F partial play, START/STOP, tempo, time signature, native metas (channel status, HV channel, 3D initial route), universal and native exclusives (Part 2.3).
- [ ] Note range rules per channel type (normal 21..114, drum 13..91, audio 0..12 and 92..110), HV notes 0..63 mapped to script IDs.
- [ ] Combine fine/coarse/master tuning with pitch bend and drop tuning beyond +/-2400 cent.
- [ ] Reproduce conversion errors and warnings (Part 3.5) and the actions they take.

#### 5.3 Voices

- [ ] FM 2-op/4-op editor with algorithm 0..7, operator EG (AR, DR, SR, RR, SL, TL), XOF, SUS, KSR, EAM, EVB, MULTI, DT, KSL, DAM 0..3 (1.3/2.8/5.8/11.8 dB), DVB, FB, WS, Freq FIX, LFO, pan, channel-pan-off, operator mute, drum key.
- [ ] Filter EG with Fc0..Fc4 and four rates, key follow, LFO, resonance; graph editing.
- [ ] PCM voice editor: wave assign with up to 5 multi-bank blocks and border notes, per-element Fs/LP/EP with ADPCM/8/16-bit end-point rules, amplitude EG with KSO, pitch EG, keyboard monitor C-1 to G9 with MV, Mod, Vel, "before change" A/B, All Sound Off.
- [ ] Normal bank 124 (LSB 0..9), drum bank 125 (program 0..9), per-note drum voices, library of default GM voices, lock rule for default voices.
- [ ] Voice wave library with ADPCM 4-bit/PCM 8/16 import and conversion, ROM wave list RM0..28, FM basic waves WS15/23/31, list of voices using a wave.
- [ ] Bulk send to emulator, selective on/off, text export of voice parameters.
- [ ] Library to Contents voice copy, change flag, per-voice RAM display.

#### 5.4 Audio, HV, effects, 3D, device

- [ ] Audio list up to 32 mono/stereo ADPCM waves, Fs 4000..16000 Hz, note mapping, Binaural/Tempo/Pitch flags, audio pan exclusive, 2-voice limit, audio track editing (add, drag, length).
- [ ] HV: channel designation, HV voice editor (8 formants, pitch shift, fixed pitch, prosody), HV-Script editor with symbol palette, optimizer, 100-byte clause check, 100 ms spacing check, 64 scripts per content, 640 in library, import/export.
- [ ] Effects: SFX1 reverb type and SFX2 chorus type, presets plus user slots, Return/Pan/To Reverb, mid-song change on the master track, send-level protection warnings, mixer start-of-song D/R/C with three adjustment modes.
- [ ] 3D: 4 virtual sources, pattern editor (spherical and cartesian input, XZ/XY views, 256 points per ID), CSV import/export with the strict format, patch (channel to route) editor, mid-song route change, initial route reservation, splitting/joining patterns on the master track.
- [ ] Track status per channel: KS, VS, LED (R/G/B bits), Solo, Mute, HV; channel status meta generation; LED and vibration blink preview periods.
- [ ] Content information: protection, code type, title, date, copyright, author, provider (and any fields for other targets).

#### 5.5 Checks and output

- [ ] Real-time checks: RAM 16,382 B, event density (500/1000 Byte/s, selectable window), total length > 20 ms, stream PCM unit bytes, TL/SZ, with blocking errors before save.
- [ ] Export MFi (*.mld) with 4 ms timebase; reflect effects, 3D, HV, LED/vibration; do not reflect Solo/Mute/TC/KC.
- [ ] Player: list files, play SMF/MFi/SMAF, repeat modes, seek, frequency 48/44.1/32/22.05 kHz, tempo %, key -12..+12, LED/Vib blink display, multi-play of 4 sequences with 3D resource assignment, list file save/open, jump to editor on double click.
- [ ] Output mode headphone/speaker, peak meter log/linear, peak gain -12..0 dB, volume presets A..E, window layouts A..E.
- [ ] Preferences: Pch origin 0/1, note origin A3/A4, 16-bit conversion mode, input/output folder mode, density window.

#### 5.6 Things the old tool did not do well (opportunities)

- Edit notes inside the tool and remove the Virtual MIDI/sequencer hand-off.
- Replace raw hex meta/exclusive entry with forms (still emitting the same bytes).
- Show RAM accounting per row and sum correctly.
- Offer overwrite of registered waves, in-place conversion of audio to the allowed ADPCM range.
- Resolve the UM/GL contradictions (tempo range, MIDI port) explicitly in settings and help.
- Provide handset-accurate 3D and wide/DRC audition rather than pan/volume simulation.


### 5.10.7 SMAF Phrase Authoring Tool L1 and L2


Checklist built from Parts 1 to 4 (each line is something users of these tools relied on).

SMF import and conversion
- [ ] Import Format 0 and Format 1 SMF (.mid/.MID); drag and drop; reload after external edit (um-L2 p.12; um-L1 p.11).
- [ ] Convert with fixed 20 ms time base using SMF resolution and tempo map, including tempo changes (range quarter 10 to 1000) (gl-MA3 p.5).
- [ ] Honour: Note On/Off, Program Change, Bank Select MSB/LSB, Modulation CC1, Pan CC10, Expression CC11, Volume CC7 (L1 style), Data Entry/RPN 0:0 pitch bend sensitivity, Pitch Bend, Channel Reserve CC55, tempo, text (XF header), copyright FF02, START/STOP cue points, User Event SysEx and note-based UserEvents.
- [ ] Report a clear rule-based error list at the exact measure:beat:tick position (L1 error style "aa:bb:cc MidiCh *").
- [ ] SMF filter mode: reduce an arbitrary SMF to a convertible one by channel selection, preset-voice substitution, log output; save the filtered SMF.
- [ ] Bank 122/123 to 124/125 remap, drum note offset +2 for MA-5 drums, channel 10 defaults.
- [ ] Slur/tie handling (1 tick overlap, merge overlapping same notes), monophonic Channel Reserve semantics (mute oldest note; drum: first come note numbers).
- [ ] Split 16 channels into up to 4 Phrase outputs by a per-channel assignment, with per-phrase voice and RAM accounting, blank assignment as an error.
- [ ] Velocity change tool (channel/STM/ALL, 50 to 200 percent, two log curves).

Voices
- [ ] FM 2op and 4op voice editor with every parameter above: MULTI, DT, KSL, TL, AR, DR, SR (L2), SL, RR, WS 0 to 7, DVB, DAM, VIB/EVB, EAM, EGT, SUS, XOF, KSR, FB 0 to 7, ALG, Op.OFF, LFO 0 to 3, Panpot 0 to 31 with PE, Drum Key 0 to 127; keyboard audition with modulation, volume, velocity.
- [ ] Voice Library / Voice List: normal and drum maps, presets read-only, user banks (L1 LSB 2 to 9, PC 3 to 10 drums; L2 bank 124/125 maps), copy/paste/drag-drop/delete, rename (16 bytes), per-column and whole-library save/load, Import/Export Voice List, Paste Voice List, undo/redo, change flag against library.
- [ ] Read and write voice files .vma, .vm3, .vm5 (and keep MA-3/MA-5 separation); read bundled libraries (VLF-MA3, VLP-MA3, VLP-MA5, VLW-MA3).
- [ ] PCM voices: load mono WAV/AIFF, convert to 4-bit ADPCM, optional 8-bit PCM, note 60 reference, Fs edit, LP/EP with automatic correction and the error checks, XOF/SR/DR/RR rule checks, ROM drum waves (7), up to 128 waves, RAM accounting.
- [ ] Voice cost accounting: 16 B (2op), 30 B (4op), 14 B (PCM) per voice, warning at 1792 B per phrase.

Limits and checks
- [ ] 256000 byte file limit, 2000000 ms length limit, 128 voices per map, 4 channels/phrase, 16 voices per phrase (MA-5), event density AD 500 / MD 1000 B/s (6/3/2/3/n+2 bytes per event type), save blocking, 59/260 byte name/path limits.
- [ ] L1 limits as a profile: 4 tones, total channel reserve <= 4, 32 operators, 8 four-op voices, notes 13 to 108, drum notes 16 to 91, gate time 16511.
- [ ] Mode profiles: MA-3 (4 voices/phrase, no PCM), MA-5 FM16, MA-5 FM32; block opening MA-5 files in MA-3 mode.

Content information and save
- [ ] Information fields: Class (0), Type (240 for Phrase), vendor, carrier, category, title, artist, lyricist, composer, arranger, copyright, managed by, management info, created/modified dates, phrase info, code type (Latin 1, Shift-JIS, EUC-KR, HZ-GB-2312, Big5, KOI8-R, TCVN-5773, UTF-8) and language for UTF-8.
- [ ] Copy status (savable/transferable 0, savable/untransferable 1, unsavable/untransferable 3) and L2 Edit/Save/Trans check boxes.
- [ ] Save .spf, open .spf/.mmf Phrase; export SMF with only guideline events; round-trip bank/program conversion rules (Tables 5 and 6).

Playback and viewing
- [ ] Emulated playback at 48 kHz (44.1/32/22.05 selectable) with player controls: play/stop/rewind/fast-forward 1 s, repeat, position in ms, volume 0 to 127, per-channel mute, tempo and key control (not saved), direct playback of .spf file list.
- [ ] Score views: piano roll, event list, per-channel/phrase tabs, controller view, event density graph, start/stop handling and repeat-state rules (START/STOP).
- [ ] Display options: Pch origin 0/1, Note origin A3/A4; default directories; file access log; undo/redo; the listed keyboard shortcuts.

Authoring helps the manuals imply
- [ ] Hint when drum channels exhaust parts; automatic suggestion of Channel Reserve value; warn on 4op at Program Change 1; warn on notes at same time as volume events (22 ms), UserEvent spacing (100 ms), repeat state mismatch, pitch bend data growth, velocity data growth.
- [ ] Wait to be decided from other sources: LED/vibration, HV script, stream PCM in Phrase (not documented in these manuals); M5N export format; ATSig information chunk (written by the tool, version/vendor checked on open).

