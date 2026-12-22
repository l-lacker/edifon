// Finding and installing engines (engine/setup.h) on a scratch folder, with made-up DLLs and a table of hashes made
// for the test. The real table is checked against tools/engines.manifest.
#include "doctest.h"


#include <algorithm>
#include <cstring>
#include <string>
#include <vector>

#include "engine/consent.h"
#include "engine/manifest.h"
#include "engine/setup.h"
#include "engine/sha256.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"

using namespace edifon;
using namespace edifon::engine::setup;

namespace {

void put16(std::vector<std::uint8_t>& b, std::size_t at, std::uint32_t v) {
    b[at] = (std::uint8_t)v;
    b[at + 1] = (std::uint8_t)(v >> 8);
}
void put32(std::vector<std::uint8_t>& b, std::size_t at, std::uint32_t v) {
    put16(b, at, v & 0xFFFF);
    put16(b, at + 2, v >> 16);
}

// A minimal 32-bit DLL image that exports the given names (it is never loaded, only read). salt makes its hash
// differ from other made-up builds.
std::vector<std::uint8_t> makeDll(const std::vector<std::string>& exports, const std::string& salt) {
    const std::uint32_t va = 0x1000, raw = 0x200;
    std::vector<std::uint8_t> sec(40, 0);  // the export directory
    const std::uint32_t n = (std::uint32_t)exports.size();
    const std::uint32_t functions = va + 40, names = functions + 4 * n, ordinals = names + 4 * n;
    sec.resize(40 + 4 * n + 4 * n + 2 * n, 0);
    std::vector<std::uint32_t> nameRvas;
    for (const std::string& e : exports) {
        nameRvas.push_back(va + (std::uint32_t)sec.size());
        sec.insert(sec.end(), e.begin(), e.end());
        sec.push_back(0);
    }
    sec.insert(sec.end(), salt.begin(), salt.end());
    put32(sec, 16, 1);
    put32(sec, 20, n);
    put32(sec, 24, n);
    put32(sec, 28, functions);
    put32(sec, 32, names);
    put32(sec, 36, ordinals);
    for (std::uint32_t i = 0; i < n; i++) {
        put32(sec, 40 + 4 * i, va);  // any address inside the image
        put32(sec, 40 + 4 * n + 4 * i, nameRvas[i]);
        put16(sec, 40 + 8 * n + 2 * i, i);
    }
    while (sec.size() % 0x200) sec.push_back(0);
    std::vector<std::uint8_t> img(raw, 0);
    img[0] = 'M';
    img[1] = 'Z';
    put32(img, 0x3C, 0x40);
    img[0x40] = 'P';
    img[0x41] = 'E';
    put16(img, 0x44, 0x14C);
    put16(img, 0x46, 1);
    put16(img, 0x54, 0xE0);
    put16(img, 0x56, 0x2102);
    const std::size_t opt = 0x58;
    put16(img, opt, 0x10B);
    put32(img, opt + 28, 0x10000000);   // image base
    put32(img, opt + 32, 0x1000);
    put32(img, opt + 36, 0x200);
    put32(img, opt + 56, va + (std::uint32_t)sec.size());
    put32(img, opt + 60, raw);
    put32(img, opt + 92, 16);
    put32(img, opt + 96, va);
    put32(img, opt + 100, (std::uint32_t)sec.size());
    const std::size_t sh = opt + 0xE0;
    std::memcpy(&img[sh], ".edata", 6);
    put32(img, sh + 8, (std::uint32_t)sec.size());
    put32(img, sh + 12, va);
    put32(img, sh + 16, (std::uint32_t)sec.size());
    put32(img, sh + 20, raw);
    img.insert(img.end(), sec.begin(), sec.end());
    return img;
}

std::vector<std::string> exportsOf(const std::string& file) {
    if (file == "M5_EmuHw.dll" || file == "M7_EmuHw.dll") return {"Hw_Initialize", "Hw_Generate", "Hw_Terminate"};
    if (file == "M5_EmuSmw5.dll") return {"MaSound_EmuInitialize", "MaSound_Generate", "MaSound_SetEmuPath", "MaSound_Create"};
    return {"Mapi_EmuInitialize", "Mapi_EmuGenerate", "MaSound_Create"};
}

// Made-up builds: their bytes, and a table that knows some of them.
struct Builds {
    std::vector<std::string> keep;  // storage for the table's strings
    std::vector<KnownBuild> table;

    std::vector<std::uint8_t> bytes(const std::string& file, const std::string& salt) { return makeDll(exportsOf(file), salt); }

    void know(const std::string& engine, const std::string& file, const std::string& salt, Quality q) {
        const std::vector<std::uint8_t> b = bytes(file, salt);
        keep.push_back(engine);
        keep.push_back(file);
        keep.push_back(salt);
        keep.push_back(engine::sha256Hex(b.data(), b.size()));
    }
    // the table is built once every build is known, so that its pointers stay valid
    void finish() {
        table.clear();
        for (std::size_t i = 0; i + 3 < keep.size(); i += 4) {
            Quality q = Quality::Close;
            if (keep[i + 2].find("ref") == 0) q = Quality::Reference;
            else if (keep[i + 2].find("old") == 0) q = Quality::Old;
            else if (keep[i + 2].find("unsteady") == 0) q = Quality::Unsteady;
            table.push_back({keep[i].c_str(), keep[i + 1].c_str(), "9.9.9.9", keep[i + 3].c_str(), q});
        }
    }
};

void writeBytes(const std::string& path, const std::vector<std::uint8_t>& b) {
    REQUIRE(platform::makeDirs(platform::dirName(path), nullptr));
    REQUIRE(platform::writeFileAtomic(path, b, nullptr));
}

// A pair of made-up files of one engine in a folder; the salt names the build ("ref", "close", "old", "unsteady",
// anything else is unknown to the table).
void pairIn(Builds& b, const std::string& folder, const std::string& engine, const std::string& salt) {
    std::string chip, middleware;
    REQUIRE(engineFiles(engine, &chip, &middleware));
    writeBytes(platform::join(folder, chip), b.bytes(chip, salt + engine));
    writeBytes(platform::join(folder, middleware), b.bytes(middleware, salt + engine + "m"));
}

// Fills b in place: the table points into b's own strings, so b must not be copied afterwards.
void madeUp(Builds& b) {
    for (const char* engine : {"ma5", "ma7"})
        for (const char* salt : {"ref", "close", "old", "unsteady"}) {
            std::string chip, middleware;
            engineFiles(engine, &chip, &middleware);
            b.know(engine, chip, std::string(salt) + engine, Quality::Close);
            b.know(engine, middleware, std::string(salt) + engine + "m", Quality::Close);
        }
    b.finish();
}

FindOptions userFolder(const std::string& folder, const Builds& b, int depth = 6) {
    FindOptions o;
    o.standard = false;
    o.table = &b.table;
    Place p;
    p.kind = PlaceKind::UserFolder;
    p.path = folder;
    p.depth = depth;
    o.places.push_back(p);
    return o;
}

bool hasCode(const InstallResult& r, const char* code) {
    for (const Step& s : r.steps)
        if (s.code == code) return true;
    return false;
}


// Consent goes to a key of its own for the tests, removed afterwards: never the user's own.
#if defined(_WIN32)
struct TestConsentKey {
    std::wstring key;
    TestConsentKey() {
        key = L"Software\\Edifon\\Tests\\EngineConsent-" + std::to_wstring(GetCurrentProcessId());
        SetEnvironmentVariableW(L"EDIFON_CONSENT_KEY", key.c_str());
    }
    ~TestConsentKey() {
        RegDeleteKeyW(HKEY_CURRENT_USER, key.c_str());
        SetEnvironmentVariableW(L"EDIFON_CONSENT_KEY", nullptr);
    }
};
#else
struct TestConsentKey {
    edifon::testing::TempFolder folder;
    TestConsentKey() { edifon::testing::setEnvironment("EDIFON_CONSENT_KEY", folder.file("consent.txt")); }
    ~TestConsentKey() { edifon::testing::setEnvironment("EDIFON_CONSENT_KEY", ""); }
};
#endif

}  // namespace

TEST_CASE("engine setup: the table holds every shipped build, and its reference rows are the manifest") {
    const std::vector<KnownBuild>& t = knownBuilds();
    CHECK(t.size() == 22);
    int references = 0;
    for (const KnownBuild& b : t) {
        CHECK(std::strlen(b.sha256) == 64);
        if (b.quality != Quality::Reference) continue;
        references++;
        bool inManifest = false;
        for (const engine::ManifestEntry& e : engine::builtinManifest())
            inManifest = inManifest || (e.engine == b.engine && e.file == b.file && e.sha256 == b.sha256);
        CHECK_MESSAGE(inManifest, b.file);
    }
    CHECK(references == 4);
    CHECK(engine::builtinManifest().size() == 4);
    // the clock-dependent chip DLLs are never offered
    int unsteady = 0;
    for (const KnownBuild& b : t) unsteady += b.quality == Quality::Unsteady ? 1 : 0;
    CHECK(unsteady == 4);
}

TEST_CASE("engine setup: a file is judged by hash and exports, never by name alone") {
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string ref = platform::join(dir.path(), "M5_EmuHw.dll");
    writeBytes(ref, b.bytes("M5_EmuHw.dll", "refma5"));
    EngineFile f = examine(ref, b.table);
    CHECK(f.engine == "ma5");
    CHECK(f.quality == Quality::Reference);
    CHECK(f.exportsOk);
    CHECK(f.version == "9.9.9.9");

    // the same name with other bytes: unknown, but usable once agreed to, as the exports are right
    writeBytes(ref, b.bytes("M5_EmuHw.dll", "somebody else's build"));
    f = examine(ref, b.table);
    CHECK(f.quality == Quality::Unknown);
    CHECK(f.exportsOk);

    // the name, but not the functions
    writeBytes(ref, makeDll({"Hw_Initialize"}, "x"));
    CHECK_FALSE(examine(ref, b.table).exportsOk);
    // not a DLL at all
    writeBytes(ref, std::vector<std::uint8_t>(5000, 'A'));
    CHECK_FALSE(examine(ref, b.table).exportsOk);
}

TEST_CASE("engine setup: damaged DLL images are read without running past them") {
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::vector<std::uint8_t> good = b.bytes("M5_EmuSmw5.dll", "refma5m");
    const std::string path = platform::join(dir.path(), "M5_EmuSmw5.dll");
    unsigned seed = 7;
    int stillOk = 0;
    for (int round = 0; round < 300; round++) {
        std::vector<std::uint8_t> d = good;
        for (int k = 0; k < 6; k++) {
            seed = seed * 1103515245u + 12345u;
            d[(seed >> 8) % d.size()] = (std::uint8_t)(seed >> 16);
        }
        if (round % 3 == 0) d.resize((seed >> 4) % d.size());
        writeBytes(path, d);
        stillOk += examine(path, b.table).exportsOk ? 1 : 0;
    }
    CHECK(stillOk < 300);  // the damage is seen on some; none of them crashed
}

TEST_CASE("engine setup: a search pairs files folder by folder and puts the best first") {
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    pairIn(b, platform::join(dir.path(), edifon::testing::native("tools\\old")), "ma5", "old");
    pairIn(b, platform::join(dir.path(), edifon::testing::native("tools\\deep\\deeper\\ref")), "ma5", "ref");
    pairIn(b, platform::join(dir.path(), "unknown"), "ma7", "somebody");
    pairIn(b, platform::join(dir.path(), "bad"), "ma5", "unsteady");
    writeBytes(platform::join(dir.path(), edifon::testing::native("alone\\M7_EmuHw.dll")), b.bytes("M7_EmuHw.dll", "refma7"));
    // the two files of one engine in two folders are not a pair
    writeBytes(platform::join(dir.path(), edifon::testing::native("split1\\M5_EmuHw.dll")), b.bytes("M5_EmuHw.dll", "refma5"));
    writeBytes(platform::join(dir.path(), edifon::testing::native("split2\\M5_EmuSmw5.dll")), b.bytes("M5_EmuSmw5.dll", "refma5m"));

    const FindResult r = find(userFolder(dir.path(), b));
    REQUIRE(r.pairs.size() == 4);
    CHECK(r.pairs[0].engine == "ma5");
    CHECK(r.pairs[0].quality() == Quality::Reference);
    CHECK(r.pairs[1].quality() == Quality::Old);
    CHECK(r.pairs[2].quality() == Quality::Unsteady);
    CHECK(r.pairs[3].engine == "ma7");
    CHECK(r.pairs[3].quality() == Quality::Unknown);
    CHECK(r.lonely.size() == 3);
    CHECK_FALSE(r.cancelled);
    CHECK_FALSE(r.limited);

    std::vector<EnginePair> best = bestPairs(r, false);
    REQUIRE(best.size() == 1);
    CHECK(best[0].quality() == Quality::Reference);
    best = bestPairs(r, true);
    REQUIRE(best.size() == 2);
    CHECK(best[1].engine == "ma7");

    // depth and count bounds
    const FindResult shallow = find(userFolder(dir.path(), b, 2));
    CHECK(shallow.pairs.size() == 3);  // the reference pair lies four levels down
    FindOptions few = userFolder(dir.path(), b);
    few.maxFolders = 3;
    CHECK(find(few).limited);
    std::atomic<bool> stop(true);
    CHECK(find(userFolder(dir.path(), b), &stop).cancelled);
}

TEST_CASE("engine setup: the worker reports progress and gives the result when it is done") {
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    pairIn(b, platform::join(dir.path(), "a"), "ma7", "ref");
    Finder finder;
    REQUIRE(finder.start(userFolder(dir.path(), b)));
    for (int i = 0; i < 500 && finder.running(); i++) platform::sleepMs(10);
    REQUIRE_FALSE(finder.running());
    const FindResult r = finder.result();
    REQUIRE(r.pairs.size() == 1);
    CHECK(r.pairs[0].quality() == Quality::Reference);
    CHECK(finder.progress().foldersVisited >= 2);
}

TEST_CASE("engine setup: installing copies and checks, keeps a better build, and records what the user accepted") {
    TestConsentKey consentKey;
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string src = platform::join(dir.path(), "src");
    const std::string root = platform::join(dir.path(), "engines");
    pairIn(b, platform::join(src, "close"), "ma5", "close");
    pairIn(b, platform::join(src, "ref"), "ma5", "ref");
    const FindResult r = find(userFolder(src, b));
    REQUIRE(r.pairs.size() == 2);
    const EnginePair& ref = r.pairs[0];
    const EnginePair& close = r.pairs[1];
    InstallOptions o;
    o.root = root;
    o.table = &b.table;

    // a close build into an empty folder: copied, and recorded as the user's choice
    InstallResult res = install({close}, o);
    CHECK(res.ok);
    CHECK(hasCode(res, "engine.install.copied"));
    const std::string ma5 = platform::join(root, "ma5");
    CHECK(examine(platform::join(ma5, "M5_EmuHw.dll"), b.table).sha256 == close.chip.sha256);
    CHECK(userAccepted(ma5, "ma5"));
    CHECK_FALSE(platform::fileExists(platform::join(ma5, "M5_EmuHw.dll.new")));

    // the reference replaces it, and the record goes
    res = install({ref}, o);
    CHECK(res.ok);
    CHECK(examine(platform::join(ma5, "M5_EmuSmw5.dll"), b.table).sha256 == ref.middleware.sha256);
    CHECK_FALSE(platform::fileExists(platform::join(ma5, "accepted.txt")));
    CHECK_FALSE(userAccepted(ma5, "ma5"));

    // a lesser build never goes over the reference; the same build is left alone
    res = install({close}, o);
    CHECK(hasCode(res, "engine.install.kept"));
    CHECK(examine(platform::join(ma5, "M5_EmuHw.dll"), b.table).quality == Quality::Reference);
    res = install({ref}, o);
    CHECK(hasCode(res, "engine.install.same"));
}

TEST_CASE("engine setup: a build kept in place gets no consent the user did not give") {
    // review 6: a better build already in the target was kept and given consent, though the user chose another
    TestConsentKey consentKey;
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string src = platform::join(dir.path(), "src");
    pairIn(b, platform::join(src, "old"), "ma5", "old");
    pairIn(b, platform::join(src, "mystery"), "ma5", "mystery");
    const FindResult r = find(userFolder(src, b));
    REQUIRE(r.pairs.size() == 2);
    const EnginePair* oldPair = nullptr;
    const EnginePair* unknown = nullptr;
    for (const EnginePair& p : r.pairs) (p.quality() == Quality::Old ? oldPair : unknown) = &p;
    REQUIRE(oldPair != nullptr);
    REQUIRE(unknown != nullptr);
    // the Old build is put there by someone else, by hand: no consent
    const std::string root = platform::join(dir.path(), "engines"), ma5 = platform::join(root, "ma5");
    REQUIRE(platform::makeDirs(ma5, nullptr));
    for (const EngineFile* f : {&oldPair->chip, &oldPair->middleware}) {
        std::vector<std::uint8_t> bytes;
        REQUIRE(platform::readFile(f->path, &bytes, nullptr));
        REQUIRE(platform::writeFileAtomic(platform::join(ma5, f->file), bytes, nullptr));
    }
    InstallOptions o;
    o.root = root;
    o.table = &b.table;
    o.allowUnknown = true;
    const InstallResult res = install({*unknown}, o);  // the user ticked the unknown build
    CHECK(hasCode(res, "engine.install.kept"));
    CHECK(hasCode(res, "engine.install.kept-not-chosen"));
    CHECK_FALSE(res.ok);
    CHECK_FALSE(userAccepted(ma5, "ma5"));  // the Old build was not given consent
}

TEST_CASE("engine setup: consent is the user's, by folder and hashes, and installing the same build records it") {
    TestConsentKey consentKey;
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string src = platform::join(dir.path(), "src");
    pairIn(b, platform::join(src, "close"), "ma5", "close");
    const FindResult r = find(userFolder(src, b));
    REQUIRE(r.pairs.size() == 1);
    const EnginePair& close = r.pairs[0];
    // the files are put into the engine folder by hand: not accepted, whatever lies beside them
    const std::string root = platform::join(dir.path(), "engines"), ma5 = platform::join(root, "ma5");
    REQUIRE(platform::makeDirs(ma5, nullptr));
    for (const EngineFile* f : {&close.chip, &close.middleware}) {
        std::vector<std::uint8_t> bytes;
        REQUIRE(platform::readFile(f->path, &bytes, nullptr));
        REQUIRE(platform::writeFileAtomic(platform::join(ma5, f->file), bytes, nullptr));
    }
    const std::string forged = close.chip.sha256 + " M5_EmuHw.dll\r\n" + close.middleware.sha256 + " M5_EmuSmw5.dll\r\n";
    REQUIRE(platform::writeFileAtomic(platform::join(ma5, "accepted.txt"), forged.data(), forged.size(), nullptr));
    CHECK_FALSE(userAccepted(ma5, "ma5"));  // a file beside the DLLs is not consent (review 5)
    // installing the same build there is the user's choice: recorded, and the old file goes
    InstallOptions o;
    o.root = root;
    o.table = &b.table;
    const InstallResult res = install({close}, o);
    CHECK(res.ok);
    CHECK(hasCode(res, "engine.install.same"));
    CHECK(userAccepted(ma5, "ma5"));
    CHECK_FALSE(platform::fileExists(platform::join(ma5, "accepted.txt")));
    std::string chip, middleware;
    REQUIRE(engine::consent::lookup(ma5 + edifon::testing::kSep, "ma5", &chip, &middleware));  // the same folder with a trailing separator
    CHECK(chip == close.chip.sha256);
    CHECK(middleware == close.middleware.sha256);
    // another file in its place: no longer the one consented to
    std::vector<std::uint8_t> other(4096, 7);
    REQUIRE(platform::writeFileAtomic(platform::join(ma5, "M5_EmuSmw5.dll"), other, nullptr));
    CHECK_FALSE(userAccepted(ma5, "ma5"));
    CHECK(engine::consent::forget(ma5, "ma5"));
    CHECK_FALSE(engine::consent::lookup(ma5, "ma5", nullptr, nullptr));
}

TEST_CASE("engine setup: unknown builds only when agreed to, unsteady ones never") {
    TestConsentKey consentKey;
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string src = platform::join(dir.path(), "src");
    pairIn(b, platform::join(src, "u"), "ma7", "mystery");
    pairIn(b, platform::join(src, "s"), "ma5", "unsteady");
    const FindResult r = find(userFolder(src, b));
    REQUIRE(r.pairs.size() == 2);
    InstallOptions o;
    o.root = platform::join(dir.path(), "engines");
    o.table = &b.table;
    InstallResult res = install(r.pairs, o);
    CHECK_FALSE(res.ok);
    CHECK(hasCode(res, "engine.install.unsteady"));
    CHECK(hasCode(res, "engine.install.unknown"));
    CHECK(res.installed.empty());
    o.allowUnknown = true;
    res = install(r.pairs, o);
    REQUIRE(res.installed.size() == 1);
    CHECK(res.installed[0] == "ma7");
    CHECK(userAccepted(platform::join(o.root, "ma7"), "ma7"));
}

TEST_CASE("engine setup: installing from what the user dropped or named") {
    testing::TempFolder dir;
    Builds b;
    madeUp(b);
    const std::string drop = platform::join(dir.path(), edifon::testing::native("Загрузки\\MA5 files"));
    pairIn(b, drop, "ma5", "ref");
    InstallOptions o;
    o.root = platform::join(dir.path(), "engines");
    o.table = &b.table;
    // one dropped file: its partner is found beside it
    InstallResult res = installFrom({platform::join(drop, "M5_EmuSmw5.dll")}, o);
    CHECK(res.ok);
    REQUIRE(res.installed.size() == 1);
    // a folder that holds one file of a pair: said plainly
    const std::string half = platform::join(dir.path(), "half");
    writeBytes(platform::join(half, "M7_EmuHw.dll"), b.bytes("M7_EmuHw.dll", "refma7"));
    res = installFrom({half}, o);
    CHECK_FALSE(res.ok);
    REQUIRE_FALSE(res.steps.empty());
    CHECK(res.steps[0].code == "engine.install.incomplete");
    CHECK(stepText(res.steps[0]).find("M7_EmuSmw7.dll is not beside it") != std::string::npos);
    // nothing at all
    res = installFrom({platform::join(dir.path(), "nowhere")}, o);
    CHECK(hasCode(res, "engine.install.nothing"));
}

TEST_CASE("engine setup: a step's sentence takes its arguments in any order") {
    Step s;
    s.message = "{1} before {0}, {2} and {9}";
    s.args = {"a", "b", "c"};
    CHECK(stepText(s) == "b before a, c and {9}");
}
