#!/usr/bin/env python3
"""Lists the interface texts that have no translation yet.

Every text the user sees is written in the sources as TR("English text") (or ui::T("...")). This script collects
them from src/app and src/ui and compares them with the keys of src/ui/lang/<code>.txt.

    python tools/dev/i18n_check.py            report for every language file
    python tools/dev/i18n_check.py --missing ru   print the missing keys as "key = " lines, ready to translate
    python tools/dev/i18n_check.py --missing ru --only inspector,batch   only the keys of source files with these parts in their path

Besides TR("...") the script reads the English sentences that core hands over with codes (changes of fit and of the
transforms, results of the batch runner, names of voice parameters): see CORE_PATTERNS.

Exit status 1 when a language misses keys, so that a release can insist on complete translations.
"""
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
CALL = re.compile(r'\b(?:TR|T|TC|WindowTitle)\(\s*"((?:[^"\\]|\\.)*)"')
STR = r'"((?:[^"\\]|\\.)*)"'
# Sentences the core hands to the interface with English keys (core cannot call TR). Each pattern captures the sentence;
# the interface looks them up with ui::T at run time, so they belong in the language files like every other text.
CORE_FILES = ('src/core/batch.cpp', 'src/core/convert', 'src/core/model/voice.cpp')
CORE_PATTERNS = (
    re.compile(r'\b(?:change|add)\(\s*(?:ctx\s*,\s*)?"[a-z0-9_.]+"\s*,\s*' + STR),                 # a Change: code, sentence
    re.compile(r'\b(?:skip|fail)\(\s*r\s*,\s*"[a-z0-9_.]+"\s*,\s*' + STR),                        # a result of the batch runner
    re.compile(r'\.message = ' + STR),
    re.compile(r'\{P::\w+,\s*G::\w+,\s*"[^"]*",\s*' + STR),                                         # the name of a voice parameter
)


def unescape_c(s):
    return bytes(s, 'utf-8').decode('unicode_escape').encode('latin-1').decode('utf-8')


PLURAL = re.compile(r'\{\d*#[^{}|]*(?:\|[^{}|]*)+\}')
CORE_STRING = re.compile(r'"((?:[^"\\]|\\.)*)"')


def core_plural_keys(keys):
    """The sentences of src/core that count something: those with plural groups need a translation like the interface's."""
    for folder, _, files in os.walk(os.path.join(ROOT, 'src', 'core')):
        for name in files:
            if not name.endswith('.cpp'):
                continue
            path = os.path.join(folder, name)
            for m in CORE_STRING.finditer(open(path, encoding='utf-8').read()):
                if PLURAL.search(m.group(1)):
                    keys.setdefault(unescape_c(m.group(1)), []).append(os.path.relpath(path, ROOT).replace('\\', '/'))


def plural_problems(path):
    """Translations whose plural groups do not fit: another set of placeholders than the key, or too few forms for Russian."""
    problems = []
    for line in open(path, encoding='utf-8'):
        if line.lstrip().startswith(('#', '@')) or '=' not in line:
            continue
        key, _, value = line.rstrip('\n').partition(' = ')
        if not PLURAL.search(key) and not PLURAL.search(value):
            continue
        marks = lambda s: sorted(set(re.findall(r'\{(\d*)#', s)))
        if marks(key) != marks(value):
            problems.append('plural groups differ from the key: ' + key)
        if os.path.basename(path) == 'ru.txt':
            for group in PLURAL.findall(value):
                if group.count('|') != 2:
                    problems.append('Russian needs three forms (one|few|many) in ' + group)
    return problems


def source_keys():
    keys = {}
    for sub in ('src/app', 'src/ui'):
        for folder, _, files in os.walk(os.path.join(ROOT, sub)):
            for name in files:
                if not name.endswith(('.cpp', '.h')):
                    continue
                path = os.path.join(folder, name)
                text = open(path, encoding='utf-8').read()
                for m in CALL.finditer(text):
                    key = unescape_c(m.group(1))
                    if key:
                        keys.setdefault(key, []).append(os.path.relpath(path, ROOT).replace('\\', '/'))
    for entry in CORE_FILES:
        full = os.path.join(ROOT, entry)
        paths = []
        if os.path.isdir(full):
            paths = [os.path.join(full, n) for n in sorted(os.listdir(full)) if n.endswith('.cpp')]
        elif os.path.exists(full):
            paths = [full]
        for path in paths:
            text = open(path, encoding='utf-8').read()
            for pattern in CORE_PATTERNS:
                for m in pattern.finditer(text):
                    key = unescape_c(m.group(1))
                    if key:
                        keys.setdefault(key, []).append(os.path.relpath(path, ROOT).replace('\\', '/'))
    core_plural_keys(keys)
    return keys


def escape_key(key):
    out = key.replace('\\', '\\\\').replace('=', '\\=').replace('\n', '\\n').replace('\t', '\\t')
    if out[:1] in '#@':
        out = '\\' + out
    if out[:1] == ' ':
        out = '\\s' + out[1:]
    if out[-1:] == ' ':
        out = out[:-1] + '\\s'
    return out


def lang_keys(path):
    keys = set()
    for line in open(path, encoding='utf-8'):
        line = line.rstrip('\n')
        if not line.strip() or line.lstrip().startswith(('#', '@')):
            continue
        # the first unescaped '=' ends the key
        i, key = 0, []
        while i < len(line):
            c = line[i]
            if c == '\\' and i + 1 < len(line):
                n = line[i + 1]
                key.append({'n': '\n', 't': '\t', 's': '\x01'}.get(n, n))
                i += 2
                continue
            if c == '=':
                break
            key.append(c)
            i += 1
        k = ''.join(key).strip(' ').replace('\x01', ' ')
        if k and i < len(line) and line[i + 1:].strip():
            keys.add(k)
    return keys


def main():
    keys = source_keys()
    lang_dir = os.path.join(ROOT, 'src', 'ui', 'lang')
    want = sys.argv[2] if len(sys.argv) > 2 and sys.argv[1] == '--missing' else None
    # --only a,b keeps the keys whose source file path contains one of the parts (to work on one window at a time)
    only = sys.argv[sys.argv.index('--only') + 1].split(',') if '--only' in sys.argv else None
    if only:
        keys = {k: f for k, f in keys.items() if any(part in path for path in f for part in only)}
    bad = False
    for name in sorted(os.listdir(lang_dir)):
        if not name.endswith('.txt'):
            continue
        code = name[:-4]
        have = lang_keys(os.path.join(lang_dir, name))
        missing = sorted(k for k in keys if k not in have)
        unused = sorted(k for k in have if k not in keys)
        if want == code:
            for k in missing:
                print('%s = ' % escape_key(k))
            continue
        if want is None:
            print('%s: %d texts in the sources, %d translated, %d missing, %d no longer used' % (code, len(keys), len(keys) - len(missing), len(missing), len(unused)))
            for k in missing[:15]:
                print('  missing: %s   (%s)' % (k, keys[k][0]))
            if len(missing) > 15:
                print('  ... and %d more' % (len(missing) - 15))
        wrong = plural_problems(os.path.join(lang_dir, name))
        if want is None:
            for w in wrong[:15]:
                print('  plural problem: %s' % w)
        bad = bad or bool(missing) or bool(wrong)
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main())
