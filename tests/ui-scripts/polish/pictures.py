"""Takes the polish set of pictures of the whole interface: every window and dialog, empty and with a tune, in two
themes, at three interface scales, two window sizes, English and Russian. Run it after a change and compare the
folder with the one before.

    py tests/ui-scripts/polish/pictures.py build/msvc-x86-debug/bin/edifon.exe <folder> [--software] [--quick] [part of a name ...]

Every run is hidden; with --software the software renderer draws (a locked session falls back to it by itself). --quick
takes slate at 100 % in 1280x800 only, in both languages. The names say what a picture shows:
<view>-<theme>-<scale>-<size>-<language>.png. Controls are clicked by their labels (click-item, see src/app/main.cpp),
so the set survives rows added to the interface.
"""
import os
import subprocess
import sys

CORPUS = r"D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones"
SMF = r"D:\GitHub\edifon-ref\installed\SMAF Sound Decorator\SSD-MAC-121-e\SSD-MAC-121-e\SSD-MAC-121-e\Sample"
MIDI = os.path.join(SMF, "MA-3_MA-5", "SMF", "BluesyPosition.mid")
SOUND = os.path.join(CORPUS, "GuitarMan.mp3")
RINGTONE = os.path.join(CORPUS, "GuitarMan.mmf")


def views():
    """(name, arguments, environment, script lines before the picture, frame of the picture)"""
    v = []
    def add(name, args, env=None, lines=None, at=12):
        v.append((name, args, env or {}, lines or [], at))
    # the start page: first start, a second start with recent files, a recovery copy left over
    add("start", [])
    add("start-recent", [], {"EDIFON_RECENT_DEMO": "|".join([RINGTONE, MIDI, os.path.join(CORPUS, "Carousel.mmf"), r"C:\Users\me\Documents\Edifon\My first tune.edifon"])})
    add("start-recovery", [], {"EDIFON_RECOVERY_DEMO": "1"})
    add("demo", ["--demo"])
    add("ringtone", [RINGTONE], at=20)
    for w in ["browser", "channels", "pianoroll", "playlist", "voice", "song", "events", "problems", "inspector", "help",
              "speech", "samples", "pictures", "history"]:
        add("window-" + w, ["--demo", "--windows", w])
        add("empty-" + w, ["--new", "--windows", w])
    add("browser-voices", ["--demo", "--windows", "browser"], lines=["10 click-item Voices"], at=24)
    add("browser-player", ["--demo", "--windows", "browser,channels"], {"EDIFON_BROWSER_FOLDERS": CORPUS},
        lines=["30 click-item search", "34 text GuitarMan", "44 click-item GuitarMan.mmf"], at=84)
    add("voice-ma7", ["--demo", "--windows", "voice,channels"], {"EDIFON_VOICE_TUNE": "ma7"})
    add("voice-drums", ["--demo", "--windows", "voice,channels"], {"EDIFON_VOICE_TUNE": "ma5:9"})
    add("firststeps", ["--new"], at=20)
    # dialogs
    for d in ["about", "settings", "batch", "enginesetup", "tempo", "tunetools", "patternize"]:
        env = {}
        if d == "tunetools":
            env = {"EDIFON_TUNETOOLS_DEMO": "1"}
        if d == "patternize":
            env = {"EDIFON_PATTERNIZE_DEMO": "1"}
        add("dialog-" + d, ["--demo", "--windows", "channels,pianoroll," + d], env, at=30 if d == "enginesetup" else 14)
    add("dialog-settings-engines", ["--demo", "--windows", "channels,pianoroll,settings"], lines=["10 click-item Engines"], at=20)
    add("dialog-export-ringtone", ["--demo", "--windows", "channels,pianoroll,export"], at=14)
    add("dialog-export-midi", ["--demo", "--windows", "channels,pianoroll,export"], lines=["10 click-item MIDI file"], at=20)
    add("dialog-export-sound", ["--demo", "--windows", "channels,pianoroll,export"], lines=["10 click-item Sound (WAV)"], at=20)
    add("dialog-soundtune", [], {"EDIFON_SOUNDTUNE_DEMO": SOUND}, at=40)
    add("dialog-midiimport", [], {"EDIFON_IMPORT_DEMO": MIDI}, at=20)
    add("dialog-chipchange", ["--demo", "--windows", "channels,pianoroll"], lines=["10 click-item chip", "20 click-item MA-2"], at=32)
    add("notice-ringtone", ["--demo"], {"EDIFON_NOTICE_DEMO": "1"}, at=14)
    add("menu-view", ["--demo"], lines=["8 click-item View"], at=16)
    return v


def matrix(quick):
    themes = ["slate"] if quick else ["slate", "silver"]
    scales = ["1"] if quick else ["1", "1.25", "1.5"]
    sizes = ["1280x800"] if quick else ["1280x800", "1024x720"]
    for theme in themes:
        for scale in scales:
            for size in sizes:
                for lang in ["en", "ru"]:
                    yield theme, scale, size, lang


def main():
    exe, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    flags = [a for a in sys.argv[3:] if a.startswith("--")]
    only = [a for a in sys.argv[3:] if not a.startswith("--")]
    extra = ["--software"] if "--software" in flags else []
    os.makedirs(os.path.join(out, "scripts"), exist_ok=True)
    failed = 0
    for name, args, env, lines, at in views():
        for theme, scale, size, lang in matrix("--quick" in flags):
            full = "%s-%s-%s-%s-%s" % (name, theme, scale, size, lang)
            if only and not any(o in full for o in only):
                continue
            script = os.path.join(out, "scripts", full + ".txt")
            picture = os.path.join(out, full + ".png")
            with open(script, "w", encoding="utf-8") as f:
                for line in lines:
                    f.write(line + "\n")
                f.write("%d shot %s\n%d quit\n" % (at, picture, at + 1))
            e = dict(os.environ)
            e.update(env)
            r = subprocess.run([exe, "--hidden", "--script", script, "--theme", theme, "--scale", scale, "--size", size, "--lang", lang] + extra + args,
                               capture_output=True, text=True, timeout=120, env=e)
            if r.returncode != 0 or not os.path.exists(picture):
                failed += 1
                print("FAILED", full, r.returncode, r.stderr[-400:])
            else:
                if "no item" in r.stderr:
                    print("MISSED", full, r.stderr.strip()[-200:])
                print(full)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
