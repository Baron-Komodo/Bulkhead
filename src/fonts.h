#pragma once

// The game's typeface and typography subsystem.
//
// Replaces the legacy Barlow Condensed only setup with an authentic Warcraft III /
// Age of Empires naval RTS typography palette:
// - Cinzel (Bold/Display): Regal Roman serif for screen titles, plaque headers, buttons
// - Crimson Pro (Header): Refined serif for panel titles and ledger plaques
// - Barlow Semi-Condensed (SemiBold): Crisp tabular numeric figures for resources & stats
// - Alegreya Sans (Regular/Italic): Humanist readable sans for body copy, notes, tooltips
// - JetBrains Mono (Mono): Monospaced technical data and coordinates

#include <map>
#include <string>

#include "raylib.h"

namespace sea {

enum class FontWeight {
  Regular = 0,    // Body copy, descriptions (AlegreyaSans-Regular.ttf)
  SemiBold = 1,   // Numerics, stats, readouts (BarlowSemiCondensed-SemiBold.ttf)
  Bold = 2,       // Display titles, major buttons (Cinzel.ttf)
  Display = 3,    // Screen titles, heraldic plaques (Cinzel.ttf)
  Header = 4,     // Panel headers, ledger captions (CrimsonPro.ttf)
  Italic = 5,     // Tooltips, footnotes (AlegreyaSans-Italic.ttf)
  Mono = 6        // Debug, telemetry, coordinates (JetBrainsMono.ttf)
};

class FontBook {
 public:
  /// Resolves the font files with fallback chains. Safe to call if files are missing.
  void load();

  /// The font rasterised at `pixelSize`. Loaded on first use and cached.
  const Font& get(FontWeight weight, float pixelSize);

  Vector2 measure(const std::string& text, float pixelSize,
                  FontWeight weight = FontWeight::Regular);
  void draw(const std::string& text, float x, float y, float pixelSize, Color color,
            FontWeight weight = FontWeight::Regular);

  /// Text with a hard dark outline behind it, giving painted RTS labels high contrast.
  void drawOutlined(const std::string& text, float x, float y, float pixelSize, Color color,
                    Color outline, FontWeight weight = FontWeight::Regular,
                    float thickness = 1.0f);

 private:
  std::string path_[7];
  std::map<int, Font> cache_;
};

}  // namespace sea
