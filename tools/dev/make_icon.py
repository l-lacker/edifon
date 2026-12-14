"""Draws Edifon's application icon and writes src/app/edifon.ico.

The mark: a slate key, like a key of a handset or a raised button of the program, with a lit amber note on it.
Every size is drawn on its own (eight times larger, then scaled down), so that the small ones stay sharp. Sizes up
to 64 are stored as bitmaps, which Windows XP reads; 256 as PNG, as Vista and later expect.

    py tools/dev/make_icon.py [out.ico] [preview.png]

Needs Pillow. The same mark is drawn in code for the title bar and the About box (ui::drawAppMark).
"""
import io
import struct
import sys

from PIL import Image, ImageDraw, ImageFilter

SIZES = [16, 20, 24, 32, 48, 64, 256]
SLATE_TOP = (0x5d, 0x69, 0x72)
SLATE_BOTTOM = (0x2b, 0x31, 0x36)
OUTLINE = (0x15, 0x18, 0x1a)
AMBER = (0xe9, 0xa2, 0x3b)
AMBER_LIGHT = (0xff, 0xd0, 0x7a)
AMBER_DARK = (0x8a, 0x5c, 0x1c)


def draw(size):
    k = 8
    s = size * k
    u = s / 16.0  # one unit of the 16 unit design

    def box(x0, y0, x1, y1):
        return [x0 * u, y0 * u, x1 * u, y1 * u]

    im = Image.new("RGBA", (s, s), (0, 0, 0, 0))
    # the key: an outline, a face shaded from top to bottom, a light line under its top edge
    mask = Image.new("L", (s, s), 0)
    ImageDraw.Draw(mask).rounded_rectangle(box(0.5, 0.5, 15.5, 15.5), radius=3.4 * u, fill=255)
    outline = Image.new("RGBA", (s, s), OUTLINE + (255,))
    im.paste(outline, (0, 0), mask)
    face = Image.new("RGBA", (s, s))
    fd = ImageDraw.Draw(face)
    for y in range(s):
        t = y / (s - 1)
        c = tuple(int(SLATE_TOP[i] + (SLATE_BOTTOM[i] - SLATE_TOP[i]) * t) for i in range(3))
        fd.line([(0, y), (s, y)], fill=c + (255,))
    # the outline is one pixel of the finished size at 16, a few at 256
    rim = max(1.0, round(size / 40.0)) * k
    inner = Image.new("L", (s, s), 0)
    ImageDraw.Draw(inner).rounded_rectangle([0.5 * u + rim, 0.5 * u + rim, 15.5 * u - rim, 15.5 * u - rim], radius=3.4 * u - rim, fill=255)
    im.paste(face, (0, 0), inner)
    # light catches the upper lip: a soft band fading downwards, inside the face
    band = Image.new("L", (s, s), 0)
    bd = ImageDraw.Draw(band)
    top = int(0.5 * u + rim)
    depth = max(k, int(2.2 * u))
    for i in range(depth):
        bd.line([(0, top + i), (s, top + i)], fill=int(70 * (1.0 - i / depth) ** 2))
    band = Image.composite(band, Image.new("L", (s, s), 0), inner)
    im.paste(Image.new("RGBA", (s, s), (255, 255, 255, 255)), (0, 0), band)

    # the note: head, stem and flag, with a soft glow under it
    note = Image.new("L", (s, s), 0)
    nd = ImageDraw.Draw(note)
    head = Image.new("L", (s, s), 0)
    ImageDraw.Draw(head).ellipse(box(3.4, 9.3, 8.4, 13.1), fill=255)
    head = head.rotate(22, center=(5.9 * u, 11.2 * u), resample=Image.BICUBIC)
    note.paste(255, (0, 0), head)
    nd.rectangle(box(7.15, 3.0, 8.45, 11.4), fill=255)
    nd.polygon([(7.2 * u, 3.0 * u), (8.45 * u, 3.0 * u), (12.6 * u, 6.0 * u), (12.3 * u, 8.6 * u), (8.45 * u, 6.2 * u)], fill=255)
    glow = note.filter(ImageFilter.GaussianBlur(1.1 * u))
    im.paste(Image.new("RGBA", (s, s), AMBER + (255,)), (0, 0), glow.point(lambda v: int(v * 0.45)))
    edge = note.filter(ImageFilter.MaxFilter(3 if size < 32 else 5))
    im.paste(Image.new("RGBA", (s, s), AMBER_DARK + (255,)), (0, 0), edge)
    lit = Image.new("RGBA", (s, s))
    ld = ImageDraw.Draw(lit)
    for y in range(s):
        t = y / (s - 1)
        c = tuple(int(AMBER_LIGHT[i] + (AMBER[i] - AMBER_LIGHT[i]) * min(1.0, t * 1.6)) for i in range(3))
        ld.line([(0, y), (s, y)], fill=c + (255,))
    im.paste(lit, (0, 0), note)
    # nothing outside the key
    im.putalpha(Image.composite(im.getchannel("A"), Image.new("L", (s, s), 0), mask))
    return im.resize((size, size), Image.LANCZOS)


def bitmap_entry(im):
    w, h = im.size
    px = im.load()
    rows = []
    for y in range(h - 1, -1, -1):  # bottom up
        row = bytearray()
        for x in range(w):
            r, g, b, a = px[x, y]
            row += bytes((b, g, r, a))
        rows.append(bytes(row))
    mask_row = ((w + 31) // 32) * 4
    header = struct.pack("<IiiHHIIiiII", 40, w, h * 2, 1, 32, 0, 0, 0, 0, 0, 0)
    return header + b"".join(rows) + bytes(mask_row * h)


def png_entry(im):
    b = io.BytesIO()
    im.save(b, format="PNG")
    return b.getvalue()


def write_ico(path, images):
    entries = [(im, png_entry(im) if im.size[0] >= 256 else bitmap_entry(im)) for im in images]
    out = bytearray(struct.pack("<HHH", 0, 1, len(entries)))
    offset = 6 + 16 * len(entries)
    for im, data in entries:
        w = im.size[0]
        out += struct.pack("<BBBBHHII", w % 256, w % 256, 0, 0, 1, 32, len(data), offset)
        offset += len(data)
    for _, data in entries:
        out += data
    with open(path, "wb") as f:
        f.write(out)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "src/app/edifon.ico"
    images = [draw(s) for s in SIZES]
    write_ico(out, images)
    if len(sys.argv) > 2:
        sheet = Image.new("RGBA", (sum(s for s in SIZES) + 10 * len(SIZES) + 10, 276), (0x28, 0x2e, 0x32, 255))
        x = 10
        for im in images:
            sheet.paste(im, (x, 10), im)
            x += im.size[0] + 10
        light = Image.new("RGBA", sheet.size, (0xc6, 0xcb, 0xd0, 255))
        x = 10
        for im in images[:5]:
            light.paste(im, (x, 200), im)
            x += im.size[0] + 10
        both = Image.new("RGBA", (sheet.size[0], sheet.size[1] * 2))
        both.paste(sheet, (0, 0))
        both.paste(light, (0, sheet.size[1]))
        both.save(sys.argv[2])


if __name__ == "__main__":
    main()
