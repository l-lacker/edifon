# Contributing to Edifon

Issues and pull requests are welcome. A wrong sound, a file that Edifon opens badly, a window that is unclear: each
of these is worth a report, best with the file attached. These are the rules the code and the texts follow.

## Code

- C++17, kept conservative so that the toolchain whose output runs on Windows XP builds it. Do not use
  `<filesystem>`, `<thread>`, `<mutex>`, `<condition_variable>`, `<future>`, `<format>`, `<charconv>` for floating
  point, `std::regex`, iostreams in shipped code (they are fine in tests and tools), RTTI-heavy designs, or exceptions
  as control flow. Threads, locks, files, paths and time go through `src/platform/`.
- Every Win32 API newer than Windows XP SP3 is looked up at run time (`GetProcAddress`) and has a fallback. The import
  tables are audited against the DLLs of XP and Windows 7 (`tools/compat`, see
  [docs/dev/toolchain.md](docs/dev/toolchain.md)).
- Modules stay apart: `src/core` knows nothing of Win32 or ImGui, and UI code does not parse files. The layout is in
  [docs/architecture.md](docs/architecture.md).
- Every file the program opens may be damaged or hostile. Readers never crash, never read out of bounds and never
  allocate by an unchecked size field; they return an error or what could be read.
- A writer's output must load in Yamaha's emulator. Test it there, not only by reading it back.
- Strings are UTF-8 inside the program and UTF-16 only at the Win32 boundary. SMAF text has its own code pages
  (Shift-JIS and others), converted at the format boundary.
- Third-party code is vendored under `third_party/` with its licence. Nothing is fetched at build time.

## Facts about the format

A fact about SMAF or about Yamaha's DLLs goes into `docs/spec/` together with how it was established: **measured**
(on the emulator or on a set of files, say which), **read** (in a named document or code), or **assumed**. An
assumption is never written as a fact. Where a document and the emulator disagree, the emulator wins, and the
document says so.

## Texts

Interface strings, hints, messages, docs and commit messages are written the same way: plain sentences by a person.
No em dashes (use a hyphen, a comma or a new sentence), no emoji, no exclamation marks, no marketing tone, no filler.
A real list is a list and a table is a table; everything else is prose.

Every interface text is `TR("English")` in the code with its Russian line in `src/ui/lang/ru.txt`. Russian terms
follow [docs/dev/glossary-ru.md](docs/dev/glossary-ru.md). `python tools/dev/i18n_check.py` must report nothing
missing.

## Tests and commits

- The tests must pass before a commit (`ctest` in the build folder, or `edifon_tests.exe`). New core code comes with
  tests. Tests that need Yamaha's engines or a corpus of ringtones skip themselves when those are missing; the
  environment variables that point at them are named in [docs/dev/building.md](docs/dev/building.md) and in the test
  helpers under `tests/`.
- Unattended runs of `edifon.exe` must pass `--hidden`; pictures of the interface come from `--hidden --script`
  (see `tests/ui-scripts/README.md`).
- One logical change per commit, in English: an imperative subject of at most 72 characters and a body that says why.
