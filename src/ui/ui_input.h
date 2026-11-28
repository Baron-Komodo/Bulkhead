#pragma once

// The bridge between raylib and the UI context (master prompt v2, section 4.4).
//
// Everything here touches raylib input; every *rule* the input produces lives in ui_core so
// it can be tested with a synthetic mouse. Keyboard focus and the hotkey map are thin
// wrappers for the same reason: the map itself is data, and the lookup is tested headlessly.

#include <cstdint>

#include "ui_core.h"

namespace sea::ui {

/// Snapshots the pointer and wheel for one frame.
void ReadInput(InputState& out);

/// Fires at most one bound hotkey this frame. Returns false when nothing was pressed or when
/// a modal owns the keyboard.
bool DispatchHotkeys(UIContext& context, uint64_t& commandId);

/// Moves the focus ring through `focusables` (Tab / Shift+Tab, d-pad left/right). Wraps at
/// both ends, and focuses the first widget when nothing is focused yet.
void FocusStep(UIContext& context, bool forward, const uint64_t* focusables, int count);

}  // namespace sea::ui
