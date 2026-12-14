# Third-party code

Everything here is vendored as released; local changes, if any, are listed per library.

| Library | Version | Commit | Licence | Used for |
| --- | --- | --- | --- | --- |
| Dear ImGui (docking branch) | 1.93.1 | 144727fad6ded3055d388dadc4072c9c25ee1891 | MIT (imgui/LICENSE.txt) | the user interface |
| miniaudio | 0.11.26 | 877ea4a7c2601c7b0f2a44e83dfac42e6470fea6 | MIT-0 or public domain (miniaudio/LICENSE) | audio output |
| doctest | 2.5.x | d44d4f6e66232d716af82f00a063759e9d0e50d6 | MIT (doctest/LICENSE.txt) | unit tests |
| stb_image, stb_image_write | head of 2026-12-11 | 21866938dc8288aec83f31bb02e655a0d3847cd7 | MIT or public domain (stb/LICENSE) | PNG and other images |

Local changes:

| Library | File | Change | Why |
| --- | --- | --- | --- |
| Dear ImGui | `imgui/backends/imgui_impl_win32.cpp` | `ImGui_ImplWin32_EnableAlphaCompositing()` finds `DwmIsCompositionEnabled`, `DwmGetColorizationColor` and `DwmEnableBlurBehindWindow` with `LoadLibraryA("dwmapi.dll")` / `GetProcAddress` instead of importing them; `ImGui_ImplWin32_EnableDpiAwareness()` finds `SetProcessDPIAware` the same way instead of calling it only when `_WIN32_WINNT >= 0x0600`. Both places are marked "Edifon patch". | An import of `dwmapi.dll` stops the program from loading on Windows XP, where that DLL does not exist; and with our `_WIN32_WINNT=0x0501` the original code never made Vista and 7 DPI aware. See docs/dev/toolchain.md. |

When ImGui is updated, apply the same change again (the diff is small: `git diff` of that file against the release)
and check with `tools/compat/audit.py` that `edifon.exe` imports nothing from `dwmapi.dll`.
