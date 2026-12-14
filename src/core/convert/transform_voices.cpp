// The part of the tidy transform that has to look inside voices. It is a file of its own because the voice model and the
// target limits both define a VoiceKind, so that no file can include voice.h and fit.h together.
#include "core/convert/transform_internal.h"

#include "core/model/voice.h"

namespace edifon::core {

long long mergeEqualVoices(std::vector<std::shared_ptr<const Voice>>* voices, std::vector<int>* target) {
    target->assign(voices->size(), 0);
    std::vector<std::shared_ptr<const Voice>> kept;
    long long merged = 0;
    for (std::size_t i = 0; i < voices->size(); i++) {
        int found = -1;
        const std::shared_ptr<const Voice>& v = (*voices)[i];
        if (v != nullptr)
            for (std::size_t k = 0; k < kept.size(); k++)
                if (kept[k] != nullptr && sameParameters(*kept[k], *v) && kept[k]->place == v->place) {
                    found = (int)k;
                    break;
                }
        if (found >= 0) {
            (*target)[i] = found;
            merged++;
        } else {
            (*target)[i] = (int)kept.size();
            kept.push_back(v);
        }
    }
    if (merged > 0) *voices = kept;
    return merged;
}

}  // namespace edifon::core
