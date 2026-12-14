# Building

Edifon is a 32-bit x86 program. Two toolchains build it:

| Preset | Compiler | Output runs on | Use |
| --- | --- | --- | --- |
| `msvc-x86-debug`, `msvc-x86-release` | Visual Studio 2022 (v143), static runtime | Windows 7 and newer | daily development |
| `mingw-i686-release` | MinGW-w64 i686 (see [toolchain.md](toolchain.md)) | Windows XP SP3 and newer | the build that ships |

## From any shell

    tools\dev\build.cmd                      configure and build msvc-x86-debug
    tools\dev\build.cmd msvc-x86-release     another preset
    tools\dev\build.cmd msvc-x86-debug edifon_tests    one target

The script finds Visual Studio, sets up the x86 environment and calls CMake with Ninja. Output is in
`build/<preset>/bin`.

## Tests

    cd build\msvc-x86-debug
    ctest --output-on-failure

## Looking at the interface without a person

    build\msvc-x86-debug\bin\edifon.exe --shot out.png --hidden --size 1280x800 --scale 1 --gallery

draws a few frames into a hidden window and saves the picture. `--scale 1.5` and `--scale 2` show the larger
interface scales; `--mouse x,y` puts the mouse somewhere to see hover states and hints.

## Sources

Each folder under `src` is a module with its own `CMakeLists.txt`; source files are found by pattern, so a new
file needs no change to the build. Every `.cpp` under `tests` is part of the one test program.
