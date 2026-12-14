#include "app/windows/batch/batch_model.h"

#include <algorithm>
#include <cstdio>

#include "app/formats.h"
#include "app/windows/chips/chip_rows.h"
#include "app/tr.h"
#include "core/convert/transform.h"
#include "core/message.h"
#include "platform/file.h"
#include "platform/path.h"

namespace edifon::app::batch {

namespace {

std::string lowered(const std::string& s) {
    std::string out = s;
    for (char& c : out) {
        if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
        else if (c == '/') c = '\\';
    }
    return out;
}

std::string replaceAll(std::string s, const std::string& from, const std::string& to) {
    std::size_t at = 0;
    while ((at = s.find(from, at)) != std::string::npos) {
        s.replace(at, from.size(), to);
        at += to.size();
    }
    return s;
}

}  // namespace

// --- the files -------------------------------------------------------------------------------------------------------

InputFile describeInput(const std::string& path) {
    InputFile f;
    f.path = path;
    f.name = platform::baseName(path);
    f.kind = core::kindOfPath(path);
    platform::fileSize(path, &f.size);
    if (f.kind == core::FileKind::Unknown) {
        f.reason = TR("Not a MIDI, project or ringtone file");
    } else if (!formatCanRead(f.kind)) {
        f.reason = TR("This kind of file cannot be read yet");
    } else {
        f.usable = true;
    }
    return f;
}

bool FileList::add(const std::string& path) {
    const std::string key = lowered(path);
    for (const InputFile& f : files_)
        if (lowered(f.path) == key) return false;
    files_.push_back(describeInput(path));
    return true;
}

int FileList::addFolder(const std::string& folder, bool subfolders) {
    int added = 0;
    std::vector<std::string> pending(1, folder);
    while (!pending.empty()) {
        const std::string dir = pending.back();
        pending.pop_back();
        std::vector<platform::DirEntry> entries;
        if (!platform::listDir(dir, &entries)) continue;
        std::vector<std::string> found;
        for (const platform::DirEntry& e : entries) {
            if (e.hidden) continue;
            const std::string full = platform::join(dir, e.name);
            if (e.isDir) {
                if (subfolders) pending.push_back(full);
            } else if (core::kindOfPath(full) != core::FileKind::Unknown) {
                found.push_back(full);
            }
        }
        std::sort(found.begin(), found.end());
        for (const std::string& f : found)
            if (add(f)) added++;
    }
    return added;
}

void FileList::remove(std::size_t index) {
    if (index < files_.size()) files_.erase(files_.begin() + (long)index);
}

std::size_t FileList::usableCount() const {
    std::size_t n = 0;
    for (const InputFile& f : files_)
        if (f.usable) n++;
    return n;
}

std::vector<std::string> FileList::usablePaths() const {
    std::vector<std::string> out;
    for (const InputFile& f : files_)
        if (f.usable) out.push_back(f.path);
    return out;
}

// --- the plan ----------------------------------------------------------------------------------------------------------

Plan defaultPlan(int newTuneChip) {
    Plan p;
    p.recipe.outputKind = core::FileKind::Smaf;
    p.fit = true;
    int chip = newTuneChip;
    if (chip != 2 && chip != 3 && chip != 5 && chip != 7) chip = 3;
    p.recipe.fitTarget = chips::retarget(core::Target(), (core::Chip)chip);
    p.recipe.readTarget = p.recipe.fitTarget;
    return p;
}

core::Recipe toRecipe(const Plan& plan) {
    core::Recipe r = plan.recipe;
    r.fit = plan.fit;
    r.loudness = plan.loudness;
    r.tidy = plan.tidy;
    r.speed = plan.speed;
    r.transpose = plan.transpose;
    r.trim = plan.cut && plan.trim;
    r.silence = plan.cut && plan.silence;
    r.fade = plan.cut && plan.fade;
    // a MIDI file is read for the chip it is then fitted to
    if (r.fit) r.readTarget = r.fitTarget;
    return r;
}

Plan planFromRecipe(const core::Recipe& recipe) {
    Plan p;
    p.recipe = recipe;
    p.fit = recipe.fit;
    p.loudness = recipe.loudness;
    p.tidy = recipe.tidy;
    p.speed = recipe.speed;
    p.transpose = recipe.transpose;
    p.trim = recipe.trim;
    p.silence = recipe.silence;
    p.fade = recipe.fade;
    p.cut = recipe.trim || recipe.silence || recipe.fade;
    return p;
}

bool onlyConverts(const Plan& plan) {
    return !(plan.fit || plan.loudness || plan.tidy || plan.speed || plan.transpose || (plan.cut && (plan.trim || plan.silence || plan.fade)));
}

std::string exampleOutput(const Plan& plan, const std::string& input, bool withFolder) {
    const std::string full = core::outputPathFor(input, 0, toRecipe(plan));
    return withFolder ? full : platform::baseName(full);
}

std::string lastRecipePath() {
    const std::string dir = platform::appDataDir();
    return dir.empty() ? std::string() : platform::join(dir, "batch-recipe.ini");
}

bool savePlanTo(const Plan& plan, const std::string& path, std::string* error) {
    const std::string text = core::recipeToText(toRecipe(plan));
    return platform::writeFileAtomic(path, text.data(), text.size(), error);
}

bool loadPlanFrom(const std::string& path, Plan* plan, std::string* error) {
    std::vector<std::uint8_t> data;
    if (!platform::readFile(path, &data, error, 1024 * 1024)) return false;
    core::Recipe r;
    core::Findings findings;
    if (!core::recipeFromText(std::string(data.begin(), data.end()), &r, &findings)) {
        if (error != nullptr) *error = TR("The file holds no recipe.");
        return false;
    }
    const bool subfolders = plan->subfolders;
    *plan = planFromRecipe(r);
    plan->subfolders = subfolders;
    return true;
}

bool saveLastPlan(const Plan& plan) {
    const std::string path = lastRecipePath();
    std::string error;
    return !path.empty() && savePlanTo(plan, path, &error);
}

bool loadLastPlan(Plan* plan) {
    const std::string path = lastRecipePath();
    std::string error;
    return !path.empty() && platform::fileExists(path) && loadPlanFrom(path, plan, &error);
}

// --- results -----------------------------------------------------------------------------------------------------------

std::string translatedMessage(const std::string& message, const std::vector<std::string>& args) {
    return core::formatMessage(ui::T(message.c_str()), args, ui::language());
}

ResultRow resultRow(const core::FileResult& r) {
    ResultRow row;
    row.status = r.status;
    row.input = r.input;
    row.name = platform::baseName(r.input);
    row.output = r.output;
    // a path in a sentence is only the file's name; the whole path is in the row's output
    std::vector<std::string> shortArgs = r.args;
    for (std::string& a : shortArgs)
        if (a.find('\\') != std::string::npos || a.find('/') != std::string::npos) a = platform::baseName(a);
    row.reason = translatedMessage(r.message, shortArgs);
    for (const core::Change& c : r.changes) row.changes.push_back(translatedMessage(c.message, c.args));
    for (const core::Finding& f : r.findings.all())
        if (f.severity != core::Severity::Note) row.notes.push_back(f.detail);
    return row;
}

void sortFailedFirst(std::vector<ResultRow>* rows) {
    auto rank = [](const ResultRow& r) { return r.status == core::FileResult::Status::Failed ? 0 : (r.status == core::FileResult::Status::Skipped ? 1 : 2); };
    std::stable_sort(rows->begin(), rows->end(), [&](const ResultRow& a, const ResultRow& b) { return rank(a) < rank(b); });
}

std::string summaryLine(std::size_t done, std::size_t skipped, std::size_t failed) {
    char b[160];
    std::snprintf(b, sizeof b, TC("%u {0#file|files}: %u done, %u skipped, %u failed", {(long long)(done + skipped + failed)}).c_str(), (unsigned)(done + skipped + failed), (unsigned)done, (unsigned)skipped, (unsigned)failed);
    return b;
}

ResultRow tryOnFile(const std::string& path, const core::Recipe& recipe) {
    core::BatchHooks hooks = batchHooks();
    std::uint64_t written = 0;
    hooks.writeFile = [&written](const std::string&, const std::vector<std::uint8_t>& data, std::string*) {
        written = data.size();
        return true;
    };
    hooks.makeFolder = [](const std::string&, std::string*) { return true; };
    hooks.fileExists = [](const std::string&) { return false; };
    core::Recipe r = recipe;
    r.onExists = core::OnExists::Overwrite;
    const core::BatchReport report = core::runBatch(std::vector<std::string>(1, path), r, hooks);
    if (report.files.empty()) return ResultRow();
    ResultRow row = resultRow(report.files[0]);
    row.inputKind = core::kindOfPath(path);
    row.outputKind = recipe.outputKind;
    row.outputBytes = written;
    // a MIDI file is read for the chip it is fitted to (toRecipe), so the chip of a ringtone made from it is known;
    // a ringtone keeps its own chip, which the report does not name
    row.hasOutputChip = recipe.fit || row.inputKind == core::FileKind::Midi;
    row.outputChip = recipe.fit ? recipe.fitTarget.chip : recipe.readTarget.chip;
    return row;
}

// --- the run -----------------------------------------------------------------------------------------------------------

Job::~Job() {
    cancel();
    thread_.join();
}

bool Job::start(std::vector<std::string> inputs, const core::Recipe& recipe) {
    {
        platform::LockGuard lock(mutex_);
        if (running_) return false;
    }
    thread_.join();
    {
        platform::LockGuard lock(mutex_);
        pending_.clear();
        total_ = inputs.size();
        finished_ = 0;
        current_.clear();
        cancelled_ = false;
        running_ = true;
    }
    const bool ok = thread_.start(
        [this, inputs, recipe]() {
            core::BatchHooks hooks = batchHooks();
            hooks.progress = [this](std::size_t, std::size_t, const std::string& path) {
                platform::LockGuard lock(mutex_);
                current_ = path;
            };
            hooks.fileDone = [this](const core::FileResult& r) {
                platform::LockGuard lock(mutex_);
                pending_.push_back(r);
                finished_++;
            };
            hooks.cancelled = [this]() {
                platform::LockGuard lock(mutex_);
                return cancelled_;
            };
            core::runBatch(inputs, recipe, hooks);
            platform::LockGuard lock(mutex_);
            running_ = false;
        },
        "batch");
    if (!ok) {
        platform::LockGuard lock(mutex_);
        running_ = false;
    }
    return ok;
}

void Job::cancel() {
    platform::LockGuard lock(mutex_);
    cancelled_ = true;
}

bool Job::running() const {
    platform::LockGuard lock(mutex_);
    return running_;
}

Job::Progress Job::poll(std::vector<ResultRow>* newRows) {
    std::vector<core::FileResult> taken;
    Progress p;
    {
        platform::LockGuard lock(mutex_);
        taken.swap(pending_);
        p.total = total_;
        p.finished = finished_;
        p.current = current_;
        p.running = running_;
        p.cancelled = cancelled_;
    }
    for (const core::FileResult& r : taken) newRows->push_back(resultRow(r));
    return p;
}

}  // namespace edifon::app::batch
