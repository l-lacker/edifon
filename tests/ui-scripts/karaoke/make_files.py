import struct, sys
def vlq(n):
    b = [n & 0x7F]; n >>= 7
    while n: b.insert(0, (n & 0x7F) | 0x80); n >>= 7
    return bytes(b)
def track(events):
    events = sorted(events, key=lambda e: e[0])
    out = b''; t = 0
    for tick, data in events:
        out += vlq(tick - t) + data; t = tick
    out += vlq(0) + b'\xff\x2f\x00'
    return b'MTrk' + struct.pack('>I', len(out)) + out
def meta(t, data): return b'\xff' + bytes([t]) + vlq(len(data)) + data
def melody(notes, ch=0):
    ev = []
    for tick, key, length in notes:
        ev.append((tick, bytes([0x90 | ch, key, 100])))
        ev.append((tick + length - 10, bytes([0x80 | ch, key, 64])))
    return ev
def smf(fmt, tracks, extra=b''):
    return b'MThd' + struct.pack('>IHHH', 6, fmt, len(tracks), 480) + b''.join(tracks) + extra
Q = 480
# Twinkle twinkle as a KAR file (Latin), words in a "Words" track
tw = [('Twin',60),('kle ',60),('twin',67),('kle ',67),('lit',69),('tle ',69),('star',67),
      ('/How ',65),('I ',65),('won',64),('der ',64),('what ',62),('you ',62),('are',60),
      ('\\Up ',67),('a',67),('bove ',65),('the ',65),('world ',64),('so ',64),('high',62),
      ('/Like ',67),('a ',67),('dia',65),('mond ',65),('in ',64),('the ',64),('sky',62)]
notes = []; words = [(0, meta(3, b'Words')), (0, meta(1, b'@KMIDI KARAOKE FILE')), (0, meta(1, b'@LENGL')), (0, meta(1, b'@TTwinkle'))]
t = Q * 2
for i, (w, k) in enumerate(tw):
    length = Q * 2 if w.endswith(('star','are','high','sky')) else Q
    notes.append((t, k, length)); words.append((t, meta(1, w.encode('latin-1')))); t += length
head = [(0, meta(0x51, struct.pack('>I', 500000)[1:])), (0, bytes([0xC0, 73]))]
open(sys.argv[1] + '/twinkle.kar', 'wb').write(smf(1, [track(head + melody(notes)), track(words)]))
# The same tune with XF lyrics in Japanese (Shift-JIS) in an XFKM chunk
ja = ['きら','きら','ひか','る/','お','そら','の','ほし','よ']
ev = []; t = Q * 2; notes = []
keys = [60,67,69,67,65,64,62,62,60]
xf = [(0, meta(7, b'$Lyrc:1:240:JP'))]
for i, w in enumerate(ja):
    notes.append((t, keys[i], Q)); xf.append((t, meta(5, w.encode('shift_jis')))); t += Q
xfkm = track(xf); xfkm = b'XFKM' + xfkm[4:]
open(sys.argv[1] + '/kirakira-xf.mid', 'wb').write(smf(0, [track(head + melody(notes))], xfkm))
# A KAR in Cyrillic (Windows-1251), which no file names
ru = [('Ма',60),('лень',60),('кой ',67),('ё',67),('лоч',69),('ке/',69),('Хо',67),('лод',65),('но ',65),('зи',64),('мой',62)]
t = Q * 2; notes = []; words = [(0, meta(3, b'Words')), (0, meta(1, b'@KMIDI KARAOKE FILE'))]
for w, k in ru:
    notes.append((t, k, Q)); words.append((t, meta(1, w.encode('cp1251')))); t += Q
open(sys.argv[1] + '/yolochka-1251.kar', 'wb').write(smf(1, [track(head + melody(notes)), track(words)]))
