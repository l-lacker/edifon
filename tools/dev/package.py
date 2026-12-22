#!/usr/bin/env python3
"""Assemble the user package of the XP-capable build: dist/Edifon-<version>/ and dist/Edifon-<version>.zip.

Called by tools/dev/package.cmd after the build and the tests, and on Linux by the workflow in .github. Standard library only, except that the
compatibility audit it runs needs pefile. Steps:

  1. read the version, the toolchain root and the list of programs from the build folder
     (CMakeCache.txt and programs.txt, which cmake/compat_audit.cmake writes)
  2. copy the programs (not the test program) and strip their symbols, then audit those copies against Windows XP
     SP3 and Windows 7 SP1 (tools/compat/audit.py); refuse on any violation and also when the audit cannot run
  3. add the licence texts and a README.txt that says which of Yamaha's
     engine files the user has to add and where (their names come from tools/engines.manifest)
  4. zip the folder with what Windows itself has: tar.exe (Windows 10 1803 and later), else PowerShell's
     Compress-Archive; only when neither is there, Python's zipfile

Nothing is written outside dist/. Yamaha's engine DLLs are not part of the package: they are Yamaha's work.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))

# (source relative to the repository, name in the package's licences folder)
THIRD_PARTY_LICENCES = [
    ('LICENSE', 'Edifon.txt'),
    ('third_party/imgui/LICENSE.txt', 'Dear ImGui.txt'),
    ('third_party/miniaudio/LICENSE', 'miniaudio.txt'),
    ('third_party/stb/LICENSE', 'stb.txt'),
    ('third_party/fluidsynth/LICENSE', 'FluidSynth (LGPL 2.1).txt'),
    ('third_party/fluidsynth/AUTHORS', 'FluidSynth, authors.txt'),
    ('third_party/gcem/LICENSE', 'gcem.txt'),
    ('soundfonts/LICENSE-GeneralUser-GS.txt', 'GeneralUser GS.txt'),
    # code of the toolchain is linked statically into every program
    ('packaging/licences/winpthreads (MinGW-w64).txt', 'winpthreads (MinGW-w64).txt'),
    ('packaging/licences/MinGW-w64 runtime.txt', 'MinGW-w64 runtime.txt'),
    ('packaging/licences/GCC Runtime Library Exception.txt', 'GCC Runtime Library Exception.txt'),
]

README = """Edifon {version}

Edifon is a workshop for MIDI tunes and for phone ringtones. It opens, plays, writes and saves MIDI files with the
instruments of General MIDI, and opens the ringtones of many phones (.mmf .mld .pmd .imy .rtttl .xmf). For Yamaha's MA
sound chips (MA-1 to MA-7) it also makes ringtones: it turns MIDI files and sound recordings into them, checks a tune
against what its chip can do, and writes the file a phone plays.

Starting
  Run edifon.exe. Nothing needs to be installed: the folder can be anywhere, also on a USB stick or on a disk
  that cannot be written to. Settings are kept in %APPDATA%\\Edifon, or in edifon.ini beside edifon.exe when
  that file exists there.
  Press F1 in any window for the help, which is built into the program, in English and Russian.
  edifon-cli.exe offers the same functions from the command line: edifon-cli help
  edifon-engine.exe is started by the other two; it is not for starting by hand.

Requirements
  Windows XP with Service Pack 3 or any later Windows, 32-bit or 64-bit.
  A graphics card with Direct3D 9; for sound, any sound card that Windows knows.

Sound of MIDI tunes
  MIDI tunes play with the sound bank in the folder soundfonts, GeneralUser GS by S. Christian Collins. Settings,
  Sound chooses any other SoundFont (.sf2, .sf3) or DLS file. Reverb is off until you switch it on there.

Sound of ringtones: Yamaha's engine files are not included
  A ringtone sounds as on the phone through Yamaha's own emulators of the MA chips, the engines. They are Yamaha's work and are
  not part of this package. They came with Yamaha's SMAF tools, for example the SMAF Authoring Tool ATS-MA5-SMAF
  (1.3.3 or 1.4.0), ATS-MA3-L, the SMAF Phrase Authoring Tool ATS-SMAFPhraseL2, MCP-MA7 1.6.2, SCAS-MA7-SMAF 7.5x
  and the Wave Sound Decorator 1.12.
  When one of these tools is installed on the computer, Edifon finds the files by itself: the dialog Tools, Set up
  Yamaha's sound engines shows what it found and copies the files where Edifon reads them. To add the files by hand, copy these four files into a folder named
  engines beside edifon.exe:
{engines}
  The two files of ma5 ({ma5}) play MA-1, MA-2,
  MA-3 and MA-5 files; the two of ma7 ({ma7}) play MA-7 files.
  Edifon checks each file by its contents. Other builds from Yamaha's other tools work too; Edifon says which.
  From the command line: edifon-cli engines --find, and edifon-cli engines --install <folder>.
  Without them a ringtone plays with the instruments of General MIDI, not as the phone would play it.

Voice lists
  MA-2 ringtones are written with Yamaha's lists of voices (for example fm_temp.vma), and the voice chooser offers
  Yamaha's voice libraries. They come with the same tools and are not included either. The same dialog finds and
  copies them, into a folder named voices beside edifon.exe.

Licences
  Edifon is free software under the MIT licence (licences\\Edifon.txt). The licences folder also holds the licence
  texts of the libraries that are part of these programs. FluidSynth, the synthesizer of the MIDI tunes, is under the
  LGPL 2.1: its source, with the changes made to it, is in the folder third_party of Edifon's source, together with all
  that is needed to build the programs with another version of it.
  Source code: https://github.com/l-lacker/edifon
"""

# Where the reference engine files come from (docs/dev/engines.md).
ENGINE_SOURCES = {
    'ma5': 'versions 1.5.5.0 and 2.0.1.4, in ATS-MA5-SMAF 1.3.3 or 1.4.0',
    'ma7': 'versions 1.12.0.0 and 1.6.0.2, in MCP-MA7 1.6.2',
}


def fail(msg):
    print('package: ' + msg)
    sys.exit(1)


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as fh:
        for block in iter(lambda: fh.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def read_cache(build):
    values = {}
    path = os.path.join(build, 'CMakeCache.txt')
    if not os.path.exists(path):
        fail('%s does not exist: build the mingw-i686-release preset first (tools\\dev\\build-mingw.cmd)' % path)
    with open(path, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            if '=' in line and ':' in line.split('=', 1)[0] and not line.startswith(('//', '#')):
                key, value = line.rstrip('\n').split('=', 1)
                values[key.split(':', 1)[0]] = value
    return values


def read_programs(build):
    path = os.path.join(build, 'programs.txt')
    if not os.path.exists(path):
        fail('%s does not exist: configure the build again (it is written by cmake/compat_audit.cmake)' % path)
    programs = []
    with open(path, encoding='utf-8') as fh:
        for line in fh:
            if '\t' in line:
                name, file = line.rstrip('\n').split('\t', 1)
                programs.append((name, file))
    return programs


def read_manifest(path):
    """tools/engines.manifest: "<engine folder> <source folder> <file name> <SHA-256>" per line.
    Returns {engine folder: [(source folder, file, sha256)]}."""
    engines = {}
    with open(path, encoding='utf-8') as fh:
        for n, line in enumerate(fh, 1):
            line = line.split('#', 1)[0].strip()
            if not line:
                continue
            parts = line.split()
            if len(parts) != 4 or len(parts[3]) != 64:
                fail('%s line %d: expected "<engine folder> <source folder> <file name> <SHA-256>"' % (path, n))
            engines.setdefault(parts[0], []).append((parts[1], parts[2], parts[3].lower()))
    return engines


def make_zip(dist, name, zpath):
    """Zips dist/name into zpath with a tool Windows has. Returns what made it."""
    system = os.path.join(os.environ.get('SystemRoot', 'C:\\Windows'), 'System32')
    tar = os.path.join(system, 'tar.exe')
    if os.path.exists(tar):
        if subprocess.call([tar, '-a', '-c', '-f', zpath, '-C', dist, name]) == 0 and os.path.exists(zpath):
            return 'tar.exe'
    powershell = os.path.join(system, 'WindowsPowerShell', 'v1.0', 'powershell.exe')
    if os.path.exists(powershell):
        command = "Compress-Archive -LiteralPath '%s' -DestinationPath '%s'" % (os.path.join(dist, name).replace("'", "''"), zpath.replace("'", "''"))
        if subprocess.call([powershell, '-NoProfile', '-NonInteractive', '-Command', command]) == 0 and os.path.exists(zpath):
            return 'PowerShell Compress-Archive'
    with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED) as z:
        for dirpath, _, files in os.walk(os.path.join(dist, name)):
            for f in sorted(files):
                path = os.path.join(dirpath, f)
                z.write(path, os.path.relpath(path, dist))
    return "Python's zipfile (neither the tar.exe of Windows nor PowerShell is here)"


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build-dir', default=os.path.join(ROOT, 'build', 'mingw-i686-release'))
    ap.add_argument('--dist', default=os.path.join(ROOT, 'dist'))
    ap.add_argument('--manifest', default=os.path.join(ROOT, 'tools', 'engines.manifest'))
    a = ap.parse_args(argv)

    cache = read_cache(a.build_dir)
    version = cache.get('CMAKE_PROJECT_VERSION') or fail('no CMAKE_PROJECT_VERSION in the build cache')
    programs = [(n, f) for n, f in read_programs(a.build_dir) if not n.endswith('_tests')]
    if not programs:
        fail('the build lists no programs')
    for _, f in programs:
        if not os.path.exists(f):
            fail('%s is listed by the build but does not exist: build first' % f)

    name = 'Edifon-' + version
    out = os.path.join(a.dist, name)
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(out)

    # The programs without their symbols (a quarter of their size; the minidumps of a crash do not use them).
    strip = os.path.join(cache.get('EDIFON_MINGW_ROOT', ''), 'bin', 'strip.exe')
    if not os.path.exists(strip):
        strip = cache.get('CMAKE_STRIP', '')
    shipped = []
    for _, f in programs:
        dest = os.path.join(out, os.path.basename(f))
        shutil.copy2(f, dest)
        if os.path.exists(strip) and subprocess.call([strip, '--strip-all', dest]) != 0:
            fail('strip failed on %s' % dest)
        shipped.append(dest)
    if not os.path.exists(strip):
        print('strip: %s not found, the programs keep their symbols' % strip)

    # The audit must have run and passed on the very files that ship: a package is what users get on XP.
    audit = [sys.executable, '-I', os.path.join(ROOT, 'tools', 'compat', 'audit.py'),
             '--baseline', 'xp-sp3', '--baseline', 'win7-sp1'] + shipped
    r = subprocess.run(audit, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    for line in r.stdout.splitlines():
        if line.startswith('==') or 'RESULT' in line or 'FAIL' in line or 'SKIPPED' in line:
            print(line)
    if r.returncode != 0:
        shutil.rmtree(out)
        fail('the compatibility audit %s; nothing was packaged' %
             ('could not run' if r.returncode == 77 else 'found problems' if r.returncode == 1 else 'failed'))

    engines = read_manifest(a.manifest)
    engine_lines = []
    for engine, files in sorted(engines.items()):
        for _, f, _ in files:
            engine_lines.append('    engines\\%s\\%s' % (engine, f))
    if not engine_lines:
        fail('%s names no engine files' % a.manifest)

    bank = os.path.join(out, 'soundfonts')
    os.makedirs(bank)
    for f in ('GeneralUser-GS.sf3', 'LICENSE-GeneralUser-GS.txt'):
        shutil.copyfile(os.path.join(ROOT, 'soundfonts', f), os.path.join(bank, f))

    lic = os.path.join(out, 'licences')
    os.makedirs(lic)
    for src, dst in THIRD_PARTY_LICENCES:
        shutil.copyfile(os.path.join(ROOT, src), os.path.join(lic, dst))

    with open(os.path.join(out, 'README.txt'), 'w', newline='\r\n', encoding='utf-8') as fh:
        fh.write(README.format(version=version, engines='\n'.join(engine_lines), ma5=ENGINE_SOURCES['ma5'], ma7=ENGINE_SOURCES['ma7']))

    for src, dst in (('CHANGELOG.md', 'CHANGES.txt'), ('CHANGELOG.ru.md', 'CHANGES.ru.txt')):  # as Notepad of XP reads them
        with open(os.path.join(ROOT, src), encoding='utf-8') as fh:
            text = fh.read()
        with open(os.path.join(out, dst), 'w', newline='\r\n', encoding='utf-8-sig') as fh:
            fh.write(text)

    zpath = os.path.join(a.dist, name + '.zip')
    if os.path.exists(zpath):
        os.remove(zpath)
    how = make_zip(a.dist, name, zpath)
    with zipfile.ZipFile(zpath) as z:  # read back: every file there and undamaged
        if z.testzip() is not None or len(z.namelist()) < len(os.listdir(out)):
            fail('the zip made with %s is damaged or incomplete' % how)
    print('zip: made with %s' % how)
    print('package: %s and %s (%d bytes)' % (out, zpath, os.path.getsize(zpath)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
