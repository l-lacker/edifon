# Linux and macOS

Windows is the main platform. On Linux and macOS the same sources build a native `edifon` and `edifon-cli`; what the
system does differently lies in `posix/` folders beside the Windows files.

## What is the same and what is not

| Part | Windows | Linux and macOS |
| --- | --- | --- |
| Window and drawing | Win32, Direct3D 9 | SDL 2 (2.0.5 or newer), OpenGL 2; the software renderer where there is no OpenGL |
| Fonts | Segoe UI or Tahoma through GDI | the system's own, found with Fontconfig (loaded at run time) or at known places |
| Sound | WASAPI, DirectSound, WinMM | PulseAudio (also PipeWire's), ALSA, JACK; Core Audio |
| MIDI keyboards | WinMM | ALSA's raw devices `/dev/snd/midiC*D*`; Core MIDI |
| Dialogs for files | the system's | `kdialog` or `zenity` where installed, else the program's own; on macOS the system's |
| Settings, recovery, engines | `%APPDATA%\Edifon` | `$XDG_CONFIG_HOME/edifon` or `~/.config/edifon`; `~/Library/Application Support/Edifon` |
| Opening files by double click | the user's registry | `~/.local/share/applications` and `mime`; on macOS the bundle's `Info.plist` |
| The engine host | a child process | the same `edifon-engine.exe`, run by Wine |

## The engine host and Wine

This is about ringtones. MIDI tunes play in the program itself (soundfont-player.md) and need no Wine.

Yamaha's emulators are 32-bit Windows DLLs, so on every system they are loaded by `edifon-engine.exe`, a 32-bit Windows
program. On Linux and macOS Wine runs it (`src/engine/posix/host_link.cpp`): commands and answers go over its standard
input and output, and the sound through a file of shared memory that both sides map (`--stdio` in
`src/engine/host/main.cpp`). The WAV that `edifon-cli render` writes this way is identical, byte for byte, with the one
of the Windows program (measured with Wine 9.0 on Ubuntu 24.04).

- Wine must be able to run 32-bit programs. On Debian and Ubuntu that is the package `wine32:i386` (after
  `dpkg --add-architecture i386`); Wine 9 and newer built with the new WoW64 mode needs no 32-bit libraries.
- On macOS 10.15 and newer only a Wine with the new WoW64 mode, or CrossOver, runs 32-bit programs. Assumed from their
  documentation, not tried.
- `EDIFON_WINE=/path/to/wine` names another Wine than the first one found on `PATH`, in `/opt`, or in `/Applications`.
- The host gets a small environment of its own. `TMPDIR` in particular is left out: Wine 9.0 of Ubuntu crashes at its
  start with it.
- The first start of Wine sets up its folder (`~/.wine`, or `WINEPREFIX`), which can take a minute.
- When the host ends before it has answered, what Wine wrote to its error stream is in the message.
- `edifon-engine.exe` is looked for beside the program, in `../lib/edifon` and in `../Resources`.

Without Wine or without the engines Edifon opens, edits, checks, converts and saves; it does not play.

## Building

    sudo apt install cmake ninja-build g++ libsdl2-dev libgl-dev libfreetype-dev libfontconfig-dev
    cmake --preset linux-release
    cmake --build --preset linux-release
    ctest --preset linux-release

    brew install cmake ninja sdl2
    cmake --preset macos-release -DCMAKE_OSX_ARCHITECTURES=$(uname -m)
    cmake --build --preset macos-release

Options, given with `-D` when configuring:

| Option | Meaning |
| --- | --- |
| `EDIFON_ENGINE_HOST=<file>` | an `edifon-engine.exe` to put beside the programs; build one with the preset `mingw-i686-release`, or take it from the Windows package of the same version |
| `EDIFON_SDL2_SOURCE=<folder>` | build SDL 2 from this source tree and link it in |
| `EDIFON_BUILD_APP=OFF` | only `edifon-cli` and the tests; needs no SDL |
| `EDIFON_USE_FREETYPE=OFF` | draw the letters with stb_truetype (the default on macOS) |
| `EDIFON_SANITIZE=address,undefined` | the compiler's sanitizers (preset `linux-sanitize`) |

`tools/dev/package-unix.sh` builds, tests and packs `dist/edifon-<version>-linux-<machine>.tar.gz`, or a zip with
`Edifon.app` on macOS. Linked with `--sdl` and packed on an old distribution, the program runs on every newer one: it
asks the system only for the C library, OpenGL and FreeType, and looks for the rest at run time.

## Rules

- `X.cpp` is the Windows file and `posix/X.cpp` stands for it elsewhere; `edifon_system_sources()` in
  `src/CMakeLists.txt` picks. A file for Windows alone is named in `EDIFON_WINDOWS_ONLY`.
- Paths: `platform::join` and its neighbours know the system's separator. No `\\` in a string that becomes a path. A
  backslash is an ordinary character of a name here, and names that differ in case are different files on Linux.
- The window's thread waits for no other program: `platform::Process` and the host link have time limits.
- The tests that touch the system have a `posix/` folder of their own, by the same rule.

## State

| System | Checked |
| --- | --- |
| Linux, x86-64 | the whole test suite, also under the address and undefined-behaviour sanitizers; the window, the mouse, keys with an English and a Russian layout, sound through PulseAudio, the program's own file dialog, a second copy (Ubuntu 24.04, X11, openbox) |
| Linux with Wayland, `kdialog`, `zenity`, a real MIDI keyboard | not tried |
| macOS, Intel and Apple processors in one program | built by the workflow in `.github/workflows/build.yml`, which also runs the tests that need neither Wine nor Yamaha's engines; nobody has worked with it on a Mac yet |
