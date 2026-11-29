#pragma once

// Design tokens for the rebuilt interface (master prompt v2, section 2).
//
// These are locked values: screens read the tokens, never literals. The chrome primitives
// that paint them live in ui_skin.h, which is the old flat "Plot Room" skin; this header is
// only the data the widgets and the layout engine agree on. The two are separate so a theme
// can be swapped without every call site changing shape.

#include <cstdint>

#include "raylib.h"

namespace sea::ui::theme {

// --------------------------------------------------------------------------- //
// Colour
// --------------------------------------------------------------------------- //
// The shell's colours live in one place: `sea::ui::pal` in ui_skin.h. There is deliberately no
// second palette here. The walnut / brass / parchment material set this header used to carry
// was replaced by the flat Haze Gray steel tokens, and a duplicate would only let the two
// drift apart.

// --------------------------------------------------------------------------- //
// Metrics
// --------------------------------------------------------------------------- //

inline constexpr float Sp1 = 4.0f;
inline constexpr float Sp2 = 8.0f;
inline constexpr float Sp3 = 12.0f;
inline constexpr float Sp4 = 16.0f;
inline constexpr float Sp5 = 24.0f;
inline constexpr float Sp6 = 32.0f;
inline constexpr float Sp7 = 48.0f;

/// Only used where a 9-slice cannot be scaled (the fallback silhouette).
inline constexpr float RadiusSmall = 3.0f;
inline constexpr float RadiusMedium = 6.0f;
inline constexpr float RadiusLarge = 10.0f;

inline constexpr float StrokeThin = 1.0f;
inline constexpr float StrokeMedium = 2.0f;
inline constexpr float StrokeHeavy = 3.0f;

inline constexpr float Elevation1 = 2.0f;
inline constexpr float Elevation2 = 4.0f;
inline constexpr float Elevation3 = 8.0f;

// --------------------------------------------------------------------------- //
// Motion (seconds). The shell's entrances are quick, small and settle hard.
// --------------------------------------------------------------------------- //

inline constexpr float TimeFast = 0.10f;
inline constexpr float TimeBase = 0.18f;
inline constexpr float TimeSlow = 0.32f;
inline constexpr float TimeScreen = 0.45f;

// --------------------------------------------------------------------------- //
// Type roles. Sizes are in 1080p design pixels; the font stack itself is resolved by
// FontBook, which rasterises on demand and shares one texture per weight and size.
// --------------------------------------------------------------------------- //

enum class FontRole { Display = 0, Header = 1, Body = 2, Numeric = 3, Caption = 4, Mono = 5 };

struct TypeSize {
  float large;
  float medium;
  float small;
};

inline constexpr TypeSize Display = {40.0f, 28.0f, 22.0f};
inline constexpr TypeSize Header = {24.0f, 20.0f, 16.0f};
inline constexpr TypeSize Body = {18.0f, 16.0f, 14.0f};

// --------------------------------------------------------------------------- //
// Per-harbour theming
// --------------------------------------------------------------------------- //
// Not built, and deliberately absent rather than stubbed: five walnut-and-brass variants lived
// here and nothing drew them. Haze Gray is one identity, and a harbour that changes the shell's
// paint is a decision for when there is something to say with it.

}  // namespace sea::ui::theme
