#!/usr/bin/env python3
"""Writes the heavy tune that docs/research/psmplay.md 6.8 compares PsmPlayer 5.5 and Edifon on.

    python3 tools/dev/heavy_midi.py heavy.mid
    edifon-cli optimize heavy.mid heavy.mmf --chip ma2

34 seconds, 11 channels, 1,648 notes: a lead doubled an octave above, bass, three pads of six notes, arpeggios, chords,
drums, and 96 steps of bend, expression and volume a bar. The same file every time.
"""
import random
import struct
import sys

CHORDS = [[48, 52, 55, 60, 64, 67], [45, 48, 52, 57, 60, 64], [41, 45, 48, 53, 57, 60], [43, 47, 50, 55, 59, 62]]
PROGRAMS = [80, 81, 33, 89, 48, 25, 49, 11, 29, 61]
VOLUMES = [120, 90, 110, 70, 75, 85, 60, 80, 64, 70]
BAR = 1920


def length(n):
    out = [n & 127]
    n >>= 7
    while n:
        out.insert(0, n & 127 | 128)
        n >>= 7
    return bytes(out)


def heavy():
    dice = random.Random(5)
    events = []

    def note(channel, key, tick, lasts, velocity):
        events.append((tick, bytes([0x90 | channel, key, velocity])))
        events.append((tick + lasts, bytes([0x80 | channel, key, 0])))

    for i, program in enumerate(PROGRAMS):
        channel = i if i < 9 else 10
        events.append((0, bytes([0xC0 | channel, program])))
        events.append((0, bytes([0xB0 | channel, 7, VOLUMES[i]])))
    for bar in range(16):
        t = bar * BAR
        chord = CHORDS[bar % 4]
        for i in range(8):
            key = chord[3 + (i * 2 + bar) % 3] + 12
            note(0, key, t + i * 240, 230, 110)
            note(1, key + 12, t + i * 240 + 3, 200, 80)
        for i in range(4):
            note(2, chord[0] - 12, t + i * 480, 460, 105)
        for key in chord:
            note(3, key, t, 1900, 60)
            note(4, key + 12, t + 5, 1890, 64)
            note(6, key + 24, t + 9, 1880, 50)
        for i in range(16):
            note(5, chord[i % 6] + 12, t + i * 120, 360, 75)
        for i in range(8):
            note(7, chord[(i * 5) % 6] + 24, t + i * 240 + 120, 480, 70)
        for i in range(4):
            for key in chord[:3]:
                note(8, key, t + i * 480, 300, 72)
        for key in chord[2:5]:
            note(10, key, t + 960, 900, 78)
        for i in range(16):
            note(9, 42 if i % 4 else 46, t + i * 120, 60, 70 + dice.randrange(30))
            if i % 8 == 0:
                note(9, 36, t + i * 120, 100, 120)
            if i % 8 == 4:
                note(9, 38, t + i * 120, 100, 115)
                note(9, 39, t + i * 120, 100, 80)
            if bar % 4 == 3 and i > 11:
                note(9, [50, 48, 47, 45][i - 12], t + i * 120, 100, 105)
        note(9, 49 if bar % 4 == 0 else 51, t, 400, 100)
        note(9, 54, t + 240, 60, 60)
        note(9, 70, t + 720, 60, 60)
        for i in range(96):
            bend = 8192 + int(700 * ((i % 12) / 6 - 1))
            events.append((t + i * 20, bytes([0xE0, bend & 127, bend >> 7])))
            events.append((t + i * 20, bytes([0xB3, 11, 60 + abs(48 - i)])))
            events.append((t + i * 20, bytes([0xB4, 7, 40 + i // 2])))
    return events


def main():
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    events = [(0, b'\xff\x51\x03\x07\xa1\x20')] + heavy()
    track, now = b'', 0
    for tick, data in sorted(events, key=lambda e: e[0]):  # a stable sort: the order inside a tick stays
        track += length(tick - now) + data
        now = tick
    track += b'\x00\xff\x2f\x00'
    with open(sys.argv[1], 'wb') as out:
        out.write(b'MThd' + struct.pack('>IHHH', 6, 0, 1, 480) + b'MTrk' + struct.pack('>I', len(track)) + track)


main()
