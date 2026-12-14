#include "doctest.h"

#include "core/model/music_key.h"

using namespace edifon::core;

namespace {

MusicKey key(int root, Scale scale) {
    MusicKey k;
    k.root = root;
    k.scale = scale;
    return k;
}

}  // namespace

TEST_CASE("music key: names read back") {
    for (int s = 0; s < kScaleCount; s++)
        for (int root = 0; root < 12; root++) {
            const MusicKey k = key(root, (Scale)s);
            MusicKey back = key(5, Scale::Blues);
            REQUIRE(parseKey(keyName(k), &back));
            CHECK(back == k);
        }
    CHECK(keyName(key(9, Scale::Minor)) == "A minor");
    CHECK(keyName(key(6, Scale::PentatonicMajor)) == "F# pentatonic major");
    CHECK(keyName(MusicKey()) == "");
}

TEST_CASE("music key: flats, case and spaces are read; nonsense is refused") {
    MusicKey k;
    REQUIRE(parseKey("Bb minor", &k));
    CHECK(k == key(10, Scale::Minor));
    REQUIRE(parseKey("  b   MINOR ", &k));
    CHECK(k == key(11, Scale::Minor));
    REQUIRE(parseKey("Cb major", &k));
    CHECK(k == key(11, Scale::Major));
    REQUIRE(parseKey("none", &k));
    CHECK(!k.set());
    k = key(2, Scale::Major);
    CHECK(!parseKey("H major", &k));
    CHECK(!parseKey("C", &k));
    CHECK(!parseKey("C dorian", &k));
    CHECK(!parseKey("C#major", &k));
    CHECK(k == key(2, Scale::Major));  // left alone
}

TEST_CASE("music key: the root alone means nothing without a scale") {
    CHECK(key(3, Scale::None) == MusicKey());
    CHECK(key(3, Scale::Major) != key(4, Scale::Major));
}

TEST_CASE("music key: which notes are in it") {
    const MusicKey c = key(0, Scale::Major);
    int in = 0;
    for (int n = 60; n < 72; n++) in += inKey(c, n) ? 1 : 0;
    CHECK(in == 7);
    CHECK(inKey(c, 64));
    CHECK(!inKey(c, 61));
    const MusicKey blues = key(9, Scale::Blues);  // A C D D# E G
    CHECK(inKey(blues, 63));
    CHECK(!inKey(blues, 59));
    for (int n = 0; n < 128; n++) CHECK(inKey(MusicKey(), n));
    CHECK(inKey(key(9, Scale::Minor), 9));  // below the root's octave too
}

TEST_CASE("music key: the nearest note of the key") {
    const MusicKey c = key(0, Scale::Major);
    CHECK(nearestInKey(c, 61, true) == 62);
    CHECK(nearestInKey(c, 61, false) == 60);
    CHECK(nearestInKey(c, 64, true) == 64);
    const MusicKey penta = key(0, Scale::PentatonicMajor);  // C D E G A
    CHECK(nearestInKey(penta, 65, true) == 64);  // F: E is one away, G two
    CHECK(nearestInKey(penta, 70, false) == 69);
    CHECK(nearestInKey(penta, 71, false) == 72);  // B: C is nearer than A
    // the edges: only one side is left
    const MusicKey fs = key(6, Scale::Major);  // F# G# A# B C# D# F
    CHECK(nearestInKey(fs, 0, false) == 1);
    CHECK(nearestInKey(fs, 127, true) == 126);   // 127 is G, 126 F#
    CHECK(nearestInKey(MusicKey(), 61, true) == 61);
    CHECK(nearestInKey(c, 200, true) == 127);    // clamped first; 127 is G, in C major
    for (int s = 1; s < kScaleCount; s++)
        for (int root = 0; root < 12; root++)
            for (int n = 0; n < 128; n++) {
                const MusicKey k = key(root, (Scale)s);
                const int up = nearestInKey(k, n, true), down = nearestInKey(k, n, false);
                CHECK(inKey(k, up));
                CHECK(inKey(k, down));
                CHECK(up - n <= 3);
                CHECK(n - down <= 3);
            }
}

TEST_CASE("music key: guessed from the notes") {
    double w[12] = {0};
    CHECK(!guessKey(w).set());
    // a tune in G major: G A B C D E F#, G sounding most
    const int g[] = {7, 9, 11, 0, 2, 4, 6};
    for (int pc : g) w[pc] = 1.0;
    w[7] = 4.0;
    w[2] = 2.0;
    CHECK(guessKey(w) == key(7, Scale::Major));
    // the same notes with E sounding most: E minor
    w[7] = 1.0;
    w[2] = 1.0;
    w[4] = 4.0;
    w[11] = 2.0;
    CHECK(guessKey(w) == key(4, Scale::Minor));
    // a few wrong notes do not change it
    w[1] = 0.2;
    CHECK(guessKey(w) == key(4, Scale::Minor));
    // all twelve the same: the first major key, C
    for (double& x : w) x = 1.0;
    CHECK(guessKey(w) == key(0, Scale::Major));
    // negative weights count as none
    for (double& x : w) x = -1.0;
    CHECK(!guessKey(w).set());
}
