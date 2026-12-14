// SHA-256 and the list of known DLL builds.
#include "doctest.h"

#include <string>

#include "engine/manifest.h"
#include "engine/sha256.h"

using namespace edifon::engine;

TEST_CASE("sha256: the standard test vectors") {
    CHECK(sha256Hex("", 0) == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(sha256Hex("abc", 3) == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    const std::string two = "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    CHECK(sha256Hex(two.data(), two.size()) == "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // a million times "a", fed in uneven pieces
    Sha256 s;
    const std::string piece(997, 'a');
    std::size_t left = 1000000;
    while (left > 0) {
        const std::size_t n = left < piece.size() ? left : piece.size();
        s.update(piece.data(), n);
        left -= n;
    }
    CHECK(s.hex() == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
}

TEST_CASE("engine manifest: comments, blank lines and broken lines") {
    int bad = -1;
    const std::vector<ManifestEntry> list = parseManifest(
        "# a comment\n"
        "\n"
        "ma5  src5  M5_EmuHw.dll  953A01844C11B092E40F453886BE857259266E231123EB87A3DFC49267EBFF51   # trailing comment\r\n"
        "ma7 src7 M7_EmuHw.dll tooshort\n"
        "ma7 src7 M7_EmuHw.dll\n",
        &bad);
    REQUIRE(list.size() == 1);
    CHECK(list[0].engine == "ma5");
    CHECK(list[0].source == "src5");
    CHECK(list[0].file == "M5_EmuHw.dll");
    CHECK(list[0].sha256 == "953a01844c11b092e40f453886be857259266e231123eb87a3dfc49267ebff51");
    CHECK(bad == 2);
}

TEST_CASE("engine manifest: the one built into the program names two files for each engine") {
    const std::vector<ManifestEntry>& all = builtinManifest();
    CHECK(manifestFor(all, "ma5").size() == 2);
    CHECK(manifestFor(all, "ma7").size() == 2);
    for (const ManifestEntry& e : all) CHECK(e.sha256.size() == 64);
}
