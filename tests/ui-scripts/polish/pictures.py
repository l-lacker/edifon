"""Takes the polish set of pictures of the whole interface: every window alone and the default layout, empty and
with the demo tune and a MIDI file, the five themes, four interface scales, three window sizes, Russian, a hover,
a menu and the dialogs. Run it after a change and compare the folder with the one before.

    py tests/ui-scripts/polish/pictures.py build/msvc-x86-debug/bin/edifon.exe <folder> [--software] [part of a name ...]

Every run is hidden. With --software the pictures are drawn by the software renderer (src/app/soft_render.h) instead of Direct3D:
needed in a locked or disconnected session, where Direct3D gives no device (a run falls back to it by itself then, with a note on
standard error). The names of the pictures say what they show: <situation>-<theme>-<scale>-<size>.png.
"""
import os
import subprocess
import sys

MIDI = r"D:\GitHub\mmf_web_player\Yamaha SMAF demo ringtones\Software\SMAF Sound Decorator\MA-3_MA-5\SMF\BluesyPosition.mid"
WINDOWS = ["browser", "channels", "pianoroll", "playlist", "voice", "song", "events", "problems", "inspector", "help", "gallery",
           "speech", "samples", "pictures"]
DIALOGS = ["about", "settings", "export"]


def situations():
    """(name, arguments, script lines before the picture, frame of the picture)"""
    s = []
    def add(name, args, lines=None, at=10, theme="slate", scale="1", size="1280x800"):
        s.append(("%s-%s-%s-%s" % (name, theme, scale, size), args + ["--theme", theme, "--scale", scale, "--size", size], lines or [], at))
    add("start", [])
    add("start", [], theme="silver")
    for theme in ["slate", "carbon", "graphite", "olive", "silver"]:
        add("demo", ["--demo"], theme=theme)
    for scale, size in [("0.8", "1400x860"), ("1.5", "1400x860"), ("2", "1920x1080")]:
        add("demo", ["--demo"], scale=scale, size=size)
    for size in ["1024x700", "1400x860", "1920x1080"]:
        add("demo", ["--demo"], size=size)
    if os.path.exists(MIDI):
        add("midi", [MIDI], at=20)
    add("demo-ru", ["--demo", "--lang", "ru"])
    add("demo-ru", ["--demo", "--lang", "ru"], size="1024x700")
    for w in WINDOWS:
        add("window-" + w, ["--demo", "--windows", w])
        add("window-" + w, ["--demo", "--windows", w], theme="silver")
        add("empty-" + w, ["--new", "--windows", w])
    for d in DIALOGS:
        add("dialog-" + d, ["--demo", "--windows", "channels,pianoroll," + d], at=12)
        add("dialog-" + d, ["--demo", "--windows", "channels,pianoroll," + d], at=12, theme="silver")
    # the same windows and dialogs in Russian: look for words that do not fit a button, cut columns, wrapped captions
    for w in WINDOWS:
        add("ru-window-" + w, ["--demo", "--lang", "ru", "--windows", w])
        add("ru-empty-" + w, ["--new", "--lang", "ru", "--windows", w])
    for d in DIALOGS:
        add("ru-dialog-" + d, ["--demo", "--lang", "ru", "--windows", "channels,pianoroll," + d], at=12)
    # a hover on the play button: the tooltip comes after a moment
    add("hover-play", ["--demo"], ["3 move 179 50"], at=80)
    # the View menu open
    add("menu-view", ["--demo"], ["3 move 108 14", "4 click", "8 move 140 90"], at=14)
    return s


def main():
    exe, out = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    flags = [a for a in sys.argv[3:] if a.startswith("--")]
    only = [a for a in sys.argv[3:] if not a.startswith("--")]
    extra = ["--software"] if "--software" in flags else []
    os.makedirs(os.path.join(out, "scripts"), exist_ok=True)
    failed = 0
    for name, args, lines, at in situations():
        if only and not any(o in name for o in only):
            continue
        script = os.path.join(out, "scripts", name + ".txt")
        picture = os.path.join(out, name + ".png")
        with open(script, "w", encoding="utf-8") as f:
            for line in lines:
                f.write(line + "\n")
            f.write("%d shot %s\n%d quit\n" % (at, picture, at + 1))
        r = subprocess.run([exe, "--hidden", "--script", script] + args, capture_output=True, text=True, timeout=120)
        if r.returncode != 0 or not os.path.exists(picture):
            failed += 1
            print("FAILED", name, r.returncode, r.stderr[-400:])
        else:
            print(name)
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
