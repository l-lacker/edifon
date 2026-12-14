#!/usr/bin/env python3
"""Static compatibility audit of Windows PE files against the DLL exports of an old Windows release.

For every file given it checks:

  machine        IMAGE_FILE_MACHINE_I386 (0x14c) unless --machine says otherwise; PE32+ is a violation
  versions       OptionalHeader subsystem version and operating system version are not above what the baseline
                 accepts (xp-sp3: 5.01, win7-sp1: 6.01). The XP loader refuses an image whose subsystem version
                 is 6.0, which is what current MSVC writes by default.
  dependencies   no import or delay import of a DLL that Windows does not ship: api-ms-win-*, ext-ms-*,
                 vcruntime*, ucrtbase*, msvcp*, msvcr<n>*, concrt*, vccorlib*, libgcc*, libstdc++*,
                 libwinpthread*, libgomp*, libssp*, libatomic*, libquadmath*, mingwm10
  imports        every import and delay import, by name or by ordinal, exists in the baseline's export list of
                 that DLL; a DLL without a baseline list is a violation (unless --allow-dll names it)
  forwarders     an imported export that the baseline DLL forwards elsewhere is followed (up to 8 hops) and the
                 final target must exist too; the file's own export forwarders are checked the same way
  strings        (information only) names of APIs that another baseline has and this one lacks, found in the
                 file as strings: these are most likely run-time lookups (GetProcAddress) that need a fallback

Baselines are the text files in exports/<baseline>/ next to this script (see extract_exports.py). The audit
cannot see GetProcAddress/LoadLibrary at run time, COM interfaces, behaviour differences, CPU instructions
(SSE2 and later are not checked) or anything that happens after the loader has bound the imports.

Exit status: 0 = no violation, 1 = at least one violation, 2 = usage error or unreadable file, 77 = could not run
(pefile missing; the message starts with "SKIPPED:").

Examples (from the repository root):
  python tools/compat/audit.py --baseline xp-sp3 --baseline win7-sp1 build/edifon.exe
  python tools/compat/audit.py --self-test
"""
import argparse
import os
import re
import struct
import sys
import tempfile

try:
    import pefile
except ImportError:                       # reported as "skipped" by ctest, never as passed
    print('SKIPPED: the Python module pefile is not installed for %s (pip install pefile); '
          'the compatibility audit did not run' % sys.executable)
    sys.exit(77)

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_EXPORTS = os.path.join(HERE, 'exports')

# Highest (major, minor) subsystem / OS version each baseline loads.
BASELINE_VERSION = {'xp-sp3': (5, 1), 'win7-sp1': (6, 1)}

FORBIDDEN = re.compile(
    r'^(api-ms-win-|ext-ms-|vcruntime|ucrtbase|msvcp|msvcr\d|concrt|vccorlib|libgcc|libstdc\+\+|'
    r'libwinpthread|libgomp|libssp|libatomic|libquadmath|mingwm10)', re.I)

MACHINES = {0x14c: 'i386', 0x8664: 'amd64', 0x1c4: 'armnt', 0xaa64: 'arm64'}
SUBSYSTEMS = {1: 'native', 2: 'windows (GUI)', 3: 'console'}

# DLLs whose export names are compared for the string scan (probable GetProcAddress lookups).
CORE_DLLS = ('kernel32.dll', 'kernelbase.dll', 'ntdll.dll', 'user32.dll', 'gdi32.dll', 'advapi32.dll', 'shell32.dll',
             'shlwapi.dll', 'ole32.dll', 'oleaut32.dll', 'comctl32.dll', 'comdlg32.dll', 'winmm.dll', 'd3d9.dll',
             'dsound.dll', 'uxtheme.dll', 'dwmapi.dll', 'imm32.dll', 'version.dll', 'ws2_32.dll', 'msvcrt.dll',
             'setupapi.dll', 'powrprof.dll', 'avrt.dll', 'mmdevapi.dll', 'propsys.dll', 'shcore.dll')


class Baseline:
    def __init__(self, name, root):
        self.name = name
        self.dir = os.path.join(root, name)
        if not os.path.isdir(self.dir):
            raise SystemExit('audit: no baseline directory %s' % self.dir)
        self._cache = {}
        self.forwarders = {}
        fp = os.path.join(self.dir, '_forwarders.txt')
        if os.path.exists(fp):
            with open(fp, encoding='ascii') as fh:
                for line in fh:
                    line = line.rstrip('\n')
                    if ' -> ' in line:
                        k, v = line.split(' -> ', 1)
                        self.forwarders[k.lower()] = v
        self.version = BASELINE_VERSION.get(name)

    def exports(self, dll):
        """Set of export keys of a DLL (names and '#n'), or None if the baseline has no list for it."""
        dll = dll.lower()
        if dll not in self._cache:
            p = os.path.join(self.dir, dll + '.txt')
            if os.path.exists(p):
                with open(p, encoding='ascii') as fh:
                    self._cache[dll] = set(l.rstrip('\n') for l in fh if l.strip())
            else:
                self._cache[dll] = None
        return self._cache[dll]

    def core_names(self):
        names = set()
        for d in CORE_DLLS:
            names |= self.exports(d) or set()
        return names

    def resolve(self, dll, key, depth=0):
        """Follow forwarders. Returns None if resolved, else a reason string."""
        if depth > 8:
            return 'forwarder chain longer than 8 at %s!%s' % (dll, key)
        if FORBIDDEN.match(dll) and not dll.lower().startswith('api-ms-win-'):
            return 'forwarded to non-system DLL %s' % dll
        ex = self.exports(dll)
        if ex is None:
            return '%s has no export list in baseline %s' % (dll, self.name)
        if key not in ex:
            return '%s!%s is not exported in %s' % (dll, key, self.name)
        target = self.forwarders.get(('%s!%s' % (dll, key)).lower())
        if target is None:
            return None
        tdll, _, tname = target.rpartition('.')
        if not tdll:
            return 'malformed forwarder %s!%s -> %s' % (dll, key, target)
        if not tdll.lower().endswith(('.dll', '.drv')):
            tdll += '.dll'
        why = self.resolve(tdll.lower(), tname, depth + 1)   # tname may be '#<ordinal>'
        if why:
            return 'forwarder %s!%s -> %s: %s' % (dll, key, target, why)
        return None


def norm_dll(name):
    n = name.decode('ascii', 'replace') if isinstance(name, bytes) else name
    n = n.lower()
    if '.' not in n:
        n += '.dll'
    return n


def collect_imports(pe):
    """[(dll, key, kind)] where key is a name or '#ordinal' and kind is 'import' or 'delay'."""
    out = []
    for attr, kind in (('DIRECTORY_ENTRY_IMPORT', 'import'), ('DIRECTORY_ENTRY_DELAY_IMPORT', 'delay')):
        for entry in getattr(pe, attr, []) or []:
            dll = norm_dll(entry.dll)
            if not entry.imports:
                out.append((dll, None, kind))
            for imp in entry.imports:
                if imp.import_by_ordinal or imp.name is None:
                    key = '#%d' % imp.ordinal
                else:
                    key = imp.name.decode('ascii', 'replace')
                out.append((dll, key, kind))
    return out


class Report:
    def __init__(self, out):
        self.out = out
        self.violations = 0

    def bad(self, msg):
        self.violations += 1
        self.out.write('  FAIL  %s\n' % msg)

    def ok(self, msg):
        self.out.write('  ok    %s\n' % msg)

    def info(self, msg):
        self.out.write('  info  %s\n' % msg)


def newer_api_strings(path, baseline, others, imported=()):
    """Export names of the core DLLs that exist in another baseline but not in this one and appear in the file
    as a NUL-terminated ASCII or UTF-16 string: most likely a GetProcAddress lookup that needs a fallback."""
    newer = set()
    for o in others:
        newer |= o.core_names()
    newer -= baseline.core_names()
    newer -= set(imported)          # import-table names are strings too; they are checked as imports
    newer = set(n for n in newer if len(n) >= 6 and not n.startswith('#'))
    if not newer:
        return []
    with open(path, 'rb') as fh:
        blob = fh.read()
    found = set()
    for m in re.finditer(rb'[A-Za-z_][A-Za-z0-9_]{5,80}(?=\0)', blob):
        s = m.group().decode('ascii')
        if s in newer:
            found.add(s)
    for m in re.finditer(rb'(?:[A-Za-z0-9_]\0){6,80}(?=\0\0)', blob):
        s = m.group().decode('utf-16-le', 'replace')
        if s in newer:
            found.add(s)
    return sorted(found)


def audit_file(path, baselines, args, out):
    rep = Report(out)
    out.write('== %s\n' % path)
    try:
        pe = pefile.PE(path, fast_load=True)
        pe.parse_data_directories(directories=[
            pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_IMPORT'],
            pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_DELAY_IMPORT'],
            pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT'],
            pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_TLS'],
        ])
    except Exception as e:
        out.write('  ERROR not a readable PE file: %s\n' % e)
        return None

    fh, oh = pe.FILE_HEADER, pe.OPTIONAL_HEADER
    is_dll = bool(fh.Characteristics & 0x2000)
    rep.info('%s, %s, %s, subsystem version %d.%02d, OS version %d.%02d, size %d bytes' % (
        'PE32+' if oh.Magic == 0x20b else 'PE32', MACHINES.get(fh.Machine, hex(fh.Machine)),
        ('DLL' if is_dll else SUBSYSTEMS.get(oh.Subsystem, 'subsystem %d' % oh.Subsystem)),
        oh.MajorSubsystemVersion, oh.MinorSubsystemVersion,
        oh.MajorOperatingSystemVersion, oh.MinorOperatingSystemVersion, os.path.getsize(path)))

    want_machine = int(args.machine, 0)
    if fh.Machine != want_machine:
        rep.bad('machine %s, expected %s' % (MACHINES.get(fh.Machine, hex(fh.Machine)),
                                             MACHINES.get(want_machine, hex(want_machine))))
    if want_machine == 0x14c and oh.Magic != 0x10b:
        rep.bad('PE32+ optional header in an i386 audit')

    tls = getattr(pe, 'DIRECTORY_ENTRY_TLS', None)
    if tls is not None:
        rep.info('has a TLS directory (fine in an EXE; in a DLL loaded with LoadLibrary, XP does not set up '
                 'implicit TLS)')

    imports = collect_imports(pe)
    dlls = sorted(set(d for d, _, _ in imports))
    rep.info('imports %d functions from %d DLLs: %s' % (
        sum(1 for _, k, _ in imports if k), len(dlls), ', '.join(dlls) or '-'))

    own_fwd = []
    exp = getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None)
    if exp is not None:
        for s in exp.symbols:
            if s.forwarder:
                own_fwd.append((s.name or b'#%d' % s.ordinal, s.forwarder.decode('ascii', 'replace')))

    for b in baselines:
        before = rep.violations
        out.write('  -- baseline %s\n' % b.name)
        if b.version:
            sv = (oh.MajorSubsystemVersion, oh.MinorSubsystemVersion)
            osv = (oh.MajorOperatingSystemVersion, oh.MinorOperatingSystemVersion)
            if sv > b.version:
                rep.bad('subsystem version %d.%02d is above %d.%02d: %s refuses to load it '
                        '(link with --subsystem,windows:5.01 / /SUBSYSTEM:WINDOWS,5.01)' % (sv + b.version + (b.name,)))
            if osv > b.version:
                rep.bad('operating system version %d.%02d is above %d.%02d (--major-os-version / /OSVERSION)'
                        % (osv + b.version))
        seen_dll_problem = set()
        n_ok = {}
        for dll, key, kind in imports:
            tag = '' if kind == 'import' else ' (delay import)'
            if FORBIDDEN.match(dll):
                if dll not in seen_dll_problem:
                    seen_dll_problem.add(dll)
                    rep.bad('depends on %s%s: not part of %s (runtime or API-set DLL)' % (dll, tag, b.name))
                continue
            if dll in args.allow_dll:
                continue
            if b.exports(dll) is None:
                if dll not in seen_dll_problem:
                    seen_dll_problem.add(dll)
                    rep.bad('depends on %s%s: no such DLL in baseline %s' % (dll, tag, b.name))
                continue
            if key is None:
                continue
            why = b.resolve(dll, key)
            if why:
                rep.bad('%s!%s%s: %s' % (dll, key, tag, why))
            else:
                n_ok[dll] = n_ok.get(dll, 0) + 1
                if args.list:
                    rep.ok('%s!%s%s' % (dll, key, tag))
        if not args.list:
            for dll in sorted(n_ok):
                rep.ok('%s: %d imports present' % (dll, n_ok[dll]))
        if getattr(args, 'all_baselines', None):
            others = [o for o in args.all_baselines if o.name != b.name]
            dyn = newer_api_strings(path, b, others, [k for _, k, _ in imports if k])
            if dyn:
                rep.info('names of APIs missing in %s appear as strings (probable run-time lookups, each needs a '
                         'fallback): %s' % (b.name, ', '.join(dyn)))
        for name, target in own_fwd:
            tdll, _, tname = target.rpartition('.')
            tdll = norm_dll(tdll)
            why = b.resolve(tdll, tname)
            if why:
                rep.bad('own export %s forwards to %s: %s' % (name.decode('ascii', 'replace'), target, why))
        out.write('  -- %s: %d violation(s)\n' % (b.name, rep.violations - before))
    out.write('  RESULT %s: %d violation(s)\n' % ('PASS' if rep.violations == 0 else 'FAIL', rep.violations))
    pe.close()
    return rep.violations


# ---------------------------------------------------------------------------------------------------------------
# Self-test: synthetic PE files with known properties, checked against the real baselines and a fake one.

def build_pe(imports=(), delay=(), machine=0x14c, subsys=(5, 1), osver=(5, 1), pe32plus=False):
    """Minimal PE32 image with one section holding import / delay-import tables.

    imports, delay: sequences of (dll, [name or int ordinal, ...]).
    """
    base_rva, sec_raw = 0x1000, 0x200
    data = bytearray()

    def alloc(b, align=4):
        while len(data) % align:
            data.append(0)
        off = len(data)
        data.extend(b)
        return base_rva + off

    def patch(rva, fmt, *vals):
        struct.pack_into(fmt, data, rva - base_rva, *vals)

    def thunks(funcs):
        vals = []
        for f in funcs:
            if isinstance(f, int):
                vals.append(0x80000000 | f)
            else:
                vals.append(alloc(struct.pack('<H', 0) + f.encode('ascii') + b'\0', 2))
        return vals

    imp_rva = alloc(b'\0' * 20 * (len(imports) + 1))
    for i, (dll, funcs) in enumerate(imports):
        vals = thunks(funcs)
        ilt = alloc(struct.pack('<%dI' % (len(vals) + 1), *(vals + [0])))
        iat = alloc(struct.pack('<%dI' % (len(vals) + 1), *(vals + [0])))
        name = alloc(dll.encode('ascii') + b'\0', 2)
        patch(imp_rva + 20 * i, '<5I', ilt, 0, 0, name, iat)
    dly_rva = alloc(b'\0' * 32 * (len(delay) + 1)) if delay else 0
    for i, (dll, funcs) in enumerate(delay):
        vals = thunks(funcs)
        intab = alloc(struct.pack('<%dI' % (len(vals) + 1), *(vals + [0])))
        iat = alloc(struct.pack('<%dI' % (len(vals) + 1), *([0] * (len(vals) + 1))))
        name = alloc(dll.encode('ascii') + b'\0', 2)
        hmod = alloc(b'\0' * 4)
        patch(dly_rva + 32 * i, '<8I', 1, name, hmod, iat, intab, 0, 0, 0)
    while len(data) % 0x200:
        data.append(0)
    vsize = len(data)

    dirs = [(0, 0)] * 16
    dirs[1] = (imp_rva, 20 * (len(imports) + 1))
    if delay:
        dirs[13] = (dly_rva, 32 * (len(delay) + 1))
    opt = struct.pack('<HBBIIIIIIIIIHHHHHHIIIIHHIIIIII',
                      0x10b, 2, 30, 0, vsize, 0, 0, base_rva, base_rva, 0x400000, 0x1000, 0x200,
                      osver[0], osver[1], 0, 0, subsys[0], subsys[1], 0,
                      base_rva + ((vsize + 0xFFF) & ~0xFFF), 0x200, 0, 3, 0,
                      0x100000, 0x1000, 0x100000, 0x1000, 0, 16)
    opt += b''.join(struct.pack('<II', *d) for d in dirs)
    if pe32plus:
        opt = struct.pack('<H', 0x20b) + opt[2:]
    fhdr = struct.pack('<HHIIIHH', machine, 1, 0, 0, 0, len(opt), 0x0102)
    sect = struct.pack('<8sIIIIIIHHI', b'.idata', vsize, base_rva, vsize, sec_raw, 0, 0, 0, 0, 0xC0000040)
    dos = bytearray(64)
    dos[0:2] = b'MZ'
    struct.pack_into('<I', dos, 0x3C, 64)
    hdr = bytes(dos) + b'PE\0\0' + fhdr + opt + sect
    hdr += b'\0' * (sec_raw - len(hdr))
    return hdr + bytes(data)


def self_test(exports_root):
    import io
    failures = []
    tmp = tempfile.mkdtemp(prefix='edifon-audit-')

    # A fake baseline to test forwarder handling without depending on real Windows files.
    fake = os.path.join(tmp, 'fake')
    os.makedirs(fake)
    with open(os.path.join(fake, 'a.dll.txt'), 'w') as f:
        f.write('Good\nGoodFwd\nBadFwd\nLoopFwd\n#7\n')
    with open(os.path.join(fake, 'b.dll.txt'), 'w') as f:
        f.write('Target\n')
    with open(os.path.join(fake, '_forwarders.txt'), 'w') as f:
        f.write('a.dll!GoodFwd -> b.Target\na.dll!BadFwd -> b.Missing\na.dll!LoopFwd -> a.LoopFwd\n')

    class A:
        machine = '0x14c'
        allow_dll = []
        list = False

    def run(name, blob, baselines, expect_violations, root=exports_root, must_contain=()):
        p = os.path.join(tmp, name + '.exe')
        with open(p, 'wb') as fh:
            fh.write(blob)
        bl = [Baseline(b, root) for b in baselines]
        buf = io.StringIO()
        v = audit_file(p, bl, A, buf)
        text = buf.getvalue()
        ok = (v == expect_violations) if isinstance(expect_violations, int) else expect_violations(v)
        for s in must_contain:
            if s not in text:
                ok = False
        if not ok:
            failures.append('%s: got %r violations, expected %r\n%s' % (name, v, expect_violations, text))
        else:
            print('self-test ok: %s (%r violations)' % (name, v))

    xp_basic = [('KERNEL32.dll', ['CreateFileW', 'HeapAlloc', 'GetProcAddress']),
                ('USER32.dll', ['CreateWindowExW']), ('msvcrt.dll', ['malloc', 'printf'])]
    run('xp-clean', build_pe(xp_basic), ['xp-sp3', 'win7-sp1'], 0)
    run('vista-api', build_pe(xp_basic + [('KERNEL32.dll', ['GetTickCount64', 'InitializeSRWLock'])]),
        ['xp-sp3'], 2, must_contain=('GetTickCount64',))
    run('vista-api-on-win7', build_pe(xp_basic + [('KERNEL32.dll', ['GetTickCount64'])]), ['win7-sp1'], 0)
    run('kb2533623-api', build_pe([('KERNEL32.dll', ['SetDefaultDllDirectories'])]), ['win7-sp1'], 1)
    run('api-set', build_pe([('api-ms-win-crt-runtime-l1-1-0.dll', ['_initterm'])]), ['xp-sp3', 'win7-sp1'], 2)
    run('runtime-dlls', build_pe([('libstdc++-6.dll', ['x']), ('libgcc_s_dw2-1.dll', ['y']),
                                  ('libwinpthread-1.dll', ['z']), ('VCRUNTIME140.dll', ['memset']),
                                  ('MSVCP140.dll', ['a'])]), ['xp-sp3'], 5)
    run('unknown-dll', build_pe([('nosuch.dll', ['f'])]), ['xp-sp3'], 1)
    run('delay-import', build_pe(xp_basic, delay=[('dwmapi.dll', ['DwmFlush'])]), ['xp-sp3'], 1,
        must_contain=('delay import',))
    run('delay-import-win7', build_pe(xp_basic, delay=[('dwmapi.dll', ['DwmFlush'])]), ['win7-sp1'], 0)
    run('subsystem-6.0', build_pe(xp_basic, subsys=(6, 0), osver=(6, 0)), ['xp-sp3'], 2)
    run('subsystem-6.0-win7', build_pe(xp_basic, subsys=(6, 0), osver=(6, 0)), ['win7-sp1'], 0)
    run('amd64', build_pe(xp_basic, machine=0x8664), ['xp-sp3'], 1)
    run('xp-forwarder', build_pe([('KERNEL32.dll', ['HeapAlloc', 'HeapFree'])]), ['xp-sp3'], 0)
    run('win7-forwarder', build_pe([('KERNEL32.dll', ['InitializeSRWLock', 'AcquireSRWLockExclusive'])]),
        ['win7-sp1'], 0)
    run('fake-forwarders', build_pe([('a.dll', ['Good', 'GoodFwd', 'BadFwd', 'LoopFwd', 7, 8])]),
        ['fake'], 3, root=tmp, must_contain=('b.dll!Missing', 'longer than 8', '#8'))

    # Baseline sanity: facts any correct XP / 7 baseline must show.
    xp, w7 = Baseline('xp-sp3', exports_root), Baseline('win7-sp1', exports_root)
    facts = [
        (xp, 'kernel32.dll', 'CreateFileW', True), (xp, 'kernel32.dll', 'GetTickCount64', False),
        (xp, 'kernel32.dll', 'InitializeConditionVariable', False), (xp, 'user32.dll', 'SetProcessDPIAware', False),
        (xp, 'd3d9.dll', 'Direct3DCreate9', True), (xp, 'd3d9.dll', 'Direct3DCreate9Ex', False),
        (xp, 'msvcrt.dll', '_get_output_format', False), (xp, 'dwmapi.dll', None, False),
        (w7, 'kernel32.dll', 'GetTickCount64', True), (w7, 'user32.dll', 'SetProcessDPIAware', True),
        (w7, 'kernel32.dll', 'SetDefaultDllDirectories', False), (w7, 'd3d9.dll', 'Direct3DCreate9Ex', True),
        (w7, 'user32.dll', 'GetDpiForWindow', False), (w7, 'shcore.dll', None, False),
    ]
    for b, dll, name, expect in facts:
        ex = b.exports(dll)
        got = (ex is not None) if name is None else (ex is not None and name in ex)
        if got != expect:
            failures.append('baseline %s: %s!%s present=%s, expected %s' % (b.name, dll, name, got, expect))
        else:
            print('self-test ok: baseline %s %s!%s present=%s' % (b.name, dll, name or '*', got))

    import shutil
    shutil.rmtree(tmp, ignore_errors=True)
    if failures:
        print('\nSELF-TEST FAILED:\n' + '\n'.join(failures))
        return 1
    print('self-test passed')
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('files', nargs='*', help='PE files (EXE or DLL) to audit')
    ap.add_argument('--baseline', action='append', choices=sorted(BASELINE_VERSION),
                    help='baseline to check against (repeatable; default: xp-sp3)')
    ap.add_argument('--exports-dir', default=DEFAULT_EXPORTS, help='folder holding the baseline folders')
    ap.add_argument('--machine', default='0x14c', help='expected machine type (default 0x14c = i386)')
    ap.add_argument('--allow-dll', action='append', default=[], help='DLL shipped with the program (repeatable)')
    ap.add_argument('--list', action='store_true', help='list every import, not only a count per DLL')
    ap.add_argument('--no-strings', action='store_true',
                    help='skip the scan for names of newer APIs in the file (run-time lookups, informational)')
    ap.add_argument('--self-test', action='store_true', help='run the built-in tests and exit')
    args = ap.parse_args(argv)
    args.allow_dll = [d.lower() for d in args.allow_dll]

    if args.self_test:
        return self_test(args.exports_dir)
    if not args.files:
        ap.error('no files given')
    baselines = [Baseline(b, args.exports_dir) for b in (args.baseline or ['xp-sp3'])]
    args.all_baselines = [Baseline(b, args.exports_dir) for b in sorted(BASELINE_VERSION)
                          if os.path.isdir(os.path.join(args.exports_dir, b))] if not args.no_strings else []
    total, unreadable = 0, 0
    for f in args.files:
        v = audit_file(f, baselines, args, sys.stdout)
        if v is None:
            unreadable += 1
        else:
            total += v
    print('== %d file(s), %d violation(s)%s' % (len(args.files), total,
                                                ', %d unreadable' % unreadable if unreadable else ''))
    if unreadable:
        return 2
    return 1 if total else 0


if __name__ == '__main__':
    sys.exit(main())
