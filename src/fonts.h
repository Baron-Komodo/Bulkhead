#pragma once

// The game's typeface and typography subsystem.
//
// Modern naval RTS "Haze Gray" typography palette:
// Unified Eurostile family with squircle geometric forms and tabular numeric alignment:
// - Eurostile Bold Extended (Display): Main titles, victory/defeat banners, theatre stamps
// - Eurostile Bold (Header / Bold): Panel headers, command buttons, task force tags
// - Eurostile Medium / SemiBold: Action buttons, ship class titles, section markers
// - Eurostile Regular: Body copy, coach cards, descriptions, Watch Log lines
// - Eurostile Condensed: Tabular numbers ($4,900, +50/s), stats, reload and coordinate timers,
//   technical telemetry, coordinates and debug output

#include <map>
#include <string>

#include "raylib.h"

namespace sea {

enum class FontWeight {
  Regular = 0,    // Body copy, coach cards, descriptions (Eurostile-Regular.ttf)
  SemiBold = 1,   // Numerics, stats, readouts (Eurostile-Medium.ttf)
  Bold = 2,       // Command buttons, unit plates, titles (Eurostile-Bold.ttf)
  Display = 3,    // Screen titles, heraldic marks (Eurostile-BoldExtended.ttf)
  Header = 4,     // Panel headers, ledger captions (Eurostile-Bold.ttf)
  Italic = 5,     // Tooltips, footnotes (Eurostile-Regular.ttf)
  Mono = 6,       // Debug, telemetry, coordinates (Eurostile-Condensed.ttf)
  Condensed = 7   // High-density tabular figures, resource counters (Eurostile-Condensed.ttf)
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

  /// Anti-jitter tabular number renderer: fixed advance per digit cell.
  void drawTabular(const std::string& text, float x, float y, float pixelSize, Color color,
                   FontWeight weight = FontWeight::SemiBold, float cellWidth = 0.0f);

  /// Text with a hard dark outline behind it, giving painted RTS labels high contrast.
  void drawOutlined(const std::string& text, float x, float y, float pixelSize, Color color,
                    Color outline, FontWeight weight = FontWeight::Regular,
                    float thickness = 1.0f);

 private:
  std::string path_[8];
  std::map<int, Font> cache_;
};

}  // namespace sea
