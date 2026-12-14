#include "app/windows/fit/fit_report.h"

#include <cstdio>
#include <cstring>

#include "core/target.h"
#include "ui/i18n.h"

namespace edifon::app::fit {
namespace {

struct Kind {
    const char* step;  // the second part of the code
    const char* name;
};

// In the order fitSong runs its steps.
const Kind kKinds[] = {
    {"target", "The chip's settings"},
    {"channels", "Channels"},
    {"roles", "Kinds of channel"},
    {"keys", "Notes out of range"},
    {"lengths", "Notes too long"},
    {"voices", "Voices"},
    {"polyphony", "Too many notes at once"},
    {"stream", "Recorded sound"},
    {"controls", "Controllers and tempo"},
    {"gaps", "Controllers too close to notes"},
    {"velocity", "Velocity"},
};

const char* tr(Translate translate, const char* english) {
    return translate != nullptr ? translate(english) : english;
}

}  // namespace

const char* kindOf(const std::string& code, int* order) {
    const std::size_t a = code.find('.');
    const std::size_t b = a == std::string::npos ? std::string::npos : code.find('.', a + 1);
    const std::string step = a == std::string::npos ? std::string() : code.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1);
    const int n = (int)(sizeof kKinds / sizeof kKinds[0]);
    for (int i = 0; i < n; i++)
        if (step == kKinds[i].step) {
            if (order != nullptr) *order = i;
            return kKinds[i].name;
        }
    if (order != nullptr) *order = n;
    return "Other changes";
}

std::string changeSentence(const core::Change& change, Translate translate) {
    core::Change shown = change;
    shown.message = tr(translate, change.message.c_str());
    return core::changeText(shown, ui::language());
}

std::string placeText(const core::Song& fitted, const core::Change& change, Translate translate) {
    std::string channel;
    char buf[96];
    if (change.channel >= 0) {
        if (change.channel < (int)fitted.channels.size() && !fitted.channels[(std::size_t)change.channel].name.empty())
            channel = fitted.channels[(std::size_t)change.channel].name;
        else {
            std::snprintf(buf, sizeof buf, tr(translate, "Channel %d"), change.channel + 1);
            channel = buf;
        }
    }
    if (change.tick >= 0) {
        const int bar = fitted.time.barBeatAt(change.tick).bar;
        if (!channel.empty()) {
            std::snprintf(buf, sizeof buf, tr(translate, "bar %d"), bar);
            return channel + ", " + buf;
        }
        std::snprintf(buf, sizeof buf, tr(translate, "Bar %d"), bar);
        return buf;
    }
    return channel;
}

Report makeReport(const core::FitResult& result, Translate translate) {
    Report r;
    r.target = result.song.target;
    r.changes = (int)result.changes.size();
    for (const core::Change& c : result.changes) {
        int order = 0;
        const char* kind = kindOf(c.code, &order);
        ReportGroup* group = nullptr;
        for (ReportGroup& g : r.groups)
            if (g.kind == kind) group = &g;
        if (group == nullptr) {
            // keep the groups in the order of the steps
            ReportGroup g;
            g.kind = kind;
            g.order = order;
            std::size_t at = 0;
            while (at < r.groups.size() && r.groups[at].order <= order) at++;
            r.groups.insert(r.groups.begin() + (long)at, g);
            group = &r.groups[at];
        }
        ReportRow row;
        row.sentence = changeSentence(c, translate);
        row.place = placeText(result.song, c, translate);
        row.channel = c.channel;
        row.tick = c.tick;
        group->rows.push_back(row);
        group->affected += c.count > 0 ? c.count : 0;
    }
    return r;
}

Report fitReport(const core::Song& song, const core::Target& target, const core::FitOptions& options, Translate translate, core::Song* fitted) {
    core::FitResult result = core::fitSong(song, target, options);
    Report r = makeReport(result, translate);
    if (fitted != nullptr) *fitted = std::move(result.song);
    return r;
}

const std::vector<FitSwitch>& fitSwitches() {
    static const std::vector<FitSwitch> switches = {
        {"Move channels the chip lacks", "Channels beyond the chip's last one move to free channels, or are left out when none is free.", &core::FitOptions::channels},
        {"Turn kits into drum channels", "A channel whose voice is a drum kit is played as drums; notes of sound the chip lacks are removed.", &core::FitOptions::roles},
        {"Move notes into the chip's keys", "Notes outside the keys the chip plays move by whole octaves; drum notes it has no drum for are removed.", &core::FitOptions::keys},
        {"Shorten notes that are too long", "Notes longer than the chip's longest note are shortened to it.", &core::FitOptions::lengths},
        {"Choose voices the chip has", "Every voice becomes one the chip has, and voice changes it refuses are removed.", &core::FitOptions::voices},
        {"Thin out notes played at once", "When more notes would sound together than the chip plays, the oldest ends where the new one starts.", &core::FitOptions::polyphony},
        {"Space out recorded sounds", "The recorded sounds of MA-2 get the time between them that the chip needs.", &core::FitOptions::stream},
        {"Remove controllers the chip ignores", "Controller changes the chip ignores are removed and values are brought into range.", &core::FitOptions::controls},
        {"Move controllers away from notes", "Volume, pan and expression changes right before a note move to 22 ms before it, as Yamaha's guidelines ask.", &core::FitOptions::gaps},
        {"Raise silent velocities", "Notes so quiet that the chip would play nothing get the quietest velocity that sounds.", &core::FitOptions::velocity},
        {"Keep loudness between chips", "Rescales every velocity between the loudness curves of MA-3 and of MA-5 and MA-7. Off at first: it changes every note.", &core::FitOptions::rescaleVelocity},
    };
    return switches;
}

std::string targetName(const core::Target& target) {
    std::string s = core::chipName(target.chip);
    const int modes = core::modeCount(target.chip);
    if (modes > 1) {
        s += ' ';
        s += core::modeName(target.chip, target.fmMode < modes ? target.fmMode : 0);
    }
    return s;
}

std::string changeChipLabel(const core::Target& target) {
    return "Change chip to " + targetName(target);
}

}  // namespace edifon::app::fit
