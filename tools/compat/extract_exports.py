#!/usr/bin/env python3
"""Write export-name baselines for tools/compat/audit.py from a set of Windows system DLLs.

Each DLL gets <out>/<name>.txt: one exported name per line, sorted (byte order), ordinal-only exports as
"#<ordinal>". Two side files are written as well:

  _forwarders.txt  "<dll>!<export> -> <target>" for every forwarded export (used to follow forwarder chains)
  _sources.txt     "<dll>\t<file version>\t<source path>" for every DLL written, or "skipped" with the reason

Inputs, in priority order (the first source that has a DLL of a given name wins, except where noted):

  --prefer-dir DIR  a flat folder of DLLs that wins over everything (repeatable, earlier wins); used for the
                  Windows 7 Setup image (boot.wim index 2), whose System32 still holds SP1 release builds
  --winsxs DIR    an extracted WinSxS tree (component folders x86_<name>_<token>_<version>_<lang>_<hash>).
                  For each file name the copy with the lowest *file* version build.revision that is
                  >= --min-build is taken (7601.17514 = Windows 7 SP1 as released); if there is none, the
                  highest below it. The file version is read from the file, not from the folder name, because
                  serviced images can hold a newer file in an old component folder (measured: the Win7 image
                  used here has kernel32 6.1.7601.24545 in the ..._6.1.7601.17514_... folder). Copies with the
                  same build.revision in different component versions (comctl32 5.82 and 6.0, gdiplus 1.0 and
                  1.1) are merged. Only names that also exist in a --dir, or whose component matches
                  --sxs-extra, are used.
  --dir DIR       a flat folder of DLLs (repeatable, earlier wins; loses to --prefer-dir and --winsxs)
  --merge-dir DIR a folder whose exports are added to whatever was chosen for the same name (repeatable;
                  used for side-by-side assemblies such as XP's comctl32 6.0 next to 5.82)

--only-existing keeps the set of DLLs that --out already holds (the repository keeps about 60 desktop DLLs per
system). Forwarder chains through DLLs outside that set (API-set stubs, sechost and the like) are followed here and
recorded by their final target; a chain that ends in a real export outside the set is not recorded at all.

Only pefile is needed. Run with the project's venv python:
  python extract_exports.py --out exports/xp-sp3 --dir <sp3cab> --dir <I386 expanded> --dir <drivercab> \
      --merge-dir <asms/...> ...
"""
import argparse
import os
import re
import sys

import pefile

EXTS = ('.dll', '.drv')


def file_version(pe):
    try:
        ffi = pe.VS_FIXEDFILEINFO[0]
        ms, ls = ffi.FileVersionMS, ffi.FileVersionLS
        return '%d.%d.%d.%d' % (ms >> 16, ms & 0xFFFF, ls >> 16, ls & 0xFFFF)
    except Exception:
        return '?'


def read_exports(path):
    """Return (names:set, forwarders:dict name->target, version) or raise."""
    pe = pefile.PE(path, fast_load=True)
    pe.parse_data_directories(directories=[
        pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_EXPORT'],
        pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE'],
    ])
    names, fwd = set(), {}
    exp = getattr(pe, 'DIRECTORY_ENTRY_EXPORT', None)
    if exp is not None:
        for s in exp.symbols:
            key = s.name.decode('ascii', 'replace') if s.name else '#%d' % s.ordinal
            names.add(key)
            if s.forwarder:
                fwd[key] = s.forwarder.decode('ascii', 'replace')
    ver = file_version(pe)
    machine = pe.FILE_HEADER.Machine
    pe.close()
    return names, fwd, ver, machine


def list_dir(d):
    out = {}
    for fn in sorted(os.listdir(d)):
        if fn.lower().endswith(EXTS) and os.path.isfile(os.path.join(d, fn)):
            out.setdefault(fn.lower(), os.path.join(d, fn))
    return out


SXS_RE = re.compile(r'^x86_(.+?)_([0-9a-f]{16})_(\d+)\.(\d+)\.(\d+)\.(\d+)_', re.I)


def pick_winsxs(root, min_build, wanted, extra_re):
    """name -> [paths] chosen from a WinSxS tree."""
    cands = {}
    for comp in os.listdir(root):
        m = SXS_RE.match(comp)
        if not m:
            continue
        compname = m.group(1).lower()
        cdir = os.path.join(root, comp)
        for fn in os.listdir(cdir):
            low = fn.lower()
            if not low.endswith(EXTS):
                continue
            if low not in wanted and not (extra_re and extra_re.search(compname)):
                continue
            p = os.path.join(cdir, fn)
            try:
                pe = pefile.PE(p, fast_load=True)
                pe.parse_data_directories(directories=[pefile.DIRECTORY_ENTRY['IMAGE_DIRECTORY_ENTRY_RESOURCE']])
                v = file_version(pe)
                pe.close()
                br = tuple(int(x) for x in v.split('.')[2:4])
            except Exception:
                continue
            cands.setdefault(low, []).append((br, p))
    chosen = {}
    for name, lst in cands.items():
        ge = sorted(b for b, _ in lst if b >= min_build)
        target = ge[0] if ge else max(b for b, _ in lst)
        chosen[name] = [p for b, p in lst if b == target]
    return chosen


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--out', required=True)
    ap.add_argument('--prefer-dir', action='append', default=[])
    ap.add_argument('--dir', action='append', default=[])
    ap.add_argument('--merge-dir', action='append', default=[])
    ap.add_argument('--winsxs')
    ap.add_argument('--min-build', default='7601.17514')
    ap.add_argument('--sxs-extra', default=r'^microsoft\.windows\.(common-controls|gdiplus)$')
    ap.add_argument('--machine', default='0x14c')
    ap.add_argument('--only-existing', action='store_true',
                    help='write only the DLLs that already have a list in --out (keeps a cut-down baseline cut down); '
                         'forwarders through DLLs that are not written are followed and recorded by their final target')
    a = ap.parse_args(argv)
    machine = int(a.machine, 0)

    chosen = {}                       # name -> [paths]
    for d in a.dir:
        for name, p in list_dir(d).items():
            chosen.setdefault(name, [p])
    if a.winsxs:
        mb = tuple(int(x) for x in a.min_build.split('.'))
        sxs = pick_winsxs(a.winsxs, mb, set(chosen), re.compile(a.sxs_extra, re.I) if a.sxs_extra else None)
        chosen.update(sxs)            # the SxS copy (the release version) wins over the serviced System32 copy
    preferred = {}
    for d in a.prefer_dir:
        for name, p in list_dir(d).items():
            preferred.setdefault(name, [p])
    chosen.update(preferred)
    for d in a.merge_dir:
        for name, p in list_dir(d).items():
            chosen.setdefault(name, [])
            if p not in chosen[name]:
                chosen[name].append(p)

    os.makedirs(a.out, exist_ok=True)
    existing = sorted(fn[:-4].lower() for fn in os.listdir(a.out) if fn.endswith('.txt') and not fn.startswith('_'))
    keep = set(existing) if a.only_existing else None
    if a.only_existing and not keep:
        raise SystemExit('--only-existing: %s holds no lists to keep' % a.out)

    # Read every chosen DLL first: forwarder chains are followed through DLLs that are not written.
    data = {}                         # name -> (names, forwarders, [(version, path)])
    sources = []
    for name in sorted(chosen):
        names, fwd, vers, errs = set(), {}, [], []
        for p in chosen[name]:
            try:
                n, f, v, m = read_exports(p)
            except Exception as e:      # 16-bit NE files, damaged files
                errs.append('%s: %s' % (p, str(e).splitlines()[0][:80]))
                continue
            if m != machine:
                errs.append('%s: machine %#x' % (p, m))
                continue
            names |= n
            fwd.update(f)
            vers.append((v, p))
        if not vers:
            if keep is None or name in keep:
                sources.append('%s\tskipped\t%s' % (name, '; '.join(errs)))
            continue
        if not names:
            if keep is None or name in keep:
                sources.append('%s\tskipped\tno exports (%s)' % (name, vers[0][0]))
            continue
        data[name] = (names, fwd, vers)

    def target_of(t):
        dll, _, sym = t.rpartition('.')
        dll = dll.lower()
        if not dll.endswith(EXTS):
            dll += '.dll'
        return dll, sym

    def collapse(dll, sym):
        """Follow a forwarder through DLLs that are not written. Returns the target to record, or None when the
        chain ends in a real export of a DLL that is not written (resolved here, nothing for the audit to do)."""
        seen = set()
        while (dll, sym) not in seen:
            seen.add((dll, sym))
            if keep is not None and dll in keep:
                return dll, sym
            entry = data.get(dll)
            if (entry is None or sym not in entry[0]) and dll.startswith('api-ms-win-'):
                # The loader maps API sets through its schema, not through the stub DLL's export list, and the
                # stubs found in an image can be older than its kernel32 (measured: Windows 7 SP1 kernel32 forwards
                # SetWaitableTimerEx to a 7600 threadpool stub that lacks it). Not recorded.
                return None
            if entry is None or sym not in entry[0]:
                return dll, sym           # unresolvable: recorded so that the audit reports an import of it
            nxt = entry[1].get(sym)
            if nxt is None:
                return None
            dll, sym = target_of(nxt)
        return dll, sym                   # a loop: recorded, the audit reports it

    for fn in os.listdir(a.out):
        if fn.endswith('.txt'):
            os.remove(os.path.join(a.out, fn))
    fwd_lines, written = [], 0
    for name in sorted(data):
        if keep is not None and name not in keep:
            continue
        names, fwd, vers = data[name]
        with open(os.path.join(a.out, name + '.txt'), 'w', newline='\n', encoding='ascii') as fh:
            fh.write('\n'.join(sorted(names)) + '\n')
        written += 1
        for v, p in vers:
            sources.append('%s\t%s\t%s' % (name, v, p.replace('\\', '/')))
        for k in sorted(fwd):
            if keep is None:
                fwd_lines.append('%s!%s -> %s' % (name, k, fwd[k]))
                continue
            t = collapse(*target_of(fwd[k]))
            if t is not None:
                tdll, tsym = t
                if tdll.endswith('.dll'):
                    tdll = tdll[:-4]
                fwd_lines.append('%s!%s -> %s.%s' % (name, k, tdll, tsym))
    if keep is not None:
        missing = sorted(keep - set(n for n in data))
        for n in missing:
            sources.append('%s\tmissing\tno such DLL in the sources' % n)
    with open(os.path.join(a.out, '_sources.txt'), 'w', newline='\n', encoding='utf-8') as fh:
        fh.write('\n'.join(sorted(sources)) + '\n')
    with open(os.path.join(a.out, '_forwarders.txt'), 'w', newline='\n', encoding='ascii') as fh:
        fh.write('\n'.join(fwd_lines) + '\n')
    print('%s: %d DLL export lists, %d forwarders, %d entries in _sources.txt' % (a.out, written, len(fwd_lines), len(sources)))
    return 0


if __name__ == '__main__':
    sys.exit(main())
