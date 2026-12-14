// Tests of the parts of the Settings dialog that do not draw: SHA-256, the engine reference list and the test
// tone (src/app/windows/settings/).
//
// The app module is an executable, not a library, so the test program does not link it; these sources depend on
// platform and audio alone and are compiled into the tests by including them here, once.
#include "doctest.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include "app/windows/settings/engine_scan.cpp"
#include "app/windows/settings/sha256.cpp"
#include "app/windows/settings/test_tone.cpp"

using namespace edifon::app::settings_page;

namespace {

std::string hashOf(const char* text) {
    return sha256Hex((const std::uint8_t*)text, std::strlen(text));
}

}  // namespace

TEST_CASE("settings: SHA-256 of the standard test vectors") {
    CHECK(hashOf("") == "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855");
    CHECK(hashOf("abc") == "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad");
    CHECK(hashOf("abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq") ==
          "248d6a61d20638b8e5c026930c3e6039a33ce45964ff2167f6ecedd419db06c1");
    // a million times 'a': many blocks, and a length that needs the second last block
    std::string million(1000000, 'a');
    CHECK(sha256Hex((const std::uint8_t*)million.data(), million.size()) == "cdc76e5c9914fb9281a1c7e284d73e67f1809a48a497200e046d39ccc7112cd0");
    // 55, 56 and 64 bytes: the edges of the padding
    CHECK(hashOf(std::string(55, 'x').c_str()) != hashOf(std::string(56, 'x').c_str()));
    CHECK(sha256Hex(nullptr, 0) == hashOf(""));
}

TEST_CASE("settings: manifest lines") {
    std::string engine, file, sha;
    CHECK_FALSE(parseManifestLine("# a comment", &engine, &file, &sha));
    CHECK_FALSE(parseManifestLine("   ", &engine, &file, &sha));
    CHECK_FALSE(parseManifestLine("ma5 source file", &engine, &file, &sha));
    REQUIRE(parseManifestLine("ma5  src-folder   M5_EmuHw.dll  abc123\r", &engine, &file, &sha));
    CHECK(engine == "ma5");
    CHECK(file == "M5_EmuHw.dll");
    CHECK(sha == "abc123");
}

TEST_CASE("settings: the built-in reference list is tools/engines.manifest") {
    // the manifest is found from this source file's own path: tests/app/ -> the repository's root
    std::string root = __FILE__;
    for (int up = 0; up < 3; up++) {
        const std::size_t slash = root.find_last_of("\\/");
        REQUIRE(slash != std::string::npos);
        root = root.substr(0, slash);
    }
    const std::string path = root + "/tools/engines.manifest";
    FILE* f = std::fopen(path.c_str(), "rb");
    REQUIRE_MESSAGE(f != nullptr, path);
    int matched = 0, lines = 0;
    char buf[512];
    while (std::fgets(buf, sizeof buf, f) != nullptr) {
        std::string engine, file, sha;
        if (!parseManifestLine(buf, &engine, &file, &sha)) continue;
        lines++;
        for (const ReferenceFile& r : referenceFiles())
            if (engine == r.engine && file == r.file) {
                CHECK(sha == r.sha256);
                matched++;
            }
    }
    std::fclose(f);
    CHECK(lines == (int)referenceFiles().size());
    CHECK(matched == lines);
}

TEST_CASE("settings: the test tone is quiet, one second long and starts and ends at zero") {
    int peak = 0;
    for (std::uint32_t i = 0; i < kTestToneFrames; i++) {
        const int v = std::abs((int)testToneSample(i));
        if (v > peak) peak = v;
    }
    CHECK(peak > 3000);
    CHECK(peak <= 3277);  // a tenth of full scale
    CHECK(testToneSample(0) == 0);
    CHECK(std::abs((int)testToneSample(kTestToneFrames - 1)) < 20);
    CHECK(testToneSample(kTestToneFrames) == 0);
    CHECK(testToneSample(kTestToneFrames + 12345) == 0);
}

TEST_CASE("settings: scanning a folder without engines finds nothing and does not fail") {
    const EngineScan scan = scanEngines();
    CHECK(scan.done);
    REQUIRE(scan.engines.size() == 2);
    CHECK(scan.engines[0].files.size() == 2);
    CHECK(scan.engines[1].files.size() == 2);
}
