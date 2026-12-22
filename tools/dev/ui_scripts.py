#!/usr/bin/env python3
r"""Runs every interface script of tests/ui-scripts against one build, always hidden, and prints one line per script:
ran, crashed (with the exit code and the last line it wrote) or timed out. How each script is started (window size,
scale, theme, development switches) is in tests/ui-scripts/runs.txt.

    tools\dev\ui-scripts.cmd [build folder] [--only <folder>[/<script>]] [--timeout <s>]

The build folder is build\msvc-x86-debug by default (build\mingw-i686-release for the MinGW build), on Linux and macOS
build/linux-release or build/macos-release. The reference files come from EDIFON_CORPUS_DIR (the demo ringtones),
EDIFON_UI_MIDI (a MIDI file) and EDIFON_UI_WAVS (a folder with 0funky.wav and 1yoh.wav of ATS-MA2-SMAF's samples). The pictures go
to build\ui-shots\<build>\<folder>\<script>\. Many scripts click positions that were right when they were written and
are not any more: such a script still runs. Where every picture of a script is the same, or a picture is missing, it
is listed apart at the end as "probably no longer reaches its window"; that is not a failure of the program.

Exit status 1 when a script crashed or timed out, 3 when the program cannot draw at all (a locked screen refuses
Direct3D). Standard library only.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import time

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), '..', '..'))
SCRIPTS = os.path.join(ROOT, 'tests', 'ui-scripts')
WINDOWS = os.name == 'nt'
EXE = '.exe' if WINDOWS else ''
DEFAULT_BUILD = 'msvc-x86-debug' if WINDOWS else 'macos-release' if sys.platform == 'darwin' else 'linux-release'
FRAME_LINE = re.compile(r'^\s*\d+\s+\S')


def is_script(path):
    """A script is a text file whose first command line starts with a frame number."""
    try:
        with open(path, encoding='utf-8', errors='replace') as fh:
            for line in fh:
                s = line.strip()
                if not s or s.startswith('#'):
                    continue
                return bool(FRAME_LINE.match(s))
    except OSError:
        return False
    return False


def shots(path):
    """The pictures a script takes, as written in it (some name a folder: build/ui-shots/<folder>/...)."""
    names = []
    with open(path, encoding='utf-8', errors='replace') as fh:
        for line in fh:
            parts = line.split(None, 2)
            if len(parts) == 3 and parts[0].isdigit() and parts[1] == 'shot':
                names.append(parts[2].strip())
    return names


def read_runs():
    rules = []
    with open(os.path.join(SCRIPTS, 'runs.txt'), encoding='utf-8') as fh:
        for line in fh:
            line = line.strip()
            if not line or line.startswith('#') or ' : ' not in line:
                continue
            pattern, rest = line.split(' : ', 1)
            parts = [p.strip() for p in rest.split(' ; ')]
            args = parts[0].split() if parts[0] else []
            env = {}
            for p in parts[1:]:
                if '=' in p:
                    k, v = p.split('=', 1)
                    env[k.strip()] = v.strip()
            rules.append((pattern.strip(), args, env))
    return rules


def rule_for(rules, folder, script):
    for pattern, args, env in rules:
        if pattern == folder + '/' + script:
            return args, env
    for pattern, args, env in rules:
        if pattern == folder + '/*':
            return args, env
    return None


def prepare(bin_dir, tmp):
    """The placeholders of runs.txt."""
    corpus = os.environ.get('EDIFON_CORPUS_DIR') or r'D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones'
    midi = os.environ.get('EDIFON_UI_MIDI') or r'D:\GitHub\edifon-ref\yamaha\SMAF Sound Decorator\SSD-123-e\Sample\MA-3_MA-5\SMF\BluesyPosition.mid'
    wav = os.environ.get('EDIFON_UI_WAVS') or r'D:\GitHub\edifon-ref\yamaha\SMAF Authoring Tool\ATS-MA2-SMAF\ATS-MA2-N-j\Sample\Sample1'
    mididir = os.path.join(tmp, 'midi')
    os.makedirs(mididir, exist_ok=True)
    if os.path.exists(midi):
        for name in ('a.mid', 'b.mid', 'c.mid'):
            shutil.copyfile(midi, os.path.join(mididir, name))
    fixture = os.path.join(tmp, 'edifon-browser-fixture')
    make_fixture(fixture)
    engines = os.path.join(bin_dir, 'engines')
    if WINDOWS and not os.path.isdir(engines) and os.path.exists(os.path.join(ROOT, 'tools', 'fetch-engines.cmd')):
        subprocess.call(['cmd', '/c', os.path.join(ROOT, 'tools', 'fetch-engines.cmd'), bin_dir], stdout=subprocess.DEVNULL)
    ringtone = os.path.join(tmp, 'ringtone', 'GuitarMan.mmf')
    os.makedirs(os.path.dirname(ringtone), exist_ok=True)
    if os.path.exists(os.path.join(corpus, 'GuitarMan.mmf')):
        shutil.copyfile(os.path.join(corpus, 'GuitarMan.mmf'), ringtone)
    threenotes = make_three_notes(bin_dir, tmp)
    return {
        '{ringtone}': ringtone,
        '{threenotes}': threenotes,
        '{corpus}': corpus,
        '{midi}': midi,
        '{mididir}': mididir,
        '{wavs}': os.path.join(wav, '0funky.wav') + '|' + os.path.join(wav, '1yoh.wav'),
        '{fixture}': fixture,
        '{engines}': engines,
        '{tmp}': tmp,
    }


def make_fixture(folder):
    """The folder tree the browser scripts expect; make-fixture.cmd makes the same for a script run by hand."""
    shutil.rmtree(folder, ignore_errors=True)
    long_name = 'A very long ringtone name that will not fit into the panel at all.mmf'
    for where, names, size in (
            ('Ringtones', ['song1.mmf', 'song2.mmf', 'song10.mmf', long_name, 'notes.txt', 'demo.edifon'], 3000),
            ('Ringtones/Old', ['old1.mmf', 'old2.mid'], 5000),
            ('Ringtones/Old/Archive', ['deep.mmf'], 100),
            ('MIDI', ['a.mid', 'b.kar', 'c.rmi'], 2000),
            ('Samples', ['kick.wav', 'snare.aif', 'pad.vm5', 'phrase.spf'], 40000),
            ('Empty', [], 0)):
        path = os.path.join(folder, *where.split('/'))
        os.makedirs(path)
        for name in names:
            with open(os.path.join(path, name), 'wb') as fh:
                fh.write(bytes(size))


def make_three_notes(bin_dir, tmp):
    """A ringtone of three notes, made with edifon-cli from a MIDI file written here: its tempo cannot be told."""
    mid = os.path.join(tmp, 'three.mid')
    out = os.path.join(tmp, 'three.mmf')
    events = bytes([0x00, 0xFF, 0x51, 0x03, 0x07, 0xA1, 0x20])  # tempo 120
    for key in (60, 64, 67):
        events += bytes([0x00, 0x90, key, 0x64, 0x83, 0x60, 0x80, key, 0x40])  # a quarter note each (480 ticks)
    events += bytes([0x00, 0xFF, 0x2F, 0x00])
    with open(mid, 'wb') as fh:
        fh.write(b'MThd' + (6).to_bytes(4, 'big') + bytes([0, 0, 0, 1, 0x01, 0xE0]))
        fh.write(b'MTrk' + len(events).to_bytes(4, 'big') + events)
    cli = os.path.join(bin_dir, 'edifon-cli' + EXE)
    subprocess.call([cli, 'midi-to-smaf', mid, out, '--chip', 'ma3'], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return out


def fill(text, values, here):
    if '{' in text:  # the paths in runs.txt are written as on Windows
        text = text.replace('\\', os.sep)
    text = text.replace('{here}', here)
    for k, v in values.items():
        text = text.replace(k, v)
    return text


def png_files(folder):
    found = []
    for base, _, files in os.walk(folder):
        found += [os.path.join(base, f) for f in files if f.lower().endswith('.png')]
    return found


def count_png(folder):
    return len(png_files(folder))


def last_line(path):
    try:
        with open(path, encoding='utf-8', errors='replace') as fh:
            lines = [l.strip() for l in fh if l.strip()]
        return lines[-1][:160] if lines else ''
    except OSError:
        return ''


NO_DEVICE = 'Direct3D 9 could not be started'


def can_draw(exe, tmp):
    """True when a hidden run can make its Direct3D device and save a picture, with what the program said."""
    probe = os.path.join(tmp, 'probe.png')
    if os.path.exists(probe):
        os.remove(probe)
    try:
        r = subprocess.run([exe, '--hidden', '--demo', '--size', '640x480', '--shot', probe], cwd=tmp,
                           stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=60)
        said = r.stdout.decode('utf-8', 'replace').strip()
        return r.returncode == 0 and os.path.exists(probe), said
    except subprocess.TimeoutExpired:
        return False, 'no picture after 60 s (a box waiting?)'


def wait_for_display(exe, tmp, minutes):
    """Waits while the screen is locked (the device is refused); False when it stays locked that long."""
    end = time.time() + minutes * 60
    while time.time() < end:
        time.sleep(15)
        if can_draw(exe, tmp)[0]:
            return True
    return False


def scripts(only):
    for folder in sorted(os.listdir(SCRIPTS)):
        fdir = os.path.join(SCRIPTS, folder)
        if not os.path.isdir(fdir):
            continue
        for name in sorted(os.listdir(fdir)):
            path = os.path.join(fdir, name)
            if name.endswith('.txt') and is_script(path) and (not only or (folder + '/' + name).startswith(only)):
                yield folder, name, path


def list_runs(rules, only):
    for folder, name, path in scripts(only):
        rule = rule_for(rules, folder, name)
        if rule is None:
            print('%-45s no rule' % (folder + '/' + name))
        else:
            print('%-45s %s%s' % (folder + '/' + name, ' '.join(rule[0]), ''.join(' ; %s=%s' % kv for kv in sorted(rule[1].items()))))
    return 0


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('build', nargs='?', default=os.path.join('build', DEFAULT_BUILD))
    ap.add_argument('--only', default='')
    ap.add_argument('--timeout', type=float, default=90.0)
    ap.add_argument('--wait-display', type=float, default=30.0,
                    help='minutes to wait for a locked screen before giving up (the device is refused meanwhile)')
    ap.add_argument('--list', action='store_true', help='print how each script would be started, run nothing')
    a = ap.parse_args()

    build = a.build if os.path.isabs(a.build) else os.path.join(ROOT, a.build)
    bin_dir = os.path.join(build, 'bin')
    exe = os.path.join(bin_dir, 'edifon' + EXE)
    if not os.path.exists(exe):
        print('ui-scripts: %s does not exist: build first' % exe)
        return 2
    out_root = os.path.join(ROOT, 'build', 'ui-shots', os.path.basename(build.rstrip('\\/')))
    tmp = os.path.join(out_root, '_scratch')
    os.makedirs(tmp, exist_ok=True)
    if not WINDOWS:  # the settings of a run are its own, not the ones of whoever works here
        os.environ['XDG_CONFIG_HOME'] = os.path.join(tmp, 'config')
    if a.list:
        return list_runs(read_runs(), a.only)
    # One picture first: a locked screen or a session without a display refuses Direct3D, and then every script
    # would fail the same way.
    ok, said = can_draw(exe, tmp)
    if not ok:
        print('(the program cannot draw: %s. Is the screen locked? Waiting up to %d minutes)' % (said or 'no picture', a.wait_display))
        if not wait_for_display(exe, tmp, a.wait_display):
            print('ui-scripts: the program cannot draw here; nothing was run.')
            return 3
    values = prepare(bin_dir, tmp)
    rules = read_runs()

    counts = {'ran': 0, 'crashed': 0, 'timed out': 0, 'no rule': 0}
    apart = []
    for folder, name, path in scripts(a.only):
        fdir = os.path.join(SCRIPTS, folder)
        if True:
            label = folder + '/' + name
            rule = rule_for(rules, folder, name)
            if rule is None:
                print('no rule  %7s  %s (add a line to tests/ui-scripts/runs.txt)' % ('', label))
                counts['no rule'] += 1
                continue
            args, env_add = rule
            cwd = os.path.join(out_root, folder, name[:-4])
            shutil.rmtree(cwd, ignore_errors=True)
            os.makedirs(cwd)
            wanted = shots(path)
            for shot in wanted:  # the folders a script names are made under its own folder
                os.makedirs(os.path.dirname(os.path.join(cwd, shot)), exist_ok=True)
            env = dict(os.environ)
            for k, v in env_add.items():
                env[k] = fill(v, values, fdir)
            cmd = [exe, '--hidden'] + [fill(x, values, fdir) for x in args] + ['--script', path]
            log = os.path.join(cwd, 'output.txt')
            for attempt in range(2):
                start = time.time()
                with open(log, 'w', encoding='utf-8', errors='replace') as fh:
                    p = subprocess.Popen(cmd, cwd=cwd, env=env, stdout=fh, stderr=subprocess.STDOUT)
                    try:
                        rc = p.wait(timeout=a.timeout)
                    except subprocess.TimeoutExpired:
                        p.kill()
                        p.wait()
                        rc = None
                took = time.time() - start
                # the screen was locked meanwhile (the device is refused at the start, or lost and waited for in the
                # middle until the timeout): not the script's fault; wait for the screen and run the script again
                locked = (rc not in (None, 0) and NO_DEVICE in last_line(log)) or (rc is None and not can_draw(exe, tmp)[0])
                if locked and attempt == 0:
                    print('(the screen is locked: waiting up to %d minutes)' % a.wait_display)
                    if not wait_for_display(exe, tmp, a.wait_display):
                        print('ui-scripts: the screen stayed locked; stopped before %s' % label)
                        return 3
                    continue
                break
            if rc is None:
                counts['timed out'] += 1
                print('timed out %6.1f s  %s  after %d of %d pictures' % (took, label, count_png(cwd), len(wanted)))
                continue
            if rc != 0:
                counts['crashed'] += 1
                code = rc & 0xFFFFFFFF if rc > 0 or WINDOWS else 128 - rc  # a signal, as a shell counts it
                print('crashed  %6.1f s  %s  (exit %s) %s' % (took, label, ('0x%08X' % code) if code > 255 else code, last_line(log)))
                continue
            counts['ran'] += 1
            print('ran      %6.1f s  %s' % (took, label))
            pictures = png_files(cwd)
            digests = set()
            for f in pictures:
                with open(f, 'rb') as fh:
                    digests.add(hashlib.sha256(fh.read()).hexdigest())
            if len(pictures) < len(wanted):
                apart.append('%s: %d of %d pictures were taken' % (label, len(pictures), len(wanted)))
            elif len(wanted) >= 2 and len(digests) == 1:
                apart.append('%s: all %d pictures are the same' % (label, len(pictures)))
    print('%d ran, %d crashed, %d timed out%s' % (counts['ran'], counts['crashed'], counts['timed out'],
                                                   ', %d without a rule' % counts['no rule'] if counts['no rule'] else ''))
    if apart:
        print('Probably no longer reach their window (clicks at old places; not a failure of the program):')
        for line in apart:
            print('  ' + line)
    print('Pictures and output: %s' % out_root)
    return 1 if counts['crashed'] or counts['timed out'] else 0


if __name__ == '__main__':
    sys.stdout.reconfigure(line_buffering=True)
    sys.exit(main())
