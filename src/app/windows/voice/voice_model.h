// The Voice window's arithmetic, without Dear ImGui so that tests/app/test_voice_model.cpp checks it: the envelope
// curve drawn from an operator's rates and levels and the parameters back from a dragged point, the layout of the
// algorithm pictures, the operator wave shapes, the computer keys of the keyboard, and the search of the chooser.
//
// Header only: the application is not a library the tests could link, and these are small.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#include "core/model/song.h"
#include "core/model/voice.h"

namespace edifon::app::voiceui {

// --- the envelope -------------------------------------------------------------------------------------------------
//
// The picture is not a measurement of the chip's timing: it shows the shape the parameters give. Time runs from 0 to
// 1 across the picture: the attack takes up to 0.2 (none at the fastest rate, 15, or 31 on MA-7), the decay up to
// 0.25 (rate 0: no decay), the key is held until 0.6 whatever the rates, and the release takes 0.02 (the fastest
// rate) to 0.4 (rate 1); rate 0 releases never. Levels run from 0 to 1: the peak is the operator's level (TL 0 is 1, TL 63 is 0), the sustain level SL is a
// fifteenth of it per step lower, and the sustain rate SR takes the level down by a fifteenth per step while the key
// is held. Linear steps keep every point draggable back to the parameter it came from.

const float kAttackSpan = 0.2f;
const float kDecaySpan = 0.25f;
const float kKeyOff = 0.6f;
const float kReleaseMin = 0.02f;
const float kReleaseSpan = 0.38f;

struct EnvParams {
    int ar = 15, dr = 0, sr = 0, rr = 8, sl = 0, tl = 0;
    int rateMax = 15;   // the fastest rate: 15, or 31 for MA-7's 5-bit rates
    bool hasSr = true;  // MA-1 and MA-2 have no SR; EGT says whether the tone holds or dies away instead
    bool egt = true;
};

struct EnvPoint {
    float x = 0, y = 0;
};

// The handles of the curve that can be dragged.
enum EnvHandle { EnvStart = 0, EnvPeak = 1, EnvDecayEnd = 2, EnvSustainEnd = 3, EnvReleaseEnd = 4 };

struct EnvShape {
    EnvPoint p[5];  // start, peak, end of decay, key-off, end of release
    bool silent = false;  // AR 0: the operator never sounds
};

inline int clampInt(int v, int lo, int hi) {
    return v < lo ? lo : (v > hi ? hi : v);
}

inline int roundInt(float v) {
    return (int)std::floor(v + 0.5f);
}

inline float peakLevel(int tl) {
    return (float)(63 - clampInt(tl, 0, 63)) / 63.0f;
}

// How far a rate's part of the picture reaches: the whole span at rate 1 (or 0), none at the fastest rate.
inline float rateSpan(int rate, int rateMax, float span) {
    const int top = rateMax > 1 ? rateMax : 1;
    return (float)(top - clampInt(rate, 0, top)) / (float)top * span;
}

inline int rateFromSpan(float d, int rateMax, float span, int lowest) {
    return clampInt(roundInt((float)rateMax - d / span * (float)rateMax), lowest, rateMax);
}

inline EnvShape envelopeShape(const EnvParams& e) {
    EnvShape s;
    const int top = e.rateMax;
    s.silent = e.ar <= 0;
    const float a = peakLevel(e.tl);
    const float xa = rateSpan(e.ar, top, kAttackSpan);
    s.p[0] = {0.0f, 0.0f};
    s.p[1] = {xa, a};
    if (e.dr <= 0) {
        // no decay: the level stays at the peak, never reaches the sustain level, and the sustain rate never acts
        s.p[2] = {kKeyOff, a};
        s.p[3] = {kKeyOff, a};
    } else {
        const float xd = rateSpan(clampInt(e.dr, 1, top), top, kDecaySpan);
        const float level = a * (1.0f - (float)clampInt(e.sl, 0, 15) / 15.0f);
        s.p[2] = {xa + xd, level};
        float drop = 0.0f;
        if (e.hasSr) drop = (float)clampInt(e.sr, 0, top) / (float)top;
        else if (!e.egt) drop = (float)clampInt(e.rr, 0, top) / (float)top;  // a decaying tone falls on while held
        s.p[3] = {kKeyOff, level * (1.0f - drop)};
    }
    if (e.rr <= 0) s.p[4] = {1.0f, s.p[3].y};
    else s.p[4] = {kKeyOff + kReleaseMin + rateSpan(clampInt(e.rr, 1, top), top, kReleaseSpan), 0.0f};
    return s;
}

// Which handles move anything: the sustain end only when SR exists and the decay reaches the sustain level.
inline bool handleDraggable(const EnvParams& e, int handle) {
    if (handle == EnvPeak || handle == EnvDecayEnd || handle == EnvReleaseEnd) return true;
    if (handle == EnvSustainEnd) return e.hasSr && e.dr > 0;
    return false;
}

// The parameters after a handle was dragged to (x, y), in the units of the picture. Only what the handle stands
// for changes: the peak is AR (across) and TL (up), the end of the decay DR and SL, the key-off point SR, the end
// of the release RR.
inline EnvParams dragEnvelope(const EnvParams& e, int handle, float x, float y) {
    EnvParams r = e;
    const int top = e.rateMax;
    const float a = peakLevel(e.tl);
    switch (handle) {
        case EnvPeak:
            r.ar = rateFromSpan(x, top, kAttackSpan, 0);
            r.tl = clampInt(roundInt((1.0f - y) * 63.0f), 0, 63);
            break;
        case EnvDecayEnd: {
            const float xa = rateSpan(e.ar, top, kAttackSpan);
            const float d = x - xa;
            if (d > kDecaySpan + 0.03f) r.dr = 0;
            else r.dr = rateFromSpan(d, top, kDecaySpan, 1);
            if (a > 0.0f && (r.dr > 0 || e.dr > 0)) r.sl = clampInt(roundInt((1.0f - y / a) * 15.0f), 0, 15);
            break;
        }
        case EnvSustainEnd: {
            if (!handleDraggable(e, handle)) break;
            const float level = a * (1.0f - (float)clampInt(e.sl, 0, 15) / 15.0f);
            if (level > 0.0f) r.sr = clampInt(roundInt((1.0f - y / level) * (float)top), 0, top);
            break;
        }
        case EnvReleaseEnd:
            if (x >= 0.995f) r.rr = 0;
            else r.rr = rateFromSpan(x - kKeyOff - kReleaseMin, top, kReleaseSpan, 1);
            break;
        default:
            break;
    }
    return r;
}

// The undo label of a handle's drag, naming what it changes.
inline const char* handleLabel(int handle) {
    switch (handle) {
        case EnvPeak: return "Change attack rate and level";
        case EnvDecayEnd: return "Change decay rate and sustain level";
        case EnvSustainEnd: return "Change sustain rate";
        case EnvReleaseEnd: return "Change release rate";
        default: return "Change envelope";
    }
}

// --- the filter's and the pitch's envelopes -----------------------------------------------------------------------
//
// MA-7 (and the MA-5 AL block) give the filter's cutoff, and the pitch of a type 07 wave voice, an envelope of five
// levels joined by four rates (docs/spec/smaf-voices.md 3.3.4, 3.3.5): level 0 at key-on, the attack rate to level 1,
// the decay rate to level 2, the sustain rate on to level 3 while the key is held, and after key-off the release
// rate to level 4. As with the operators' envelope the picture shows the shape, not the chip's timing: each rate
// takes up to its span (the whole span at rate 1, none at the fastest), the key is let go at 0.6. A rate of 0 is
// taken as never: the level stays where it is, and the points after it are not reached (drawn hollow, the point of
// the rate 0 itself a little past its span, the release's at the right edge) but can still be dragged.

const float kEgSpan[4] = {0.16f, 0.18f, 0.18f, 0.38f};  // attack, decay, sustain, release
const float kEgNever = 0.025f;  // how far past its span the point of a rate 0 is shown

struct Eg5 {
    int level[5] = {0, 0, 0, 0, 0};
    int rate[4] = {31, 31, 31, 31};
    int levelMin = 0, levelMax = 127;
    int rateMax = 31;
};

// The handles: one per level. Handle 0 moves level 0 only; handles 1 to 4 move their level and the rate before it.
struct Eg5Shape {
    EnvPoint p[5];           // where each level is shown
    bool reached[5] = {true, true, true, true, true};
    EnvPoint curve[7];       // the line drawn: through the reached points, the key-off and the end
    int curveCount = 0;
};

inline float eg5Level(const Eg5& e, int i) {
    const int span = e.levelMax - e.levelMin;
    return span <= 0 ? 0.0f : (float)(clampInt(e.level[i], e.levelMin, e.levelMax) - e.levelMin) / (float)span;
}

inline Eg5Shape eg5Shape(const Eg5& e) {
    Eg5Shape s;
    float x = 0.0f, current = eg5Level(e, 0);
    bool alive = true;
    s.p[0] = {0.0f, current};
    s.curve[s.curveCount++] = s.p[0];
    for (int seg = 0; seg < 3; seg++) {
        const int i = seg + 1;
        const float w = e.rate[seg] <= 0 ? kEgSpan[seg] + kEgNever : rateSpan(e.rate[seg], e.rateMax, kEgSpan[seg]);
        x += w;
        s.p[i] = {x, eg5Level(e, i)};
        if (alive && e.rate[seg] > 0) {
            s.curve[s.curveCount++] = s.p[i];
            current = s.p[i].y;
        } else {
            alive = false;
            s.reached[i] = false;
        }
    }
    s.curve[s.curveCount++] = {kKeyOff, current};
    s.p[4] = {e.rate[3] <= 0 ? 1.0f : kKeyOff + rateSpan(e.rate[3], e.rateMax, kEgSpan[3]), eg5Level(e, 4)};
    if (e.rate[3] > 0) s.curve[s.curveCount++] = s.p[4];
    else {
        s.reached[4] = false;
        s.curve[s.curveCount++] = {1.0f, current};
    }
    return s;
}

// The envelope after handle h was dragged to (x, y), in the units of the picture.
inline Eg5 dragEg5(const Eg5& e, int h, float x, float y) {
    Eg5 r = e;
    if (h < 0 || h > 4) return r;
    const float yy = y < 0.0f ? 0.0f : (y > 1.0f ? 1.0f : y);
    r.level[h] = clampInt(roundInt((float)e.levelMin + yy * (float)(e.levelMax - e.levelMin)), e.levelMin, e.levelMax);
    if (h == 0) return r;
    const Eg5Shape s = eg5Shape(e);
    const int seg = h - 1;
    const float from = h == 4 ? kKeyOff : s.p[h - 1].x;
    const float d = x - from;
    if (h == 4 ? x >= 0.995f : d > kEgSpan[seg] + kEgNever * 0.5f) r.rate[seg] = 0;
    else r.rate[seg] = rateFromSpan(d, e.rateMax, kEgSpan[seg], 1);
    return r;
}

inline bool sameEg5(const Eg5& a, const Eg5& b) {
    for (int i = 0; i < 5; i++)
        if (a.level[i] != b.level[i]) return false;
    for (int i = 0; i < 4; i++)
        if (a.rate[i] != b.rate[i]) return false;
    return true;
}

// --- the algorithms -----------------------------------------------------------------------------------------------
//
// docs/spec/smaf-voices.md 2.1. Boxes sit on a grid of columns (left to right, the way the sound flows) and rows;
// a link with to == 0 goes to the output.

struct AlgBox {
    int op = 1;          // 1..4
    float col = 0, row = 0;
    bool carrier = false;  // its output is heard
    bool feedback = false;
};

struct AlgLink {
    int from = 0, to = 0;  // operator numbers; to 0 = the output
};

struct AlgLayout {
    int ops = 2;
    float cols = 1, rows = 1;
    AlgBox box[4];
    AlgLink link[6];
    int links = 0;
};

inline AlgLayout algorithmLayout(int alg) {
    AlgLayout l;
    auto box = [&](int op, float col, float row, bool carrier, bool fb) {
        AlgBox& b = l.box[op - 1];
        b.op = op;
        b.col = col;
        b.row = row;
        b.carrier = carrier;
        b.feedback = fb;
    };
    auto link = [&](int from, int to) {
        if (l.links < 6) l.link[l.links++] = {from, to};
    };
    switch (alg) {
        case 0:  // 1(FB) -> 2
            l.ops = 2; l.cols = 2; l.rows = 1;
            box(1, 0, 0, false, true); box(2, 1, 0, true, false);
            link(1, 2); link(2, 0);
            break;
        case 1:  // 1(FB) + 2
            l.ops = 2; l.cols = 1; l.rows = 2;
            box(1, 0, 0, true, true); box(2, 0, 1, true, false);
            link(1, 0); link(2, 0);
            break;
        case 2:  // 1(FB) + 2 + 3(FB) + 4
            l.ops = 4; l.cols = 1; l.rows = 4;
            box(1, 0, 0, true, true); box(2, 0, 1, true, false); box(3, 0, 2, true, true); box(4, 0, 3, true, false);
            link(1, 0); link(2, 0); link(3, 0); link(4, 0);
            break;
        case 3:  // (1(FB) + (2 -> 3)) -> 4
            l.ops = 4; l.cols = 3; l.rows = 2;
            box(1, 1, 0, false, true); box(2, 0, 1, false, false); box(3, 1, 1, false, false); box(4, 2, 0.5f, true, false);
            link(1, 4); link(2, 3); link(3, 4); link(4, 0);
            break;
        case 4:  // 1(FB) -> 2 -> 3 -> 4
            l.ops = 4; l.cols = 4; l.rows = 1;
            box(1, 0, 0, false, true); box(2, 1, 0, false, false); box(3, 2, 0, false, false); box(4, 3, 0, true, false);
            link(1, 2); link(2, 3); link(3, 4); link(4, 0);
            break;
        case 5:  // (1(FB) -> 2) + (3(FB) -> 4)
            l.ops = 4; l.cols = 2; l.rows = 2;
            box(1, 0, 0, false, true); box(2, 1, 0, true, false); box(3, 0, 1, false, true); box(4, 1, 1, true, false);
            link(1, 2); link(3, 4); link(2, 0); link(4, 0);
            break;
        case 6:  // 1(FB) + (2 -> 3 -> 4)
            l.ops = 4; l.cols = 3; l.rows = 2;
            box(1, 2, 0, true, true); box(2, 0, 1, false, false); box(3, 1, 1, false, false); box(4, 2, 1, true, false);
            link(2, 3); link(3, 4); link(1, 0); link(4, 0);
            break;
        default:  // 7: 1(FB) + (2 -> 3) + 4
            l.ops = 4; l.cols = 2; l.rows = 3;
            box(1, 1, 0, true, true); box(2, 0, 1, false, false); box(3, 1, 1, true, false); box(4, 1, 2, true, false);
            link(2, 3); link(1, 0); link(3, 0); link(4, 0);
            break;
    }
    return l;
}

// The algorithms a chip offers. MA-2: the six its manual names; Yamaha's MA-2 library uses ALG 0, 1, 4, 5, 6 and 7,
// and the connections are assumed to be those of MA-3 (not compared with the MA-2 manual's pictures).
inline std::vector<int> algorithmsOf(core::Chip chip) {
    if (chip == core::Chip::MA1) return {0};
    if (chip == core::Chip::MA2) return {0, 1, 4, 5, 6, 7};
    return {0, 1, 2, 3, 4, 5, 6, 7};
}

// --- operator wave shapes -----------------------------------------------------------------------------------------
//
// docs/spec/smaf-voices.md 2.1: four families of eight (sine, sine with flattened peaks, triangle, sawtooth), each
// whole, half, rectified, in quarter pulses, at double speed in the first half and that rectified; the last two
// of each eight are squares, the derived square, and the user waves 15, 23 and 31. Phase 0..1, value -1..1. For a
// user wave *user is set and 0 returned: its shape lives in the file.

inline float waveShape(int ws, float phase, bool* user = nullptr) {
    if (user != nullptr) *user = false;
    const float kPi = 3.14159265f;
    phase -= std::floor(phase);
    const int family = (ws >> 3) & 3;
    const int variant = ws & 7;
    auto base = [&](float p) -> float {
        p -= std::floor(p);
        switch (family) {
            case 0: return std::sin(2.0f * kPi * p);
            case 1: {
                const float v = std::sin(2.0f * kPi * p) * 1.6f;
                return v > 1.0f ? 1.0f : (v < -1.0f ? -1.0f : v);
            }
            case 2: return p < 0.25f ? p * 4.0f : (p < 0.75f ? 2.0f - p * 4.0f : p * 4.0f - 4.0f);
            default: return p < 0.5f ? p * 2.0f : p * 2.0f - 2.0f;
        }
    };
    switch (variant) {
        case 0: return base(phase);
        case 1: return phase < 0.5f ? base(phase) : 0.0f;
        case 2: return std::fabs(base(phase));
        case 3: return (phase < 0.25f || (phase >= 0.5f && phase < 0.75f)) ? std::fabs(base(phase)) : 0.0f;
        case 4: return phase < 0.5f ? base(phase * 2.0f) : 0.0f;
        case 5: return phase < 0.5f ? std::fabs(base(phase * 2.0f)) : 0.0f;
        case 6:
            if (family == 0) return phase < 0.5f ? 1.0f : -1.0f;             // square
            if (family == 1) return phase < 0.5f ? 1.0f : 0.0f;              // positive half square
            if (family == 2) return (phase < 0.25f || (phase >= 0.5f && phase < 0.75f)) ? 1.0f : 0.0f;  // two pulses
            return phase < 0.25f ? 1.0f : 0.0f;                              // one pulse
        default:
            if (family == 0) {
                // the derived square: exponential ramps up in the first half, down in the second
                const float k = phase < 0.5f ? phase * 2.0f : (phase - 0.5f) * 2.0f;
                const float e = (std::exp(-5.0f * k));
                return phase < 0.5f ? e : -e;
            }
            if (user != nullptr) *user = true;
            return 0.0f;
    }
}

// --- the keyboard -------------------------------------------------------------------------------------------------

inline bool isBlackKey(int key) {
    const int n = ((key % 12) + 12) % 12;
    return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

// Trackers' keys: Z S X D C V G B H N J M play one octave from C, Q 2 W 3 E R 5 T 6 Y 7 U the octave above. The
// semitone above the octave's C, or -1 for a key that plays nothing.
inline int trackerOffset(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    const char* lower = "ZSXDCVGBHNJM";
    const char* upper = "Q2W3ER5T6Y7U";
    for (int i = 0; i < 12; i++) {
        if (lower[i] == c) return i;
        if (upper[i] == c) return 12 + i;
    }
    return -1;
}

// --- the chooser -----------------------------------------------------------------------------------------------

// Does a name contain the search text? Letters of the Latin alphabet match in either case; an empty search matches.
inline bool nameMatches(const std::string& name, const std::string& search) {
    if (search.empty()) return true;
    auto lower = [](char c) { return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c; };
    for (std::size_t i = 0; i + search.size() <= name.size(); i++) {
        std::size_t k = 0;
        while (k < search.size() && lower(name[i + k]) == lower(search[k])) k++;
        if (k == search.size()) return true;
    }
    return false;
}

// A channel is in use when it has a name or a part in any pattern (as the channel rack counts it).
inline bool channelUsed(const core::Song& song, int channel) {
    if (channel < 0 || channel >= (int)song.channels.size()) return false;
    if (!song.channels[(std::size_t)channel].name.empty()) return true;
    for (const std::shared_ptr<const core::Pattern>& p : song.patterns)
        if (p && p->part(channel) != nullptr) return true;
    return false;
}

// The channels in use that select the same voice as this one, other than itself.
inline std::vector<int> channelsSharingVoice(const core::Song& song, int channel) {
    std::vector<int> out;
    if (channel < 0 || channel >= (int)song.channels.size()) return out;
    const core::VoiceRef& ref = song.channels[(std::size_t)channel].voice;
    for (int i = 0; i < (int)song.channels.size(); i++)
        if (i != channel && song.channels[(std::size_t)i].voice == ref && channelUsed(song, i)) out.push_back(i);
    return out;
}

}  // namespace edifon::app::voiceui
