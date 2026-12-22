// Small files of the program's own (edifon.ini, the layout) that are written while a person works: a thread writes
// them, so that the window does not stand still while a busy or sleeping disk takes its time. A write to the disk
// that must be complete (platform::writeFileAtomic flushes it) takes seconds on a computer that is loaded.
#pragma once
#include <string>

namespace edifon::app {

// Writes the text to the file soon. A text still waiting for the same file is replaced by this one. A file that cannot
// be written is passed over: these files are not worth a message.
void writeFileLater(const std::string& path, const std::string& text);
// Waits until everything given to writeFileLater is on the disk, and ends the thread. For the end of the program, and
// before one of these files is written directly. writeFileLater starts the thread again.
void finishLaterFiles();

}  // namespace edifon::app
