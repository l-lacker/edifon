// The two things the Inspector asks of Windows: where the cursor is, and that is all.
#pragma once

namespace edifon::app::inspector {

// The cursor's place in the client area of a window (a handle as void*), in pixels. False when it cannot be told.
bool clientCursor(void* window, float* x, float* y);

}  // namespace edifon::app::inspector
