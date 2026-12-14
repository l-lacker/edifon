#!/usr/bin/env python3
"""The check before a release: build MSVC debug and the MinGW release preset, put the engines beside both (when the
reference copies are there), run both test programs and the compatibility audit, and list the interface texts without a Russian translation. One
line per step with PASS, FAIL, SKIP or NOTE and the time it took; the full output of each step is in build/check-all/<step>.log.

Called by tools/dev/check-all.cmd. Standard library only (the audit itself needs pefile). Exit status 0 when no step
failed. A skipped step (no engines, no pefile) is not a failure, but it is said. The Russian check only reports
(NOTE) until the translation is complete (branch wt/russian); then it should fail like the others.
"""
import os
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
LOGS = os.path.join(ROOT, 'build', 'check-all')
MSVC = 'msvc-x86-debug'
MINGW = 'mingw-i686-release'


def bin_dir(preset):
    return os.path.join(ROOT, 'build', preset, 'bin')


def run(name, command, cwd=ROOT, skip_codes=(), report_only=False):
    """Runs one step; returns 'PASS', 'FAIL', 'SKIP' or, for a step that only reports, 'NOTE'."""
    log = os.path.join(LOGS, name.replace(' ', '-') + '.log')
    start = time.time()
    with open(log, 'w', encoding='utf-8', errors='replace') as fh:
        fh.write('> %s\n\n' % ' '.join(command))
        fh.flush()
        try:
            rc = subprocess.call(command, cwd=cwd, stdout=fh, stderr=subprocess.STDOUT)
        except OSError as e:
            fh.write('could not start: %s\n' % e)
            rc = -1
    took = time.time() - start
    result = 'PASS' if rc == 0 else ('SKIP' if rc in skip_codes else ('NOTE' if report_only else 'FAIL'))
    print('%-4s %7.1f s  %s' % (result, took, name))
    if result != 'PASS':
        with open(log, encoding='utf-8', errors='replace') as fh:
            tail = fh.read().splitlines()[-15:]
        for line in tail:
            print('       | ' + line)
        print('       (whole output: %s)' % log)
    sys.stdout.flush()
    return result


def programs(preset):
    path = os.path.join(ROOT, 'build', preset, 'programs.txt')
    if not os.path.exists(path):
        return []
    with open(path, encoding='utf-8') as fh:
        return [line.rstrip('\n').split('\t', 1)[1] for line in fh if '\t' in line]


def main():
    os.makedirs(LOGS, exist_ok=True)
    print('Edifon check, %s' % time.strftime('%Y-%m-%d %H:%M'))
    results = []
    tools = os.path.join(ROOT, 'tools')
    # every text of the interface has its Russian line (a short list of names is kept as it is, see i18n_check.py)
    results.append(run('texts in Russian', [sys.executable, '-I', os.path.join(tools, 'dev', 'i18n_check.py')]))
    results.append(run('build ' + MSVC, ['cmd', '/c', os.path.join(tools, 'dev', 'build.cmd'), MSVC]))
    results.append(run('build ' + MINGW, ['cmd', '/c', os.path.join(tools, 'dev', 'build-mingw.cmd'), MINGW]))

    fetch = os.path.join(tools, 'fetch-engines.cmd')
    for preset in (MSVC, MINGW):
        if os.path.isdir(bin_dir(preset)):
            # fetch-engines exits 1 when the reference copies are not on this machine: the engine tests then skip
            results.append(run('engines into ' + preset, ['cmd', '/c', fetch, bin_dir(preset)], skip_codes=(1,)))

    for preset in (MSVC, MINGW):
        exe = os.path.join(bin_dir(preset), 'edifon_tests.exe')
        if os.path.exists(exe):
            results.append(run('tests ' + preset, [exe], cwd=bin_dir(preset)))
        else:
            print('FAIL     0.0 s  tests %s: %s was not built' % (preset, exe))
            results.append('FAIL')

    files = programs(MINGW)
    if files:
        audit = [sys.executable, '-I', os.path.join(tools, 'compat', 'audit.py'), '--baseline', 'xp-sp3',
                 '--baseline', 'win7-sp1'] + files
        results.append(run('audit ' + MINGW + ' (%d programs, XP SP3 and Windows 7 SP1)' % len(files), audit,
                           skip_codes=(77,)))
    else:
        print('FAIL     0.0 s  audit: build/%s/programs.txt is missing' % MINGW)
        results.append('FAIL')

    # The Russian texts: reported, not failed, until the translation is complete (branch wt/russian).
    results.append(run('russian texts', [sys.executable, '-I', os.path.join(tools, 'dev', 'i18n_check.py')],
                       report_only=True))

    failed = results.count('FAIL')
    skipped = results.count('SKIP')
    noted = results.count('NOTE')
    print('%s: %d steps, %d failed, %d skipped%s. Not checked here: a run on a real Windows XP or 7.'
          % ('FAILED' if failed else 'ALL PASSED', len(results), failed, skipped, ', %d to look at' % noted if noted else ''))
    return 1 if failed else 0


if __name__ == '__main__':
    sys.exit(main())
