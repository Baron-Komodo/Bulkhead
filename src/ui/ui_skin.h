#pragma once

// Bulkhead chrome: the drop-in look for the interface. A flat gunmetal shell, brass for
// anything the player can touch, and bone chart paper for map labels. Every helper is inline
// so a screen can use the language without the drawing code around it changing shape.

#include <algorithm>

#include "raylib.h"
#include "ui_assets.h"

namespace sea::ui {

namespace pal {
// Plot Room chart materials. Keep these separate from the chrome: geography is printed paper
// against layered water, while the panels remain gunmetal and brass.
inline constexpr Color Ocean = {7, 25, 31, 255};
inline constexpr Color Shelf1 = {11, 38, 48, 255};
inline constexpr Color Shelf2 = {16, 51, 64, 255};
inline constexpr Color Shelf3 = {22, 65, 79, 255};
inline constexpr Color CoastInk = {27, 42, 40, 255};
inline constexpr Color Paper = {212, 200, 168, 255};
inline constexpr Color PaperHi = {239, 227, 196, 255};
inline constexpr Color Hull = {20, 24, 27, 255};         // dark hull strip
inline constexpr Color Plate = {58, 64, 68, 255};        // raised deck plate
inline constexpr Color PlateHi = {94, 102, 106, 255};    // lit bevel
inline constexpr Color PlateLo = {9, 11, 13, 255};       // shadow bevel
inline constexpr Color Well = {16, 20, 23, 255};         // recessed well
inline constexpr Color Walnut = {58, 41, 29, 255};       // admiralty desk, lit grain
inline constexpr Color WalnutLo = {26, 18, 13, 255};     // desk shadow and planked header
inline constexpr Color Iron = {38, 41, 44, 255};         // gunmetal furniture
inline constexpr Color Parchment = {232, 213, 163, 255}; // aged chart paper
inline constexpr Color Brass = {168, 122, 52, 255};      // brass spine
inline constexpr Color BrassHi = {240, 192, 100, 255};   // lit brass
inline constexpr Color Ink = {26, 22, 15, 255};          // chart-paper ink
inline constexpr Color Text = {236, 233, 223, 255};      // warm bone
inline constexpr Color TextDim = {172, 175, 166, 255};   // muted bone
inline constexpr Color Steel = {142, 183, 201, 255};
inline constexpr Color Corsair = {192, 90, 62, 255};     // vermilion rival ensign
inline constexpr Color RivalOchre = {218, 148, 44, 255}; // distinct saffron ochre ensign, distinct from brass/warn
inline constexpr Color RivalSage = {110, 139, 122, 255}; // third rival signal
inline constexpr Color Player = {88, 162, 238, 255};     // player ownership
inline constexpr Color Ready = {124, 200, 116, 255};    // healthy / ready state
inline constexpr Color Reach = {79, 189, 144, 255};    // friendly range / radar phosphor
inline constexpr Color Warn = {240, 176, 64, 255};      // warning / contested
inline constexpr Color Alarm = {238, 88, 66, 255};      // invalid / danger only
inline constexpr Color RadarBg = {8, 29, 31, 255};
inline constexpr Color MenuSky = {8, 13, 17, 255};
inline constexpr Color MenuWater = {14, 31, 38, 255};
inline constexpr Color MenuHorizon = {41, 60, 66, 255};
inline constexpr Color MenuWake = {28, 45, 50, 255};
inline constexpr Color BlueprintBg = {20, 35, 40, 255};
inline constexpr Color BlueprintGrid = {56, 83, 84, 92};
inline constexpr Color BlueprintRule = {89, 139, 140, 180};
inline constexpr Color BlueprintSheet = {34, 55, 59, 255};
inline constexpr Color BlueprintAcquired = {36, 53, 42, 255};
inline constexpr Color BlueprintReady = {65, 55, 37, 255};
inline constexpr Color MenuShade = {4, 9, 12, 135};
inline constexpr Color ResearchGrid = {34, 39, 45, 255};
inline constexpr Color ResearchNode = {34, 45, 51, 255};  // unfunded technology plate
inline constexpr Color ResearchDone = {34, 70, 50, 255};
inline constexpr Color ResearchReady = {86, 66, 32, 255};
inline constexpr Color ModalShade = {0, 0, 0, 150};
inline constexpr Color SoftShade = {0, 0, 0, 64};
inline constexpr Color DebugPlate = {10, 14, 18, 190};
inline constexpr Color RadarCoast = {126, 150, 126, 150};
inline constexpr Color RadarSweep = {96, 174, 126, 150};
inline constexpr Color RadarPlayer = {98, 173, 216, 255};
inline constexpr Color RadarRival = {210, 111, 78, 255};
inline constexpr Color Shadow = {0, 0, 0, 110};
inline constexpr Color InactiveLamp = {30, 34, 36, 255};
inline constexpr Color SelectedRow = {76, 61, 39, 255};
inline constexpr Color HoverRow = {49, 55, 57, 255};
inline constexpr Color RivalSlate = {124, 143, 168, 255};
inline constexpr Color DevSlate = {18, 20, 22, 255};
inline constexpr Color SearchBg = {18, 22, 26, 255};
inline constexpr Color SignalAmber = {228, 180, 92, 190}; // unified with BrassHi at 75% alpha
inline constexpr Color Wake = {160, 210, 230, 110};
inline constexpr Color HullInk = {24, 20, 12, 255};
inline constexpr Color CargoPaper = {244, 246, 248, 255};
inline constexpr Color CargoBlue = {110, 156, 176, 255};
inline constexpr Color SignalRed = {220, 70, 70, 120};
inline constexpr Color SubmarineTint = {186, 206, 222, 255};
inline constexpr Color VesselTint = {255, 255, 255, 255};
inline constexpr Color WorldBg = {10, 14, 20, 255};
inline constexpr Color FrameSilver = {205, 205, 205, 255};
inline constexpr Color AttackTrace = {220, 70, 70, 120};
inline constexpr Color AttackHover = {240, 120, 90, 220};
inline constexpr Color AdmOverlay = {220, 190, 130, 220};
}  // namespace pal

namespace font {
// Standardised Admiralty type hierarchy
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

/// A raised deck plate: a drop shadow, a walnut face and a hard 1px bevel, finished with the
/// brass hairline that marks a fitted piece of furniture.
inline void plate(Rectangle r) {
  DrawRectangleRec({r.x + 2.0f, r.y + 3.0f, r.width, r.height}, pal::Shadow);
  DrawRectangleRec(r, pal::WalnutLo);
  drawTiled(materials().wood, r, Color{248, 234, 218, 255}, r.y * 0.35f);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, pal::Walnut);
  DrawLineEx({r.x, r.y}, {r.x, r.y + r.height - 1.0f}, 1.0f, pal::Walnut);
  DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::PlateLo);
  DrawLineEx({r.x + r.width - 1.0f, r.y}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::PlateLo);
  DrawLineEx({r.x + 1.0f, r.y + 1.0f}, {r.x + r.width - 2.0f, r.y + 1.0f}, 1.0f,
             Fade(pal::Brass, 0.45f));
}

/// A recessed well for list frames, readouts and text fields: the bevel is inverted.
inline void well(Rectangle r) {
  DrawRectangleRec(r, pal::Well);
  // A recess is read from its shading: the near walls throw a shadow into the well while the
  // far edge catches a thin light, so a readout looks cut into the desk, not painted on it.
  for (int i = 0; i < 3; ++i) {
    const float d = static_cast<float>(i);
    DrawLineEx({r.x + 1.0f, r.y + 1.0f + d}, {r.x + r.width - 2.0f, r.y + 1.0f + d}, 1.0f,
               Fade(BLACK, 0.30f - d * 0.09f));
    DrawLineEx({r.x + 1.0f + d, r.y + 1.0f}, {r.x + 1.0f + d, r.y + r.height - 2.0f}, 1.0f,
               Fade(BLACK, 0.22f - d * 0.06f));
  }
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

/// A restrained table row shared by catalogues and the command screens. Selection is a brass
/// datum mark; hover only lifts the row by one plate tone, keeping the information dominant.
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

/// A chart-paper label, for anything printed on the map itself.
inline void paperPlate(Rectangle r) {
  DrawRectangleRec({r.x + 2.0f, r.y + 2.0f, r.width, r.height}, pal::Shadow);
  drawTiled(materials().parchment, r, WHITE, r.x * 0.5f);
  DrawRectangleRec({r.x, r.y, r.width, 1.0f}, pal::Ink);
  DrawRectangleLinesEx(r, 1.0f, pal::Ink);
}

/// One cast brass rivet: a head, a shadow under it and a catchlight on the crown.
inline void rivet(Vector2 at, float radius = 2.0f) {
  const float r = std::max(1.0f, radius);
  DrawCircleV({at.x + 0.7f, at.y + 0.8f}, r + 0.6f, Fade(BLACK, 0.35f));
  DrawCircleV(at, r, pal::Brass);
  DrawCircleV({at.x - r * 0.28f, at.y - r * 0.30f}, std::max(0.7f, r * 0.40f),
              Fade(WHITE, 0.55f));
}

/// A forged brass rail, riveted at a fixed pitch: the edge between the chart and the console.
inline void brassRail(Rectangle r, bool rivets = true, float pitch = 34.0f) {
  DrawRectangleRec(r, pal::Brass);
  drawTiled(materials().brass, r, WHITE, r.x * 0.5f);
  if (r.height >= 2.0f) {
    DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, Fade(WHITE, 0.32f));
    DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
               1.0f, pal::PlateLo);
  }
  if (!rivets || r.height < 3.0f || pitch <= 0.0f) return;
  const float radius = std::min(1.8f, r.height * 0.30f);
  const float middle = r.y + r.height * 0.5f;
  for (float x = r.x + pitch * 0.5f; x < r.x + r.width; x += pitch) {
    rivet({x, middle}, radius);
  }
}

/// A brass frame around a panel or an instrument: four forged bands with corner rivets.
inline void brassFrame(Rectangle r, float thickness = 3.0f, bool rivets = true) {
  const float t = std::clamp(thickness, 1.0f, std::min(r.width, r.height) * 0.25f);
  const Texture2D& brass = materials().brass;
  drawTiled(brass, {r.x, r.y, r.width, t}, WHITE, r.x * 0.5f);
  drawTiled(brass, {r.x, r.y + r.height - t, r.width, t}, WHITE, r.x * 0.5f);
  drawTiled(brass, {r.x, r.y + t, t, r.height - t * 2.0f}, WHITE, r.y * 0.5f);
  drawTiled(brass, {r.x + r.width - t, r.y + t, t, r.height - t * 2.0f}, WHITE, r.y * 0.5f);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, Fade(WHITE, 0.30f));
  DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f},
             1.0f, pal::PlateLo);
  if (!rivets || t < 2.0f) return;
  const float inset = t * 0.5f;
  const float radius = std::min(2.0f, t * 0.55f);
  for (const Vector2 corner : {Vector2{r.x + inset, r.y + inset},
                               Vector2{r.x + r.width - inset, r.y + inset},
                               Vector2{r.x + inset, r.y + r.height - inset},
                               Vector2{r.x + r.width - inset, r.y + r.height - inset}}) {
    rivet(corner, radius);
  }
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

/// The alert grades for the toast stack, from the plot-room's common ink to the alarm
/// vermilion, so a bombardment can never share a shape with a saved game.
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
  return pal::BrassHi;
}

/// Floating chrome for the HUD layers (tooltip, toast stack, kill feed): one soft shadow,
/// one flat face, one hard edge. A half-step above the shell rather than a full panel, the
/// plate it casts is whatever the caller fades in.
inline void floatPlate(Rectangle r, Color edge = pal::PlateHi) {
  DrawRectangleRec({r.x + 3.0f, r.y + 4.0f, r.width, r.height}, pal::Shadow);
  DrawRectangleRec(r, pal::Plate);
  outlineChamfered(r, 2.0f, edge);
}

}  // namespace sea::ui
