// Drawing what fitting would change: the report of fit_report.h as groups with counts and sentences, and the
// "Details" fold with the policies as switches. Shared by the chip change dialog and the MIDI import.
#pragma once
#include "app/windows/fit/fit_report.h"

namespace edifon::app::fit {

// The groups of a report in a scrolling area of the given height (0: as tall as the rows need). An empty report
// says "Nothing needs to change."
void drawReport(const Report& report, float height);

// A fold with the policies of FitOptions as switches; true when one was turned.
bool detailsFold(core::FitOptions* options, bool* open);

// The translation function of the interface, for makeReport.
const char* translate(const char* english);

}  // namespace edifon::app::fit
