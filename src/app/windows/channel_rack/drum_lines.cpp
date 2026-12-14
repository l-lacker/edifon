#include "app/windows/channel_rack/drum_lines.h"

#include <algorithm>
#include <cstdlib>
#include <map>
#include <string>

namespace edifon::app::rack {
namespace {

std::map<int, std::vector<int>>& lines() {
    static std::map<int, std::vector<int>> m;
    return m;
}

const char* const kKey = "drumLines";
const char* const kPlace = "channels/";

// The channel of a place "channels/<n>", or -1.
int channelOfPlace(const std::string& place) {
    const std::string prefix = kPlace;
    if (place.compare(0, prefix.size(), prefix) != 0 || place.size() == prefix.size() || place.size() > prefix.size() + 3) return -1;
    int n = 0;
    for (std::size_t i = prefix.size(); i < place.size(); i++) {
        if (place[i] < '0' || place[i] > '9') return -1;
        n = n * 10 + (place[i] - '0');
    }
    return n < 128 ? n : -1;
}

}  // namespace

std::vector<int>& addedDrumLines(int channel) {
    return lines()[channel];
}

bool addDrumLine(int channel, int key) {
    if (key < 0 || key > 127) return false;
    std::vector<int>& v = lines()[channel];
    if (std::find(v.begin(), v.end(), key) != v.end()) return false;
    v.push_back(key);
    return true;
}

void clearAddedDrumLines() {
    lines().clear();
}

void drumLinesToExtras(core::ProjectExtras* extras) {
    if (extras == nullptr) return;
    // drop what an earlier save or load left for these keys
    for (auto& u : extras->unknownKeys) {
        if (channelOfPlace(u.first) < 0 || !u.second.isObject() || u.second.find(kKey) == nullptr) continue;
        core::json::Value kept = core::json::Value::object();
        for (std::size_t i = 0; i < u.second.size(); i++)
            if (u.second.keys()[i] != kKey) kept.set(u.second.keys()[i], u.second.values()[i]);
        u.second = kept;
    }
    for (const auto& c : lines()) {
        if (c.second.empty() || c.first < 0) continue;
        core::json::Value list = core::json::Value::array();
        for (int key : c.second) list.push(core::json::Value::integer(key));
        core::json::Value obj = core::json::Value::object();
        obj.set(kKey, list);
        extras->unknownKeys.push_back(std::make_pair(std::string(kPlace) + std::to_string(c.first), obj));
    }
}

void drumLinesFromExtras(core::ProjectExtras* extras) {
    clearAddedDrumLines();
    if (extras == nullptr) return;
    for (auto& u : extras->unknownKeys) {
        const int channel = channelOfPlace(u.first);
        if (channel < 0 || !u.second.isObject()) continue;
        const core::json::Value* list = u.second.find(kKey);
        if (list == nullptr) continue;
        if (list->isArray())
            for (std::size_t i = 0; i < list->size() && i < 128; i++) {
                const core::json::Value& v = list->at(i);
                if (v.isNumber()) addDrumLine(channel, (int)v.asInt(-1));
            }
        core::json::Value kept = core::json::Value::object();
        for (std::size_t i = 0; i < u.second.size(); i++)
            if (u.second.keys()[i] != kKey) kept.set(u.second.keys()[i], u.second.values()[i]);
        u.second = kept;
    }
}

}  // namespace edifon::app::rack
