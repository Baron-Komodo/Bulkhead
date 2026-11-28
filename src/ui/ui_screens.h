#pragma once

// Screen routing (master prompt v2, section 4.9).
//
// M1 owns the router's vocabulary and its transition clock. The per-screen dispatch is still
// App::draw until the screens migrate one at a time; screenFromName lets the screenshot
// harness name a surface the router understands.

#include <string>

#include "ui_core.h"

namespace sea::ui {

/// Maps the harness's screen names ("port", "nav", "modules", ...) onto router ids.
/// Unknown names fall back to Map, so a typo in a capture command is a chart capture rather
/// than an error.
ScreenId screenFromName(const std::string& name);

/// Advances the transition clock. Called by UI_BeginFrame.
void UI_Route(UIContext& context);

}  // namespace sea::ui
