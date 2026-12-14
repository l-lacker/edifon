#!/usr/bin/env python3
"""Assemble the user package of the XP-capable build: dist/Edifon-<version>/ and dist/Edifon-<version>.zip.

Called by tools/dev/package.cmd after the build and the tests. Standard library only, except that the
compatibility audit it runs needs pefile. Steps:

  1. read the version, the toolchain root and the list of programs from the build folder
     (CMakeCache.txt and programs.txt, which cmake/compat_audit.cmake writes)
  2. audit the programs against Windows XP SP3 and Windows 7 SP1 (tools/compat/audit.py); refuse on any violation
     and also when the audit cannot run
  3. copy the programs (not the test program), the engines of tools/engines.manifest that EDIFON_ENGINES_DIR
     holds with the right SHA-256 (into engines/ma5 and engines/ma7, where the programs look), the licence texts,
     and a README.txt
  4. zip the folder

Nothing is written outside dist/. The engine DLLs are Yamaha's; they go into the package, never into the repository.
"""
import argparse
import hashlib
import os
import shutil
import subprocess
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
DEFAULT_ENGINES = 'D:/GitHub/edifon-ref/engines'

# (source relative to the repository or to the toolchain root, name in the package's licences folder)
THIRD_PARTY_LICENCES = [
    ('third_party/imgui/LICENSE.txt', 'Dear ImGui.txt'),
    ('third_party/miniaudio/LICENSE', 'miniaudio.txt'),
    ('third_party/stb/LICENSE', 'stb.txt'),
]
TOOLCHAIN_LICENCES = [  # code of these is linked statically into every program
    ('licenses/winpthreads/COPYING', 'winpthreads (MinGW-w64).txt'),
    ('licenses/mingw-w64/COPYING.MinGW-w64-runtime.txt', 'MinGW-w64 runtime.txt'),
    ('licenses/gcc/COPYING.RUNTIME', 'GCC Runtime Library Exception.txt'),
]

README = """Edifon {version}

Edifon is a workstation for Yamaha SMAF ringtones (.mmf files).

Starting
  Run edifon.exe. Nothing needs to be installed; the folder can live anywhere, also on a USB stick.
  edifon-cli.exe offers the same functions from the command line: edifon-cli help

Requirements
  Windows XP with Service Pack 3 or any later Windows, 32-bit or 64-bit.
  A graphics card with Direct3D 9; for sound, any sound card that Windows knows.

Sound
  The sound comes from Yamaha's own emulator programs in the engines folder:
{engines}
  Without them Edifon still opens and shows files, but cannot play them.

Licences
  The licences folder holds the licence texts of the libraries that are part of these programs.
"""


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


def find_engine_file(engines_dir, engine, source, name, digest):
    """The file in the source layout (<dir>/<source folder>/<file>, as in edifon-ref) or in the layout the programs
    use (<dir>/<engine folder>/<file>), only if its SHA-256 is the manifest's."""
    for folder in (source, engine):
        p = os.path.join(engines_dir, folder, name)
        if os.path.isfile(p) and sha256(p) == digest:
            return p
    return None


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--build-dir', default=os.path.join(ROOT, 'build', 'mingw-i686-release'))
    ap.add_argument('--dist', default=os.path.join(ROOT, 'dist'))
    ap.add_argument('--engines-dir', default=os.environ.get('EDIFON_ENGINES_DIR') or DEFAULT_ENGINES)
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

    # The audit must have run and passed: a package is what users get on XP.
    audit = [sys.executable, '-I', os.path.join(ROOT, 'tools', 'compat', 'audit.py'),
             '--baseline', 'xp-sp3', '--baseline', 'win7-sp1'] + [f for _, f in programs]
    r = subprocess.run(audit, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, universal_newlines=True)
    for line in r.stdout.splitlines():
        if line.startswith('==') or 'RESULT' in line or 'FAIL' in line or 'SKIPPED' in line:
            print(line)
    if r.returncode != 0:
        fail('the compatibility audit %s; nothing was packaged' %
             ('could not run' if r.returncode == 77 else 'found problems' if r.returncode == 1 else 'failed'))

    name = 'Edifon-' + version
    out = os.path.join(a.dist, name)
    if os.path.exists(out):
        shutil.rmtree(out)
    os.makedirs(out)

    for _, f in programs:
        shutil.copy2(f, out)

    engines = read_manifest(a.manifest)
    engine_lines = []
    if os.path.isdir(a.engines_dir):
        for engine, files in sorted(engines.items()):
            paths = [find_engine_file(a.engines_dir, engine, src, f, h) for src, f, h in files]
            if all(paths):
                dest = os.path.join(out, 'engines', engine)
                os.makedirs(dest)
                for (_, f, _), path in zip(files, paths):
                    shutil.copy2(path, os.path.join(dest, f))
                engine_lines.append('    engines\\%s: %s' % (engine, ', '.join(f for _, f, _ in files)))
                print('engines: %s copied (%s)' % (engine, ', '.join(sorted(set(s for s, _, _ in files)))))
            else:
                missing = [f for (_, f, _), path in zip(files, paths) if not path]
                print('engines: %s not packaged, %s not found with the SHA-256 of the manifest under %s'
                      % (engine, ', '.join(missing), a.engines_dir))
    else:
        print('engines: %s does not exist, the package has no engines folder' % a.engines_dir)
    if not engine_lines:
        engine_lines.append('    (this package carries none)')

    lic = os.path.join(out, 'licences')
    os.makedirs(lic)
    for src, dst in THIRD_PARTY_LICENCES:
        shutil.copyfile(os.path.join(ROOT, src), os.path.join(lic, dst))
    toolchain = cache.get('EDIFON_MINGW_ROOT', '')
    for src, dst in TOOLCHAIN_LICENCES:
        p = os.path.join(toolchain, src)
        if not os.path.exists(p):
            fail('licence text %s not found in the toolchain (EDIFON_MINGW_ROOT=%s)' % (src, toolchain))
        shutil.copyfile(p, os.path.join(lic, dst))

    with open(os.path.join(out, 'README.txt'), 'w', newline='\r\n', encoding='utf-8') as fh:
        fh.write(README.format(version=version, engines='\n'.join(engine_lines)))

    zpath = os.path.join(a.dist, name + '.zip')
    if os.path.exists(zpath):
        os.remove(zpath)
    with zipfile.ZipFile(zpath, 'w', zipfile.ZIP_DEFLATED) as z:
        for dirpath, _, files in os.walk(out):
            for f in sorted(files):
                p = os.path.join(dirpath, f)
                z.write(p, os.path.relpath(p, a.dist))
    print('package: %s and %s (%d bytes)' % (out, zpath, os.path.getsize(zpath)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
