// Recipe files from someone else: damaged or hostile text is read without a crash, every value stays in its range, and
// a batch run with what was read stays bounded.
#include "doctest.h"

#include <chrono>
#include <cmath>
#include <map>

#include "core/batch.h"
#include "core/convert/smf_export.h"
#include "core/model/edit.h"
#include "core/smf/smf.h"
#include "core/smf/smf_test_util.h"

using namespace edifon::core;

namespace {

typedef std::vector<std::uint8_t> Bytes;

Song tune() {
    Song s = makeEmptySong(Target());
    for (int i = 0; i < 16; i++) {
        Note n;
        n.start = i * 240;
        n.length = 200;
        n.key = (std::uint8_t)(60 + i % 12);
        addNote(editPart(s, 0, 1), n);
    }
    return s;
}

const char* const kWords[] = {"[Fit]", "[Tidy]", "[Trim]", "[Silence]", "[Speed]", "[Transpose]", "[Loudness]", "[Fade]", "[Write]", "[Read]",
                              "enabled=1", "enabled=0", "chip=ma7", "chip=ma1", "unit=bars", "unit=ms", "unit=ticks", "from=", "to=",
                              "milliseconds=", "percent=", "semitones=", "db=", "steps=", "kind=midi", "kind=project", "kind=smaf",
                              "folder=", "name=", "exists=overwrite", "exists=number", "channel=", "master=", "\n", "=", ";", "#"};
const char* const kNumbers[] = {"0", "-1", "1e300", "-1e300", "nan", "inf", "-inf", "2147483648", "-2147483649", "0x7FFFFFFF", "1e12",
                                "0.0000001", "18446744073709551616", "1.5", "999999999999999999999999", "", "  7  ", "3,5"};

}  // namespace

TEST_CASE("recipe fuzz: any text gives a recipe whose numbers are in range, and a run with it ends") {
    std::uint32_t rng = 0xBA7C4u;
    auto next = [&]() { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; };
    const Bytes midi = smf::write(exportSmf(tune()));
    const int iterations = smftest::longTests() ? 5000 : 100;
    for (int i = 0; i < iterations; i++) {
        std::string text;
        const int parts = 1 + (int)(next() % 40);
        for (int p = 0; p < parts; p++) {
            text += kWords[next() % (sizeof kWords / sizeof kWords[0])];
            if (next() % 2) text += kNumbers[next() % (sizeof kNumbers / sizeof kNumbers[0])];
            if (next() % 3 == 0) text += (char)(next() % 256);
            text += next() % 2 ? "\n" : "";
        }
        Recipe r;
        Findings f;
        recipeFromText(text, &r, &f);
        INFO(text);
        CHECK(std::isfinite(r.trimOptions.from));
        CHECK(std::isfinite(r.trimOptions.to));
        CHECK(std::isfinite(r.silenceMilliseconds));
        CHECK(r.silenceMilliseconds >= 0.0);
        // the text it writes reads back as the same text
        Recipe again;
        recipeFromText(recipeToText(r), &again);
        CHECK(recipeToText(again) == recipeToText(r));
        // a run on one tune, in memory, with whatever folder and name it asks for
        std::map<std::string, Bytes> files;
        files["in/a.mid"] = midi;
        BatchHooks h;
        h.readFile = [&](const std::string& path, Bytes* out, std::string* e) {
            if (!files.count(path)) {
                *e = "none";
                return false;
            }
            *out = files[path];
            return true;
        };
        h.writeFile = [&](const std::string& path, const Bytes& data, std::string*) {
            files[path] = data;
            return true;
        };
        h.fileExists = [&](const std::string& path) { return files.count(path) != 0; };
        const auto t0 = std::chrono::steady_clock::now();
        const BatchReport rep = runBatch({"in/a.mid"}, r, h);
        const long long ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t0).count();
        REQUIRE(rep.files.size() == 1);
        REQUIRE(ms < 10000);
        for (const auto& kv : files) CHECK(kv.second.size() < 16u * 1024 * 1024);
    }
}
