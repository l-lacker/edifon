# Yamaha emulator DLLs: programming interface

How Edifon's 32-bit engine host drives Yamaha's MA-5 and MA-7 chip emulators natively: offline rendering,
seeking, looping, live MIDI, lamp / motor / position. Every statement carries how it is known:

- **measured**: run on this machine with the harness in `D:/GitHub/edifon-ref/scratch/engine-api/` (section 9), on
  the files named;
- **read**: from disassembly (pefile + Capstone, scripts in `scratch/engine-api/tools/`) or a named document or source;
- **assumed**: not checked.

Addresses are RVAs (offsets from the module base) in the build named. "2.0.1.4" is M5_EmuSmw5.dll 2.0.1.4 with
M5_EmuHw.dll 1.5.5.0 (ATS-MA5-SMAF I140 HVTool folder), "1.6.0.2" is M7_EmuSmw7.dll 1.6.0.2 with M7_EmuHw.dll
1.12.0.0 (MCP-MA7 1.6.2). The harness driving these two pairs reproduces polyfon's reference renderers exactly
(section 9); for the MA-5 pair polyfon names 2.0.1.4 / 1.5.5.0 as its source (read: polyfon engine.md).

Sources used besides the DLLs (read): `masound.h` 3.0.8 (2004-01-30, the MA-5 middleware header, in the public
repository 172625145/Kingmos-GUI, `include/masound.h`); the MA-3 middleware sources `masound.h`, `marmdcnv.c`, `masndseq.h`,
`macnvprf.h` (public repository wegi1/MA3_YMU762_AND_DISCOVERY_F407VG, folder `YMU762`; the same files are in
denjhang/MA-3-MegaMod); a Ghidra export of an ARM build of the MA-7 middleware (denjhang/libsmaf,
`docs/ghidra_ma7_arm64`); polyfon `docs/engine.md`, `engine/rt/engine.c`, `engine/tools/ref.c`, `m7ref.c`, `render.c`. Copies of
the third-party files are in `scratch/engine-api/ext/`. Third-party claims (SGHemu's `MA5libs/doc/README.md`,
vavi-apps-mfiplayer's `m5live.c`) were used only as leads and are marked where they agree or not.

## 1. The DLLs

### 1.1 Builds found in edifon-ref

Every distinct build under `D:/GitHub/edifon-ref/installed`, `D:/GitHub/edifon-ref/yamaha` and the corpus folder (measured:
`tools/pumpscan.py`, SHA-256 of the file). "Pump" is the RVA of the sequencer pump found by the worker-loop
signature of section 2.4. "Copies" counts identical files; one path is given.

| File | Version | Size | SHA-256 | Pump | Copies | Example path |
| --- | --- | --- | --- | --- | --- | --- |
| M5_EmuHw.dll | 1.5.0.0 | 1019904 | `7b9b13703a37576dd274af4b8dd62f742f5d14229a41ee4475c6f24d650df62c` | - | 1 | installed/Becky! HV Plugin/BeckyHVPlugin-100-j/Installer/B2/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.5.1.0 | 1019904 | `b0b46d93c93c177f6f67f89d221178c084fcf24bb0b0c8b121e76cb53e4c3ea1` | - | 1 | installed/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-P-131-e/ATS-MA2/MA2AT/ATS-MA2-P/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.5.2.0 | 1019904 | `52121703cb50c4dfaa41b932d0c4994b7f14a29b3afd1698ecde5c8ecf0224a1` | - | 1 | yamaha/SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-N-I230-j/HVTool/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.5.3.0 | 1019904 | `c85c3be4b6de3407503d43e06e4ba63dc4b99af484f6c6ca12c793be3e4fb6e0` | - | 2 | installed/HV-Script Decorator/HVD-121-j/Installer/_t_@_C__/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.5.5.0 | 1019904 | `953a01844c11b092e40f453886be857259266e231123eb87a3dfc49267ebff51` | - | 10 | installed/SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/Installer/YAMAHA/MA3_AT/ATS-MA3-L/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.5.6.0 | 1036288 | `665c88dffb84e038298aa159eca36ff5e251a7e408095cc9aabc288a5e0c45ad` | - | 6 | installed/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/ATS-MA2/YAMAHA/MA2AT/ATS-MA2/M5_EmuHw.dll |
| M5_EmuHw.dll | 1.6.0.0 | 1097728 | `f2702720d01730b3555d042cd22edd5ff58066b59da8f11241236170f26c4732` | - | 5 | installed/MidRadio/Yamaha MidRadio 7.2 (SMAF Playback).msi/YAMAHA/MidRadio Player/M5_EmuHw.dll |
| M5_EmuMapi30.dll | 1.3.0.15 | 516096 | `914b38f60f7d9aa0b326cb84f1dffce2a087b59dded6a11522cbbd719f18d81d` | not found | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/DefaultComponent/M5_EmuMapi30.dll |
| M5_EmuMapi30.dll | 1.3.0.17 | 520192 | `c6f7dfdf8770aedffd6e9dd22f0212cd2d324245fc590fd3a7e83108858ccafc` | not found | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-751-g/exe/DefaultComponent/M5_EmuMapi30.dll |
| M5_EmuSmw5.dll | 1.4.0.1 | 1622016 | `86682453a48726dee58473ba87ea9c557b98cffb0fe85a73fc50732f290c34b0` | 0x1330 | 1 | installed/Becky! HV Plugin/BeckyHVPlugin-100-j/Installer/B2/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.0.1.0 | 2027520 | `0e31ef0103ef6ee387866ee93e0dcbf14bcc5787b940bba8bb2a8968da420e53` | 0x1330 | 1 | installed/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-P-131-e/ATS-MA2/MA2AT/ATS-MA2-P/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.0.1.1 | 2027520 | `07aae50d7ea6c37c98841071ffe620b4af3dcc03c368b952d5d158dd65eb0346` | 0x1330 | 3 | installed/HV-Script Decorator/HVD-121-j/Installer/_t_@_C__/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.0.1.4 | 2027520 | `76630ad519f0e357c7ce39254feb0e2342bc7995b9f5727220d4e024fbd6d299` | 0x1330 | 10 | installed/SMAF Authoring Tool/ATS-MA3-SMAF/ATS-MA3-L-100-e/Installer/YAMAHA/MA3_AT/ATS-MA3-L/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.0.1.6 | 2052096 | `d6f890ba045351810c032e469b09a4f9d2870494d8acc07da023abf0cec96a3a` | 0x10c0 | 4 | installed/SMAF Authoring Tool/ATS-MA2-SMAF/ATS-MA2-SMAF-132-e/ATS-MA2/YAMAHA/MA2AT/ATS-MA2/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.1.0.1 | 1994752 | `1f63021ee2d559a3864ac48f9c9b5523a892ac9a33645f8be77386cb1e8031f0` | 0x1620 | 2 | installed/SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-L-I230-e/YAMAHA/MA5_AT/ATS-MA5-L/M5_EmuSmw5.dll |
| M5_EmuSmw5.dll | 2.2.0.0 | 1998848 | `9bd7a8e24f9fb6430b66e3a11d9f55b98549caf0ffeb42a005da851b316eac7b` | 0x1620 | 5 | installed/MidRadio/Yamaha MidRadio 7.2 (SMAF Playback).msi/YAMAHA/MidRadio Player/M5_EmuSmw5.dll |
| M7_EmuHw.dll | 1.8.0.1 | 2244608 | `61ab47de89243aaca5fd3005c0b76e99ed6a118cbb8f27e60ccd01340734e136` | - | 4 | installed/SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-MFi-N-I130-j/Installer/_t_@_C__/M7_EmuHw.dll |
| M7_EmuHw.dll | 1.10.0.0 | 2260992 | `d1aec3bbc9bbb0ec78982ea7ea4ed8682f9a99de9eb7d48e5a1dc7ca47820165` | - | 3 | installed/SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-SMAF-I160-e/Installer/_t_@_C__/M7_EmuHw.dll |
| M7_EmuHw.dll | 1.11.0.0 | 2260992 | `d51821e473d4f4846582d5ed71c0b999fa27542017b77dbeb98bad33fe268ed2` | - | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/DefaultComponent/M7_EmuHw.dll |
| M7_EmuHw.dll | 1.12.0.0 | 2260992 | `9943a62862e20ff0bf1deb235060c8f56d91e62c6fde952182f5a231d5720e43` | - | 6 | installed/MidRadio/MCP-MA7-162-e/Installer/_t_@_C__/M7_EmuHw.dll |
| M7_EmuSmw7.dll | 1.1.0.0 | 8081408 | `e8aaf55289cab3aef9fa088b8ea759d0329f6e11f0d6d5b4081fb86b1eec0d80` | 0x10d0 | 4 | installed/SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-MFi-N-I130-j/Installer/_t_@_C__/M7_EmuSmw7.dll |
| M7_EmuSmw7.dll | 1.3.0.0 | 8200192 | `9e032c141a3dc281d96578f1a065640cc8b7f669fc52553140215f40f5745df4` | 0x10d0 | 3 | installed/SMAF Authoring Tool/ATS-MA7-SMAF/ATS-MA7-SMAF-I160-e/Installer/_t_@_C__/M7_EmuSmw7.dll |
| M7_EmuSmw7.dll | 1.5.0.0 | 8368128 | `58b02ee7f42d39865790aa52a26d7308ec173c9a3ba1f42abfa000e29194cc5c` | 0x10d0 | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/DefaultComponent/M7_EmuSmw7.dll |
| M7_EmuSmw7.dll | 1.6.0.2 | 9830400 | `0c9024ea228274d04dc1f431d307837a9e17ab634303cecefe2d5a44cb8453ff` | 0x10d0 | 6 | installed/MidRadio/MCP-MA7-162-e/Installer/_t_@_C__/M7_EmuSmw7.dll |
| SMAFMMS5EMU.dll | 1.3.0.0 | 2367488 | `58cdeaa4d2afab90e765e2e2cc408a44387170251f1cc30c5b223b7acfb9c371` | - | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/DefaultComponent/SMAFMMS5EMU.dll |
| SMAFMMS5EMU.dll | 1.3.2.1 | 2367488 | `ef3b75d389e965e4991b1d9aa5d0cc481bc13086ee3e48ce21452fbc9210e958` | - | 2 | installed/MidRadio/Yamaha MidRadio 7.2 (SMAF Playback).msi/YAMAHA/MidRadio Player/SMAFMMS5EMU.dll |
| SMAFMMS5EMU.dll | 1.5.0.1 | 614400 | `4ee165356fdab607f3f725d8c57d76f6dc1c7a34d51078e40c32c85d71482eb9` | - | 1 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-752-j/exe/DefaultComponent/SMAFMMS5EMU.dll |
| SMAFMMS7EMU.dll | 1.3.2.0 | 2367488 | `8459223bd7f8670acf67a57484b658e7e6431c2334b291e90e5c04801984e5de` | - | 2 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-740-g/exe/DefaultComponent/SMAFMMS7EMU.dll |
| SMAFMMS7EMU.dll | 1.4.0.0 | 614400 | `d56531ed8e0591b0fdbfebbe59c5ed3bafd3e171fead62e57f799012381eab08` | - | 1 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-751-g/exe/DefaultComponent/SMAFMMS7EMU.dll |
| SMAFMMS7EMU.dll | 1.5.0.0 | 614400 | `40b3d90aa10ce85016bab9b970a433c19ef070def35fa9ace60d734966b49dc6` | - | 2 | installed/MidRadio/MCP-MA7-162-e/Installer/_t_@_C__/SMAFMMS7EMU.dll |
| SMAFMMS7EMU.dll | 1.5.0.1 | 614400 | `488d9151069830c77d09ab7881165549cccd00cd1f42fb0651d0bb6fa07fb47b` | - | 1 | installed/SMAF Multimedia Tools/SCAS-MA7-SMAF-752-j/exe/DefaultComponent/SMAFMMS7EMU.dll |

Not in the table: an `M5_EmuHw.dll` that is not a PE file (8 copies, in the Mac build of SMAF Sound Decorator,
`SSD.app/Contents/MacOS/M5_EmuSmw.framework`; a Mach-O library under a Windows name, assumed). `M5_EmuMapi30.dll`
(SCAS-MA7) is an MA-5 emulator with a Mapi interface and none of the patterns below; it was not studied.

All MA-5 middleware builds 1.4.0.1 to 2.2.0.0, each with the chip DLL that ships beside it, give identical
output on four tones (GuitarMan, Fields, Led_adpcm, Pop31; 20 s, USER 2) (measured); section 10 compares all pairs
on 228 tones and finds differences on MA-5 content. MA-7 1.5.0.0 and 1.6.0.2
agree with each other; 1.1.0.0 and 1.3.0.0 agree with each other and differ from the newer pair on three of the
four tones (measured). MidRadio 7.2 (SMAF Playback).msi ships M5_EmuSmw5 2.2.0.0 + M5_EmuHw 1.6.0.0 (read:
hashes above), not 2.0.1.4 as polyfon's engine.md says of the MidRadio it looked at.

### 1.2 Calling convention

Every export of M5_EmuSmw5, M5_EmuHw, M7_EmuSmw7 and M7_EmuHw is `__cdecl` (read: each export ends in a plain `ret`
or tail-jumps to a function that does; the caller cleans the stack). The MA-5 exports are thin wrappers that load
`ecx` with one C++ object (RVA 0x23B6E0 in 2.0.1.4) and call its method; the MA-7 ones do the same with objects at
0x91F2C0 and others (read). Return values are `signed long`; `MaSound_Create` returns the converter id and
`MaSound_Load` a file id (1 or more) on success, everything else returns 0 on success, negative on error (read:
masound.h; measured on every call the harness makes).

### 1.3 M5_EmuSmw5.dll exports (2.0.1.4)

Argument counts: read from the export thunks (`tools/argcount.py`); names and types: masound.h 3.0.8 where it has them.

| Ord | Name | Args | Signature and meaning |
| --- | --- | --- | --- |
| 1 | MaSound_GetEmuInfo | 1 | `long (long index)`, section 3.5 |
| 2 | MaSound_EmuInitialize | 3 | `long (unsigned long rate, unsigned long user, unsigned long backend)`, section 1.6; 0 or -1 |
| 3 | MaSound_Generate | 3 | `void (short *left, short *right, unsigned long frames)`, section 6; returns nothing useful |
| 4 | MaSound_EmuTerminate | 0 | undoes EmuInitialize; 0 or -1 |
| 5 | MaSound_Initialize | 3 | `long (long, void *work, long)`; the reference passes `(0, 4096 zeroed bytes, 0)`; the work block is not read (assumed: masound.h declares `(void)`, the DLL's wrapper ignores its arguments, read) |
| 6 | MaSound_Terminate | 0 | |
| 7 | MaSound_DeviceControl | 4 | `long (uchar cmd, uchar p1, uchar p2, uchar p3)`, section 3.3 |
| 8 | MaSound_Create | 1 | `long (uchar converter)`: returns the id, -4 for an id without converter |
| 9 | MaSound_Load | 6 | `long (long conv, uchar *data, ulong size, uchar mode, long (*callback)(uchar event), void *ext)`: returns file id; the data must stay valid until Unload (assumed: the converters keep pointers) |
| 10 | MaSound_Open | 4 | `(conv, file, ushort mode, void *ext)` |
| 11 | MaSound_Control | 5 | `(conv, file, uchar ctl, void *param, void *ext)`, section 3.2 |
| 12 | MaSound_Standby | 3 | `(conv, file, ext)` |
| 13 | MaSound_Seek | 5 | `(conv, file, ulong ms, uchar flag, ext)` |
| 14 | MaSound_Start | 4 | `(conv, file, ushort passes, ext)`: 0 = endless (section 5.6) |
| 15..17 | MaSound_Stop / Pause / Restart | 3 | `(conv, file, ext)` |
| 18, 19 | MaSound_Close / Unload | 3 | `(conv, file, ext)` |
| 20 | MaSound_Delete | 1 | `(conv)` |
| 21..42 | Phrase_* | 0..4 | the SMAF Phrase API of maphrwrp.h (`Phrase_Initialize(void)`, `Phrase_SetData(ch, data, len, check)`, `Phrase_Play(ch, loop)`, ...); section 13, read, not exercised |
| 43 | SetMidiMsg | 2 | `long (uchar *msg, ulong len)`, section 4 |
| 44 | GetMidiMsg | 3 | only for back-end 3; -1 otherwise (read) |
| 45 | malib_MakeCRC | 2 | (assumed: `(data, size)`, the SMAF CRC) |
| 46 | malib_Decode_7bitData | 4 | (assumed: `(src, srcSize, dst, dstSize)`, the 7-bit unpacking of voice and wave SysEx) |
| 47 | MaSound_SetEmuPath | 1 | `long (const char *path)`: full path (not a folder) of the back-end DLL to load; at most 255 characters |
| 48..50 | malib_smafphrase_checker, malib_smafaudio_checker, malib_hvscript_checker | 3, 4, 2 | file checkers (assumed from names) |
| 51 | MaSound_DeviceControlEx | 3 | `long (ulong cmd, ulong p, void *param)`, section 3.4 |

Older and newer builds have the same 51 names (read: 2.0.1.1 and 2.0.1.4 export tables; others not listed).

### 1.4 M5_EmuHw.dll exports (1.5.5.0)

| Ord | Name | Args | Meaning |
| --- | --- | --- | --- |
| 1 | Hw_Initialize | 3 | `(user, 0, interrupt callback)` as the middleware calls it (read: 2.0.1.4 RVA 0xA9DCF) |
| 2 | Hw_Terminate | 0 | |
| 3 | Hw_Generate | 3 | `(short *l, short *r, frames)` |
| 4..10 | Hw_WriteStatusFlagReg, Hw_ReadStatusFlagReg, Hw_WriteDataReg, Hw_ReadDataReg, Hw_WaitValidData, Hw_WaitDelayedFifoEmpty, Hw_WaitImmediateFifoEmpty | 0..1 | the chip's register interface, called by the middleware |
| 11 | Hw_GetInfo | 1 | 0: build number (0x44 = PrivateBuild 68 of 1.5.5.0), 4: lamp bit 0, motor bit 1 (measured through MaSound_GetEmuInfo) |

A host never calls these: the middleware loads the chip DLL itself (section 1.6).

### 1.5 M7_EmuSmw7.dll and M7_EmuHw.dll exports (1.6.0.2, 1.12.0.0)

M7_EmuSmw7 exports 129 names (read). Groups:

| Ordinals | Names | Notes |
| --- | --- | --- |
| 120..127 | Mapi_EmuInitialize (6 args), Mapi_EmuTerminate, Mapi_EmuGenerate (2), Mapi_EmuSetInfo, Mapi_EmuGetInfo (1), Mapi_EmuSetPath (3), Mapi_EmuSetDinInfo (1), Mapi_EmuGetDinInfo (1) | emulator control, section 1.7 |
| 29..41 | Mapi_Initialize, Mapi_Terminate, Mapi_ResetMode, Mapi_SetMode, Mapi_GetMode, Mapi_GetOpenMode, Mapi_CheckLoad, Mapi_CheckUnload, Mapi_GetContentsData, Mapi_GetPhraseList, Mapi_GetKaraokeData, Mapi_DeviceControl, Mapi_DeviceControlEx | |
| 42..52 | Mapi_Melody_Load, _Open, _Control, _Standby, _Seek, _Start, _Stop, _WaitReady, _Close, _Unload, _OpenArgInit | sequences of any kind (SMF via type 4), section 3.6 |
| 53..81 | Mapi_Phrase_* (incl. _Audio*) | SMAF Phrase |
| 82..90 | Mapi_Hvs_* | HV-Script |
| 91..99 | Mapi_Stm_* | streaming audio (assumed from name) |
| 100..105 | Mapi_Din_* | unknown ("Din": the libsmaf export gives `Mapi_Din_Open(int, uint, callback)`) |
| 106..111 | Mapi_Dtmf_* | DTMF tones (assumed from name) |
| 112..119 | Mapi_Rec_* | recording (assumed from name) |
| 12..28 | MaSound_Initialize ... MaSound_Restart | the MA-5 style API, same arguments as MA-5 (read: polyfon m7ref.c, measured here) |
| 1..11, 128, 129 | MaSmw_Init, _Term, _DevCtrl, _Check, _GetInfo, _Open, _Close, _Ctrl, _Seek, _Start, _Stop, _Unload, _GetKaraokeData | the authoring-tool interface used by M7_AuthMgr.dll (section 4.6) |

Signatures of the Mapi functions are given only where the ARM Ghidra export of libsmaf has them (read), for
example `Mapi_Melody_Load(uchar *, uint, MAPI_DATATYPE, uchar)`, `Mapi_Melody_Standby(int, uint, uint)`,
`Mapi_Hvs_Start(int, ushort)`, `Mapi_DeviceControl(uchar x4)`; the x86 argument counts of the Mapi_* group could not be
read from their thunks (they go through further objects) and were not established.

M7_EmuHw exports Hw_Initialize, Hw_Terminate, Hw_GetInfo, Hw_Generate, Hw_WriteReg, Hw_ReadReg, Hw_SetInfo,
Hw_GenerateEx (read).

### 1.6 MaSound_EmuInitialize(rate, user, backend)

Read from 2.0.1.4 RVA 0xA9480 (wrapper) and 0xA9C60 (method); the other MA-5 builds were not read in this detail.

1. The wrapper opens **`M5_EmuSmw5.inf`** in the current directory (relative name, `CreateFileA` with OPEN_EXISTING,
   measured with the API trace). If it exists and contains one of the strings `USER=1`, `USER=1-1`, `USER=2` ...
   `USER=6-1`, `USER=7`, that value replaces the `user` argument (1-1 and 6-1 set the high word: 0x10001,
   0x10006). A host must keep such a file out of its working directory.
2. `rate`: 22050, 32000, 44100 or 48000 Hz; anything else makes EmuInitialize return -1 (measured with 8000, 11025,
   16000 and 96000). The block for Generate is `rate / 100` frames (read: stored at object +0x4E38).
3. `user` (low 16 bits, 0..7) selects one of **eight complete middleware builds compiled into the DLL** (read:
   RVA 0xAA320 fills the converter table at 0x391DA0 and the driver table at 0x391D30 from code at 0x0CDD00 (user 0),
   0x6CEE0 (1), 0x813B0 (2), 0x95270 (3), 0x58EF0 (4), 0x152B0 (5), 0x38D60 (6), 0x014E0 (7)). The middleware version
   reported by GetEmuInfo(1) is 0x03040038 for users 0..4 and 7, 0x03030136 for 5 and 6. What differs (measured
   with USER 1..7 on GuitarMan, Fields, BusinessBounce and three middleware test files, 20 s each): the sound is
   identical on all of them; the **SMAF contents classes** accepted differ (load error -17 otherwise):

   | USER | class 0x00 | 0x01 (SoftBank, "-SB" files) | 0x02 (KDDI, "-KD") | 0x05 | 0x20 (SCAS "-Q" files) |
   | --- | --- | --- | --- | --- | --- |
   | 1 | plays | plays | -17 | -17 | -17 |
   | 2 | plays | -17 | plays | -17 | -17 |
   | 3, 4, 6, 7 | plays | -17 | -17 | -17 | plays |
   | 5 | plays | -17 | -17 | -17 | -17 |

   USER 5 also accepts converter ids 6, 7, 10 and 12, which the others answer with -4 (measured; what they convert
   is unknown). **USER 0** makes the DLL set itself up for live MIDI (section 4.1).
4. `backend` (low byte) selects where the sound goes (read, jump table at 0xA9E6C):

   | Value | Back-end | What EmuInitialize does |
   | --- | --- | --- |
   | 0 | emulator, offline | loads M5_EmuHw.dll, stores rate/100, starts the worker thread; MaSound_Generate works |
   | 1, 0x81 | emulator, real time | as 0, and creates a player object (0x9C bytes, RVA 0xCD710) with a thread at priority 15 that feeds waveOut; bit 7 is passed to it (meaning not established). MaSound_Generate does nothing |
   | 2 | real chip | loads **MA5_HwIF.dll** instead of M5_EmuHw.dll (a hardware interface, not shipped) |
   | 3 | development board | loads **MA5_DmbIF.dll** and forwards the whole MaSound API, SetMidiMsg and GetMidiMsg to it |

   The SGHemu README's "magic pointer whose low byte is 0x81" and m5live's "work pointer ending in 0x81" are this
   argument: a pointer that happens to end in 0x81 selects the real-time back-end.
5. The chip DLL is loaded with `LoadLibraryA` by the bare name `M5_EmuHw.dll` (normal DLL search order: exe folder,
   system folders, current directory, PATH), or by the full path given to `MaSound_SetEmuPath` (measured: the
   harness loads the pair from another folder with SetEmuPath and gets the reference output).
6. `Hw_Initialize(user, 0, interrupt callback)` is called; on success with USER 0 the live-MIDI setup of section 4.1
   runs.

Return: 0 on success, -1 on any failure (read; measured for bad rates and a missing chip DLL).

### 1.7 Mapi_EmuInitialize(a1, cfg, a3, a4, a5, a6) (MA-7)

Read from 1.6.0.2 RVA 0x5B00; measured as far as stated.

| cfg offset | Field | Values |
| --- | --- | --- |
| +4 | rate | 22050, 32000, 44100, 48000; else -2 (measured with the same list as MA-5) |
| +8 (byte) | back-end | 0 offline (rate/100 frames per block), 1 and 0x81 real time (a 0x50-byte player object, DirectSound import), 2 M7_HwIF.dll; else -2 |
| +12 | user | 0..5 or 9; else -2. The reference (polyfon m7ref.c) passes 0 |

It returns -3 when called a second time without EmuTerminate. It loads `M7_EmuHw.dll` with `LoadLibraryExA(name, 0,
LOAD_WITH_ALTERED_SEARCH_PATH)` and falls back to `MX7_EmuHw.dll`; it then loads **SMAFMMS7EMU.dll** (a "SmafMms" layer
with `winSmafMms_SystemStart` etc.) from the path set as the first argument of Mapi_EmuSetPath, default the bare
name. If that DLL is absent the step is skipped and initialisation succeeds; if it is present (MCP-MA7's install
folder has it), `winSmafMms_SystemStart(a1, cfg, a3, a4)` is called and with the reference arguments returned -2,
failing the init (measured: harness run in MCP-MA7's folder). **The engine host must ship the MA-7 pair without
SMAFMMS7EMU.dll beside it.**

Folder: with the working directory elsewhere, Mapi_EmuInitialize returns -3 even when the pair is loaded by full
path and `Mapi_EmuSetPath(NULL, "<dir>\\M7_EmuHw.dll", NULL)` is called; with the working directory set to the DLL
folder it succeeds (measured, `src/t7path.c`). M7_EmuHw.dll reads its own version with
`GetFileVersionInfoA("M7_EmuHw.dll")` (read: RVA 0x1BB7), a bare-name lookup; that this is the cause is assumed.
The harness therefore sets the working directory to the MA-7 folder before initialising (and the MA-5's
M5_EmuSmw5.inf rule then applies to that folder).

`Mapi_EmuSetPath(workPath, hwPath, unused)`: workPath (or NULL for `SMAFMMS7EMU.dll`) is the SmafMms DLL; hwPath is the
full path of the chip DLL, and its folder is used for `M7_HwIF.dll` (read: RVA 0x20A0). Refused (-1) after init.

### 1.8 What the DLLs ask of Windows, and what "offline" means

Imports (read): M5_EmuSmw5 imports WINMM (waveOutOpen/Write/Reset/Pause/Close, timeBeginPeriod/EndPeriod,
timeGetDevCaps), KERNEL32 (CreateThread, SetThreadPriority, events, critical sections, files, LoadLibrary,
Sleep), USER32/GDI32/COMCTL32/WINSPOOL/comdlg32 (it is an MFC DLL; MFC's own needs), ADVAPI32 (RegOpenKeyExA,
RegCreateKeyExA, RegSetValueExA). It imports no `timeSetEvent`. M5_EmuHw imports KERNEL32, USER32, GDI32, WINSPOOL,
ADVAPI32 (also MFC). M7_EmuSmw7 adds DSOUND (DirectSoundCreate), VERSION, SHLWAPI, OLEAUT32, OLEACC; M7_EmuHw
imports only KERNEL32 and VERSION.

What they actually call in offline use (measured, `src/apitrace.c`: imports of both DLLs of a pair patched with
logging hooks; init with backend 0 and USER 2, GuitarMan loaded and started, 300 blocks, unload, terminate):

| | MA-5 2.0.1.4 | MA-7 1.6.0.2 |
| --- | --- | --- |
| files | `CreateFileA("M5_EmuSmw5.inf")` (fails when absent) | none |
| DLLs | `LoadLibraryA(<SetEmuPath path>)` | `LoadLibraryExA` of M7_HwIF.dll (absent), M7_EmuHw.dll (twice), SMAFMMS7EMU.dll (absent) |
| threads | one `CreateThread` (suspended start, then SetThreadPriority 15 = TIME_CRITICAL) | the same |
| waveOut, DirectSound, timeBeginPeriod, windows, registry, Sleep | none | none |
| threads of the process | 4 after LoadLibrary, 5 after init, 5 while rendering, 4 after EmuTerminate | the same |

(The 3 threads present after LoadLibrary and before init are assumed to be Windows' loader thread pool; their
start addresses were not checked.)

So with backend 0 nothing reaches a sound device and no timer exists. Time moves only inside Generate: the chip
DLL raises its interrupt from within `Hw_Generate`, the middleware's interrupt callback (2.0.1.4 RVA 0xA9C30) runs
the sequencer under the object's critical section on the caller's thread (read: it calls the interrupt handler
0xB8520 and then `SetEvent` on the worker's event). The only work that is not on the caller's thread is the
**worker thread** (2.0.1.4 RVA 0xA9F30; MA-7 1.6.0.2 RVA 0x4580): it waits on that event with a 20 ms timeout and,
when woken, runs the sequencer pump (section 2), which delivers the deferred callbacks. Section 2.3 shows that this
thread races with a pump called by the host and how the host stops it.

## 2. The sequencer pump

### 2.1 What it is

Read from 2.0.1.4 RVA 0x1330 and the code around it (0x1000 to 0x14FF), compared with masound.h and masndseq.h:
the MA-3/MA-5 middleware calls the host's callback `long (*)(uchar event)` (the 5th argument of MaSound_Load) for events
such as 126 MASMW_REPEAT and 127 MASMW_END_OF_SEQUENCE. The PC build does not call it from the interrupt: 20 stubs
(RVA 0x1000 + 0x20 n) put `(slot, event)` into a queue (counter at 0x1D8000, entries from 0x1D7F10, room for 30), and a
second queue holds events for one more handler (counter 0x1D7DC8, handler pointer 0x1D7CD0; assumed: the Phrase
event handler). The pump drains both queues and calls the registered callbacks. It takes no lock in builds
1.4.0.1 to 2.0.1.6. In 2.1.0.1 and 2.2.0.0 the pump (RVA 0x1620) is a linked list under a critical section (read).
The MA-7 pump (RVA 0x10D0 in all four builds) takes a critical section and calls `handler(a, b)` for each entry (read).

### 2.2 What needs it (measured)

With the worker thread silenced (section 2.3), not calling the pump at all changes **nothing** in the output, the
lamp and motor flags or the state control on 5 MA-5 tones (GuitarMan, Fields, Led_adpcm, Pop31, OrchestraKit) and
2 MA-7 tones (GuitarMan, AB00221GM7): identical checksum lines. The pump only delivers callbacks. With a callback
given to MaSound_Load, events arrive only through it: 127 at the block where the sequence ends, 126 at every
repeat (measured, section 5.6).

Rule for the host: call the pump once after every Generate call, on the thread that calls Generate. Then callbacks
arrive at a known block, and the MA-5 queue of 30 entries cannot overflow (an overflow writes past the queue,
read: the enqueue at 0x1280 has no bounds check).

### 2.3 Who calls it in Yamaha's programs, and the race

Nobody outside the DLL can: it is not exported. In Yamaha's own hosts the pump runs on the DLL's worker thread,
woken by the interrupt (read: the only call sites are the worker loops). MidRadio's Smaf.dll (3.1.0.1) calls
MaSound_Generate itself and plays through its own waveOut (read: its imports and the call at RVA 0x5D06), so in
MidRadio the worker thread pumps while Smaf.dll's audio thread generates.

polyfon's reference harness calls the pump after every Generate, and the worker also runs it: both threads drain
the same lock-free queue. Measured with 2.0.1.4, GuitarMan, three passes, a callback given, 12 runs: the end-of-sequence
event was delivered twice, on two threads, and the queue counter at 0x1D8000 was **-1** after a block in 3 of 12 runs.
A counter of -1 makes the next event be written in front of the queue, over the last callback slot (read). The
audio was the same in all 12 runs.

How the harness prevents it: it replaces the middleware's import of `KERNEL32!SetEvent` with a function that does
nothing while the calling thread is inside the harness's Generate call (`mh_patch_import`, `guard_SetEvent` in
`src/mahost.c`). During Generate the only SetEvent the middleware makes is the interrupt's; outside Generate
(EmuTerminate stopping the worker) SetEvent passes through. Measured afterwards: 2177 SetEvent calls swallowed in
9600 blocks of GuitarMan, every event delivered once on the calling thread, the counter never below 0, and all 56
comparison tones of section 9 still identical to the reference. **This patches an import pointer of a Yamaha DLL in
memory; whether the engine host may do this is for the orchestrator to decide.** The alternative that does not
touch the DLL: call the pump only from the worker (not at all from the host) and accept that callbacks arrive
asynchronously; the race is then gone but callback timing depends on thread scheduling.

### 2.4 Finding it in any build

The pump is the target of the `call` at the end of this byte sequence in the worker loop, identical in every MA-5
and MA-7 middleware build found (read; verified by `tools/pumpscan.py` on all 11 builds, section 1.1):

    8B 46 08        mov eax,[esi+8]
    6A 14           push 20
    50              push eax
    FF D7           call edi              ; WaitForSingleObject(event, 20)
    3D 02 01 00 00  cmp eax,WAIT_TIMEOUT
    74 0D           je +13
    8B 4E 08        mov ecx,[esi+8]
    51              push ecx
    FF D3           call ebx              ; ResetEvent(event)
    E8 rel32        call pump

The signature occurs once in each build. `mh_find_pump` in `src/mahost.c` uses it and falls back to signatures of
the pump's own code (`A1 .. .. .. .. 85 C0 56 7E .. BE .. .. .. .. [90] 8B 46 FC C1 E0 04 8B 80` for MA-5 up to 2.0.1.6,
`68 .. .. .. .. FF 15 .. .. .. .. A1 .. .. .. .. 85 C0 7E .. 56 BE` for MA-7), each required to occur exactly once.

| Build | Pump RVA | Worker call site |
| --- | --- | --- |
| M5_EmuSmw5 1.4.0.1 | 0x1330 | 0x92DB8 |
| M5_EmuSmw5 2.0.1.0 | 0x1330 | 0xA9C58 |
| M5_EmuSmw5 2.0.1.1 | 0x1330 | 0xA9CD8 |
| M5_EmuSmw5 2.0.1.4 | 0x1330 | 0xA9F58 |
| M5_EmuSmw5 2.0.1.6 | 0x10C0 | 0xA4668 |
| M5_EmuSmw5 2.1.0.1 | 0x1620 (locked list) | 0xA6608 |
| M5_EmuSmw5 2.2.0.0 | 0x1620 (locked list) | 0xA6608 |
| M7_EmuSmw7 1.1.0.0 | 0x10D0 | 0x4078 |
| M7_EmuSmw7 1.3.0.0 | 0x10D0 | 0x40C8 |
| M7_EmuSmw7 1.5.0.0 | 0x10D0 | 0x40C8 |
| M7_EmuSmw7 1.6.0.2 | 0x10D0 | 0x45A8 |

The harness renders correctly with every one of these builds (section 1.1).

## 3. Tables

### 3.1 MaSound_Create converter ids

| Id | masound.h name | MA-5 USER 1..4, 7 | MA-5 USER 5 | MA-7 1.6.0.2 |
| --- | --- | --- | --- | --- |
| 1 | MASMW_CNVID_MMF: SMAF MA-1/2/3/5 | yes | yes | yes |
| 2 | MASMW_CNVID_PHR: SMAF Phrase L1/L2 | -4 | -4 | -1 |
| 3 | MASMW_CNVID_RMD: realtime MIDI | yes | yes | -1 |
| 4 | MASMW_CNVID_AUD: SMAF audio | yes | yes | -1 |
| 5 | MASMW_CNVID_MID: SMF | yes | yes | -1 |
| 6, 7, 10, 12 | (not in the header) | -4 | yes | -1 |
| 9 | MASMW_CNVID_HVS: HV-Script | yes | yes | -1 |
| 11 | MASMW_CNVID_WAV: WAVE | yes | yes | -1 |
| 13 | (not in the header) | -1 | -1 | yes |
| 0, 8, 14..16 | | -4 or -1 | -4 or -1 | -1 |

Measured with `src/tables.c` (Create then Delete for 0..16 after an offline init). Names: masound.h 3.0.8 (read).
The MA-7 plays SMF through Mapi_Melody (section 3.6), not a converter.

### 3.2 MaSound_Control numbers

`MaSound_Control(conv, file, number, param, 0)`. Names from masound.h 3.0.8 (read). "Measured" columns: return value
with a zeroed 64-byte parameter block on GuitarMan after Load/Open/Standby (`src/tables.c`, USER 2 and MA-7); for "set"
numbers this is the answer to the value 0, which may be out of range.

| No. | Name | Parameter | MA-5 | MA-7 | Notes |
| --- | --- | --- | --- | --- | --- |
| 0 | SET_VOLUME | uchar* 0..127 | 0 | 0 | the reference sets 127; a pure gain before the saturation (polyfon engine.md, measured there) |
| 1 | SET_SPEED | uchar* 70..130 (%) | -2 for 0 | -2 | -2 outside the range |
| 2 | SET_KEYCONTROL | signed char* -12..12 | 0 | 0 | |
| 3 | GET_TIMEERROR (MA-3 header only) | | -1 | -1 | |
| 4 | GET_POSITION | none | ms | ms | measured on GuitarMan: 8 after the first block, 1008 after 100, 17012 after 1700; back to 0 at a repeat |
| 5 | GET_LENGTH | none | ms | ms | 32000 for GuitarMan; the realtime converter answers 1000 |
| 6 | GET_STATE | none | 3 | 3 | 0 idle, 1 loaded, 2 opened, 3 ready, 4 playing, 5 paused |
| 7 | SEND_MIDIMSG | ulong* packed bytes | -1 | -1 | realtime converter only (section 4) |
| 8 | SEND_SYSEXMIDIMSG | {uchar *msg; ulong size}* | -1 | -1 | realtime converter only |
| 9 | SET_BIND | | -1 | -1 | |
| 10 | GET_CONTENTSDATA | MASMW_CONTENTSINFO* | -2 | -2 | {code, tag[2], buf, size}: reads a CNTI/OPDA tag (assumed from the header) |
| 11 | GET_PHRASELIST | MASMW_PHRASELIST* | -21 | -21 | {tag[2], start, stop}; -21 = no such tag |
| 12, 13 | SET_STARTPOINT, SET_ENDPOINT | ulong* ms | -1 | -1 / 0 | |
| 14 | SET_PANPOT | | -1 | 0 | |
| 15, 16 | GET_LEDSTATUS, GET_VIBSTATUS | | 1 | -1 | |
| 17 | SET_EVENTNOTE | MASMW_EVENTNOTE* | -1 | -1 | |
| 19, 20 | GET_LOADINFO, SET_LOADINFO | | 1, -1 | -1 | |
| 22, 23, 25, 31, 32 | SET_HVVOICE, SET_HVPROGRAMNO, GET_HVCONVERTSIZE, SET_HVVOLUME, GET_HVCHANNEL | | -1 / -25 | | HV; -25 = no information |
| 26 | SET_SPEEDWIDE | | -1 | -1 | |
| 27 | SET_REPEAT | ushort* passes | 0 | 0 | the MA-7 reads the repeat count from here (polyfon); the MA-5 from MaSound_Start |
| 29 | GET_CONTROL_VAL | MASMW_GETCTL* | -1 | -1 | realtime converter: master volume, channel volume |
| 30 | SET_CB_INTERVAL | uchar* 0 or 20 | -1 | -1 | realtime converter: interval callback (event 17) |
| 33..35 | | | -25 | -1 | not in the header |
| 40..43 | SET_AUDIO_FORMAT, GET_READPOINT, GET_WRITEPOINT, SET_NOTIFYPOSITION | | -1 | -2 / -1 | streaming audio |
| 47 | | | -1 | 0 | MA-7 only, unknown |

The realtime converter's own switch (2.0.1.4 RVA 0x93E20, read) handles only 0, 5, 7, 8, 27 (returns 0), 29 and 30.

### 3.3 MaSound_DeviceControl numbers

`MaSound_DeviceControl(cmd, p1, p2, p3)`. Names from masound.h 3.0.8 (read). Measured: return with p1..p3 = 0
(`src/tables.c`, MA-5 USER 1, 2, 3, 5 alike).

| Cmd | Name | Measured (MA-5) | Notes |
| --- | --- | --- | --- |
| 0, 1 | PWM_DIGITAL, PWM_ANALOG (power management) | 0 | |
| 2 | EQ_VOLUME | 0 | MidRadio and the DLL's own MIDI setup send (2, 0x1F, 0, 0) |
| 3 | HP_VOLUME | 0 | they send (3, 0, 0x1F, 0x1F) |
| 4 | SP_VOLUME | 0 | they send (4, 0x1F, 0, 0) |
| 5 | LED_MASTER | 0 | the reference sends (5, 2, 0, 0): the lamp follows the sequence |
| 6 | LED_BLINK | 0 | reference (6, 0, 0, 0) |
| 7 | LED_DIRECT | 0 | |
| 8 | MTR_MASTER | 0 | reference (8, 2, 0, 0): the motor follows the sequence |
| 9 | MTR_BLINK | 0 | reference (9, 0, 0, 0) |
| 10 | MTR_DIRECT | 0 | |
| 11 | GET_PLLOUT | 73728 | |
| 12 | GET_SEQSTATUS (MA-3 header) | -1 | |
| 13 | HW_INITIALIZE | (sent first by every host) | |
| 15, 16, 21 | | 0 | not in the header |
| 17, 18 | WRITE_IMREG, READ_IMREG | -2 with zeros | |
| 20 | GET_DEVICETYPE | 2 | MASMW_DEVICETYPE_MA5S |

polyfon measured that the extra (2, 3, 4) calls change no sample of SMAF tones (polyfon engine.md). On the MA-7,
MaSound_DeviceControl answers -1 to everything except 11 (73728) (measured); Mapi_DeviceControl 5 and 8 answer -24
(polyfon, measured there), so the MA-7 never reports lamp or motor.

### 3.4 MaSound_DeviceControlEx numbers

From masound.h 3.0.8 only (read, not measured): 0 SET_DIGITALAUDIO, 1 SET_DA_VOLUME, 2 SET_EFFECT_LINK,
3 SET_SURROUND_PARAM ({param, size}), 4 SET_SURROUND_CTRL, 5 SET_EQUALIZER ({sel, ceq0..ceq4}), 6 SET_POWERDOWN,
7 SET_RXIN_VOLUME, 8 SET_EXTIN_VOLUME, 9 SET_HPOUT, 10 SET_SPOUT, 11 SET_TXOUT, 12 SET_EXTOUT, 13 SET_HPL_VOLUME,
14 SET_HPR_VOLUME, 15 SET_BASSBOOST, 16 SET_EQ_VOLUME, 17 SET_SP_VOLUME, 18 SET_TXOUT_VOLUME,
19 SET_EXTOUT_VOLUME, 20 SET_LED_SEQUENCE ({ctrl, led0, led1, led2}).

### 3.5 MaSound_GetEmuInfo / Mapi_EmuGetInfo indices

| Index | MA-5 (read: 2.0.1.4 RVA 0xA9F80) | MA-5 measured | MA-7 measured |
| --- | --- | --- | --- |
| 0 | constant: the middleware's build number | 0x4E (PrivateBuild 78) | 0x3C (PrivateBuild 60) |
| 1 | middleware version (object +0x328) | 0x03040038 (0x03030136 with USER 5, 6) | 0x0202065A |
| 2 | constant 0xFF | 0xFF | 0x23F |
| 3 | bit mask of back-end DLLs that load: bit 0 M5_EmuHw, 1 MA5_DmbIF, 2 MA5_HwIF (each LoadLibrary'd and freed) | 7 (after SetEmuPath every name resolves to the same file, so this is meaningless then) | 1 |
| 4 | Hw_GetInfo(4): bit 0 lamp, bit 1 motor | 0 when idle; the lamp/motor flags of every render | always 0 |
| 5 | Hw_GetInfo(0): the chip DLL's build number | 0x44 (PrivateBuild 68) | 0x3D (PrivateBuild 61) |
| 6.. | -1 (MA-5 calls Hw_GetInfo first and discards it) | -1 | -1 |

With backend 3, indices 0..2 are forwarded to MA5_DmbIF.dll (read).

### 3.6 The MA-7's Mapi_Melody family

Measured by polyfon (docs/engine.md "What the DLLs offer"), reproduced here by the harness for SMF (`mh_load_smf`):
`Mapi_Melody_Load(data, size, type, flags)` returns an id > 0 (type 4 = SMF; 0 detects by content),
`Mapi_Melody_OpenArgInit(arg64)`, `Mapi_Melody_Open(id, arg)`, `Mapi_Melody_Standby(id, 0, 0)`, `Mapi_Melody_Start(id)`,
`_Stop`, `_Close`, `_Unload`, and `Mapi_Melody_Control(id, cmd, &value)`:

| Command | Meaning |
| --- | --- |
| 0x00100006 | state: 3 ready, 4 playing |
| 0x10100005 | length in ms |
| 0x11110029 | tempo 25..400 % |
| 0x1111002B | position in ms |
| 0x1111002C | volume (not verified) |
| 0x11110030 | key -12..12 |
| 0x11110034 | repeat count 1..32767, read by Standby; unset = endless |

The rest of the Mapi_* family (Phrase, Hvs, Stm, Din, Dtmf, Rec) was not exercised.

### 3.7 Error codes

From masound.h 3.0.8 (read); "seen" = returned in this work (measured).

| Code | Name | Seen |
| --- | --- | --- |
| 0 | MASMW_SUCCESS | |
| -1 | MASMW_ERROR | EmuInitialize failures; Seek/Start while playing; controls a converter lacks |
| -2 | MASMW_ERROR_ARGUMENT | out-of-range control values; MA-7 bad rate/back-end/user |
| -3 | MASMW_ERROR_RESOURCE_OVER | Open of a realtime sequence while a SMAF one is open; MA-7 init failures |
| -4 | MASMW_ERROR_ID | Create of an id without converter |
| -5 | MASMW_ERROR_TIMEOUT | |
| -6 | MASMW_ERROR_SOFTRESET | |
| -16 | MASMW_ERROR_FILE | |
| -17 | MASMW_ERROR_CONTENTS_CLASS | load of a class the USER refuses (section 1.6) |
| -18 | MASMW_ERROR_CONTENTS_TYPE | MA-7 files on the MA-5 |
| -19 | MASMW_ERROR_CHUNK_SIZE | |
| -20 | MASMW_ERROR_CHUNK | damaged test file err-basebit8.mmf |
| -21 | MASMW_ERROR_UNMATCHED_TAG | GET_PHRASELIST |
| -22, -23 | MASMW_ERROR_SHORT_LENGTH, LONG_LENGTH | |
| -24 | MASMW_ERROR_UNSUPPORTED | |
| -25 | MASMW_ERROR_NO_INFORMATION | HV controls |
| -26 | MASMW_ERROR_HV_CONFLICT | |
| -32 | MASMW_ERROR_MA3BOARD_NORESPONSE (MA-3 header) | |
| -50..-53 | MASMW_ERROR_SMF_FORMAT, _TRACKNUM, _TIMEUNIT, _CMD | |
| -100 | (MA-7 internal: SmafMms DLL absent, treated as success) | |

Callback event ids (read): 17 realtime-MIDI interval timer, 125 streaming-audio notify position, 126 repeat,
127 end of sequence.

## 4. Live MIDI

### 4.1 Two ways to get a realtime-MIDI sequence on the MA-5

**A. USER 0 (the DLL sets itself up).** `MaSound_EmuInitialize(rate, 0, backend)` runs, after Hw_Initialize, a setup of its
own (read: 2.0.1.4 RVA 0xABCA0): MaSound_Initialize; DeviceControl 0x0D, (2, 0x1F), (4, 0x1F), (3, 0, 0x1F, 0x1F),
(5, 2), 6, (8, 2), 9; `MaSound_Create(3)`, `MaSound_Load(3, NULL, 0, 0, NULL, NULL)`, Open, Standby, volume 127
(control 0), `MaSound_Start(3, id, 0, 0)`. The converter and file ids are kept in the object (+0x32C, +0x330).
`SetMidiMsg(msg, len)` then forwards to that sequence (read: RVA 0xAB2C0): with `len <= 3` the bytes are packed
little-endian into a dword and sent with MaSound_Control 7; longer messages are sent with MaSound_Control 8 and
`{msg, len}`. It returns the control's result, or -1 when there is no such sequence (any USER but 0). With
backend 3 it goes to MA5_DmbIF.dll instead. **GetMidiMsg** works only with backend 3 (-1 otherwise).

**B. Any USER, the host makes the sequence.** `MaSound_Create(3)`, `MaSound_Load(3, NULL, 0, 0, callback or NULL, NULL)`
(returns file id 1), `Open(3, 1, 0, 0)`, `Standby(3, 1, 0)`, volume, `Start(3, 1, 0, 0)`, then
`MaSound_Control(3, 1, 7, &packed, 0)` and `MaSound_Control(3, 1, 8, &(struct {uchar *msg; ulong size;}){...}, 0)`
(measured: all return 0).

Both work offline: messages take effect inside the next MaSound_Generate (measured, `src/live5.c`, below). The time
of a message is the block boundary at which it is sent; there is no timestamp. For finer timing a host can split
Generate calls (section 5.7 says which sizes keep the output unchanged).

### 4.2 What the realtime converter accepts

Read from the USER 2 build's converter (2.0.1.4: control 0x93E20, short messages 0x93F50, long messages 0x93FA0,
handlers per status 0x1C3488), which follows the MA-3 source `marmdcnv.c` closely:

| Message | Handling |
| --- | --- |
| 8n, 9n | note off, note on |
| An, Dn, Fn | ignored (a common no-op handler) |
| Bn | controllers 0 bank MSB, 1 modulation, 6 data entry, 7 volume, 10 pan, 11 expression, 32 bank LSB, 38, 64 hold, 98/99 NRPN, 100/101 RPN, 120 all sound off, 121 reset controllers, 123 all notes off, 126 mono, 127 poly; others ignored |
| Cn | program change; the bank is taken from the last bank select: MSB 0x78 drums, 0x79 GM melody, 0x7C user melody bank (LSB 0..9 = bank 1..10), 0x7D user drums (LSB 0..9); MSB 0x7A/0x7B and none: melody, drums on channel 10 |
| En | pitch bend |
| F0 7E 7F 09 01/02/03 F7 (6 bytes) | GM on |
| F0 7F 7F 04 01 ll mm F7 (8 bytes) | master volume |
| F0 43 79 06 7F 00 vv F7 | maximum gain |
| F0 43 79 06 7F 01 bk bl pc key flag data F7 | **voice definition**: bk 7C melody (bl = bank index 0..9) or 7D drum (bl = drum bank, pc = program, key = note); 31 bytes = wavetable voice (flag 1), 32 bytes = 2-operator FM (flag 0), 48 bytes = 4-operator FM (flag 0); the voice data is 7-bit packed |
| F0 43 79 06 7F 03 pc flag data F7 | wave data for wavetable voices (7-bit packed) |
| F0 43 79 06 7F 10 nn F7 | user event: calls the Load callback with nn & 0x0F |

These are the MA-3 voice messages exactly as they appear in the setup data (Mtsu) of an MA-3 SMAF file, without
the SMAF length byte (read: BusinessBounce.mmf's Mtsu; measured: sending them works, below). The MA-5 form of the
same messages (device byte 07, as in MA-5 SMAF files, not 7-bit packed) is not understood: measured, it changes
nothing (return 0 with USER 2, -1 with USER 0). So voice editing over live MIDI is limited to what an MA-3 voice
can express: 2-op and 4-op FM and wavetable voices. MA-5-only parameters cannot be auditioned this way.

### 4.3 Measured

`bin/live5.exe <dlldir> <outdir> dll|own` renders one second after each of these sequences, every one from a fresh DLL
(48 kHz, 2.0.1.4), and writes the WAVs to `scratch/engine-api/out/live5-*.wav`:

| Messages | A: USER 0 + SetMidiMsg (peak, RMS) | B: USER 2 + Control 7/8 (peak, RMS) |
| --- | --- | --- |
| C0 00, 90 3C 64 | 6122, 1617.9 | 2495, 934.5 |
| B0 00 7C, B0 20 02, C0 65, 90 3C 64 (slot without voice: plays the GM voice of program 0x65) | 3214, 1070.1 | 1860, 619.2 |
| voice A for 7C/02/65 (48 bytes, 4-op FM from BusinessBounce.mmf bank 2), then as above | 6123, 1124.3 | 2495, 649.3 |
| voice B for the same slot (BusinessBounce's bank-3 voice), then as above | 10646, 3846.0 | 6161, 2225.5 |
| nothing | 0, 0 | 0, 0 |

So live notes sound, and a voice SysEx redefines the slot (outputs differ, checksums in the program's output).
The same messages are louder through A than through B; the cause (USER 0's middleware build, or its extra
DeviceControl 2/3/4 calls) was not established. A bank-select then program change only takes effect in that
order; MSVC evaluates function arguments right to left, which silently reversed them in a first version of the
demo: send messages in separate statements.

Waves and drums over live MIDI, MA-5 (measured in the engine host):

- a wave voice (message 01, flag 1) with its wave (message 03) sounds, and so does a drum voice at 7D/0/kit/key after
  the channel selected bank 7D/0 and the kit;
- wave numbers of 32 and more are refused (-1), though a file may use 0..127;
- the waves share about 8 KB; one that does not fit is refused (-1), and none can be freed. Shutting the engine down and
  starting the live sequence again empties the memory.

`app/player_voice.cpp` therefore numbers live waves on its own and restarts the live sequence when the memory is full.

### 4.4 A file sequence and a realtime sequence at once

Not possible on the MA-5 with USER 2 (measured, `rmdprobe` with MMF set): while a SMAF sequence is loaded, opened and
playing, `MaSound_Create(3)` and `MaSound_Load(3, ...)` succeed but `MaSound_Open(3, ...)` returns -3 (resource over),
and the controls 7/8 then return -1. The SMAF output is unchanged. The other order was not tried. A host that
auditions notes over a playing song must use a second engine instance (section 5.3), or a second process.

### 4.5 How Yamaha's MA-5 tools use it

MA5_ATS.exe (ATS-MA5-SMAF 1.4.0) looks up `SetMidiMsg` and `GetMidiMsg` by name besides the MaSound_* functions
(read: strings), and also names other emulators it can load (M6_EmuSmw6.dll, Smwemu*.dll, ma3smwemu*.dll); its
call sites were not traced. vavi-apps-mfiplayer's m5live.c (third party, read) drives the DLL with USER 0,
backend 0x81 (real time) and SetMidiMsg, sending voice SysEx first; this agrees with 4.1 and 4.2.

### 4.6 MA-7

M7_EmuSmw7 has no SetMidiMsg and no converter 3 (`MaSound_Create(3)` = -1, measured). AT-MA7.exe and MCP-MA7.exe do not
call M7_EmuSmw7 for live MIDI directly: they load **M7_AuthMgr.dll** (1.1.3.0, exports MaSmw_AtMgr*), which loads
M7_EmuSmw7 (or M7_DmbIF.dll), imports Windows' `midiIn*` for a keyboard, and implements
`MaSmw_AtMgrSetMidiMsg(msg, len, ?)` (read: RVA 0x19C0) as calls of M7_EmuSmw7's exported **MaSmw_Ctrl**:

- up to 3 bytes: packed into a dword, `MaSmw_Ctrl(0x100, 0x36, packed, 0)`; a note-on with velocity is bracketed by
  `MaSmw_Ctrl(0x100, 0x10000000, 0xF4, &v)` before and `(0x100, 0x10000000, 0xF5, &v)` after;
- longer (SysEx): `MaSmw_Ctrl(0x100, 0x37, 0, &{msg, len})`.

What 0x100 identifies and how M7_AuthMgr opens it (MaSmw_Init / MaSmw_Open) was not read, and none of this was run:
live MIDI on the MA-7 is **not verified**. Mapi_Din_* (open with a callback) may be another input path (assumed).

Measured in the player's third round (a probe in the engine host, removed afterwards): with the MA-7 initialised as for
a file (Mapi_EmuInitialize offline, Mapi_Initialize, MaSound_Initialize), `MaSmw_Ctrl(0x100, 0x36, packed, 0)` returns
-1 for a controller (B0 07 64), a program change (C0 50) and a note (90 45 64), and 80 blocks after them are silent.
So 0x100 is not usable without the MaSmw_Init / MaSmw_Open that M7_AuthMgr makes first; their arguments are still
not read. Until they are, the workstation sounds keys of an MA-7 tune through the MA-5 engine.

## 5. Behaviour a host must know (measured)

All with the harness on this PC (AMD Ryzen 5 3600, Windows 11), 48 kHz, 480-frame blocks, MA-5 2.0.1.4 USER 2 and
MA-7 1.6.0.2, with the SetEvent guard unless said otherwise.

### 5.1 Determinism

8 runs each of GuitarMan (MA-5) and AB00221GM7.MMF (MA-7): identical checksum lines. 8 runs of GuitarMan without
the guard: identical too (the race of 2.3 did not change the sound in any run seen). This holds for the reference pairs
and every newer pair; the MA-5 chip DLLs before 1.5.5.0 are not deterministic on MA-5 content (section 10.3).

### 5.2 A second tone in the same process

| Between tone A and tone B | MA-5 (Fields then GuitarMan) | MA-7 (AB00221GM7 then GuitarMan) |
| --- | --- | --- |
| only Stop/Close/Unload/Delete, then Create/Load... | **B differs** from a fresh process (also GuitarMan twice) | **B differs** |
| MaSound_Terminate + EmuTerminate (+ Mapi_Terminate), then the init again | B identical to fresh | B identical to fresh |
| FreeLibrary of the middleware, LoadLibrary again, init | identical | identical |
| a renamed copy of the pair loaded beside the first (M5_EmuSmw5_1.dll + M5_EmuHw_1.dll via SetEmuPath) | identical, also for a third copy | init fails (-3), not investigated |

So every tone needs a fresh init (Terminate/EmuTerminate and EmuInitialize again is enough, no reload). Cost of a
re-init was not measured separately; the whole GuitarMan render with init takes about 1.3 s.

### 5.3 Two instances at once

Renamed copies of the MA-5 pair work side by side in one process (5.2). Each copy has its own globals, worker thread
and pump; the SetEvent guard covers them all (it keys on the thread inside Generate).

### 5.4 Seek

`MaSound_Seek(conv, file, ms, 0, 0)` in state ready: returns 0 in 0.02 to 0.04 ms on the MA-5 and 0.05 to 0.07 ms on the MA-7
(GuitarMan, targets 1, 5, 15, 31 s); GET_POSITION then returns exactly the target. The sound after a seek is **not**
what continuous play gives at that point (`tools/seekcmp.py`): aligned by cross-correlation, the seek output matches the
continuous render from a point 0 to 144 frames (MA-5) or 0 to 192 frames (MA-7) before the target, notes begun before the target are not sounded, and the
residual stays large for the following seconds at two of four points on both chips. Seeking is good for a quick jump
in a player; exact output from a point needs a render from the start (at the speeds of 5.8 a 60 s pre-roll costs
about 2 s on the MA-5).

### 5.5 Seek while playing; Stop

- Seek or Start while state 4 (playing): -1, nothing changes. Seek needs state 3.
- Stop: returns 0; the output is silent from the very next block (no release); GET_STATE read immediately after
  still says 4.
- Stop, Seek(20000), Start during playback: the output after the jump equals a fresh render seeked to 20000 ms
  (MA-7 identical in every sample; MA-5 equal in the first 48 frames, then a residual of RMS 0.6 against a signal of 15738).
  Nothing of the notes before the jump sounds on.

### 5.6 Repeats and the end

MA-5: the pass count is the 3rd argument of MaSound_Start. MA-7: control 27 (SET_REPEAT) before Start, as the
reference does (the harness sets both). On both chips, GuitarMan (32 s), 110 s rendered:

| Passes | End (block where GET_STATE leaves 4) | Callback events |
| --- | --- | --- |
| 0 | never: endless | 126 at blocks 3199, 6399, 9599 |
| 1 | 3200 | 127 at 3199 |
| 2 | 6400 | 126 at 3199, 127 at 6399 |
| 3 | 9600 | 126 at 3199 and 6399, 127 at 9599 |

GET_POSITION returns to 0 at each repeat. The end of a sequence is seen as GET_STATE changing from 4 to 3 (polled
after each block, as the reference renderer does) or as event 127 through the callback; both happen in the same
block.

The pass count is fixed by the first MaSound_Start after a load (measured on the MA-5 through the engine host,
`tests/engine/test_engine_host.cpp`): once a sequence was started for one pass, a later Start, after a Stop or by a seek,
with 0, 100 or 255 passes plays one pass and ends; after a fresh load the same Start repeats. MaSound_Start takes 0
to 255 passes (256 returns -2). A host that changes the count must load the file again. After the end the MA-5 is silent; the MA-7 continues with the release (and for SMF a constant -20, polyfon).

### 5.7 Generate call sizes

GuitarMan, 20 s, frames per Generate call against the 480 of the reference: 240, 960 and 4800 give identical audio on
both chips; 1, 100, 479 and 481 give different audio on the MA-5 (not tried on the MA-7). The MA-5 wrapper splits
any request into chunks of rate/100 frames (read: RVA 0xAABA0), so multiples of 480 are the safe choice; read the
lamp/motor/state flags after each 480-frame call.

### 5.8 Cost

Mean time per 480-frame Generate + pump, inside one process (QueryPerformanceCounter):

| Tone | MA-5 mean | MA-7 mean |
| --- | --- | --- |
| GuitarMan (32 s) | 0.23 to 0.33 ms | 0.41 to 0.44 ms |
| 03issun01.mmf (406 s, MA-5 SMAF with lamp and motor events), first 120 s | 0.37 ms | 0.54 ms |
| AB00221GM7.MMF (MA-7), first 120 s | | 0.26 ms |

So 18 to 43 times real time on one core. Worst single blocks were 1 to 12 ms, while other jobs ran on the PC; those
are scheduling spikes (assumed), which a real-time host must cover with buffering of at least 50 ms. A whole render
including init and file reading: GuitarMan 1.3 s (MA-5), 1.9 s (MA-7).

### 5.9 Damaged files

500 damaged SMAF files made from 10 tones of all generations (MA-1 to MA-7), each with the CRC made right
(`tools/damage.py`, `tools/damage2.py`: random bytes, cut short, chunk sizes set to 0, 1, 0x7FFFFFFF, 0xFFFFFFFF or twice
the file, and 200 with bytes changed only inside sequence, setup and wave data), each rendered for 10 s in its own
process on both chips: no crash and no hang. MA-5: 112 played, 388 refused at load. MA-7: 187 played, 313 refused.
(polyfon reports the same for 400 files through the recompiled engines.) A host should still run the DLLs in a
separate process with a watchdog: a crash there must not take the program down (assumed good practice, nothing
crashed here).

## 6. Sample rates and output formats

| | MA-5 (M5_EmuSmw5) | MA-7 (M7_EmuSmw7) |
| --- | --- | --- |
| Rates | 22050, 32000, 44100, 48000 (others: EmuInitialize -1) | the same four (others: -2) |
| Generate | `MaSound_Generate(short *left, short *right, frames)` | `Mapi_EmuGenerate(void *bufs[2], frames)`, bufs[0] left, bufs[1] right |
| Sample type | signed 16-bit, two separate (not interleaved) buffers | signed 32-bit, two separate buffers |
| Channels | stereo always (measured: every render has two channels; no mono option found) | stereo |
| Saturation | inside the DLL: the 16-bit output rails are +32766 / -32767 (polyfon, measured there); GuitarMan has 263225 samples at the rails | inside the DLL too: the 32-bit words never exceeded magnitude 32767 on GuitarMan, AB00221GM7 and 03issun01 (828074 samples at 32767 on the last), so the host's clamp to 16 bits changes nothing |
| Volume | MaSound_Control 0 is a gain before that saturation (polyfon) | |

All four rates render on both chips (measured, GuitarMan, 20 s), each with its own output. MidRadio's Smaf.dll
uses 32 kHz (polyfon, read there), which folds partials above 16 kHz back into the audible band; 48 kHz is the
reference. The MA-3 chip ran at 48 kHz (polyfon, from Yamaha's catalogue).

## 7. HV: MAxHVDLL.dll and Hvd_mmf.dll

HV is Yamaha's "Human Voice" speech synthesis of the MA-5, driven by HV-Script text (converter 9 of MaSound plays
HV-Script, table 3.1). Both DLLs are tools around it, not part of the sound path (read: exports, imports, the
HVTool manual `text/SMAF Authoring Tool/ATS-MA5-SMAF/ATS-MA5-SMAF-D140-e/Doc/HVTool_UM_160_e.txt`).

| DLL | Version | Exports | What it is |
| --- | --- | --- | --- |
| MAxHVDLL.dll (HVTool folder of ATS-MA5-SMAF I140, also installed beside MA5_ATS.exe and AT-MA7.exe) | 1.5.0.1 (1.4.0.4 in the N-I230-j package) | GetMAxVersion, HVEventEdit, HVVoiceEdit, HVVoiceEditFromAT, HVVoiceEdit_MA7 (1.5.0.1 only), MAxHVDLL_CtrlHVScript (1.5.0.1 only) | MFC dialogs (imports PropertySheetA, CreateDialogIndirectParamA): the HV voice and HV event editors the authoring tools open. Signatures not read |
| Hvd_mmf.dll (HVTool/Plugin) | 1.0.2.1 | Hvd_GetDllInfo, Hvd_HvsCnv, Hvd_HvsCnvEx | a plug-in of HVTool that converts HV-Script; it imports only KERNEL32 (no UI, no emulator). From the names, it converts HV-Script text to an MMF (assumed) |

Neither was called. HVTool_S.exe itself (the HV-Script editor and player) is the program that uses them; not traced.

## 8. Recipe for the engine host

What the harness does, and what Edifon's engine host should do (everything here measured with the harness unless
marked):

1. One engine per process or per renamed copy of a pair. Put the DLLs in a folder of their own: the MA-5 pair
   (no M5_EmuSmw5.inf there or in the working directory) and the MA-7 pair without SMAFMMS7EMU.dll.
2. MA-5: `LoadLibraryEx(dir\M5_EmuSmw5.dll, LOAD_WITH_ALTERED_SEARCH_PATH)`, `MaSound_SetEmuPath(dir\M5_EmuHw.dll)`.
   MA-7: `SetCurrentDirectory(dir)`, then LoadLibraryEx of M7_EmuSmw7.dll.
3. Find the pump with the worker-loop signature (2.4); refuse to run when it is not found exactly once.
4. Patch the middleware's SetEvent import with the guard (2.3), if the orchestrator accepts it.
5. Init: MA-5 `MaSound_EmuInitialize(48000, 2, 0)` (USER 2 is the reference; choose 1 or 3 to accept contents
   classes 0x01 or 0x20, table 1.6). MA-7 `Mapi_EmuInitialize(0, cfg{+4 = 48000, rest 0}, 0, 0, 0, 0)`, `Mapi_Initialize()`.
   Both: `MaSound_Initialize(0, work, 0)`, DeviceControl (0x0D,0,0,0), (5,2,0,0), (6,0,0,0), (8,2,0,0), (9,0,0,0).
6. Load: Create(1), Load(1, data, size, 1, callback, 0), Open(1, id, 0, 0), Standby(1, id, 0), controls 0 = 127,
   2 = 0, 1 = 100. Keep the data alive until Unload. Errors come back as negative codes (3.7); the harness reports
   `-(stage * 1000 + |code|)` like the reference renderer.
7. Start: (MA-7: control 27 = passes) Seek(1, id, 0, 0, 0), Start(1, id, passes, 0).
8. Each block: Generate 480 frames, call the pump, read GetEmuInfo(4) & 3 (lamp, motor) and Control 6 (4 = playing)
   and Control 4 (position).
9. Next tone: Stop, Close, Unload, Delete, MaSound_Terminate, (Mapi_Terminate), EmuTerminate, then step 5 again. A
   tone rendered without this sounds different.
10. Live audition (MA-5): a separate engine (USER 0 + SetMidiMsg, or converter 3 under USER 2), not the one playing
    the song; MA-3 format voice SysEx only.
11. Exit: the harness ends with ExitProcess without terminating the DLLs; that never hung. FreeLibrary after
    EmuTerminate also worked (the reload case of 5.2). FreeLibrary without EmuTerminate was not tried.

## 9. The proof harness

Folder `D:/GitHub/edifon-ref/scratch/engine-api/`. C, 32-bit, MSVC 19.44 (Visual Studio 2022 Community), static CRT.

| File | What it is |
| --- | --- |
| `src/mahost.h`, `src/mahost.c` | the reusable part: load a pair from a folder, find the pump, guard SetEvent, offline init, load SMAF or SMF, start, controls, render one block with flags, unload, close; `mh_patch_import` |
| `src/render.c` | renders files and prints the reference renderer's line (FNV-1a 32 and the weighted byte sum over the PCM, the same end and tail rule); options for chip, folder, USER, rate, call size, seeks, jumps, stop, repeats, callbacks, a second tone in one process (same, reinit, reload, rename), no pump, no guard |
| `src/live5.c` | live MIDI demo, section 4.3 |
| `src/rmdprobe.c` | sends hex MIDI messages to the realtime converter and renders (env MMF: a SMAF sequence first) |
| `src/apitrace.c` | logs the DLLs' calls to Windows, section 1.8 |
| `src/tables.c` | probes converter ids, GetEmuInfo, DeviceControl and Control numbers, section 3 |
| `src/t7path.c` | Mapi_EmuSetPath experiment, section 1.7 |
| `tools/*.py` | disassembly helpers (`dis.py`, `xref.py`, `jt.py`, `argcount.py`, `findbytes.py`, `findwrites.py`, `ordcalls.py`, `peinfo.py`), `pumpscan.py` (build inventory, section 1.1), `damage.py`, `damage2.py`, `seekcmp.py`, `jumpcmp.py`, `stopcmp.py`, `classify.py`, `cclass.py`, `mtsu.py`; run with `D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe -I` (numpy for the compare scripts) |

Build (from any shell; the script calls vcvars32.bat):

    cmd /c D:\GitHub\edifon-ref\scratch\engine-api\build.cmd render live5 rmdprobe apitrace tables t7path

which runs, per program,
`cl /nologo /W3 /O2 /MT /D_CRT_SECURE_NO_WARNINGS /Foobj\ /Fe:bin\<name>.exe src\<name>.c src\mahost.c winmm.lib version.lib advapi32.lib user32.lib`.

Use:

    bin\render.exe --dir <folder of the MA-5 pair> in.mmf out.wav
    bin\render.exe --chip 7 --dir <folder of the MA-7 pair> in.mmf -
    bin\live5.exe <folder of the MA-5 pair> <output folder> dll|own

Results against polyfon's reference renderers (`tools/polyfon-render/render-ma5.exe`, `render-ma7.exe`, which are built from
the same DLL pairs by recompilation), one process per file, whole tone plus release tail, one pass (measured):

- MA-5: 31 corpus files picked over the contents types (MA-1 HandyPhone 0x00/0x01 with FM and ADPCM, MA-2 audio,
  MA-3 0x32/0x33 compressed and not, MA-5 0x34/0x35/0x37/0x42/0x44/0x45, a 406 s tone, lamp and motor tones):
  **31 of 31 lines identical**, 27 played and 4 refused with the same code (-2017 contents class, -2020). GuitarMan:
  `0 3200 3200 32000 b4c9d00d266c0624 1319 1319` from both.
- MA-7: 25 files (the same generations plus MA-7 format-3 tones 0x39 and 0x49 and SCAS class 0x20 files):
  **25 of 25 identical**.
- Both again after the SetEvent guard was added: all identical.

## 10. Builds compared

Edifon must name one MA-5 pair and one MA-7 pair as the reference. All distinct pairs Yamaha shipped are in
`D:/GitHub/edifon-ref/engines/` (8 MA-5, 4 MA-7; versions, hashes and products in `installed/INDEX.md` section 2.1; the
middleware hashes and pump RVAs are those of section 1.1 and 2.4). Everything below is measured unless marked.

### 10.1 How

- **Sample.** 228 corpus tones (`scratch/engine-api/sample.json`, picked by `tools/pick.py` from the chunk scan
  `tools/features.py`, spread evenly within each group): 40 MA-1/MA-2 HandyPhone (25 with an ADPCM audio track),
  70 MA-3 (contents types 0x32/0x33, 32 with stream PCM), 107 MA-5 (0x34..0x38, 0x42..0x45; 36 with an HV track
  `Mthv`, 37 with stream PCM), 6 MA-7 (format 3: every MA-7 SMAF in the corpus and the tool packages; there are no
  more) and 5 of other types. 139 of the tones that play on the MA-5 carry lamp or motor events.
- **Render.** Every tone on every pair: `bin/render.exe --seconds 15` (exactly 1500 blocks, one process per render, USER 2,
  48 kHz, SetEvent guard), 2736 renders. The line compared holds the PCM checksum, end block, length, lamp and motor
  block counts, or the load error (`builds-matrix.json`).
- **Harness on every pair.** All 12 pairs load, initialise and render through `mahost.c` unchanged: the worker-loop
  signature finds the pump in each (0x1330 in 1.4.0.1 to 2.0.1.4, 0x10C0 in 2.0.1.6, 0x1620 in 2.1.0.1 and 2.2.0.0,
  0x10D0 in all MA-7 builds; table of section 2.4, same hashes).
- **Differences** were measured on the raw PCM against the reference pair (`tools/bcmp.py`, `resid.py`, `bands.py`):
  residual level (difference signal against the reference, dB), overall level, best alignment within 10 ms,
  samples at the 16-bit rails, band levels and the 100 ms envelope. To find which DLL causes a difference, chip and
  middleware DLLs of different pairs were mixed (`builds-mix/`; the two DLLs of a chip have the same interface).

### 10.2 What is the same on every pair

- Refusals: the same tones refused with the same code on every pair of a chip (MA-5: 38, codes -17, -18, -20,
  -16, -22, -19; MA-7: 21). No crash and no hang in 2736 renders.
- Length, end of sequence, lamp and motor block counts: identical on every pair for every tone.
- MA-1, MA-2 and MA-3 content on the MA-5 pairs: all 94 playing tones identical in every sample on all 8 pairs.
- 55 of 96 playing MA-5 tones: identical on all 8 pairs.

### 10.3 MA-5 pairs

Grouping per tone (pairs in age order, 1.5.0.0+1.4.0.1 ... 1.6.0.0+2.2.0.0; equal letters mean identical output):

| Pattern | Tones | Content |
| --- | --- | --- |
| AAAAAAAA | 187 | everything except the 41 below |
| ABCDEEEE | 38 | MA-5 |
| ABCDEEEF | 2 | MA-5 (NightSEssion, WelcomeToG6EX) |
| ABCDEFFF | 1 | MA-5 (Devote_RipeEX5) |

**The four older chip DLLs (M5_EmuHw 1.5.0.0 to 1.5.3.0) are not deterministic.** On these 41 tones their output
changes from run to run: EndlessWay.mmf rendered five times 1.5 s apart gave five different checksums with 1.5.0.0 and
with 1.5.3.0, and the matrix values differ again; four runs started in the same second agreed. With the chip DLL's
`GetLocalTime`, `GetSystemTime`, `GetTimeZoneInformation` imports patched to answer a fixed date (render.c, env
FIXTIME), repeated runs agree and 1.5.0.0 and 1.5.3.0 give the same output. So these builds seed something from the
wall clock (assumed: the C runtime's `time()` feeding a random generator). M5_EmuHw 1.5.5.0 imports the same functions
but its output does not change with them (measured: the same checksum with the fixed date), nor run to run.
With the fixed date the old pairs group as: all four equal on 26 tones, {1.5.0.0, 1.5.1.0} and {1.5.2.0, 1.5.3.0} on
14, three groups on 1; none equals the reference.

How far the old pairs are from the reference (41 tones, residual against the 2.0.1.4 pair; min / quartiles / max):
oldest pair -100.1 / -56.2 / -37.7 / -13.4 / -2.5 dB; 2.0.1.1+1.5.3.0 the same within 0.3 dB. On 20 tones the residual is
above -30 dB, which is audible; the overall level stays within 0.25 dB and the band levels mostly within 0.5 dB, with
more energy above 4 kHz on some (Almarock.mmf: +1.6 dB at 4 to 8 kHz with the oldest pair, +4.4 dB with 1.5.2.0); the
envelopes agree within 1 dB in most 100 ms windows (Almarock: 16 of 150 windows over 1 dB, at most 3.4 dB). No time
shift (best alignment 0 on every tone measured). Clipping is about the same, Almarock excepted (22478 samples at the
rails with the reference, 26343 to 27613 with old pairs). In short: the same notes, levels and timing, with different
fine waveform detail and randomness. Examples (residual with the oldest pair): Almarock -2.5 dB, DubMe -6.8,
02_JapaneseAnime -5.9, EndlessWay -8.0 (FM, stream PCM), HouseCatalogue -11.1, Safari -13.2, CheckItBoy -16.7 (HV
tones), HVALMail1_SMAFHV -92.7 (HV, practically equal). 29 of the 34 playing HV tones and 14 of 31 stream-PCM tones
are among the 41.

Which DLL causes it (mixing): middleware 2.0.1.4 with any old chip DLL (1.5.0.0, 1.5.2.0, 1.5.3.0) matches no shipped
pair on any of the 41 tones; chip 1.5.5.0 with old middleware (1.4.0.1 or 2.0.1.1) matches the reference on 30 to 31 of
41. So the change is mainly in **M5_EmuHw 1.5.5.0** (2004-09-24), with smaller middleware changes on 7 to 8 tones.

The newer pairs among themselves:

| Tone | 2.0.1.6 + 1.5.6.0, 2.1.0.1 + 1.5.6.0 | 2.2.0.0 + 1.6.0.0 | Cause (mixing) |
| --- | --- | --- | --- |
| Devote_RipeEX5.mmf | one block differs by 1 LSB (residual -141.5 dB) | the same | middleware 2.0.1.6 and later |
| NightSEssion.mmf | equal to 2.0.1.4 | residual -31.3 dB from 9.9 s, 91 blocks of 1500, level -0.02 dB | chip DLL 1.6.0.0 |
| WelcomeToG6EX.mmf | equal to 2.0.1.4 | residual -57.9 dB from 0.22 s | chip DLL 1.6.0.0 |

On the other 187 + 38 tones the four newer pairs are identical in every sample.

### 10.4 MA-7 pairs

Grouping (order 1.10.0.0+1.3.0.0, 1.11.0.0+1.5.0.0, 1.12.0.0+1.6.0.2, 1.8.0.1+1.1.0.0):

| Pattern | Tones | Content |
| --- | --- | --- |
| AAAA | 127 | MA-1/2, MA-3, MA-5 |
| ABBA | 93 | 22 MA-3, 71 MA-5: {1.1, 1.3} against {1.5, 1.6} |
| AAAB | 6 | the 5 MA-7 tones and one MA-3 tone: 1.1 differs, the rest agree |
| ABBC | 2 | FightingGame (MA-5), Blossom-Q (MA-7): three groups |

All four pairs are deterministic (TheWholeEnchilada three runs each). The ABBA differences are small: residual of
the 1.3 pair against 1.6 on 12 of them: -102 to -85 dB on 8, -45.3, -37.6, -31.4 and -23.7 dB (EndlessWay) on the rest;
level within 0.01 dB. Mixing places them in the chip DLL: chip 1.10.0.0 with middleware 1.5 or 1.6 gives the old
output, chip 1.11.0.0 or 1.12.0.0 with middleware 1.3 gives the new one (24 of 24 tones). The 1.1.0.0 pair differs on
MA-7 content in an audible way: TheWholeEnchilada residual -10.5 dB, envelope up to 5.6 dB apart in 9 of 150 windows,
clipped samples 49 against 65; AB00221GM7 residual -45.4 dB, -2.2 dB below 125 Hz. Its chip DLL 1.8.0.1 does not
combine with newer middleware (no output matched), so the cause within that pair is not separated.

### 10.5 What Yamaha says

No document in `edifon-ref/text` describes changes to the emulators (searched for emulator, EmuHw, EmuSmw, エミュレータ
and the version numbers). The only dated hint: ATS-MA5-SMAF 1.3.3 (2004-11-15, `ATS-MA5-SMAF_INT_140_e.txt` history)
"added HV documents and the HV Tool", the first package with M5_EmuHw 1.5.5.0 (2004-09-24 by its PE stamp). That HV and
the clock dependence were reworked for that release is assumed from this coincidence and from 29 of 34 HV tones
changing. The PE stamps and version resources are in INDEX.md 2.1; the version resources carry no comments.

### 10.6 Recommendation

**MA-5: M5_EmuHw 1.5.5.0 + M5_EmuSmw5 2.0.1.4** (`engines/ma5-hw1.5.5.0-smw2.0.1.4`). Reasons: it is deterministic; it
is identical in every sample to 2.0.1.6 and 2.1.0.1 on all 190 playing tones and to the newest 2.2.0.0 pair on 187 of
190 (the 3 others at -31 dB or quieter); it is the pair Yamaha shipped most (7 packages: ATS-MA5-SMAF 1.3.3 and 1.4.0,
ATS-MA3-L, ATS-SMAFPhraseL2); it is what polyfon and the web player are built from, so Edifon, Polyfon and the MMF web
player play a tone alike, and the reference renderer's checksums apply. The newest pair (2.2.0.0 + 1.6.0.0, shipped in
MidRadio 7.2, SMAF Sound Decorator and SCAS 7.5x) is the alternative: its pump takes a lock, so it needs no SetEvent
guard, at the price of two tones differing slightly from Polyfon. The four older pairs should not be offered as
reference or as a normal setting: they differ audibly on 20 of 96 MA-5 tones and give a different result on every
run, so a render could not be repeated or checked. If they are offered at all (for "how ATS-MA5 1.2 played it"),
the host must answer their clock calls with a fixed date to make them repeatable, and say that it does.

**MA-7: M7_EmuHw 1.12.0.0 + M7_EmuSmw7 1.6.0.2** (`engines/ma7-hw1.12.0.0-smw1.6.0.2`). Reasons: newest, identical to the
1.11.0.0 + 1.5.0.0 pair on all 207 playing tones, shipped in MCP-MA7 1.6.2, SCAS 7.5x and Wave Sound Decorator 1.12, and
equal to polyfon's MA-7 reference renderer. The 1.10 + 1.3 pair differs only inaudibly on older content and agrees on
MA-7 content; the 1.8 + 1.1 pair differs audibly on MA-7 content and is not worth offering.

What was not measured: listening tests; content outside the corpus; SMF through the MA-5 converter 5 and the MA-7
Mapi_Melody path on the older pairs; USER values other than 2.

## 11. Not established

- MA-7 live MIDI (4.6): read only, not run.
- What MaSound_Create ids 6, 7, 10, 12 (USER 5) and 13 (MA-7) convert; what the eight USER builds differ in besides
  contents classes and converters.
- The meaning of backend bit 7 (0x81) and of MA5_DmbIF / MA5_HwIF (not present).
- Why a renamed MA-7 pair fails to initialise (5.2), and the exact cause of the MA-7 working-directory rule (1.7).
- Why USER 0 live MIDI is louder than USER 2 (4.3).
- Pause/Restart, Phrase_*, converters 4, 9, 11, the Mapi_Phrase/Hvs/Stm/Din/Dtmf/Rec families: not exercised.
- Mono output, other channel layouts: none found, not searched exhaustively.

## 12. What building the engine host showed

The engine of the program (`src/engine`: `Core` drives a pair in-process, `edifon-engine.exe` runs one Core per
process, `Client` talks to a host) follows sections 1 to 8. What implementing it added, all measured with the
debug and release builds of the program on this PC unless marked:

- **Threads.** The host loads the DLLs, initialises them and renders on its one thread, which also reads the
  commands between blocks. The only other thread in the host is the middleware's worker (1.8); with the SetEvent
  guard of 2.3 it never runs the pump. Nothing in the DLLs needs a message loop or a window. A Core must stay on the
  thread that opened it: the guard recognises the rendering thread by its id.
- **Output equal to the reference** through the host: the 9 MA-5 and 3 MA-7 tones of the short list (2 s each) and
  57 MA-5 and 27 MA-7 tones of the long list (whole tones with their tails), each loaded into a host that had played
  the tones before it, give the reference renderers' lines exactly (`tests/engine/test_engine_host.cpp`,
  `tests/data/engine/golden.txt`). The same with the MinGW build of the host.
- **The reference renderers at hand do not play MIDI.** `edifon-ref/tools/polyfon-render/render-ma5.exe` and
  `render-ma7.exe` answer every Standard MIDI File of the corpus with `load=-2016`: they predate polyfon's MIDI
  support. The MIDI lines of the golden list therefore come from the engine-api harness of section 9, which drives the
  original DLLs; the host gives the same lines.
- **Timing** (release build, MinGW, GuitarMan, default lead of 6 blocks, a real-time reader on miniaudio's null
  device with a 39 ms buffer): host start with the hash check of the DLLs 83 ms (debug build 160 to 480 ms); a load
  0.7 ms, or 19 to 26 ms when the DLLs are initialised again first, which every load after the first one does (5.2);
  the play command 0.3 ms; the first loud sample is read 15 ms after the play command, a seek is heard after 31 ms
  (both flush what was rendered ahead), a live note 48 ms after it is sent (no flush: it waits behind the lead); the
  device buffer adds its 39 ms to each. The host used 1.8 % of one core while playing (debug build 5 %). With the
  main thread idle for 200 ms at a time over 5 s, the reader had no underrun: the sound path does not involve it.
- **Restarting playback after an edit** therefore costs a load with re-initialisation (about 20 ms) and a start
  (under 1 ms), and is heard after about one block plus the device buffer.
- **What the player added** (`docs/dev/player.md`). Protocol version 2: every block carries the host's flush count,
  and the replies to Start, Stop, Seek, StartLive, Unload and Reinit carry the count after the command, so that a
  status from before a seek is never taken for the new position. The host counts its lead from the blocks written
  after the last flush: before, blocks made stale by a flush counted, and a host that no reader took from (a second
  host getting ready) rendered nothing after a start until a reader came, which delayed the player's start by
  1.5 s. A host can render ahead from a position (Start in render mode with a position) and then switch to playing
  in real time (SetMode) keeping what it rendered: the player uses that to switch to an edited version without a gap.
- **Hardening** (protocol 3). Every host is in a kill-on-close job of the client's process (where the system allows
  it) and has a watchdog thread on the client's process, so it ends with the application even while a DLL call
  hangs (measured: a client killed hard, its host gone within 1.5 s). The file to load reaches the host as a handle
  of the host's own, not by a name. Requests are at most half the command pipe's buffer. Tempo and key are clamped
  to 70..130 % and -12..12 (3.2). The DLLs are hashed through handles that deny writing and renaming, held until
  the process ends, so the files hashed are the files loaded.

## 13. SMAF Phrase through the emulators

How a host would play a SMAF Phrase file (.spf, docs/spec/smaf-phrase.md) on the emulator DLLs. **Nothing in this
section was run**: it is read from the export tables and the code of M5_EmuSmw5.dll 2.0.1.4 and M7_EmuSmw7.dll 1.6.0.2
(pefile and capstone) and from the MA-3 middleware sources (`maphrwrp.h` 1.4.7.0, `maphrcnv.c` 1.6.0.0, folder
`YMU762` of the public wegi1 repository), which the MA-5 builds inherit (assumed: same function names, argument counts
and table order).

### 13.1 Not through MaSound_Create

The converter id for phrases, 2 (`MASMW_CNVID_PHR`), is refused by every build: -4 on MA-5, -1 on MA-7 (measured,
section 3.1). In the middleware the phrase player does not go through the converter table at all: it creates its own
sequencer when the phrase interface is initialised (read: `maphrcnv.c` `ResourceCreate`, which calls
`MaSndDrv_Create(1, 20, 0x15, 16, 0, MaPhrCnv_Convert, ...)` for 20 ms ticks, and a second, audio sequencer). A
phrase is loaded and played with the Phrase functions.

### 13.2 The MA-5 exports

M5_EmuSmw5.dll exports the whole application interface of `maphrwrp.h` (ordinals 21..42) and the file checker
`malib_smafphrase_checker` (48). All are cdecl (the export thunks end in a plain `ret`, read); the argument counts
read from the thunks (`argcount.py`) agree with the header:

| Ord | Function (maphrwrp.h) | Table slot |
| --- | --- | --- |
| 21 | `int Phrase_Initialize(void)` | +0x04 |
| 42 | `int Phrase_Terminate(void)` | +0x08 |
| 22 | `int Phrase_GetInfo(struct info* dat)` | +0x0C |
| 23 | `int Phrase_CheckData(unsigned char* data, unsigned long len)` | +0x10 |
| 24 | `int Phrase_SetData(int ch, unsigned char* data, unsigned long len, int check)` | +0x14 |
| 25 | `int Phrase_Seek(int ch, long pos)` (ms) | +0x18 |
| 26 | `int Phrase_Play(int ch, int loop)` | +0x1C |
| 29 | `int Phrase_Stop(int ch)` | +0x20 |
| 27, 28 | `int Phrase_Pause(int ch)`, `int Phrase_Restart(int ch)` | +0x24, +0x28 |
| 31 | `int Phrase_Kill(void)` | +0x2C |
| 38, 35 | `void Phrase_SetVolume(int ch, int vol)`, `int Phrase_GetVolume(int ch)` | +0x30, +0x34 |
| 39, 36 | `void Phrase_SetPanpot(int ch, int pan)`, `int Phrase_GetPanpot(int ch)` | +0x38, +0x3C |
| 32 | `int Phrase_GetStatus(int ch)` | +0x40 |
| 33, 34 | `long Phrase_GetPosition(int ch)`, `long Phrase_GetLength(int ch)` (ms) | +0x44, +0x48 |
| 30 | `int Phrase_RemoveData(int ch)` | +0x4C |
| 41 | `int Phrase_SetEvHandler(void (*func)(struct event*))` | +0x50 |
| 40, 37 | `int Phrase_SetLink(int ch, unsigned long slave)`, `unsigned long Phrase_GetLink(int ch)` | +0x54, +0x58 |
| 48 | `long malib_smafphrase_checker(unsigned char* data, unsigned long size, void* info)` | +0x64 |

The MA-5 middleware header (`masound.h` 3.0.8, Kingmos-GUI copy in `scratch/engine-api/ext/kingmos_masound.h`) declares the
same 22 functions with the same signatures and names converter 2 "SMAF/Phrase L1/L2" (read), so the MA-5 builds were
meant to play level 2 too.

How the DLL dispatches them (read, 2.0.1.4): every export calls a method of the one global object (0x1023B6E0) that
enters the object's lock (EnterCriticalSection at +0x4E68), returns -1 when the byte at +0xC4 is 0xFF (assumed: the
emulator is not initialised), and otherwise calls through a table of 28 pointers at 0x10391D30 ("table slot" above).
`MaSound_EmuInitialize` fills that table from the middleware build its `user` argument chooses (RVA 0xAA320, section
1.6); the builds of user 0 (fill code at RVA 0xCE290) and user 2 (RVA 0x81940) set all 28 slots (read). So the phrase
functions exist in each build, behind the same lock as the MaSound functions.

What they do, from the middleware source (read; assumed the same in the DLL):

- `Phrase_Initialize` creates the phrase sequencer (20 ms ticks, "MA-1/2 compatible" drums, mono) and sets the master
  volume to 127. It must come after `MaSound_Initialize`. `Phrase_Terminate` stops and removes everything.
- Up to 4 phrases are loaded at once, `ch` 0..3; phrase n plays on synthesizer channels 4n..4n+3.
- `Phrase_SetData(ch, data, len, check)` loads (the file checker runs when check is 1) and makes the phrase ready. It
  returns 0 or -1; the checker's own codes (smaf-phrase.md: -16 file, -17 class, -18 type, -22 length ...) come from
  `malib_smafphrase_checker(data, len, NULL)`, which a host should call first so that it can say why. The data must
  stay valid until `Phrase_RemoveData` (assumed, as for MaSound_Load).
- `Phrase_Play(ch, loop)`: 0 plays endlessly, n plays n passes. `Phrase_GetStatus` gives 1 no data, 2 ready, 3 playing,
  4 ending, 5 paused, plus 0x10 for a linked slave.
- The event handler gets `struct event { int ch; int mode; }`: mode -1 at the end of the last pass (the phrase is ready
  again), -2 at the end of a pass that repeats, 0..15 for the user events FF 1n of the sequence. It is called from the
  sequencer, so on the thread that runs the pump (assumed).
- `Phrase_GetInfo` fills `struct info { long MakerID; int DeviceID; int VersionID; int MaxVoice; int MaxChannel; int
  SupportSMAF; long Latency; }`; the MA-3 source says DeviceID 6, 4 voices, 4 channels, SupportSMAF 1 (L1 only).
  Whether the MA-5 builds play L2 files was not established.
- A phrase and a ringtone loaded with MaSound_Create(1) use different sequencers and can play together (read: the
  middleware creates them apart; not measured).

### 13.3 The MA-7 exports

M7_EmuSmw7.dll exports `Mapi_Phrase_GetInfo` (53), `_CheckData` (54), `_SetData` (55), `_Seek` (56), `_Play` (57),
`_Pause` (58), `_Restart` (59), `_Stop` (60), `_RemoveData` (61), `_Kill` (62), `_GetStatus` (63), `_GetPosition` (64),
`_GetLength` (65), `_GetVolume` (66), `_GetPanpot` (67), `_GetLink` (68), `_SetVolume` (69), `_SetPanpot` (70),
`_SetLink` (71), `_SetEvHandler` (72), and `Mapi_Phrase_Audio{Load, Open, Control, Standby, Start, Stop, Seek, Close,
Unload}` (73..81) (read). There is no `Mapi_Phrase_Initialize` or `_Terminate`: the phrase part is presumably set up
by `Mapi_Initialize` (assumed). The names follow maphrwrp.h, so the arguments probably do too, but the x86 thunks go
through further objects and their argument counts were not read. The Ghidra export of an ARM build of the MA-7 middleware
(libsmaf, `docs/ghidra_ma7_arm32`) gives `Mapi_Phrase_SetData(int, uchar*, uint, int)`, `Mapi_Phrase_CheckData(uchar*, uint)`,
`Mapi_Phrase_GetInfo(MAPI_PHRASEINFO*)`, `Mapi_Phrase_SetEvHandler(void (*)(MAPI_PHRASEEVENT*))`, `Mapi_Phrase_SetLink(int, uint)`,
`Mapi_Phrase_Seek(int, int)`, and for the audio part `Mapi_Phrase_AudioLoad(uchar*, uint, uchar)`,
`_AudioOpen(int, uint, callback)`, `_AudioStart(int, ushort)` (read); for some functions (Play, SetVolume) the decompiler
shows fewer arguments than the MA-5 header has, which is a limit of the export, not established as a difference.

### 13.4 Calling sequence for the engine host (MA-5; assumed, to be measured)

1. Load the pair, find the pump, initialise offline (`MaSound_EmuInitialize(48000, 2, 0)`), `MaSound_Initialize` and
   the device controls, as in section 8 steps 1 to 5. No `MaSound_Create`.
2. `Phrase_Initialize()`; `Phrase_SetEvHandler(handler)`.
3. `malib_smafphrase_checker(data, size, NULL)` for a reason when it fails; `Phrase_SetData(0, data, size, 1)`.
4. `Phrase_SetVolume(0, 127)`, `Phrase_SetPanpot(0, 64)` (the application's expression and pan; the player's own
   channel volume starts at 100).
5. `Phrase_Play(0, passes)`.
6. Each block: `MaSound_Generate(480)`, the pump, `Phrase_GetPosition(0)` for the position; stop when the handler has
   seen mode -1 or `Phrase_GetStatus(0) & 0x0F` is 2 again. User events arrive as modes 0..15.
7. `Phrase_Stop(0)`, `Phrase_RemoveData(0)`, `Phrase_Terminate()`, then the teardown of section 8 step 9.

What to measure first: that `Phrase_Initialize` succeeds after the offline initialisation; that the pump drives the
phrase sequencer (the position advances while generating); which USER builds accept L2 files; when the end event
comes against the play length; and whether a phrase and a ringtone sound together.

### 13.5 Measured through the engine host (MA-5 2.0.1.4, default USER)

The host plays phrases this way since the player's third round (`src/engine/core.cpp`, `tests/engine/test_engine_host.cpp`
"SMAF Phrase files through the MA-5's phrase interface"):

- `Phrase_Initialize` returns 0 after the offline initialisation (no audio device), and the pump drives the phrase
  sequencer: `func/prog.spf` (`Phrase_GetLength` 18000 ms) ends after 1802 blocks of 10 ms, sounding in 1801 of them;
  `vol.spf` (8000 ms) after 802, `UserEvent.spf` (12380 ms) after 1240; `Voice/122-0-001.spf` (36560 ms) is at
  29980 ms after 3000 blocks. So the end comes at the play length, to the block.
- `Phrase_GetStatus` is 3 while playing and leaves 3/4 at the end; `Phrase_GetPosition` then answers -1.
- `Phrase_Seek(0, 5000)` before `Phrase_Play` starts the phrase at 5000 ms (the first block reports 5000 to 5200).
- A SMAF Phrase is recognised by its contents type: the files start with `MMMD` and a `CNTI` whose second byte is
  0xF0, not with `MMMG` (`MMMG` is a chunk inside).
- Level 2 plays too: Yamaha's L2 samples `DeadHeat.spf`, `ThinkingTime.spf` and `LevelUp.spf` (ATS-SMAFPhraseL2
  1.3.4.1) render with sound through the default build (DeadHeat: 32.7 s of its 33.4 s above -40 dB).
- The phrase interface has no speed or key control; the host answers `kNotAvailable` for those.
- Not measured: the MA-7's `Mapi_Phrase_*` (not driven; the host refuses a phrase on the MA-7 with kNotAvailable),
  other USER builds, a phrase and a ringtone sounding together, and the user events (modes 0..15) beyond counting.
