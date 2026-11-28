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

struct Palette {
  // Materials
  Color walnutDark{0x2B, 0x1E, 0x16, 255};
  Color walnutMid{0x3A, 0x2A, 0x1F, 255};
  Color walnutLight{0x4A, 0x36, 0x28, 255};
  Color brassDark{0x8A, 0x6B, 0x2E, 255};
  Color brass{0xC9, 0xA2, 0x4B, 255};
  Color brassLight{0xE3, 0xC1, 0x6A, 255};
  Color parchment{0xE8, 0xD5, 0xA3, 255};
  Color parchmentDim{0xC9, 0xB4, 0x82, 255};
  Color iron{0x2A, 0x2A, 0x2E, 255};
  Color ink{0x1A, 0x12, 0x0C, 255};

  // Signals
  Color danger{0x8B, 0x2E, 0x2E, 255};
  Color success{0x4E, 0x7A, 0x3A, 255};
  Color warning{0xD9, 0x8A, 0x2B, 255};
  Color info{0x3E, 0x6E, 0x8A, 255};

  // Text
  Color textOnWood{0xE8, 0xD5, 0xA3, 255};
  Color textOnParchment{0x2B, 0x1E, 0x16, 255};
  Color textMuted{0x9A, 0x87, 0x60, 255};
  Color textDisabled{0x6B, 0x5C, 0x40, 255};
  Color outline{0x0E, 0x0A, 0x06, 255};
};

/// The desk the whole shell is built on.
inline constexpr Palette kAdmiralty{};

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
// Theming: one palette plus the fittings that make a place feel like itself.
// --------------------------------------------------------------------------- //

struct Theme {
  const char* name = "Admiralty";
  Palette palette{};
  Color accent{0xC9, 0xA2, 0x4B, 255};   // trim, actionable marks
  Color crest{0xE3, 0xC1, 0x6A, 255};    // faction mark
};

enum class ThemeId { Admiralty = 0, FishingQuay = 1, NavalBase = 2, PirateHaven = 3, RoyalCourt = 4 };

/// A theme for a harbour's flag. The router cross-fades between them over TimeScreen once
/// the screen work lands; for now it is a pure lookup so callers can be written against it.
inline Theme themeFor(ThemeId id) {
  Theme result;
  switch (id) {
    case ThemeId::FishingQuay:
      result.name = "Fishing Quay";
      result.accent = {0x6F, 0x8E, 0x7C, 255};   // weathered teal paint
      result.crest = {0xA8, 0xC0, 0xA6, 255};
      break;
    case ThemeId::NavalBase:
      result.name = "Naval Base";
      result.palette.walnutDark = {0x1E, 0x22, 0x26, 255};
      result.palette.walnutMid = {0x2A, 0x30, 0x36, 255};
      result.palette.walnutLight = {0x38, 0x40, 0x48, 255};
      result.accent = {0x8B, 0x2E, 0x2E, 255};   // crimson trim
      result.crest = {0xC8, 0xC2, 0xB4, 255};
      break;
    case ThemeId::PirateHaven:
      result.name = "Pirate Haven";
      result.palette.walnutDark = {0x22, 0x1A, 0x14, 255};
      result.accent = {0xB8, 0xAC, 0x92, 255};   // bone
      result.crest = {0x8B, 0x2E, 0x2E, 255};
      break;
    case ThemeId::RoyalCourt:
      result.name = "Royal Court";
      result.palette.walnutDark = {0xE8, 0xD5, 0xA3, 255};  // ivory ground
      result.palette.walnutMid = {0xC9, 0xB4, 0x82, 255};
      result.palette.walnutLight = {0xF2, 0xE6, 0xC4, 255};
      result.palette.textOnWood = {0x2B, 0x1E, 0x16, 255};
      result.accent = {0xE3, 0xC1, 0x6A, 255};
      result.crest = {0x3E, 0x4E, 0x7A, 255};   // navy
      break;
    case ThemeId::Admiralty:
      break;
  }
  return result;
}

}  // namespace sea::ui::theme
