# Toolchain for the XP-capable build

This page says which compiler builds the shipped Edifon executable, why, how to get it, which flags it needs, what
the compatibility audit checks, and what is still unverified. Everything here was established on 2026-12-14 on
Windows 11 (build 28120). Nothing was run on a real Windows XP or Windows 7: every "XP" statement below is a static
check of the import table against XP's own DLLs, plus a run on Windows 11.

Tags used: **(measured)** done here, on the named file or program; **(read)** taken from a named file or document;
**(assumed)** believed but not checked.

## Decision

The shipped build uses **MinGW-w64 GCC 16.2.0, i686, msvcrt, posix threads, DWARF-2 exceptions** from the
mingw-builds project (niXman), archive `i686-16.2.0-release-posix-dwarf-msvcrt-rt_v14-rev1.7z` (mingw-w64 runtime v14.0.0).
Everything is linked statically; the only C runtime DLL is the system `msvcrt.dll`.

Reasons, each measured on the probe programs described below:

1. A statically linked C++17 program from it imports only XP SP3 exports: 0 violations against XP SP3 and Windows 7
   SP1, console and GUI subsystem, and the same for the Dear ImGui DirectX 9 example (after one small patch, see
   "Libraries") and the miniaudio program (measured).
2. Its runtime libraries (`libstdc++.a`, `libgcc_eh.a`, `libwinpthread`, mingw CRT) contain no SSE or SSE2 instructions,
   so the program runs on CPUs without SSE2 unless we ask for SSE2 ourselves (measured: capstone disassembly of the
   linked probe, the only SSE-group instruction is `pause`, which is `rep nop` and runs as a no-op on older CPUs (assumed)).
   The WinLibs build of the same GCC fails exactly this point (see the candidate table).
3. The posix thread model keeps the C++ runtime off Vista-only kernel32 functions. The win32 thread model of the
   same release imports `GetThreadId` as soon as clocks, `random_device`, `std::stoi` or `exception_ptr` are linked, and
   also `InitializeConditionVariable`, `SleepConditionVariableCS`, `WakeConditionVariable` and `WakeAllConditionVariable`
   with iostreams, locale, regex or filesystem; with `_WIN32_WINNT=0x0501` its `<mutex>` does not even compile (measured).
4. The compiler itself runs from its folder without PATH changes and without administrator rights; nothing is
   installed (measured: the CMake build below ran with the toolchain's `bin` not on PATH).
5. The whole Edifon tree builds with it through `cmake/toolchain-mingw-i686.cmake` with no warning, and its three
   programs pass the audit; the test program passes as in the MSVC build, and the engine host built by MinGW renders
   the reference checksums (measured; see "The MinGW build of the whole tree").

## Getting the toolchain

| Item | Value |
| --- | --- |
| Release page | https://github.com/niXman/mingw-builds-binaries/releases/tag/16.2.0-rt_v14-rev1 |
| File | https://github.com/niXman/mingw-builds-binaries/releases/download/16.2.0-rt_v14-rev1/i686-16.2.0-release-posix-dwarf-msvcrt-rt_v14-rev1.7z |
| Size | 109409982 bytes |
| SHA-256 | `9773342cba88efe50e6f3ddd021ac6f1d9ac1957301705fe64def22f501f0dd4` (measured; equals the digest GitHub's release API lists for the asset) |
| Unpacked | `D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt/mingw32/` (about 0.5 GB) |

Steps (Git Bash; no administrator rights, nothing is registered):

    mkdir -p D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt
    cd D:/GitHub/edifon-ref/toolchains/mingw-builds-16.2.0-posix-msvcrt
    curl -L --fail -o archive.7z https://github.com/niXman/mingw-builds-binaries/releases/download/16.2.0-rt_v14-rev1/i686-16.2.0-release-posix-dwarf-msvcrt-rt_v14-rev1.7z
    sha256sum archive.7z        # must print 9773342c...0dd4
    "C:/Program Files/7-Zip/7z.exe" x archive.7z     # creates mingw32/

The toolchain file finds it there by default. Elsewhere, set `EDIFON_MINGW_ROOT` to the folder that holds
`bin/g++.exe` (environment variable or `-DEDIFON_MINGW_ROOT=`). Then:

    cmake --preset mingw-i686-release
    cmake --build --preset mingw-i686-release

or, without the preset, `cmake -G Ninja -B build/mingw -DCMAKE_TOOLCHAIN_FILE=cmake/toolchain-mingw-i686.cmake`.

A pitfall when calling the compiler by hand from Git Bash: `PATH="D:/...:$PATH"` breaks, because the colon of `D:`
splits the entry. Use `/d/...` (measured: the GCC 8.1 and win32-thread compilers then cannot find
`libwinpthread-1.dll` and fail without a message). The chosen compiler does not need its `bin` on PATH at all.

## Flags

Set by `cmake/toolchain-mingw-i686.cmake`:

| Flag | Why |
| --- | --- |
| `-march=i686 -mtune=generic` | The compiler's default (read: `g++ -v`, `--with-arch=i686`), written out so it is not raised by accident. Needs CMOV, so Pentium Pro / Pentium II and later; P5 Pentium MMX and AMD K6 are excluded (assumed from the ISA). |
| `-D_WIN32_WINNT=0x0501 -DWINVER=0x0501` | The MinGW-w64 v14 headers default to `0x0A00` (measured). With `0x0501`, Vista+ functions such as `InitializeSRWLock` and `GetTickCount64` are not declared and a direct call fails to compile (measured). The root `CMakeLists.txt` defines the same values. |
| `-DNTDDI_VERSION=0x05010300` | Windows XP SP3. |
| `-static -static-libgcc -static-libstdc++` | No `libgcc_s_dw2-1.dll`, `libstdc++-6.dll`, `libwinpthread-1.dll` next to the exe (measured: the probes import only system DLLs). |
| `-Wl,--major/minor-subsystem-version,5,1`, `--major/minor-os-version,5,1` | The XP loader refuses subsystem version 6.0 (assumed from Microsoft's XP targeting notes; not run on XP). ld's own default is 4.00 (measured), which XP also accepts; 5.01 states the real minimum. |
| `EDIFON_SSE2=ON` (option, default OFF; preset `mingw-i686-sse2`) | Adds `-msse2 -mfpmath=sse -fno-tree-vectorize -fno-tree-slp-vectorize -mstackrealign`. The owner decided that the shipped build stays plain i686 without SSE2 and that the tests must pass both ways, so the SSE2 build is a check build. The vectoriser is off because of the TLS alignment trap (Known traps); `-mstackrealign` because Windows hands callbacks a stack aligned to 4 bytes only (assumed from the x86 Windows calling convention, not measured). |

Not set, on purpose: `-ffunction-sections -Wl,--gc-sections` does not remove the unused ImGui DWM function and
its `dwmapi.dll` import (measured), so it is no fix for import problems.

## Candidates evaluated

All built the same probe (`D:/GitHub/edifon-ref/scratch/toolchain-xp/src/cxx17test.cpp`: string, string_view,
vector, map, unordered_map, function, unique_ptr, shared_ptr/weak_ptr, optional, variant/visit, algorithms,
exceptions thrown and caught in the main thread and in a `CreateThread` thread, static initialisers, a function-local
static, wide-character Win32 calls with Cyrillic and CJK file names, `printf` of doubles, 64-bit division and
`PRId64`, `time`/`gmtime`/`strftime` and `GetSystemTimeAsFileTime`), with `-O2 -static -static-libgcc -static-libstdc++
-D_WIN32_WINNT=0x0501`, as console and as GUI program. "Run" is Windows 11 only.

| Candidate | Source, SHA-256 of archive | Run here | XP SP3 audit | Win 7 SP1 audit | SSE in runtime libs | Probe size (stripped) |
| --- | --- | --- | --- | --- | --- | --- |
| **mingw-builds 16.2.0 posix msvcrt** (chosen) | niXman release above, `9773342c...` | all checks pass | pass, 119 imports from kernel32 + msvcrt | pass | none | 839593 (358414) |
| WinLibs 16.2.0 posix msvcrt r3 | github.com/brechtsanders/winlibs_mingw release `16.2.0posix-23.1.3-14.0.0-msvcrt-r3`, file `winlibs-i686-posix-dwarf-gcc-16.2.0-mingw-w64msvcrt-14.0.0-r3.7z`, `d74244fd8ebc2131ae23e554cc4f698cfcf57d83dc8684412e333e88737b24f5` | all checks pass | pass, 118 imports | pass | **yes**: SSE/SSE2 code (`movdqu`, `movups`, `punpckldq`) in `libstdc++.a` (string-inst, wstring-inst, random, sso_string, eh_alloc, hashtable) and `libgcc_eh.a` (unwind-dw2), 1000+ instructions in the probe | 894627 (370702) |
| mingw-builds 16.2.0 win32 threads msvcrt | same niXman release, `i686-16.2.0-release-win32-dwarf-msvcrt-rt_v14-rev1.7z`, `067d23294bcc8a16624e9f7a9eb7f7d8ceb16a248aa7b9f0bfd928fb5a3cd6b4` | all checks pass | **fail**: `GetThreadId` and the four condition-variable functions | pass | none | 813697 |
| mingw-builds 8.1.0 posix dwarf (rt_v6) | sourceforge.net/projects/mingw-w64, Toolchains targetting Win32 / Personal Builds / mingw-builds / 8.1.0 / threads-posix / dwarf, `i686-8.1.0-release-posix-dwarf-rt_v6-rev0.7z`, `adb84b70094c0225dd30187ff995e311d19424b1eb8f60934c60e4903297f946` (MD5 `07583a27...fafe` matches SourceForge's listing) | all checks pass | pass | pass | none | 715644 (259086) |
| MSVC v143 (VS 2022, 14.44) x86 `/MT` | installed | all checks pass | **fail**, 9 imports (below) | pass | not checked | 227840 |

Why not GCC 8.1 although it passes: no `std::to_chars`/`from_chars` for floating point, its `<filesystem>` does
not compile in C++17 mode, and a `thread_local std::string` crashes at exit (measured: exit code 139). It is also
eight years older; nothing it gives is missing from 16.2.

The x87 detail every candidate shows: the probe's first version compared `strtod("2.5e-3") == 0.0025` directly and
that failed with the GCC 16 builds (measured), because on i686 the return value stays in an 80-bit x87 register.
Stored into a `double` first, both values are bit-identical (`0x1.47ae147ae147bp-9`). See "Known traps".

## What the C++ runtime brings in

Final import table of the GUI probe, chosen toolchain (measured, `audit.py --list`): 58 functions from kernel32 and
61 from msvcrt, all present in XP SP3. Which library asked for what (measured with `-Wl,-Map -Wl,--cref`):

| Static library | kernel32 functions it imports |
| --- | --- |
| CRT start-up (`crt2.o`, `crtbegin.o`, `libmingw32.a`) | `SetUnhandledExceptionFilter`, `Sleep`, `LoadLibraryA`, `GetProcAddress`, `GetModuleHandleA`, `FreeLibrary`, critical sections, `TlsGetValue`, `VirtualProtect`, `VirtualQuery` |
| `libmsvcrt.a` replacement code | `GetCPInfo`, `LoadLibraryW`, `GetProcAddress`, `MultiByteToWideChar`, `WideCharToMultiByte` |
| `libpthread.a` (winpthreads) | 41 functions, all XP: events, semaphores, critical sections incl. `TryEnterCriticalSection`, `Tls*`, `QueryPerformanceCounter`, `GetTickCount`, `Get/SetThreadContext`, `Suspend/ResumeThread`, `_beginthreadex` |
| `libstdc++.a` | `FormatMessageA`, `LocalFree` |

msvcrt functions that XP's `msvcrt.dll` (7.0.2600.5512) lacks, such as `_set_invalid_parameter_handler`,
`_configthreadlocale`, `__acrt_iob_func`, `_initterm_e`, `rand_s`, are referenced by the start-up code and libstdc++
but resolved by replacement code inside `libmsvcrt.a`, so they never reach the import table (measured: absent from the
final imports). Some replacements look the real function up at run time: the file contains the strings
`rand_s`, `SystemFunction036`, `_localtime32_s`, and winpthreads looks up `GetTickCount64`,
`GetSystemTimePreciseAsFileTime`, `SetThreadDescription` (measured: strings in the binaries). That these lookups fall back
correctly on XP is **assumed**, not verified; `SystemFunction036` (RtlGenRandom) does exist in XP's advapi32 (measured).

### C++ library parts, one program each

Static link, `_WIN32_WINNT=0x0501`, audited against XP SP3, run here (measured):

| Part | 16.2 posix (chosen and WinLibs) | 16.2 win32 threads | 8.1 posix |
| --- | --- | --- | --- |
| `std::thread`, `sleep_for` | pass | fail: `GetThreadId` | pass |
| `std::mutex`, `recursive_mutex`, `timed_mutex`, `shared_mutex`, `condition_variable`, `call_once`, `async` | pass | does not compile | pass |
| `thread_local` with destructor | pass | fail | pass, but crashes at exit |
| `steady_clock`, `system_clock`, `high_resolution_clock` | pass | fail | pass |
| `random_device` | pass | fail | pass |
| `mt19937`, 64-bit `std::atomic`, integer `to_chars`, `printf("%Lf")`, `wmain` with `-municode` | pass | pass | pass |
| iostream, fstream, sstream, locale, regex, `<filesystem>` | pass | fail: also the condition-variable functions | pass, filesystem does not compile |
| `std::stoi`/`stod`, `exception_ptr`, floating-point `to_chars`/`from_chars` | pass | fail | pass, no floating-point charconv |

So with the chosen toolchain none of the parts that [CONTRIBUTING.md](../../CONTRIBUTING.md) forbids (`<thread>`, `<mutex>`, `<filesystem>`, regex,
iostreams) produces a Vista import. The rule still makes sense: whether winpthreads and the libstdc++ filesystem code
behave correctly on XP at run time is not verified, and the platform layer keeps that under our control.

## MSVC v143, for comparison

`cl /std:c++17 /EHsc /O2 /MT`, `link /SUBSYSTEM:CONSOLE,5.01`: the linker accepts 5.01 without a warning and writes
subsystem and OS version 5.01 (measured), but the static UCRT and VC runtime import, from kernel32,
`FlsAlloc`, `FlsGetValue`, `FlsSetValue`, `FlsFree`, `InitializeCriticalSectionEx` (UCRT start-up) and
`AcquireSRWLockExclusive`, `ReleaseSRWLockExclusive`, `SleepConditionVariableSRW`, `WakeAllConditionVariable`
(thread-safe local statics). `/Zc:threadSafeInit-` removes the last four; the five UCRT imports stay (measured).
Without the ",5.01" the image says 6.00 and fails the subsystem check as well (measured). The program runs on
Windows 11 and passes the Windows 7 audit (measured), which is why the MSVC presets are fine for development.

### v141_xp, described only (not installed)

The installed Visual Studio 2022 and the VS 2019 Build Tools both offer the component
`Microsoft.VisualStudio.Component.WinXP`, "C++ Windows XP Support for VS 2017 (v141) tools [Deprecated]",
which depends on `Microsoft.Windows.XPSupport.Msi` (the Windows 7.1A SDK as an MSI), the MSBuild toolset
`v141_xp` and, recommended, `Microsoft.VisualStudio.Component.VC.v141.x86.x64` (read:
`C:/ProgramData/Microsoft/VisualStudio/Packages/_Instances/6d7fe247/catalog.json` and `.../bff6d3e8/catalog.json`).
Adding it means running the Visual Studio Installer ("Modify", "Individual components") or
`setup.exe modify --installPath <VS path> --add Microsoft.VisualStudio.Component.WinXP`, which needs administrator
rights and changes the installed Visual Studio, so it was not done. A build would then use the Visual Studio generator
with `-A Win32 -T v141_xp` (assumed; the Ninja presets would need the 7.1A SDK paths and `_USING_V110_SDK71_` set by
hand). It would bring the VS 2017 compiler, which is older than GCC 16 and is a deprecated component.

## Libraries

| Library | Fetched for this test | Archive SHA-256 |
| --- | --- | --- |
| Dear ImGui, docking branch | commit `8e37352da450748cb038ea9f80b5d320be070ac2` (2026-12-11, "1.93.2 WIP"), `D:/GitHub/edifon-ref/vendor-src/` | `2b1ed211f37f3fc1005fe408399535cf17acf932e7d3813e672409a31a25db2d` (GitHub archive zip) |
| miniaudio | tag `0.11.26` | `2c32ba8ffd31c1f1a3d0a7a8398dd6f44640848193e4b7a96a07b5c6ef1cf524` (GitHub archive zip) |

The repository vendors ImGui 1.93.1 (commit `144727fa`, read: `third_party/README.md`); the findings below hold for it
too (measured: same code, and the patch applies to it unchanged).

### Dear ImGui with Win32 and Direct3D 9

The DirectX 9 example, changed only to close itself after two seconds and log a few device caps, built with the
chosen toolchain and ran here: 117 frames in 2 s, closed normally (measured). Imports before the fix:

| Import not in XP | Cause | Fix |
| --- | --- | --- |
| `dwmapi.dll` (`DwmIsCompositionEnabled`, `DwmGetColorizationColor`, `DwmEnableBlurBehindWindow`) | `ImGui_ImplWin32_EnableAlphaCompositing()` in `imgui_impl_win32.cpp` calls them directly; the import is there even though nothing calls the function. `third_party/CMakeLists.txt` links `dwmapi` for MinGW. | Patch: look the three functions up with `LoadLibraryA("dwmapi.dll")` / `GetProcAddress`, and drop `dwmapi` from `target_link_libraries`. Patch file: `D:/GitHub/edifon-ref/scratch/toolchain-xp/imgui/imgui_impl_win32-xp.patch` (67 lines, `patch -p1` in `third_party/imgui`). |
| none, but a lost feature | `ImGui_ImplWin32_EnableDpiAwareness()` calls `SetProcessDPIAware()` only `#if _WIN32_WINNT >= 0x0600`, so with our 0x0501 Vista and 7 get no DPI awareness from it | The same patch looks `SetProcessDPIAware` up at run time. |

After the patch: 0 violations against both baselines, for the example and for `edifon.exe` (measured). Everything
else the backend needs beyond XP is already looked up at run time (read: `imgui_impl_win32.cpp`): XInput,
`RtlVerifyVersionInfo`, `shcore.dll` (`SetProcessDpiAwareness`, `GetDpiForMonitor`), `SetProcessDpiAwarenessContext`,
`SetThreadDpiAwarenessContext`, `GetThreadDpiAwarenessContext`, `AreDpiAwarenessContextsEqual`, `AdjustWindowRectExForDpi`.
The patch is applied in `third_party/imgui` and listed in `third_party/README.md`.

What the DirectX 9 backend uses (read: `backends/imgui_impl_dx9.cpp`): only `d3d9.dll!Direct3DCreate9` is imported (by the
example, measured); fixed-function pipeline with `SetPixelShader(nullptr)`/`SetVertexShader(nullptr)`, FVF
`XYZRHW|DIFFUSE|TEX1`, dynamic write-only vertex and index buffers in `D3DPOOL_DEFAULT` (16-bit indices unless
`ImDrawIdx` is made 32-bit), a dynamic texture in `D3DFMT_A8R8G8B8` (or `A8B8G8R8` if `CheckDeviceFormat` allows),
scissor rects, `D3DRS_SEPARATEALPHABLENDENABLE`, a state block, and `CreateAdditionalSwapChain` for extra viewports.
**No D3DX**: the matrices are computed in the backend; `d3dx9` appears only in a comment (read). Caps a very old card
may lack: dynamic textures (`D3DCAPS2_DYNAMICTEXTURES`), scissor test, separate alpha blend (assumed from the D3D9
caps model; this machine reports all of them, measured). The example creates the device with
`D3DCREATE_HARDWARE_VERTEXPROCESSING`; the program needs a fallback to software vertex processing for cards without
hardware T&L (assumed).

### miniaudio

A program that plays a 440 Hz sine for one second (`miniaudio.c` compiled as C99, the rest C++17) passes both
audits with imports from kernel32 and msvcrt only (measured). It ran here with the default backend (WASAPI), and forced
to DirectSound and to WinMM, each exiting normally (measured; whether the tone was audible was not checked).
miniaudio loads every backend at run time: `ole32`, `mmdevapi`, `avrt`, `dsound`, `winmm`, `user32`, `advapi32` (read:
`ma_dlopen` calls in `miniaudio.h`); its docs list DirectSound as "Windows XP+" and WinMM as "Windows XP+" (read).
WASAPI is Vista+ and is skipped when `mmdevapi` does not load (assumed). Without `-msse2` it contains no SSE code
(measured, capstone).

## The MinGW build of the whole tree

Checked again on 2026-12-14 at commit 09f5e06 (the engine and its host program, voices, checks, the project file, the
audio codecs, six interface windows, `edifon_app` as a library). Everything below is measured on Windows 11, on a
machine where other builds ran at the same time.

**What had to change.** The tree compiled and linked with both MinGW presets as it was; the link order of the new
libraries needed nothing. GCC 16 reported false `-Wstringop-overflow` warnings in two places, which were rewritten
without loosening any warning: `vector::resize(4, 0)` in `clampVoice()` (`src/core/model/voice.cpp`) and the
`bytes()` helper of `tests/core/voices`, which grew a vector by `push_back` from empty (SSE2 build only). The
earlier rounds needed the same for `tests/core/smf`, `tests/core/audio/test_pcm.cpp` (`-Wnonnull` in
`vector::_M_assign_aux`) and `test_adpcm.cpp`. The pattern: GCC 16 at `-O2` sometimes believes that a vector that grows
from empty writes into a region of size 0; sizing the vector first, or building it whole, ends the warning.

**Tests.** `edifon_tests.exe` of `mingw-i686-release`, `mingw-i686-sse2`, `msvc-x86-debug` and `msvc-x86-release`,
each with the engines beside it: 399 test cases, 186238 assertions, all passed, and every MESSAGE line (corpus counts,
measured dB values, correlations, tone counts) is the same in all four once paths, line numbers and times are taken
out. No test behaved differently (x87 precision, wide-character output and path separators included).

**The engine host.** The `edifon-engine.exe` built by MinGW renders equal the reference renderer's: 9 MA-5 and 3 MA-7
tones in the normal run, 57 and 27 with `EDIFON_LONG_TESTS=1`, all equal; damaged files are refused or played as with
MSVC. `edifon-cli render` of GuitarMan.mmf for 600 s (MA-5) and 300 s (MA-7) gives WAV files whose SHA-256 is the same
from the MinGW and the MSVC build.

**One difference not explained.** The long timing test (`EDIFON_LONG_TESTS=1`, "engine timing") counts underruns
while a reader at the pace of a sound card plays for five seconds. With MinGW client and host it reported 28, 29 and 7
underruns in 3 of 10 runs; with MSVC client and host 0 in 8 runs; with the client of one compiler and the host of the
other, 1 or 2 underruns in 1 of 6 runs each way. The machine was busy with other builds, the host used 3 to 10 % of
one core in every run, and the rendered output is identical, so load is the likely cause; a difference in the MinGW
client or host is not ruled out. To be measured again on a quiet machine.

**Speed.** `edifon-cli render GuitarMan.mmf out.wav --engine ma5 --seconds 600`, runs alternating between the builds:
MinGW 21.4, 38.9, 26.6 s; MSVC 26.1, 53.6, 30.8 s. MA-7 for 300 s: MinGW 12.2, 10.2 s; MSVC 13.8, 17.4 s. The DLLs do
the work, and the MinGW build was never slower in a pair; the spread comes from the load on the machine.

**Sizes** (bytes; MinGW not stripped, with symbols, as the build leaves it):

| Program | mingw-i686-release | stripped (`strip`) | msvc-x86-release |
| --- | --- | --- | --- |
| `edifon.exe` | 4405036 | 3436558 | 3784704 |
| `edifon-engine.exe` | 924986 | 454158 | 889856 |
| `edifon-cli.exe` | 2804388 | 2046478 | 2471936 |
| `edifon_tests.exe` | 8602522 | | 6646272 |

**Audit result lines** (both baselines): `edifon-engine.exe` 154 imports from kernel32, msvcrt, shell32, version;
`edifon.exe` 287 imports from comdlg32, d3d9, gdi32, kernel32, msvcrt, ole32, shell32, user32, winmm; `edifon-cli.exe`
178 imports; `edifon_tests.exe` 232 imports; each `RESULT PASS: 0 violation(s)`.

**Win32 calls of the platform layer and the engine host,** read in `src/platform` and `src/engine` for what the audit
cannot see (flags and modes that are newer than XP although the function is not):

| Where | What | On Windows XP SP3 |
| --- | --- | --- |
| `platform/process.cpp` | `CreateProcessW` with inherited handles and `CREATE_NO_WINDOW`; anonymous pipes read with `PeekNamedPipe` | all XP (assumed from the Windows API documentation; no `STARTUPINFOEX` or attribute lists, which would be Vista+) |
| `engine/ipc.cpp` | anonymous pipes with inheritable `SECURITY_ATTRIBUTES`; `CreateFileMappingW` backed by the page file under a `Local\\` name; `OpenFileMappingW`; events | all XP (assumed; the `Local\\` namespace exists since Windows 2000) |
| `engine/core.cpp` | `LoadLibraryExW(..., LOAD_WITH_ALTERED_SEARCH_PATH)`, `GetProcAddress` | XP (assumed); the newer `LOAD_LIBRARY_SEARCH_*` flags are not used |
| `platform/file.cpp` | `FILE_SHARE_DELETE`, `GetFileSizeEx`, `MoveFileExW` with `MOVEFILE_REPLACE_EXISTING` and `MOVEFILE_WRITE_THROUGH` | XP (assumed) |
| `platform/dialogs.cpp`, `path.cpp` | `GetOpenFileNameW`, `SHBrowseForFolderW` with `BIF_NEWDIALOGSTYLE`, `SHGetFolderPathW` | XP (assumed); no `IFileDialog` or known folders |
| `platform/thread.cpp` | `SetThreadDescription` | looked up at run time, missing before Windows 10 1607 (read in the code) |
| `platform/crash.cpp` | `SetErrorMode`, `_set_error_mode(_OUT_TO_STDERR)` (also MinGW: msvcrt's `assert` and `abort` would otherwise show a box in a GUI program) | in XP's msvcrt (measured: the audit finds `_set_error_mode` among XP's exports or the import would fail) |

## Known traps

| Trap | What happens | What to do |
| --- | --- | --- |
| `_WIN32_WINNT` not set | MinGW-w64 headers assume Windows 10 (`0x0A00`, measured) and Vista+ calls compile and import. | Keep `0x0501` (toolchain file and root `CMakeLists.txt` both set it). |
| Vista+ kernel32 functions | Typical ones: `GetTickCount64`, `InitializeSRWLock`/`*SRWLock*`, `*ConditionVariable*`, `InitOnceExecuteOnce`, `Fls*`, `InitializeCriticalSectionEx`, `GetThreadId`, `QueryFullProcessImageNameW`, `CreateSymbolicLinkW`, `GetFinalPathNameByHandleW`, `SetFileInformationByHandle`, `CancelIoEx`, `CreateEventExW`, `GetLocaleInfoEx`, `LCMapStringEx`, `SetDefaultDllDirectories` (on Windows 7 only after update KB2533623, assumed). None of them is in the XP SP3 baseline, and `SetDefaultDllDirectories` is not in the Windows 7 SP1 release kernel32 either (measured, each name checked). | Look up with `GetProcAddress` and keep an XP path, inside `src/platform/`. |
| user32 / gdi32 / shell newer than XP | Absent from the XP baseline (measured): `SetProcessDPIAware`, `ChangeWindowMessageFilter(Ex)`, `RegisterPowerSettingNotification`, `GetDpiFor*`, `SHGetKnownFolderPath`, `TaskDialog`; the Vista `IFileDialog` COM interface is newer too but invisible in imports; XP has no `dwmapi`, `avrt`, `mmdevapi` or `propsys` at all (measured); `shcore`, `d2d1`, `dwrite` are newer still | Same: run-time lookup or COM with a fallback (`GetOpenFileNameW`, `SHGetFolderPathW` exist on XP). COM interfaces are invisible to the audit. |
| WinLibs i686 | Its prebuilt `libstdc++.a` and `libgcc_eh.a` contain SSE2 code; every program linked with it needs SSE2 regardless of our flags (measured). | Use the mingw-builds archive named above. |
| win32 thread model | Vista condition variables in libstdc++ (measured). | Use posix. |
| x87 excess precision (i686 without SSE2) | A `double` returned in a register can compare unequal to the same value stored in memory (measured with `strtod`; stored to memory the bits are identical). `-fexcess-precision=standard` does not help with values returned by library functions such as `strtod` (measured). On 2026-12-14 the whole unit test program gave the same result in the MSVC, x87 MinGW and SSE2 MinGW builds: 122 test cases, 1407895 assertions, identical messages (measured). `Ini::getDouble` is safe because the parsed value goes through an out-parameter in memory before it is returned. | Tests compare floating point with a tolerance or after storing to a `double`. |
| Exceptions through Win32 callbacks | A C++ exception thrown in a `WndProc` and caught around `SendMessageW` calls `std::terminate` (measured: exit code 3) because DWARF-2 unwinding cannot pass user32's frames. The same applies to miniaudio's audio callback and any C callback. | Catch everything inside every callback. |
| `thread_local` with a destructor on old GCC | Crash at exit with GCC 8.1 (measured); fine with 16.2 (measured). | Only an issue if someone downgrades. |
| Implicit TLS in DLLs | XP does not set up `__declspec(thread)`/static TLS for DLLs loaded with `LoadLibrary` (assumed, well-known XP loader limitation). GCC 16 puts `thread_local` variables into the native `.tls` section (measured: `@secrel32` addressing in the assembly), so our EXEs have a TLS directory; in an EXE that is fine. | Do not build our own DLLs with static TLS. The engine host loads Yamaha's DLLs, which is their business. |
| Over-aligned `thread_local` with SSE2 | GCC gives large `thread_local` objects 16-byte alignment and, with `-msse2`, initialises them with `movaps`. The Windows loader allocates each thread's TLS block with 8-byte alignment only, so the store faults. Measured: `edifon_tests.exe` of the SSE2 build crashed in doctest's `__tls_init` (`movaps %xmm0,0x110(%eax)`), and a 10-line program with two `thread_local` structs crashed the same way; the second object sat at an address with remainder 8 modulo 16. `-malign-data=abi` and `-mstackrealign` do not help, GCC 16 has no `-femulated-tls` for this target; `-fno-tree-slp-vectorize` (and `-fno-tree-vectorize`) removes the `movaps` and both programs run. The x87 build emits no SSE and is not affected. | Keep the vectoriser off in SSE2 builds (the toolchain file does). Avoid `thread_local` in our own code. |
| Subsystem version below 6.0 | On Vista and later, Windows reports some window frame metrics differently for programs whose subsystem version is below 6.0 (assumed from DWM documentation; not measured). This cannot be avoided while XP must load the exe. | Compute frame sizes with `AdjustWindowRectEx` at run time, never hard-code them. |
| False `-Wstringop-overflow` / `-Wnonnull` from GCC 16 | A vector that grows from empty (`push_back`, `resize`, assigning a braced list) is sometimes reported as writing into a region of size 0 at `-O2`, in one preset and not the other (measured, five places so far). | Size the vector first or build it whole; never silence the warning. |
| `-ffunction-sections -Wl,--gc-sections` | Does not drop an unused function's imports from the PE import table here (measured). | Fix imports at the source. |

## The audit

`tools/compat/audit.py` (Python 3, only `pefile`).

In the MinGW presets it runs as the ctest test `compat-audit`, next to the unit tests:

    tools\dev\build-mingw.cmd
    ctest --preset mingw-i686-release --output-on-failure      (or: cd build\mingw-i686-release && ctest)
    ctest --preset mingw-i686-release -R compat-audit -V       (only the audit, with its full report)

The test audits every executable target of the build against both baselines (the list comes from CMake, so a new
program such as `edifon-engine.exe` is included without a change; set up in `cmake/compat_audit.cmake`) and fails on
any violation. Without a Python 3, or with a Python that has no `pefile`, it is reported as skipped with the reason,
not as passed (measured all three ways: a venv without pefile, a nonexistent `EDIFON_PYTHON`, the edifon-ref venv).
Python is `EDIFON_PYTHON` if set, else `D:/GitHub/edifon-ref/tools/venv`, else Python 3 on PATH.
`tools\dev\package.cmd` runs it once more and refuses to package when it cannot run.

By hand:

    D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe tools/compat/audit.py --baseline xp-sp3 --baseline win7-sp1 build/mingw-i686-release/bin/edifon.exe
    D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe tools/compat/audit.py --self-test

Options: `--list` prints every import, `--allow-dll NAME` accepts a DLL we ship, `--machine`, `--no-strings`,
`--exports-dir`. Exit status 0 = clean, 1 = violation, 2 = unreadable file, 77 = could not run (no `pefile`; the
message starts with "SKIPPED:").

It checks, per file and baseline: machine type (i386, PE32); subsystem and OS version (at most 5.01 for XP, 6.01 for
Windows 7); every import and delay import, by name or ordinal, against the baseline export list of that DLL; a DLL with
no list is a violation; forwarded exports are followed to their final target (up to 8 hops) and that must exist;
dependencies on runtime or API-set DLLs (`api-ms-win-*`, `ext-ms-*`, `vcruntime*`, `ucrtbase*`, `msvcp*`, `msvcr<n>`,
`concrt*`, `vccorlib*`, `libgcc*`, `libstdc++*`, `libwinpthread*`, `libgomp*`, `libssp*`, `libatomic*`, `libquadmath*`)
are violations; the file's own export forwarders are checked too. As information only it lists names of APIs that
another baseline has and this one lacks when they appear in the file as strings (probable `GetProcAddress` lookups that
need a fallback), and notes a TLS directory.

The self-test builds synthetic PE files in memory (clean, Vista import, API-set and runtime DLLs, unknown DLL, delay
import, subsystem 6.0, AMD64, real XP and Windows 7 forwarders, a fake baseline with broken and looping forwarders and
a missing ordinal) and checks baseline facts (for example XP kernel32 has `CreateFileW` but not `GetTickCount64`,
Windows 7 SP1 release kernel32 lacks `SetDefaultDllDirectories`). All 29 checks pass (measured).

What it cannot prove: that the program runs on XP or 7. It does not see `GetProcAddress`/`LoadLibrary` results, COM
interfaces and their methods, behaviour differences of functions that exist on both systems, missing fallbacks, CPU
instructions (SSE2 is checked only by the capstone scan used for this page, not by the audit), resources and manifests,
or DLLs the program loads at run time (Yamaha's DLLs in the engine host). The string scan only knows names from the two
baselines, so Windows 8+ names such as `GetSystemTimePreciseAsFileTime` are not listed. A run on real XP SP3 and
Windows 7 SP1 (virtual machines from the ISOs in `D:/ISO`) is still owed.

### Baselines

`tools/compat/exports/<baseline>/<dll>.txt`: one export per line, sorted, ordinal-only exports as `#n`. The
repository keeps the DLLs a desktop program may import: 58 for XP SP3 (370 KB), 70 for Windows 7 SP1 (513 KB).
`_forwarders.txt` lists the forwarded exports of those DLLs (343 and 825). A chain that passes through a DLL outside
the set (an API-set stub, `sechost.dll` and the like) was followed when the lists were made and is recorded by its
final target; a chain that ends in a real export outside the set is not recorded, it was checked then. `_sources.txt`
names the file and file version each list was read from.

| Baseline | Source |
| --- | --- |
| `xp-sp3` | `D:/ISO/Windows XP.ver.SP3.Russian.iso`, `I386`: all `*.DL_`/`*.DLL`/`*.DR_`/`*.DRV` (cabinets expanded with 7-Zip), `SP3.CAB` over the loose files over `DRIVER.CAB`, plus the side-by-side assemblies in `I386/ASMS` merged in (comctl32 5.82 and 6.0, gdiplus, msvcrt). Core files are 5.1.2600.5512, the SP3 release (measured). |
| `win7-sp1` | `D:/ISO/Windows 7 SP1 26in1 (x86-x64) by Eagle123 (01.2024)/...iso`. Its `install7.esd` image 10 (Ultimate x86) is serviced to 6.1.7601.26910, so it is not SP1 as released. To get release builds, three sources are used in this order: the System32 of `boot7x86.wim` image 2 (Setup), which still holds 6.1.7601.17514 files (kernel32, user32, gdi32, ntdll, advapi32, ole32, shell32, winmm...); then WinSxS of image 10, taking the oldest copy whose *file* version is at least 7601.17514 (the folder name is not trusted: the `..._6.1.7601.17514_...` kernel32 folder holds 6.1.7601.24545, measured); then image 10's System32. Of the 70 DLLs kept, 64 are at a release build; `apphelp`, `dsound` (6.1.7601.26614), `glu32`, `opengl32`, `oleacc` and `riched20` are serviced copies (measured from `_sources.txt`). |

The DLL files themselves are outside the repository, in `D:/GitHub/edifon-ref/winsys/xp-sp3/` and
`D:/GitHub/edifon-ref/winsys/win7-sp1-x86/` (plus `winsys/win7-boot/`). To regenerate the lists that are there
(`--only-existing` keeps the set of DLLs as it is; drop it and delete the folder's lists to get every DLL):

    PY=D:/GitHub/edifon-ref/tools/venv/Scripts/python.exe
    W=D:/GitHub/edifon-ref/winsys
    $PY tools/compat/extract_exports.py --only-existing --out tools/compat/exports/xp-sp3 \
        --dir $W/xp-sp3/sp3cab --dir $W/xp-sp3/dll --dir $W/xp-sp3/drivercab \
        $(for d in $W/xp-sp3/asms/*; do echo --merge-dir $d; done)
    $PY tools/compat/extract_exports.py --only-existing --out tools/compat/exports/win7-sp1 \
        --prefer-dir $W/win7-boot/sys32-2 --dir $W/win7-sp1-x86/sys32 \
        --winsxs $W/win7-sp1-x86/winsxs-x/10/Windows/winsxs

Run on 2026-12-14, this reproduced every committed list byte for byte and wrote the forwarder and source files
(measured). The Windows 7 run takes about five minutes because it reads the version of every WinSxS DLL.

How those folders were filled (7-Zip only): `7z x <xp iso> I386 -r`, then `7z e` of every `*.DL_`/`*.DR_` into `dll/`,
of `SP3.CAB` and `DRIVER.CAB` into `sp3cab/` and `drivercab/`, and of each `I386/ASMS` assembly into `asms/<n>_<name>/`;
for Windows 7, `7z e <iso> JINN/WinSetup/install7.esd` and `boot7x86.wim`, then
`7z e -r- install7.esd "10\Windows\System32\*.dll" "10\Windows\System32\*.drv"`,
`7z x install7.esd "10\Windows\winsxs\x86_*\*.dll" "10\Windows\winsxs\x86_*\*.drv"` and
`7z e -r- boot7x86.wim "2\Windows\System32\*.dll" "2\Windows\System32\*.drv"`. Image indexes come from the WIM's
`[1].xml`.

## Decisions taken

The owner decided on 2026-12-14:

1. The shipped build stays plain i686 without SSE2. The `mingw-i686-sse2` preset exists so that the tests are run
   both ways.
2. Dear ImGui is patched as described (done, see `third_party/README.md`).
3. The export baselines were cut to about 60 desktop DLLs per system.
4. A run on a real Windows XP SP3 or Windows 7 SP1 has to wait. It has **not** been done; every compatibility
   statement on this page is a static audit plus a run on Windows 11.

## The MinGW-w64 of a Linux distribution

The preset `mingw-i686-release` also works on Linux with the distribution's cross compiler (Debian and Ubuntu:
`g++-mingw-w64-i686-posix`); `.github/workflows/build.yml` builds that way. Its thread library is built for newer
systems and imports `GetTickCount64`, which XP lacks: `src/platform/xp_compat.cpp` takes the place of that import.
With it the audit passes for XP SP3 and Windows 7 SP1 (GCC 13, MinGW-w64 11 of Ubuntu 24.04). The licence texts
of what a toolchain links into the programs are in `packaging/licences`; `tools/dev/package.py` works on Linux too.
