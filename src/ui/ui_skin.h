#pragma once

// Bulkhead chrome: "Haze Gray". Painted steel, stencil ink and a quiet dark plot.
//
// There are no materials here any more. The shell used to be walnut plates, forged brass rails
// and parchment notes, baked as tileable textures and repeated across every panel; that is
// replaced by flat plates, 1px rules and a signal yellow reserved for what the player can act
// on. Nothing in this file draws a gradient, a texture, a rivet or a glow.
//
// Every helper is inline, so a screen can use the language without the drawing code around it
// changing shape.

#include <algorithm>

#include "raylib.h"

namespace sea::ui {

namespace pal {
// Haze Gray. The token names are older than the palette: a token keeps its name so no call site
// changes shape, but read them by role, not by the material they are named after.
//   WalnutLo ......... panel body
//   Walnut ........... raised plate, the lit edge of a panel
//   Brass / BrassHi .. "you can or should act": selection, orders, hotkey caps. Not decoration.
//   Parchment ........ secondary text on steel
//   Paper ............ map land
//   PaperHi .......... bone: neutral and unclaimed
//   Ink .............. ink on yellow, and the dark casing under a contact
//   Alarm ............ something is hurting or blocking you
//   Player ........... yours
//   TextDim .......... information, and nothing else

// The chart. Water is the dark field; land sits a tone above it rather than below, so coastlines
// read at theatre zoom without the sheet turning cream.
inline constexpr Color Ocean = {15, 29, 37, 255};       // #0F1D25
inline constexpr Color Shelf1 = {18, 34, 43, 255};
inline constexpr Color Shelf2 = {21, 39, 48, 255};
inline constexpr Color Shelf3 = {24, 44, 53, 255};
inline constexpr Color CoastInk = {110, 122, 119, 255}; // #6E7A77, lighter than the land
inline constexpr Color Paper = {42, 48, 51, 255};       // #2A3033 land
inline constexpr Color PaperHi = {184, 189, 176, 255};  // #B8BDB0 bone

// Steel.
inline constexpr Color Hull = {18, 24, 28, 255};        // #12181C deck, list row base
inline constexpr Color Plate = {42, 53, 59, 255};       // #2A353B raised plate
inline constexpr Color PlateHi = {74, 86, 92, 255};     // lit bevel
inline constexpr Color PlateLo = {9, 13, 16, 255};      // shadow bevel
inline constexpr Color Well = {14, 20, 24, 255};        // #0E1418 recessed well
inline constexpr Color Walnut = {42, 53, 59, 255};      // raised plate edge
inline constexpr Color WalnutLo = {29, 38, 43, 255};    // #1D262B panel body
inline constexpr Color Iron = {38, 41, 44, 255};        // gunmetal furniture

// Type.
inline constexpr Color Text = {230, 236, 235, 255};     // #E6ECEB foam
inline constexpr Color TextDim = {214, 222, 222, 255};  // #D6DEDE secondary copy in near-white
inline constexpr Color Parchment = {169, 182, 185, 255}; // #A9B6B9 haze

// Signals. Yellow means act, vermilion means you are being hurt or blocked, blue means yours,
// grey means information. Colour never carries allegiance on its own: shapes do.
inline constexpr Color Brass = {245, 197, 24, 255};     // #F5C518 intent
inline constexpr Color BrassHi = {255, 214, 74, 255};   // intent, lit
inline constexpr Color Ink = {20, 17, 10, 255};         // #14110A ink on intent
inline constexpr Color Player = {91, 170, 232, 255};    // #5BAAE8 yours
inline constexpr Color Steel = {130, 156, 168, 255};    // route casing
inline constexpr Color Corsair = {242, 88, 62, 255};    // #F2583E hostile
inline constexpr Color RivalOchre = {232, 154, 46, 255}; // second rival
inline constexpr Color RivalSage = {140, 160, 152, 255}; // third rival
inline constexpr Color Ready = {106, 180, 124, 255};    // healthy / researched
inline constexpr Color Reach = {96, 170, 150, 255};     // reach ring
inline constexpr Color Warn = {232, 154, 46, 255};      // #E89A2E contested, amber
inline constexpr Color Alarm = {242, 88, 62, 255};      // #F2583E invalid, danger

// Instruments and shell surfaces.
inline constexpr Color RadarBg = {13, 24, 30, 255};
inline constexpr Color MenuSky = {9, 14, 18, 255};
inline constexpr Color MenuWater = {15, 29, 37, 255};
inline constexpr Color MenuHorizon = {42, 53, 59, 255};
inline constexpr Color MenuWake = {28, 45, 52, 255};
inline constexpr Color BlueprintBg = {16, 22, 28, 255};
inline constexpr Color BlueprintGrid = {58, 74, 84, 92};
inline constexpr Color BlueprintRule = {96, 124, 140, 180};
inline constexpr Color BlueprintSheet = {28, 38, 46, 255};
inline constexpr Color BlueprintAcquired = {34, 66, 52, 255};
inline constexpr Color BlueprintReady = {86, 66, 32, 255};
inline constexpr Color MenuShade = {4, 9, 12, 135};
inline constexpr Color ResearchGrid = {30, 38, 45, 255};
inline constexpr Color ResearchNode = {29, 38, 43, 255};  // unfunded technology plate
inline constexpr Color ResearchDone = {34, 70, 50, 255};
inline constexpr Color ResearchReady = {86, 66, 32, 255};
inline constexpr Color ModalShade = {0, 0, 0, 150};
inline constexpr Color SoftShade = {0, 0, 0, 64};
inline constexpr Color DebugPlate = {10, 14, 18, 190};
inline constexpr Color RadarCoast = {92, 108, 112, 255};
inline constexpr Color RadarSweep = {96, 174, 126, 150};
inline constexpr Color RadarPlayer = {120, 190, 239, 255};
inline constexpr Color RadarRival = {255, 138, 116, 255};
inline constexpr Color Shadow = {0, 0, 0, 140};
inline constexpr Color InactiveLamp = {42, 53, 59, 255};
inline constexpr Color SelectedRow = {38, 50, 58, 255};
inline constexpr Color HoverRow = {34, 44, 50, 255};
inline constexpr Color RivalSlate = {124, 143, 168, 255};
inline constexpr Color DevSlate = {18, 20, 22, 255};
inline constexpr Color SearchBg = {14, 20, 24, 255};
inline constexpr Color SignalAmber = {245, 197, 24, 190};
inline constexpr Color Wake = {160, 210, 230, 110};
inline constexpr Color HullInk = {20, 17, 10, 255};
inline constexpr Color CargoPaper = {230, 236, 235, 255};
inline constexpr Color CargoBlue = {110, 156, 176, 255};
inline constexpr Color SignalRed = {242, 88, 62, 120};
inline constexpr Color SubmarineTint = {186, 206, 222, 255};
inline constexpr Color VesselTint = {255, 255, 255, 255};
inline constexpr Color WorldBg = {9, 14, 18, 255};
inline constexpr Color FrameSilver = {205, 205, 205, 255};
inline constexpr Color AttackTrace = {242, 88, 62, 120};
inline constexpr Color AttackHover = {255, 138, 116, 220};
inline constexpr Color AdmOverlay = {220, 190, 130, 220};
}  // namespace pal

namespace font {
// Standardised type hierarchy
inline constexpr float Title = 24.0f;      // Main screen / modal primary title
inline constexpr float Header = 20.0f;     // Panel headers & prominent captions
inline constexpr float SubHeader = 16.0f;  // Section headings & prominent values
inline constexpr float Body = 16.0f;       // Primary content & form inputs
inline constexpr float Meta = 14.0f;       // Micro badges, readouts & status tags
}  // namespace font

namespace detail {

/// The eight points of a rectangle with its four corners cut off, clockwise from the top left.
inline void chamferPoints(Rectangle r, float cut, Vector2 (&points)[8]) {
  const float c = std::min({cut, r.width * 0.5f, r.height * 0.5f});
  points[0] = {r.x + c, r.y};
  points[1] = {r.x + r.width - c, r.y};
  points[2] = {r.x + r.width, r.y + c};
  points[3] = {r.x + r.width, r.y + r.height - c};
  points[4] = {r.x + r.width - c, r.y + r.height};
  points[5] = {r.x + c, r.y + r.height};
  points[6] = {r.x, r.y + r.height - c};
  points[7] = {r.x, r.y + c};
}

}  // namespace detail

/// A panel: a flat painted plate with one darker rule along the bottom and right and one
/// lighter edge along the top and left. No shadow, no texture - the plate is the surface, and
/// the contrast inside it belongs to the content.
inline void plate(Rectangle r) {
  DrawRectangleRec(r, pal::WalnutLo);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, pal::Plate);
  DrawLineEx({r.x, r.y}, {r.x, r.y + r.height - 1.0f}, 1.0f, pal::Plate);
  DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::PlateLo);
  DrawLineEx({r.x + r.width - 1.0f, r.y}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::PlateLo);
}

/// A recessed well for list frames, readouts and text fields: the plate rules invert.
inline void well(Rectangle r) {
  DrawRectangleRec(r, pal::Well);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, pal::PlateLo);
  DrawLineEx({r.x, r.y}, {r.x, r.y + r.height - 1.0f}, 1.0f, pal::PlateLo);
  DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::Plate);
  DrawLineEx({r.x + r.width - 1.0f, r.y}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::Plate);
}

/// Indicator lamp: suppressed per TO_FIX_UI.md ("remove all the little circle of color in header part or any part")
inline void lamp(Vector2 /*at*/, bool /*on*/, Color /*color*/, float /*radius*/) {
  // Kept as no-op to eliminate colored dot clutter across all screens.
}

/// A segmented gauge: a dark chamber split into lit and unlit blocks, each one filling from the
/// left so a nearly empty bar still shows its last block creeping up.
inline void segBar(Rectangle bar, float fraction, Color color, int segments) {
  const int count = std::max(1, segments);
  const float gap = 2.0f;
  const float width = (bar.width - gap * static_cast<float>(count - 1)) /
                      static_cast<float>(count);
  if (width <= 0.0f) {
    DrawRectangleRec(bar, color);
    return;
  }

  const float clamped = std::clamp(fraction, 0.0f, 1.0f);
  for (int i = 0; i < count; ++i) {
    const Rectangle segment{bar.x + static_cast<float>(i) * (width + gap), bar.y, width,
                            bar.height};
    DrawRectangleRec(segment, pal::Well);

    const float start = static_cast<float>(i) / static_cast<float>(count);
    const float end = static_cast<float>(i + 1) / static_cast<float>(count);
    if (clamped >= end) {
      DrawRectangleRec(segment, color);
    } else if (clamped > start) {
      const float filled = (clamped - start) * static_cast<float>(count);
      DrawRectangleRec({segment.x, segment.y, segment.width * filled, segment.height}, color);
    }
    // Every cell wears a hard dark rim, so a health, damage or progress bar always reads as
    // a row of bordered blocks rather than one smooth strip.
    DrawRectangleLinesEx(segment, 1.0f, Color{17, 17, 17, 255});
  }
}

/// A filled rectangle with its corners cut: the button and tab silhouette.
///
/// DrawTriangleFan treats the first point as the centre of the fan, so the perimeter is fed
/// in after a centre vertex (and closed) rather than passed as a bare eight-point loop.
inline void fillChamfered(Rectangle r, float cut, Color color) {
  Vector2 perimeter[8];
  detail::chamferPoints(r, cut, perimeter);
  Vector2 fan[10];
  fan[0] = {r.x + r.width * 0.5f, r.y + r.height * 0.5f};
  // Reverse the clockwise perimeter: the 2D batch can inherit backface culling from the 3D
  // hull previews, and clockwise fans are then dropped entirely.
  for (int i = 0; i < 8; ++i) fan[i + 1] = perimeter[7 - i];
  fan[9] = perimeter[7];
  DrawTriangleFan(fan, 10, color);
}

/// A 1px outline around the same cut-corner silhouette.
inline void outlineChamfered(Rectangle r, float cut, Color color) {
  Vector2 points[8];
  detail::chamferPoints(r, cut, points);
  for (int i = 0; i < 8; ++i) {
    DrawLineEx(points[i], points[(i + 1) % 8], 1.0f, color);
  }
}

/// A restrained table row shared by catalogues and the command screens. Selection is the
/// intent yellow on the edge; hover only lifts the row by one plate tone.
inline void listRow(Rectangle r, bool selected, bool hovered) {
  const Color face = selected ? pal::SelectedRow
                              : (hovered ? pal::HoverRow : pal::Hull);
  fillChamfered(r, 3.0f, face);
  outlineChamfered(r, 3.0f, selected ? pal::BrassHi : pal::PlateLo);
}

/// The chart symbol for one of the player's own harbours: a ring, shank, stock and two flukes.
inline void chartAnchor(Vector2 at, float radius, Color color) {
  const float r = std::max(4.0f, radius);
  DrawCircleLinesV({at.x, at.y - r * 0.62f}, r * 0.22f, color);
  DrawLineEx({at.x, at.y - r * 0.40f}, {at.x, at.y + r * 0.78f}, 1.6f, color);
  DrawLineEx({at.x - r * 0.38f, at.y - r * 0.20f}, {at.x + r * 0.38f, at.y - r * 0.20f}, 1.6f,
             color);
  DrawLineEx({at.x - r * 0.62f, at.y + r * 0.30f}, {at.x, at.y + r * 0.78f}, 1.6f, color);
  DrawLineEx({at.x + r * 0.62f, at.y + r * 0.30f}, {at.x, at.y + r * 0.78f}, 1.6f, color);
}

/// Four L-shaped corner brackets around a selection. `arm` is the length of each leg.
inline void brackets(Rectangle r, Color color, float arm = 7.0f) {
  const float a = std::min({arm, r.width * 0.5f, r.height * 0.5f});
  const float x1 = r.x + r.width;
  const float y1 = r.y + r.height;
  DrawLineEx({r.x, r.y}, {r.x + a, r.y}, 1.6f, color);
  DrawLineEx({r.x, r.y}, {r.x, r.y + a}, 1.6f, color);
  DrawLineEx({x1, r.y}, {x1 - a, r.y}, 1.6f, color);
  DrawLineEx({x1, r.y}, {x1, r.y + a}, 1.6f, color);
  DrawLineEx({r.x, y1}, {r.x + a, y1}, 1.6f, color);
  DrawLineEx({r.x, y1}, {r.x, y1 - a}, 1.6f, color);
  DrawLineEx({x1, y1}, {x1 - a, y1}, 1.6f, color);
  DrawLineEx({x1, y1}, {x1, y1 - a}, 1.6f, color);
}

/// A note printed on the chart: a dark plate so a label never becomes the brightest thing on
/// the map, with one lit rule along its top edge. Text on it is Text, not Ink.
inline void notePlate(Rectangle r) {
  DrawRectangleRec(r, Fade(pal::Hull, 0.90f));
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, Fade(pal::PlateHi, 0.55f));
  DrawRectangleLinesEx(r, 1.0f, Fade(pal::PlateLo, 0.85f));
}

/// The rule that separates the chart from the console: a single lit line, no rail, no rivets.
inline void ruleRail(Rectangle r, bool = true, float = 0.0f) {
  DrawRectangleRec(r, pal::Well);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, pal::Plate);
}

/// A flat frame around a panel or an instrument: one rule, lit on top and dark below.
/// The trailing parameters are the old rivet switch and pitch, kept so call sites stay put.
inline void plateFrame(Rectangle r, float thickness = 1.0f, bool = true) {
  const float t = std::clamp(thickness, 1.0f, std::min(r.width, r.height) * 0.25f);
  DrawRectangleLinesEx(r, t, pal::Plate);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, pal::PlateHi);
}

/// The four combat statistics, each with its own authored stencil. One glyph family is used
/// wherever a figure is read: port panels, shipyard class cards, fleet readouts.
enum class StatKind { Health = 0, Defense = 1, Attack = 2, Power = 3 };

/// Draws the stencil for a combat statistic at `at`, sized to `size` pixels. Hard strokes only,
/// so it sits in the same family as the chart symbols and module glyphs.
inline void statGlyph(StatKind kind, Vector2 at, float size, Color color) {
  const float s = std::max(6.0f, size);
  auto line = [&](float x0, float y0, float x1, float y1, float w = 1.7f) {
    DrawLineEx({at.x + x0 * s, at.y + y0 * s}, {at.x + x1 * s, at.y + y1 * s}, w, color);
  };
  switch (kind) {
    case StatKind::Health:  // hull, waterline and two watertight bulkheads
      line(-0.52f, -0.34f, 0.52f, -0.34f, 1.9f);
      line(-0.52f, -0.34f, -0.64f, 0.22f, 1.9f);
      line(0.52f, -0.34f, 0.64f, 0.22f, 1.9f);
      line(-0.64f, 0.22f, -0.26f, 0.48f, 1.9f);
      line(0.64f, 0.22f, 0.26f, 0.48f, 1.9f);
      line(-0.26f, 0.48f, 0.26f, 0.48f, 1.9f);
      line(0.0f, -0.34f, 0.0f, 0.46f, 1.1f);
      line(-0.34f, 0.02f, 0.34f, 0.02f, 1.1f);
      break;
    case StatKind::Defense:  // shield with a centre seam
      line(-0.5f, -0.5f, 0.5f, -0.5f);
      line(-0.5f, -0.5f, -0.4f, 0.3f);
      line(0.5f, -0.5f, 0.4f, 0.3f);
      line(-0.4f, 0.3f, 0.0f, 0.62f);
      line(0.4f, 0.3f, 0.0f, 0.62f);
      line(0.0f, -0.5f, 0.0f, 0.48f, 1.1f);
      break;
    case StatKind::Attack:  // crosshair over a shell burst
      DrawCircleLinesV({at.x, at.y}, s * 0.52f, color);
      line(0.0f, -0.72f, 0.0f, -0.34f);
      line(0.0f, 0.34f, 0.0f, 0.72f);
      line(-0.72f, 0.0f, -0.34f, 0.0f);
      line(0.34f, 0.0f, 0.72f, 0.0f);
      DrawCircleV({at.x, at.y}, std::max(1.4f, s * 0.13f), color);
      break;
    case StatKind::Power:  // chevron bolt
      line(0.16f, -0.6f, -0.34f, 0.06f);
      line(-0.34f, 0.06f, 0.06f, 0.06f);
      line(0.06f, 0.06f, -0.16f, 0.62f);
      line(-0.16f, 0.62f, 0.36f, -0.1f);
      line(0.36f, -0.1f, -0.04f, -0.1f);
      line(-0.04f, -0.1f, 0.16f, -0.6f);
      break;
  }
}

/// The alert grades for the toast stack, from plain information to the alarm vermilion, so a
/// bombardment can never share a shape with a saved game.
enum class Severity { Info = 0, Good = 1, Warn = 2, Alarm = 3 };

inline Color severityColor(Severity severity) {
  switch (severity) {
    case Severity::Good:
      return pal::Ready;
    case Severity::Warn:
      return pal::Warn;
    case Severity::Alarm:
      return pal::Alarm;
    case Severity::Info:
      break;
  }
  // Information is grey. Only something the player can act on earns the intent yellow.
  return pal::PlateHi;
}

/// Floating chrome for the HUD layers (tooltip, toast stack, kill feed): the one place a shadow
/// is still used, because these float over the chart rather than sitting in the shell.
inline void floatPlate(Rectangle r, Color edge = pal::PlateHi) {
  DrawRectangleRec({r.x + 3.0f, r.y + 4.0f, r.width, r.height}, pal::Shadow);
  DrawRectangleRec(r, pal::Plate);
  outlineChamfered(r, 2.0f, edge);
}

}  // namespace sea::ui
