// What transform.cpp takes from transform_voices.cpp.
#pragma once
#include <memory>
#include <vector>

#include "core/model/song.h"

namespace edifon::core {

// Merges voices that have the same parameters and place into the first of them. target[i] is where voice i went.
// Returns how many were merged; the list is replaced only when some were.
long long mergeEqualVoices(std::vector<std::shared_ptr<const Voice>>* voices, std::vector<int>* target);

}  // namespace edifon::core
