#include "doctest.h"

#include <atomic>
#include <cstring>

#include "app/setup/engine_words.h"
#include "app/setup/voice_setup.h"
#include "platform/file.h"
#include "platform/path.h"
#include "platform/test_support.h"
#include "platform/time.h"

using namespace edifon;
using namespace edifon::app;

namespace {

void put(const std::string& path, const char* text) {
    platform::makeDirs(platform::dirName(path), nullptr);
    REQUIRE(platform::writeFileAtomic(path, text, std::strlen(text), nullptr));
}

}  // namespace

TEST_CASE("voice setup: which files are voices, and of which library") {
    using voicesetup::libraryOf;
    CHECK(libraryOf(testing::native("C:\\Program Files\\YAMAHA\\MA2AT\\ATS-MA2\\fm_temp.vma")) == "Default");
    CHECK(libraryOf(testing::native("C:\\x\\FM_TEMP_N.VMA")) == "Default");
    CHECK(libraryOf(testing::native("C:\\x\\DefMA3_16U.vm3")) == "Default");
    CHECK(libraryOf(testing::native("C:\\x\\DefMA5_32.vm5")) == "Default");
    CHECK(libraryOf(testing::native("C:\\x\\default.m7p")) == "Default");
    CHECK(libraryOf(testing::native("C:\\tools\\VoiceLibrary\\VLF-MA3-e\\Piano\\GrandPiano.vm3")) == "VLF-MA3");
    CHECK(libraryOf(testing::native("C:\\tools\\SVL-MA2\\drum.vma")) == "SVL-MA2");
    CHECK(libraryOf(testing::native("C:\\tools\\VLF-MA3\\readme.txt")) == "");
    CHECK(libraryOf(testing::native("C:\\tools\\other\\GrandPiano.vm3")) == "");
    CHECK(libraryOf(testing::native("C:\\x\\deform.vma")) == "");  // .vma but neither a default list nor in a library
}

TEST_CASE("voice setup: find, summarize and install as fetch-voices does") {
    testing::TempFolder dir;
    const std::string src = platform::join(dir.path(), "YAMAHA");
    put(platform::join(src, testing::native("MA2AT\\ATS-MA2\\fm_temp.vma")), "fm one");
    put(platform::join(src, testing::native("MA2AT\\ATS-MA2-P\\fm_temp.vma")), "fm two");       // same name, other content
    put(platform::join(src, testing::native("MA2AT\\copy\\fm_temp.vma")), "fm one");            // same content again
    put(platform::join(src, testing::native("MA5_AT\\ATS-MA5-SMAF\\DefMA5_16.vm5")), "ma5");
    put(platform::join(src, testing::native("MA5_AT\\VoiceLibrary\\VLF-MA3\\a.vm3")), "a");
    put(platform::join(src, testing::native("MA5_AT\\VoiceLibrary\\VLP-MA3-j\\b.vm3")), "b");
    put(platform::join(src, testing::native("MA5_AT\\ATS-MA5-SMAF\\M5_EmuHw.dll")), "not a voice");

    voicesetup::FindOptions o;
    o.standard = false;
    o.folders.push_back(src);
    const voicesetup::FindResult r = voicesetup::find(o);
    CHECK(r.files.size() == 6);
    CHECK_FALSE(r.cancelled);
    const voicesetup::Summary s = voicesetup::summarize(r.files);
    CHECK(s.ma2Set);
    CHECK_FALSE(s.ma3Set);
    CHECK(s.ma5Set);
    CHECK(s.libraryFiles == 2);
    CHECK(s.libraries == 2);

    const std::string root = platform::join(dir.path(), "voices");
    CHECK_FALSE(voicesetup::present(root).any());
    CHECK(voicesetup::addsSomething(s, voicesetup::present(root)));
    const voicesetup::InstallResult in = voicesetup::install(r.files, root);
    CHECK(in.ok);
    CHECK(in.copied == 5);
    CHECK(in.skipped == 1);
    CHECK(platform::fileExists(platform::join(root, testing::native("Default\\fm_temp.vma"))));
    CHECK(platform::fileExists(platform::join(root, testing::native("Default\\fm_temp-2.vma"))));
    CHECK(platform::fileExists(platform::join(root, testing::native("VLP-MA3\\b.vm3"))));
    const voicesetup::Summary now = voicesetup::present(root);
    CHECK(now.ma2Set);
    CHECK(now.libraryFiles == 2);
    CHECK_FALSE(voicesetup::addsSomething(s, now));
    // a second run copies nothing
    const voicesetup::InstallResult again = voicesetup::install(r.files, root);
    CHECK(again.copied == 0);
    CHECK(again.skipped == 6);
}

TEST_CASE("voice setup: a search can be cancelled and is bounded") {
    testing::TempFolder dir;
    for (int i = 0; i < 30; i++) put(platform::join(dir.path(), "f" + std::to_string(i) + testing::native("\\x.txt")), "x");
    voicesetup::FindOptions o;
    o.standard = false;
    o.folders.push_back(dir.path());
    o.maxFolders = 10;
    CHECK(voicesetup::find(o).limited);
    std::atomic<bool> stop{true};
    CHECK(voicesetup::find(o, &stop).cancelled);
    voicesetup::Finder f;
    o.maxFolders = 20000;
    REQUIRE(f.start(o));
    for (int i = 0; i < 2000 && f.running(); i++) platform::sleepMs(5);
    CHECK_FALSE(f.running());
    CHECK(f.result().foldersVisited == 31);
}

TEST_CASE("voice setup: one folder of many voice files stops at the limit") {
    testing::TempFolder dir;
    for (int i = 0; i < 40; i++) put(platform::join(dir.path(), testing::native("VLF-MA2\\v") + std::to_string(i) + ".vma"), "v");
    voicesetup::FindOptions o;
    o.standard = false;
    o.folders.push_back(dir.path());
    o.maxFiles = 10;
    const voicesetup::FindResult r = voicesetup::find(o);
    CHECK(r.files.size() == 10);  // the limit holds inside a folder too, not only between folders
    CHECK(r.limited);
}

TEST_CASE("voice setup: a file is never written over when no free name is left") {
    testing::TempFolder dir;
    const std::string src = platform::join(dir.path(), testing::native("VLF-MA2\\name.vma"));
    put(src, "new content");
    voicesetup::FindOptions o;
    o.standard = false;
    o.folders.push_back(dir.path());
    const voicesetup::FindResult r = voicesetup::find(o);
    REQUIRE(r.files.size() == 1);
    const std::string root = platform::join(dir.path(), "voices");
    const std::string lib = platform::join(root, "VLF-MA2");
    put(platform::join(lib, "name.vma"), "old 1");
    for (int n = 2; n < 1000; n++) put(platform::join(lib, "name-" + std::to_string(n) + ".vma"), ("old " + std::to_string(n)).c_str());
    const voicesetup::InstallResult in = voicesetup::install(r.files, root);
    CHECK_FALSE(in.ok);
    CHECK(in.copied == 0);
    REQUIRE(in.errors.size() == 1);
    std::vector<std::uint8_t> last;
    REQUIRE(platform::readFile(platform::join(lib, "name-999.vma"), &last, nullptr, 1000));
    CHECK(std::string(last.begin(), last.end()) == "old 999");
}

TEST_CASE("files: a folder is listed in part when it holds too much, and the listing can be stopped") {
    testing::TempFolder dir;
    for (int i = 0; i < 30; i++) put(platform::join(dir.path(), "f" + std::to_string(i) + ".txt"), "x");
    std::vector<platform::DirEntry> all, some;
    REQUIRE(platform::listDir(dir.path(), &all));
    CHECK(all.size() == 30);
    platform::ListStop stop;
    REQUIRE(platform::listDirBounded(dir.path(), &some, 10, nullptr, &stop));
    CHECK(some.size() == 10);
    CHECK(stop.limited);
    CHECK_FALSE(stop.cancelled);
    std::atomic<bool> cancel{true};
    REQUIRE(platform::listDirBounded(dir.path(), &some, 0, &cancel, &stop));
    CHECK(stop.cancelled);
    CHECK(some.empty());
    REQUIRE(platform::listDirBounded(dir.path(), &some, 0, nullptr, &stop));
    CHECK(some.size() == 30);
    CHECK_FALSE(stop.limited);
}

TEST_CASE("engine words: what was found, said plainly") {
    namespace es = engine::setup;
    es::EnginePair p;
    p.engine = "ma5";
    p.chip.quality = es::Quality::Reference;
    p.middleware.quality = es::Quality::Reference;
    p.chip.version = "1.5.5.0";
    p.place.kind = es::PlaceKind::InstalledTool;
    p.place.product = "YAMAHA ATS-MA5-SMAF";
    CHECK(enginewords::foundSentence(p) == "Found in the folder of Yamaha's ATS-MA5-SMAF: the MA-5 engine, version 1.5.5.0, the best one known.");
    CHECK_FALSE(enginewords::needsTick(es::Quality::Reference));
    CHECK(enginewords::needsTick(es::Quality::Close));
    CHECK(enginewords::needsTick(es::Quality::Unknown));
    CHECK(enginewords::qualityMeaning(es::Quality::Reference).empty());
    CHECK_FALSE(enginewords::qualityMeaning(es::Quality::Old).empty());
    p.place.kind = es::PlaceKind::UserFolder;
    p.middleware.quality = es::Quality::Old;
    CHECK(enginewords::foundSentence(p) == "Found in the folder you chose: the MA-5 engine, version 1.5.5.0, an older build.");
    es::EngineState st;
    st.engine = "ma7";
    CHECK(enginewords::stateSentence(st) == "The MA-7 engine is missing: MA-7 tunes cannot be heard.");
    st.folder = "x";
    st.playable = true;
    st.quality = es::Quality::Reference;
    st.chip.version = "1.12.0.0";
    CHECK(enginewords::stateSentence(st) == "The MA-7 engine is ready: version 1.12.0.0, the best one known.");
}
