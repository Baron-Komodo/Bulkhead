#include "ui.h"

#include <iostream>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <sstream>
#include <unordered_map>
#include <utility>

#include "cargo.h"
#include "research.h"
#include "rlgl.h"
#include "save.h"
#include "ui_anim.h"
#include "ui/ui_core.h"
#include "ui/ui_skin.h"
#include "voyage.h"


namespace sea {

// Definition for the static member declared in App: the shell's pointer artwork path.
std::string App::cursor;

  namespace {


// The interface is laid out in "design" pixels and rendered a little larger, so the same
// labels and icons read on a high-resolution display without rewriting every position. Text
// and artwork share the same bump; the bars grow with the text so nothing is clipped.
constexpr float kUiTextScale = 1.26f;
constexpr float kUiIconScale = 1.24f;
constexpr float kTopBar = 64.0f;
constexpr float kBottomBar = 56.0f;
// How long an armament chip stays lit after one of its mounts fires.
constexpr double kArmamentFlashMs = 220.0;

// Severity grades for the alert stack, matching ui::Severity's ordering by index.
constexpr int kToastInfo = 0, kToastGood = 1, kToastWarn = 2, kToastAlarm = 3;

// --- Entrance keys -----------------------------------------------------------
// Named identities for the surfaces that slide or fade in when they open. Numbers are pick
// for picking, anything 0 is reserved for "unset".
constexpr unsigned long long kAnimMenu = 0xADA1ULL;
constexpr unsigned long long kAnimPause = 0xADA2ULL;
constexpr unsigned long long kAnimNavPanel = 0xADA3ULL;
constexpr unsigned long long kAnimPortPanel = 0xADA4ULL;
constexpr unsigned long long kAnimModulePopup = 0xADA5ULL;
constexpr unsigned long long kAnimArmament = 0xADA6ULL;
constexpr unsigned long long kAnimShipyard = 0xADA7ULL;
constexpr unsigned long long kAnimVesselCard = 0xADA8ULL;
constexpr unsigned long long kAnimInboxPanel = 0xADA9ULL;
// Salts for shared controls whose marker state is keyed by hand.
constexpr unsigned long long kSaltFireControl = 0xADB1ULL;
constexpr unsigned long long kSaltFleetTabs = 0xADB2ULL;
constexpr unsigned long long kSaltShipyardSort = 0xADB3ULL;
constexpr unsigned long long kSaltFleetFilters = 0xADB4ULL;

// Widget identity for the ledger: the same rectangle keeps its transition state between
// frames, a rebuilt one starts fresh, and a salt separates controls laid out on the same
// rectangle.
unsigned long long keyOf(Rectangle r, unsigned long long salt = 0) {
  unsigned long long hash = salt * 0x9E3779B97F4A7C15ULL + 0x2545F4914F6CDD1DULL;
  const float values[4] = {r.x, r.y, r.width, r.height};
  for (const float value : values) {
    unsigned int bits = 0;
    static_assert(sizeof(bits) == sizeof(value), "32-bit float expected");
    std::memcpy(&bits, &value, sizeof(bits));
    hash ^= bits;
    hash *= 1099511628211ULL;
  }
  return hash;
}

Color severityTone(int severity) {
  return ui::severityColor(static_cast<ui::Severity>(std::clamp(severity, 0, 3)));
}

// Image and flag helpers, defined below the shipyard/modal code so every screen can use them.
const Texture2D* cachedPhoto(const std::string& path);
/// One icon from data/icon, fitted inside `box` and tinted. False when the artwork is missing,
/// so a caller can fall back to its authored stencil.
bool drawIconByName(const std::string& name, Rectangle box, Color tint);
const Texture2D* flagForOrigin(const std::string& origin);
void drawFlag(const Texture2D& flag, Rectangle box);
/// Draws an admiral's portrait, cropped to fill `box` without stretching it. Missing artwork
/// falls back to the officer's initials on a dark plate.
void drawAdmiralPortrait(const Admiral& admiral, Rectangle box);

// Defined below; the menu's picture scan needs it before that.
std::string lower(std::string value);

// --- Home screen artwork ------------------------------------------------------
// The menu opens on a scene, not on a dialog. Pictures dropped into data/asset/background are
// used as they are; the game ships none, so a painted seascape stands in. Either way the choice
// is drawn once per run, so two launches do not open on the same frame.
struct MenuArt {
  std::string path = "asset/background/homescreen.jpg";  // data-relative path of backdrop
  int variant = 0;   // which painted composition: ship placement on the horizon
  int palette = 0;   // which painted light: dusk, overcast or night
};

MenuArt pickMenuArt() {
  static MenuArt art;
  static bool chosen = false;
  if (chosen) return art;
  chosen = true;

  std::vector<std::string> pictures;
  const std::string folder = resolveDataFile("asset/background");
  if (DirectoryExists(folder.c_str())) {
    const FilePathList files = LoadDirectoryFiles(folder.c_str());
    for (unsigned i = 0; i < files.count; ++i) {
      const std::string path = files.paths[i];
      const size_t slash = path.find_last_of("/\\");
      const std::string file = slash == std::string::npos ? path : path.substr(slash + 1);
      const std::string ext = lower(file.size() > 4 ? file.substr(file.size() - 4) : file);
      if (ext == ".png" || ext == ".jpg" || ext == ".bmp") {
        pictures.push_back("asset/background/" + file);
      }
    }
    UnloadDirectoryFiles(files);
  }
  if (!pictures.empty()) {
    const int pick = GetRandomValue(0, static_cast<int>(pictures.size()) - 1);
    art.path = pictures[static_cast<size_t>(pick)];
  } else {
    art.path = "asset/background/homescreen.jpg";
  }
  art.variant = GetRandomValue(0, 2);
  art.palette = GetRandomValue(0, 2);
  return art;
}

Color mixColor(Color from, Color to, float t) {
  const float k = std::clamp(t, 0.0f, 1.0f);
  return Color{static_cast<unsigned char>(from.r + (to.r - from.r) * k),
               static_cast<unsigned char>(from.g + (to.g - from.g) * k),
               static_cast<unsigned char>(from.b + (to.b - from.b) * k), 255};
}

/// A picture over the whole window, cropped to cover it rather than stretched out of shape.
void drawCover(const Texture2D& texture, Rectangle area) {
  if (texture.width <= 0 || texture.height <= 0) return;
  const float imageAspect = static_cast<float>(texture.width) / static_cast<float>(texture.height);
  const float areaAspect = area.width / area.height;
  Rectangle source{0.0f, 0.0f, static_cast<float>(texture.width),
                   static_cast<float>(texture.height)};
  if (imageAspect > areaAspect) {
    source.width = source.height * areaAspect;
    source.x = (static_cast<float>(texture.width) - source.width) * 0.5f;
  } else {
    source.height = source.width / areaAspect;
    source.y = (static_cast<float>(texture.height) - source.height) * 0.5f;
  }
  DrawTexturePro(texture, source, area, {0.0f, 0.0f}, 0.0f, WHITE);
}

/// The painted stand-in: banded sky, a low sun, banded water and one two-masted ship lying on
/// the horizon. Flat shapes only, so it belongs to the same world as the chart.
void drawPaintedSeascape(const MenuArt& art, Rectangle area) {
  struct Light {
    Color skyTop, skyHorizon, sun, seaFar, seaNear, hull;
  };
  static const Light kLight[3] = {
      {{12, 22, 34, 255}, {188, 124, 76, 255}, {248, 216, 152, 255}, {44, 66, 78, 255},
       {8, 22, 30, 255}, {14, 16, 18, 255}},
      {{26, 32, 38, 255}, {140, 148, 146, 255}, {230, 228, 212, 255}, {72, 84, 86, 255},
       {20, 30, 34, 255}, {12, 14, 16, 255}},
      {{6, 10, 20, 255}, {34, 56, 82, 255}, {206, 224, 236, 255}, {18, 34, 52, 255},
       {4, 10, 16, 255}, {8, 10, 12, 255}},
  };
  const Light& light = kLight[art.palette % 3];
  const float horizon = area.y + area.height * (0.56f + 0.04f * static_cast<float>(art.variant));

  const int skyBands = 44;
  const float skyBand = (horizon - area.y) / static_cast<float>(skyBands);
  for (int i = 0; i < skyBands; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(skyBands - 1);
    DrawRectangleRec({area.x, area.y + skyBand * static_cast<float>(i), area.width,
                      skyBand + 1.0f}, mixColor(light.skyTop, light.skyHorizon, t * t));
  }

  const float sunX = area.x + area.width * (art.variant == 2 ? 0.34f : 0.7f);
  const float sunY = horizon - area.height * 0.07f;
  for (int ring = 3; ring >= 1; --ring) {
    DrawCircleV({sunX, sunY},
                area.height * 0.035f * static_cast<float>(ring + 1), Fade(light.sun, 0.10f));
  }
  DrawCircleV({sunX, sunY}, area.height * 0.035f, light.sun);

  const int seaBands = 48;
  const float seaBand = (area.y + area.height - horizon) / static_cast<float>(seaBands);
  for (int i = 0; i < seaBands; ++i) {
    const float t = static_cast<float>(i) / static_cast<float>(seaBands - 1);
    DrawRectangleRec({area.x, horizon + seaBand * static_cast<float>(i), area.width,
                      seaBand + 1.0f}, mixColor(light.seaFar, light.seaNear, t));
  }
  DrawLineEx({area.x, horizon}, {area.x + area.width, horizon}, 1.0f, Fade(light.sun, 0.5f));

  // The sun path on the water: strokes that widen and fade as the water comes closer.
  for (int i = 1; i <= 14; ++i) {
    const float t = static_cast<float>(i) / 14.0f;
    const float y = horizon + (area.y + area.height - horizon) * t * t;
    const float half = area.width * (0.010f + 0.055f * t);
    DrawLineEx({sunX - half, y}, {sunX + half, y}, 1.0f,
               Fade(light.sun, 0.22f * (1.0f - t) + 0.04f));
  }

  // One ship lying on the horizon: hull, two masts, a yard and a bowsprit. It never moves; the
  // menu's own chrome is the only thing allowed to animate.
  const float shipX = area.x + area.width * (art.variant == 0 ? 0.73f : 0.78f);
  const float shipY = horizon + area.height * 0.055f;
  const float s = area.height * 0.075f;
  DrawTriangle({shipX - s, shipY}, {shipX + s, shipY}, {shipX + s * 0.55f, shipY + s * 0.30f},
               light.hull);
  DrawTriangle({shipX - s, shipY}, {shipX + s * 0.55f, shipY + s * 0.30f},
               {shipX - s * 0.55f, shipY + s * 0.30f}, light.hull);
  DrawLineEx({shipX - s * 0.32f, shipY}, {shipX - s * 0.32f, shipY - s * 1.5f}, 2.0f, light.hull);
  DrawLineEx({shipX + s * 0.34f, shipY}, {shipX + s * 0.34f, shipY - s * 1.2f}, 2.0f, light.hull);
  DrawLineEx({shipX - s * 0.58f, shipY - s * 0.95f}, {shipX + s * 0.5f, shipY - s * 1.05f}, 1.0f,
             light.hull);
  DrawLineEx({shipX + s * 0.9f, shipY}, {shipX + s * 1.3f, shipY - s * 0.24f}, 1.5f, light.hull);
}

// The shell palette: brushed gunmetal with hard 1px bevels, an amber highlight and a cold
// steel-blue for counters. It is deliberately flat and utilitarian rather than glowy - the
// dialogs of StarCraft, the menus of Unreal and the VGUI skin in Counter-Strike all read as
// machined metal, not neon glass.
constexpr Color kSteelTop    = ui::pal::Plate;
constexpr Color kSteelBottom = ui::pal::Hull;
constexpr Color kSteelFlat   = ui::pal::Plate;
constexpr Color kSteelSunk   = ui::pal::Well;
constexpr Color kBevelHi     = ui::pal::PlateHi;
constexpr Color kBevelLo     = ui::pal::PlateLo;
constexpr Color kPanelLight  = ui::pal::Plate;

constexpr Color kAccent      = ui::pal::BrassHi;   // brass = "you can touch this"
constexpr Color kGold        = ui::pal::BrassHi;
constexpr Color kSteel       = ui::pal::Steel;
constexpr Color kText        = ui::pal::Text;
constexpr Color kMuted       = ui::pal::TextDim;
constexpr Color kGreen       = ui::pal::Ready;
constexpr Color kBlue        = ui::pal::Player;
constexpr Color kRed         = ui::pal::Alarm;
constexpr Color kBot         = ui::pal::Corsair;
constexpr Color kNeutralPort = ui::pal::PaperHi;
constexpr Color kShadow      = ui::pal::Shadow;
constexpr Color kRivalPalette[] = {ui::pal::Corsair, ui::pal::RivalOchre, ui::pal::RivalSage,
                                   ui::pal::RivalSlate};

Color rivalColor(const std::string& name) {
  unsigned hash = 2166136261u;
  for (unsigned char c : name) {
    hash ^= c;
    hash *= 16777619u;
  }
  return kRivalPalette[hash % (sizeof(kRivalPalette) / sizeof(kRivalPalette[0]))];
}

// --- Chrome primitives ------------------------------------------------------ //

/// Transitional helper for old menu calls; new surfaces should use the shared plot-room palette.
void gradientV(Rectangle r, Color top, Color bottom) {
  const Color average{static_cast<unsigned char>((top.r + bottom.r) / 2),
                      static_cast<unsigned char>((top.g + bottom.g) / 2),
                      static_cast<unsigned char>((top.b + bottom.b) / 2), 255};
  ui::fillChamfered(r, 4.0f, average);
}

void raisedPanel(Rectangle r) { ui::plate(r); }
void sunkenPanel(Rectangle r) { ui::well(r); }

/// Dark hull strip. Titles are drawn over it. It is furniture rather than a signal: no
/// coloured spine and no lamp, only the two hard rules that set it off the plate.
void headerStrip(Rectangle r) {
  // A planked drawer front: the same walnut as the desk, closed along its foot with a brass
  // rule, so a panel's title band belongs to the furniture instead of hovering over it.
  DrawRectangleRec(r, ui::pal::WalnutLo);
  ui::drawTiled(ui::materials().wood, r, Color{214, 196, 176, 255}, r.x * 0.5f);
  DrawLineEx({r.x, r.y}, {r.x + r.width - 1.0f, r.y}, 1.0f, Fade(WHITE, 0.10f));
  DrawLineEx({r.x, r.y + r.height - 1.0f}, {r.x + r.width - 1.0f, r.y + r.height - 1.0f}, 2.0f,
             ui::pal::Brass);
}

std::string number(double value) {
  const long long rounded = static_cast<long long>(std::llround(value));
  std::string digits = std::to_string(rounded < 0 ? -rounded : rounded);
  std::string grouped;
  int count = 0;
  for (auto it = digits.rbegin(); it != digits.rend(); ++it) {
    if (count == 3) {
      grouped.push_back(',');
      count = 0;
    }
    grouped.push_back(*it);
    ++count;
  }
  std::reverse(grouped.begin(), grouped.end());
  return (rounded < 0 ? "-" : "") + grouped;
}

std::string moneyText(double value) { return "$" + number(value); }

// Fixed two-decimal rendering, used for the passive income readout so it does not print the
// raw double's trailing digits.
std::string twoDecimals(double value) {
  std::string sign;
  if (value > 0.0f){
    sign = "+";
  }
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%.2f", value);
  return sign + std::string(buffer);
}

std::string lower(std::string value) {
  std::transform(value.begin(), value.end(), value.begin(),
                 [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
  return value;
}

bool match(const std::string& query, const std::vector<std::string>& values) {
  const std::string needle = lower(query);
  if (needle.empty()) return true;
  for (const std::string& value : values) {
    if (lower(value).find(needle) != std::string::npos) return true;
  }
  return false;
}

/// Whether a naval class belongs to the port's nation: its origin country, or one of its
/// recorded operators, names that country. Same-nation classes are the ones the shipyard
/// builds without an import surcharge.
bool navalFromNation(const NavalVessel& vessel, const std::string& iso2,
                     const std::string& nationName) {
  const std::string navies = lower(vessel.navies);
  auto names = [&](const std::string& name) {
    const std::string needle = lower(name);
    return !needle.empty() &&
           (lower(vessel.origin) == needle || navies.find(needle) != std::string::npos);
  };
  if (names(nationName)) return true;

  // A handful of nations are spelled differently in the scraped naval data, so their ISO2
  // code accepts the naval spelling as well.
  static const std::pair<const char*, const char*> kAliases[] = {
      {"US", "United States"}, {"RU", "Russia"}, {"KR", "South Korea"},
      {"KP", "North Korea"},   {"TR", "Turkey"},
  };
  for (const auto& alias : kAliases) {
    if (iso2 == alias.first && names(alias.second)) return true;
  }
  return false;
}

struct Row {
  int id = -1;
  std::string title;
  std::string meta;
  std::string warning;
  bool disabled = false;
};

std::string trimTo(const std::string& text, size_t maxChars) {
  if (text.size() <= maxChars) return text;
  return text.substr(0, maxChars - 1) + "...";
}

/// The power of a battery: the sum of its mounts' power, the same figure the fleet readouts
/// use. For a harbour this is its own battery, never the scraped `attack` rating twice over.
float batteryPower(const std::vector<Armament>& mounts) {
  float total = 0.0f;
  for (const Armament& mount : mounts) total += mount.power;
  return total;
}

/// The furthest reach of a battery, in game kilometres: 0 when nothing is mounted.
float batteryReachKm(const std::vector<Armament>& mounts) {
  float best = 0.0f;
  for (const Armament& mount : mounts) best = std::max(best, weaponRangeKm(mount));
  return best;
}

/// The map is equirectangular at a scale in pixels per degree, and a degree of latitude is
/// about 111.32 km, so a game reach converts straight to a screen radius.
float reachRadiusPixels(const MapView& map, float reachKm) {
  return std::max(0.0f, reachKm) / 111.32f * map.scale();
}

/// Small stencil-like module glyphs drawn from the same hard strokes as the chart symbols.
/// Each silhouette is distinct; labels remain in the tooltip rather than being reduced to initials.
/// The icon file that stands for a port module, or nullptr for the blanking plate.
const char* moduleIconName(int id) {
  switch (id) {
    case 1: return "module_jammer";
    case 2: return "module_shipyard";
    case 3: return "cargo";
    case 4: return "warship";
    case 5: return "stat_defense";
    case 6: return "module_tower";
    case 7: return "module_torpedo";
    default: return nullptr;
  }
}

void drawModuleGlyph(int id, Vector2 c, float size, Color color) {
  const float s = size;
  // Authored artwork first; the stencil below remains the fallback for a build without icons.
  const char* icon = moduleIconName(id);
  if (icon != nullptr &&
      drawIconByName(icon, {c.x - s * 0.75f, c.y - s * 0.75f, s * 1.5f, s * 1.5f}, color)) {
    return;
  }
  auto line = [&](float x0, float y0, float x1, float y1, float width = 2.0f) {
    DrawLineEx({c.x + x0 * s, c.y + y0 * s}, {c.x + x1 * s, c.y + y1 * s}, width, color);
  };
  switch (id) {
    case 1: // signal jammer: aerial and interrupted transmission arcs
      line(0, 0.2f, 0, 0.9f); line(-0.25f, 0.9f, 0.25f, 0.9f);
      DrawCircleLinesV({c.x, c.y - s * 0.15f}, s * 0.35f, color);
      line(-0.4f, -0.45f, -0.1f, -0.15f); line(0.1f, -0.15f, 0.4f, -0.45f);
      break;
    case 2: // shipyard: gantry over a hull
      line(-0.55f, -0.5f, 0.45f, -0.5f); line(-0.35f, -0.5f, -0.35f, 0.4f);
      line(0.35f, -0.5f, 0.35f, 0.25f); line(-0.35f, 0.15f, 0.05f, 0.15f);
      line(-0.55f, 0.55f, 0.45f, 0.55f); line(-0.55f, 0.55f, -0.38f, 0.8f);
      line(-0.38f, 0.8f, 0.28f, 0.8f); line(0.28f, 0.8f, 0.45f, 0.55f);
      break;
    case 3: // commercial port: stacked cargo marks
      for (int row = 0; row < 2; ++row)
        for (int col = 0; col < 2; ++col)
          ui::outlineChamfered({c.x + (-0.48f + col * 0.52f) * s,
                                c.y + (-0.48f + row * 0.52f) * s, 0.42f * s, 0.42f * s},
                               2.0f, color);
      break;
    case 4: // artillery: trunnion and elevated barrel
      DrawCircleLinesV({c.x - 0.1f * s, c.y + 0.15f * s}, 0.3f * s, color);
      line(-0.1f, 0.05f, 0.48f, -0.5f, 3.0f); line(-0.35f, 0.55f, 0.2f, 0.55f);
      break;
    case 5: // shielding: plated shield and central seam
      line(-0.5f, -0.48f, 0.5f, -0.48f); line(-0.5f, -0.48f, -0.38f, 0.35f);
      line(0.5f, -0.48f, 0.38f, 0.35f); line(-0.38f, 0.35f, 0, 0.7f);
      line(0.38f, 0.35f, 0, 0.7f); line(0, -0.48f, 0, 0.55f);
      break;
    case 6: // control tower: mast, bridge and radar sweep
      line(-0.25f, 0.7f, -0.1f, -0.5f); line(0.25f, 0.7f, 0.1f, -0.5f);
      line(-0.28f, 0.2f, 0.28f, 0.2f); line(-0.18f, -0.1f, 0.18f, -0.1f);
      line(-0.35f, -0.55f, 0.35f, -0.55f); line(0, -0.55f, 0.45f, -0.8f);
      break;
    case 7: // torpedo: narrow body and fins
      line(-0.55f, 0, 0.35f, 0); line(0.35f, 0, 0.55f, -0.15f);
      line(0.35f, 0, 0.55f, 0.15f); line(-0.35f, 0, -0.48f, -0.2f);
      line(-0.35f, 0, -0.48f, 0.2f); break;
    default: // unknown slot: blanking plate, four corner fasteners
      ui::outlineChamfered({c.x - s * 0.52f, c.y - s * 0.42f, s * 1.04f, s * 0.84f}, 3.0f,
                            color);
      for (float x : {-0.38f, 0.38f})
        for (float y : {-0.28f, 0.28f}) DrawCircleV({c.x + x * s, c.y + y * s}, 1.5f, color);
      break;
  }
}

/// The green -> amber -> red ramp a health readout fills with as it drops. A full bar reads
/// healthy, a half bar is a warning and the last third is critical, the same language the RTS
/// shells use for a unit's hit points.
Color healthRamp(float fraction) {
  if (fraction > 0.66f) return kGreen;
  if (fraction > 0.33f) return kGold;
  return kRed;
}

/// Segmented gauge with a dark frame (was a smooth pill).
void healthBar(Rectangle bar, float fraction) {
  const float clamped = std::max(0.0f, std::min(1.0f, fraction));
  DrawRectangleRec({bar.x - 1.0f, bar.y - 1.0f, bar.width + 2.0f, bar.height + 2.0f}, kBevelLo);
  ui::segBar(bar, clamped, healthRamp(clamped), std::max(6, static_cast<int>(bar.width / 6.0f)));
}

/// Watertight cells for a hull or fleet. Damage floods inward from the bow (rightmost cell),
/// so the readout feels like ship status rather than a generic website progress bar.
void compartmentBoard(Rectangle bounds, float fraction, int cellCount = 8) {
  const int count = std::max(1, cellCount);
  const float clamped = std::clamp(fraction, 0.0f, 1.0f);
  const float gap = 2.0f;
  const float cellWidth = (bounds.width - gap * static_cast<float>(count - 1)) / count;
  const float lit = clamped * count;
  for (int i = 0; i < count; ++i) {
    const Rectangle cell{bounds.x + i * (cellWidth + gap), bounds.y, cellWidth, bounds.height};
    const float fill = std::clamp(lit - static_cast<float>(count - 1 - i), 0.0f, 1.0f);
    const float cut = std::min(2.0f, bounds.height * 0.3f);
    ui::fillChamfered(cell, cut, ui::pal::Well);
    if (fill > 0.0f) {
      Rectangle wet{cell.x, cell.y, cell.width * fill, cell.height};
      ui::fillChamfered(wet, cut, fill >= 0.999f ? healthRamp(clamped) : Fade(healthRamp(clamped), 0.55f));
    }
    ui::outlineChamfered(cell, cut, ui::pal::PlateLo);
  }
}

}  // namespace

bool App::init() {
  fonts_.load();
  catalog_.loadPorts(resolveDataFile("ports.json"));
  catalog_.loadVessels(resolveDataFile("vessels.json"));
  catalog_.loadNavalShips(resolveDataFile("military_vessels.json"));
  catalog_.loadCountryCodes(resolveDataFile("country_codes_V202601.json"));
  catalog_.loadTrade(resolveDataFile("trade_summary.json"));
  router_.loadGrid(resolveDataFile("sea-grid.json"));
  map_.load(resolveDataFile("countries-low.geojson"), resolveDataFile("lakes.geojson"));
  // Bakes the naval hull sprites; needs the window's GL context, so it runs after init.
  naval_.load();
  // The explosion sheets, likewise loaded once the window has a GL context.
  combat_.load();

  game_.attach(&catalog_, &router_);
  game_.newGame();
  combat_.reset();

  savePath_ = defaultSavePath();

  App::cursor = "data/cursor/basic.png";

  dataLoaded_ = catalog_.ports().empty() == false && router_.ready();
  if (!dataLoaded_) {
    showToast("Game data could not be loaded. Check the data/ directory.", kToastWarn);
  } else {
    showToast("Welcome. Click a port to claim it, then open Navigation.");
  }
  return true;
}

bool App::shouldClose() const { return quitRequested_ || WindowShouldClose(); }

// ---------------------------------------------------------------------------
// Start menu
// ---------------------------------------------------------------------------

void App::drawStartMenu() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Rectangle screen{0.0f, 0.0f, width, height};

  // Full-bleed background artwork (homescreen.jpg)
  const MenuArt art = pickMenuArt();
  const Texture2D* picture = art.path.empty() ? nullptr : cachedPhoto(art.path);
  if (picture != nullptr) {
    drawCover(*picture, screen);
  } else {
    drawPaintedSeascape(art, screen);
  }

  // Atmospheric nautical vignette and dark gradient (Age of Empires 3 style)
  DrawRectangleGradientV(0, 0, static_cast<int>(width), static_cast<int>(height * 0.35f),
                         Fade(BLACK, 0.65f), Fade(BLACK, 0.05f));
  DrawRectangleGradientV(0, static_cast<int>(height * 0.65f), static_cast<int>(width),
                         static_cast<int>(height * 0.35f), Fade(BLACK, 0.05f), Fade(BLACK, 0.85f));

  if (animStart_.find(kAnimMenu) == animStart_.end()) {
    animRestart(kAnimMenu);
  }
  const float entrance = anim::outCubic(animIn(kAnimMenu, 600.0));

  // The Grand Admiralty War Plaque (Age of Empires III / Warcraft III style)
  const float plaqueW = std::min(460.0f, width - 40.0f);
  const float plaqueH = std::min(580.0f, height - 60.0f);
  const float plaqueX = std::max(40.0f, width * 0.10f + (1.0f - entrance) * -60.0f);
  const float plaqueY = (height - plaqueH) * 0.5f;
  const Rectangle plaque{plaqueX, plaqueY, plaqueW, plaqueH};

  // Deep shadow behind plaque
  DrawRectangleRec({plaque.x + 8.0f, plaque.y + 12.0f, plaque.width, plaque.height}, Fade(BLACK, 0.70f));
  // Carved dark walnut desk plate
  ui::plate(plaque);
  // Outer riveted brass frame
  ui::brassFrame(plaque, 4.0f, true);
  // Inset fine brass rule
  ui::brassFrame({plaque.x + 8.0f, plaque.y + 8.0f, plaque.width - 16.0f, plaque.height - 16.0f}, 1.5f, false);

  // Plaque Header & Title
  float y = plaque.y + 28.0f;
  drawIconByName("ui_plot", {plaque.x + (plaque.width - 44.0f) * 0.5f, y, 44.0f, 44.0f}, ui::pal::BrassHi);
  y += 50.0f;

  labelCentered("BULKHEAD", {plaque.x, y, plaque.width, 50.0f}, 46.0f, ui::pal::BrassHi, FontWeight::Bold);
  y += 52.0f;

  labelCentered("ADMIRALTY COMMAND", {plaque.x, y, plaque.width, 22.0f}, 16.0f, ui::pal::Parchment, FontWeight::SemiBold);
  y += 20.0f;
  labelCentered("MARITIME THEATRE WARFARE", {plaque.x, y, plaque.width, 18.0f}, 13.0f, ui::pal::TextDim, FontWeight::Regular);
  y += 24.0f;

  ui::brassRail({plaque.x + 36.0f, y, plaque.width - 72.0f, 3.0f}, true, 26.0f);
  y += 24.0f;

  // Chunky Tactile RTS Action Buttons
  const float buttonW = plaque.width - 64.0f;
  const float buttonX = plaque.x + 32.0f;
  const float buttonH = 48.0f;
  const float buttonGap = 14.0f;

  // 1. COMMISSION FLEET (Primary Action)
  if (dataLoaded_) {
    const float pulse = anim::breathe(nowMs_, 1500.0, 0.35f, 0.85f);
    ui::outlineChamfered({buttonX - 2.0f, y - 2.0f, buttonW + 4.0f, buttonH + 4.0f}, 6.0f,
                         Fade(ui::pal::BrassHi, pulse));
  }
  if (button({buttonX, y, buttonW, buttonH}, "COMMISSION FLEET", dataLoaded_, true)) {
    startMenu_ = false;
    commissionOpen_ = true;
    commissionCountry_.clear();
    commissionNationScroll_ = 0.0f;
  }
  y += buttonH + buttonGap;

  // 2. RESUME OPERATIONS
  const bool hasSave = FileExists(savePath_.c_str());
  if (button({buttonX, y, buttonW, buttonH}, "RESUME OPERATIONS", dataLoaded_ && hasSave, false)) {
    std::string error;
    if (loadGame(game_, savePath_, error, nowMs_)) {
      startMenu_ = false;
      combat_.reset();
      showToast("Naval operations resumed.", kToastGood);
    } else {
      showToast("No active campaign record found.", kToastWarn);
    }
  }
  y += buttonH + buttonGap;

  // 3. ARCHIVES
  if (button({buttonX, y, buttonW, buttonH}, "NAVAL ARCHIVES", dataLoaded_, false)) {
    showToast("Bulkhead: Naval Strategy RTS · Command fleets, capture ports, dominate trade routes.");
  }
  y += buttonH + buttonGap;

  // 4. RETIRE / QUIT
  if (button({buttonX, y, buttonW, buttonH}, "RETIRE / QUIT", true, false)) {
    quitRequested_ = true;
  }
  y += buttonH + buttonGap + 8.0f;

  // Footer status inside plaque
  if (!dataLoaded_) {
    labelCentered("Game data missing from data/ directory.",
                  {plaque.x, y, plaque.width, 18.0f}, 13.0f, kRed, FontWeight::Bold);
  } else {
    labelCentered("SELECT AN ACTION TO COMMENCE",
                  {plaque.x, y, plaque.width, 18.0f}, 12.0f, ui::pal::TextDim, FontWeight::SemiBold);
  }

  // Version stamp in bottom corner of screen
  label("BULKHEAD  ·  NAVAL STRATEGY SIMULATION  ·  EARLY ACCESS", 24.0f, height - 26.0f, 13.0f,
        ui::pal::TextDim, FontWeight::SemiBold);
}

// ---------------------------------------------------------------------------
// Pause menu
// ---------------------------------------------------------------------------

void App::drawPauseMenu() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  // The pause plate arrives with a quick fade and a small drop from above, so the freeze is
  // felt rather than just announced.
  const float open = anim::outCubic(animIn(kAnimPause, 180.0));
  const Color shade{ui::pal::ModalShade.r, ui::pal::ModalShade.g, ui::pal::ModalShade.b,
                    static_cast<unsigned char>(ui::pal::ModalShade.a * open)};
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), shade);

  const float panelW = std::min(420.0f, width - 40.0f);
  const float panelH = 340.0f;
  const Rectangle panel{(width - panelW) * 0.5f,
                        (height - panelH) * 0.5f - (1.0f - open) * 14.0f, panelW, panelH};
  raisedPanel(panel);
  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f});
  labelOutlined("ALL STOP", panel.x + 22.0f, panel.y + 8.0f, 18.0f, kText);
  label("PAUSED", panel.x + panel.width - 22.0f - measureText("PAUSED", 13.0f, FontWeight::Bold).x,
        panel.y + 11.0f, 13.0f, kAccent, FontWeight::Bold);

  const float buttonW = panel.width - 44.0f;
  const float buttonX = panel.x + 22.0f;
  float y = panel.y + 52.0f;

  // The overlay owns the pointer while it is up, so normal widgets behind it stay inert.
  uiModalBypass_ = true;
  if (button({buttonX, y, buttonW, 40.0f}, "Resume", true, true) ||
      IsKeyPressed(KEY_ENTER)) {
    pauseMenu_ = false;
  }
  y += 48.0f;
  if (button({buttonX, y, buttonW, 34.0f}, "Save", true)) {
    pauseMenu_ = false;
    const bool saved = saveGame(game_, savePath_);
    showToast(saved ? "Saved." : "Could not write the save file.", saved ? kToastGood : kToastWarn);
  }
  y += 42.0f;
  if (button({buttonX, y, buttonW, 34.0f}, "Load", true)) {
    pauseMenu_ = false;
    std::string error;
    if (loadGame(game_, savePath_, error, nowMs_)) {
      combat_.reset();
      showToast("Loaded.", kToastGood);
    } else {
      showToast(error, kToastAlarm);
    }
  }
  y += 42.0f;
  if (button({buttonX, y, buttonW, 34.0f}, "Main menu", true)) {
    pauseMenu_ = false;
    startMenu_ = true;
    navigationOpen_ = false;
    claimListOpen_ = false;
    modulePopupPortId_ = 0;
    armamentPortId_ = 0;
    shipyardPortId_ = 0;
    infoVessel_ = nullptr;
    selectedPort_ = nullptr;
    selectedNaval_.clear();
    boxSelecting_ = false;
    focusField_ = -1;
    toastQueue_.clear();
    screen_ = Screen::Map;
  }
  uiModalBypass_ = false;

  labelCentered("ESC / Enter resumes", {panel.x, panel.y + panel.height - 28.0f, panel.width, 18.0f},
                12.0f, kMuted, FontWeight::SemiBold);
}

// ---------------------------------------------------------------------------
// Widgets
// ---------------------------------------------------------------------------

void App::label(const std::string& text, float x, float y, float size, Color color,
                FontWeight weight) {
  fonts_.draw(text, x, y, size * kUiTextScale, color, weight);
}

void App::labelCentered(const std::string& text, Rectangle bounds, float size, Color color,
                        FontWeight weight) {
  const Vector2 measured = measureText(text, size, weight);
  label(text, bounds.x + (bounds.width - measured.x) * 0.5f,
        bounds.y + (bounds.height - measured.y) * 0.5f, size, color, weight);
}

void App::labelOutlined(const std::string& text, float x, float y, float size, Color color,
                        FontWeight weight) {
  fonts_.drawOutlined(text, x, y, size * kUiTextScale, color, Color{10, 7, 5, 205}, weight,
                      1.0f);
}

void App::labelCenteredOutlined(const std::string& text, Rectangle bounds, float size,
                                Color color, FontWeight weight) {
  const Vector2 measured = measureText(text, size, weight);
  labelOutlined(text, bounds.x + (bounds.width - measured.x) * 0.5f,
                bounds.y + (bounds.height - measured.y) * 0.5f, size, color, weight);
}

Vector2 App::measureText(const std::string& text, float size, FontWeight weight) {
  return fonts_.measure(text, size * kUiTextScale, weight);
}

std::vector<std::string> App::wrapText(const std::string& text, float size, float maxWidth) {
  std::istringstream words(text);
  std::vector<std::string> lines;
  std::string word;
  std::string line;
  while (words >> word) {
    const std::string candidate = line.empty() ? word : line + " " + word;
    if (!line.empty() && measureText(candidate, size).x > maxWidth) {
      lines.push_back(line);
      line = word;
    } else {
      line = candidate;
    }
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

bool App::button(Rectangle bounds, const std::string& text, bool enabled, bool primary) {
  const bool interactive = enabled && (uiModalBypass_ || !pauseMenu_);
  const bool underPointer = CheckCollisionPointRec(GetMousePosition(), bounds);
  const bool hovered = interactive && underPointer;
  const bool pressed = hovered && IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  // The transition state follows the rectangle's identity, so the lift eases in and decays
  // at the same cadence instead of snapping on and off.
  hoverEase(keyOf(bounds, 0x0005), hovered);

  Color paint = primary ? ui::pal::Brass : ui::pal::Plate;
  if (!interactive) paint = ui::pal::Hull;
  else if (hovered) paint = primary ? ui::pal::BrassHi : ui::pal::PlateHi;

  Rectangle face = bounds;
  if (pressed) {  // the button sinks one pixel and darkens
    face.y += 1.0f;
    face.height -= 1.0f;
    paint = Color{static_cast<unsigned char>(paint.r * 3 / 4),
                  static_cast<unsigned char>(paint.g * 3 / 4),
                  static_cast<unsigned char>(paint.b * 3 / 4), 255};
  } else if (hovered) {  // anything that can be touched lifts off the deck by a pixel
    face.y -= 1.0f;
  }

  constexpr float kCut = 4.0f;
  ui::fillChamfered(face, kCut, paint);
  ui::outlineChamfered(face, kCut, ui::pal::PlateLo);
  // A dark line along the inside of the foot deepens the face into a cast plate rather than a
  // flat colour chip; it is the same bevel language as the desk around it.
  DrawLineEx({face.x + kCut, face.y + face.height - 2.0f},
             {face.x + face.width - kCut, face.y + face.height - 2.0f}, 1.0f,
             Fade(BLACK, 0.28f));
  // A lit top edge: enabled chrome catches the deck light, disabled chrome does not.
  if (interactive && !pressed) {
    DrawLineEx({face.x + kCut + 1.0f, face.y + 1.0f},
               {face.x + face.width - kCut - 2.0f, face.y + 1.0f}, 1.0f,
               Fade(WHITE, hovered ? 0.26f : 0.18f));
  }
  // A soft brass halo while a primary button is hot, so the goal button is findable when the
  // eye crosses a column of secondary text-buttons.
  if (hovered && !pressed) {
    ui::outlineChamfered({face.x - 2.0f, face.y - 2.0f, face.width + 4.0f, face.height + 4.0f},
                         kCut + 2.0f, Fade(primary ? ui::pal::BrassHi : ui::pal::PlateHi, 0.35f));
  }

  const Color textColor = !interactive ? kMuted : (primary ? ui::pal::Ink : kText);
  labelCentered(text, face, primary ? 16.0f : 15.0f, textColor, FontWeight::SemiBold);

  if (underPointer && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    clickConsumed_ = true;
    return interactive;
  }
  return false;
}

bool App::textField(int id, Rectangle bounds, std::string& text, const std::string& placeholder) {
  const bool hovered = !pauseMenu_ && CheckCollisionPointRec(GetMousePosition(), bounds);
  const bool focused = focusField_ == id && !pauseMenu_;

  sunkenPanel(bounds);
  if (focused) {
    DrawRectangleLinesEx({bounds.x + 2.0f, bounds.y + 2.0f, bounds.width - 4.0f, bounds.height - 4.0f},
                         1.0f, kAccent);
  }

  if (focused) {
    int character = 0;
    while ((character = GetCharPressed()) > 0) {
      if (character >= 32 && character < 127) text.push_back(static_cast<char>(character));
    }
    // A single tap deletes one character; holding backspace keeps deleting instead of
    // requiring one press per character.
    if ((IsKeyPressed(KEY_BACKSPACE) || IsKeyPressedRepeat(KEY_BACKSPACE)) && !text.empty()) {
      text.pop_back();
    }

    const bool ctrl = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL);
    if (ctrl && IsKeyPressed(KEY_V)) {
      const char* clipboard = GetClipboardText();
      if (clipboard != nullptr) {
        for (const char* cursor = clipboard; *cursor != '\0'; ++cursor) {
          const unsigned char ch = static_cast<unsigned char>(*cursor);
          if (ch >= 32 && ch < 127) text.push_back(static_cast<char>(ch));
        }
      }
    }
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_KP_ENTER) ||
        IsKeyPressed(KEY_ESCAPE)) {
      focusField_ = -1;
    }
  }

  const std::string shown = text.empty() && !focused ? placeholder : text;
  const float textY = bounds.y + (bounds.height - 18.0f) * 0.5f;
  const Color textColor = text.empty() && !focused ? kMuted : kText;
  BeginScissorMode(static_cast<int>(bounds.x + 4.0f), static_cast<int>(bounds.y + 2.0f),
                   static_cast<int>(std::max(0.0f, bounds.width - 8.0f)),
                   static_cast<int>(std::max(0.0f, bounds.height - 4.0f)));
  label(shown, bounds.x + 9.0f, textY, 16.0f, textColor);
  if (focusField_ == id && std::fmod(nowMs_, 1000.0) < 500.0) {
    const float caretX =
        std::min(bounds.x + bounds.width - 6.0f,
                 bounds.x + 9.0f + measureText(shown, 16.0f).x + 1.0f);
    DrawRectangleRec({caretX, bounds.y + 5.0f, 1.5f, bounds.height - 10.0f}, kAccent);
  }
  EndScissorMode();

  if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    focusField_ = id;
    clickConsumed_ = true;
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------
// The motion ledger and shared widgets
// ---------------------------------------------------------------------------

float App::animIn(unsigned long long key, double durationMs) {
  const auto it = animStart_.find(key);
  if (it == animStart_.end()) return 1.0f;  // never introduced: already settled
  const float progress =
      static_cast<float>((nowMs_ - it->second) / std::max(80.0, durationMs));
  return std::clamp(progress, 0.0f, 1.0f);
}

void App::animRestart(unsigned long long key) { animStart_[key] = nowMs_; }

void App::animDrop(unsigned long long key) {
  const auto it = animStart_.find(key);
  if (it != animStart_.end()) animStart_.erase(it);
}

float App::hoverEase(unsigned long long key, bool hoveredNow, double durationMs) {
  auto it = hoverEase_.find(key);
  if (it == hoverEase_.end()) it = hoverEase_.emplace(key, HoverEase{}).first;
  HoverEase& state = it->second;
  if (state.on != hoveredNow) {
    state.on = hoveredNow;
    state.atMs = nowMs_;
  }
  const float progress =
      static_cast<float>((nowMs_ - state.atMs) / std::max(40.0, durationMs));
  return hoveredNow ? anim::outCubic(progress) : 1.0f - anim::outCubic(progress);
}

float App::glide(unsigned long long key, float target, double durationMs) {
  // First contact with a new control snaps to its target; a moving target restarts the
  // glide from wherever the marker currently is.
  if (segGlideKey_ != key || std::fabs(target - segGlideTargetX_) > 0.01f) {
    segGlideKey_ = key;
    segGlideFromX_ = segGlideX_;
    segGlideTargetX_ = target;
    segGlideAtMs_ = nowMs_;
  }
  const float progress =
      anim::outCubic(static_cast<float>((nowMs_ - segGlideAtMs_) / std::max(40.0, durationMs)));
  segGlideX_ = segGlideFromX_ + (segGlideTargetX_ - segGlideFromX_) * progress;
  return segGlideX_;
}

void App::kbdChip(const std::string& text, Vector2 at, float alpha) {
  if (text.empty()) return;
  const Vector2 measured = measureText(text, 11.0f, FontWeight::Bold);
  const Rectangle box{at.x, at.y, measured.x + 10.0f, 15.0f};
  ui::fillChamfered(box, 2.0f, Fade(ui::pal::Well, alpha));
  ui::outlineChamfered(box, 2.0f, Fade(ui::pal::PlateHi, alpha * 0.8f));
  label(text, box.x + 5.0f, box.y + 1.0f, 11.0f, Fade(ui::pal::Text, alpha), FontWeight::Bold);
}

void App::sectionTitle(const std::string& text, float x, float y, float width) {
  // A bold caption and a trailing hairline: the charting rule that marks where one instrument
  // section ends and the next begins. No tick mark; the heading alone carries the section.
  labelOutlined(text, x, y, 13.0f, kMuted);
  const float textWidth = measureText(text, 13.0f, FontWeight::Bold).x;
  const float ruleX = x + textWidth + 10.0f;
  if (ruleX < x + width - 8.0f) {
    DrawLineEx({ruleX, y + 7.0f}, {x + width, y + 7.0f}, 1.0f, Fade(ui::pal::PlateHi, 0.7f));
  }
}

void App::drawStatGauge(Rectangle bounds, const std::string& caption, const std::string& value,
                        float fraction, Color color) {
  sunkenPanel(bounds);
  ui::brassFrame(bounds, 1.2f, false);
  // Every combat figure is read through this one instrument: the statistic's own stencil on the
  // left, the caption and value beside it, and the harbour-defence segmented gauge along the
  // foot. Health, defence, attack and power are never drawn four different ways.
  const std::string key = lower(caption);
  ui::StatKind kind = ui::StatKind::Health;
  if (key.find("defen") != std::string::npos) kind = ui::StatKind::Defense;
  else if (key.find("attack") != std::string::npos) kind = ui::StatKind::Attack;
  else if (key.find("power") != std::string::npos) kind = ui::StatKind::Power;

  const char* statIcon = kind == ui::StatKind::Defense ? "stat_defense"
                         : kind == ui::StatKind::Attack ? "stat_attack"
                         : kind == ui::StatKind::Power  ? "stat_power"
                                                        : "stat_health";
  const float iconSide = std::min(22.0f, bounds.height * 0.5f);
  if (!drawIconByName(statIcon,
                      {bounds.x + 6.0f, bounds.y + bounds.height * 0.5f - iconSide * 0.5f - 2.0f,
                       iconSide, iconSide},
                      color)) {
    ui::statGlyph(kind, {bounds.x + 16.0f, bounds.y + bounds.height * 0.5f - 3.0f},
                  std::min(17.0f, bounds.height * 0.42f), color);
  }
  label(caption, bounds.x + 32.0f, bounds.y + 3.0f, 13.0f, ui::pal::Parchment, FontWeight::SemiBold);
  label(value, bounds.x + 32.0f, bounds.y + 17.0f, 18.0f, color, FontWeight::Bold);
  const Rectangle gauge{bounds.x + 6.0f, bounds.y + bounds.height - 9.0f, bounds.width - 12.0f,
                        6.0f};
  DrawRectangleRec({gauge.x - 1.0f, gauge.y - 1.0f, gauge.width + 2.0f, gauge.height + 2.0f},
                   kBevelLo);
  ui::segBar(gauge, std::clamp(fraction, 0.0f, 1.0f), color, 10);
}

int App::segmented(Rectangle bounds, const char* const* labels, int count, int active,
                   unsigned long long salt, const bool* enabled) {
  if (labels == nullptr || count <= 0) return -1;
  const float step = bounds.width / static_cast<float>(count);

  // The trough is drawn bare; the shared gliding marker dresses the hovered (or last armed)
  // segment so command bars read as one instrument rather than four buttons.
  ui::well(bounds);
  int hoveredIndex = -1;
  for (int i = 0; i < count; ++i) {
    const Rectangle segment{bounds.x + step * static_cast<float>(i), bounds.y, step,
                            bounds.height};
    const bool canTake = enabled == nullptr || enabled[i];
    if (canTake && CheckCollisionPointRec(GetMousePosition(), segment)) hoveredIndex = i;
  }
  const int marked = hoveredIndex >= 0 ? hoveredIndex : std::clamp(active, -1, count - 1);
  if (marked >= 0) {
    const float markerX = glide(salt, bounds.x + step * static_cast<float>(marked), 130.0);
    const Rectangle marker{markerX, bounds.y, step, bounds.height};
    ui::fillChamfered({marker.x + 1.0f, marker.y + 1.0f, marker.width - 2.0f, marker.height - 2.0f},
                      3.0f, ui::pal::Plate);
    ui::outlineChamfered(marker, 3.0f,
                         marked == active ? ui::pal::BrassHi : ui::pal::PlateHi);
  }

  for (int i = 0; i < count; ++i) {
    const Rectangle segment{bounds.x + step * static_cast<float>(i), bounds.y, step,
                            bounds.height};
    const bool canTake = enabled == nullptr || enabled[i];
    const Color tone = !canTake   ? ui::pal::TextDim
                       : i == active ? ui::pal::BrassHi
                                  : (i == hoveredIndex ? ui::pal::Text : ui::pal::TextDim);
    labelCentered(labels[i], segment, 13.0f, tone, FontWeight::SemiBold);
    if (canTake && i == hoveredIndex && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      clickConsumed_ = true;
      return i;
    }
  }
  return -1;
}

// ---------------------------------------------------------------------------
// Frame
// ---------------------------------------------------------------------------

void App::update(float deltaSeconds, double nowMs) {
  nowMs_ = nowMs;
  // Nothing advances behind the start menu, the region commission or the pause menu: the game
  // clock and every input handler wait for the player to resume.
  if (startMenu_ || commissionOpen_) return;

  clickConsumed_ = false;
  modulePopupJustOpened_ = false;
  shipyardJustOpened_ = false;

  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  map_.setViewport({0.0f, kTopBar, width, height - kTopBar - kBottomBar});

  // Slow chart travel: a plotted target is reached by gliding the centre across the water,
  // never by a cut. The eased run is the whole announce of where the view is going.
  if (focusActive_) {
    const float t = static_cast<float>((nowMs - focusStartMs_) / focusDurationMs_);
    if (t >= 1.0f) {
      map_.setScale(focusToScale_);
      map_.centerOn(focusTo_, 0.0f);
      focusActive_ = false;
    } else {
      const float eased = anim::inOutSine(t);
      LatLng at;
      at.lat = focusFrom_.lat + (focusTo_.lat - focusFrom_.lat) * eased;
      at.lng = focusFrom_.lng + wrapLongitude(focusTo_.lng - focusFrom_.lng) * eased;
      map_.setScale(focusFromScale_ + (focusToScale_ - focusFromScale_) * eased);
      map_.centerOn(at, 0.0f);
    }
  }

  // The pause menu freezes the simulation and the map input; only the global keys (ESC, save,
  // load) keep running so the menu can be dismissed or the game written out.
  if (pauseMenu_) {
    handleGlobalKeys();
    return;
  }

  game_.update(nowMs);
  // The game resolves the fight; the view turns this frame's muzzle flashes, hits and kills
  // into particles and wrecks.
  const std::vector<CombatEvent> events = game_.takeCombatEvents();
  // Light the firing hull's armament chip. Muzzle events carry the mount's delivery and the
  // ship that fired, so the lead ship's panel can highlight exactly the battery in action.
  // Only the lead hull's events are kept: its chips are the ones on screen, and a later
  // salvo from another selected ship must not overwrite its flash.
  const int leadHullId = selectedNaval_.empty() ? 0 : selectedNaval_.front();
  for (const CombatEvent& event : events) {
    if (leadHullId == 0 || event.entityId != leadHullId ||
        event.kind != CombatEvent::Kind::Muzzle || event.entityIsBoat) {
      continue;
    }
    const int kind = static_cast<int>(event.delivery);
    if (kind < 0 || kind >= kDeliveryKinds) continue;
    armamentFlash_[kind].unitId = event.entityId;
    armamentFlash_[kind].untilMs = nowMs + kArmamentFlashMs;
  }
  recordKillFeed(events);
  // Remember what the enemy is shooting at. A hit on one of the player's hulls or harbours
  // opens a short alarm window, which the chart plot reads to name the target on the map.
  constexpr double kUnderFireMs = 6000.0;
  for (const CombatEvent& event : events) {
    if (event.kind != CombatEvent::Kind::Impact || event.entityIsBoat || event.entityId == 0) {
      continue;
    }
    if (game_.navalUnitById(event.entityId) != nullptr) {
      hullUnderFireUntilMs_ = nowMs + kUnderFireMs;
    } else if (game_.portOwned(event.entityId)) {
      portUnderFireUntilMs_[event.entityId] = nowMs + kUnderFireMs;
    }
  }
  combat_.update(deltaSeconds, events, game_);
  // A sunk hull cannot be ordered any more, so drop it from the selection rather than leaving
  // a dead ship in the action panel.
  selectedNaval_.erase(
      std::remove_if(selectedNaval_.begin(), selectedNaval_.end(),
                     [&](int id) {
                       const NavalUnit* unit = game_.navalUnitById(id);
                       return unit == nullptr || unit->sunk();
                     }),
      selectedNaval_.end());
  drainMessages();

  // Alert on incoming attacks against owned ports
  for (int portId : game_.ownedPortIds()) {
    if (game_.portContested(portId)) {
      if (contestedOwnedPortsLastFrame_.find(portId) == contestedOwnedPortsLastFrame_.end()) {
        const Port* p = catalog_.portById(portId);
        showToast("PORT UNDER BOMBARDMENT: " + (p ? p->name : "port") +
                  ". Defend or mothball the fleet.",
                  kToastAlarm);
        contestedOwnedPortsLastFrame_.insert(portId);
      }
    } else {
      contestedOwnedPortsLastFrame_.erase(portId);
    }
  }

  // Announce each voyage that reaches harbour: the registry from the previous frame is the
  // earlier census, so any id that falls out of the list is a delivery worth a line.
  std::unordered_map<std::string, std::pair<std::string, std::string>> arrived;
  {
    std::unordered_map<std::string, std::pair<std::string, std::string>> current;
    for (const ActiveVoyage& voyage : game_.voyages()) {
      const Vessel* vessel = catalog_.vesselById(voyage.vesselId);
      const Port* destination = catalog_.portById(voyage.toPortId);
      current[voyage.id] = {vessel != nullptr ? vessel->companyName : std::string("Vessel"),
                            destination != nullptr ? destination->name : std::string("unknown port")};
    }
    for (const auto& entry : voyageRegistry_) {
      if (current.find(entry.first) == current.end()) arrived.insert(entry);
    }
    voyageRegistry_ = std::move(current);
  }
  for (const auto& entry : arrived) {
    showToast(entry.second.first + " reached " + entry.second.second + ".", kToastGood);
  }

  // Say once when the ledger goes red: silent upkeep bleeding is the failure new commanders
  // notice last. The flag resets the moment the treasury is above water again.
  const bool deficit = game_.money() < 0.0;
  if (deficit && !deficitAlerted_) {
    deficitAlerted_ = true;
    showToast(
        "TREASURY IN DEFICIT. Upkeep unbilled will mothball any fleet that cannot be paid.",
        kToastAlarm);
  } else if (!deficit) {
    deficitAlerted_ = false;
  }



  // Expire the front-of-queue toast; pop it so the next one starts immediately.
  if (!toastQueue_.empty() && nowMs > toastQueue_.front().expiresAtMs)
    toastQueue_.erase(toastQueue_.begin());

  // The right button both pans the map and issues a move order. Which one it was is decided on
  // release: a press that never travelled more than a few pixels is a click, not a drag.
  if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
    rightPressPos_ = GetMousePosition();
    rightDragged_ = false;
  }
  if (IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    const Vector2 mouse = GetMousePosition();
    if (std::hypot(mouse.x - rightPressPos_.x, mouse.y - rightPressPos_.y) > 6.0f) {
      rightDragged_ = true;
    }
  }

  handleGlobalKeys();
}

void App::handleGlobalKeys() {
  // RTS command-card keys mirror the labels on the naval panel. Never steal input from a
  // text field or an open modal; those own their keyboard focus.
  const bool navalCommandKeys = !pauseMenu_ && focusField_ == -1 && screen_ == Screen::Map &&
                                !selectedNaval_.empty() && selectedPort_ == nullptr &&
                                modulePopupPortId_ == 0 && armamentPortId_ == 0 &&
                                shipyardPortId_ == 0 && !navigationOpen_;
  const bool modifierHeld = IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL) ||
                            IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  if (navalCommandKeys && !modifierHeld) {
    if (IsKeyPressed(KEY_H)) {
      for (const int id : selectedNaval_) game_.stopNavalUnit(id);
      showToast("Bridge: holding station.");
    } else if (IsKeyPressed(KEY_R)) {
      int ordered = 0;
      std::string error;
      for (const int id : selectedNaval_) {
        const NavalUnit* unit = game_.navalUnitById(id);
        if (unit != nullptr && game_.orderNavalUnitToPort(id, unit->homePortId, error)) ++ordered;
      }
      showToast(ordered > 0 ? "Bridge: coming about, returning to rearm."
                            : "No home port to return to.",
                ordered > 0 ? kToastInfo : kToastWarn);
    } else if (IsKeyPressed(KEY_E)) {
      int ordered = 0;
      for (const int id : selectedNaval_) {
        if (game_.engageNearestEnemy(id)) ++ordered;
      }
      showToast(ordered > 0 ? "Plot: weapons free on nearest contact."
                            : "No enemy boats on the map.",
                ordered > 0 ? kToastGood : kToastWarn);
    } else if (IsKeyPressed(KEY_T)) {
      int repaired = 0;
      std::string error;
      for (const int id : selectedNaval_) {
        if (game_.canHealShip(id) && game_.HealShip(id, error)) ++repaired;
      }
      showToast(repaired > 0 ? "Damage control: crews at work."
                             : (error.empty() ? "No selected ship can be repaired here." : error),
                repaired > 0 ? kToastGood : (error.empty() ? kToastWarn : kToastAlarm));
    } else {
      const unsigned fireOrders[] = {kFireLight, kFireMedium, kFireHeavy, kFireAuto};
      const KeyboardKey keys[] = {KEY_ONE, KEY_TWO, KEY_THREE, KEY_FOUR};
      for (int i = 0; i < 4; ++i) {
        if (!IsKeyPressed(keys[i])) continue;
        game_.setFireOrder(selectedNaval_, fireOrders[i]);
        showToast(std::string("Fire control: ") +
                  (i == 0 ? "light" : i == 1 ? "medium" : i == 2 ? "heavy" : "automatic") +
                  " batteries.");
        break;
      }
    }
  }

  // The harbour index is a side panel rather than a screen: I toggles it from the chart.
  if (screen_ == Screen::Map && focusField_ == -1 && !pauseMenu_ && !navigationOpen_ &&
      IsKeyPressed(KEY_I)) {
    indexPanelOpen_ = !indexPanelOpen_;
  }

  if (IsKeyPressed(KEY_ESCAPE)) {
    // A focused text field takes the key first: ESC blurs it instead of closing the screen
    // under it, and never opens the pause menu while the player is typing.
    if (focusField_ != -1) focusField_ = -1;
    else if (infoVessel_ != nullptr) infoVessel_ = nullptr;
    else if (shipyardPortId_ != 0) shipyardPortId_ = 0;
    else if (modulePopupPortId_ != 0) modulePopupPortId_ = 0;
    else if (armamentPortId_ != 0) armamentPortId_ = 0;
    else if (!selectedNaval_.empty()) selectedNaval_.clear();
    else if (indexPanelOpen_) indexPanelOpen_ = false;
    else if (navigationOpen_) navigationOpen_ = false;
    else if (selectedPort_ != nullptr) selectedPort_ = nullptr;
    else if (screen_ != Screen::Map) {
      screen_ = Screen::Map;
    } else {
      pauseMenu_ = !pauseMenu_;
      if (pauseMenu_) animRestart(kAnimPause);
    }
  }

  if (IsKeyPressed(KEY_F5) || (IsKeyDown(KEY_LEFT_CONTROL) && IsKeyPressed(KEY_S))) {
    const bool saved = saveGame(game_, savePath_);
    showToast(saved ? "Game saved to " + savePath_ : "Could not write the save file.",
              saved ? kToastGood : kToastWarn);
  }
  if (IsKeyPressed(KEY_F9)) {
    std::string error;
    if (loadGame(game_, savePath_, error, nowMs_)) {
      combat_.reset();
      showToast("Game loaded from " + savePath_);
    } else {
      showToast(error, kToastAlarm);
    }
  }

  // Map panning and zooming, only while nothing is covering the map.
  if (pauseMenu_ || screen_ != Screen::Map || navigationOpen_ || infoVessel_ != nullptr ||
      shipyardPortId_ != 0 || modulePopupPortId_ != 0 || armamentPortId_ != 0) {
    return;
  }

  const Vector2 mouse = GetMousePosition();
  const bool onMap = CheckCollisionPointRec(mouse, map_.viewport());

  if (onMap && IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
    const Vector2 delta = GetMouseDelta();
    map_.pan(delta);
    focusActive_ = false;
  }
  if (onMap && IsMouseButtonDown(MOUSE_BUTTON_MIDDLE)) {
    map_.pan(GetMouseDelta());
    focusActive_ = false;
  }
  if (onMap) {
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
      map_.zoomAt(mouse, wheel);
      focusActive_ = false;
    }
  }

  // Arrow keys / WASD pan too.
  const float step = 400.0f * GetFrameTime();
  Vector2 keys{0.0f, 0.0f};
  if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) keys.x += step;
  if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) keys.x -= step;
  if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) keys.y += step;
  if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) keys.y -= step;
  if (keys.x != 0.0f || keys.y != 0.0f) {
    map_.pan(keys);
    focusActive_ = false;
  }
}

void App::draw() {
  ClearBackground(Color{18, 20, 22, 255});
  queuedTooltip_.active = false;

  if (startMenu_) {
    drawStartMenu();
    return;
  }

  if (commissionOpen_) {
    drawCommission();
    return;
  }

  // The app's current surface feeds the UI router: the base screen first, then whichever
  // overlay owns the input. The screens still draw themselves in this milestone, but
  // anything new can read the current surface without reaching into App.
  ui::ScreenId surface = ui::ScreenId::Map;
  switch (screen_) {
    case Screen::Fleet:
      surface = ui::ScreenId::Fleet;
      break;
    case Screen::Research:
      surface = ui::ScreenId::Research;
      break;
    case Screen::FleetCommand:
      surface = ui::ScreenId::Admiralty;
      break;
    case Screen::Government:
      surface = ui::ScreenId::Government;
      break;
    case Screen::Map:
      if (navigationOpen_) {
        surface = ui::ScreenId::Nav;
      } else if (shipyardPortId_ != 0) {
        surface = ui::ScreenId::Shipyard;
      } else if (selectedPort_ != nullptr) {
        surface = ui::ScreenId::Port;
      }
      break;
  }
  ui::UI_SetScreen(ui::Context(), surface);

  if (screen_ == Screen::Map) drawMapScreen();
  else if (screen_ == Screen::Fleet) drawFleetScreen();
  else if (screen_ == Screen::FleetCommand) drawFleetCommandScreen();
  else if (screen_ == Screen::Government) drawGovernmentScreen();
  else drawResearchScreen();

  drawTopBar();
  drawBottomBar();
  // The bottom bar's Main Menu button switches back to the menu mid-frame; stop here so no
  // game overlay is drawn on top of the map for that one frame.
  if (startMenu_) return;

  // Frame rate, on a small plate in the map's top-left corner where no panel or marker lives.
  // Drawn last so it stays readable over the chart, and only on the map screen so it cannot
  // sit on top of the fleet or research layouts.
  if (screen_ == Screen::Map && IsKeyDown(KEY_F3)) {
    DrawRectangle(10, static_cast<int>(kTopBar) + 8, 78, 24, ui::pal::DebugPlate);
    label(std::to_string(GetFPS()) + " FPS", 14.0f, kTopBar + 11.0f, 10.0f, kText,
          FontWeight::SemiBold);
  }

  if (screen_ == Screen::Map) drawNavalPanel();
  if (selectedPort_ != nullptr && screen_ == Screen::Map) drawPortPanel();
  if (navigationOpen_) drawNavigationPanel();
  drawKillFeed();
  drawMessages();
  drawModulePopup();
  drawArmementPopup();
  drawVesselInfoModal();
  drawShipyardPanel();
  if (debugSprites_) drawNavalDebugScreen();
  drawQueuedTooltip();

  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !clickConsumed_ && !pauseMenu_) {
    focusField_ = -1;
  }
  if (pauseMenu_) drawPauseMenu();
}

// ---------------------------------------------------------------------------
// Top and bottom bars
// ---------------------------------------------------------------------------

void App::drawTopBar() {
  const float width = static_cast<float>(GetScreenWidth());
  const Rectangle bar{0.0f, 0.0f, width, kTopBar};
  DrawRectangleRec(bar, ui::pal::WalnutLo);
  ui::drawTiled(ui::materials().wood, bar, Color{255, 238, 218, 255}, 0.0f);
  ui::brassRail({0.0f, kTopBar - 4.0f, width, 4.0f}, true, 36.0f);

  const std::vector<FleetEntry> fleet = game_.fleet();
  int underWay = 0;
  for (const FleetEntry& entry : fleet) {
    if (entry.busy) ++underWay;
  }

  // A regal brass-framed title stamp in the top-left
  const Rectangle plate{10.0f, 8.0f, 190.0f, kTopBar - 16.0f};
  sunkenPanel(plate);
  ui::brassFrame(plate, 2.0f, true);
  labelOutlined("BULKHEAD", plate.x + 12.0f, plate.y + 4.0f, 20.0f, kAccent);
  label("ADMIRALTY COMMAND", plate.x + 12.0f, plate.y + 26.0f, 13.0f, ui::pal::Parchment, FontWeight::SemiBold);

  const bool wideCommands = width >= 1040.0f;
  const float commandsWidth = wideCommands ? 436.0f : 124.0f;
  const float commandX = width - commandsWidth - 14.0f;
  const float readoutLimit = commandX - 12.0f;

  const float fontLarge = 20.0f;
  auto readout = [&](float x, float w, const std::string& caption, const std::string& value,
                     Color color, const std::string& small = "", Color smallColor = kMuted,
                     const std::string& tooltip = "", const char* icon = nullptr) {
    if (x + w > readoutLimit) return false;
    const Rectangle box{x, 8.0f, w, kTopBar - 16.0f};
    sunkenPanel(box);
    ui::brassFrame(box, 1.2f, false);
    label(caption, box.x + 9.0f, box.y + 4.0f, 13.0f, ui::pal::Parchment, FontWeight::SemiBold);
    if (icon != nullptr) {
      drawIconByName(icon, {box.x + box.width - 24.0f, box.y + 4.0f, 16.0f, 16.0f},
                     Fade(ui::pal::BrassHi, 0.85f));
    }
    label(trimTo(value, 18), box.x + 9.0f, box.y + 21.0f, fontLarge, color, FontWeight::Bold);
    if (!small.empty()) {
      const float smallWidth = measureText(small, 13.0f, FontWeight::SemiBold).x;
      label(small, box.x + box.width - 9.0f - smallWidth, box.y + 23.0f, 13.0f, smallColor,
            FontWeight::SemiBold);
    }
    if (!tooltip.empty() && CheckCollisionPointRec(GetMousePosition(), box)) {
      setTooltip(GetMousePosition(), tooltip, caption);
    }
    return true;
  };

  // Treasury
  float x = 210.0f;
  const double income = game_.passiveIncomePerSecond();
  const bool criticalDebt = income < 0.0 && (game_.money() <= 0.0 || (game_.money() / -income < 60.0));
  if (readout(x, 176.0f, "TREASURY", moneyText(game_.money()),
              income >= 0.0 ? kGold : kRed, twoDecimals(income) + "/s",
              income >= 0.0 ? kGreen : kRed,
              "Income from port fees and completed voyages, minus naval upkeep.",
              "ui_money")) {
    if (criticalDebt) {
      const Rectangle box{x, 8.0f, 176.0f, kTopBar - 16.0f};
      const float pulse = 0.5f + 0.5f * std::sin(static_cast<float>(nowMs_ * 0.008));
      ui::outlineChamfered(box, 3.0f, Fade(kRed, pulse));
    }
    x += 184.0f;
  }
  if (readout(x, 210.0f, "FLEET",
              std::to_string(fleet.size()) + " hulls", kText,
              std::to_string(underWay) + " at sea", kMuted,
              "Total naval and merchant vessels in your fleet.",
              "warship")) {
    x += 218.0f;
  }
  readout(x, 114.0f, "PORTS", std::to_string(game_.ownedPortCount()), kSteel, "", kMuted,
          "Owned ports under your flag. Harbours generate passive tariffs and dock your forces.",
          "port");
  x += 122.0f;
  readout(x, 176.0f, "RESEARCH", std::to_string(game_.researchPoints()) + " pts",
          kGreen, "+" + std::to_string(game_.passiveResearchPoint()) + "/s", kGreen,
          "Research points available to unlock technologies.");
  x += 184.0f;
  const size_t voyageCount = game_.voyages().size();
  readout(x, 128.0f, "VOYAGES", std::to_string(voyageCount),
          voyageCount > 0 ? kGreen : kText,
          voyageCount > 0 ? "sailing" : "idle", kMuted,
          "Commercial trade voyages currently sailing between ports.", "cargo");

  x = commandX;
  if (button({x, 10.0f, 118.0f, kTopBar - 20.0f}, "Plot", dataLoaded_, true)) openNavigation();
  drawIconByName("ui_plot", {x + 10.0f, kTopBar * 0.5f - 10.0f, 20.0f, 20.0f},
                 dataLoaded_ ? ui::pal::HullInk : ui::pal::TextDim);
  x += 126.0f;
  if (wideCommands) {
    if (button({x, 10.0f, 96.0f, kTopBar - 20.0f}, "Index", dataLoaded_, indexPanelOpen_)) {
      indexPanelOpen_ = !indexPanelOpen_;
    }
    drawIconByName("ui_index", {x + 9.0f, kTopBar * 0.5f - 9.0f, 18.0f, 18.0f},
                   indexPanelOpen_ ? ui::pal::BrassHi : ui::pal::Text);
    x += 104.0f;
    if (button({x, 10.0f, 90.0f, kTopBar - 20.0f}, "Save", true)) {
      const bool saved = saveGame(game_, savePath_);
      showToast(saved ? "Saved." : "Could not write the save file.", saved ? kToastGood : kToastWarn);
    }
    drawIconByName("ui_save", {x + 9.0f, kTopBar * 0.5f - 9.0f, 18.0f, 18.0f}, ui::pal::Text);
    x += 98.0f;
    if (button({x, 10.0f, 90.0f, kTopBar - 20.0f}, "Load", true)) {
      drawIconByName("ui_load", {x + 9.0f, kTopBar * 0.5f - 9.0f, 18.0f, 18.0f},
                     ui::pal::Text);
      std::string error;
      if (loadGame(game_, savePath_, error, nowMs_)) {
        combat_.reset();
        showToast("Loaded.", kToastGood);
      } else {
        showToast(error, kToastAlarm);
      }
    }
  }
}

void App::drawBottomBar() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const float y = height - kBottomBar;
  const Rectangle bar{0.0f, y, width, kBottomBar};
  DrawRectangleRec(bar, ui::pal::WalnutLo);
  ui::drawTiled(ui::materials().wood, bar, Color{255, 238, 218, 255}, 96.0f);
  ui::brassRail({0.0f, y, width, 4.0f});

  struct Tab { const char* label; Screen screen; };
  const Tab tabs[] = {{"CHART", Screen::Map},
                      {"FLEET", Screen::Fleet},
                      {"NAVAL ARCHITECT", Screen::Research},
                      {"ADMIRALTY", Screen::FleetCommand},
                      {"GOVERNMENT", Screen::Government}};

  float x = 16.0f;
  float activeSlot = 16.0f;
  for (const Tab& tab : tabs) {
    const bool active = screen_ == tab.screen;
    const Rectangle bounds{x, y + 8.0f, 168.0f, kBottomBar - 14.0f};
    const bool hovered = CheckCollisionPointRec(GetMousePosition(), bounds);
    ui::fillChamfered(bounds, 4.0f,
                      active ? ui::pal::Walnut : (hovered ? ui::pal::HoverRow : ui::pal::Well));
    ui::outlineChamfered(bounds, 4.0f,
                         active ? ui::pal::BrassHi : (hovered ? ui::pal::PlateHi : ui::pal::PlateLo));
    if (active) {
      ui::brassFrame(bounds, 1.5f, false);
    }
    labelCenteredOutlined(tab.label, bounds, 16.0f,
                          active ? ui::pal::BrassHi : (hovered ? ui::pal::Text : ui::pal::TextDim),
                          active ? FontWeight::Bold : FontWeight::SemiBold);
    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      screen_ = tab.screen;
      if (tab.screen == Screen::Research) researchNeedsCenter_ = true;
      clickConsumed_ = true;
    }
    if (active) activeSlot = bounds.x;
    x += 174.0f;
  }

  // The active tab's brass underline glides between the four fixed slots: one flowing
  // instrument instead of a lamp jumping between switches. The old slot is the glide's
  // starting mark, so the underline visibly travels when the desk changes.
  if (tabMarkerScreen_ != static_cast<int>(screen_)) {
    tabMarkerFromX_ = tabMarkerX_;
    tabMarkerAtMs_ = nowMs_;
    tabMarkerScreen_ = static_cast<int>(screen_);
  }
  const float markerGlide =
      anim::outCubic(static_cast<float>((nowMs_ - tabMarkerAtMs_) / 220.0));
  tabMarkerX_ = tabMarkerFromX_ + (activeSlot - tabMarkerFromX_) * markerGlide;
  DrawRectangleRec({tabMarkerX_ + 6.0f, y + kBottomBar - 8.0f, 156.0f, 2.0f}, ui::pal::Brass);

  std::string hint;
  switch (screen_) {
    case Screen::Map:
      hint = "Right-drag pan  |  Wheel zoom  |  Right-click move/attack  |  F5 save  F9 load";
      break;
    case Screen::Research:
      hint = "Drag graph to pan  |  Wheel zoom  |  F center graph";
      break;
    case Screen::Fleet:
      hint = "Inspect owned vessels and active voyages";
      break;
    case Screen::FleetCommand:
      hint = "Organize task forces and assign admirals";
      break;
    case Screen::Government:
      hint = "Theatre, cabinet and home-region standing";
      break;
  }
  label(hint, x + 12.0f, y + 17.0f, 14.0f, kMuted);

  // A way back out of the game: the menu pauses the clock, and Play resumes the same game
  // rather than starting over. Everything transient is closed so the menu is not sitting on
  // top of a half-open panel when it is dismissed again.
  if (button({width - 134.0f, y + 9.0f, 118.0f, kBottomBar - 14.0f}, "Main Menu", true)) {
    startMenu_ = true;
    navigationOpen_ = false;
    claimListOpen_ = false;
    modulePopupPortId_ = 0;
    armamentPortId_ = 0;
    shipyardPortId_ = 0;
    infoVessel_ = nullptr;
    selectedPort_ = nullptr;
    selectedNaval_.clear();
    boxSelecting_ = false;
    focusField_ = -1;
    toastQueue_.clear();
    screen_ = Screen::Map;
  }
}

// ---------------------------------------------------------------------------
// Map screen
// ---------------------------------------------------------------------------

void App::drawMapScreen() {
  App::cursor = "data/cursor/basic.png";
  mapInputAvailable_ = !pauseMenu_ && !navigationOpen_ && shipyardPortId_ == 0 &&
                       modulePopupPortId_ == 0 && armamentPortId_ == 0 && infoVessel_ == nullptr;
  map_.drawWorld();

  const Vector2 mouse = GetMousePosition();
  const Rectangle viewport = map_.viewport();
  const bool mapHovered = CheckCollisionPointRec(mouse, viewport);

  // The cursor is always resolved, even while the port panel is open: the map keeps reporting
  // what lies under it, and the panel only covers the right-hand strip. The readouts below
  // still decline to draw underneath that strip.
  const float screenWidth = static_cast<float>(GetScreenWidth());
  const float screenHeight = static_cast<float>(GetScreenHeight());
  const Rectangle portPanelArea{screenWidth - 344.0f, kTopBar + 12.0f, 332.0f,
                                screenHeight - kTopBar - kBottomBar - 24.0f};
  const bool overPortPanel =
      selectedPort_ != nullptr && CheckCollisionPointRec(mouse, portPanelArea);
  const bool overNavalPanel =
      !selectedNaval_.empty() && CheckCollisionPointRec(mouse, navalPanelBounds());
  const Rectangle radarScope{viewport.x + 14.0f, viewport.y + 14.0f, 226.0f, 148.0f};
  const Rectangle radarBounds{radarScope.x + 6.0f, radarScope.y + 6.0f, radarScope.width - 12.0f,
                              radarScope.height - 28.0f};
  const bool overRadar = CheckCollisionPointRec(mouse, radarBounds);
  // The harbour index is a second side panel; its rows must never fall through to the chart.
  const Rectangle indexArea = indexPanelBounds();
  const bool overIndexPanel = indexPanelOpen_ && CheckCollisionPointRec(mouse, indexArea);
  const bool mapInputAvailable = mapInputAvailable_;

  // Radar is an interactive instrument but not an obstacle to chart contact inspection.
  // Resolve map hovers independently from whether clicks are currently enabled.
  const Port* hoveredPort = nullptr;
  if (mapHovered && !navigationOpen_ && shipyardPortId_ == 0 && !overRadar &&
      !overPortPanel && !overNavalPanel && !overIndexPanel) {
    hoveredPort = map_.portAtScreen(catalog_.ports(), mouse, 14.0f);
  }

  // The player's hull under the cursor, resolved before the hulls are drawn so its reach ring
  // can sit under the sprite rather than over it.
  int hoveredUnitId = 0;
  if (mapHovered && mapInputAvailable && !overRadar && !overNavalPanel && !overPortPanel) {
    hoveredUnitId = navalUnitAtScreen(mouse, 18.0f);
  }

  // --- Charted reach --------------------------------------------------------
  // Hovering one of the player's own batteries charts the water it covers. A hostile harbour
  // or hull is given the same readout without the ring: the player may count its guns, not see
  // its arc of fire. A hull under the cursor wins over a harbour marker under it.
  if (hoveredUnitId != 0) {
    const NavalUnit* unit = game_.navalUnitById(hoveredUnitId);
    const NavalVessel* klass =
        unit != nullptr ? catalog_.navalVesselById(unit->classId) : nullptr;
    if (unit != nullptr && klass != nullptr && !unit->sunk()) {
      drawReachRing(unit->position, engagementRangeKm(klass->armament, unit->fireOrder));
    }
  } else if (hoveredPort != nullptr && game_.portOwned(hoveredPort->id)) {
    std::vector<Armament> guns = hoveredPort->equippedArmement;
    if (guns.empty()) guns.push_back(basicPortArmament());
    drawReachRing(hoveredPort->position, batteryReachKm(guns));
  }

  // Harbour roundels sit on an ink backing so neutral paper remains legible against chart
  // land. Ownership reads from shape first: player anchors, rival diamonds, neutral beacons.
  const float half = map_.scale() < 3.0f ? 4.0f : (map_.scale() < 8.0f ? 5.0f : 6.0f);
  auto factionForPort = [&](const Port& port) {
    if (game_.portOwned(port.id)) return kBlue;
    if (game_.portContested(port.id)) return ui::pal::Warn;
    const std::string owner = game_.factionNameForPort(port.id);
    return owner.empty() ? kNeutralPort : rivalColor(owner);
  };
  for (const Port& port : catalog_.ports()) {
    if (!port.hasPosition()) continue;
    const Vector2 position = map_.project(port.position);
    if (position.x < viewport.x - 18.0f || position.x > viewport.x + viewport.width + 18.0f ||
        position.y < viewport.y - 18.0f || position.y > viewport.y + viewport.height + 18.0f) {
      continue;
    }
    const bool hovered = hoveredPort != nullptr && hoveredPort->id == port.id;
    const bool owned = game_.portOwned(port.id);
    const bool rival = game_.factionOwningPort(port.id) >= 0;
    const bool contested = game_.portContested(port.id);
    const bool important = owned || rival || contested || &port == selectedPort_ || hovered;
    const bool major = port.harborSize == "L" || port.harborSize == "M";
    if (map_.scale() < 3.0f && !important) continue;
    if (map_.scale() >= 3.0f && map_.scale() < 6.0f && !important && !major) continue;
    if (map_.scale() >= 6.0f && map_.scale() < 12.0f && !important && port.harborSize == "V") continue;

    const float radius = hovered || &port == selectedPort_ ? half + 2.0f : half;
    const Color signal = factionForPort(port);
    const float extent = radius + 1.5f;
    if (owned) {
      DrawCircleV(position, extent + 1.0f, ui::pal::Ink);
      DrawCircleV(position, extent, signal);
      ui::chartAnchor(position, radius * 1.15f, ui::pal::PaperHi);
    } else if (rival) {
      const Vector2 top{position.x, position.y - extent};
      const Vector2 right{position.x + extent, position.y};
      const Vector2 bottom{position.x, position.y + extent};
      const Vector2 left{position.x - extent, position.y};
      DrawTriangle(top, right, bottom, ui::pal::Ink);
      DrawTriangle(top, bottom, left, ui::pal::Ink);
      const float inset = extent - 1.5f;
      DrawTriangle({position.x, position.y - inset}, {position.x + inset, position.y},
                   {position.x, position.y + inset}, signal);
      DrawTriangle({position.x, position.y - inset}, {position.x, position.y + inset},
                   {position.x - inset, position.y}, signal);
    } else {
      const Rectangle beacon{position.x - extent, position.y - extent, extent * 2.0f, extent * 2.0f};
      ui::fillChamfered(beacon, 1.5f, signal);
      ui::outlineChamfered(beacon, 1.5f, ui::pal::Ink);
    }
    if (contested) {
      DrawCircleLinesV(position, extent + 3.0f, ui::pal::Alarm);
      DrawLineEx({position.x - 2.0f, position.y - extent - 4.0f},
                 {position.x + 2.0f, position.y - extent - 4.0f}, 1.5f, ui::pal::Alarm);
    }
    DrawLineEx({position.x + radius, position.y},
               {position.x + radius + 3.0f, position.y}, 1.3f, signal);

    if (map_.scale() >= 20.0f || hovered || &port == selectedPort_ ||
        (owned && map_.scale() >= 6.0f)) {
      const std::string text = trimTo(port.name, 22);
      const Vector2 textSize = measureText(text, 11.0f, FontWeight::SemiBold);
      float labelX = position.x + radius + 6.0f;
      if (labelX + textSize.x > viewport.x + viewport.width - 4.0f)
        labelX = position.x - radius - 6.0f - textSize.x;
      const float labelY = std::clamp(position.y - textSize.y * 0.5f,
                                      viewport.y + 2.0f,
                                      viewport.y + viewport.height - textSize.y - 2.0f);
      const float labelWidth = textSize.x + 10.0f;
      ui::paperPlate({labelX - 4.0f, labelY - 2.0f, labelWidth, textSize.y + 4.0f});
      fonts_.draw(text, labelX + 1.0f, labelY, 11.0f * kUiTextScale, ui::pal::Ink,
                  FontWeight::SemiBold);

      // Ownership is named, not only coloured: a second chart plate under the harbour's own
      // name says who holds it, so the question never needs the port panel to answer.
      const std::string portOwner = game_.factionNameForPort(port.id);
      // const std::string ownerTag = owned ? "YOURS" : (portOwner.empty() ? "UNCLAIMED" : portOwner);
      // const Vector2 tagSize = measureText(ownerTag, 10.0f, FontWeight::Bold);
      // ui::paperPlate({labelX - 4.0f, labelY + textSize.y + 3.0f, textSize.x + 10.0f,
      //                 textSize.y + 4.0f});
      // fonts_.draw(ownerTag, labelX + 1.0f, labelY + textSize.y + 5.0f, 10.0f * kUiTextScale,
      //             owned ? ui::pal::Player : signal, FontWeight::Bold);
    }
    if (hovered || &port == selectedPort_) {
      ui::brackets({position.x - radius - 5.0f, position.y - radius - 5.0f,
                    (radius + 5.0f) * 2.0f, (radius + 5.0f) * 2.0f},
                   ui::pal::BrassHi, 5.0f);
    }
  }

  // --- Fishermen ------------------------------------------------------------
  // Every crew hired at an owned harbour is a boat of its own, working the water just off the
  // quay. The income is already booked by GameState; the hulls are presentation, but a busy
  // harbour then reads as busy and a bare one as bare. Each boat circles its berth on a slow,
  // fixed orbit, so two crews at one port never sit on top of each other.
  if (map_.scale() >= 6.0f) {
    for (const Port& port : catalog_.ports()) {
      if (!port.hasPosition() || port.activeFisher <= 0 || !game_.portOwned(port.id)) continue;
      const Vector2 harbour = map_.project(port.position);
      if (harbour.x < viewport.x - 60.0f || harbour.x > viewport.x + viewport.width + 60.0f ||
          harbour.y < viewport.y - 60.0f || harbour.y > viewport.y + viewport.height + 60.0f) {
        continue;
      }
      for (int crew = 0; crew < port.activeFisher; ++crew) {
        const double orbit = port.id * 0.7 + crew * 2.1 + nowMs_ * 0.00002;
        const float radius = 17.0f + 6.0f * static_cast<float>(crew);
        const Vector2 at{harbour.x + static_cast<float>(std::cos(orbit)) * radius,
                         harbour.y + static_cast<float>(std::sin(orbit)) * radius * 0.65f};
        const double heading = std::fmod(orbit * 180.0 / PI + 180.0, 360.0);
        naval_.drawHull(NavalModelKind::fishing, heading, at, 16.0f * kUiIconScale, WHITE);
      }
    }
  }

  // --- Named waters ---------------------------------------------------------
  // The chart names its seas, canals, straits and gulfs once the zoom is deep enough to read
  // them. They are printed in chart paper on the water itself, not in a legend elsewhere.
  struct WaterName {
    const char* name;
    double lat;
    double lng;
    float minScale;
  };
  static const WaterName kWaters[] = {
      {"MEDITERRANEAN SEA", 35.0, 18.0, 1.6f},   {"BLACK SEA", 43.4, 34.0, 2.2f},
      {"RED SEA", 20.0, 38.5, 2.2f},             {"PERSIAN GULF", 27.0, 51.5, 2.8f},
      {"GULF OF ADEN", 12.5, 47.5, 2.8f},        {"ARABIAN SEA", 15.0, 64.0, 1.8f},
      {"BAY OF BENGAL", 15.0, 88.0, 2.2f},       {"SOUTH CHINA SEA", 13.0, 114.0, 2.0f},
      {"EAST CHINA SEA", 29.0, 125.0, 2.4f},     {"SEA OF JAPAN", 40.0, 135.0, 2.4f},
      {"NORTH SEA", 56.0, 3.0, 2.2f},            {"BALTIC SEA", 57.5, 19.0, 2.4f},
      {"GULF OF MEXICO", 25.0, -90.0, 2.0f},     {"CARIBBEAN SEA", 15.0, -75.0, 1.8f},
      {"GULF OF GUINEA", 2.0, 2.0, 2.2f},        {"BAY OF BISCAY", 45.0, -5.0, 2.6f},
      {"STRAIT OF GIBRALTAR", 35.9, -5.6, 4.2f}, {"SUEZ CANAL", 30.3, 32.5, 4.8f},
      {"PANAMA CANAL", 9.1, -79.7, 4.8f},        {"STRAIT OF MALACCA", 4.0, 100.5, 3.8f},
      {"BOSPORUS", 41.1, 29.1, 5.5f},            {"ENGLISH CHANNEL", 50.2, -1.0, 2.8f},
      {"STRAIT OF HORMUZ", 26.6, 56.3, 4.8f},    {"KOREAN STRAIT", 34.0, 129.0, 4.2f},
  };
  std::vector<Rectangle> waterPlates;
  for (const WaterName& water : kWaters) {
    if (map_.scale() < water.minScale) continue;
    const Vector2 at = map_.project({water.lat, water.lng});
    if (at.x < viewport.x + 10.0f || at.x > viewport.x + viewport.width - 10.0f ||
        at.y < viewport.y + 10.0f || at.y > viewport.y + viewport.height - 10.0f) {
      continue;
    }
    const std::string name = water.name;
    const Vector2 size = measureText(name, 11.0f, FontWeight::SemiBold);
    // One name per patch of water: a label that would sit on top of another is skipped until
    // the chart is zoomed in far enough for the two to separate.
    const Rectangle plate{at.x - size.x * 0.5f - 4.0f, at.y - size.y * 0.5f - 2.0f,
                          size.x + 8.0f, size.y + 4.0f};
    bool overlaps = false;
    for (const Rectangle& other : waterPlates) {
      if (CheckCollisionRecs(plate, other)) {
        overlaps = true;
        break;
      }
    }
    if (overlaps) continue;
    waterPlates.push_back(plate);
    fonts_.draw(name, at.x - size.x * 0.5f + 1.0f, at.y - size.y * 0.5f + 1.0f,
                11.0f * kUiTextScale, Fade(ui::pal::Ink, 0.40f), FontWeight::SemiBold);
    fonts_.draw(name, at.x - size.x * 0.5f, at.y - size.y * 0.5f, 11.0f * kUiTextScale,
                Fade(ui::pal::PaperHi, 0.52f), FontWeight::SemiBold);
  }

  // Harbour defences: a small bar over every port the player has attacked and not yet taken,
  // so the progress of a siege can be read without opening the port panel. Untouched ports
  // carry no bar at all - that is what marks a harbour as still somebody else's.
  for (const int portId : game_.contestedPortIds()) {
    const Port* port = catalog_.portById(portId);
    if (port == nullptr || !port->hasPosition()) continue;
    const Vector2 screen = map_.project(port->position);
    if (screen.x < viewport.x - 24.0f || screen.x > viewport.x + viewport.width + 24.0f ||
        screen.y < viewport.y - 24.0f || screen.y > viewport.y + viewport.height + 24.0f) {
      continue;
    }
    const double maxDefence = std::max(1.0, game_.portDefenceMax(portId));
    const float fraction = static_cast<float>(game_.portDefence(portId) / maxDefence);
    const Rectangle bar{screen.x - 11.0f, screen.y - half - 8.0f, 22.0f, 3.0f};
    ui::well({bar.x - 1.0f, bar.y - 1.0f, bar.width + 2.0f, bar.height + 2.0f});
    ui::segBar(bar, static_cast<float>(fraction), ui::pal::Warn, 8);
  }

  // Player courses use the brass plot-pencil; the 1 px stroke stays subordinate to the hull.
  for (const ActiveVoyage& voyage : game_.voyages()) {
    map_.drawRoute(voyage.route, ui::pal::Ink, 3.0f, true);
    map_.drawRoute(voyage.route, ui::pal::BrassHi, 1.5f, true);
  }

  // The rival powers' merchant crossings. Their shipping is drawn as traffic of its own - a
  // darker line and a small hostile-red hull on it - so an opponent's economy can be watched
  // the way the player's own convoys are, and a raid on it means something.
  for (const MerchantRun& run : game_.merchantRuns()) {
    if (run.route.size() < 2) continue;
    const std::string owner =
        run.faction >= 0 && static_cast<size_t>(run.faction) < game_.factions().size()
            ? game_.factions()[static_cast<size_t>(run.faction)].name
            : std::string("UNKNOWN");
    map_.drawRoute(run.route, rivalColor(owner), 1.4f, true);

    LatLng where;
    if (!interpolateRoutePosition(run.route, run.progress, where)) continue;
    const Vector2 screen = map_.project(where);
    if (screen.x < viewport.x - 20.0f || screen.x > viewport.x + viewport.width + 20.0f ||
        screen.y < viewport.y - 20.0f || screen.y > viewport.y + viewport.height + 20.0f) {
      continue;
    }
    const float r = 3.5f;
    const Color traffic = rivalColor(owner);
    DrawCircleV(screen, r + 1.5f, ui::pal::Ink);
    DrawCircleV(screen, r, traffic);
    DrawCircleLines(static_cast<int>(screen.x), static_cast<int>(screen.y), 6.0f,
                    ui::pal::PaperHi);
  }

  // --- Bot boats ------------------------------------------------------------
  // The boats the player does not command: an enemy power's warships. The hull itself is an
  // ordinary boat: the same baked sprite sheet and the same untinted draw the player's own
  // ships use, so it does not read as terrain or as a special unit. What marks it as hostile
  // is the caption naming the owner, coloured by the power's rival colour. A hull under the
  // cursor is outlined so the player can see that a right click will be an attack order rather
  // than a move.
  const int hoveredBoatId =
      mapHovered && mapInputAvailable ? botBoatAtScreen(mouse, 26.0f) : 0;
  for (const BotBoat& boat : game_.botBoats()) {
    if (boat.sunk()) continue;
    const Vector2 screen = map_.project(boat.position);
    if (screen.x < viewport.x - 48.0f || screen.x > viewport.x + viewport.width + 48.0f ||
        screen.y < viewport.y - 48.0f || screen.y > viewport.y + viewport.height + 48.0f) {
      continue;
    }

    const float length = (map_.scale() > 8.0f ? 30.0f : 22.0f) * kUiIconScale;
    if (map_.scale() < 6.0f) {
      const float contact = std::max(7.0f, length * 0.42f);
      const Color affiliation = rivalColor(boat.owner);
      const Vector2 top{screen.x, screen.y - contact};
      const Vector2 right{screen.x + contact, screen.y};
      const Vector2 bottom{screen.x, screen.y + contact};
      const Vector2 left{screen.x - contact, screen.y};
      DrawLineEx(top, right, 1.5f, affiliation);
      DrawLineEx(right, bottom, 1.5f, affiliation);
      DrawLineEx(bottom, left, 1.5f, affiliation);
      DrawLineEx(left, top, 1.5f, affiliation);
    }
    double drawHeading = boat.headingDeg;
    if (!boat.path.empty()) {
      double pathHeading = 0.0;
      if (mapHeadingDegrees(boat.position, boat.path.front(), pathHeading)) {
        drawHeading = pathHeading;
      }
    }
    if (naval_.ready(boat.kind)) {
      naval_.drawHull(boat.kind, drawHeading, screen, length, WHITE);
    } else {
      // Fallback when the hull models are missing: a wedge pointing along the heading.
      const float angle = static_cast<float>((drawHeading - 90.0) * PI / 180.0);
      const float size = length * 0.42f;
      const Vector2 nose{screen.x + std::cos(angle) * size, screen.y + std::sin(angle) * size};
      const Vector2 left{screen.x + std::cos(angle + 2.4f) * size,
                         screen.y + std::sin(angle + 2.4f) * size};
      const Vector2 right{screen.x + std::cos(angle - 2.4f) * size,
                          screen.y + std::sin(angle - 2.4f) * size};
      DrawTriangle(nose, right, left, kBot);
    }

    // The owner's ring: the bot's colour, distinct from the green ring the player's own
    // selection uses, so a bot hull is never mistaken for a selected one.
    const int ring = static_cast<int>(length * 0.5f) + 2;
    if (map_.scale() < 6.0f) {
      const float extent = static_cast<float>(ring) + 3.0f;
      const Color frame = rivalColor(boat.owner);
      const Vector2 top{screen.x, screen.y - extent};
      const Vector2 right{screen.x + extent, screen.y};
      const Vector2 bottom{screen.x, screen.y + extent};
      const Vector2 left{screen.x - extent, screen.y};
      DrawLineEx(top, right, 1.4f, frame); DrawLineEx(right, bottom, 1.4f, frame);
      DrawLineEx(bottom, left, 1.4f, frame); DrawLineEx(left, top, 1.4f, frame);
    }

    // Target marker: a selected ship is engaging this hull. The ring pulses for a moment
    // after the order is given, then settles into a steady red bracket.
    bool targeted = false;
    for (const int id : selectedNaval_) {
      const NavalUnit* unit = game_.navalUnitById(id);
      if (unit != nullptr && unit->targetBoatId == boat.id) {
        targeted = true;
        break;
      }
    }
    if (targeted) {

      const bool fresh = attackMarkerBoatId_ == boat.id && nowMs_ < attackMarkerUntilMs_;
      const float pulse = fresh ? 3.0f * std::sin(static_cast<float>(nowMs_) * 0.012f) : 0.0f;
      const float h = static_cast<float>(ring) + 6.0f + pulse;
      ui::brackets({screen.x - h, screen.y - h, h * 2.0f, h * 2.0f}, kRed, 8.0f);
      for (const int id : selectedNaval_) {
        const NavalUnit* unit = game_.navalUnitById(id);
        if (unit == nullptr || unit->targetBoatId != boat.id) continue;
        DrawLineEx(map_.project(unit->position), screen, 1.4f, ui::pal::AttackTrace);
      }
      // std::cout << "targetting\n"
      App::cursor = "data/cursor/basic.png";
    } else if (hoveredBoatId == boat.id && !selectedNaval_.empty()) {
      DrawCircleLines(static_cast<int>(screen.x), static_cast<int>(screen.y),
                      static_cast<float>(ring) + 5.0f, ui::pal::AttackHover);
      // std::cout << "hovering boat\n";
      App::cursor = "data/cursor/attack.png";
    }

    // At world zoom every rival's nameplate overlaps every other one, turning whole
    // continents into a wall of text. Keep the hulls visible, but only spell out a
    // boat when the map is close enough to read it or the player is interacting with it.
    const Color hostileColor = rivalColor(boat.owner);
    const bool showBotCaption = map_.scale() >= 6.0f || hoveredBoatId == boat.id || targeted;
    if (showBotCaption) {
      const std::string caption = boat.owner + " - " + boat.name;
      const Vector2 text = measureText(caption, 15.0f, FontWeight::SemiBold);
      label(caption, screen.x - text.x * 0.5f, screen.y - length * 0.75f - 16.0f, 15.0f,
            hostileColor, FontWeight::SemiBold);
    }

    if (boat.sunk()) continue;
    // Always show life: a health bar under the boat
    if (boat.maxHealth > 0.0f) {
      const float fraction = std::clamp(boat.health / boat.maxHealth, 0.0f, 1.0f);
      const Rectangle bar{screen.x - length * 0.6f, screen.y + length * 0.62f, length * 1.2f,
                          4.0f};
      compartmentBoard(bar, fraction, 6);
    }
  }

  // --- Naval units ----------------------------------------------------------
  // Courses first, so a hull always rides on top of the line it is sailing along.
  for (const NavalUnit& unit : game_.navalUnits()) {
    if (unit.sunk() || unit.path.size() < 1) continue;
    std::vector<LatLng> course{unit.position};
    course.insert(course.end(), unit.path.begin(), unit.path.end());
    map_.drawRoute(course, navalSelected(unit.id) ? ui::pal::BrassHi : kSteel, 1.6f, true);
  }

  // A measured order preview makes the right-click system legible before the order is issued.
  if (!selectedNaval_.empty() && mapHovered && !overRadar && !overPortPanel && !overNavalPanel &&
      mapInputAvailable && hoveredUnitId == 0 && hoveredPort == nullptr) {
    const NavalUnit* lead = game_.navalUnitById(selectedNaval_.front());
    if (lead != nullptr) {
      const LatLng target = map_.unproject(mouse);
      const bool land = router_.isLandAt(target.lat, target.lng);
      const Vector2 from = map_.project(lead->position);
      const std::vector<LatLng> course = land ? std::vector<LatLng>{}
                                               : game_.navalCourse(lead->position, target);
      const bool validCourse = course.size() >= 2;
      if (validCourse) map_.drawRoute(course, ui::pal::BrassHi, 1.6f, true);
      const Color orderColor = validCourse ? ui::pal::BrassHi : ui::pal::Alarm;
      if (!validCourse) {
        DrawLineEx(from, mouse, 1.0f, Fade(orderColor, 0.55f));
      }
      double bearing = 0.0;
      double distanceKm = 0.0;
      if (validCourse) {
        mapHeadingDegrees(course[0], course[1], bearing);
        for (size_t i = 1; i < course.size(); ++i) {
          distanceKm += haversineKm(course[i - 1], course[i]);
        }
      }
      char courseText[64];
      if (validCourse) {
        std::snprintf(courseText, sizeof(courseText), "BRG %03d  SEA %s KM",
                      static_cast<int>(bearing), number(distanceKm).c_str());
      } else {
        std::snprintf(courseText, sizeof(courseText), "NO SAFE COURSE");
      }
        const float labelX = std::clamp(mouse.x + 14.0f, viewport.x + 4.0f,
                                      viewport.x + viewport.width - 150.0f);
      const float labelY = std::clamp(mouse.y + 14.0f, viewport.y + 4.0f,
                                      viewport.y + viewport.height - 24.0f);
      ui::paperPlate({labelX - 5.0f, labelY - 3.0f, 148.0f, 22.0f});
      fonts_.draw(courseText, labelX, labelY, 11.0f * kUiTextScale, ui::pal::Ink,
                  FontWeight::SemiBold);
    }
  }

  for (const NavalUnit& unit : game_.navalUnits()) {
    if (unit.sunk()) continue;
    const Vector2 screen = map_.project(unit.position);
    if (screen.x < viewport.x - 48.0f || screen.x > viewport.x + viewport.width + 48.0f ||
        screen.y < viewport.y - 48.0f || screen.y > viewport.y + viewport.height + 48.0f) {
      continue;
    }

    const bool selected = navalSelected(unit.id);
    const float length = (map_.scale() > 8.0f ? 34.0f : 24.0f) * kUiIconScale;

    if (map_.scale() < 6.0f) {
      const float h = length * 0.62f;
      const Rectangle frame{screen.x - h, screen.y - h * 0.72f, h * 2.0f, h * 1.44f};
      const Color frameColor = selected ? ui::pal::BrassHi : ui::pal::Player;
      DrawRectangleRec({frame.x - 1.0f, frame.y - 1.0f, frame.width + 2.0f, frame.height + 2.0f},
                       Fade(ui::pal::Ink, 0.82f));
      DrawRectangleLinesEx(frame, selected ? 2.0f : 1.2f, frameColor);
      if (selected) ui::brackets({frame.x - 3.0f, frame.y - 3.0f, frame.width + 6.0f,
                                  frame.height + 6.0f}, ui::pal::BrassHi, 5.0f);
    } else if (selected) {
      const float h = length * 0.55f;
      ui::brackets({screen.x - h, screen.y - h, h * 2.0f, h * 2.0f}, kGold);
    }

    double drawHeading = unit.headingDeg;
    if (!unit.path.empty()) {
      double pathHeading = 0.0;
      if (mapHeadingDegrees(unit.position, unit.path.front(), pathHeading)) {
        drawHeading = pathHeading;
      }
    }
    if (naval_.ready(unit.kind)) {
      const Color tint = unit.kind == NavalModelKind::submarine ? ui::pal::SubmarineTint
                                                                : ui::pal::VesselTint;
      naval_.drawHull(unit.kind, drawHeading, screen, length, tint);
    } else {
      // Fallback when the hull models are missing: a small wedge pointing along the course.
      const float angle = static_cast<float>((drawHeading - 90.0) * PI / 180.0);
      const float size = length * 0.4f;
      const Vector2 nose{screen.x + std::cos(angle) * size,
                         screen.y + std::sin(angle) * size};
      const Vector2 left{screen.x + std::cos(angle + 2.4f) * size,
                         screen.y + std::sin(angle + 2.4f) * size};
      const Vector2 right{screen.x + std::cos(angle - 2.4f) * size,
                          screen.y + std::sin(angle - 2.4f) * size};
      DrawTriangle(nose, right, left,
                   unit.kind == NavalModelKind::submarine ? kSteel : kBlue);
    }
  }

  // --- Trade vessels --------------------------------------------------------
  // Cargo hulls are deliberately drawn after the navy and the bot boats: a lone merchantman
  // is easy to lose among the white warships and the rival hulls, so it gets a high-contrast
  // silhouette, a pulsing ring and a nameplate that sits above the map.
  for (const ActiveVoyage& voyage : game_.voyages()) {
    LatLng position;
    if (!interpolateRoutePosition(voyage.route, voyage.progress, position)) continue;

    LatLng ahead;
    const double lookahead = std::min(voyage.progress, 100.0 - 0.6);
    interpolateRoutePosition(voyage.route, lookahead + 0.6, ahead);

    double heading = 0.0;
    if (!mapHeadingDegrees(position, ahead, heading)) heading = 0.0;

    const Vector2 screen = map_.project(position);
    if (screen.x < viewport.x - 90.0f || screen.x > viewport.x + viewport.width + 90.0f ||
        screen.y < viewport.y - 90.0f || screen.y > viewport.y + viewport.height + 90.0f) {
      continue;
    }

    const float angle = static_cast<float>((heading - 90.0) * PI / 180.0);
    const Vector2 forward{std::cos(angle), std::sin(angle)};
    const Vector2 right{-forward.y, forward.x};
    auto offset = [&](float along, float across) {
      return Vector2{screen.x + forward.x * along + right.x * across,
                     screen.y + forward.y * along + right.y * across};
    };

    // Wake: a few translucent strokes trailing astern.
    for (int wake = 0; wake < 3; ++wake) {
      const float across = (static_cast<float>(wake) - 1.0f) * 5.0f;
      const float stern = 22.0f + static_cast<float>(wake) * 3.0f;
      DrawLineEx(offset(-stern, across), offset(-stern - 16.0f - wake * 5.0f, across), 2.0f,
                 ui::pal::Wake);
    }

    // Pulsing ring, so the eye finds the vessel even at world zoom.
    const float pulse = 2.0f * std::sin(static_cast<float>(nowMs_) * 0.006f);
    DrawCircleLines(static_cast<int>(screen.x), static_cast<int>(screen.y),
                    25.0f + pulse, ui::pal::SignalAmber);

    // The crossing the index is following wears a brass bracket until another is chosen.
    if (!highlightVoyageId_.empty() && voyage.id == highlightVoyageId_) {
      const float h = 30.0f;
      ui::brackets({screen.x - h, screen.y - h, h * 2.0f, h * 2.0f}, ui::pal::BrassHi, 9.0f);
    }

    // The navigation fleet sails the default hull model, the same baked sheet every other
    // hull uses, so a merchantman reads as a ship rather than a flat chart symbol. The flat
    // silhouette is kept only for a build with no models installed.
    constexpr float kHullLength = 38.0f;
    constexpr float kHullBeam = 14.0f;
    if (naval_.ready(NavalModelKind::other)) {
      naval_.drawHull(NavalModelKind::other, heading, screen, kHullLength, WHITE);
    } else {
      const Vector2 hull[5] = {
          offset(-kHullLength * 0.45f, -kHullBeam * 0.5f),
          offset(-kHullLength * 0.45f, kHullBeam * 0.5f),
          offset(kHullLength * 0.18f, kHullBeam * 0.5f),
          offset(kHullLength * 0.58f, 0.0f),
          offset(kHullLength * 0.18f, -kHullBeam * 0.5f)};
      DrawTriangleFan(hull, 5, ui::pal::BrassHi);
      for (int edge = 0; edge < 5; ++edge) {
        DrawLineEx(hull[edge], hull[(edge + 1) % 5], 2.0f, ui::pal::HullInk);
      }
      const Vector2 bridge = offset(-13.0f, 0.0f);
      DrawRectanglePro({bridge.x, bridge.y, 9.0f, 11.0f}, {4.5f, 5.5f}, heading,
                       ui::pal::CargoPaper);
    }

    // Nameplate: vessel, destination and progress, on a dark plate that stays legible
    // over land, ocean and bot-boat captions.
    const Vessel* vessel = catalog_.vesselById(voyage.vesselId);
    const Port* destination = catalog_.portById(voyage.toPortId);
    const std::string owner = vessel != nullptr && !vessel->companyName.empty()
                                  ? vessel->companyName
                                  : "TRADE VESSEL";
    const std::string caption = trimTo(owner, 22) + "  >  " +
                                trimTo(destination != nullptr ? destination->name : "UNKNOWN", 20);
    const double remainingKm =
        std::max(0.0, voyage.distanceKm * (1.0 - voyage.progress / 100.0));
    const std::string progress = std::to_string(static_cast<int>(std::round(voyage.progress))) +
                                 "%  |  " +
                                 std::to_string(static_cast<long long>(std::round(remainingKm))) +
                                 " km to run";
    const Vector2 captionSize = measureText(caption, 14.0f, FontWeight::SemiBold);
    const Vector2 progressSize = measureText(progress, 12.0f, FontWeight::Regular);
    const float plateW = std::max(captionSize.x, progressSize.x) + 16.0f;
    const float plateH = captionSize.y + progressSize.y + 10.0f;
    float plateX = screen.x - plateW * 0.5f;
    plateX = std::clamp(plateX, viewport.x + 6.0f, viewport.x + viewport.width - plateW - 6.0f);
    float plateY = screen.y - 58.0f - plateH;
    if (plateY < viewport.y + 6.0f) plateY = screen.y + 34.0f;
    ui::paperPlate({plateX, plateY, plateW, plateH});
    label(caption, plateX + 8.0f, plateY + 4.0f, 14.0f, ui::pal::Ink, FontWeight::SemiBold);
    label(progress, plateX + 8.0f, plateY + 5.0f + captionSize.y, 12.0f, ui::pal::Ink,
          FontWeight::Regular);
  }

  // The combat layer rides on top of the hulls: wrecks, rounds in flight and the particles
  // they throw. Status bars are drawn after it so a smoke cloud never hides a health readout.
  combat_.draw(map_, naval_, viewport, game_);

  // Status overlays ride on top of the hulls: a small bar and power for a lone ship, and one
  // pooled banner per group of ships.
  drawNavalOverlays(viewport);

  // --- Hovered bot boat readout --------------------------------------------
  // Concise Age of Empires 3 style vessel hover card: name, country origin, life
  if (hoveredBoatId != 0 && mapInputAvailable) {
    const BotBoat* boat = game_.botBoatById(hoveredBoatId);
    if (boat != nullptr && !boat->sunk()) {
      drawBoatHoverCard(map_.project(boat->position), boat->name,
                        boat->owner.empty() ? "UNKNOWN" : boat->owner,
                        boat->health, boat->maxHealth, rivalColor(boat->owner));
    }
  }

  // --- Hovered harbour readout ---------------------------------------------
  // A harbour under the cursor reports its status and available services.
  if (hoveredPort != nullptr && hoveredUnitId == 0 && mapInputAvailable && !overPortPanel) {
    std::vector<Armament> guns;
    float reachKm = 0.0f;
    std::string tag;
    Color tagColor = kSteel;
    if (game_.portOwned(hoveredPort->id)) {
      guns = hoveredPort->equippedArmement;
      if (guns.empty()) guns.push_back(basicPortArmament());
      reachKm = batteryReachKm(guns);
      tag = "YOUR PORT";
      tagColor = kGreen;
    } else {
      // An untouched neutral harbour still carries the battery it will man if attacked, so its
      // power can be read before the first round is fired.
      guns = harbourBattery(hoveredPort->attack);
      const std::string holder = game_.factionNameForPort(hoveredPort->id);
      if (!holder.empty()) {
        tag = trimTo(holder, 22);
        tagColor = kBot;
      } else if (game_.portContested(hoveredPort->id)) {
        tag = "CONTESTED";
        tagColor = kRed;
      } else {
        tag = "NEUTRAL PORT";
      }
    }
    std::string srvText;
    if (hoveredPort->craneFixed == "Y") srvText += (srvText.empty() ? "" : " · ") + std::string("Crane");
    if (!hoveredPort->drydock.empty() && hoveredPort->drydock != "N") srvText += (srvText.empty() ? "" : " · ") + std::string("Drydock");
    if (hoveredPort->fuelOil == "Y" || hoveredPort->diesel == "Y") srvText += (srvText.empty() ? "" : " · ") + std::string("Fuel");
    if (hoveredPort->commRail == "Y") srvText += (srvText.empty() ? "" : " · ") + std::string("Rail");
    if (hoveredPort->commAir == "Y") srvText += (srvText.empty() ? "" : " · ") + std::string("Air");

    drawBatteryCard(map_.project(hoveredPort->position), trimTo(hoveredPort->name, 24), tag,
                    tagColor, batteryPower(guns), reachKm, srvText);
  }

  // --- Hovered ship readout -------------------------------------------------
  // Concise Age of Empires 3 style vessel hover card: name, origin, life
  if (hoveredUnitId != 0 && mapInputAvailable) {
    const NavalUnit* unit = game_.navalUnitById(hoveredUnitId);
    if (unit != nullptr && !unit->sunk()) {
      const Fleet* fleet = game_.fleetForUnit(unit->id);
      const std::string origin = fleet != nullptr ? fleet->name : "ADMIRALTY";
      drawBoatHoverCard(map_.project(unit->position), unit->className, origin,
                        unit->health, unit->maxHealth, kGreen);
    }
  }

  // The order marker contracts into its final bearing point as the brief plotting arc fades.
  if (nowMs_ < moveMarkerUntilMs_) {
    const Vector2 marker = map_.project(moveMarker_);
    const float remain = static_cast<float>(moveMarkerUntilMs_ - nowMs_) / 1400.0f;
    const float radius = 4.0f + 15.0f * remain;
    DrawCircleSectorLines(marker, radius, 210.0f, 330.0f, 16, ui::pal::BrassHi);
    DrawCircleSectorLines(marker, radius, 30.0f, 150.0f, 16, ui::pal::BrassHi);
    DrawCircleV(marker, 2.0f, ui::pal::BrassHi);
  }

  // The drag rectangle while a box selection is being pulled.
  if (boxSelecting_) {
    const Rectangle box{std::min(boxStart_.x, boxCurrent_.x),
                        std::min(boxStart_.y, boxCurrent_.y),
                        std::fabs(boxCurrent_.x - boxStart_.x),
                        std::fabs(boxCurrent_.y - boxStart_.y)};
    DrawLineEx({box.x, box.y}, {box.x + box.width, box.y}, 1.0f, ui::pal::BrassHi);
    DrawLineEx({box.x + box.width, box.y}, {box.x + box.width, box.y + box.height},
               1.0f, ui::pal::BrassHi);
    DrawLineEx({box.x + box.width, box.y + box.height}, {box.x, box.y + box.height},
               1.0f, ui::pal::BrassHi);
    DrawLineEx({box.x, box.y + box.height}, {box.x, box.y}, 1.0f, ui::pal::BrassHi);
    for (float x = box.x; x < box.x + box.width; x += 10.0f)
      DrawLineEx({x, box.y}, {std::min(x + 5.0f, box.x + box.width), box.y}, 2.0f, ui::pal::Hull);
    for (float x = box.x; x < box.x + box.width; x += 10.0f)
      DrawLineEx({x, box.y + box.height},
                 {std::min(x + 5.0f, box.x + box.width), box.y + box.height}, 2.0f, ui::pal::Hull);
  }

  // --- Map input: selection and move orders ---------------------------------
  // The action panel is drawn after the map, so its bounds are tested here too: a click that
  // lands on a button must not also fall through to the water underneath it.
  if (mapHovered && mapInputAvailable && !overNavalPanel && !overPortPanel && !overRadar &&
      !overIndexPanel) {
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      const bool additive = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
      const int unitId = navalUnitAtScreen(mouse, 18.0f);
      const Port* hitPort =
          unitId == 0 ? map_.portAtScreen(catalog_.ports(), mouse, 14.0f) : nullptr;

      if (unitId != 0) {
        if (additive) {
          toggleNavalSelection(unitId);
        } else {
          selectNavalUnit(unitId);
        }
        selectedPort_ = nullptr;
        clickConsumed_ = true;
      } else if (hitPort != nullptr) {
        selectedPort_ = hitPort;
        if (!additive) selectedNaval_.clear();
        clickConsumed_ = true;
      } else {
        // Empty water: dismiss the harbour panel and clear the force, so a click on open
        // chart always returns to the map. It also begins a box selection, so a whole task
        // force can be swept up at once.
        selectedPort_ = nullptr;
        if (!additive) selectedNaval_.clear();
        boxSelecting_ = true;
        boxStart_ = mouse;
        boxCurrent_ = mouse;
      }
    }

    if (boxSelecting_ && IsMouseButtonDown(MOUSE_BUTTON_LEFT)) boxCurrent_ = mouse;
    if (boxSelecting_ && IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
      boxSelecting_ = false;
      selectNavalInRect(boxStart_, boxCurrent_);
    }

    // A right click that was not a pan is an order for everything selected: on an enemy hull
    // it is an attack order, on open water a move order. This is the RTS rule - the cursor
    // decides what kind of order the player is giving.
    if (IsMouseButtonReleased(MOUSE_BUTTON_RIGHT) && !rightDragged_ && !selectedNaval_.empty()) {
      const int boatId = botBoatAtScreen(mouse, 26.0f);
      const BotBoat* boat = boatId != 0 ? game_.botBoatById(boatId) : nullptr;

      if (boat != nullptr) {
        std::string error;
        const int ordered = game_.orderNavalUnitsAttack(selectedNaval_, boatId, error);
        if (ordered > 0) {
          attackMarkerBoatId_ = boatId;
          attackMarkerUntilMs_ = nowMs_ + 2200.0;
          showToast("Fleet engaging " + boat->name + ".");
        } else {
          showToast(error.empty() ? "That hull cannot be engaged." : error,
                    error.empty() ? kToastWarn : kToastAlarm);
        }
      } else {
        // A harbour the player does not own is a target rather than a piece of water: the
        // right click sends the selection to bombard it, which is the only way to take one.
        const Port* hitPort = map_.portAtScreen(catalog_.ports(), mouse, 14.0f);
        if (hitPort != nullptr && !game_.portOwned(hitPort->id)) {
          std::string error;
          const int ordered = game_.orderNavalUnitsAttackPort(selectedNaval_, hitPort->id, error);
          if (ordered > 0) {
            showToast("Fleet bombarding " + hitPort->name + ".");
          } else {
            showToast(error.empty() ? "That harbour cannot be attacked." : error,
                      error.empty() ? kToastWarn : kToastAlarm);
          }
        } else {
          const LatLng target = map_.unproject(mouse);
          const int ordered = game_.orderNavalUnits(selectedNaval_, target);
          if (ordered > 0) {
            moveMarker_ = target;
            moveMarkerUntilMs_ = nowMs_ + 1400.0;
          } else {
            // Say why nothing moved rather than swallowing the click.
            showToast("No course to that point.", kToastWarn);
          }
        }
      }
      clickConsumed_ = true;
    }
  } else if (IsMouseButtonReleased(MOUSE_BUTTON_LEFT)) {
    boxSelecting_ = false;
  }

  if (indexPanelOpen_ && !pauseMenu_) drawIndexPanel();
  if (selectedPort_ != nullptr) drawPortPanel();
  drawVoyagePanel();
}

std::vector<PortModules> generateAllModules() {
  //need to adapt price everywhere btw
  std::vector<PortModules> modules;
  PortModules streamJammer;
  streamJammer.module_id = 1;
  streamJammer.moduleCost = 600;
  streamJammer.moduleDescription = "Jams communication between ports";
  streamJammer.moduleName = "Stream Jammer";
  modules.push_back(streamJammer);

  PortModules shipyard;
  shipyard.module_id = 2;
  shipyard.moduleCost = 200;
  shipyard.moduleDescription = "This port is now able to build any naval ship you unlocked";
  shipyard.moduleName = "Shipyard";
  modules.push_back(shipyard);

    PortModules commercialPort;
  commercialPort.module_id = 3;
  commercialPort.moduleCost = 500;
  commercialPort.moduleDescription = "+15% income for every transaction navigation going out from this port";
  commercialPort.moduleName = "Commercial Port";
  modules.push_back(commercialPort);

    PortModules artilleryBattery;
  artilleryBattery.module_id = 4;
  artilleryBattery.moduleCost = 700;
  artilleryBattery.moduleDescription = "Artillery Battery deals more damage to enemy ships if attacked";
  artilleryBattery.moduleName = "Artillery Battery";
  modules.push_back(artilleryBattery);

    PortModules steel_shielding;
  steel_shielding.module_id = 5;
  steel_shielding.moduleCost = 650;
  steel_shielding.moduleDescription = "Great reduction of damage by enemy submarines and ships";
  steel_shielding.moduleName = "Steel Shielding";
  modules.push_back(steel_shielding);

  PortModules controlTower;
  controlTower.module_id = 6;
  controlTower.moduleCost = 450;
  controlTower.moduleDescription = "Give the capacity of ports to detect submarines and ships from further";
  controlTower.moduleName = "Control Tower";
  modules.push_back(controlTower);

  PortModules torpedoStriker;
  torpedoStriker.module_id = 7;
  torpedoStriker.moduleCost = 550;
  torpedoStriker.moduleDescription = "Ports deal more damage to submarine and slightly more to ships";
  torpedoStriker.moduleName = "Torpedo Striker";
  modules.push_back(torpedoStriker);
  return modules;
}

/// The catalogue is constant, so build the module list once instead of on every frame.
const std::vector<PortModules>& allPortModules() {
  static const std::vector<PortModules> modules = generateAllModules();
  return modules;
}

void App::panToSlowly(const LatLng& target, float minScale) {
  focusFrom_ = map_.center();
  focusTo_ = target;
  focusFromScale_ = map_.scale();
  focusToScale_ = std::max(minScale, focusFromScale_);
  focusStartMs_ = nowMs_;
  focusDurationMs_ = 1600.0;
  focusMinScale_ = minScale;
  focusActive_ = true;
}

Rectangle App::indexPanelBounds() const {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const float panelWidth = 330.0f;
  // Docked to one fixed strip of the chart: the index never slides about. When a harbour
  // panel is open it is drawn over this strip, so the index simply steps out of the way.
  return Rectangle{width - 12.0f - panelWidth, kTopBar + 12.0f, panelWidth,
                   height - kTopBar - kBottomBar - 24.0f};
}

void App::drawIndexPanel() {
  const Rectangle panel = indexPanelBounds();
  raisedPanel(panel);
  const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 28.0f};
  headerStrip(header);
  label("COMMAND INDEX", header.x + 20.0f, header.y + 5.0f, 15.0f, kText, FontWeight::Bold);

  struct IndexRow {
    int kind = 0;  // 0 = owned harbour, 1 = naval hull, 2 = trading vessel
    std::string title;
    std::string meta;
    Color tone = kText;
    LatLng at{};
    const Port* port = nullptr;
    int unitId = 0;
    int fleetId = 0;
    std::string voyageId;
  };
  std::vector<IndexRow> rows;

  // --- Only what the player actually commands ---------------------------------
  // Owned harbours, alphabetically.
  std::vector<const Port*> ports;
  for (const Port& port : catalog_.ports()) {
    if (port.hasPosition() && game_.portOwned(port.id)) ports.push_back(&port);
  }
  std::stable_sort(ports.begin(), ports.end(),
                   [](const Port* a, const Port* b) { return a->name < b->name; });
  for (const Port* port : ports) {
    IndexRow row;
    row.kind = 0;
    row.title = port->name;
    row.meta = "LEVEL " + std::to_string(game_.portLevel(port->id)) + " / " +
               std::to_string(MAX_PORT_LEVEL) + "  |  " +
               std::to_string(game_.portSlotCount(port->id)) + " MODULE SLOTS";
    row.tone = kBlue;
    row.at = port->position;
    row.port = port;
    rows.push_back(row);
  }

  // Naval hulls. A hull in a fleet is grouped: the row names the fleet and its admiral, and
  // clicking it takes the whole formation instead of one ship.
  int hullCount = 0;
  for (const NavalUnit& unit : game_.navalUnits()) {
    if (unit.sunk()) continue;
    ++hullCount;
    const Fleet* fleet = game_.fleetForUnit(unit.id);
    const Admiral* admiral = fleet != nullptr ? game_.admiralById(fleet->admiralId) : nullptr;
    IndexRow row;
    row.kind = 1;
    row.title = unit.className;
    row.meta = "HP " + number(unit.health) + "/" + number(unit.maxHealth) + "  |  " +
               (unit.moving() ? "UNDER WAY" : "HOLDING STATION");
    if (fleet != nullptr) {
      row.meta = trimTo(fleet->name, 15) +
                 (admiral != nullptr ? " / ADM " + trimTo(admiral->fullName(), 14) : "") +
                 "  |  " + (unit.moving() ? "AT SEA" : "IN PORT");
    }
    row.tone = unit.moving() ? kGold : kGreen;
    row.at = unit.position;
    row.unitId = unit.id;
    row.fleetId = fleet != nullptr ? fleet->id : 0;
    rows.push_back(row);
  }

  // The navigation fleet: only the player's own crossings are listed.
  for (const ActiveVoyage& voyage : game_.voyages()) {
    LatLng at;
    if (!interpolateRoutePosition(voyage.route, voyage.progress, at)) continue;
    const Vessel* vessel = catalog_.vesselById(voyage.vesselId);
    const Port* to = catalog_.portById(voyage.toPortId);
    IndexRow row;
    row.kind = 2;
    row.title = vessel != nullptr && !vessel->companyName.empty() ? vessel->companyName
                                                                  : "TRADE VESSEL";
    row.meta = "> " + (to != nullptr ? to->name : std::string("UNKNOWN")) + "  |  " +
               std::to_string(static_cast<int>(std::round(voyage.progress))) + "%  |  " +
               number(voyage.distanceKm * (1.0 - voyage.progress / 100.0)) + " KM TO RUN";
    row.tone = kAccent;
    row.at = at;
    row.voyageId = voyage.id;
    rows.push_back(row);
  }

  auto fleetCentre = [&](const Fleet& fleet) {
    double lat = 0.0;
    double lng = 0.0;
    int live = 0;
    for (const int id : fleet.unitIds) {
      const NavalUnit* member = game_.navalUnitById(id);
      if (member == nullptr || member->sunk()) continue;
      lat += member->position.lat;
      lng += member->position.lng;
      ++live;
    }
    return live > 0 ? LatLng{lat / live, lng / live} : LatLng{0.0, 0.0};
  };

  const std::string count = std::to_string(ports.size()) + " PORTS  |  " +
                            std::to_string(hullCount) + " HULLS  |  " +
                            std::to_string(game_.voyages().size()) + " AT SEA";
  label(count, header.x + header.width - 10.0f - measureText(count, 10.0f, FontWeight::Bold).x,
        header.y + 9.0f, 10.0f, kMuted, FontWeight::Bold);

  const float listTop = header.y + header.height + 8.0f;
  const Rectangle list{panel.x + 6.0f, listTop, panel.width - 12.0f,
                       panel.y + panel.height - listTop - 8.0f};
  const float rowHeight = 52.0f;
  const float total = static_cast<float>(rows.size()) * rowHeight;
  if (CheckCollisionPointRec(GetMousePosition(), list)) {
    indexScroll_ -= GetMouseWheelMove() * 64.0f;
    indexScroll_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), indexScroll_));
  }

  BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y),
                   static_cast<int>(list.width), static_cast<int>(list.height));
  const int firstVisible = static_cast<int>(indexScroll_ / rowHeight);
  const int lastVisible =
      std::min(static_cast<int>(rows.size()) - 1,
               firstVisible + static_cast<int>(list.height / rowHeight) + 2);
  const Vector2 mouse = GetMousePosition();
  bool goAdmiralty = false;
  int admiraltyFleet = 0;

  for (int index = std::max(0, firstVisible); index <= lastVisible; ++index) {
    const IndexRow& row = rows[static_cast<size_t>(index)];
    const float y = list.y + static_cast<float>(index) * rowHeight - indexScroll_;
    const Rectangle bounds{list.x + 2.0f, y + 3.0f, list.width - 6.0f, rowHeight - 6.0f};
    const bool hovered = CheckCollisionPointRec(mouse, bounds);
    ui::listRow(bounds, false, hovered);

    // The row's lead-in repeats the chart's own signal: anchor for a harbour, hull diamond
    // for a warship, cargo chevron for a crossing.
    const Vector2 mark{bounds.x + 20.0f, bounds.y + bounds.height * 0.5f};
    const char* rowIcon = row.kind == 0 ? "port" : (row.kind == 1 ? "warship" : "cargo");
    if (!drawIconByName(rowIcon, {mark.x - 10.0f, mark.y - 10.0f, 20.0f, 20.0f}, row.tone)) {
      if (row.kind == 0) {
        ui::chartAnchor(mark, 8.0f, row.tone);
      } else if (row.kind == 1) {
        DrawTriangle({mark.x, mark.y - 8.0f}, {mark.x + 8.0f, mark.y}, {mark.x, mark.y + 8.0f},
                     row.tone);
        DrawTriangle({mark.x, mark.y - 8.0f}, {mark.x, mark.y + 8.0f}, {mark.x - 8.0f, mark.y},
                     row.tone);
      } else {
        DrawTriangle({mark.x + 7.0f, mark.y}, {mark.x - 5.0f, mark.y - 6.0f},
                     {mark.x - 5.0f, mark.y + 6.0f}, row.tone);
      }
    }

    const bool grouped = row.kind == 1 && row.fleetId != 0;
    const Rectangle chip{bounds.x + bounds.width - 100.0f, bounds.y + 14.0f, 92.0f, 24.0f};
    const bool overChip = grouped && CheckCollisionPointRec(mouse, chip);
    label(trimTo(row.title, grouped ? 20 : 26), bounds.x + 38.0f, bounds.y + 6.0f, 15.0f,
          kText, FontWeight::Bold);
    label(trimTo(row.meta, grouped ? 30 : 32), bounds.x + 38.0f, bounds.y + 28.0f, 12.0f,
          kMuted);

    if (grouped) {
      // A hull under a flag officer can be managed where that officer is: the chip redirects
      // to the Admiralty desk with this fleet already selected.
      if (button(chip, "Admiralty", true)) {
        clickConsumed_ = true;
        goAdmiralty = true;
        admiraltyFleet = row.fleetId;
      }
    } else if (hovered) {
      const std::string hint = row.kind == 0 ? "CHART" : (row.kind == 1 ? "TRACK" : "FOLLOW");
      label(hint, bounds.x + bounds.width - 10.0f -
                       measureText(hint, 10.0f, FontWeight::Bold).x,
            bounds.y + 20.0f, 10.0f, ui::pal::BrassHi, FontWeight::Bold);
    }

    if (hovered && !overChip && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      clickConsumed_ = true;
      if (row.kind == 0 && row.port != nullptr) {
        selectedNaval_.clear();
        selectedPort_ = row.port;
        panToSlowly(row.at, 6.0f);
      } else if (row.kind == 1) {
        selectedPort_ = nullptr;
        if (row.fleetId != 0) {
          const Fleet* fleet = game_.fleetById(row.fleetId);
          if (fleet != nullptr) {
            selectedNaval_.clear();
            for (const int id : fleet->unitIds) {
              const NavalUnit* member = game_.navalUnitById(id);
              if (member != nullptr && !member->sunk()) selectedNaval_.push_back(id);
            }
            panToSlowly(fleetCentre(*fleet), 6.0f);
          }
        } else {
          selectNavalUnit(row.unitId);
          panToSlowly(row.at, 6.0f);
        }
      } else if (row.kind == 2) {
        highlightVoyageId_ = row.voyageId;
        panToSlowly(row.at, 5.0f);
      }
    }
  }
  EndScissorMode();

  if (rows.empty()) {
    label("Nothing under your flag yet.", list.x + 8.0f, list.y + 8.0f, 14.0f, kMuted);
  }

  if (goAdmiralty) {
    fleetCommandSelected_ = admiraltyFleet;
    admiralAssignTarget_ = admiraltyFleet;
    const Fleet* fleet = game_.fleetById(admiraltyFleet);
    fleetCommandTab_ = fleet != nullptr && fleet->admiralId != 0 ? 1 : 0;
    screen_ = Screen::FleetCommand;
    focusActive_ = false;
  }
}

void App::drawPortPanel() {
  mapInputAvailable_ = false;
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Port& port = *selectedPort_;
  // A selection change or a closed panel dismisses the fit-a-module list and the armament
  // screen too.
  if (modulePopupPortId_ != 0 && modulePopupPortId_ != port.id) modulePopupPortId_ = 0;
  if (armamentPortId_ != 0 && armamentPortId_ != port.id) armamentPortId_ = 0;

  // A different harbour re-enters with a quick settle, so changing selection feels like
  // pulling a fresh folder rather than every field flipping in place.
  if (portPanelShown_ != selectedPort_) {
    portPanelShown_ = selectedPort_;
    animRestart(kAnimPortPanel);
  }
  const float entrance = anim::outCubic(animIn(kAnimPortPanel, 200.0));

  const Rectangle panel{width - 344.0f, kTopBar + 12.0f + (1.0f - entrance) * 10.0f, 332.0f,
                        height - kTopBar - kBottomBar - 24.0f};
  raisedPanel(panel);
  const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 26.0f};
  headerStrip(header);
  labelOutlined("PORT INFORMATION", header.x + 22.0f, header.y + 6.0f, 14.0f, kText);

  float y = panel.y + 40.0f;
  label(trimTo(port.name, 30), panel.x + 14.0f, y, 22.0f, kAccent, FontWeight::Bold);
  y += 28.0f;

  const Texture2D* flag = flagForOrigin(catalog_.countryNameFor(port.country));
  // Who holds the harbour reads as an authoritative naval plaque across the panel
  const std::string portOwner = game_.factionNameForPort(port.id);
  const bool ownedPort = game_.portOwned(port.id);
  {
    const Rectangle band{panel.x + 14.0f, y, panel.width - 28.0f, 32.0f};
    const Color tone = ownedPort ? kGreen : (portOwner.empty() ? ui::pal::Parchment : kRed);
    ui::fillChamfered(band, 3.0f, ownedPort ? ui::pal::WalnutLo : ui::pal::Well);
    ui::brassFrame(band, 1.5f, false);
    if (flag != nullptr) drawFlag(*flag, {band.x + 6.0f, band.y + 6.0f, 28.0f, 18.0f});
    const std::string bandText =
        ownedPort ? "COMMAND PORT  ·  LEVEL " + std::to_string(game_.portLevel(port.id)) + " / " +
                        std::to_string(MAX_PORT_LEVEL)
                  : (portOwner.empty() ? "UNCLAIMED  ·  " + moneyText(portCost(port))
                                       : "HELD BY " + portOwner);
    label(trimTo(bandText, 32), band.x + (flag != nullptr ? 44.0f : 12.0f), band.y + 7.0f, 15.0f,
          tone, FontWeight::Bold);
  }
  y += 36.0f;

  auto detail = [&](const std::string& key, const std::string& value) {
    label(key, panel.x + 14.0f, y, 15.0f, kMuted, FontWeight::SemiBold);
    label(trimTo(value, 24), panel.x + 150.0f, y, 15.0f, kText, FontWeight::Bold);
    y += 19.0f;
  };

  {
    const float lat = port.position.lat;
    const float lng = port.position.lng;
    const std::string latStr = std::to_string(std::abs(lat)).substr(0, 6) + (lat >= 0 ? "N" : "S");
    const std::string lngStr = std::to_string(std::abs(lng)).substr(0, 7) + (lng >= 0 ? "E" : "W");
    detail("Position", latStr + "  " + lngStr);
  }
  detail("Harbour size", harborSizeLabel(port.harborSize));
  detail("Max vessel", port.maxVessel.empty() ? "-" : port.maxVessel);
  detail("Repair code", port.repairCode.empty() ? "-" : port.repairCode);

  y += 8.0f;

  // --- Combat stats ----------------------------------------------------------
  // Health, defense and attack were once drawn as three bare numbers stacked on the same
  // spot, so only the last survived. They are now a labelled, colour-coded card row, and a
  // pointer resting on one explains what the figure actually governs.
  sectionTitle("COMBAT STATS", panel.x + 14.0f, y, panel.width - 28.0f);
  y += 22.0f;

  struct StatCard {
    const char* caption;
    int value;
    Color color;
    const char* tooltip;
  };
  const StatCard stats[3] = {
      {"HEALTH", port.health, kGreen,
       "Structural condition of the harbour. Bombardment drains it; repairs restore it."},
      {"DEFENSE", port.def, kBlue,
       "Coastal battery strength. Determines how long a rival squadron must bombard before "
       "the defences break."},
      {"ATTACK", port.attack, kRed,
       "Damage the harbour's battery deals to hostile hulls inside its firing envelope."},
  };
  const float statGap = 5.0f;
  const float statWidth = (panel.width - 28.0f - statGap * 2.0f) / 3.0f;
  const float statHeight = 46.0f;
  for (int i = 0; i < 3; ++i) {
    const Rectangle card{panel.x + 14.0f + static_cast<float>(i) * (statWidth + statGap), y,
                         statWidth, statHeight};
    drawStatGauge(card, stats[i].caption, std::to_string(stats[i].value),
                  static_cast<float>(stats[i].value) / 100.0f, stats[i].color);
    if (CheckCollisionPointRec(GetMousePosition(), card)) {
      ui::outlineChamfered(card, 3.0f, Fade(stats[i].color, 0.55f));
      setTooltip(GetMousePosition(), stats[i].tooltip, stats[i].caption, 230.0f);
    }
  }
  y += statHeight + 8.0f;

  const float serviceY = y;
  sectionTitle("HARBOUR SERVICES", panel.x + 14.0f, serviceY, panel.width - 28.0f);
  y += 24.0f;
  struct ServiceLamp { const char* name; int glyph; const char* icon; };
  std::vector<ServiceLamp> activeServices;
  if (port.craneFixed == "Y") activeServices.push_back({"Crane", 2, "service_crane"});
  if (!port.drydock.empty() && port.drydock != "N") activeServices.push_back({"Dry dock", 5, "service_repair"});
  if (port.fuelOil == "Y" || port.diesel == "Y") activeServices.push_back({"Fuel", 4, "service_fuel"});
  if (port.commRail == "Y") activeServices.push_back({"Rail", 1, "service_rail"});
  if (port.commAir == "Y") activeServices.push_back({"Air", 6, "service_air"});

  const float serviceGap = 6.0f;
  const float serviceWidth = (panel.width - 28.0f - serviceGap * 2.0f) / 3.0f;
  const float serviceHeight = 36.0f;

  if (activeServices.empty()) {
    label("No specialized harbour services (Anchorage only)", panel.x + 14.0f, y + 4.0f, 12.0f, kMuted);
    y += 24.0f;
  } else {
    for (size_t i = 0; i < activeServices.size(); ++i) {
      const Rectangle service{
          panel.x + 14.0f + static_cast<float>(i % 3) * (serviceWidth + serviceGap),
          y + static_cast<float>(i / 3) * (serviceHeight + serviceGap), serviceWidth, serviceHeight};
      sunkenPanel(service);
      ui::brassFrame(service, 1.0f, false);
      const Color serviceTone = ui::pal::BrassHi;
      if (!drawIconByName(activeServices[i].icon,
                          {service.x + 5.0f, service.y + 6.0f, 22.0f, 22.0f}, serviceTone)) {
        drawModuleGlyph(activeServices[i].glyph, {service.x + 15.0f, service.y + service.height * 0.5f},
                        10.0f, serviceTone);
      }
      label(activeServices[i].name, service.x + 30.0f, service.y + 8.0f, 13.0f,
            ui::pal::Parchment, FontWeight::Bold);
      if (CheckCollisionPointRec(GetMousePosition(), service)) {
        setTooltip(GetMousePosition(),
                   std::string(activeServices[i].name) + " is available at this harbour.",
                   "HARBOUR SERVICE");
      }
    }
    const int rows = (static_cast<int>(activeServices.size()) + 2) / 3;
    y += static_cast<float>(rows) * (serviceHeight + serviceGap) + 4.0f;
  }



  if (!game_.portOwned(port.id)) {
    // A harbour is not bought off the map. Its battery has to be broken first, by a squadron
    // sent to bombard it; the bar is the siege's progress and the button only opens the
    // purchase once the defences are down.
    const double defence = game_.portDefence(port.id);
    const double defenceMax = std::max(1.0, game_.portDefenceMax(port.id));
    const bool broken = game_.portDefeated(port.id);

    label(broken ? "HARBOUR DEFENCES BROKEN" : "HARBOUR DEFENCES", panel.x + 14.0f, y, 14.0f,
          broken ? kGreen : kAccent, FontWeight::Bold);
    const int displayDef = broken ? 0 : std::max(1, static_cast<int>(std::round(defence)));
    const int displayMax = static_cast<int>(std::round(defenceMax));
    const std::string pool = std::to_string(displayDef) + " / " + std::to_string(displayMax);
    label(pool, panel.x + panel.width - 14.0f - measureText(pool, 13.0f, FontWeight::Bold).x, y,
          13.0f, broken ? kGreen : kText, FontWeight::Bold);
    y += 18.0f;
    healthBar({panel.x + 14.0f, y, panel.width - 28.0f, 6.0f},
              static_cast<float>(defence / defenceMax));
    y += 14.0f;

    if (broken) {
      const bool affordable = game_.money() >= portCost(port);
      if (button({panel.x + 14.0f, y, panel.width - 28.0f, 34.0f},
                 "Buy for " + moneyText(portCost(port)), affordable, true)) {
        std::string error;
        if (game_.claimPort(port.id, error)) showToast("Claimed " + port.name, kToastGood);
        else showToast(error, kToastAlarm);
      }
    } else {
      button({panel.x + 14.0f, y, panel.width - 28.0f, 34.0f}, "Defeat the harbour first", false,
             true);
      y += 40.0f;
      label("Send warships to bombard it: right click", panel.x + 14.0f, y, 12.0f, kMuted);
      y += 15.0f;
      label("the port with your naval force selected.", panel.x + 14.0f, y, 12.0f, kMuted);
      y += 15.0f;
    }
    y += 42.0f;
  } else {
    // Each upgrade costs twice the one before it, and raises the level that sets how many
    // module slots the port has, so the row reports both. The price comes from the game
    // state (base claim price doubled per level), not a fixed multiple of portCost.
    const int level = game_.portLevel(port.id);
    label("LEVEL " + std::to_string(level) + " OF " + std::to_string(MAX_PORT_LEVEL) + "  -  " +
              std::to_string(game_.portSlotCount(port.id)) + " MODULE SLOTS",
          panel.x + 14.0f, y, 13.0f, kGreen, FontWeight::Bold);
    y += 22.0f;

    const double upgradeCost = game_.portUpgradeCost(port.id);
    if (upgradeCost < 0.0) {
      button({panel.x + 14.0f, y, panel.width - 28.0f, 34.0f}, "Maximum level reached", false,
             true);
    } else if (button({panel.x + 14.0f, y, panel.width - 28.0f, 34.0f},
                      "Upgrade for " + moneyText(upgradeCost), game_.money() >= upgradeCost,
                      true)) {
      std::string error;
      if (game_.upgradePort(port.id, error)) {
        showToast("Upgraded " + port.name + " to level " +
                      std::to_string(game_.portLevel(port.id)),
                  kToastGood);
      } else {
        showToast(error, kToastAlarm);
      }
    }
    y += 42.0f;
  }
  y += 6.0f;

  const CountryTrade* trade = catalog_.tradeFor(port.country);
  // Anchor the module slots above the Close button, then let the trade lists take whatever
  // room is left. On a short window the lists shrink rather than running into the slots.
  const float closeY = panel.y + panel.height - 44.0f;
  const float boxSize = 56.0f;
  const float boxGap = 6.0f;
  // The fisher row takes the strip just above the action row, so the module slots anchor
  // above it instead of against the Close button.
  const float fisherRowY = closeY - 40.0f;
  const float modulesBoxY = fisherRowY - 8.0f - boxSize;
  const float modulesLabelY = modulesBoxY - 20.0f;

  if (trade != nullptr) {
    const int maxRows = std::max(0, static_cast<int>((modulesLabelY - y - 54.0f) / 18.0f));
    const int exports = std::min({static_cast<int>(trade->exports.size()), 5, maxRows});
    const int imports = std::max(
        0, std::min({static_cast<int>(trade->imports.size()), 5, maxRows - exports}));

    if (exports > 0) {
      sectionTitle("TOP EXPORTS", panel.x + 14.0f, y, panel.width - 28.0f);
      y += 22.0f;
      for (int index = 0; index < exports; ++index) {
        const TradeGood& good = trade->exports[static_cast<size_t>(index)];
        label(trimTo(good.description, 24), panel.x + 14.0f, y, 15.0f, kText);
        const std::string value = number(good.valueK) + "k";
        label(value, panel.x + panel.width - 14.0f - measureText(value, 15.0f).x, y, 15.0f,
              kMuted);
        y += 18.0f;
      }
      y += 8.0f;
    }
    if (imports > 0) {
      sectionTitle("TOP IMPORTS", panel.x + 14.0f, y, panel.width - 28.0f);
      y += 22.0f;
      for (int index = 0; index < imports; ++index) {
        const TradeGood& good = trade->imports[static_cast<size_t>(index)];
        label(trimTo(good.description, 24), panel.x + 14.0f, y, 15.0f, kText);
        const std::string value = number(good.valueK) + "k";
        label(value, panel.x + panel.width - 14.0f - measureText(value, 15.0f).x, y, 15.0f,
              kMuted);
        y += 18.0f;
      }
    }

    const int totalExportCount = static_cast<int>(trade->exports.size());
    const int totalImportCount = static_cast<int>(trade->imports.size());
    const int unlistedCount = (totalExportCount - exports) + (totalImportCount - imports);
    if (unlistedCount > 0 && y <= modulesLabelY - 14.0f) {
      label("+" + std::to_string(unlistedCount) + " more trade flows", panel.x + 14.0f, y, 12.0f, kMuted);
    }
  }

  // --- Module slots ----------------------------------------------------------
  // One box per slot the port's level grants: a fitted module fills its box (hover it for
  // the name and description), own ports leave the rest as clickable empty slots that open
  // the fit-a-module list.
  const std::vector<PortModules>& allModules = allPortModules();
  const bool owned = game_.portOwned(port.id);
  const std::vector<int>& fitted = game_.portModules(port.id);

  y = modulesLabelY;
  sectionTitle("MODULES  " + std::to_string(fitted.size()) + " / " +
                   std::to_string(game_.portSlotCount(port.id)),
               panel.x + 14.0f, y, panel.width * 0.5f);
  y += 22.0f;
  const PortModules* hoveredModule = nullptr;
  Rectangle hoveredBox{};

  for (int slot = 0; slot < game_.portSlotCount(port.id); ++slot) {
    const Rectangle box{panel.x + 14.0f + static_cast<float>(slot) * (boxSize + boxGap), y,
                        boxSize, boxSize};
    const bool hovered =
        modulePopupPortId_ == 0 && CheckCollisionPointRec(GetMousePosition(), box);

    if (slot < static_cast<int>(fitted.size())) {
      const PortModules* module = nullptr;
      for (const PortModules& candidate : allModules) {
        if (candidate.module_id == fitted[static_cast<size_t>(slot)]) {
          module = &candidate;
          break;
        }
      }

      raisedPanel(box);
      sunkenPanel({box.x + 8.0f, box.y + 8.0f, box.width - 16.0f, box.height - 16.0f});
      drawModuleGlyph(module != nullptr ? module->module_id : -1,
                      {box.x + box.width * 0.5f, box.y + box.height * 0.5f}, 25.0f,
                      hovered ? ui::pal::BrassHi : ui::pal::Text);

      if (hovered && module != nullptr) {
        hoveredModule = module;
        hoveredBox = box;
      }
    } else {
      sunkenPanel(box);
      drawModuleGlyph(-1, {box.x + box.width * 0.5f, box.y + box.height * 0.5f}, 25.0f,
                      owned && hovered ? ui::pal::BrassHi : ui::pal::TextDim);
      // An empty slot on your own harbour invites the pointer: its brass rim breathes so
      // the eye catches a live affordance rather than a hole.
      if (owned && hovered) {
        ui::outlineChamfered(box, 4.0f,
                             Fade(ui::pal::BrassHi, anim::breathe(nowMs_, 1400.0, 0.5f, 0.9f)));
      }
      if (hovered) {
        setTooltip(GetMousePosition(),
                   owned ? "Click to fit a new module into this harbour slot."
                         : "Capture this port to unlock module installation.",
                   "HARBOUR MODULE SLOT");
      }
      if (owned && hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        modulePopupPortId_ = port.id;
        modulePopupJustOpened_ = true;
        animRestart(kAnimModulePopup);
        clickConsumed_ = true;
      }
    }
  }

  // The bottom row holds the screens this port opens. Armament is only offered once the port
  // is yours, and every button gets an equal share of the row so none of them overlaps.
  const float actionGap = 8.0f;
  const bool hasShipyard = game_.portHasModule(port.id, 2);
  const int actionCount = owned ? (hasShipyard ? 3 : 2) : 1;
  const float actionWidth =
      (panel.width - 28.0f - actionGap * static_cast<float>(actionCount - 1)) /
      static_cast<float>(actionCount);
  float actionX = panel.x + 14.0f;

  // Fishermen: each crew posted to a port you own adds 50 to the passive income every
  // second, up to the port's capacity. Only the owner can hire, so a rival's harbour shows
  // just the count. The row gets its own strip above the action buttons so it never overlaps
  // Armement or Close.
  const float fisherButtonWidth = 132.0f;
  label("FISHERMEN  " + std::to_string(port.activeFisher) + " / " +
            std::to_string(port.maxFisher),
        panel.x + 14.0f, fisherRowY + 8.0f, 15.0f, kAccent, FontWeight::SemiBold);
  const double fisherCost = game_.fishermanHireCost(port.id);
  if (owned &&
      button({panel.x + panel.width - 14.0f - fisherButtonWidth, fisherRowY, fisherButtonWidth,
              30.0f},
             "Hire fisherman  " + moneyText(fisherCost),
             port.activeFisher < port.maxFisher && game_.money() >= fisherCost &&
                 game_.isTechAcquired("fishing"))) {
    std::string error;
    if (!game_.hireFisherman(port.id, error)) showToast(error, kToastAlarm);
  }

  if (owned) {
    if (button({actionX, closeY, actionWidth, 32.0f}, "Armament", true)) {
      armamentPortId_ = port.id;
      armamentJustOpened_ = true;
      animRestart(kAnimArmament);
      modulePopupPortId_ = 0;
      shipyardPortId_ = 0;
    }
    actionX += actionWidth + actionGap;
  }
  if (hasShipyard) {  // shipyard
    if (button({actionX, closeY, actionWidth, 32.0f}, "Shipyard", true)) {
      shipyardPortId_ = port.id;
      shipyardJustOpened_ = true;
      animRestart(kAnimShipyard);
      modulePopupPortId_ = 0;
      armamentPortId_ = 0;
      shipyardQuery_.clear();
      shipyardScroll_ = 0.0f;
    }
    actionX += actionWidth + actionGap;
  }

  if (button({actionX, closeY, actionWidth, 32.0f}, "Close", true)) {
    selectedPort_ = nullptr;
    modulePopupPortId_ = 0;
    armamentPortId_ = 0;
    shipyardPortId_ = 0;
  }

  // Hovering a fitted module: a tooltip with its name, function and cost.
  if (hoveredModule != nullptr) {
    const std::string detailText =
        hoveredModule->moduleDescription +
        "\nInstallation cost: " + moneyText(hoveredModule->moduleCost) +
        "  ·  [FITTED TO PORT]";
    setTooltip(GetMousePosition(), detailText, hoveredModule->moduleName, 280.0f);
  }

  // Left click outside the port panel closes it per user request
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (CheckCollisionPointRec(GetMousePosition(), panel)) {
      clickConsumed_ = true;
    } else if (!clickConsumed_ && GetMousePosition().y > kTopBar && GetMousePosition().y < height - kBottomBar &&
               modulePopupPortId_ == 0 && armamentPortId_ == 0 && shipyardPortId_ == 0) {
      selectedPort_ = nullptr;
    }
  }
}

// ---------------------------------------------------------------------------
// Port armament
// ---------------------------------------------------------------------------
// Opened from an owned port's Armement button. A port arms one gun mount per level; a mount
// takes any weapon whose research is unlocked, and every fitted mount adds its power to the
// port's attack rating. The list is modal so a click on a row never also reaches the map.
void App::drawArmementPopup() {
  if (armamentPortId_ == 0) return;
  mapInputAvailable_ = false;
  Port* port = catalog_.portByIdM(armamentPortId_);
  if (port == nullptr || !game_.portOwned(port->id)) {
    armamentPortId_ = 0;
    return;
  }

  const std::vector<Armament> available = portArmamentCatalog();

  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  // The level the player has bought decides how many mounts the port may arm, so an upgraded
  // harbour can fit a second weapon beside the machine gun it was founded with.
  const int mounts = portArmamentSlotCountForLevel(game_.portLevel(port->id));
  const int fitted = static_cast<int>(port->equippedArmement.size());

  const float panelWidth = 560.0f;
  const float rowHeight = 74.0f;
  const float panelHeight = 96.0f + rowHeight * static_cast<float>(available.size()) + 50.0f;
  // Same arrival grammar as the other mods: the modal settles down onto the desk.
  const float opened = anim::outCubic(animIn(kAnimArmament, 220.0));
  const Rectangle panel{width * 0.5f - panelWidth * 0.5f,
                        height * 0.5f - panelHeight * 0.5f - (1.0f - opened) * 12.0f,
                        panelWidth, panelHeight};

  const Color shade{ui::pal::ModalShade.r, ui::pal::ModalShade.g, ui::pal::ModalShade.b,
                    static_cast<unsigned char>(ui::pal::ModalShade.a * opened)};
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), shade);
  raisedPanel(panel);

  // The click that opened the screen is still "pressed" this frame, so swallow it rather than
  // letting the outside-panel test dismiss the screen on the very same click.
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (armamentJustOpened_) {
      armamentJustOpened_ = false;
    } else if (CheckCollisionPointRec(GetMousePosition(), panel)) {
      clickConsumed_ = true;
    } else {
      armamentPortId_ = 0;
      return;
    }
  }

  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f});
  label("ARMAMENT  -  " + trimTo(port->name, 24), panel.x + 22.0f, panel.y + 8.0f, 16.0f,
        kText, FontWeight::Bold);
  label(std::to_string(fitted) + " of " + std::to_string(mounts) + " mounts armed",
        panel.x + 14.0f, panel.y + 42.0f, 14.0f, fitted < mounts ? kMuted : kGold);
  label("PORT ATTACK  " + std::to_string(port->attack), panel.x + panel.width - 14.0f -
            measureText("PORT ATTACK  " + std::to_string(port->attack), 14.0f).x,
        panel.y + 42.0f, 14.0f, kRed);

  float y = panel.y + 82.0f;
  for (const Armament& weapon : available) {
    int count = 0;
    for (const Armament& armed : port->equippedArmement) {
      if (armed.id == weapon.id) ++count;
    }
    const int freeMounts = std::max(0, mounts - static_cast<int>(port->equippedArmement.size()));

    const Rectangle row{panel.x + 14.0f, y, panel.width - 28.0f, rowHeight - 8.0f};
    sunkenPanel(row);
    label(trimTo(weapon.name, 24) + (count > 0 ? "  x" + std::to_string(count) : ""),
          row.x + 10.0f, row.y + 6.0f, 16.0f, count > 0 ? kGreen : kText,
          FontWeight::SemiBold);
    label(weapon.type + "  -  " + weapon.getCategory(static_cast<int>(weapon.category)),
          row.x + 10.0f, row.y + 27.0f, 13.0f, kMuted);
    label("DMG " + std::to_string(static_cast<int>(weapon.damage)) + "   POW " +
              std::to_string(static_cast<int>(weapon.power)) + "   MAG " +
              std::to_string(static_cast<int>(weapon.ammo)) + "   RELOAD " +
              std::to_string(static_cast<int>(weapon.reload_time)) + "s",
          row.x + 10.0f, row.y + 45.0f, 13.0f, kMuted);

    const Rectangle action{row.x + row.width - 146.0f, row.y + 7.0f, 136.0f,
                           row.height - 14.0f};
    if (!game_.isTechAcquired(weapon.name)) {
      button(action, "Unlock it in research", false, true);
    } else if (freeMounts == 0) {
      button(action, "No free mount", false, true);
    } else if (button(action, "Fit", true, true)) {
      port->equippedArmement.push_back(weapon);
      port->attack += static_cast<int>(weapon.power + 0.5f);
      showToast(weapon.name + " fitted at " + port->name, kToastGood);
    }
    y += rowHeight;
  }

  if (button({panel.x + panel.width - 120.0f, panel.y + panel.height - 40.0f, 104.0f, 30.0f},
             "Close", true)) {
    armamentPortId_ = 0;
  }
}

void App::drawModulePopup() {
  if (modulePopupPortId_ == 0) return;
  mapInputAvailable_ = false;
  const Port* port = catalog_.portById(modulePopupPortId_);
  if (port == nullptr || !game_.portOwned(port->id)) {
    modulePopupPortId_ = 0;
    return;
  }

  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const std::vector<PortModules>& modules = allPortModules();

  const std::vector<int>& fitted = game_.portModules(port->id);
  const int slots = game_.portSlotCount(port->id);
  const int freeSlots = std::max(0, slots - static_cast<int>(fitted.size()));

  const float panelWidth = 520.0f;
  const float rowHeight = 58.0f;
  const float panelHeight = 66.0f + rowHeight * static_cast<float>(modules.size()) + 46.0f;
  // The modal plate arrives with a slight overshoot, so the pause is felt as a instrument
  // being brought over the desk.
  const float opened = anim::outBack(animIn(kAnimModulePopup, 200.0), 0.6f);
  const Rectangle panel{width * 0.5f - panelWidth * 0.5f,
                        height * 0.5f - panelHeight * 0.5f - (1.0f - opened) * 12.0f, panelWidth,
                        panelHeight};

  const Color shade{ui::pal::ModalShade.r, ui::pal::ModalShade.g, ui::pal::ModalShade.b,
                    static_cast<unsigned char>(ui::pal::ModalShade.a * std::min(1.0f, opened + 0.2f))};
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), shade);
  raisedPanel(panel);

  // The list is modal: a click inside it belongs to the list, a click outside dismisses it,
  // so one click never both closes the list and picks a port on the map behind it.
  // The click that opened the list is still "pressed" this frame, so swallow it rather
  // than letting the outside-panel test below dismiss the list on the very same click.
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (modulePopupJustOpened_) {
      modulePopupJustOpened_ = false;
    } else if (CheckCollisionPointRec(GetMousePosition(), panel)) {
      clickConsumed_ = true;
    } else {
      modulePopupPortId_ = 0;
    }
  }

  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f});
  label("FIT A MODULE  -  " + trimTo(port->name, 24), panel.x + 22.0f, panel.y + 8.0f, 16.0f,
        kText, FontWeight::Bold);
  label(std::to_string(freeSlots) + " of " + std::to_string(slots) + " slots free",
        panel.x + 14.0f, panel.y + 40.0f, 14.0f, freeSlots > 0 ? kMuted : kGold);

  float y = panel.y + 62.0f;
  std::unordered_map<std::string, std::string> u = {{"Stream Jammer", "jammer"},
  {"Control Tower","control_tower"}};
  for (const PortModules& module : modules){
    if (u[module.moduleName].empty() || game_.isTechAcquired(u[module.moduleName])){


    // game_.technologies_->
    const bool already = game_.portHasModule(port->id, module.module_id);
    const bool canEquip = freeSlots > 0 && !already && game_.money() >= module.moduleCost;

    const Rectangle row{panel.x + 14.0f, y, panel.width - 28.0f, rowHeight - 8.0f};
    sunkenPanel(row);
    label(trimTo(module.moduleName, 26), row.x + 10.0f, row.y + 5.0f, 16.0f,
          already ? kGreen : kText, FontWeight::SemiBold);
    label(trimTo(module.moduleDescription, 44), row.x + 10.0f, row.y + 25.0f, 13.0f, kMuted);

    const Rectangle action{row.x + row.width - 146.0f, row.y + 7.0f, 136.0f, row.height - 14.0f};
    if (already) {
      button(action, "Fitted", false, true);
    } else if (button(action, "Equip  " + moneyText(module.moduleCost), canEquip, true)) {
      std::string error;
      if (game_.installPortModule(port->id, module.module_id, module.moduleCost, error)) {
        showToast(module.moduleName + " fitted at " + port->name, kToastGood);
        modulePopupPortId_ = 0;
      } else {
        showToast(error, kToastAlarm);
      }
    }
  }else{
    const Rectangle row{panel.x + 14.0f, y, panel.width - 28.0f, rowHeight - 8.0f};
    const Rectangle action{row.x + row.width - 146.0f, row.y + 7.0f, 136.0f, row.height - 14.0f};
    sunkenPanel(row);
    label(trimTo(module.moduleName, 26), row.x + 10.0f, row.y + 5.0f, 16.0f, kText, FontWeight::SemiBold);
    label(trimTo(module.moduleDescription, 44), row.x + 10.0f, row.y + 25.0f, 13.0f, kMuted);
    button(action, "Unlock it in research", false, false);
  }
    y += rowHeight;
  }

  if (button({panel.x + panel.width - 120.0f, panel.y + panel.height - 40.0f, 104.0f, 30.0f},
             "Close", true)) {
    modulePopupPortId_ = 0;
  }
}

// ---------------------------------------------------------------------------
// Shipyard
// ---------------------------------------------------------------------------
// Opened from an owned port's Shipyard button. It is the build screen for that port: a
// searchable list of naval classes on the left (ships and submarines) and a detail card on
// the right with a reserved slot for the rotating 3D model. Classes of the port's own nation
// are highlighted as the advantage: they are the ones this yard lays down without surcharge.
void App::drawShipyardPanel() {
  if (shipyardPortId_ == 0) return;
  mapInputAvailable_ = false;
  const Port* port = catalog_.portById(shipyardPortId_);
  // The screen only makes sense while the port is still yours and still has the shipyard.
  if (port == nullptr || !game_.portOwned(port->id) || !game_.portHasModule(port->id, 2)) {
    shipyardPortId_ = 0;
    return;
  }

  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const float panelWidth = std::min(940.0f, width - 80.0f);
  const float panelHeight = std::min(620.0f, height - kTopBar - kBottomBar - 32.0f);
  // The yard opens with a quick settle from above: heavy furniture arriving over the map.
  const float opened = anim::outCubic(animIn(kAnimShipyard, 240.0));
  const Rectangle panel{width * 0.5f - panelWidth * 0.5f,
                        kTopBar + (height - kTopBar - kBottomBar) * 0.5f - panelHeight * 0.5f -
                            (1.0f - opened) * 16.0f,
                        panelWidth, panelHeight};

  const Color shade{ui::pal::ModalShade.r, ui::pal::ModalShade.g, ui::pal::ModalShade.b,
                    static_cast<unsigned char>(ui::pal::ModalShade.a * opened)};
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), shade);
  raisedPanel(panel);
  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f});
  label("SHIPYARD  -  " + trimTo(port->name, 24), panel.x + 22.0f, panel.y + 8.0f, 16.0f, kText,
        FontWeight::Bold);

  // The list is modal: the click that opened it belongs to the port panel button, so swallow
  // that frame rather than letting the outside-panel test dismiss the screen on the same
  // click. Any later click outside dismisses it.
  if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
    if (shipyardJustOpened_) {
      shipyardJustOpened_ = false;
    } else if (CheckCollisionPointRec(GetMousePosition(), panel)) {
      clickConsumed_ = true;
    } else {
      shipyardPortId_ = 0;
      return;
    }
  }

  const std::string homeNation = catalog_.countryNameFor(port->country);

  // --- Filter the naval catalog ----------------------------------------------
  const std::vector<NavalVessel>& all = catalog_.navalVessels();
  std::vector<const NavalVessel*> shown;
  shown.reserve(all.size());
  int sameNation = 0;
  for (const NavalVessel& vessel : all) {
    if (navalFromNation(vessel, port->country, homeNation)) ++sameNation;

    if (!match(shipyardQuery_, {vessel.shipName, vessel.type, vessel.origin,
                                vessel.manufacturer, vessel.navies}) ) {
      continue;
    }
    //check that this type of boat is unlocked
    if(vessel.type == "Unmanned vessel" || vessel.type == "Patrol vessel"){
      shown.push_back(&vessel);
    }else if(vessel.type == "Corvette" && game_.isTechAcquired("corvette")){
      shown.push_back(&vessel);
    }else if(vessel.type == "Frigate" && game_.isTechAcquired("frigate")){
      shown.push_back(&vessel);
    }else if(vessel.type == "Submarine" && game_.isTechAcquired("submarine")){
      shown.push_back(&vessel);
    }else if(vessel.type == "Destroyer" && game_.isTechAcquired("destroyer")){
      shown.push_back(&vessel);
    }else if(vessel.type == "Cruiser" && game_.isTechAcquired("cruiser")){
      shown.push_back(&vessel);
    }
  }

  const float contentBottom = panel.y + panel.height - 46.0f;
  const float leftWidth = (panel.width - 48.0f) * 0.52f;
  const float rightX = panel.x + 16.0f + leftWidth + 16.0f;
  const float rightWidth = panel.x + panel.width - 16.0f - rightX;

  // --- Left: search and the class list ---------------------------------------
  textField(20, {panel.x + 16.0f, panel.y + 40.0f, leftWidth, 30.0f}, shipyardQuery_,
            "Search ships and submarines...");

  // The yard's own order. Hulls are compared on one figure at a time, and the nation sort puts
  // the classes this harbour lays down without surcharge at the top of the list.
  const char* const kSortLabels[5] = {"POWER", "ATTACK", "DEFENSE", "HEALTH", "NATION"};
  const Rectangle sortBar{panel.x + 16.0f, panel.y + 76.0f, leftWidth, 26.0f};
  const int picked = segmented(sortBar, kSortLabels, 5, shipyardSort_, kSaltShipyardSort);
  if (picked >= 0 && picked != shipyardSort_) {
    shipyardSort_ = picked;
    shipyardScroll_ = 0.0f;
  }
  std::stable_sort(shown.begin(), shown.end(),
                   [&](const NavalVessel* a, const NavalVessel* b) {
                     switch (shipyardSort_) {
                       case 1:
                         return a->totalDamage() > b->totalDamage();
                       case 2:
                         return a->defense > b->defense;
                       case 3:
                         return a->health > b->health;
                       case 4: {
                         const bool homeA = navalFromNation(*a, port->country, homeNation);
                         const bool homeB = navalFromNation(*b, port->country, homeNation);
                         if (homeA != homeB) return homeA;
                         return a->totalPower() > b->totalPower();
                       }
                       default:
                         return a->totalPower() > b->totalPower();
                     }
                   });

  label(std::to_string(shown.size()) + " classes  |  " + std::to_string(sameNation) +
            " from " + (homeNation.empty() ? port->country : homeNation),
        panel.x + 16.0f, panel.y + 108.0f, 13.0f, kMuted, FontWeight::SemiBold);

  const Rectangle list{panel.x + 16.0f, panel.y + 126.0f, leftWidth,
                       contentBottom - (panel.y + 126.0f)};
  sunkenPanel(list);
  const float itemHeight = 54.0f;
  const float total = static_cast<float>(shown.size()) * itemHeight;
  if (CheckCollisionPointRec(GetMousePosition(), list)) {
    shipyardScroll_ -= GetMouseWheelMove() * 60.0f;
    shipyardScroll_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), shipyardScroll_));
  }

  const Vector2 mouse = GetMousePosition();
  const bool overList = CheckCollisionPointRec(mouse, list);
  const NavalVessel* hovered = nullptr;

  BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                   static_cast<int>(list.height));
  for (size_t index = 0; index < shown.size(); ++index) {
    const float rowY = list.y + static_cast<float>(index) * itemHeight - shipyardScroll_;
    if (rowY > list.y + list.height || rowY + itemHeight < list.y) continue;

    const NavalVessel& vessel = *shown[index];
    const bool fromHome = navalFromNation(vessel, port->country, homeNation);
    const Rectangle row{list.x, rowY, list.width, itemHeight - 4.0f};
    const bool rowHovered = overList && CheckCollisionPointRec(mouse, row);
    const bool rowSelected = shipyardSelectedId_ == vessel.id;

    ui::fillChamfered(row, 3.0f,
                      rowSelected ? Fade(ui::pal::Brass, 0.55f)
                                  : (rowHovered ? ui::pal::PlateHi : ui::pal::Well));
    if (fromHome || rowSelected) {
      ui::outlineChamfered(row, 3.0f, rowSelected ? kAccent : Fade(kGreen, 0.7f));
    }

    // The ensign is a fixed-size lead-in, centred on the row's own height so it can never
    // ride up into the class name; the price sits on the right, where the eye looks last.
    const Texture2D* flag = flagForOrigin(vessel.origin);
    if (flag != nullptr) {
      drawFlag(*flag, {row.x + 8.0f, row.y + (row.height - 17.0f) * 0.5f, 28.0f, 17.0f});
    }
    const float textX = row.x + (flag != nullptr ? 52.0f : 10.0f);

    const double cost = navalUnitCost(vessel, fromHome);
    const bool affordable = game_.money() + 1e-9 >= cost;
    label(trimTo(vessel.shipName, 24), textX, row.y + 3.0f, 17.0f,
          fromHome ? kGreen : kText, FontWeight::SemiBold);
    const std::string meta =
        (vessel.type.empty() ? "Unknown class" : vessel.type) + "  |  " +
        (vessel.origin.empty() ? "unknown origin" : vessel.origin);
    label(trimTo(meta, 30), textX, row.y + 28.0f, 14.0f, kMuted);

    // A class the treasury cannot pay for still prices up, and says what is missing clearly
    const std::string price = moneyText(cost);
    label(price, row.x + row.width - 8.0f - measureText(price, 15.0f, FontWeight::Bold).x,
          row.y + 4.0f, 15.0f, affordable ? kGold : kRed, FontWeight::Bold);
    if (!affordable) {
      const std::string shortfall = "NEED " + moneyText(cost - game_.money());
      label(shortfall,
            row.x + row.width - 8.0f - measureText(shortfall, 12.0f, FontWeight::Bold).x,
            row.y + 26.0f, 12.0f, kRed, FontWeight::Bold);
    } else if (fromHome) {
      const std::string badge = "HOME YARD (NO TARIFF)";
      label(badge, row.x + row.width - 8.0f - measureText(badge, 12.0f, FontWeight::Bold).x,
            row.y + 26.0f, 12.0f, kGreen, FontWeight::Bold);
    }

    if (rowHovered) {
      hovered = &vessel;
      // A click selects the class; money is only spent by the Build button in the detail
      // pane. Hover stays a preview, so the list can be browsed without laying a hull down.
      if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        shipyardSelectedId_ = vessel.id;
        clickConsumed_ = true;
      }
    }
  }
  EndScissorMode();
  if (shown.empty()) {
    label("No class matches that search.", list.x + 10.0f, list.y + 10.0f, 14.0f, kMuted);
  }

  // --- Right: detail card for the hovered class ------------------------------
  const Rectangle detail{rightX, panel.y + 40.0f, rightWidth, contentBottom - (panel.y + 40.0f)};
  sunkenPanel(detail);

  // The 3D well: the hovered class's hull, baked from its model, turning slowly in place.
  const float previewHeight = std::max(112.0f, std::min(200.0f, detail.height * 0.46f));
  const Rectangle preview{detail.x + 10.0f, detail.y + 10.0f, detail.width - 20.0f, previewHeight};
  sunkenPanel(preview);

  // Hover previews; the last clicked class stays pinned once the cursor leaves the list, so
  // the price and Build button do not vanish just as the player reaches for them.
  const NavalVessel* detailVessel = hovered;
  if (detailVessel == nullptr && shipyardSelectedId_ != 0) {
    detailVessel = catalog_.navalVesselById(shipyardSelectedId_);
  }
  const std::string previewBadge =
      detailVessel != nullptr && !detailVessel->type.empty() ? detailVessel->type : "HULL PREVIEW";
  label(trimTo(previewBadge, 22), preview.x + 8.0f, preview.y + 5.0f, 12.0f,
        detailVessel != nullptr ? kAccent : kMuted, FontWeight::Bold);
  if (detailVessel == nullptr) {
    labelCentered("rotating hull model",
                  {preview.x, preview.y + preview.height * 0.5f - 8.0f, preview.width, 18.0f},
                  13.0f, kMuted);
    labelCentered("Select a class to inspect it.",
                  {detail.x, preview.y + preview.height, detail.width,
                   detail.y + detail.height - preview.y - preview.height},
                  15.0f, kMuted);
    return;
  }

  const NavalModelKind previewKind = navalModelKindFor(*detailVessel);
  if (naval_.ready(previewKind)) {
    // The hull is centred in the whole well; the class badge is a corner overlay, not a band
    // that shortens the frame and pushes the model down out of the middle.
    const Rectangle hullWell{preview.x + 6.0f, preview.y + 6.0f, preview.width - 12.0f,
                             preview.height - 12.0f};
    naval_.drawPreview(previewKind, hullWell, std::fmod(nowMs_ * 0.045, 360.0));
  } else {
    labelCentered("Loading...",
                  {preview.x, preview.y + preview.height * 0.5f - 8.0f, preview.width, 18.0f},
                  13.0f, kMuted);
  }

  const NavalVessel& vessel = *detailVessel;
  const bool fromHome = navalFromNation(vessel, port->country, homeNation);
  float y = preview.y + preview.height + 10.0f;
  // The ensign gets its own box at the top right and the class name is measured against the
  // room left of it, so a long name can never run under the flag.
  const Texture2D* flag = flagForOrigin(vessel.origin);
  const float flagBoxWidth = flag != nullptr ? 46.0f * kUiIconScale + 12.0f : 0.0f;
  if (flag != nullptr) {
    drawFlag(*flag, {detail.x + detail.width - 12.0f - 46.0f, y, 46.0f, 20.0f});
  }
  std::string shownName = vessel.shipName;
  const float nameRoom = detail.width - 24.0f - flagBoxWidth;
  while (!shownName.empty() && measureText(shownName, 18.0f, FontWeight::Bold).x > nameRoom) {
    shownName.pop_back();
  }
  if (shownName.size() < vessel.shipName.size()) shownName += "...";
  label(shownName, detail.x + 12.0f, y + 4.0f, 18.0f, kAccent, FontWeight::Bold);
  y += 30.0f;
  if (fromHome) {
    // if nation choosed == vessel origin + same as port bonus 7% else bonus of 5%
    int bonus = 1.05f;
    if (game_.playerCountryName() == vessel.origin){
      bonus = 1.07f;
    }
    const Rectangle bonusRec{detail.x + 12.0f, y, detail.width - 24.0f, 18.0f};
    label("NATION BONUS  -  built at " + trimTo(port->name, 16), bonusRec.x, bonusRec.y, 12.0f,
          kGreen, FontWeight::SemiBold);
    if (CheckCollisionPointRec(GetMousePosition(), bonusRec)) {
      setTooltip(GetMousePosition(), "Ships from this nation are built here without an import surcharge.", "NATION BONUS");
    }
    y += 18.0f;
  }

  // The spec sheet runs in two columns, so the vertical room is kept for the combat readouts
  // rather than spent on one key/value pair per line.
  const float columnStep = detail.width * 0.5f;
  auto spec = [&](float x, const std::string& key, const std::string& value) {
    label(key, x, y, 14.0f, kMuted, FontWeight::SemiBold);
    label(trimTo(value.empty() ? "-" : value, 18), x + 90.0f, y, 14.0f, kText, FontWeight::Bold);
  };
  spec(detail.x + 12.0f, "Type", vessel.type);
  spec(detail.x + 12.0f + columnStep, "Origin", vessel.origin);
  y += 18.0f;
  spec(detail.x + 12.0f, "Builder", vessel.manufacturer);
  spec(detail.x + 12.0f + columnStep, "Commissioned", vessel.commissioned);
  y += 18.0f;
  spec(detail.x + 12.0f, "Displacement", vessel.displacement);
  spec(detail.x + 12.0f + columnStep, "Max speed", vessel.maxSpeed);
  y += 18.0f;
  spec(detail.x + 12.0f, "Build cost", moneyText(navalUnitCost(vessel, fromHome)));
  y += 28.0f;

  // --- Combat stats ----------------------------------------------------------
  // Four colour-coded cards, the same language the port panel uses, so a class's strength
  // reads at a glance instead of as a column of loose numbers.
  struct StatCard {
    const char* caption;
    float value;
    float ceiling;  // the figure the gauge is scaled against, so the bar means something
    Color color;
  };
  const StatCard stats[4] = {
      {"HEALTH", vessel.health, 5000.0f, kGreen},
      {"DEFENSE", vessel.defense, 100.0f, kBlue},
      {"POWER", vessel.totalPower(), 1500.0f, kGold},
      {"ATTACK", vessel.totalDamage(), 2000.0f, kRed},
  };
  const float statGap = 6.0f;
  const float statWidth = (detail.width - 24.0f - statGap * 3.0f) / 4.0f;
  const float statHeight = 48.0f;
  for (int i = 0; i < 4; ++i) {
    const Rectangle card{detail.x + 12.0f + static_cast<float>(i) * (statWidth + statGap), y,
                         statWidth, statHeight};
    drawStatGauge(card, stats[i].caption, number(stats[i].value),
                  stats[i].value / std::max(1.0f, stats[i].ceiling), stats[i].color);
  }
  y += statHeight + 10.0f;

  // --- Armament --------------------------------------------------------------
  // One compact row per weapon: a category colour chip, the name, then its damage and power.
  // The list is capped to the room left above the operator/summary footer and any overflow is
  // summarised, so a heavily armed class never pushes the rest of the card off the plate.
  const int weaponCount = static_cast<int>(vessel.armament.size());
  label("ARMAMENT  " + std::to_string(weaponCount), detail.x + 12.0f, y, 13.0f, kAccent,
        FontWeight::Bold);
  y += 18.0f;

  // Leave room for the pinned Build bar at the foot of the card.
  const float footerTop = detail.y + detail.height - 132.0f;
  const int rowsFit = std::max(1, static_cast<int>((footerTop - y) / 18.0f));
  int rowsShown = std::min(weaponCount, rowsFit);
  if (weaponCount > rowsShown && rowsShown > 0) --rowsShown;  // free a row for the overflow note

  if (weaponCount == 0) {
    label("No armament recorded", detail.x + 12.0f, y, 12.0f, kMuted);
    y += 18.0f;
  }
  for (int i = 0; i < rowsShown; ++i) {
    const Armament& weapon = vessel.armament[static_cast<size_t>(i)];
    Color category = kMuted;
    if (weapon.category == FireCategory::light) category = kGreen;
    else if (weapon.category == FireCategory::medium) category = kGold;
    else if (weapon.category == FireCategory::heavy) category = kRed;

    const Rectangle row{detail.x + 12.0f, y - 2.0f, detail.width - 24.0f, 17.0f};
    sunkenPanel(row);
    DrawRectangle(static_cast<int>(row.x + 1.0f), static_cast<int>(row.y + 1.0f), 3,
                  static_cast<int>(row.height - 2.0f), category);
    label(trimTo(weapon.name.empty() ? weapon.type : weapon.name, 19), row.x + 9.0f,
          row.y + 2.0f, 12.0f, kText);
    // The rate is the mount's own cadence, not the type's flat estimate, so two classes that
    // both list a "gun" can be told apart on the card: a 30 mm mount and a 5-inch turret do not
    // shoot at the same speed.
    const std::string stat = "D" + number(weapon.damage) + "  P" + number(weapon.power) + "  " +
                             std::to_string(static_cast<int>(std::lround(
                                 fireRateRoundsPerMinute(weapon)))) +
                             "/m";
    label(stat, row.x + row.width - 8.0f - measureText(stat, 12.0f).x, row.y + 2.0f, 12.0f,
          category, FontWeight::SemiBold);
    y += 18.0f;
  }
  if (weaponCount > rowsShown) {
    label("+" + std::to_string(weaponCount - rowsShown) + " more weapons", detail.x + 12.0f, y,
          12.0f, kMuted);
    y += 18.0f;
  }

  y += 4.0f;
  label("OPERATORS", detail.x + 12.0f, y, 13.0f, kAccent, FontWeight::Bold);
  y += 18.0f;
  for (const std::string& line : wrapText(
           vessel.navies.empty() ? "No recorded operator" : vessel.navies, 13.0f,
           detail.width - 24.0f)) {
    if (y > footerTop - 14.0f) break;
    label(line, detail.x + 12.0f, y, 13.0f, kMuted);
    y += 16.0f;
  }

  y += 6.0f;
  if (y < footerTop - 20.0f) {
    label("SUMMARY", detail.x + 12.0f, y, 13.0f, kAccent, FontWeight::Bold);
    y += 18.0f;
    for (const std::string& line : wrapText(vessel.summary, 12.0f, detail.width - 24.0f)) {
      if (y > footerTop - 14.0f) break;
      label(line, detail.x + 12.0f, y, 12.0f, kText);
      y += 15.0f;
    }
  }

  // --- Build bar -------------------------------------------------------------
  // One deliberate action: clicking it again lays down the class that is currently pinned.
  // Shift buys a flotilla of five at once.
  const bool shift = IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT);
  const int batch = shift ? 5 : 1;
  const double unitCost = navalUnitCost(vessel, fromHome);
  const double totalCost = unitCost * static_cast<double>(batch);
  const bool affordable = game_.money() + 1e-9 >= totalCost;
  const Rectangle buildBar{detail.x + 12.0f, detail.y + detail.height - 46.0f,
                           detail.width - 24.0f, 34.0f};
  if (CheckCollisionPointRec(GetMousePosition(), buildBar)) {
    setTooltip(GetMousePosition(), "Hold SHIFT to order a flotilla of five hulls at once.",
               "SHIPYARD ORDER");
  }

  // Shift modifier hint badge
  const Rectangle shiftBadge{buildBar.x + buildBar.width - 66.0f, buildBar.y - 17.0f, 66.0f, 14.0f};
  ui::fillChamfered(shiftBadge, 2.0f, shift ? ui::pal::Brass : ui::pal::Well);
  labelCentered(shift ? "[SHIFT] x5" : "SHIFT x5", shiftBadge, 10.0f,
                shift ? ui::pal::Hull : kMuted, FontWeight::Bold);

  // The affordable order breathes so it reads as live action; the shortfall dresses the same
  // bar in alarm red, so the reason it is dark is always stated rather than guessed.
  if (affordable) {
    ui::outlineChamfered({buildBar.x - 3.0f, buildBar.y - 3.0f, buildBar.width + 6.0f,
                          buildBar.height + 6.0f}, 7.0f,
                         Fade(ui::pal::BrassHi, anim::breathe(nowMs_, 1600.0, 0.22f, 0.55f)));
  } else {
    // The shortfall is stated on the bar itself; the red hairline says why it is dark.
    ui::outlineChamfered(buildBar, 4.0f, Fade(ui::pal::Alarm, 0.55f));
  }

  const std::string buildText =
      affordable ? "Build" + std::string(batch > 1 ? " x5" : "") + "  -  " + moneyText(totalCost)
                 : "Short " + moneyText(totalCost - game_.money());
  if (button(buildBar, buildText, affordable, true)) {
    int built = 0;
    std::string lastError;
    for (int i = 0; i < batch; ++i) {
      if (!game_.buildNavalUnit(vessel.id, port->id, unitCost, lastError)) break;
      ++built;
    }
    if (built > 0) {
      showToast(trimTo(vessel.shipName, 24) +
                    (built > 1 ? " x" + std::to_string(built) : "") + " laid down at " +
                    trimTo(port->name, 16) + "  -  " + moneyText(unitCost * built),
                kToastGood);
    } else {
      showToast(lastError, kToastAlarm);
    }
  }
}

void App::drawVoyagePanel() {
  const std::vector<ActiveVoyage>& voyages = game_.voyages();
  if (voyages.empty()) return;

  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Rectangle panel{14.0f, height - kBottomBar - (34.0f + 60.0f * voyages.size()), 430.0f,
                        24.0f + 60.0f * voyages.size()};
  raisedPanel(panel);
  const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 22.0f};
  headerStrip(header);
  label(voyages.size() == 1 ? "VOYAGE IN PROGRESS"
                            : std::to_string(voyages.size()) + " VOYAGES IN PROGRESS",
        header.x + 22.0f, header.y + 4.0f, 13.0f, kText, FontWeight::Bold);

  float y = panel.y + 34.0f;
  for (const ActiveVoyage& voyage : voyages) {
    const Port* from = catalog_.portById(voyage.fromPortId);
    const Port* to = catalog_.portById(voyage.toPortId);
    const Vessel* vessel = catalog_.vesselById(voyage.vesselId);

    label((from ? from->name : "?") + " -> " + (to ? to->name : "?"), panel.x + 12.0f, y, 16.0f,
          kText);
    label((vessel ? vessel->companyName : "vessel") + " - " + trimTo(voyage.cargo.description, 22),
          panel.x + 12.0f, y + 18.0f, 14.0f, kMuted);
    // The crossing's own gauge: the dotted track fills left to right, and the caption keeps
    // the numbers the player asked for (percent and kilometres still to run).
    ui::segBar({panel.x + 12.0f, y + 52.0f, panel.width - 118.0f, 4.0f},
               static_cast<float>(voyage.progress / 100.0), ui::pal::Reach, 22);
    label(std::to_string(static_cast<int>(voyage.progress)) + "%  -  " +
              number(voyage.distanceKm * (1.0 - voyage.progress / 100.0)) + " km to run",
          panel.x + 12.0f, y + 34.0f, 14.0f, kGold);

    if (button({panel.x + panel.width - 100.0f, y + 12.0f, 86.0f, 28.0f}, "Cancel", true)) {
      game_.cancelVoyage(voyage.id);
      showToast("Voyage recalled to port.", kToastWarn);
    }
    y += 60.0f;
  }
}

// ---------------------------------------------------------------------------
// Naval units
// ---------------------------------------------------------------------------
// The map is a real-time layer: built ships are steered with the mouse. Left click selects a
// unit (shift adds, a drag sweeps a box), right click sends the selection to that point, and
// this panel is where the standing and, later, combat orders live.

namespace {

/// One line of the action panel's armament summary: every mount of a kind pooled, with what is
/// left in the magazines and whether the battery can actually shoot right now.
struct ArmamentSummary {
  Delivery delivery = Delivery::Gun;
  const char* icon = nullptr;
  int count = 0;
  float ammo = 0.0f;
  float rpm = 0.0f;  // rounds a minute the whole group can put out, mounts added up
  int reloading = 0;
  int empty = 0;
  int unaffordable = 0;
};

/// The icon in data/icon that stands for a mount. The artwork is per weapon family; a mount
/// whose name is a Harpoon flies the Harpoon, every other missile the generic anti-ship round.
const char* weaponIconPath(const Armament& weapon) {
  switch (deliveryFor(weapon)) {
    case Delivery::Torpedo:
      return "icon/anti_submarine.png";
    case Delivery::Rocket:
      return "icon/rocket.png";
    case Delivery::Missile:
      return lower(weapon.name).find("harpoon") != std::string::npos ? "icon/harpoon.png"
                                                                   : "icon/anti_ship_missile.png";
    case Delivery::MachineGun:
    case Delivery::Gun:
      return "icon/machine_gun.png";
  }
  return "icon/machine_gun.png";
}

/// Groups a hull's mounts by the kind of weapon they are, so four twin turrets read as one
/// line ("x4 Gun") instead of four. Ammo, readiness and rate of fire are pooled the same way:
/// the row is reloading if any of its mounts still is, dry only when a magazine is empty and
/// its reload has already finished, and its rate is what the whole group throws in a minute.
std::vector<ArmamentSummary> summariseArmament(const NavalUnit& unit, const NavalVessel& klass,
                                               double money) {
  std::vector<ArmamentSummary> rows;
  for (size_t i = 0; i < klass.armament.size() && i < unit.mounts.size(); ++i) {
    const Armament& weapon = klass.armament[i];
    const MountState& mount = unit.mounts[i];
    const Delivery delivery = deliveryFor(weapon);

    ArmamentSummary* row = nullptr;
    for (ArmamentSummary& candidate : rows) {
      if (candidate.delivery == delivery) {
        row = &candidate;
        break;
      }
    }
    if (row == nullptr) {
      rows.push_back(ArmamentSummary{});
      row = &rows.back();
      row->delivery = delivery;
      row->icon = weaponIconPath(weapon);
    }

    row->count += 1;
    row->ammo += mount.ammo;
    row->rpm += fireRateRoundsPerMinute(weapon);
    // An empty magazine is normally a mount that is changing it, not a dry one: the game
    // refills the mount when its reload ends. Only a mount with no magazine at all counts as
    // empty here, so a reloading row still reads as armed rather than as out of ammunition.
    if (mount.ammo <= 0.0f) {
      if (mount.reload <= 0.0f) row->empty += 1;
    } else if (!roundsAffordable(weapon, money)) {
      row->unaffordable += 1;
    }
    if (mount.reload > 0.0f) row->reloading += 1;
  }
  return rows;
}

/// Two weapon kinds per row, and never more than three rows, so the action panel cannot grow
/// past the space the map can spare.
int armamentRows(int groups) {
  return std::max(1, std::min(3, (groups + 1) / 2));
}

}  // namespace

Rectangle App::navalPanelBounds() const {
  const float height = static_cast<float>(GetScreenHeight());
  const float voyages = static_cast<float>(game_.voyages().size());
  const float voyageH = voyages == 0.0f ? 0.0f : (34.0f + 60.0f * voyages + 8.0f);

  // The panel grows by one row of armament chips per pair of weapon kinds on the lead hull,
  // so a gunboat does not reserve the height of a battleship's battery.
  int groups = 0;
  const NavalUnit* lead =
      selectedNaval_.empty() ? nullptr : game_.navalUnitById(selectedNaval_.front());
  if (lead != nullptr) {
    const NavalVessel* klass = catalog_.navalVesselById(lead->classId);
    if (klass != nullptr) {
      groups = static_cast<int>(summariseArmament(*lead, *klass, game_.money()).size());
    }
  }

  const float panelHeight = 330.0f + 52.0f * static_cast<float>(armamentRows(groups));
  return Rectangle{14.0f, height - kBottomBar - voyageH - panelHeight - 8.0f, 436.0f,
                   panelHeight};
}

int App::navalUnitAtScreen(Vector2 screen, float radius) const {
  int best = 0;
  float bestDistance = radius;
  for (const NavalUnit& unit : game_.navalUnits()) {
    if (unit.sunk()) continue;
    const Vector2 position = map_.project(unit.position);
    const float distance = std::hypot(position.x - screen.x, position.y - screen.y);
    if (distance < bestDistance) {
      bestDistance = distance;
      best = unit.id;
    }
  }
  return best;
}

int App::botBoatAtScreen(Vector2 screen, float radius) const {
  int best = 0;
  float bestDistance = radius;
  for (const BotBoat& boat : game_.botBoats()) {
    if (boat.sunk()) continue;
    const Vector2 position = map_.project(boat.position);
    const float distance = std::hypot(position.x - screen.x, position.y - screen.y);
    if (distance < bestDistance) {
      bestDistance = distance;
      best = boat.id;
    }
  }
  return best;
}

bool App::navalSelected(int unitId) const {
  return std::find(selectedNaval_.begin(), selectedNaval_.end(), unitId) != selectedNaval_.end();
}

void App::selectNavalUnit(int unitId) {
  selectedNaval_.clear();
  selectedNaval_.push_back(unitId);
  // Clicking any ship of a fleet selects the fleet. That is the Stellaris rule: the admiral
  // commands a formation, not a single hull, so orders and the action panel follow the whole
  // squadron as one unit.
  const Fleet* fleet = game_.fleetForUnit(unitId);
  if (fleet == nullptr) return;
  for (const int mateId : fleet->unitIds) {
    if (mateId == unitId) continue;
    const NavalUnit* mate = game_.navalUnitById(mateId);
    if (mate == nullptr || mate->sunk()) continue;
    if (!navalSelected(mateId)) selectedNaval_.push_back(mateId);
  }
}

void App::toggleNavalSelection(int unitId) {
  const auto found = std::find(selectedNaval_.begin(), selectedNaval_.end(), unitId);
  if (found != selectedNaval_.end()) {
    selectedNaval_.erase(found);
    return;
  }
  selectedNaval_.push_back(unitId);
  const Fleet* fleet = game_.fleetForUnit(unitId);
  if (fleet == nullptr) return;
  for (const int mateId : fleet->unitIds) {
    const NavalUnit* mate = game_.navalUnitById(mateId);
    if (mate == nullptr || mate->sunk() || navalSelected(mateId)) continue;
    selectedNaval_.push_back(mateId);
  }
}

void App::selectNavalInRect(Vector2 a, Vector2 b) {
  const Rectangle box{std::min(a.x, b.x), std::min(a.y, b.y), std::fabs(b.x - a.x),
                      std::fabs(b.y - a.y)};
  // A plain click leaves a zero-size box, which should select nothing rather than everything
  // at one pixel; anything smaller than a few pixels is treated as a click.
  if (box.width < 4.0f && box.height < 4.0f) return;

  for (const NavalUnit& unit : game_.navalUnits()) {
    const Vector2 position = map_.project(unit.position);
    if (CheckCollisionPointRec(position, box) && !navalSelected(unit.id)) {
      selectedNaval_.push_back(unit.id);
    }
  }

  // Sweeping any part of a fleet picks up its other ships too, so a box around one hull is
  // still a command over the formation.
  const std::vector<int> swept = selectedNaval_;
  for (const int unitId : swept) {
    const Fleet* fleet = game_.fleetForUnit(unitId);
    if (fleet == nullptr) continue;
    for (const int mateId : fleet->unitIds) {
      const NavalUnit* mate = game_.navalUnitById(mateId);
      if (mate == nullptr || mate->sunk() || navalSelected(mateId)) continue;
      selectedNaval_.push_back(mateId);
    }
  }
}

void App::drawNavalPanel() {
  drawRadarScope();
  if (selectedNaval_.empty()) return;

  const Rectangle panel = navalPanelBounds();
  raisedPanel(panel);
  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 24.0f});
  // Pooled fleet readout, ammo state and the lead ship's target. Every number is read from
  // the live mounts, so a shot fired this frame moves the readout in the same frame.
  const NavalUnit* lead = game_.navalUnitById(selectedNaval_.front());
  const Fleet* leadFleet = lead != nullptr ? game_.fleetForUnit(lead->id) : nullptr;
  const Admiral* leadAdmiral =
      leadFleet != nullptr ? game_.admiralById(leadFleet->admiralId) : nullptr;

  int shipCount = 0;
  int subCount = 0;
  for (const int id : selectedNaval_) {
    const NavalUnit* u = game_.navalUnitById(id);
    if (u == nullptr) continue;
    std::string typeLower = u->type;
    for (char& c : typeLower) c = static_cast<char>(std::tolower(c));
    if (typeLower.find("submarine") != std::string::npos || typeLower.find("sub") != std::string::npos) {
      ++subCount;
    } else {
      ++shipCount;
    }
  }
  std::string forceCount;
  if (subCount > 0 && shipCount == 0) {
    forceCount = std::to_string(subCount) + (subCount == 1 ? " SUBMARINE" : " SUBMARINES");
  } else if (subCount > 0 && shipCount > 0) {
    forceCount = std::to_string(shipCount) + " SHIPS, " + std::to_string(subCount) + " SUBS";
  } else {
    forceCount = std::to_string(shipCount) + (shipCount == 1 ? " SHIP" : " SHIPS");
  }

  const std::string panelTitle =
      (leadFleet != nullptr ? leadFleet->name : std::string("NAVAL FORCE")) + "  -  " + forceCount;
  labelOutlined(trimTo(panelTitle, 40), panel.x + 14.0f, panel.y + 6.0f, 15.0f, kText);
  if (leadAdmiral != nullptr) {
    drawAdmiralPortrait(*leadAdmiral, {panel.x + panel.width - 56.0f, panel.y + 30.0f, 42.0f,
                                       42.0f});
  }
  float fleetHealth = 0.0f;
  float fleetMaxHealth = 0.0f;
  float fleetPower = 0.0f;
  float ammo = 0.0f;
  float ammoCapacity = 0.0f;
  float nextReload = 0.0f;
  int reloading = 0;
  int mounts = 0;
  for (const int id : selectedNaval_) {
    const NavalUnit* unit = game_.navalUnitById(id);
    if (unit == nullptr) continue;
    fleetHealth += unit->health;
    fleetMaxHealth += unit->maxHealth;
    const NavalVessel* klass = catalog_.navalVesselById(unit->classId);
    if (klass == nullptr) continue;
    fleetPower += klass->totalPower();
    for (size_t i = 0; i < unit->mounts.size(); ++i) {
      ammo += unit->mounts[i].ammo;
      mounts += 1;
      if (i < klass->armament.size()) {
        ammoCapacity += std::max(0.0f, klass->armament[i].ammo);
      }
      if (unit->mounts[i].reload > 0.0f) {
        ++reloading;
        if (nextReload == 0.0f || unit->mounts[i].reload < nextReload) {
          nextReload = unit->mounts[i].reload;
        }
      }
    }
  }

  const BotBoat* leadTarget =
      lead != nullptr && lead->targetBoatId != 0 ? game_.botBoatById(lead->targetBoatId) : nullptr;
  if (lead != nullptr) {
    const NavalVessel* leadClass = catalog_.navalVesselById(lead->classId);
    label(trimTo(lead->className, leadAdmiral != nullptr ? 30 : 36), panel.x + 14.0f,
          panel.y + 32.0f, 16.0f, kAccent, FontWeight::SemiBold);
    std::string state = lead->moving() ? "under way" : "holding station";
    if (leadTarget != nullptr && !leadTarget->sunk()) state += "  -  engaging " + leadTarget->name;

    const char* const kCompassDirs[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    int compassIdx = static_cast<int>(std::floor((lead->headingDeg + 22.5) / 45.0)) % 8;
    if (compassIdx < 0) compassIdx += 8;
    const std::string navInfo = "HDG " + std::to_string(static_cast<int>(lead->headingDeg)) + "° " + kCompassDirs[compassIdx] +
                                " · SPD " + (lead->moving() ? (leadClass != nullptr && !leadClass->maxSpeed.empty() ? leadClass->maxSpeed : "30 kts") : "0 kts");

    label(trimTo(lead->type.empty() ? "naval vessel" : lead->type, 20) + "  -  " + state + "  (" + navInfo + ")",
          panel.x + 14.0f, panel.y + 51.0f, 13.0f, lead->moving() ? kGold : kMuted);
  }
  if (leadFleet != nullptr) {
    const std::string flagLine =
        leadAdmiral != nullptr
            ? leadFleet->name + "   ADM " + trimTo(leadAdmiral->fullName(), 24) + "   " +
                  admiralBuffLabel(leadAdmiral->buffKind()) + " +" +
                  std::to_string(static_cast<int>(leadAdmiral->bonus() * 100.0f)) + "%"
            : leadFleet->name + "   no admiral embarked";
    label(trimTo(flagLine, 56), panel.x + 14.0f, panel.y + 69.0f, 12.0f,
          leadAdmiral != nullptr ? kGold : kMuted, FontWeight::SemiBold);
  }

  const float readoutY = panel.y + 88.0f;
  label("FORCE  " + forceCount, panel.x + 14.0f, readoutY,
        12.0f, kMuted, FontWeight::SemiBold);
  const std::string hpText = "HP " + number(fleetHealth);
  label(hpText, panel.x + 196.0f, readoutY, 12.0f, kGreen, FontWeight::Bold);
  const std::string pwrText = "PWR " + number(fleetPower);
  label(pwrText, panel.x + panel.width - 14.0f - measureText(pwrText, 13.0f, FontWeight::Bold).x,
        readoutY, 13.0f, kGold, FontWeight::Bold);
  compartmentBoard({panel.x + 14.0f, readoutY + 18.0f, panel.width - 28.0f, 8.0f},
                   fleetMaxHealth > 0.0f ? fleetHealth / fleetMaxHealth : 0.0f);

  // Ammo is the rounds left in the current magazines. A fleet that is changing magazines says
  // so; because every mount reloads itself, it is never permanently out of ammunition.
  const float ordnanceY = panel.y + 118.0f;
  std::string ordnance;
  Color ordnanceColor = kGreen;
  if (mounts == 0) {
    ordnance = "NO ARMAMENT FITTED";
    ordnanceColor = kMuted;
  } else if (ammo <= 0.0f) {
    ordnance = reloading > 0 ? "RELOADING – " + twoDecimals(nextReload) + "s" : "ALL MAGAZINES EMPTY";
    ordnanceColor = reloading > 0 ? kGold : kRed;
  } else {
    ordnance = "MAGAZINES " + number(ammo) + " / " + number(ammoCapacity);
    if (ammoCapacity > 0.0f && ammo / ammoCapacity < 0.2f) ordnanceColor = kRed;
  }
  label(ordnance, panel.x + 14.0f, ordnanceY, 13.0f, ordnanceColor, FontWeight::Bold);
  const std::string reloadText =
      reloading > 0 ? std::to_string(reloading) + " RELOADING  " + twoDecimals(nextReload) + "s"
                    : "GUNS READY";
  label(reloadText, panel.x + panel.width - 14.0f -
                        measureText(reloadText, 13.0f, FontWeight::Bold).x,
        ordnanceY, 13.0f, reloading > 0 ? kGold : kGreen, FontWeight::Bold);

  // Armament summary: what the lead hull is actually carrying, pooled by kind so a battery of
  // four twin turrets reads as one line instead of four. The chips read the live mounts, so a
  // round fired this frame moves the numbers in the same frame, and a mount the treasury
  // cannot pay for says NO FUNDS instead of leaving the player wondering why the ship is
  // silent.
  std::vector<ArmamentSummary> battery;
  if (lead != nullptr) {
    const NavalVessel* leadClass = catalog_.navalVesselById(lead->classId);
    if (leadClass != nullptr) battery = summariseArmament(*lead, *leadClass, game_.money());
  }

  const float armamentY = panel.y + 132.0f;
  label(selectedNaval_.size() > 1 ? "ARMAMENT  -  LEAD SHIP" : "ARMAMENT", panel.x + 14.0f,
        armamentY, 14.0f, kMuted, FontWeight::Bold);
  if (lead != nullptr && !lead->mounts.empty()) {
    const std::string fitted = std::to_string(lead->mounts.size()) + " MOUNTS";
    label(fitted, panel.x + panel.width - 14.0f - measureText(fitted, 13.0f, FontWeight::Bold).x,
          armamentY, 13.0f, kSteel, FontWeight::Bold);
  }

  for (size_t i = 0; i < battery.size() && i < 6; ++i) {
    const ArmamentSummary& row = battery[i];
    const Rectangle chip{panel.x + 14.0f + 204.0f * static_cast<float>(i % 2),
                         armamentY + 22.0f + 52.0f * static_cast<float>(i / 2), 200.0f, 48.0f};
    sunkenPanel(chip);

    // A round fired by this battery lights the chip for a moment, fading back to the recessed
    // metal. Only the lead hull's mounts are shown, so another ship's gun must not light it.
    const int deliveryIndex = static_cast<int>(row.delivery);
    if (lead != nullptr && deliveryIndex >= 0 && deliveryIndex < kDeliveryKinds &&
        armamentFlash_[deliveryIndex].unitId == lead->id &&
        nowMs_ < armamentFlash_[deliveryIndex].untilMs) {
      const float remaining = static_cast<float>(
          (armamentFlash_[deliveryIndex].untilMs - nowMs_) / kArmamentFlashMs);
      DrawRectangleRec(chip, Fade(ui::pal::BrassHi, (25.0f + 55.0f * remaining) / 255.0f));
      DrawRectangleLinesEx(chip, 1.0f, kAccent);
    }

    // A lighter well behind the icon, so the dark artwork of a machine gun reads against the
    // dark chip instead of blending into it.
    const Rectangle iconWell{chip.x + 4.0f, chip.y + 4.0f, 50.0f, 40.0f};
    ui::fillChamfered(iconWell, 3.0f, ui::pal::Plate);
    const Texture2D* icon = row.icon != nullptr ? cachedPhoto(row.icon) : nullptr;
    if (icon != nullptr) {
      // Fit the artwork inside the well instead of stretching it: the icons are not all the
      // same shape, and a squashed missile reads as a bug. The well is deliberately larger
      // than the old chip icon: these are the readouts that tell a captain what is firing.
      const float scale = std::min(46.0f / static_cast<float>(icon->width),
                                   38.0f / static_cast<float>(icon->height));
      const float width = static_cast<float>(icon->width) * scale;
      const float height = static_cast<float>(icon->height) * scale;
      DrawTexturePro(*icon,
                     {0.0f, 0.0f, static_cast<float>(icon->width),
                      static_cast<float>(icon->height)},
                     {iconWell.x + (iconWell.width - width) * 0.5f,
                      iconWell.y + (iconWell.height - height) * 0.5f, width, height},
                     {0.0f, 0.0f}, 0.0f, WHITE);
    }
    // The chip names the group and its pooled cadence, so two hulls with the same icon can be
    // compared at a glance: a 30 mm gunboat and a 5-inch destroyer both read "Gun", but one
    // carries "112rpm" underneath and the other "12rpm".
    label("x" + std::to_string(row.count) + " " + deliveryName(row.delivery),
          chip.x + 60.0f, chip.y + 6.0f, 15.0f, kText, FontWeight::Bold);
    const std::string cadence =
        std::to_string(static_cast<int>(std::lround(row.rpm))) + " rpm";
    label(cadence, chip.x + 60.0f, chip.y + 27.0f, 13.0f, kMuted, FontWeight::SemiBold);

    std::string state;
    Color stateColor = kGreen;
    if (row.empty == row.count) {
      state = "EMPTY";
      stateColor = kRed;
    } else if (row.empty + row.unaffordable == row.count) {
      state = "NO FUNDS";
      stateColor = kRed;
    } else if (row.reloading == row.count) {
      state = "RELOADING";
      stateColor = kGold;
    } else {
      state = number(row.ammo);
      stateColor = row.reloading > 0 ? kGold : kGreen;
    }
    label(state, chip.x + chip.width - 6.0f - measureText(state, 14.0f, FontWeight::Bold).x,
          chip.y + 8.0f, 14.0f, stateColor, FontWeight::Bold);

    // A readiness rule along the foot of the chip: the whole bar is the battery, the lit part
    // is what can shoot now. An all-reloading row is dark with an amber number, so the chip
    // never reads as "nothing fitted". It is the same bar language as the health and
    // ammunition readouts above, at chip scale.
    const float ready =
        static_cast<float>(row.count - row.reloading - row.empty) / static_cast<float>(row.count);
    const Rectangle rule{chip.x + 1.0f, chip.y + chip.height - 4.0f, chip.width - 2.0f, 3.0f};
    DrawRectangle(static_cast<int>(rule.x), static_cast<int>(rule.y),
                    static_cast<int>(rule.width), 3, ui::pal::Well);

    if (ready > 0.0f) {
      DrawRectangle(static_cast<int>(rule.x), static_cast<int>(rule.y),
                    static_cast<int>(rule.width * std::min(1.0f, ready)), 3, stateColor);
    }
  }

  // Standing orders. Steering and target selection are on the map (right click); these cover
  // the rest. The panel's height is the armament rows plus this fixed block, so the buttons
  // stay under the chips however many weapon kinds the lead hull carries.
  const float rowY =
      armamentY + 22.0f + 52.0f * static_cast<float>(armamentRows(static_cast<int>(battery.size()))) + 5.0f;

  const Rectangle holdBounds{panel.x + 14.0f, rowY, 118.0f, 28.0f};
  if (CheckCollisionPointRec(GetMousePosition(), holdBounds)) {
    setTooltip(GetMousePosition(), "Stop all propulsion and hold current station coordinates.", "ORDER: HOLD (H)");
  }
  if (button(holdBounds, "H  Hold", true)) {
    for (const int id : selectedNaval_) game_.stopNavalUnit(id);
    showToast("Bridge: holding station.");
  }
  const Rectangle returnBounds{panel.x + 140.0f, rowY, 128.0f, 28.0f};
  if (CheckCollisionPointRec(GetMousePosition(), returnBounds)) {
    setTooltip(GetMousePosition(), "Steer for home port to reload magazines and undertake hull repairs.", "ORDER: RETURN (R)");
  }
  if (button(returnBounds, "R  Return", true)) {
    int ordered = 0;
    std::string error;
    for (const int id : selectedNaval_) {
      const NavalUnit* unit = game_.navalUnitById(id);
      if (unit != nullptr && game_.orderNavalUnitToPort(id, unit->homePortId, error)) ++ordered;
    }
    showToast(ordered > 0 ? "Returning to port to rearm." : "No home port to return to.",
              ordered > 0 ? kToastInfo : kToastWarn);
  }
  const Rectangle engageBounds{panel.x + 276.0f, rowY, 146.0f, 28.0f};
  if (CheckCollisionPointRec(GetMousePosition(), engageBounds)) {
    setTooltip(GetMousePosition(), "Close with and engage nearest detected hostile vessels.", "ORDER: ENGAGE (E)");
  }
  if (button(engageBounds, "E  Engage", true)) {
    int ordered = 0;
    for (const int id : selectedNaval_) {
      if (game_.engageNearestEnemy(id)) ++ordered;
    }
    showToast(ordered > 0 ? "Engaging the nearest enemy." : "No enemy boats on the map.",
              ordered > 0 ? kToastGood : kToastWarn);
  }

  // Fire control: which categories of mount the selection may open up with. The game keeps
  // the order as a bit set, so these read the order the whole selection shares and set it on
  // every selected ship. A mixed selection highlights none until one is picked.
  bool haveOrder = false;
  bool mixedOrder = false;
  unsigned order = 0;
  for (const int id : selectedNaval_) {
    const NavalUnit* unit = game_.navalUnitById(id);
    if (unit == nullptr) continue;
    if (!haveOrder) {
      order = unit->fireOrder;
      haveOrder = true;
    } else if (unit->fireOrder != order) {
      mixedOrder = true;
    }
  }

  sectionTitle("FIRE CONTROL", panel.x + 14.0f, rowY + 34.0f, panel.width * 0.5f);

  const unsigned kOrders[4] = {kFireLight, kFireMedium, kFireHeavy, kFireAuto};
  const char* const kOrderNames[4] = {"Light", "Medium", "Heavy", "Auto"};
  const std::string kOrderLabels[4] = {"1  LIGHT", "2  MEDIUM", "3  HEAVY", "4  AUTO"};
  const char* const kOrderLabelPtrs[4] = {kOrderLabels[0].c_str(), kOrderLabels[1].c_str(),
                                          kOrderLabels[2].c_str(), kOrderLabels[3].c_str()};
  const char* const kOrderTips[4] = {
      "Open up with light-caliber guns and machine guns.",
      "Open up with medium artillery and autocannons.",
      "Open up with heavy missiles, rockets and torpedoes.",
      "All available batteries fire at will on targets in range."};
  const float attackY = rowY + 50.0f;
  bool batteryPresent[4] = {false, false, false, false};
  for (int i = 0; i < 4; ++i) {
    batteryPresent[i] =
        std::any_of(battery.begin(), battery.end(), [&](const ArmamentSummary& weapon) {
          return ((weapon.delivery == Delivery::Gun || weapon.delivery == Delivery::MachineGun) &&
                  (i == 0 || i == 1 || i == 3)) ||
                 ((weapon.delivery == Delivery::Rocket || weapon.delivery == Delivery::Missile ||
                   weapon.delivery == Delivery::Torpedo) && i == 2);
         });
  }
  // One command bar instead of four separate buttons: the brass marker glides to the hovered
  // (or armed) segment, and a segment without a compatible mount stays inert.
  const Rectangle fireControl{panel.x + 14.0f, attackY, 408.0f, 28.0f};
  for (int i = 0; i < 4; ++i) {
    const Rectangle segment{fireControl.x + fireControl.width * 0.25f * i, fireControl.y,
                            fireControl.width * 0.25f, fireControl.height};
    if (CheckCollisionPointRec(GetMousePosition(), segment)) {
      std::string tip = kOrderTips[i];
      if (!batteryPresent[i]) {
        tip += " No compatible weapon is fitted on the selected force.";
      }
      setTooltip(GetMousePosition(), tip, std::string("FIRE CONTROL: ") + kOrderNames[i]);
    }
  }
  const int activeOrder = haveOrder && !mixedOrder ? [&] {
    for (int i = 0; i < 4; ++i) {
      if (order == kOrders[i]) return i;
    }
    return -1;
  }() : -1;
  const int chosen =
      segmented(fireControl, kOrderLabelPtrs, 4, activeOrder, kSaltFireControl, batteryPresent);
  if (chosen >= 0) {
    game_.setFireOrder(selectedNaval_, kOrders[chosen]);
    showToast(std::string("Fire control: ") + kOrderNames[chosen] + " batteries.", kToastInfo);
    order = kOrders[chosen];
    haveOrder = true;
    mixedOrder = false;
  }

  // Repair. A hull only patches up alongside one of the player's own quays, so the button is
  // dark until a selected ship is both damaged and in dock. The game spreads the work over a
  // few steps of its own, and the map's medical cross shows which hulls still need the yard.
  const float healY = attackY + 36.0f;
  bool canHeal = false;
  for (const int id : selectedNaval_) {
    if (game_.canHealShip(id)) {
      canHeal = true;
      break;
    }
  }
  const Rectangle healBounds{panel.x + 14.0f, healY, 146.0f, 26.0f};
  if (CheckCollisionPointRec(GetMousePosition(), healBounds)) {
    setTooltip(GetMousePosition(), canHeal ? "Dispatch dockyard crews to patch damaged hull." : "Selected hulls must be berthed at a friendly owned port to repair.", "DAMAGE CONTROL: REPAIR (T)");
  }
  if (button(healBounds, "T  Repair", canHeal)) {
    int started = 0;
    std::string error;
    for (const int id : selectedNaval_) {
      if (game_.canHealShip(id) && game_.HealShip(id, error)) ++started;
    }
    showToast(started > 0 ? "Repair crews are patching the hull."
                          : (error.empty() ? "No ship in selection can be repaired here." : error),
              started > 0 ? kToastGood : (error.empty() ? kToastWarn : kToastAlarm));
  }

  // A shrunken command primer sits under the buttons so a new commander always has the card
  // they need without opening the manual.
  const Rectangle primerRow{panel.x + 14.0f, healY + 34.0f, panel.width - 28.0f, 18.0f};
  label("Right-click", primerRow.x, primerRow.y, 11.0f, ui::pal::TextDim, FontWeight::Bold);
  float hintX = primerRow.x + measureText("Right-click", 11.0f, FontWeight::Bold).x + 4.0f;
  label("move · ", hintX, primerRow.y, 11.0f, kMuted);
  hintX += measureText("move · ", 11.0f).x + 4.0f;
  label("Right-click", hintX, primerRow.y, 11.0f, ui::pal::TextDim, FontWeight::Bold);
  hintX += measureText("Right-click", 11.0f, FontWeight::Bold).x + 4.0f;
  label("attack · ", hintX, primerRow.y, 11.0f, kMuted);
  hintX += measureText("attack · ", 11.0f).x + 4.0f;
  label("Shift-click", hintX, primerRow.y, 11.0f, ui::pal::TextDim, FontWeight::Bold);
  hintX += measureText("Shift-click", 11.0f, FontWeight::Bold).x + 4.0f;
  label("add to selection", hintX, primerRow.y, 11.0f, kMuted);
}

void App::drawRadarScope() {
  const Rectangle viewport = map_.viewport();
  // Keep the overview in a fixed cockpit position; when a force is selected the command
  // panel lives below, leaving this upper-left instrument clear and predictable.
  const Rectangle scope{viewport.x + 14.0f, viewport.y + 14.0f, 226.0f, 148.0f};
  ui::plate(scope);
  const Rectangle screen{scope.x + 6.0f, scope.y + 6.0f, scope.width - 12.0f, scope.height - 28.0f};
  ui::fillChamfered(screen, 4.0f, ui::pal::RadarBg);
  ui::brassFrame(screen, 2.0f);

  // A global equirectangular overview: contacts, coastline and click-to-jump all share one
  // projection. The brass viewport frame marks the part visible on the main chart.
  auto point = [&](const Vector2& geo) {
    return map_.radarProject({geo.y, geo.x}, screen);
  };

  BeginScissorMode(static_cast<int>(screen.x + 1.0f), static_cast<int>(screen.y + 1.0f),
                   static_cast<int>(screen.width - 2.0f), static_cast<int>(screen.height - 2.0f));
  const auto& rings = map_.coastRingsForRadar();
  for (const std::vector<Vector2>& ring : rings) {
    if (ring.size() < 2) continue;
    for (size_t i = 1; i < ring.size(); ++i) {
      const Vector2 a = point(ring[i - 1]);
      const Vector2 b = point(ring[i]);
      if (std::hypot(b.x - a.x, b.y - a.y) < 45.0f)
        DrawLineV(a, b, ui::pal::RadarCoast);
    }
  }

  // No beam sweeps the plot any more: the instrument is a map, and its only moving part is
  // the alarm. What the plot keeps is the ability to say, right on the contact, that a
  // harbour or a hull is under fire.
  std::string attackedPortName;
  for (const Port& port : catalog_.ports()) {
    if (!port.hasPosition()) continue;
    const Vector2 p = point({static_cast<float>(port.position.lng), static_cast<float>(port.position.lat)});
    if (p.x < screen.x || p.x > screen.x + screen.width || p.y < screen.y || p.y > screen.y + screen.height) continue;
    const bool owned = game_.portOwned(port.id);
    const bool rival = game_.factionOwningPort(port.id) >= 0;
    const float r = owned || rival || game_.portContested(port.id) ? 2.0f : 1.0f;
    DrawCircleV(p, r, owned ? ui::pal::RadarPlayer :
                             (rival ? ui::pal::RadarRival : ui::pal::PaperHi));
    // A harbour being bombarded is ringed and named below, so the alarm sits on the contact
    // the player has to defend rather than only in a corner of the screen.
    const auto fired = portUnderFireUntilMs_.find(port.id);
    if (owned && fired != portUnderFireUntilMs_.end() && nowMs_ < fired->second) {
      const float pulse = anim::breathe(nowMs_, 900.0, 0.35f, 1.0f);
      DrawCircleLinesV(p, 4.0f + 4.0f * pulse, Fade(ui::pal::Alarm, 0.45f + 0.55f * pulse));
      if (attackedPortName.empty()) attackedPortName = port.name;
    }
  }
  for (const NavalUnit& unit : game_.navalUnits()) {
    if (unit.sunk()) continue;
    const Vector2 p = point({static_cast<float>(unit.position.lng), static_cast<float>(unit.position.lat)});
    DrawRectangleRec({p.x - 1.5f, p.y - 1.5f, 3.0f, 3.0f}, ui::pal::Player);
    if (nowMs_ < hullUnderFireUntilMs_) {
      const float pulse = anim::breathe(nowMs_, 900.0, 0.35f, 1.0f);
      DrawCircleLinesV(p, 3.5f + 3.0f * pulse, Fade(ui::pal::Alarm, 0.5f + 0.5f * pulse));
    }
  }
  for (const BotBoat& boat : game_.botBoats()) {
    if (boat.sunk()) continue;
    const Vector2 p = point({static_cast<float>(boat.position.lng), static_cast<float>(boat.position.lat)});
    DrawTriangle({p.x, p.y - 2.0f}, {p.x + 2.0f, p.y + 2.0f}, {p.x - 2.0f, p.y + 2.0f},
                 ui::pal::RadarRival);
  }

  const Rectangle viewBox = map_.radarViewport(screen);
  auto outlineWrapped = [&](Rectangle box) {
    DrawRectangleLinesEx(box, 1.0f, ui::pal::BrassHi);
    if (box.x < screen.x) {
      DrawRectangleLinesEx({box.x + screen.width, box.y, box.width, box.height}, 1.0f,
                           ui::pal::BrassHi);
    } else if (box.x + box.width > screen.x + screen.width) {
      DrawRectangleLinesEx({box.x - screen.width, box.y, box.width, box.height}, 1.0f,
                           ui::pal::BrassHi);
    }
  };
  outlineWrapped(viewBox);
  // The global map repeats horizontally, so show the outline for any visible world copy too.
  const float copyX = viewBox.x + (map_.center().lng < 0.0 ? screen.width : -screen.width);
  if (copyX < screen.x + screen.width && copyX + viewBox.width > screen.x) {
    outlineWrapped({copyX, viewBox.y, viewBox.width, viewBox.height});
  }
  EndScissorMode();
  label("CHART PLOT", scope.x + 9.0f, scope.y + scope.height - 20.0f, 13.0f,
        ui::pal::BrassHi, FontWeight::Bold);
  // The alarm readout: what is being shot at, printed right under the plot. It is the only
  // red on the instrument, so a glance at this corner says whether the fleet is engaged.
  const std::string alarmText =
      !attackedPortName.empty() ? "ATTACK  " + trimTo(attackedPortName, 14)
                                : (nowMs_ < hullUnderFireUntilMs_ ? std::string("FLEET UNDER FIRE")
                                                                  : std::string());
  if (!alarmText.empty()) {
    label(alarmText,
          scope.x + scope.width - 8.0f - measureText(alarmText, 12.0f, FontWeight::Bold).x,
          scope.y + scope.height - 20.0f, 12.0f, ui::pal::Alarm, FontWeight::Bold);
  }

  if (mapInputAvailable_ && IsMouseButtonPressed(MOUSE_BUTTON_LEFT) &&
      CheckCollisionPointRec(GetMousePosition(), screen)) {
    map_.centerOn(map_.radarUnproject(GetMousePosition(), screen), map_.scale());
    clickConsumed_ = true;
  }
}

void App::drawReachRing(const LatLng& at, float reachKm) const {
  if (reachKm <= 0.0f) return;
  const float radius = reachRadiusPixels(map_, reachKm);
  if (radius < 2.0f) return;

  const Rectangle viewport = map_.viewport();
  const Vector2 center = map_.project(at);
  // Enough of a corner to keep a basin-sized reach round; raylib's own circle helpers are
  // fixed at 36 segments, which reads as a polygon once the ring is a few hundred pixels wide.
  const int segments = std::clamp(static_cast<int>(radius * 0.5f), 48, 240);
  const Color ring = ui::pal::Reach;

  BeginScissorMode(static_cast<int>(viewport.x), static_cast<int>(viewport.y),
                   static_cast<int>(viewport.width), static_cast<int>(viewport.height));
  // The translucent fill is only laid down at close range: a sea-sized disc would wash the
  // chart out, while the outline reads at any zoom.
  if (radius <= 620.0f) {
    DrawCircleSector(center, radius, 0.0f, 360.0f, segments,
                     Color{ring.r, ring.g, ring.b, 24});
  }
  DrawPolyLinesEx(center, segments, radius, 0.0f, 1.6f, Color{ring.r, ring.g, ring.b, 200});
  if (map_.scale() >= 5.0f) {
    const int ticks = std::min(16, std::max(4, static_cast<int>(reachKm / 100.0f)));
    for (int i = 0; i < ticks; ++i) {
      const float angle = static_cast<float>(i) * 2.0f * PI / ticks;
      const Vector2 inner{center.x + std::cos(angle) * (radius - 4.0f),
                          center.y + std::sin(angle) * (radius - 4.0f)};
      const Vector2 outer{center.x + std::cos(angle) * (radius + 4.0f),
                          center.y + std::sin(angle) * (radius + 4.0f)};
      DrawLineEx(inner, outer, 1.0f, ui::pal::BrassHi);
    }
  }
  EndScissorMode();
}

void App::drawBoatHoverCard(Vector2 anchor, const std::string& name, const std::string& origin,
                             float hp, float maxHp, Color factionColor) {
  // Simple Age of Empires 3 style vessel hover card: name, origin, life
  const float width = 192.0f;
  const float height = 48.0f;
  const float screenWidth = static_cast<float>(GetScreenWidth());
  const float screenHeight = static_cast<float>(GetScreenHeight());

  float x = anchor.x + 18.0f;
  if (x + width > screenWidth - 8.0f) x = anchor.x - width - 18.0f;
  x = std::clamp(x, 8.0f, std::max(8.0f, screenWidth - width - 8.0f));
  const float minY = kTopBar + 8.0f;
  const float maxY = std::max(minY, screenHeight - kBottomBar - height - 8.0f);
  const float y = std::clamp(anchor.y + 14.0f, minY, maxY);

  const Rectangle card{x, y, width, height};
  raisedPanel(card);
  ui::brassFrame(card, 1.2f, false);

  // Line 1: Boat name & Country Origin
  label(trimTo(name, 18), card.x + 8.0f, card.y + 5.0f, 14.0f, ui::pal::Text, FontWeight::Bold);
  if (!origin.empty()) {
    const std::string tag = trimTo(origin, 10);
    const float tagW = measureText(tag, 12.0f, FontWeight::SemiBold).x;
    label(tag, card.x + card.width - 8.0f - tagW, card.y + 6.0f, 12.0f, factionColor, FontWeight::SemiBold);
  }

  // Line 2: Life readout and bar
  const float safeMax = maxHp > 0.0f ? maxHp : 1000.0f;
  const float fraction = std::clamp(hp / safeMax, 0.0f, 1.0f);
  const std::string hpText = "HP " + std::to_string(static_cast<int>(std::round(hp))) + " / " +
                             std::to_string(static_cast<int>(std::round(safeMax)));
  label(hpText, card.x + 8.0f, card.y + 24.0f, 12.0f, ui::pal::Parchment, FontWeight::SemiBold);

  const Rectangle meter{card.x + 8.0f, card.y + 39.0f, card.width - 16.0f, 4.0f};
  DrawRectangleRec({meter.x - 1.0f, meter.y - 1.0f, meter.width + 2.0f, meter.height + 2.0f}, Fade(BLACK, 0.8f));
  DrawRectangleRec(meter, ui::pal::Well);
  const Color hpColor = fraction > 0.5f ? ui::pal::Ready : (fraction > 0.25f ? ui::pal::Warn : ui::pal::Alarm);
  DrawRectangleRec({meter.x, meter.y, meter.width * fraction, meter.height}, hpColor);
}

void App::drawBatteryCard(Vector2 anchor, const std::string& title, const std::string& tag,
                          Color tagColor, float /*power*/, float /*reachKm*/,
                          const std::string& services) {
  // Simplified Age of Empires 3 style port hover plaque
  const float width = 192.0f;
  const float height = services.empty() ? 44.0f : 58.0f;
  const float screenWidth = static_cast<float>(GetScreenWidth());
  const float screenHeight = static_cast<float>(GetScreenHeight());

  float x = anchor.x + 18.0f;
  if (x + width > screenWidth - 8.0f) x = anchor.x - width - 18.0f;
  x = std::clamp(x, 8.0f, std::max(8.0f, screenWidth - width - 8.0f));
  const float minY = kTopBar + 8.0f;
  const float maxY = std::max(minY, screenHeight - kBottomBar - height - 8.0f);
  const float y = std::clamp(anchor.y + 14.0f, minY, maxY);

  const Rectangle card{x, y, width, height};
  raisedPanel(card);
  ui::brassFrame(card, 1.2f, false);
  label(trimTo(title, 22), card.x + 8.0f, card.y + 5.0f, 14.0f, ui::pal::BrassHi, FontWeight::Bold);
  label(tag, card.x + 8.0f, card.y + 24.0f, 12.0f, tagColor, FontWeight::SemiBold);
  if (!services.empty()) {
    label(trimTo(services, 28), card.x + 8.0f, card.y + 40.0f, 11.0f, ui::pal::TextDim, FontWeight::Regular);
  }
}

void App::drawNavalOverlays(const Rectangle& viewport) {
  const std::vector<NavalUnit>& units = game_.navalUnits();
  const size_t count = units.size();
  if (count == 0) return;

  std::vector<Vector2> screen(count);
  std::vector<int> parent(count, -1);
  for (size_t i = 0; i < count; ++i) {
    screen[i] = map_.project(units[i].position);
    // A sunk hull is drawn by the combat view as a wreck; it must not keep a live health
    // bar or get swept into a fleet banner.
    parent[i] = units[i].sunk() ? -1 : static_cast<int>(i);
  }

  auto findRoot = [&](int node) {
    while (parent[node] != node) {
      parent[node] = parent[parent[node]];
      node = parent[node];
    }
    return node;
  };

  // Merge hulls that sit within a screen-space radius, so zooming in splits a fleet back into
  // its individual ships exactly the way Stellaris drops from a fleet banner to ship bars.
  const float kMergeRadius = 54.0f;
  for (size_t i = 0; i < count; ++i) {
    if (parent[i] < 0) continue;
    for (size_t j = i + 1; j < count; ++j) {
      if (parent[j] < 0) continue;
      const float dx = screen[i].x - screen[j].x;
      const float dy = screen[i].y - screen[j].y;
      if (dx * dx + dy * dy > kMergeRadius * kMergeRadius) continue;
      const int a = findRoot(static_cast<int>(i));
      const int b = findRoot(static_cast<int>(j));
      if (a != b) parent[b] = a;
    }
  }

  std::unordered_map<int, std::vector<int>> groups;
  for (size_t i = 0; i < count; ++i) {
    if (parent[i] < 0) continue;
    groups[findRoot(static_cast<int>(i))].push_back(static_cast<int>(i));
  }

  const float hullLength = (map_.scale() > 8.0f ? 34.0f : 24.0f) * kUiIconScale;
  // At world zoom a bar under every hull would be visual noise, so a lone ship only labels
  // itself once the map is deep enough - or when it is selected, which always earns a readout.
  const bool zoomedIn = map_.scale() > 6.0f;

  // Where a damaged hull's medical cross goes. They are collected first and drawn on top of
  // every bar and nameplate at the end, so the warning is never buried under its own readout.
  std::vector<Vector2> repairMarks;

  for (const auto& entry : groups) {
    const std::vector<int>& members = entry.second;

    Vector2 center{0.0f, 0.0f};
    float top = viewport.y + viewport.height;
    float health = 0.0f;
    float maxHealth = 0.0f;
    float power = 0.0f;
    bool selected = false;
    int statted = 0;
    for (const int index : members) {
      const size_t slot = static_cast<size_t>(index);
      center.x += screen[slot].x;
      center.y += screen[slot].y;
      top = std::min(top, screen[slot].y);
      if (navalSelected(units[slot].id)) selected = true;
      const NavalVessel* klass = catalog_.navalVesselById(units[slot].classId);
      if (klass == nullptr) continue;
      health += units[slot].health;
      maxHealth += units[slot].maxHealth;
      power += klass->totalPower();
      ++statted;
    }
    if (statted == 0) continue;
    center.x /= static_cast<float>(members.size());
    center.y /= static_cast<float>(members.size());

    if (center.x < viewport.x - 90.0f || center.x > viewport.x + viewport.width + 90.0f ||
        center.y < viewport.y - 90.0f || center.y > viewport.y + viewport.height + 90.0f) {
      continue;
    }

    // A group only flies a fleet name and admiral when every visible hull belongs to the same
    // fleet. A mixed brawl keeps its neutral pooled banner, so the flag never lies.
    const Fleet* groupFleet = nullptr;
    if (!members.empty()) {
      groupFleet = game_.fleetForUnit(units[static_cast<size_t>(members.front())].id);
      for (const int index : members) {
        if (game_.fleetForUnit(units[static_cast<size_t>(index)].id) != groupFleet) {
          groupFleet = nullptr;
          break;
        }
      }
    }
    const Admiral* groupAdmiral =
        groupFleet != nullptr ? game_.admiralById(groupFleet->admiralId) : nullptr;

    // A hull below its full hit points is one the yard can still save, so it flies the cross at
    // any zoom: the mark is a warning, not a readout.
    const bool damaged = maxHealth > 0.0f && health < maxHealth;

    if (members.size() == 1) {
      const float barWidth = std::max(30.0f, hullLength * 1.6f);
      const Rectangle bar{center.x - barWidth * 0.5f, center.y + hullLength * 0.5f + 7.0f,
                          barWidth, 4.0f};
      compartmentBoard(bar, maxHealth > 0.0f ? health / maxHealth : 0.0f,
                       hullLength < 24.0f ? 6 : 8);
      const std::string value = number(power);
      const Vector2 size = measureText(value, 11.0f, FontWeight::Bold);
      label(value, bar.x + bar.width + 5.0f, bar.y + bar.height * 0.5f - size.y * 0.5f, 11.0f,
            selected ? kGold : ui::pal::AdmOverlay, FontWeight::Bold);

      // A lone fleet ship still wears its command: a compact Stellaris-style nameplate with
      // the admiral's portrait rides above the hull, so a spread-out squadron reads as
      // commanded even before it closes up into one banner.
      Rectangle nameplate{};
      if (groupFleet != nullptr && (selected || zoomedIn)) {
        const std::string title = trimTo(groupFleet->name, 20);
        const std::string subtitle = groupAdmiral != nullptr
                                         ? "ADM " + trimTo(groupAdmiral->fullName(), 20)
                                         : "no admiral embarked";
        const float textWidth = std::max(measureText(title, 11.0f, FontWeight::Bold).x,
                                         measureText(subtitle, 10.0f, FontWeight::SemiBold).x);
        const float plateWidth =
            std::max(148.0f, textWidth + (groupAdmiral != nullptr ? 46.0f : 18.0f));
        const Rectangle plate{center.x - plateWidth * 0.5f, top - 44.0f, plateWidth, 36.0f};
        nameplate = plate;
        raisedPanel(plate);
        if (selected) {
          DrawRectangleLinesEx({plate.x - 1.0f, plate.y - 1.0f, plate.width + 2.0f,
                                plate.height + 2.0f},
                               1.0f, kAccent);
        }
        const float textX = groupAdmiral != nullptr ? plate.x + 40.0f : plate.x + 8.0f;
        if (groupAdmiral != nullptr) {
          drawAdmiralPortrait(*groupAdmiral, {plate.x + 5.0f, plate.y + 3.0f, 30.0f, 30.0f});
        }
        label(title, textX, plate.y + 3.0f, 11.0f, kText, FontWeight::Bold);
        label(subtitle, textX, plate.y + 18.0f, 10.0f,
              groupAdmiral != nullptr ? kGold : kMuted, FontWeight::SemiBold);
      }
      // Beside the nameplate when the ship flies one, otherwise over the masts, so the cross
      // never lands on the flag's own text.
      if (damaged) {
        repairMarks.push_back(nameplate.width > 0.0f
                                  ? Vector2{nameplate.x - 13.0f,
                                            nameplate.y + nameplate.height * 0.5f}
                                  : Vector2{center.x, top - 20.0f});
      }
      continue;
    }

    // A group: one banner pooling the ships, so a dozen hulls in a harbour read as a single
    // compact stack of name, health, power and a shared bar instead of a pile of overlaps.
    const int ships = static_cast<int>(members.size());
    const std::string title = groupFleet != nullptr ? trimTo(groupFleet->name, 24)
                                                   : std::to_string(ships) + " SHIPS";
    const std::string subtitle =
        groupAdmiral != nullptr ? "ADM " + trimTo(groupAdmiral->fullName(), 24) : "";
    const std::string hpText = "HP " + number(health);
    const std::string pwrText = "PWR " + number(power);
    const float titleWidth = measureText(title, 12.0f, FontWeight::Bold).x;
    const float hpWidth = measureText(hpText, 12.0f, FontWeight::Bold).x;
    const float pwrWidth = measureText(pwrText, 12.0f, FontWeight::Bold).x;
    const float portraitWidth = groupAdmiral != nullptr ? 34.0f : 0.0f;
    const float plateWidth = std::max(
        172.0f, portraitWidth + std::max(titleWidth, measureText(subtitle, 10.0f).x) +
                    hpWidth + pwrWidth + 62.0f);
    const float plateHeight = groupAdmiral != nullptr ? 48.0f : 36.0f;
    const Rectangle plate{center.x - plateWidth * 0.5f, top - plateHeight - 14.0f, plateWidth,
                          plateHeight};
    raisedPanel(plate);
    if (selected) {
      DrawRectangleLinesEx({plate.x - 1.0f, plate.y - 1.0f, plate.width + 2.0f, plate.height + 2.0f},
                           1.0f, kAccent);
    }
    if (groupAdmiral != nullptr) {
      drawAdmiralPortrait(*groupAdmiral, {plate.x + 5.0f, plate.y + 7.0f, 34.0f, 34.0f});
    }
    const float textX = plate.x + (groupAdmiral != nullptr ? 46.0f : 10.0f);
    label(title, textX, plate.y + 5.0f, 12.0f, kText, FontWeight::Bold);
    if (!subtitle.empty()) {
      label(subtitle, textX, plate.y + 21.0f, 10.0f, kGold, FontWeight::SemiBold);
    }
    label(hpText, plate.x + plate.width - 10.0f - pwrWidth - 12.0f - hpWidth, plate.y + 6.0f,
          12.0f, kGreen, FontWeight::Bold);
    label(pwrText, plate.x + plate.width - 10.0f - pwrWidth, plate.y + 6.0f, 12.0f, kGold,
          FontWeight::Bold);
    compartmentBoard({plate.x + 10.0f, plate.y + plate.height - 12.0f, plate.width - 20.0f, 8.0f},
                     maxHealth > 0.0f ? health / maxHealth : 0.0f, 10);

    // A squadron with even one damaged hull wears a single cross beside its banner: the pooled
    // bar already shows how badly hurt the formation is.
    if (damaged) {
      repairMarks.push_back({plate.x - 13.0f, plate.y + plate.height * 0.5f});
    }
  }

  // Damage is a steady signal, not an always-bobbing animation: a stamped cross on a small
  // brass plate remains readable without competing with ship movement.
  for (const Vector2& at : repairMarks) {
    const Rectangle plate{at.x - 8.0f, at.y - 8.0f, 16.0f, 16.0f};
    ui::fillChamfered(plate, 3.0f, ui::pal::Hull);
    ui::outlineChamfered(plate, 3.0f, ui::pal::Warn);
    DrawRectangleRec({at.x - 1.5f, at.y - 5.0f, 3.0f, 10.0f}, ui::pal::PaperHi);
    DrawRectangleRec({at.x - 5.0f, at.y - 1.5f, 10.0f, 3.0f}, ui::pal::PaperHi);
  }
}

// A developer screen: every baked frame of every hull, laid out in a strip so the sprites and
// their compass alignment can be eyeballed from a screenshot.
void App::drawNavalDebugScreen() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), Color{10, 14, 20, 255});
  label("HULL SPRITE SHEETS  -  frame 0 = north (up-screen), 24 frames of 15 degrees", 20.0f,
        12.0f, 18.0f, kText, FontWeight::Bold);

  const NavalModelKind kinds[] = {NavalModelKind::other,
NavalModelKind::aircraft_carrier,
NavalModelKind::submarine,
NavalModelKind::corvette,
NavalModelKind::cruiser,
NavalModelKind::destroyer,
NavalModelKind::frigate,
NavalModelKind::patrol,
NavalModelKind::fishing
                                  };
  const char* names[] = {"SHIP", "SMALL SHIP", "SUBMARINE", "AUXILIARY", "FISHING BOAT"};

  const double samples[] = {0.0, 90.0, 180.0, 270.0};
  const char* compass[] = {"N", "E", "S", "W"};

  float y = 46.0f;
  for (int k = 0; k < 5; ++k) {
    label(names[k], 20.0f, y + 56.0f, 15.0f, kAccent, FontWeight::Bold);
    for (int s = 0; s < 4; ++s) {
      const float x = 150.0f + static_cast<float>(s) * 140.0f;
      const RenderTexture2D* frame = naval_.frameFor(kinds[k], samples[s]);
      if (frame == nullptr) continue;
      // A light plate under each hull: dark models would otherwise vanish into the screen
      // background, both here and in an ASCII read-back.
      DrawRectangle(static_cast<int>(x), static_cast<int>(y), 130, 130, Color{205, 205, 205, 255});
      const Rectangle source{0.0f, 0.0f, static_cast<float>(frame->texture.width),
                             -static_cast<float>(frame->texture.height)};
      DrawTexturePro(frame->texture, source, {x, y, 130.0f, 130.0f}, {0.0f, 0.0f}, 0.0f, WHITE);
      label(compass[s], x + 58.0f, y + 130.0f, 13.0f, kText, FontWeight::Bold);
    }
    y += 158.0f;
  }

  // A reference arrow: north is up-screen on the map, so a hull whose bow points up on the N
  // sample is aligned correctly.
  (void)width;
  (void)height;
}

namespace {

/// One image from data/, decoded once and kept for the run. Flags and the vessel photograph
/// both come through here, so each file is loaded at most once; a missing file caches a null
/// entry instead of retrying every frame. The map owns its entries for the process lifetime,
/// which means an open/close cycle can never leave a panel pointing at a freed texture.
const Texture2D* cachedPhoto(const std::string& path) {
  static std::unordered_map<std::string, Texture2D> cache;
  const auto found = cache.find(path);
  if (found != cache.end()) return found->second.id != 0 ? &found->second : nullptr;

  Texture2D texture{};
  Image image = LoadImage(resolveDataFile(path).c_str());
  if (image.data != nullptr) {
    texture = LoadTextureFromImage(image);
    if (texture.id != 0) SetTextureFilter(texture, TEXTURE_FILTER_BILINEAR);
  }
  UnloadImage(image);

  const auto inserted = cache.emplace(path, texture);
  return inserted.first->second.id != 0 ? &inserted.first->second : nullptr;
}

bool drawIconByName(const std::string& name, Rectangle box, Color tint) {
  const Texture2D* texture = cachedPhoto("icon/" + name + ".png");
  if (texture == nullptr || texture->width <= 0 || texture->height <= 0) return false;
  const float scale = std::min(box.width / static_cast<float>(texture->width),
                               box.height / static_cast<float>(texture->height));
  const float width = static_cast<float>(texture->width) * scale;
  const float height = static_cast<float>(texture->height) * scale;
  DrawTexturePro(
      *texture,
      {0.0f, 0.0f, static_cast<float>(texture->width), static_cast<float>(texture->height)},
      {box.x + (box.width - width) * 0.5f, box.y + (box.height - height) * 0.5f, width, height},
      {0.0f, 0.0f}, 0.0f, tint);
  return true;
}

/// The flag asset for a naval class's origin. A few classes were built for states that no
/// longer exist; they fly the flag of their principal successor rather than showing nothing.

void drawAdmiralPortrait(const Admiral& admiral, Rectangle box) {
  ui::fillChamfered(box, 3.0f, ui::pal::SearchBg);
  const Texture2D* photo = cachedPhoto(admiral.pathPhoto);
  if (photo != nullptr && photo->width > 0 && photo->height > 0) {
    // Cover-crop instead of letterboxing: a leader portrait should fill its frame, and the
    // source photos have different aspect ratios.
    const float imageAspect = static_cast<float>(photo->width) / static_cast<float>(photo->height);
    const float boxAspect = box.width / box.height;
    Rectangle source{0.0f, 0.0f, static_cast<float>(photo->width),
                     static_cast<float>(photo->height)};
    if (imageAspect > boxAspect) {
      source.width = source.height * boxAspect;
      source.x = (static_cast<float>(photo->width) - source.width) * 0.5f;
    } else {
      source.height = source.width / boxAspect;
      source.y = (static_cast<float>(photo->height) - source.height) * 0.5f;
    }
    DrawTexturePro(*photo, source, box, {0.0f, 0.0f}, 0.0f, WHITE);
  } else {
    std::string initials;
    if (!admiral.name.empty()) initials.push_back(admiral.name.front());
    if (!admiral.surname.empty()) initials.push_back(admiral.surname.front());
    const int size = static_cast<int>(std::max(14.0f, box.height * 0.38f));
    const int width = MeasureText(initials.c_str(), size);
    DrawText(initials.c_str(), static_cast<int>(box.x + (box.width - width) * 0.5f),
             static_cast<int>(box.y + (box.height - size) * 0.5f), size, kMuted);
  }
  ui::outlineChamfered(box, 3.0f, kBevelLo);
}

const Texture2D* flagForOrigin(const std::string& origin) {
  static const std::unordered_map<std::string, std::string> kSuccessors = {
      {"Ex-USSR", "Russia"},
      {"Ex-East Germany", "Germany"},
      {"Ex-Yugoslavia", "Serbia"},
  };
  if (origin.empty()) return nullptr;
  const auto successor = kSuccessors.find(origin);
  const std::string& name = successor == kSuccessors.end() ? origin : successor->second;
  return cachedPhoto("flag/" + name + ".png");
}

/// Draw a flag inside a fixed box, fitted to its own aspect ratio. The flags in data/flag are
/// not all the same shape, so they are letterboxed on a dark backing instead of stretched.
void drawFlag(const Texture2D& flag, Rectangle box) {
  // Flags are icons, so they get the same enlargement as the type around them.
  box.width *= kUiIconScale;
  box.height *= kUiIconScale;
  ui::fillChamfered(box, 3.0f, ui::pal::SearchBg);
  const float scale = std::min(box.width / static_cast<float>(flag.width),
                               box.height / static_cast<float>(flag.height));
  const float width = static_cast<float>(flag.width) * scale;
  const float height = static_cast<float>(flag.height) * scale;
  DrawTexturePro(flag,
                 {0.0f, 0.0f, static_cast<float>(flag.width),
                  static_cast<float>(flag.height)},
                 {box.x + (box.width - width) * 0.5f, box.y + (box.height - height) * 0.5f,
                  width, height},
                 {0.0f, 0.0f}, 0.0f, WHITE);
  ui::outlineChamfered(box, 3.0f, kBevelLo);
}

}  // namespace

// ---------------------------------------------------------------------------
// Fleet screen
// ---------------------------------------------------------------------------


void App::drawVesselInfoModal() {
  if (infoVessel_ == nullptr) return;
  mapInputAvailable_ = false;
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Vessel& v = *infoVessel_;

  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), ui::pal::ModalShade);

  // Wide enough for the spec sheet on the left and the photograph on the right. The photo is
  // drawn inside the plate, so opening the modal no longer drops an image across the text.
  const Rectangle panel{width * 0.5f - 380.0f, height * 0.5f - 175.0f, 760.0f, 350.0f};
  raisedPanel(panel);
  const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f};
  headerStrip(header);
  label(trimTo(v.companyName, 40), header.x + 22.0f, header.y + 6.0f, 18.0f, kText,
        FontWeight::Bold);

  const float columnX = panel.x + 20.0f;
  float y = panel.y + 56.0f;
  auto row = [&](const std::string& k, const std::string& val) {
    label(k, columnX, y, 15.0f, kMuted);
    label(trimTo(val, 24), columnX + 130.0f, y, 15.0f, kText);
    y += 26.0f;
  };
  row("Ship name", v.shipName);
  row("Size", number(v.gt) + " GT");
  row("Dimensions", std::to_string(static_cast<int>(v.length)) + " x " +
                        std::to_string(static_cast<int>(v.width)) + " m");
  row("Built", std::to_string(v.builtYear));
  row("Fleet nation", v.fleetNation.empty() ? "-" : v.fleetNation);

  // A generated side profile instead of a stock photograph: it reads as a ship silhouette at
  // a glance and does not pretend every hull in the catalog looks like the same freighter.
  const Rectangle frame{panel.x + panel.width - 336.0f, panel.y + 56.0f, 316.0f, 220.0f};
  sunkenPanel(frame);
  label("SIDE PROFILE", frame.x + 10.0f, frame.y + 7.0f, 12.0f, kMuted, FontWeight::Bold);
  const char hullClass = vesselClass(v.length);
  label(hullClass == '\0' ? "?" : std::string(1, hullClass) + " CLASS",
        frame.x + frame.width - 60.0f, frame.y + 7.0f, 12.0f, kAccent, FontWeight::Bold);

  const float centerX = frame.x + frame.width * 0.5f;
  const float waterline = frame.y + frame.height * 0.72f;
  const float hullWidth =
      std::min(frame.width * 0.7f, 190.0f + static_cast<float>(v.length) * 0.6f);
  const float hullHeight = 30.0f + std::min(18.0f, static_cast<float>(v.gt) / 2600.0f);
  const Rectangle hull{centerX - hullWidth * 0.5f, waterline - hullHeight, hullWidth, hullHeight};
  ui::fillChamfered(hull, 12.0f, ui::pal::PlateLo);
  DrawTriangle({hull.x, hull.y + hullHeight}, {hull.x - 20.0f, waterline},
               {hull.x, waterline}, ui::pal::PlateLo);
  DrawLineEx({frame.x + 16.0f, waterline}, {frame.x + frame.width - 16.0f, waterline}, 1.5f,
             Fade(ui::pal::BrassHi, 0.55f));

  const Rectangle deck{centerX - hullWidth * 0.28f, hull.y - 26.0f, hullWidth * 0.46f, 28.0f};
  ui::fillChamfered(deck, 4.0f, ui::pal::Plate);
  ui::fillChamfered({deck.x + 8.0f, deck.y - 14.0f, deck.width * 0.42f, 16.0f}, 3.0f,
                    ui::pal::PlateHi);
  DrawRectangleRec({deck.x + deck.width * 0.64f, deck.y - 20.0f, 8.0f, 22.0f}, ui::pal::Brass);
  DrawRectangleRec({hull.x + hullWidth * 0.16f, hull.y + 8.0f, hullWidth * 0.68f, 2.0f},
                   Fade(ui::pal::BrassHi, 0.6f));
  for (int i = 0; i < 4; ++i) {
    DrawRectangleRec({hull.x + 14.0f + static_cast<float>(i) * 13.0f, hull.y + 12.0f, 5.0f,
                      5.0f},
                     Fade(ui::pal::Paper, 0.7f));
  }
  const std::string data = number(v.length) + " m  |  " + number(v.gt) + " GT";
  labelCentered(data, {frame.x, waterline + 8.0f, frame.width, 18.0f}, 13.0f, kMuted);

  if (button({panel.x + panel.width - 130.0f, panel.y + panel.height - 46.0f, 112.0f, 32.0f},
             "Close", true, true)) {
    infoVessel_ = nullptr;
  }
}

void App::drawFleetScreen() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Rectangle area{20.0f, kTopBar + 14.0f, width - 40.0f, height - kTopBar - kBottomBar - 28.0f};

  raisedPanel(area);
  const Rectangle header{area.x + 4.0f, area.y + 4.0f, area.width - 8.0f, 30.0f};
  headerStrip(header);
  label("FLEET REGISTER", header.x + 22.0f, header.y + 8.0f, 18.0f, kText,
        FontWeight::Bold);

  // The query lives on the app so what you type survives the frame and the filter below
  // can actually see it.
  textField(10, {area.x + 16.0f, area.y + 46.0f, 360.0f, 30.0f}, fleetQuery_,
            "Search owned, catalogue and naval fleets...");

  // A database filters before it lists: one command bar for the whole book.
  const char* const kFilters[4] = {"ALL", "OWNED", "MERCHANT", "NAVAL"};
  const int pickedFilter = segmented({area.x + 388.0f, area.y + 46.0f, 452.0f, 30.0f}, kFilters, 4,
                                     fleetFilter_, kSaltFleetFilters);
  if (pickedFilter >= 0) fleetFilter_ = pickedFilter;

  const std::vector<FleetEntry> fleet = game_.fleet();
  const std::vector<NavalVessel>& naval = catalog_.navalVessels();
  std::string summary = std::to_string(fleet.size()) + " owned  |  " +
                        std::to_string(catalog_.vessels().size()) + " in the catalog  |  " +
                        std::to_string(naval.size()) + " naval classes";
  label(summary, area.x + 16.0f, area.y + 82.0f, 13.0f, kMuted, FontWeight::SemiBold);

  // Column docket: every row answers to the same ledger headings, so a class can be read
  // across the page instead of studied one card at a time.
  const Rectangle columns{area.x + 12.0f, area.y + 102.0f, area.width - 24.0f, 18.0f};
  headerStrip(columns);
  label("VESSEL", columns.x + 52.0f, columns.y + 2.0f, 10.0f, kMuted, FontWeight::Bold);
  label("CLASS / ORIGIN", columns.x + 300.0f, columns.y + 2.0f, 10.0f, kMuted,
        FontWeight::Bold);
  label("STATUS", columns.x + columns.width - 512.0f, columns.y + 2.0f, 10.0f, kMuted,
        FontWeight::Bold);
  label("ACTION", columns.x + columns.width - 336.0f, columns.y + 2.0f, 10.0f, kMuted,
        FontWeight::Bold);

  // One scrollable list: owned vessels first, then the rest of the catalog for sale, then
  // the naval fleets. The search box filters all three.
  struct Entry {
    const Vessel* vessel = nullptr;
    const NavalVessel* naval = nullptr;
    bool owned = false;
    bool busy = false;
    const Port* destination = nullptr;
    bool header = false;
    std::string headerText;
  };
  std::vector<Entry> entries;
  entries.reserve(fleet.size() + catalog_.vessels().size() + naval.size() + 1);

  for (const FleetEntry& entry : fleet) {
    if (fleetFilter_ != 0 && fleetFilter_ != 1) continue;
    if (entry.vessel == nullptr) continue;
    if (!match(fleetQuery_,
               {entry.vessel->companyName, entry.vessel->shipName, entry.vessel->fleetNation})) {
      continue;
    }
    Entry row;
    row.vessel = entry.vessel;
    row.owned = true;
    row.busy = entry.busy;
    row.destination = entry.toPort;
    entries.push_back(row);
  }
  for (const Vessel& vessel : catalog_.vessels()) {
    if (fleetFilter_ != 0 && fleetFilter_ != 2) continue;
    if (game_.vesselOwned(vessel.id)) continue;
    if (!match(fleetQuery_, {vessel.companyName, vessel.shipName, vessel.fleetNation})) continue;
    Entry row;
    row.vessel = &vessel;
    entries.push_back(row);
  }

  std::vector<Entry> navalRows;
  navalRows.reserve(naval.size());
  for (const NavalVessel& vessel : naval) {
    if (fleetFilter_ != 0 && fleetFilter_ != 3) continue;
    if (!match(fleetQuery_, {vessel.shipName, vessel.type, vessel.origin, vessel.manufacturer,
                             vessel.navies})) {
      continue;
    }
    Entry row;
    row.naval = &vessel;
    navalRows.push_back(row);
  }
  if (!navalRows.empty()) {
    Entry header;
    header.header = true;
    header.headerText = "NAVAL FLEETS  -  " + std::to_string(navalRows.size()) + " classes";
    entries.push_back(header);
    entries.insert(entries.end(), navalRows.begin(), navalRows.end());
  }

  const Rectangle list{area.x + 12.0f, area.y + 126.0f, area.width - 24.0f,
                       area.height - 138.0f};
  sunkenPanel(list);
  const float itemHeight = 66.0f;
  const float total = static_cast<float>(entries.size()) * itemHeight;

  const bool hovered = CheckCollisionPointRec(GetMousePosition(), list);
  if (hovered) {
    fleetScroll_ -= GetMouseWheelMove() * 60.0f;
    fleetScroll_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), fleetScroll_));
  }

  BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                   static_cast<int>(list.height));

  int firstVisible = static_cast<int>(fleetScroll_ / itemHeight);
  int lastVisible = std::min(static_cast<int>(entries.size()) - 1,
                             firstVisible + static_cast<int>(list.height / itemHeight) + 2);

  for (int index = std::max(0, firstVisible); index <= lastVisible; ++index) {
    const Entry& entry = entries[static_cast<size_t>(index)];
    const float y = list.y + index * itemHeight - fleetScroll_;
    const Rectangle row{list.x, y, list.width, itemHeight - 4.0f};

    if (entry.header) {
      headerStrip({row.x, row.y + 8.0f, row.width, row.height - 16.0f});
      label(entry.headerText, row.x + 12.0f, row.y + 16.0f, 16.0f, kAccent, FontWeight::Bold);
      continue;
    }

    const bool rowHovered = CheckCollisionPointRec(GetMousePosition(), row);
    if (entry.naval != nullptr) {
      const NavalVessel& vessel = *entry.naval;
      ui::listRow(row, false, rowHovered);

      const Texture2D* flag = flagForOrigin(vessel.origin);
      const float textX = row.x + (flag != nullptr ? 50.0f : 12.0f);
      if (flag != nullptr) drawFlag(*flag, {row.x + 12.0f, row.y + 8.0f, 30.0f, 20.0f});


      label(trimTo(vessel.shipName, flag != nullptr ? 36 : 40), textX, row.y + 6.0f, 18.0f,
            kText);

      std::ostringstream navalMeta;
      navalMeta << (vessel.type.empty() ? "-" : vessel.type) << "  |  "
                << (vessel.origin.empty() ? "-" : vessel.origin) << "  |  "
                << (vessel.displacement.empty() ? "-" : vessel.displacement) << "  |  "
                << (vessel.maxSpeed.empty() ? "-" : vessel.maxSpeed) << "  |  commissioned "
                << (vessel.commissioned.empty() ? "-" : vessel.commissioned);
      label(trimTo(navalMeta.str(), flag != nullptr ? 92 : 96), textX, row.y + 30.0f, 14.0f,
            kMuted);
      label(trimTo(vessel.navies.empty() ? "No recorded operator" : vessel.navies, 44),
            row.x + row.width - 512.0f, row.y + 8.0f, 14.0f, kBlue);
      label("CATALOGUE CLASS", row.x + row.width - 336.0f, row.y + 8.0f, 12.0f, kMuted,
            FontWeight::Bold);
      label("Build at a shipyard", row.x + row.width - 336.0f, row.y + 28.0f, 11.0f, kMuted);
      continue;
    }

    const char vesselClassChar = vesselClass(entry.vessel->length);
    const double price = hullPrice(entry.vessel->gt);

    ui::listRow(row, entry.owned, rowHovered);

    // Ensign of the vessel's fleet nation, in the same lead-in slot the naval rows use.
    const Texture2D* flag = flagForOrigin(entry.vessel->fleetNation);
    if (flag != nullptr) {
      drawFlag(*flag, {row.x + 12.0f, row.y + (row.height - 20.0f) * 0.5f, 30.0f, 20.0f});
    }
    const float textX = row.x + (flag != nullptr ? 52.0f : 12.0f);
    label(trimTo(entry.vessel->companyName, 34), textX, row.y + 6.0f, 18.0f,
          entry.owned ? kGreen : kText);
    std::ostringstream meta;
    meta << entry.vessel->shipName << "  |  " << (vesselClassChar == '\0' ? '?' : vesselClassChar)
         << " class  |  " << number(entry.vessel->gt) << " GT  |  " << static_cast<int>(entry.vessel->length)
         << " x " << static_cast<int>(entry.vessel->width) << " m  |  " << entry.vessel->builtYear
         << "  |  " << (entry.vessel->fleetNation.empty() ? "-" : entry.vessel->fleetNation);
    label(trimTo(meta.str(), 90), textX, row.y + 32.0f, 13.0f, kMuted);

  if (button({row.x + row.width - 336.0f, row.y + 14.0f, 156.0f, 34.0f}, "Vessel info", true)) {
    infoVessel_ = entry.vessel;
    animRestart(kAnimVesselCard);
  }

    if (entry.owned) {
      const std::string status =
          entry.busy ? "At sea -> " + (entry.destination ? entry.destination->name : "?")
                     : "Ready to sail";
      label(status, row.x + row.width - 512.0f, row.y + 22.0f, 14.0f,
            entry.busy ? kGold : kGreen, FontWeight::Bold);
    } else {
      const bool affordable = game_.money() >= price;
      if (button({row.x + row.width - 172.0f, row.y + 14.0f, 156.0f, 34.0f},
                 "Buy  " + moneyText(price), affordable, true)) {
        std::string error;
        if (game_.buildVessel(entry.vessel->id, error)) {
          showToast("Bought " + entry.vessel->companyName, kToastGood);
        } else {
          showToast(error, kToastAlarm);
        }
      }
    }
  }

  EndScissorMode();
}

// ---------------------------------------------------------------------------
// Fleet Command / Admiralty
// ---------------------------------------------------------------------------
void App::drawFleetCommandScreen() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const Rectangle area{20.0f, kTopBar + 14.0f, width - 40.0f,
                       height - kTopBar - kBottomBar - 28.0f};

  raisedPanel(area);
  const Rectangle header{area.x + 4.0f, area.y + 4.0f, area.width - 8.0f, 30.0f};
  headerStrip(header);
  label("FLEET COMMAND  -  ADMIRALTY", header.x + 22.0f, header.y + 8.0f, 18.0f, kText,
        FontWeight::Bold);

  const FleetLimits limits = game_.fleetLimits();
  const float tabY = area.y + 42.0f;
  const char* const kTabs[2] = {"FLEETS", "ADMIRALTY"};
  // One command bar for both desks: the tab pair reads as one instrument with a brass
  // marker gliding beneath the desk in view.
  const int chosenTab =
      segmented({area.x + 16.0f, tabY, 260.0f, 28.0f}, kTabs, 2, fleetCommandTab_,
                kSaltFleetTabs);
  if (chosenTab >= 0) fleetCommandTab_ = chosenTab;

  const std::string summary =
      "FLEETS " + std::to_string(game_.fleets().size()) + "/" + std::to_string(limits.maxFleets) +
      "   |   SHIPS PER FLEET " + std::to_string(limits.maxShipsPerFleet) +
      "   |   ADMIRALS " + std::to_string(game_.hiredAdmiralCount()) + "/" +
      std::to_string(limits.maxAdmirals);
  const float summaryWidth = measureText(summary, 14.0f, FontWeight::SemiBold).x;
  label(summary, area.x + area.width - 18.0f - summaryWidth, tabY + 6.0f, 14.0f, kMuted,
        FontWeight::SemiBold);

  // Keep the selection pointing at a fleet that still exists. A fleet can be disbanded from
  // this screen, which would otherwise leave the detail panel reading a stale id.
  if (game_.fleetById(fleetCommandSelected_) == nullptr && !game_.fleets().empty()) {
    fleetCommandSelected_ = game_.fleets().front().id;
    fleetCommandRenameFor_ = 0;
  }
  if (game_.fleetById(admiralAssignTarget_) == nullptr && !game_.fleets().empty()) {
    admiralAssignTarget_ = game_.fleets().front().id;
  }

  auto fleetStatus = [](const FleetRecap& recap) {
    if (recap.shipCount == 0) return std::string("EMPTY");
    if (recap.sunk == recap.shipCount) return std::string("WRECKED");
    if (recap.engaged > 0) return std::string("IN COMBAT");
    if (recap.atSea > 0) return std::string("AT SEA");
    if (recap.damaged > 0) return std::string("DAMAGED");
    if (recap.docked > 0) return std::string("IN PORT");
    return std::string("READY");
  };
  auto fleetStatusColor = [](const FleetRecap& recap) {
    if (recap.shipCount == 0 || recap.sunk == recap.shipCount) return kRed;
    if (recap.engaged > 0) return kRed;
    if (recap.atSea > 0 || recap.damaged > 0) return kGold;
    return kGreen;
  };

  const std::vector<FleetRecap> recaps = game_.fleetRecaps();
  auto recapFor = [&](int fleetId) -> const FleetRecap* {
    for (const FleetRecap& recap : recaps) {
      if (recap.fleetId == fleetId) return &recap;
    }
    return nullptr;
  };

  const float contentY = area.y + 80.0f;
  const float contentHeight = area.height - 96.0f;

  if (fleetCommandTab_ == 0) {
    // --- Left column: raise a fleet and list every fleet ---------------------
    const float leftWidth = 402.0f;
    const Rectangle left{area.x + 14.0f, contentY, leftWidth, contentHeight};
    const Rectangle right{left.x + left.width + 12.0f, contentY,
                          area.width - left.width - 40.0f, contentHeight};

    sunkenPanel(left);
    textField(20, {left.x + 12.0f, left.y + 12.0f, 240.0f, 30.0f}, fleetCommandNewName_,
              "New fleet name...");
    if (button({left.x + 260.0f, left.y + 12.0f, 128.0f, 30.0f}, "Raise Fleet",
               static_cast<int>(game_.fleets().size()) < limits.maxFleets, true)) {
      std::string error;
      if (game_.createFleet(fleetCommandNewName_, error)) {
        fleetCommandNewName_.clear();
        fleetCommandSelected_ = game_.fleets().back().id;
        fleetCommandRenameFor_ = 0;
        admiralAssignTarget_ = fleetCommandSelected_;
        showToast("Fleet raised: " + game_.fleets().back().name);
      } else {
        showToast(error, kToastAlarm);
      }
    }

    const Rectangle list{left.x + 8.0f, left.y + 50.0f, left.width - 16.0f,
                         left.height - 58.0f};
    const float cardHeight = 96.0f;
    const float total = static_cast<float>(recaps.size()) * cardHeight;
    const float viewHeight = list.height;
    if (CheckCollisionPointRec(GetMousePosition(), list)) {
      fleetCommandListScroll_ -= GetMouseWheelMove() * 60.0f;
      fleetCommandListScroll_ =
          std::max(0.0f, std::min(std::max(0.0f, total - viewHeight), fleetCommandListScroll_));
    }

    BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y),
                     static_cast<int>(list.width), static_cast<int>(list.height));
    if (recaps.empty()) {
      label("No fleets raised. Name one above and press Raise Fleet.", list.x + 10.0f,
            list.y + 14.0f, 15.0f, kMuted);
    }
    for (size_t index = 0; index < recaps.size(); ++index) {
      const FleetRecap& recap = recaps[index];
      const float y = list.y + static_cast<float>(index) * cardHeight - fleetCommandListScroll_;
      if (y + cardHeight < list.y - 4.0f || y > list.y + list.height + 4.0f) continue;
      const Rectangle card{list.x + 2.0f, y + 4.0f, list.width - 8.0f, cardHeight - 8.0f};
      const bool selected = recap.fleetId == fleetCommandSelected_;
      const bool cardHovered = CheckCollisionPointRec(GetMousePosition(), card);
      ui::listRow(card, selected, cardHovered);

      const Admiral* admiral = game_.admiralById(recap.admiralId);
      const float textX = card.x + 72.0f;
      if (admiral != nullptr) {
        drawAdmiralPortrait(*admiral, {card.x + 8.0f, card.y + 8.0f, 56.0f, 56.0f});
      } else {
        const Rectangle emptyPortrait{card.x + 8.0f, card.y + 8.0f, 56.0f, 56.0f};
        sunkenPanel(emptyPortrait);
        label("NO ADM", emptyPortrait.x + 8.0f, emptyPortrait.y + 20.0f, 10.0f, kMuted,
              FontWeight::SemiBold);
      }
      label(trimTo(recap.name, 30), textX, card.y + 8.0f, 18.0f, selected ? kText : kSteel,
            FontWeight::Bold);
      const std::string status = fleetStatus(recap);
      const float statusWidth = measureText(status, 12.0f, FontWeight::Bold).x;
      label(status, card.x + card.width - 12.0f - statusWidth, card.y + 11.0f, 12.0f,
            fleetStatusColor(recap), FontWeight::Bold);

      const std::string admiralText =
          admiral != nullptr ? "ADM " + trimTo(admiral->fullName(), 26) : "No admiral embarked";
      label(admiralText, textX, card.y + 32.0f, 13.0f, admiral != nullptr ? kGold : kMuted,
            FontWeight::SemiBold);
      const std::string ships = std::to_string(recap.shipCount) + "/" +
                                std::to_string(recap.capacity) + " ships   PWR " +
                                number(recap.power);
      label(ships, textX, card.y + 52.0f, 13.0f, kMuted);
      healthBar({card.x + 12.0f, card.y + card.height - 17.0f, card.width - 24.0f, 5.0f},
                recap.maxHealth > 0.0f ? recap.health / recap.maxHealth : 0.0f);

      if (CheckCollisionPointRec(GetMousePosition(), card) &&
          IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        fleetCommandSelected_ = recap.fleetId;
        fleetCommandRenameFor_ = 0;
        clickConsumed_ = true;
      }
    }
    EndScissorMode();

    // --- Right column: the selected fleet's detail --------------------------
    sunkenPanel(right);
    const Fleet* fleet = game_.fleetById(fleetCommandSelected_);
    const FleetRecap* recap = fleet != nullptr ? recapFor(fleet->id) : nullptr;
    if (fleet == nullptr || recap == nullptr) {
      label("Select a fleet on the left to inspect and manage it.", right.x + 16.0f,
            right.y + 18.0f, 16.0f, kMuted);
      return;
    }

    const Admiral* admiral = game_.admiralById(fleet->admiralId);
    label(trimTo(fleet->name, 42), right.x + 16.0f, right.y + 12.0f, 20.0f, kText,
          FontWeight::Bold);
    const std::string status = fleetStatus(*recap);
    const float statusWidth = measureText(status, 13.0f, FontWeight::Bold).x;
    label(status, right.x + right.width - 16.0f - statusWidth, right.y + 16.0f, 13.0f,
          fleetStatusColor(*recap), FontWeight::Bold);
    const std::string stats =
        std::to_string(recap->shipCount) + "/" + std::to_string(recap->capacity) +
        " ships   |   HP " + number(recap->health) + "/" + number(recap->maxHealth) +
        "   |   PWR " + number(recap->power) +
        (admiral != nullptr ? "   |   " + admiral->fullName() + " +" +
                                  std::to_string(static_cast<int>(admiral->bonus() * 100.0f)) +
                                  "% " + lower(admiralBuffLabel(admiral->buffKind()))
                            : "   |   no admiral");
    label(trimTo(stats, 118), right.x + 16.0f, right.y + 40.0f, 13.0f, kMuted);
    healthBar({right.x + 16.0f, right.y + 60.0f, right.width - 32.0f, 5.0f},
              recap->maxHealth > 0.0f ? recap->health / recap->maxHealth : 0.0f);

    if (fleetCommandRenameFor_ != fleet->id) {
      fleetCommandRename_ = fleet->name;
      fleetCommandRenameFor_ = fleet->id;
    }
    textField(21, {right.x + 16.0f, right.y + 74.0f, 250.0f, 28.0f}, fleetCommandRename_,
              "Fleet name");
    if (button({right.x + 274.0f, right.y + 74.0f, 96.0f, 28.0f}, "Rename", true)) {
      std::string error;
      if (game_.renameFleet(fleet->id, fleetCommandRename_, error)) {
        showToast("Fleet renamed.");
      } else {
        showToast(error, kToastAlarm);
      }
    }
    if (button({right.x + 378.0f, right.y + 74.0f, 112.0f, 28.0f}, "Disband", true)) {
      std::string error;
      if (game_.disbandFleet(fleet->id, error)) {
        showToast("Fleet disbanded; its ships are independent again.");
        fleetCommandSelected_ = 0;
        fleetCommandRenameFor_ = 0;
        return;
      }
      showToast(error, kToastAlarm);
    }

    // Admiral slot. Direct assignment and deassignment live here, next to the fleet they
    // affect, while the Admiralty tab handles engagement and the full roster.
    const Rectangle admiralBox{right.x + 16.0f, right.y + 110.0f, right.width - 32.0f, 96.0f};
    sunkenPanel(admiralBox);
    label("FLAG OFFICER", admiralBox.x + 10.0f, admiralBox.y + 6.0f, 12.0f, kMuted,
          FontWeight::SemiBold);
    if (admiral != nullptr) {
      drawAdmiralPortrait(*admiral, {admiralBox.x + 8.0f, admiralBox.y + 20.0f, 68.0f, 68.0f});
      const float flagX = admiralBox.x + 86.0f;
      label(trimTo(admiral->fullName(), 30), flagX, admiralBox.y + 20.0f, 18.0f, kGold,
            FontWeight::Bold);
      label("Level " + std::to_string(admiral->level) + "   " +
                admiralBuffLabel(admiral->buffKind()) + " +" +
                std::to_string(static_cast<int>(admiral->bonus() * 100.0f)) + "%",
            flagX, admiralBox.y + 44.0f, 13.0f, kText);
      label(trimTo(admiral->generalDescription, 88), flagX, admiralBox.y + 64.0f, 12.0f, kMuted);
      if (button({admiralBox.x + admiralBox.width - 118.0f, admiralBox.y + 22.0f, 104.0f, 28.0f},
                 "Dismiss", true)) {
        std::string error;
        if (game_.dismissAdmiralFromFleet(fleet->id, error)) {
          showToast(admiral->fullName() + " released from command.");
        } else {
          showToast(error, kToastAlarm);
        }
      }
    } else {
      label("No admiral embarked. Recruit an officer to lead this fleet.",
            admiralBox.x + 10.0f, admiralBox.y + 20.0f, 14.0f, kText);
      const bool admiralSlotFree =
          game_.hiredAdmiralCount() < game_.fleetLimits().maxAdmirals;
      float buttonX = admiralBox.x + 10.0f;
      int offered = 0;
      for (const Admiral& candidate : game_.admirals()) {
        if (candidate.fleetId != 0) continue;
        const bool recruit = !candidate.hired;
        const bool enabled =
            recruit ? admiralSlotFree && game_.money() >= static_cast<double>(candidate.buyCost)
                    : true;
        if (button({buttonX, admiralBox.y + 46.0f, 152.0f, 28.0f},
                   (recruit ? "Recruit " : "Assign ") + candidate.surname, enabled,
                   recruit)) {
          std::string error;
          const bool ok = recruit
                              ? game_.recruitAdmiralToFleet(candidate.id, fleet->id, error)
                              : game_.assignAdmiralToFleet(candidate.id, fleet->id, error);
          if (ok) {
            showToast(candidate.fullName() + " takes command of " + fleet->name + ".");
          } else {
            showToast(error, kToastAlarm);
          }
        }
        buttonX += 158.0f;
        ++offered;
        if (offered >= 5) break;
      }
      if (offered == 0) {
        label("No officer is free to take command. Release or recruit one in the Admiralty tab.",
              admiralBox.x + 10.0f, admiralBox.y + 50.0f, 12.0f, kMuted);
      } else {
        label("Engagement fee 500.  Recruiting posts the officer straight to this fleet.",
              admiralBox.x + 10.0f, admiralBox.y + 78.0f, 11.0f, kMuted);
      }
    }

    // Two lists side by side: ships already in the fleet, and every independent hull that
    // could join it. Both scroll independently, so a large navy never pushes the admiral block
    // off the panel.
    const float listsY = admiralBox.y + admiralBox.height + 10.0f;
    const float listsHeight = right.y + right.height - listsY - 10.0f;
    const float columnWidth = (right.width - 42.0f) * 0.5f;
    const Rectangle memberList{right.x + 16.0f, listsY, columnWidth, listsHeight};
    const Rectangle availableList{memberList.x + columnWidth + 10.0f, listsY, columnWidth,
                                 listsHeight};

    auto drawShipList = [&](const Rectangle& box, const std::string& title,
                            const std::vector<int>& ids, bool members) {
      sunkenPanel(box);
      label(title + "  -  " + std::to_string(ids.size()), box.x + 10.0f, box.y + 5.0f, 12.0f,
            kMuted, FontWeight::SemiBold);
      const Rectangle rows{box.x + 2.0f, box.y + 24.0f, box.width - 4.0f, box.height - 28.0f};
      float& scroll = members ? fleetCommandMemberScroll_ : fleetCommandAvailableScroll_;
      const float rowHeight = 40.0f;
      const float totalRows = static_cast<float>(ids.size()) * rowHeight;
      if (CheckCollisionPointRec(GetMousePosition(), rows)) {
        scroll -= GetMouseWheelMove() * 50.0f;
        scroll = std::max(0.0f, std::min(std::max(0.0f, totalRows - rows.height), scroll));
      }
      BeginScissorMode(static_cast<int>(rows.x), static_cast<int>(rows.y),
                       static_cast<int>(rows.width), static_cast<int>(rows.height));
      if (ids.empty()) {
        label(members ? "No ships assigned yet." : "No independent ships available.",
              rows.x + 8.0f, rows.y + 8.0f, 13.0f, kMuted);
      }
      for (size_t index = 0; index < ids.size(); ++index) {
        const NavalUnit* unit = game_.navalUnitById(ids[index]);
        if (unit == nullptr) continue;
        const float y = rows.y + static_cast<float>(index) * rowHeight - scroll;
        if (y + rowHeight < rows.y - 2.0f || y > rows.y + rows.height + 2.0f) continue;
        const Rectangle row{rows.x + 2.0f, y + 2.0f, rows.width - 6.0f, rowHeight - 4.0f};
        ui::listRow(row, false, CheckCollisionPointRec(GetMousePosition(), row));
        const NavalVessel* klass = catalog_.navalVesselById(unit->classId);
        const Texture2D* flag = klass != nullptr ? flagForOrigin(klass->origin) : nullptr;
        if (flag != nullptr) drawFlag(*flag, {row.x + 6.0f, row.y + 9.0f, 24.0f, 16.0f});
        const float rowTextX = row.x + (flag != nullptr ? 38.0f : 8.0f);
        label(trimTo(unit->className, 28), rowTextX, row.y + 4.0f, 15.0f,
              unit->sunk() ? kRed : kText, FontWeight::SemiBold);
        const std::string meta = "HP " + number(unit->health) + "/" + number(unit->maxHealth) +
                                 (klass != nullptr ? "   PWR " + number(klass->totalPower()) : "") +
                                 "   #" + std::to_string(unit->id);
        label(meta, rowTextX, row.y + 22.0f, 12.0f, unit->sunk() ? kRed : kMuted);
        if (button({row.x + row.width - 78.0f, row.y + 6.0f, 68.0f, 24.0f},
                   members ? "Remove" : "Add", !unit->sunk())) {
          std::string error;
          const bool ok = members ? game_.removeUnitFromFleet(unit->id, error)
                                  : game_.assignUnitToFleet(unit->id, fleet->id, error);
          showToast(ok ? (members ? "Ship detached from " + fleet->name + "."
                                 : "Ship joined " + fleet->name + ".")
                       : error);
        }
      }
      EndScissorMode();
    };

    std::vector<int> memberIds;
    for (const int id : fleet->unitIds) {
      const NavalUnit* member = game_.navalUnitById(id);
      if (member != nullptr && !member->sunk()) memberIds.push_back(id);
    }

    //all units
    std::vector<int> availableIds;
    for (const NavalUnit& unit : game_.navalUnits()) {
      if (unit.sunk()) continue;
      if (game_.fleetForUnit(unit.id) != nullptr) continue;
      availableIds.push_back(unit.id);
    }
    drawShipList(memberList, "SHIPS IN FLEET", memberIds, true);
    drawShipList(availableList, "INDEPENDENT SHIPS", availableIds, false);
    return;
  }

  // --- Admiralty tab: engage officers and post them to a fleet ----------------
  const Rectangle roster{area.x + 14.0f, contentY, area.width - 28.0f, contentHeight};
  sunkenPanel(roster);
  label("Recruit / assign to", roster.x + 12.0f, roster.y + 12.0f, 13.0f, kMuted,
        FontWeight::SemiBold);
  float targetX = roster.x + 132.0f;
  for (const Fleet& fleet : game_.fleets()) {
    const bool active = fleet.id == admiralAssignTarget_;
    if (button({targetX, roster.y + 8.0f, 142.0f, 28.0f}, trimTo(fleet.name, 18), true, active)) {
      admiralAssignTarget_ = fleet.id;
    }
    targetX += 148.0f;
    if (targetX > roster.x + roster.width - 160.0f) break;
  }
  if (game_.fleets().empty()) {
    label("Raise a fleet in the Fleets tab before posting an admiral.", targetX,
          roster.y + 13.0f, 13.0f, kRed);
  }

  const Fleet* targetFleet = game_.fleetById(admiralAssignTarget_);
  const float gridTop = roster.y + 48.0f;
  const float cardGap = 12.0f;
  const float cardWidth = (roster.width - 36.0f - cardGap) * 0.5f;
  const float cardHeight = 196.0f;
  const int columns = 2;
  const std::vector<Admiral>& admirals = game_.admirals();
  const float total = static_cast<float>((admirals.size() + 1) / 2) * (cardHeight + cardGap);
  if (CheckCollisionPointRec(GetMousePosition(), roster)) {
    admiraltyScroll_ -= GetMouseWheelMove() * 60.0f;
    admiraltyScroll_ =
        std::max(0.0f, std::min(std::max(0.0f, total - (roster.height - 56.0f)),
                                admiraltyScroll_));
  }

  BeginScissorMode(static_cast<int>(roster.x + 2.0f), static_cast<int>(gridTop),
                   static_cast<int>(roster.width - 4.0f),
                   static_cast<int>(roster.height - 54.0f));
  for (size_t index = 0; index < admirals.size(); ++index) {
    const Admiral& admiral = admirals[index];
    const int col = static_cast<int>(index) % columns;
    const int row = static_cast<int>(index) / columns;
    const Rectangle card{roster.x + 12.0f + static_cast<float>(col) * (cardWidth + cardGap),
                         gridTop + static_cast<float>(row) * (cardHeight + cardGap) -
                             admiraltyScroll_,
                         cardWidth, cardHeight};
    if (card.y + card.height < gridTop - 4.0f || card.y > roster.y + roster.height + 4.0f) {
      continue;
    }
    ui::listRow(card, admiral.fleetId != 0,
                CheckCollisionPointRec(GetMousePosition(), card));
    drawAdmiralPortrait(admiral, {card.x + 12.0f, card.y + 20.0f, 78.0f, 78.0f});
    // The officer's ensign sits under the portrait, so the roster reads by nation as well as
    // by face; flags and portraits share one column instead of fighting for the name line.
    const Texture2D* admiralFlag = flagForOrigin(admiral.nationality);
    if (admiralFlag != nullptr) {
      drawFlag(*admiralFlag, {card.x + 12.0f, card.y + 102.0f, 34.0f, 22.0f});
    }
    const float textX = card.x + 102.0f;
    label(trimTo(admiral.fullName(), 30), textX, card.y + 8.0f, 19.0f, kText,
          FontWeight::Bold);
    const std::string standing =
        !admiral.hired ? "NOT ENGAGED"
                       : admiral.fleetId != 0
                             ? "COMMANDS " + std::string(
                                   game_.fleetById(admiral.fleetId) != nullptr
                                       ? game_.fleetById(admiral.fleetId)->name
                                       : "A FLEET")
                             : "AWAITING COMMAND";
    const Color standingColor = !admiral.hired ? kMuted : (admiral.fleetId != 0 ? kGold : kGreen);
    const float standingWidth = measureText(standing, 12.0f, FontWeight::Bold).x;
    label(standing, card.x + card.width - 12.0f - standingWidth, card.y + 11.0f, 12.0f,
          standingColor, FontWeight::Bold);

    const std::string meta = trimTo(admiral.nationality, 18) + "   |   Level " +
                             std::to_string(admiral.level) + "   |   " +
                             admiralBuffLabel(admiral.buffKind()) + " +" +
                             std::to_string(static_cast<int>(admiral.bonus() * 100.0f)) + "%";
    label(meta, textX, card.y + 31.0f, 13.0f, kSteel, FontWeight::SemiBold);
    label(trimTo(admiral.descriptionBuff, 72), textX, card.y + 50.0f, 12.0f, kMuted);

    const std::vector<std::string> bio = wrapText(admiral.generalDescription, 12.0f,
                                                  card.width - 116.0f);
    for (size_t line = 0; line < bio.size() && line < 2; ++line) {
      label(trimTo(bio[line], 90), textX, card.y + 68.0f + 14.0f * static_cast<float>(line),
            12.0f, kText);
    }
    label("Engagement fee " + moneyText(static_cast<double>(admiral.buyCost)),
          textX, card.y + 100.0f, 12.0f, kMuted);

    if (!admiral.hired) {
      const bool canRecruit = targetFleet != nullptr &&
                              game_.hiredAdmiralCount() < game_.fleetLimits().maxAdmirals &&
                              game_.money() >= static_cast<double>(admiral.buyCost);
      if (button({card.x + 12.0f, card.y + card.height - 44.0f, 220.0f, 30.0f},
                 targetFleet != nullptr
                     ? "Recruit to " + trimTo(targetFleet->name, 16)
                     : "Select a fleet first",
                 canRecruit, true)) {
        std::string error;
        if (game_.recruitAdmiralToFleet(admiral.id, targetFleet->id, error)) {
          showToast(admiral.fullName() + " takes command of " + targetFleet->name + ".");
        } else {
          showToast(error, kToastAlarm);
        }
      }
    } else if (admiral.fleetId != 0) {
      if (button({card.x + 12.0f, card.y + card.height - 44.0f, 132.0f, 30.0f},
                 "Dismiss", true)) {
        std::string error;
        if (game_.dismissAdmiralFromFleet(admiral.fleetId, error)) {
          showToast(admiral.fullName() + " released from command.");
        } else {
          showToast(error, kToastAlarm);
        }
      }
      if (targetFleet != nullptr && targetFleet->id != admiral.fleetId &&
          button({card.x + 152.0f, card.y + card.height - 44.0f, 152.0f, 30.0f},
                 "Move to " + trimTo(targetFleet->name, 11), true)) {
        std::string error;
        if (game_.assignAdmiralToFleet(admiral.id, targetFleet->id, error)) {
          showToast(admiral.fullName() + " takes command of " + targetFleet->name + ".");
        } else {
          showToast(error, kToastAlarm);
        }
      }
    } else {
      if (button({card.x + 12.0f, card.y + card.height - 44.0f, 210.0f, 30.0f},
                 targetFleet != nullptr ? "Assign to " + trimTo(targetFleet->name, 20)
                                        : "Select a fleet first",
                 targetFleet != nullptr, true)) {
        std::string error;
        if (game_.assignAdmiralToFleet(admiral.id, targetFleet->id, error)) {
          showToast(admiral.fullName() + " takes command of " + targetFleet->name + ".");
        } else {
          showToast(error, kToastAlarm);
        }
      }
      if (button({card.x + 232.0f, card.y + card.height - 44.0f, 108.0f, 30.0f}, "Release",
                 true)) {
        std::string error;
        if (game_.releaseAdmiral(admiral.id, error)) {
          showToast(admiral.fullName() + " leaves the admiralty; the slot is free.");
        } else {
          showToast(error, kToastAlarm);
        }
      }
    }
  }
  EndScissorMode();
}

// ---------------------------------------------------------------------------
// Research screen
// ---------------------------------------------------------------------------

void App::drawResearchScreen() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());

  const std::vector<Technology>& table = technologies();
  const Research& levels = game_.researchLevels();
  const int count = static_cast<int>(table.size());

  // --- Layered dependency graph ---------------------------------------------
  // A technology sits one column to the right of its deepest parent. The rows inside a
  // column are ordered by barycentre sweeps, which pulls each node toward its parents and
  // children and keeps most links from crossing. The graph is fitted to the viewport on
  // entry, so no branch is born offscreen.
  std::unordered_map<std::string, int> indexOf;
  for (int i = 0; i < count; ++i) indexOf[table[i].id] = i;

  std::vector<std::vector<int>> parents(static_cast<size_t>(count));
  std::vector<std::vector<int>> children(static_cast<size_t>(count));
  for (int i = 0; i < count; ++i) {
    for (const std::string& parentId : table[i].parentTechRequired) {
      const auto found = indexOf.find(parentId);
      if (found == indexOf.end()) continue;
      parents[static_cast<size_t>(i)].push_back(found->second);
      children[static_cast<size_t>(found->second)].push_back(i);
    }
  }

  std::vector<int> depth(static_cast<size_t>(count), 0);
  for (int pass = 0; pass < count; ++pass) {
    bool changed = false;
    for (int i = 0; i < count; ++i) {
      for (const int parent : parents[static_cast<size_t>(i)]) {
        const int candidate = depth[static_cast<size_t>(parent)] + 1;
        if (candidate > depth[static_cast<size_t>(i)]) {
          depth[static_cast<size_t>(i)] = candidate;
          changed = true;
        }
      }
    }
    if (!changed) break;
  }

  const int maxDepth = count > 0 ? *std::max_element(depth.begin(), depth.end()) : 0;
  std::vector<std::vector<int>> columns(static_cast<size_t>(maxDepth + 1));
  for (int i = 0; i < count; ++i) {
    columns[static_cast<size_t>(depth[static_cast<size_t>(i)])].push_back(i);
  }
  for (auto& column : columns) std::stable_sort(column.begin(), column.end());
  size_t maxRows = 1;
  for (const auto& column : columns) maxRows = std::max(maxRows, column.size());

  // Barycentre ordering: a forward sweep sorts each column by the average row of its
  // parents, a backward sweep by the average row of its children. Repeating both a few
  // times is the cheap Sugiyama recipe for a readable tree.
  std::vector<int> rowOf(static_cast<size_t>(count), 0);
  for (const auto& column : columns) {
    for (size_t row = 0; row < column.size(); ++row) {
      rowOf[static_cast<size_t>(column[row])] = static_cast<int>(row);
    }
  }

  auto orderColumn = [&](size_t columnIndex, bool byParents) {
    std::vector<int>& column = columns[columnIndex];
    std::vector<std::pair<double, int>> order;
    order.reserve(column.size());
    for (const int node : column) {
      const std::vector<int>& neighbours =
          byParents ? parents[static_cast<size_t>(node)] : children[static_cast<size_t>(node)];
      double sum = 0.0;
      int seen = 0;
      for (const int neighbour : neighbours) {
        sum += rowOf[static_cast<size_t>(neighbour)];
        ++seen;
      }
      const double barycentre = seen > 0 ? sum / seen : rowOf[static_cast<size_t>(node)];
      order.push_back({barycentre, node});
    }
    std::stable_sort(order.begin(), order.end(), [&](const auto& a, const auto& b) {
      if (a.first != b.first) return a.first < b.first;
      return rowOf[static_cast<size_t>(a.second)] < rowOf[static_cast<size_t>(b.second)];
    });
    for (size_t row = 0; row < order.size(); ++row) {
      column[row] = order[row].second;
      rowOf[static_cast<size_t>(order[row].second)] = static_cast<int>(row);
    }
  };

  for (int pass = 0; pass < 6; ++pass) {
    for (size_t column = 1; column < columns.size(); ++column) orderColumn(column, true);
    for (int column = static_cast<int>(columns.size()) - 2; column >= 0; --column) {
      orderColumn(static_cast<size_t>(column), false);
    }
  }

  constexpr float kNodeW = 140.0f;
  constexpr float kNodeH = 72.0f;
  constexpr float kColGap = 36.0f;
  constexpr float kRowGap = 18.0f;
  constexpr float kWorldPad = 16.0f;
  const float colStep = kNodeW + kColGap;
  const float rowStep = kNodeH + kRowGap;

  std::vector<Rectangle> nodes(static_cast<size_t>(count));
  for (size_t col = 0; col < columns.size(); ++col) {
    const float columnHeight = columns[col].size() * rowStep;
    const float top = (maxRows * rowStep - columnHeight) * 0.5f;
    for (size_t row = 0; row < columns[col].size(); ++row) {
      nodes[static_cast<size_t>(columns[col][row])] = {
          kWorldPad + static_cast<float>(col) * colStep,
          kWorldPad + top + static_cast<float>(row) * rowStep, kNodeW, kNodeH};
    }
  }
  const float worldW =
      kWorldPad * 2.0f +
      (columns.empty() ? 0.0f : static_cast<float>(columns.size() - 1) * colStep) + kNodeW;
  const float worldH =
      kWorldPad * 2.0f + (maxRows > 0 ? static_cast<float>(maxRows - 1) * rowStep : 0.0f) +
      kNodeH;
  const Rectangle world{0.0f, 0.0f, worldW, worldH};

  // --- Viewport and the side detail panel ----------------------------------
  const float detailWidth = std::min(360.0f, width * 0.32f);
  const Rectangle view{0.0f, kTopBar, width - detailWidth, height - kTopBar - kBottomBar};
  const Rectangle detail{width - detailWidth, kTopBar, detailWidth,
                         height - kTopBar - kBottomBar};

  if (researchNeedsCenter_) {
    constexpr float kFitMargin = 12.0f;
    const float fitX =
        world.width > 0.0f ? (view.width - kFitMargin * 2.0f) / world.width : 1.0f;
    const float fitY =
        world.height > 0.0f ? (view.height - kFitMargin * 2.0f) / world.height : 1.0f;
    researchZoom_ = std::clamp(std::min(fitX, fitY), 0.5f, 1.0f);
    researchPan_.x = view.x + (view.width - world.width * researchZoom_) * 0.5f;
    researchPan_.y = view.y + (view.height - world.height * researchZoom_) * 0.5f;
    researchNeedsCenter_ = false;
  }

  auto project = [&](Vector2 point) {
    return Vector2{researchPan_.x + point.x * researchZoom_,
                   researchPan_.y + point.y * researchZoom_};
  };
  auto unproject = [&](Vector2 point) {
    return Vector2{(point.x - researchPan_.x) / researchZoom_,
                   (point.y - researchPan_.y) / researchZoom_};
  };
  auto screenRect = [&](Rectangle r) {
    const Vector2 origin = project({r.x, r.y});
    return Rectangle{origin.x, origin.y, r.width * researchZoom_, r.height * researchZoom_};
  };

  const Vector2 mouse = GetMousePosition();
  const bool overView = CheckCollisionPointRec(mouse, view) && !navigationOpen_ &&
                        infoVessel_ == nullptr && shipyardPortId_ == 0;

  // --- View controls: wheel zooms at the cursor, drag pans, arrow keys pan ----
  if (overView) {
    const float wheel = GetMouseWheelMove();
    if (wheel != 0.0f) {
      const Vector2 anchor = unproject(mouse);
      researchZoom_ = std::clamp(researchZoom_ + wheel * 0.15f, 0.35f, 2.0f);
      researchPan_.x = mouse.x - anchor.x * researchZoom_;
      researchPan_.y = mouse.y - anchor.y * researchZoom_;
    }
    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) ||
        IsMouseButtonPressed(MOUSE_BUTTON_MIDDLE) ||
        IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
      researchPanning_ = true;
      researchDragged_ = false;
      researchDragStart_ = mouse;
      researchPanOrigin_ = researchPan_;
    }
  }
  if (researchPanning_) {
    if (IsMouseButtonDown(MOUSE_BUTTON_LEFT) || IsMouseButtonDown(MOUSE_BUTTON_MIDDLE) ||
        IsMouseButtonDown(MOUSE_BUTTON_RIGHT)) {
      if (std::hypot(mouse.x - researchDragStart_.x, mouse.y - researchDragStart_.y) > 5.0f) {
        researchDragged_ = true;
      }
      if (researchDragged_) {
        researchPan_ = {researchPanOrigin_.x + (mouse.x - researchDragStart_.x),
                        researchPanOrigin_.y + (mouse.y - researchDragStart_.y)};
      }
    } else {
      // A press that never travelled is a click: select the node under the cursor.
      if (!researchDragged_ && overView) {
        for (int i = count - 1; i >= 0; --i) {
          if (CheckCollisionPointRec(mouse, screenRect(nodes[i]))) {
            researchSelectedId_ = table[i].id;
            clickConsumed_ = true;
            break;
          }
        }
      }
      researchPanning_ = false;
      researchDragged_ = false;
    }
  }

  const float keyStep = 520.0f * GetFrameTime();
  if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) researchPan_.x += keyStep;
  if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) researchPan_.x -= keyStep;
  if (IsKeyDown(KEY_UP) || IsKeyDown(KEY_W)) researchPan_.y += keyStep;
  if (IsKeyDown(KEY_DOWN) || IsKeyDown(KEY_S)) researchPan_.y -= keyStep;
  if (IsKeyPressed(KEY_F)) researchNeedsCenter_ = true;

  // Keep the graph on screen: fit it when it is smaller than the viewport, otherwise let
  // the player pan but always leave a generous strip of the tree reachable.
  {
    const float contentW = world.width * researchZoom_;
    const float contentH = world.height * researchZoom_;
    if (contentW <= view.width - 32.0f) {
      researchPan_.x = std::clamp(researchPan_.x, view.x + 16.0f,
                                  view.x + view.width - contentW - 16.0f);
    } else {
      researchPan_.x = std::clamp(researchPan_.x,
                                  view.x + view.width - contentW - 40.0f, view.x + 40.0f);
    }
    if (contentH <= view.height - 32.0f) {
      researchPan_.y = std::clamp(researchPan_.y, view.y + 16.0f,
                                  view.y + view.height - contentH - 16.0f);
    } else {
      researchPan_.y = std::clamp(researchPan_.y,
                                  view.y + view.height - contentH - 40.0f, view.y + 40.0f);
    }
  }

  // --- The tree itself, clipped to the viewport -----------------------------
  BeginScissorMode(static_cast<int>(view.x), static_cast<int>(view.y),
                   static_cast<int>(view.width), static_cast<int>(view.height));

  // A faint grid so panning reads as movement even over empty space.
  {
    const float grid = 44.0f * researchZoom_;
    if (grid > 6.0f) {
      const float gridX = std::fmod(researchPan_.x - view.x, grid);
      for (float x = view.x + gridX; x < view.x + view.width; x += grid) {
        DrawLineV({x, view.y}, {x, view.y + view.height}, ui::pal::ResearchGrid);
      }
      const float gridY = std::fmod(researchPan_.y - view.y, grid);
      for (float y = view.y + gridY; y < view.y + view.height; y += grid) {
        DrawLineV({view.x, y}, {view.x + view.width, y}, ui::pal::ResearchGrid);
      }
    }
  }

  // Connections first, so nodes sit on top of their lines. A link brightens as its parent is
  // researched, which is what makes the tree read as a route rather than a static diagram.
  const float linkWidth = std::max(1.0f, 2.0f * researchZoom_);
  for (int i = 0; i < count; ++i) {
    const Rectangle child = screenRect(nodes[i]);
    for (const std::string& parentId : table[i].parentTechRequired) {
      const auto found = indexOf.find(parentId);
      if (found == indexOf.end()) continue;
      const Rectangle parent = screenRect(nodes[found->second]);
      const Vector2 a{parent.x + parent.width, parent.y + parent.height * 0.5f};
      const Vector2 b{child.x, child.y + child.height * 0.5f};
      const float midX = (a.x + b.x) * 0.5f;
      const Color color = techAcquired(levels, table[i].id)
                              ? kGreen
                              : (techAcquired(levels, parentId) ? kAccent : Color{132, 146, 154, 210});
      DrawLineEx(a, {midX, a.y}, linkWidth, color);
      DrawLineEx({midX, a.y}, {midX, b.y}, linkWidth, color);
      DrawLineEx({midX, b.y}, b, linkWidth, color);
      const float head = std::max(3.0f, 5.0f * researchZoom_);
      DrawTriangle({b.x, b.y}, {b.x - head * 1.7f, b.y - head},
                   {b.x - head * 1.7f, b.y + head}, color);
    }
  }

  int selectedNodeIdx = -1;
  for (int i = 0; i < count; ++i) {
    if (table[i].id == researchSelectedId_) {
      selectedNodeIdx = i;
      break;
    }
  }
  bool selectedNodeVisible = false;

  for (int i = 0; i < count; ++i) {
    const Rectangle r = screenRect(nodes[i]);
    if (r.x > view.x + view.width || r.x + r.width < view.x || r.y > view.y + view.height ||
        r.y + r.height < view.y) {
      continue;
    }
    if (i == selectedNodeIdx) selectedNodeVisible = true;

    const Technology& tech = table[i];
    const int level = techLevel(levels, tech.id);
    const int cost = nextLevelCost(levels, tech.id);
    const bool acquired = level > 0;
    const bool maxed = cost < 0;
    const bool unlocked = techUnlocked(levels, tech.id);
    const bool affordable = cost >= 0 && game_.researchPoints() >= cost;
    const bool selected = researchSelectedId_ == tech.id;
    const bool hovered = overView && CheckCollisionPointRec(mouse, r);

    Color sheet = ui::pal::ResearchNode;
    Color edge = ui::pal::PlateHi;
    if (maxed || acquired) {
      sheet = ui::pal::ResearchDone;
      edge = kGreen;
    } else if (unlocked && affordable) {
      sheet = ui::pal::ResearchReady;
      edge = kGold;
    }

    ui::fillChamfered(r, 5.0f * researchZoom_, sheet);
    ui::outlineChamfered(r, 5.0f * researchZoom_, selected ? kAccent : edge);
    if (hovered && !selected) {
      ui::outlineChamfered({r.x - 1.0f, r.y - 1.0f, r.width + 2.0f, r.height + 2.0f},
                           5.0f * researchZoom_, kBevelHi);
    }
    // The queued node is bracketed by the survey team: the corner marks pulse at the same
    // slow cadence the plot-room uses for anything under way.
    if (unlocked && affordable && !maxed) {
      const float breath = anim::breathe(nowMs_, 1500.0, 0.35f, 0.8f);
      ui::brackets({r.x - 3.0f, r.y - 3.0f, r.width + 6.0f, r.height + 6.0f},
                   Fade(kGold, breath), 6.0f * researchZoom_);
    }
    if (selected) {
      const float breath = anim::breathe(nowMs_, 1700.0, 0.5f, 0.95f);
      ui::brackets({r.x - 4.0f, r.y - 4.0f, r.width + 8.0f, r.height + 8.0f},
                   Fade(kAccent, breath), 7.0f * researchZoom_);
    }
    if (hovered) {
      std::string tip = tech.summary;
      if (maxed) {
        tip += "\nStatus: Fully Researched (Level " + std::to_string(level) + ")";
      } else if (!unlocked) {
        tip += "\nStatus: Locked (Requires prerequisites)";
      } else {
        tip += "\nCost: " + std::to_string(cost) + " research pts (" + (affordable ? "Affordable" : "Insufficient points") + ")";
      }
      setTooltip(mouse, tip, tech.name, 280.0f);
    }
    if (acquired) {
      DrawRectangleRec({r.x + 5.0f, r.y + 5.0f, r.width - 10.0f, 2.0f}, kGreen);
    }

    const float pad = std::max(5.0f, 8.0f * researchZoom_);
    const float nameSize = std::max(9.0f, 14.0f * researchZoom_);
    const std::vector<std::string> nameLines =
        wrapText(tech.name, nameSize, r.width - pad * 2.0f);
    float textY = r.y + pad;
    for (size_t line = 0; line < nameLines.size() && line < 2; ++line) {
      label(nameLines[line], r.x + pad, textY, nameSize, unlocked ? kText : kMuted,
            FontWeight::Bold);
      textY += nameSize + 1.0f;
    }

    // Level pips bottom-left and status bottom-right, so the name gets the full card width.
    const float pipSize = std::max(3.0f, 6.0f * researchZoom_);
    const float bottomY = r.y + r.height - pad;
    const float pipY = bottomY - pipSize;
    for (int pip = 0; pip < kMaxTechLevel; ++pip) {
      const Rectangle box{r.x + pad + pip * (pipSize + 2.0f * researchZoom_), pipY, pipSize,
                          pipSize};
      ui::lamp({box.x + box.width * 0.5f, box.y + box.height * 0.5f}, pip < level,
               pip < level ? kGreen : ui::pal::TextDim, pipSize * 0.5f);
    }

    if (unlocked && !maxed) {
      ui::lamp({r.x + pad + 4.0f * (pipSize + 2.0f * researchZoom_),
                pipY + pipSize * 0.5f}, affordable, affordable ? kGold : kRed, pipSize * 0.48f);
    }

    // Status: the price when it can be bought, otherwise why it cannot.
    const float statusSize = std::max(8.0f, 12.0f * researchZoom_);
    const float statusY = bottomY - statusSize;
    std::string status;
    Color statusColor = kMuted;
    if (maxed) {
      status = "RESEARCHED";
      statusColor = kGreen;
    } else if (!unlocked) {
      status = "LOCKED";
    } else {
      status = std::to_string(cost) + " pts";
      statusColor = affordable ? kGold : kRed;
    }
    const std::string statusText = trimTo(status, 10);
    const Vector2 statusWidth = measureText(statusText, statusSize, FontWeight::SemiBold);
    label(statusText, r.x + r.width - pad - statusWidth.x, statusY, statusSize, statusColor,
          FontWeight::SemiBold);
  }

  // Off-screen indicator for the currently selected technology node.
  if (selectedNodeIdx >= 0 && !selectedNodeVisible) {
    const Rectangle selRect = screenRect(nodes[selectedNodeIdx]);
    const Vector2 selCenter{selRect.x + selRect.width * 0.5f, selRect.y + selRect.height * 0.5f};
    const Vector2 viewCenter{view.x + view.width * 0.5f, view.y + view.height * 0.5f};
    const float angle = std::atan2(selCenter.y - viewCenter.y, selCenter.x - viewCenter.x);
    const float edgeMargin = 28.0f;
    const float arrowX = std::clamp(viewCenter.x + std::cos(angle) * (view.width * 0.44f),
                                    view.x + edgeMargin, view.x + view.width - edgeMargin);
    const float arrowY = std::clamp(viewCenter.y + std::sin(angle) * (view.height * 0.44f),
                                    view.y + edgeMargin, view.y + view.height - edgeMargin);
    const Vector2 arrowPos{arrowX, arrowY};
    const float arrowRadius = 11.0f;
    DrawCircleV(arrowPos, arrowRadius + 2.0f, ui::pal::Hull);
    DrawCircleLinesV(arrowPos, arrowRadius + 2.0f, kAccent);
    const Vector2 tip{arrowPos.x + std::cos(angle) * (arrowRadius - 2.0f),
                      arrowPos.y + std::sin(angle) * (arrowRadius - 2.0f)};
    const Vector2 b1{arrowPos.x + std::cos(angle + 2.4f) * (arrowRadius - 3.0f),
                     arrowPos.y + std::sin(angle + 2.4f) * (arrowRadius - 3.0f)};
    const Vector2 b2{arrowPos.x + std::cos(angle - 2.4f) * (arrowRadius - 3.0f),
                     arrowPos.y + std::sin(angle - 2.4f) * (arrowRadius - 3.0f)};
    DrawTriangle(tip, b1, b2, kAccent);

    const std::string selLabel = trimTo(table[selectedNodeIdx].name, 16);
    const Vector2 labelSize = measureText(selLabel, 10.0f, FontWeight::Bold);
    const Rectangle labelBox{arrowPos.x - labelSize.x * 0.5f - 4.0f,
                             arrowPos.y + (selCenter.y > viewCenter.y ? -22.0f : 16.0f),
                             labelSize.x + 8.0f, 16.0f};
    raisedPanel(labelBox);
    labelCentered(selLabel, labelBox, 10.0f, kAccent, FontWeight::Bold);
  }

  EndScissorMode();

  // --- Detail panel for the selected technology -----------------------------
  raisedPanel(detail);
  const Rectangle header{detail.x + 4.0f, detail.y + 4.0f, detail.width - 8.0f, 30.0f};
  headerStrip(header);
  label("TECHNOLOGY TREE", header.x + 22.0f, header.y + 6.0f, 18.0f, kText, FontWeight::Bold);
  if (button({header.x + header.width - 74.0f, header.y + 4.0f, 64.0f, 22.0f}, "FIT", true)) {
    researchNeedsCenter_ = true;
  }

  const Technology* selectedTech = nullptr;
  for (const Technology& tech : table) {
    if (tech.id == researchSelectedId_) {
      selectedTech = &tech;
      break;
    }
  }
  if (selectedTech == nullptr && !table.empty()) selectedTech = &table.front();

  float y = detail.y + 42.0f;
  label("POINTS  " + std::to_string(game_.researchPoints()), detail.x + 16.0f, y, 14.0f,
        kGreen, FontWeight::SemiBold);
  y += 26.0f;
  if (selectedTech == nullptr) {
    label("No technologies loaded.", detail.x + 16.0f, y, 16.0f, kMuted);
  } else {
    const Technology& tech = *selectedTech;
    const int level = techLevel(levels, tech.id);
    const int cost = nextLevelCost(levels, tech.id);
    const bool maxed = cost < 0;
    const bool unlocked = techUnlocked(levels, tech.id);
    const bool affordable = cost >= 0 && game_.researchPoints() >= cost;

    label(trimTo(tech.name, 26), detail.x + 16.0f, y, 20.0f, kText, FontWeight::Bold);
    y += 26.0f;
    label("LEVEL " + std::to_string(level) + " / " + std::to_string(kMaxTechLevel),
          detail.x + 16.0f, y, 15.0f, kGold, FontWeight::SemiBold);
    y += 22.0f;
    const float buttonY = detail.y + detail.height - 52.0f;

    for (const std::string& line : wrapText(tech.summary, 14.0f, detail.width - 32.0f)) {
      label(line, detail.x + 16.0f, y, 14.0f, kMuted);
      y += 17.0f;
    }
    y += 6.0f;
    const std::string effect = techEffectText(tech.id, level);
    if (!effect.empty()) {
      for (const std::string& line : wrapText(effect, 14.0f, detail.width - 32.0f)) {
        label(line, detail.x + 16.0f, y, 14.0f, kText);
        y += 17.0f;
      }
      y += 6.0f;
    }

    if (!tech.parentTechRequired.empty()) {
      label("PREREQUISITES", detail.x + 16.0f, y, 13.0f, kAccent, FontWeight::Bold);
      y += 19.0f;
      for (const std::string& parentId : tech.parentTechRequired) {
        const bool done = techAcquired(levels, parentId);
        std::string parentName = parentId;
        for (const Technology& candidate : table) {
          if (candidate.id == parentId) {
            parentName = candidate.name;
            break;
          }
        }
        ui::lamp({detail.x + 22.0f, y + 7.0f}, done, kGreen, 3.0f);
        label(trimTo(parentName, 26), detail.x + 34.0f, y, 14.0f,
              done ? kGreen : kText);
        y += 18.0f;
      }
      y += 4.0f;
    }

    int selectedIndex = -1;
    for (int i = 0; i < count; ++i) {
      if (table[static_cast<size_t>(i)].id == tech.id) {
        selectedIndex = i;
        break;
      }
    }
    if (selectedIndex >= 0 && !children[static_cast<size_t>(selectedIndex)].empty()) {
      label("UNLOCKS", detail.x + 16.0f, y, 13.0f, kAccent, FontWeight::Bold);
      y += 19.0f;
      for (const int childIndex : children[static_cast<size_t>(selectedIndex)]) {
        if (y + 18.0f > buttonY - 34.0f) break;
        const bool done = techAcquired(levels, table[static_cast<size_t>(childIndex)].id);
        ui::lamp({detail.x + 22.0f, y + 7.0f}, done, kGreen, 3.0f);
        label(trimTo(table[static_cast<size_t>(childIndex)].name, 26), detail.x + 34.0f, y,
              14.0f, done ? kGreen : kText);
        y += 18.0f;
      }
      y += 4.0f;
    }

    if (maxed) {
      label("Fully researched.", detail.x + 16.0f, buttonY + 8.0f, 16.0f, kGreen);
    } else {
      label("Cost: " + std::to_string(cost) + " points", detail.x + 16.0f,
            std::min(y, buttonY - 22.0f), 15.0f, kText);
      std::string buttonText;
      if (!unlocked) {
        std::string missing;
        for (const std::string& parentId : missingParents(levels, tech.id)) {
          for (const Technology& candidate : table) {
            if (candidate.id == parentId) {
              missing = candidate.name;
              break;
            }
          }
          if (!missing.empty()) break;
        }
        buttonText = missing.empty() ? "Prerequisites locked" : "Locked: need " + trimTo(missing, 20);
      } else if (affordable) {
        buttonText = "Research level " + std::to_string(level + 1);
      } else {
        buttonText = "Insufficient points (need " + std::to_string(cost) + ")";
      }
      if (button({detail.x + 16.0f, buttonY, detail.width - 32.0f, 34.0f}, buttonText,
                 unlocked && affordable, true)) {
        std::string error;
        if (game_.buyTechnology(tech.id, error)) {
          showToast(tech.name + " researched.", kToastGood);
        } else {
          showToast(error, kToastAlarm);
        }
      }
    }

    label("Drag to pan  |  Wheel to zoom  |  F to fit  |  Click a technology",
          detail.x + 16.0f, detail.y + detail.height - 14.0f, 12.0f, kMuted);
  }
}

// ---------------------------------------------------------------------------
// Navigation planner
// ---------------------------------------------------------------------------

void App::openNavigation() {
  if (!dataLoaded_) {
    showToast("No game data loaded.", kToastWarn);
    return;
  }
  navigationOpen_ = true;
  animRestart(kAnimNavPanel);
  modulePopupPortId_ = 0;
  focusField_ = -1;
  navCargoCode_.clear();
}

void App::drawNavigationPanel() {
  mapInputAvailable_ = false;
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  navigationOpen_ = true;

  const float panelW = std::min(788.0f, width - 24.0f);
  const float panelX = std::max(12.0f, width - panelW - 12.0f);
  const Rectangle panel{panelX, kTopBar + 8.0f, panelW, height - kTopBar - kBottomBar - 16.0f};
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height), ui::pal::SoftShade);
  raisedPanel(panel);
  const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f};
  headerStrip(header);
  label("NEW ROUTE", header.x + 22.0f, header.y + 6.0f, 20.0f, kText, FontWeight::Bold);
  label("Route a vessel by open sea between ports. Income and research points on arrival.",
        panel.x + 16.0f, panel.y + 40.0f, 14.0f, kMuted);

  const Port* departure =
      navDeparture_ != 0 ? catalog_.portById(navDeparture_) : nullptr;
  const Port* arrival = navArrival_ != 0 ? catalog_.portById(navArrival_) : nullptr;
  const Vessel* vessel = navVessel_ != 0 ? catalog_.vesselById(navVessel_) : nullptr;

  if (departure == nullptr || departure != catalog_.portById(navDepartureCachedField_)) {
    navField_.reset();
    navDepartureCachedField_ = navDeparture_;
  }
  if (departure != nullptr && !navField_) navField_ = router_.field(departure->position);

  auto distanceFor = [&](const Port& port) {
    double distance = 0.0;
    if (navField_ && navField_->distanceKmTo(port.position, distance) && distance > 0.0) {
      return distance;
    }
    return haversineKm(departure->position, port.position);
  };

  const float columnWidth = (panel.width - 48.0f) / 3.0f;
  const float listHeight = 210.0f;
  const float top = panel.y + 66.0f;

  // --- Column 1: departure port (owned only) -------------------------------
  const Rectangle depColumn{panel.x + 16.0f, top, columnWidth, listHeight + 46.0f};
  label("DEPARTURE PORT", depColumn.x, depColumn.y, 15.0f, kAccent, FontWeight::Bold);
  textField(1, {depColumn.x, depColumn.y + 20.0f, depColumn.width, 30.0f}, queryDeparture_,
            "Search your ports...");

  {
    std::vector<Row> rows;
    for (int id : game_.ownedPortIds()) {
      const Port* port = catalog_.portById(id);
      if (port == nullptr) continue;
      if (!match(queryDeparture_, {port->name, port->country})) continue;
      rows.push_back({port->id, port->name + ", " + port->country,
                      harborSizeLabel(port->harborSize) + " berth", "", false});
      if (rows.size() >= 60) break;
    }

    const Rectangle list{depColumn.x, depColumn.y + 56.0f, depColumn.width, listHeight};
    sunkenPanel(list);
    const float itemHeight = 34.0f;
    const float total = rows.size() * itemHeight;
    if (CheckCollisionPointRec(GetMousePosition(), list)) {
      scrollDeparture_ -= GetMouseWheelMove() * 40.0f;
      scrollDeparture_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), scrollDeparture_));
    }
    BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                     static_cast<int>(list.height));
    for (size_t index = 0; index < rows.size(); ++index) {
      const float y = list.y + index * itemHeight - scrollDeparture_;
      if (y > list.y + list.height || y + itemHeight < list.y) continue;
      const Rectangle row{list.x, y, list.width, itemHeight - 2.0f};
      const bool selected = rows[index].id == navDeparture_;
      const bool isHovered = CheckCollisionPointRec(GetMousePosition(), row);
      ui::listRow(row, selected, isHovered);
      ui::lamp({row.x + 7.0f, row.y + 10.0f}, selected, ui::pal::BrassHi, 2.5f);
      label(trimTo(rows[index].title, 30), row.x + 14.0f, row.y + 4.0f, 15.0f, kText);
      label(trimTo(rows[index].meta, 30), row.x + 14.0f, row.y + 19.0f, 12.0f, kMuted);
      if (isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        navDeparture_ = rows[index].id;
        clickConsumed_ = true;
      }
    }
    EndScissorMode();
    if (rows.empty()) {
      label(game_.ownedPortCount() == 0 ? "You do not own a port yet."
                                        : "No owned port matches that search.",
            list.x + 8.0f, list.y + 8.0f, 14.0f, kMuted);
    }
  }

  // --- Column 2: arrival port (any) ----------------------------------------
  const Rectangle arrColumn{panel.x + 32.0f + columnWidth, top, columnWidth, listHeight + 46.0f};
  label("ARRIVAL PORT", arrColumn.x, arrColumn.y, 15.0f, kAccent, FontWeight::Bold);
  textField(2, {arrColumn.x, arrColumn.y + 20.0f, arrColumn.width, 30.0f}, queryArrival_,
            departure ? "Search, or browse nearest..." : "Search 3630 ports...");

  {
    std::vector<Row> rows;
    if (queryArrival_.empty() && departure != nullptr) {
      // Browse nearest destinations, priced off one sea search. The sea search is expensive
      // and only changes with the departure or when its field finishes loading, so the sorted
      // list is cached across frames.
      if (nearestPortsDeparture_ != navDeparture_ ||
          nearestPortsField_ != navField_.get() || nearestPortsCache_.empty()) {
        std::vector<std::pair<double, int>> nearest;
        nearest.reserve(catalog_.ports().size());
        for (const Port& port : catalog_.ports()) {
          if (!port.hasPosition() || port.id == navDeparture_) continue;
          nearest.emplace_back(distanceFor(port), port.id);
        }
        const size_t want = std::min<size_t>(60, nearest.size());
        std::partial_sort(nearest.begin(), nearest.begin() + static_cast<long>(want), nearest.end(),
                          [](const auto& a, const auto& b) { return a.first < b.first; });
        nearest.resize(want);
        nearestPortsCache_ = std::move(nearest);
        nearestPortsDeparture_ = navDeparture_;
        nearestPortsField_ = navField_.get();
      }
      for (const auto& entry : nearestPortsCache_) {
        const Port* port = catalog_.portById(entry.second);
        if (port == nullptr || !port->hasPosition()) continue;
        rows.push_back({port->id, port->name + ", " + port->country,
                        number(entry.first) + " km by sea", "", false});
      }
    } else {
      for (const Port& port : catalog_.ports()) {
        if (!port.hasPosition() || port.id == navDeparture_) continue;
        if (!match(queryArrival_, {port.name, port.country})) continue;
        rows.push_back({port.id, port.name + ", " + port.country,
                        harborSizeLabel(port.harborSize) + " berth", "", false});
        if (rows.size() >= 60) break;
      }
    }

    const Rectangle list{arrColumn.x, arrColumn.y + 56.0f, arrColumn.width, listHeight};
    sunkenPanel(list);
    const float itemHeight = 34.0f;
    const float total = rows.size() * itemHeight;
    if (CheckCollisionPointRec(GetMousePosition(), list)) {
      scrollArrival_ -= GetMouseWheelMove() * 40.0f;
      scrollArrival_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), scrollArrival_));
    }
    BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                     static_cast<int>(list.height));
    for (size_t index = 0; index < rows.size(); ++index) {
      const float y = list.y + index * itemHeight - scrollArrival_;
      if (y > list.y + list.height || y + itemHeight < list.y) continue;
      const Rectangle row{list.x, y, list.width, itemHeight - 2.0f};
      const bool selected = rows[index].id == navArrival_;
      const bool isHovered = CheckCollisionPointRec(GetMousePosition(), row);
      ui::listRow(row, selected, isHovered);
      ui::lamp({row.x + 7.0f, row.y + 10.0f}, selected, ui::pal::BrassHi, 2.5f);
      label(trimTo(rows[index].title, 30), row.x + 14.0f, row.y + 4.0f, 15.0f, kText);
      label(trimTo(rows[index].meta, 30), row.x + 14.0f, row.y + 19.0f, 12.0f, kMuted);
      if (isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        navArrival_ = rows[index].id;
        clickConsumed_ = true;
      }
    }
    EndScissorMode();
  }

  // --- Column 3: vessel -----------------------------------------------------
  const Rectangle vesselColumn{panel.x + 48.0f + columnWidth * 2.0f, top, columnWidth,
                               listHeight + 46.0f};
  label("VESSEL", vesselColumn.x, vesselColumn.y, 15.0f, kAccent, FontWeight::Bold);
  textField(3, {vesselColumn.x, vesselColumn.y + 20.0f, vesselColumn.width, 30.0f}, queryVessel_,
            "Search by name, owner or class...");

  {
    std::vector<Row> rows;
    std::vector<const Vessel*> candidates;
    // Owned and ready first, then the rest of the catalog by price.
    for (const Vessel* owned : game_.readyVessels()) candidates.push_back(owned);
    for (const Vessel& entry : catalog_.vessels()) {
      if (game_.vesselOwned(entry.id)) continue;
      if (!match(queryVessel_, {entry.shipName, entry.companyName, entry.fleetNation})) continue;
      candidates.push_back(&entry);
    }

    for (const Vessel* entry : candidates) {
      if (game_.vesselOwned(entry->id) &&
          !match(queryVessel_, {entry->shipName, entry->companyName, entry->fleetNation})) {
        continue;
      }
      const char vesselClassChar = vesselClass(entry->length);
      const bool owned = game_.vesselOwned(entry->id);
      const bool fits = departure == nullptr || canBerth(*departure, entry->length, game_.researchLevels());
      std::ostringstream meta;
      meta << (vesselClassChar == '\0' ? '?' : vesselClassChar) << " class  |  " << entry->shipName
           << "  |  " << number(entry->gt) << " GT  |  "
           << (owned ? "owned" : moneyText(hullPrice(entry->gt)));
      rows.push_back({entry->id, entry->companyName, meta.str(),
                      fits ? "" : "Needs a deeper berth", !fits});
      if (rows.size() >= 60) break;
    }

    const Rectangle list{vesselColumn.x, vesselColumn.y + 56.0f, vesselColumn.width, listHeight};
    sunkenPanel(list);
    const float itemHeight = 34.0f;
    const float total = rows.size() * itemHeight;
    if (CheckCollisionPointRec(GetMousePosition(), list)) {
      scrollVessel_ -= GetMouseWheelMove() * 40.0f;
      scrollVessel_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), scrollVessel_));
    }
    BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                     static_cast<int>(list.height));
    for (size_t index = 0; index < rows.size(); ++index) {
      const float y = list.y + index * itemHeight - scrollVessel_;
      if (y > list.y + list.height || y + itemHeight < list.y) continue;
      const Rectangle row{list.x, y, list.width, itemHeight - 2.0f};
      const bool selected = rows[index].id == navVessel_;
      const bool isHovered = CheckCollisionPointRec(GetMousePosition(), row);
      ui::listRow(row, selected, isHovered);
      ui::lamp({row.x + 7.0f, row.y + 10.0f}, selected, ui::pal::BrassHi, 2.5f);
      label(trimTo(rows[index].title, 26), row.x + 14.0f, row.y + 4.0f, 15.0f,
            rows[index].disabled ? kMuted : kText);
      label(trimTo(rows[index].warning.empty() ? rows[index].meta : rows[index].warning, 40),
            row.x + 14.0f, row.y + 19.0f, 12.0f, rows[index].disabled ? kRed : kMuted);
      if (isHovered && !rows[index].disabled && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        navVessel_ = rows[index].id;
        clickConsumed_ = true;
      }
    }
    EndScissorMode();
  }

  // --- Goods ---------------------------------------------------------------
  const float goodsTop = top + listHeight + 62.0f;
  label("GOODS", panel.x + 16.0f, goodsTop, 15.0f, kAccent, FontWeight::Bold);
  textField(4, {panel.x + 16.0f, goodsTop + 20.0f, 300.0f, 30.0f}, queryCargo_, "Search goods...");

  // Rebuilding the full goods catalogue every frame is wasted work; it only changes when the
  // departure or arrival country changes.
  const std::string cargoKey =
      (departure != nullptr ? departure->country : std::string()) + '\x1f' +
      (arrival != nullptr ? arrival->country : std::string());
  if (cargoCacheKey_ != cargoKey) {
    cargoCacheKey_ = cargoKey;
    cargoCache_ = cargoOptions(catalog_, departure != nullptr ? departure->country : "",
                               arrival != nullptr ? arrival->country : "");
  }
  const std::vector<CargoOption>& cargoList = cargoCache_;
  const CargoOption* cargo = nullptr;
  for (const CargoOption& option : cargoList) {
    if (option.productCode == navCargoCode_) {
      cargo = &option;
      break;
    }
  }

  {
    const Rectangle list{panel.x + 16.0f, goodsTop + 56.0f, 300.0f, listHeight};
    sunkenPanel(list);
    std::vector<const CargoOption*> shown;
    for (const CargoOption& option : cargoList) {
      if (!match(queryCargo_, {option.description, option.productCode})) continue;
      shown.push_back(&option);
      if (shown.size() >= 120) break;
    }

    const float itemHeight = 30.0f;
    const float total = shown.size() * itemHeight;
    if (CheckCollisionPointRec(GetMousePosition(), list)) {
      scrollCargo_ -= GetMouseWheelMove() * 40.0f;
      scrollCargo_ = std::max(0.0f, std::min(std::max(0.0f, total - list.height), scrollCargo_));
    }
    BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y), static_cast<int>(list.width),
                     static_cast<int>(list.height));
    for (size_t index = 0; index < shown.size(); ++index) {
      const float y = list.y + index * itemHeight - scrollCargo_;
      if (y > list.y + list.height || y + itemHeight < list.y) continue;
      const Rectangle row{list.x, y, list.width, itemHeight - 2.0f};
      const bool selected = shown[index]->productCode == navCargoCode_;
      const bool isHovered = CheckCollisionPointRec(GetMousePosition(), row);
      ui::listRow(row, selected, isHovered);
      ui::lamp({row.x + 7.0f, row.y + row.height * 0.5f}, selected, ui::pal::BrassHi, 2.5f);
      label(trimTo(shown[index]->description, 30), row.x + 14.0f, row.y + 6.0f, 15.0f, kText);
      const std::string meta = shown[index]->realTrade
                                   ? "real trade  +5%"
                                   : number(shown[index]->valueK) + "k";
      label(meta, row.x + row.width - measureText(meta, 13.0f).x - 8.0f, row.y + 7.0f, 13.0f,
            shown[index]->realTrade ? kGreen : kMuted);
      if (isHovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        navCargoCode_ = shown[index]->productCode;
        clickConsumed_ = true;
      }
    }
    EndScissorMode();

    if (departure == nullptr) {
      label("Cargo depends on the departure port.", list.x + 8.0f, list.y + 8.0f, 14.0f, kMuted);
    } else if (shown.empty()) {
      label("No good matches that search.", list.x + 8.0f, list.y + 8.0f, 14.0f, kMuted);
    } else {
      label(std::to_string(cargoList.size()) + " goods " + departure->country + " exports",
            panel.x + 330.0f, goodsTop + 26.0f, 14.0f, kMuted);
    }
  }

  // --- Summary --------------------------------------------------------------
  const Rectangle summary{panel.x + 330.0f, goodsTop + 56.0f, panel.width - 346.0f, listHeight};
  sunkenPanel(summary);

  double distanceKm = 0.0;
  bool seaReachable = false;
  if (departure != nullptr && arrival != nullptr) {
    distanceKm = distanceFor(*arrival);
    seaReachable = navField_ && navField_->distanceKmTo(arrival->position, distanceKm);
  }

  const bool vesselOwned = vessel != nullptr && game_.vesselOwned(vessel->id);
  const double vesselCost = vessel != nullptr && !vesselOwned ? hullPrice(vessel->gt) : 0.0;
  const bool vesselBusy =
      vessel != nullptr && std::any_of(game_.voyages().begin(), game_.voyages().end(),
                                       [&](const ActiveVoyage& v) { return v.vesselId == vessel->id; });

  VoyageOutcome preview;
  bool hasPreview = false;
  if (departure != nullptr && arrival != nullptr && cargo != nullptr && distanceKm > 0.0) {
    preview = resolveVoyage(cargo->valueK, distanceKm, game_.researchLevels(), 100.0,
                            cargo->realTrade);
    hasPreview = true;
  }

  float sy = summary.y + 10.0f;
  auto summaryRow = [&](const std::string& key, const std::string& value, Color color) {
    label(key, summary.x + 12.0f, sy, 15.0f, kMuted);
    label(trimTo(value, 40), summary.x + 200.0f, sy, 15.0f, color);
    sy += 22.0f;
  };

  summaryRow("Departure", departure ? departure->name : "-", kText);
  summaryRow("Destination", arrival ? arrival->name : "-", kText);
  summaryRow("Distance", departure && arrival ? number(distanceKm) + " km" : "-", kText);
  const std::string courseText = departure && arrival
                                     ? (seaReachable ? "Sea route" : "Estimated (no sea route)")
                                     : "-";
  summaryRow("Course", courseText, seaReachable ? kText : kGold);
  summaryRow("Crossing", hasPreview ? formatDuration(preview.durationMs) : "-", kText);
  summaryRow("Est. freight", hasPreview ? moneyText(preview.reward) : "-", kGreen);
  summaryRow("Research", hasPreview ? "+" + std::to_string(preview.points) + " pts" : "-", kGold);
  summaryRow("Loss risk", std::to_string(static_cast<int>(lossRiskPercent(game_.researchLevels()))) + "%", kText);
  summaryRow("Vessel", vessel ? vessel->companyName : "-", vesselOwned ? kGreen : kText);
  if (cargo != nullptr) {
    summaryRow("Cargo", cargo->description, cargo->realTrade ? kGreen : kText);
  }

  // --- Blocked reason -------------------------------------------------------
  std::string blocked;
  if (game_.ownedPortCount() == 0) blocked = "Claim a port first — conquer a neutral or rival harbour to sail from it.";
  else if (departure == nullptr) blocked = "Select a departure port above.";
  else if (arrival == nullptr) blocked = "Select a destination port.";
  else if (vessel == nullptr) blocked = "Select a vessel. Owned vessels sail without upfront charter cost.";
  else if (vesselBusy) blocked = vessel->companyName + " is already at sea.";
  else if (!canBerth(*departure, vessel->length, game_.researchLevels()))
    blocked = departure->name + " cannot berth a " + std::to_string(static_cast<int>(vessel->length)) +
              " m hull. Research Deepwater Dredging.";
  else if (!canBerth(*arrival, vessel->length, game_.researchLevels()))
    blocked = arrival->name + " cannot berth that hull. Pick a deeper arrival port.";
  else if (cargo == nullptr) blocked = "Select a cargo to trade. Real-trade goods earn a 5% bonus.";
  else if (vesselCost > game_.money())
    blocked = "Not enough money for this hull (" + moneyText(vesselCost) + " needed).";
  else if (departure->id == arrival->id) blocked = "Departure and arrival are the same port.";

  const float footerY = panel.y + panel.height - 46.0f;
  // Guidance steps (player is still filling in the form) use a muted colour; actual
  // error conditions (vessel busy, no funds, same port) use the alarm red.
  const bool isGuidance = (game_.ownedPortCount() == 0) ||
                           (departure == nullptr) || (arrival == nullptr) ||
                           (vessel == nullptr) || (cargo == nullptr);
  if (!blocked.empty())
    label(trimTo(blocked, 92), panel.x + 16.0f, footerY - 20.0f, 15.0f,
          isGuidance ? kMuted : kRed);

  const std::string startLabel =
      vesselCost > 0.0 ? "Buy hull & sail (" + moneyText(vesselCost) + ")" : "Start navigation";
  if (button({panel.x + 16.0f, footerY, 260.0f, 34.0f}, startLabel, blocked.empty(), true)) {
    dispatchVoyage();
  }
  if (button({panel.x + 288.0f, footerY, 120.0f, 34.0f}, "Close", true)) {
    navigationOpen_ = false;
  }
}

void App::dispatchVoyage() {
  const Port* departure = catalog_.portById(navDeparture_);
  const Port* arrival = catalog_.portById(navArrival_);
  const Vessel* vessel = catalog_.vesselById(navVessel_);

  const std::vector<CargoOption> options =
      cargoOptions(catalog_, departure != nullptr ? departure->country : "",
                   arrival != nullptr ? arrival->country : "");
  const CargoOption* cargo = nullptr;
  for (const CargoOption& option : options) {
    if (option.productCode == navCargoCode_) {
      cargo = &option;
      break;
    }
  }

  if (departure == nullptr || arrival == nullptr || vessel == nullptr || cargo == nullptr) {
    showToast("The route is not complete.", kToastWarn);
    return;
  }

  std::string error;
  if (!game_.startVoyage(departure->id, arrival->id, vessel->id, *cargo, nowMs_, error)) {
    showToast(error, kToastAlarm);
    return;
  }

  showToast(vessel->companyName + " is sailing to " + arrival->name + ".", kToastGood);
  navVessel_ = 0;  // pointing the next pick at a vessel still in port
}

// ---------------------------------------------------------------------------
// Scripted smoke test
//
// The screenshot test drives the real UI code paths (claim, plot, dispatch)
// headlessly, so rendering and the voyage loop are exercised without a human
// at the keyboard. Set SEA_BUILDER_DEMO to run it.
// ---------------------------------------------------------------------------

void App::debugDemo() {
  if (!dataLoaded_) return;
  // Scripted captures run without a person to click Play.
  startMenu_ = false;

  const Vessel* starter = catalog_.vesselById(kStarterVesselId);

  // The harbour the player was handed, plus one more taken by storm, are the scripted run's
  // two berths. A harbour that still fights is broken first, which is what a player would do
  // with a squadron; the capture only needs the result.
  std::vector<int> claims;
  if (game_.portOwned(kStarterPortId)) claims.push_back(kStarterPortId);
  for (const char* band : {"V", "S", "M", "L"}) {
    if (claims.size() >= 2) break;
    for (const Port& port : catalog_.ports()) {
      if (port.harborSize != band || !port.hasPosition() || game_.portOwned(port.id)) continue;
      if (starter != nullptr && !canBerth(port, starter->length, game_.researchLevels())) continue;
      std::string error;
      if (!game_.stormPort(port.id, error)) continue;
      claims.push_back(port.id);
      break;
    }
  }
  if (claims.empty()) return;

  const Port* departure = catalog_.portById(claims.front());
  if (departure == nullptr) return;

  // The furthest port by sea that the starter hull can still enter.
  const std::shared_ptr<const SeaField> field = router_.field(departure->position);
  int arrival = 0;
  double bestKm = 0.0;
  for (const Port& port : catalog_.ports()) {
    if (port.id == departure->id || !port.hasPosition()) continue;
    if (starter != nullptr && !canBerth(port, starter->length, game_.researchLevels())) continue;
    double km = 0.0;
    if (!field || !field->distanceKmTo(port.position, km) || km <= bestKm) continue;
    bestKm = km;
    arrival = port.id;
  }
  if (arrival == 0) return;

  openNavigation();
  navDeparture_ = departure->id;
  navArrival_ = arrival;
  navVessel_ = kStarterVesselId;

  const Port* arrivalPort = catalog_.portById(arrival);
  const std::vector<CargoOption> options =
      cargoOptions(catalog_, departure->country, arrivalPort != nullptr ? arrivalPort->country : "");
  if (!options.empty()) navCargoCode_ = options.front().productCode;
}

void App::debugStartVoyage() { dispatchVoyage(); }

void App::debugShowScreen(const std::string& name) {
  startMenu_ = false;
  navigationOpen_ = false;
  selectedPort_ = nullptr;
  screen_ = Screen::Map;
  debugSprites_ = false;
  fleetCommandTab_ = 0;

  if (name == "nav") {
    navigationOpen_ = true;
  } else if (name == "pause") {
    pauseMenu_ = true;
  } else if (name == "port" || name == "modules") {
    const Port* port = catalog_.portById(navDeparture_);
    if (port == nullptr && !catalog_.ports().empty()) port = &catalog_.ports().front();
    selectedPort_ = port;
    if (port != nullptr) {
      map_.centerOn(port->position, 6.0f);
      // Exercise the upgrade and module path so a captured port panel shows a fitted module
      // next to the empty slots, not just the empty layout. The "modules" screen also opens
      // the fit-a-module list, which a screenshot cannot click.
      if (game_.portOwned(port->id)) {
        std::string error;
        game_.upgradePort(port->id, error);
        game_.installPortModule(port->id, 1, 600, error);
        if (name == "modules") modulePopupPortId_ = port->id;
      }
    }
  } else if (name == "shipyard") {
    const Port* port = catalog_.portById(navDeparture_);
    if (port == nullptr && !catalog_.ports().empty()) port = &catalog_.ports().front();
    selectedPort_ = port;
    if (port != nullptr) {
      map_.centerOn(port->position, 6.0f);
      if (game_.portOwned(port->id)) {
        std::string error;
        game_.upgradePort(port->id, error);
        game_.installPortModule(port->id, 2, 200, error);
        shipyardPortId_ = port->id;
        if (shipyardSelectedId_ == 0 && !catalog_.navalVessels().empty()) {
          // Park the detail card on a class so a capture shows the populated 3D well.
          shipyardSelectedId_ = catalog_.navalVessels().front().id;
        }
        // Park the cursor on the first class so the detail card (and the 3D well inside it)
        // is populated in a capture: with no hover it only shows its placeholder text.
        const float width = static_cast<float>(GetScreenWidth());
        const float height = static_cast<float>(GetScreenHeight());
        const float panelWidth = std::min(940.0f, width - 80.0f);
        const float panelHeight = std::min(620.0f, height - kTopBar - kBottomBar - 32.0f);
        const float panelX = width * 0.5f - panelWidth * 0.5f;
        const float panelY =
            kTopBar + (height - kTopBar - kBottomBar) * 0.5f - panelHeight * 0.5f;
        SetMousePosition(static_cast<int>(panelX + 90.0f), static_cast<int>(panelY + 118.0f));
      }
    }
  } else if (name == "armement") {
    // Open an owned port's armament screen: claiming the harbour has already mounted its basic
    // machine gun, so a capture shows a fitted row, the mount it costs and the attack rating
    // it produces.
    const Port* port = catalog_.portById(navDeparture_);
    if (port == nullptr && !catalog_.ports().empty()) port = &catalog_.ports().front();
    selectedPort_ = port;
    if (port != nullptr) {
      map_.centerOn(port->position, 6.0f);
      if (game_.portOwned(port->id)) armamentPortId_ = port->id;
    }
  } else if (name == "index") {
    indexPanelOpen_ = true;
    // Exercise the slow chart travel in the smoke run: glide to the granted harbour.
    if (const Port* home = catalog_.portById(kStarterPortId)) panToSlowly(home->position, 6.0f);
  } else if (name == "fleet") {
    screen_ = Screen::Fleet;
  } else if (name == "admiralty" || name == "fleetcommand") {
    // A ready-made command: claim a yard, lay down a small squadron, raise a fleet, engage an
    // admiral and put them in command, so a capture shows every part of the window populated.
    const Port* port = catalog_.portById(navDeparture_);
    if (port == nullptr && !catalog_.ports().empty()) port = &catalog_.ports().front();
    if (port != nullptr) {
      game_.changeMoney(50000.0);
      std::string error;
      if (!game_.portOwned(port->id)) game_.stormPort(port->id, error);
      game_.upgradePort(port->id, error);
      game_.installPortModule(port->id, 2, 0, error);

      int built = 0;
      for (const NavalVessel& vessel : catalog_.navalVessels()) {
        if (built >= 3) break;
        const std::string type = lower(vessel.type);
        if (type.find("submarine") == std::string::npos &&
            type.find("destroyer") == std::string::npos &&
            type.find("patrol") == std::string::npos) {
          continue;
        }
        if (game_.buildNavalUnit(vessel.id, port->id, navalUnitCost(vessel, false), error)) {
          ++built;
        }
      }

      if (game_.createFleet("Home Squadron", error)) {
        for (const NavalUnit& unit : game_.navalUnits()) {
          game_.assignUnitToFleet(unit.id, game_.fleets().back().id, error);
        }
      }
      for (const Admiral& admiral : game_.admirals()) {
        if (game_.fleets().empty()) break;
        if (!game_.recruitAdmiralToFleet(admiral.id, game_.fleets().front().id, error)) continue;
        break;
      }
      if (!game_.fleets().empty()) {
        fleetCommandSelected_ = game_.fleets().front().id;
        admiralAssignTarget_ = fleetCommandSelected_;
      }
    }
    screen_ = Screen::FleetCommand;
    if (name == "admiralty") fleetCommandTab_ = 1;
  } else if (name == "vessel") {
    // Opens the vessel info modal on the first catalog hull, so the panel (and the photograph
    // inside it) can be captured without a click.
    screen_ = Screen::Fleet;
    if (!catalog_.vessels().empty()) infoVessel_ = &catalog_.vessels().front();
  } else if (name == "navy") {
    // Claim a yard, fit the shipyard module and lay down a small task force, so a capture
    // shows several hulls on the map with the action panel open.
    const Port* port = catalog_.portById(navDeparture_);
    if (port == nullptr && !catalog_.ports().empty()) port = &catalog_.ports().front();
    if (port != nullptr) {
      map_.centerOn(port->position, 14.0f);
      game_.changeMoney(50000.0);
      std::string error;
      if (!game_.portOwned(port->id)) game_.stormPort(port->id, error);
      game_.upgradePort(port->id, error);
      game_.installPortModule(port->id, 2, 200, error);

      int built = 0;
      for (const NavalVessel& vessel : catalog_.navalVessels()) {
        if (built >= 3) break;
        const std::string type = lower(vessel.type);
        if (type.find("submarine") == std::string::npos &&
            type.find("destroyer") == std::string::npos &&
            type.find("patrol") == std::string::npos) {
          continue;
        }
        if (game_.buildNavalUnit(vessel.id, port->id, navalUnitCost(vessel, false), error)) {
          ++built;
        }
      }

      // Put the force under way, fanned out, so a capture shows hulls at different headings
      // with their courses drawn instead of three sprites stacked on the quay. Each hull gets
      // the first open-water point found on a ring around the yard, so the orders are always
      // accepted even when the port sits against a coast.
      selectedNaval_.clear();
      int ring = 0;
      for (const NavalUnit& unit : game_.navalUnits()) {
        const double angle = static_cast<double>(ring) * 2.0 + 0.6;
        const double span = 4.0 + 3.0 * static_cast<double>(ring);
        for (double reach = span; reach <= span + 24.0; reach += 2.0) {
          const LatLng target{port->position.lat + std::sin(angle) * reach,
                              port->position.lng + std::cos(angle) * reach};
          if (router_.isLandAt(target.lat, target.lng)) continue;
          std::string order;
          if (game_.orderNavalUnit(unit.id, target, order)) break;
        }
        selectedNaval_.push_back(unit.id);
        ++ring;
      }

      // Give the task force a flag so the capture exercises the map's fleet nameplates, the
      // admiral portrait in the action panel and the admiral's fleet-wide buffs.
      std::string fleetError;
      if (game_.createFleet("Home Squadron", fleetError) || !game_.fleets().empty()) {
        const int fleetId = game_.fleets().front().id;
        for (const NavalUnit& unit : game_.navalUnits()) {
          game_.assignUnitToFleet(unit.id, fleetId, fleetError);
        }
        for (const Admiral& admiral : game_.admirals()) {
          if (game_.recruitAdmiralToFleet(admiral.id, fleetId, fleetError)) break;
        }
      }
    }
  } else if (name == "siege") {
    // Scripted siege for a capture: the home yard lays down a hull, the nearest small neutral
    // harbour is put under bombardment and the camera sits on it, so a frame shows the harbour
    // under attack - its defence bar on the map, and a port panel that refuses to sell it.
    const Port* yard = catalog_.portById(kStarterPortId);
    if (yard != nullptr) {
      game_.changeMoney(50000.0);
      std::string error;
      if (!game_.portOwned(yard->id)) game_.stormPort(yard->id, error);
      game_.installPortModule(yard->id, 2, 0, error);

      const std::shared_ptr<const SeaField> field = router_.field(yard->position);
      const Port* target = nullptr;
      double bestKm = 1.0e18;
      for (const Port& port : catalog_.ports()) {
        if (port.id == yard->id || !port.hasPosition() || port.harborSize != "V") continue;
        double km = 0.0;
        if (!field || !field->distanceKmTo(port.position, km)) continue;
        if (km < bestKm) {
          bestKm = km;
          target = &port;
        }
      }

      if (target != nullptr) {
        for (const NavalVessel& vessel : catalog_.navalVessels()) {
          if (vessel.type.find("Destroyer") == std::string::npos || vessel.armament.empty()) {
            continue;
          }
          if (game_.buildNavalUnit(vessel.id, yard->id, navalUnitCost(vessel, true), error)) break;
        }

        std::vector<int> force;
        for (const NavalUnit& unit : game_.navalUnits()) force.push_back(unit.id);
        game_.orderNavalUnitsAttackPort(force, target->id, error);
        selectedNaval_ = force;
        selectedPort_ = target;
        map_.centerOn(target->position, 6.0f);
      }
    }
  } else if (name == "combat") {
    // Scripted battle for a capture: pick a rival hull with a yard within missile range,
    // lay down a hull that carries several kinds of weapon, and order it to attack. The
    // frame then shows the attack order, the target marker, tracers and guided trails.
    const BotBoat* target = nullptr;
    const Port* yard = nullptr;
    double bestGap = 1.0e18;
    for (const BotBoat& boat : game_.botBoats()) {
      if (boat.sunk()) continue;
      for (const Port& candidate : catalog_.ports()) {
        if (!candidate.hasPosition()) continue;
        const double gap = haversineKm(boat.position, candidate.position);
        if (gap < 250.0 || gap > 1500.0) continue;
        if (gap < bestGap) {
          bestGap = gap;
          target = &boat;
          yard = &candidate;
        }
      }
    }

    if (target != nullptr && yard != nullptr) {
      game_.changeMoney(1.0e6);
      std::string error;
      if (!game_.portOwned(yard->id)) game_.stormPort(yard->id, error);
      game_.installPortModule(yard->id, 2, 0, error);

      const NavalVessel* bestClass = nullptr;
      size_t bestTypes = 0;
      for (const NavalVessel& vessel : catalog_.navalVessels()) {
        bool seen[5] = {false, false, false, false, false};
        size_t types = 0;
        for (const Armament& weapon : vessel.armament) {
          if (!weapon.is_efficient_against_ships || weapon.ammo <= 0.0f) continue;
          const size_t kind = static_cast<size_t>(deliveryFor(weapon));
          if (!seen[kind]) {
            seen[kind] = true;
            ++types;
          }
        }
        if (types > bestTypes) {
          bestTypes = types;
          bestClass = &vessel;
        }
      }

      if (bestClass != nullptr &&
          game_.buildNavalUnit(bestClass->id, yard->id, 0.0, error) &&
          !game_.navalUnits().empty()) {
        const NavalUnit& unit = game_.navalUnits().back();
        if (game_.orderNavalUnitAttack(unit.id, target->id, error)) {
          selectedNaval_ = {unit.id};
          attackMarkerBoatId_ = target->id;
          attackMarkerUntilMs_ = nowMs_ + 60000.0;
          const LatLng middle{(unit.position.lat + target->position.lat) * 0.5,
                              (unit.position.lng + target->position.lng) * 0.5};
          map_.centerOn(middle, 90.0f);
        }
      }
    }
  } else if (name == "sprites") {
    debugSprites_ = true;
  } else if (name == "research") {
    screen_ = Screen::Research;
    researchNeedsCenter_ = true;
  } else if (name == "government") {
    screen_ = Screen::Government;
  } else if (name == "commission") {
    startMenu_ = false;
    commissionOpen_ = true;
  } else {
    map_.resetView(2.2f);  // whole world, so a plotted route is visible end to end
  }
}

std::string App::debugStatus() const {
  std::ostringstream out;
  const char* screen = screen_ == Screen::Map       ? "map"
                       : screen_ == Screen::Fleet   ? "fleet"
                       : screen_ == Screen::FleetCommand ? "admiralty"
                       : screen_ == Screen::Government ? "government"
                                                    : "research";
  out << "region=" << regionTag(game_.playerRegion()) << " country=" << game_.playerCountryIso2()
      << " homePorts=" << game_.homeRegionPortCount()
      << " homeHulls=" << game_.homeRegionHullCount()
      << " rivals=";
  for (size_t index = 0; index < game_.factions().size(); ++index) {
    if (index != 0) out << ",";
    out << regionTag(game_.factions()[index].region) << ":" << game_.factions()[index].countryIso2;
  }
  out << " ";
  out << "screen=" << screen << " navOpen=" << (navigationOpen_ ? 1 : 0)
      << " selectedPort=" << (selectedPort_ != nullptr ? selectedPort_->id : 0) << " "
      << "money=" << static_cast<long long>(game_.money())
      << " pts=" << game_.researchPoints()
      << " ports=" << game_.ownedPortCount() << " vessels=" << game_.ownedVesselCount()
      << " naval=" << game_.navalUnitCount() << " fleets=" << game_.fleets().size()
      << " admirals=" << game_.hiredAdmiralCount() << " selected=" << selectedNaval_.size()
      << " killFeed=" << killFeed_.size()
      << " voyages=" << game_.voyages().size() << " departure=" << navDeparture_
      << " arrival=" << navArrival_ << " goods=" << navCargoCode_;
  if (!game_.voyages().empty()) {
    const ActiveVoyage& voyage = game_.voyages().front();
    out << " progress=" << voyage.progress << " km=" << voyage.distanceKm;
  }
  out << " projectiles=" << game_.projectiles().size();
  // The enemy powers, one line each: what they hold, what they have and what is afloat. It is
  // how a scripted run can be checked for the opponents' economy actually running.
  out << " rivals=" << game_.factions().size() << " merchants=" << game_.merchantRuns().size();
  for (size_t index = 0; index < game_.factions().size(); ++index) {
    const AIPlayer& power = game_.factions()[index];
    out << " [" << power.name << ":port=" << game_.factionHomePort(static_cast<int>(index))
        << ",money=" << static_cast<long long>(power.money)
        << ",pts=" << power.researchPoints << ",ships=" << game_.factionShipCount(index) << "]";
  }
  if (!game_.navalUnits().empty()) {
    const NavalUnit& unit = game_.navalUnits().front();
    const Vector2 screen = map_.project(unit.position);
    out << " unit0=" << unit.id << "@{lat=" << unit.position.lat << ",lng=" << unit.position.lng
        << ",screen=" << static_cast<int>(screen.x) << "," << static_cast<int>(screen.y)
        << ",hdg=" << static_cast<int>(unit.headingDeg) << ",hp=" << unit.health
        << ",target=" << unit.targetBoatId;
    for (const MountState& mount : unit.mounts) out << ",ammo=" << mount.ammo;
    out << "}";
  }
  return out.str();
}

// ---------------------------------------------------------------------------
// Messages
// ---------------------------------------------------------------------------

void App::drainMessages() {
  for (std::string& message : game_.takeMessages()) inbox_.push_back(std::move(message));
}

void App::recordKillFeed(const std::vector<CombatEvent>& events) {
  for (const CombatEvent& event : events) {
    if (event.kind != CombatEvent::Kind::Kill) continue;

    KillFeedEntry entry;
    entry.attacker = event.attackerName.empty() ? "Unknown" : event.attackerName;
    entry.victim = event.victimName.empty() ? "Unknown" : event.victimName;
    entry.attackerIsAlly = event.attackerIsAlly;
    entry.victimIsAlly = event.victimIsAlly;
    entry.expiresAtMs = nowMs_ + 7000.0;
    // Newest first, like a shooter's kill feed: the latest kill sits at the top and the older
    // lines slide down until they time out.
    killFeed_.insert(killFeed_.begin(), std::move(entry));
  }

  if (killFeed_.size() > 5) killFeed_.resize(5);
  killFeed_.erase(
      std::remove_if(killFeed_.begin(), killFeed_.end(),
                     [&](const KillFeedEntry& entry) { return entry.expiresAtMs <= nowMs_; }),
      killFeed_.end());
}

void App::drawKillFeed() {
  // A full-screen management plate would sit across the feed; leave it to the map and the
  // fleet screens rather than stacking HUD text on a modal.
  if (killFeed_.empty() || shipyardPortId_ != 0 || modulePopupPortId_ != 0) return;

  const float width = static_cast<float>(GetScreenWidth());
  // Sit clear of whichever right-hand panel is open. The navigation planner is the widest,
  // so it decides the edge; otherwise the port information plate does.
  float rightEdge = width - 14.0f;
  if (navigationOpen_) {
    rightEdge = width - 812.0f;
  } else if (selectedPort_ != nullptr) {
    rightEdge = width - 356.0f;
  }

  constexpr float kNameSize = 17.0f;
  constexpr float kPad = 10.0f;
  constexpr float kGap = 5.0f;
  const std::string verb = "sinks";
  const Vector2 verbSize = measureText(verb, kNameSize, FontWeight::SemiBold);
  const float lineHeight = measureText("Ag", kNameSize, FontWeight::Bold).y;
  const float boxHeight = std::max(30.0f, lineHeight + 10.0f);

  float y = kTopBar + 12.0f;
  for (const KillFeedEntry& entry : killFeed_) {
    const Color attackerColor = entry.attackerIsAlly ? kBlue : kRed;
    const Color victimColor = entry.victimIsAlly ? kBlue : kRed;

    const Vector2 attackerSize = measureText(entry.attacker, kNameSize, FontWeight::Bold);
    const Vector2 victimSize = measureText(entry.victim, kNameSize, FontWeight::Bold);
    const float contentWidth = attackerSize.x + verbSize.x + victimSize.x + kGap * 2.0f;
    const float boxWidth = contentWidth + kPad * 2.0f;

    // Fade the oldest lines out over their last second instead of letting them pop away,
    // and slide a fresh line in from its own right edge.
    const double ageMs = std::max(0.0, 7000.0 - static_cast<double>(entry.expiresAtMs - nowMs_));
    const float remaining = static_cast<float>(entry.expiresAtMs - nowMs_);
    const float alpha = std::clamp(remaining / 1000.0f, 0.0f, 1.0f);
    const float slide = (1.0f - anim::outCubic(static_cast<float>(ageMs / 180.0))) * 26.0f;
    const float x = std::max(8.0f, rightEdge - boxWidth) + slide;

    ui::floatPlate({x, y, boxWidth, boxHeight}, Fade(ui::pal::PlateHi, alpha));
    DrawRectangleRec({x + kPad, y + 1.0f, boxWidth - kPad * 2.0f, 1.0f},
                     Fade(attackerColor, alpha * 0.7f));

    const float textY = y + (boxHeight - lineHeight) * 0.5f;
    float textX = x + kPad;
    Color attackerTint = attackerColor;
    attackerTint.a = static_cast<unsigned char>(attackerTint.a * alpha);
    labelCentered(entry.attacker, {textX, textY, attackerSize.x, lineHeight}, kNameSize,
                  attackerTint, FontWeight::Bold);
    textX += attackerSize.x + kGap;

    Color verbTint = kMuted;
    verbTint.a = static_cast<unsigned char>(verbTint.a * alpha);
    labelCentered(verb, {textX, textY, verbSize.x, lineHeight}, kNameSize, verbTint,
                  FontWeight::SemiBold);
    textX += verbSize.x + kGap;

    Color victimTint = victimColor;
    victimTint.a = static_cast<unsigned char>(victimTint.a * alpha);
    labelCentered(entry.victim, {textX, textY, victimSize.x, lineHeight}, kNameSize, victimTint,
                  FontWeight::Bold);

    y += boxHeight + 4.0f;
  }
}

void App::drawMessages() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());

  if (!inbox_.empty()) {
    const Rectangle panel{width * 0.5f - 260.0f, height * 0.5f - 150.0f, 520.0f, 300.0f};
    raisedPanel(panel);
    const Rectangle header{panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f};
    headerStrip(header);
    label("DELIVERY", header.x + 22.0f, header.y + 6.0f, 18.0f, kGreen, FontWeight::Bold);
    // The queue position sits opposite the headline, so a pile-up of deliveries reads as a
    // queue rather than as one message behind another.
    label("1 OF " + std::to_string(inbox_.size()),
          header.x + header.width - measureText("1 OF " + std::to_string(inbox_.size()), 13.0f,
                                                FontWeight::Bold).x - 12.0f,
          header.y + 9.0f, 13.0f, kMuted, FontWeight::Bold);

    // Show the first message, wrapped.
    std::istringstream words(inbox_.front());
    std::string word;
    std::string line;
    float y = panel.y + 52.0f;
    while (words >> word) {
      const std::string candidate = line.empty() ? word : line + " " + word;
      if (measureText(candidate, 16.0f).x > panel.width - 36.0f) {
        label(line, panel.x + 18.0f, y, 16.0f, kText);
        y += 20.0f;
        line = word;
      } else {
        line = candidate;
      }
    }
    if (!line.empty()){
      // The source rect was the panel, not the image: sampling a 520x300 region from a much
      // smaller photo smeared its edge pixels. Crop the whole texture and fit it, keeping the
      // aspect ratio, into the 200x200 well beside the panel.
      const Texture2D* portrait = cachedPhoto("chat_clement.png");
      if (portrait != nullptr) {
        const Rectangle box{panel.x - 300.0f, panel.y, 200.0f, 200.0f};
        const float scale = std::min(box.width / static_cast<float>(portrait->width),
                                     box.height / static_cast<float>(portrait->height));
        const float drawWidth = static_cast<float>(portrait->width) * scale;
        const float drawHeight = static_cast<float>(portrait->height) * scale;
        DrawTexturePro(*portrait,
                       {0.0f, 0.0f, static_cast<float>(portrait->width),
                        static_cast<float>(portrait->height)},
                       {box.x + (box.width - drawWidth) * 0.5f,
                        box.y + (box.height - drawHeight) * 0.5f, drawWidth, drawHeight},
                       {0.0f, 0.0f}, 0.0f, WHITE);
      }
      label(line, panel.x + 18.0f, y, 16.0f, kText);
    }

    if (button({panel.x + panel.width - 130.0f, panel.y + panel.height - 46.0f, 112.0f, 32.0f},
               "Continue", true, true)) {
      inbox_.erase(inbox_.begin());
    }
  }

  drawToastStack();
}

void App::drawToastStack() {
  if (toastQueue_.empty()) return;
  const float screenWidth = static_cast<float>(GetScreenWidth());

  constexpr float kTextSize = 15.0f;
  constexpr float kBoxMaxWidth = 460.0f;
  constexpr double kEnterMs = 200.0;   // slide-in
  constexpr double kExitMs = 320.0;    // last moments fade
  constexpr float kMaxStack = 3.0f;    // no more than a shallow stack on screen

  float y = kTopBar + 10.0f;
  int shown = 0;
  for (const ToastEntry& entry : toastQueue_) {
    if (shown >= static_cast<int>(kMaxStack)) break;
    const double remainMs = entry.expiresAtMs - nowMs_;
    if (remainMs <= 0.0) continue;

    const double ageMs = std::max(0.0, nowMs_ - entry.bornMs);
    const float enter = anim::outCubic(static_cast<float>(ageMs / kEnterMs));
    const float alpha = enter * std::clamp(static_cast<float>(remainMs / kExitMs), 0.0f, 1.0f);
    if (alpha <= 0.01f) continue;

    // The severity marks its tone and its glyph: four grades, never decorative.
    const Color tone = severityTone(entry.severity);
    std::vector<std::string> lines = wrapText(entry.text, kTextSize, kBoxMaxWidth - 56.0f);
    if (lines.size() > 2) lines.resize(2);
    float textWidth = 80.0f;
    for (const std::string& line : lines) {
      textWidth = std::max(textWidth, measureText(line, kTextSize, FontWeight::SemiBold).x);
    }
    const float boxWidth = std::clamp(textWidth + 56.0f, 200.0f, kBoxMaxWidth);
    const float boxHeight = 14.0f + static_cast<float>(lines.size()) * 17.0f + 14.0f;
    const float boxX = (screenWidth - boxWidth) * 0.5f;
    const float boxY = y - (1.0f - enter) * 10.0f;
    const Rectangle box{boxX, boxY, boxWidth, boxHeight};

    ui::floatPlate(box, Fade(ui::pal::PlateHi, 0.9f * alpha));

    // The mark: a plotted circle for information, a check for success, and the wedge and
    // diamond that carry the warning's exclamation.
    const float gx = box.x + 20.0f;
    const float gy = box.y + 10.0f + static_cast<float>(lines.size()) * 8.5f;
    switch (entry.severity) {
      case kToastGood:
        if (drawIconByName("ui_good", {gx - 8.0f, gy - 8.0f, 16.0f, 16.0f}, Fade(tone, alpha))) {
          break;
        }
        DrawLineEx({gx - 5.0f, gy - 0.5f}, {gx - 1.0f, gy + 3.5f}, 1.8f, Fade(tone, alpha));
        DrawLineEx({gx - 1.0f, gy + 3.5f}, {gx + 5.0f, gy - 4.0f}, 1.8f, Fade(tone, alpha));
        break;
      case kToastWarn:
        DrawTriangle({gx, gy - 6.0f}, {gx - 6.0f, gy + 4.0f}, {gx + 6.0f, gy + 4.0f},
                     Fade(tone, alpha));
        DrawRectangleRec({gx - 1.0f, gy - 2.0f, 2.0f, 4.0f}, Fade(ui::pal::Hull, alpha));
        DrawRectangleRec({gx - 1.0f, gy + 2.4f, 2.0f, 2.0f}, Fade(ui::pal::Hull, alpha));
        break;
      case kToastAlarm:
        if (drawIconByName("ui_alarm", {gx - 8.0f, gy - 8.0f, 16.0f, 16.0f}, Fade(tone, alpha))) {
          break;
        }
        DrawPoly({gx, gy}, 4, 6.2f, 45.0f, Fade(tone, alpha));
        DrawRectangleRec({gx - 1.0f, gy - 2.4f, 2.0f, 4.0f}, Fade(ui::pal::Hull, alpha));
        DrawRectangleRec({gx - 1.0f, gy + 2.2f, 2.0f, 2.0f}, Fade(ui::pal::Hull, alpha));
        break;
      default:
        if (drawIconByName("ui_info", {gx - 8.0f, gy - 8.0f, 16.0f, 16.0f}, Fade(tone, alpha))) {
          break;
        }
        DrawCircleLinesV({gx, gy}, 5.0f, Fade(tone, alpha));
        DrawCircleV({gx, gy - 2.5f}, 1.2f, Fade(tone, alpha));
        DrawRectangleRec({gx - 1.0f, gy + 0.5f, 2.0f, 3.5f}, Fade(tone, alpha));
        break;
    }

    float textY = box.y + 8.0f;
    for (const std::string& line : lines) {
      label(line, box.x + 38.0f, textY, kTextSize, Fade(ui::pal::Text, alpha),
            FontWeight::SemiBold);
      textY += 17.0f;
    }

    // A thin remainder rule along the foot: the entry's own stay, draining to the right.
    const float remainFraction = std::clamp(
        static_cast<float>(remainMs / (toastQueue_.size() == 1 ? 4200.0 : 2400.0)), 0.0f, 1.0f);
    const Rectangle track{box.x + 10.0f, box.y + box.height - 5.0f, box.width - 20.0f, 2.0f};
    DrawRectangleRec(track, Fade(ui::pal::Well, alpha));
    DrawRectangleRec({track.x, track.y, track.width * remainFraction, 2.0f},
                     Fade(tone, alpha * 0.9f));

    y += boxHeight + 8.0f;
    ++shown;
  }
}

void App::showToast(const std::string& text, int severity) {
  // Cap the queue at 4 entries so a burst of events never creates a minutes-long backlog.
  constexpr size_t kMaxToasts = 4;
  if (toastQueue_.size() >= kMaxToasts) return;
  // The first message earns the longest hold; the rest of a burst chains in behind it with a
  // shorter stay, so a busy frame still plays the stack front to back.
  const double hold = toastQueue_.empty() ? 4200.0 : 2400.0;
  const double start = toastQueue_.empty() ? nowMs_ : toastQueue_.back().expiresAtMs;
  toastQueue_.push_back({severity, text, nowMs_, start + hold});
}

void App::setTooltip(Vector2 anchor, const std::string& text, const std::string& title,
                     float maxWidth) {
  // Dwell bookkeeping: the same body under the pointer keeps its clock, so a pointer
  // wandering a few pixels cannot reset the wait. A changed body restarts it.
  const std::string id = title + '\x1f' + text + '\x1f' +
                         std::to_string(static_cast<int>(maxWidth));
  if (id != tooltipId_) {
    tooltipId_ = id;
    tooltipIdAtMs_ = nowMs_;
  }
  queuedTooltip_.anchor = anchor;
  queuedTooltip_.text = text;
  queuedTooltip_.title = title;
  queuedTooltip_.maxWidth = maxWidth;
  queuedTooltip_.active = true;
}

void App::drawQueuedTooltip() {
  if (!queuedTooltip_.active || queuedTooltip_.text.empty()) return;

  // The dwell gate: 230 ms of a steady pointer before the card is worth the screen space,
  // then a quick rise into place rather than a pop.
  const double steadyMs = nowMs_ - tooltipIdAtMs_;
  if (steadyMs < 230.0) return;
  const float appear = anim::outCubic(static_cast<float>((steadyMs - 230.0) / 110.0));
  if (appear <= 0.0f) return;

  const float screenWidth = static_cast<float>(GetScreenWidth());
  const float screenHeight = static_cast<float>(GetScreenHeight());
  const float width = std::max(160.0f, queuedTooltip_.maxWidth);
  const std::vector<std::string> lines = wrapText(queuedTooltip_.text, 13.0f, width - 26.0f);
  const float headerH = queuedTooltip_.title.empty() ? 0.0f : 26.0f;
  const float height = 14.0f + headerH + static_cast<float>(lines.size()) * 16.0f;

  float x = queuedTooltip_.anchor.x + 14.0f;
  if (x + width > screenWidth - 8.0f) x = queuedTooltip_.anchor.x - width - 14.0f;
  x = std::clamp(x, 8.0f, std::max(8.0f, screenWidth - width - 8.0f));

  float y = queuedTooltip_.anchor.y + 14.0f;
  if (y + height > screenHeight - kBottomBar - 6.0f) y = queuedTooltip_.anchor.y - height - 10.0f;
  y = std::clamp(y, kTopBar + 6.0f,
                 std::max(kTopBar + 6.0f, screenHeight - kBottomBar - height - 6.0f));
  y -= (1.0f - appear) * 4.0f;

  const Rectangle box{x, y, width, height};
  ui::floatPlate(box, Fade(ui::pal::PlateHi, 0.95f * appear));
  DrawRectangleRec({box.x + 10.0f, box.y + 1.0f, box.width - 20.0f, 1.0f},
                   Fade(ui::pal::Brass, appear));
  drawIconByName("ui_info", {box.x + 8.0f, box.y + 8.0f, 15.0f, 15.0f},
                 Fade(kAccent, appear));

  float textY = box.y + 6.0f;
  if (!queuedTooltip_.title.empty()) {
    label(trimTo(queuedTooltip_.title, 36), box.x + 10.0f, box.y + 5.0f, 13.0f,
          Fade(kAccent, appear), FontWeight::Bold);
    textY += 24.0f;
  }
  for (const std::string& line : lines) {
    label(line, box.x + 10.0f, textY, 13.0f, Fade(ui::pal::Text, 0.88f * appear));
    textY += 16.0f;
  }
}

// ---------------------------------------------------------------------------
// Region commission
// ---------------------------------------------------------------------------

void App::drawCommission() {
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());

  // The commission uses the same painted chart scene as the title screen, under a heavier
  // wash: it is the same desk, one step further into the war.
  const MenuArt art = pickMenuArt();
  const Texture2D* picture = art.path.empty() ? nullptr : cachedPhoto(art.path);
  if (picture != nullptr) {
    drawCover(*picture, {0.0f, 0.0f, width, height});
  } else {
    drawPaintedSeascape(art, {0.0f, 0.0f, width, height});
  }
  DrawRectangle(0, 0, static_cast<int>(width), static_cast<int>(height),
                Fade(Color{4, 9, 12, 255}, 0.80f));

  // Harbour counts by country and by theatre, built once a frame: the commission is a static
  // screen, and 2,900 rows is nothing next to the chart itself.
  std::unordered_map<std::string, int> countryPorts;
  int regionPorts[kRegionCount] = {};
  for (const Port& port : catalog_.ports()) {
    if (!port.hasPosition() || port.country.empty()) continue;
    ++countryPorts[port.country];
    ++regionPorts[static_cast<int>(regionForCountryIso2(port.country))];
  }
  int regionNations[kRegionCount] = {};
  for (const auto& entry : countryPorts) {
    ++regionNations[static_cast<int>(regionForCountryIso2(entry.first))];
  }

  const float margin = std::max(24.0f, width * 0.03f);
  float y = 30.0f;
  label("REGION COMMISSION", margin, y, 32.0f, kAccent, FontWeight::Bold);
  y += 40.0f;
  label("Every power enters the war as one theatre. No two powers may claim the same region.",
        margin, y, 14.0f, kText, FontWeight::SemiBold);
  y += 28.0f;
  DrawLineEx({margin, y}, {width - margin, y}, 1.0f, Fade(kAccent, 0.6f));

  if (button({width - margin - 112.0f, 30.0f, 112.0f, 34.0f}, "Back", true)) {
    commissionOpen_ = false;
    startMenu_ = true;
    return;
  }

  const float contentTop = y + 18.0f;
  const float leftWidth = std::min(660.0f, width * 0.47f);
  const float gap = 12.0f;
  const float cardW = (leftWidth - gap * 2.0f) / 3.0f;
  const float cardH = 88.0f;
  const Vector2 mouse = GetMousePosition();

  for (int i = 0; i < kRegionCount; ++i) {
    const Region region = static_cast<Region>(i);
    const Rectangle card{margin + static_cast<float>(i % 3) * (cardW + gap),
                         contentTop + static_cast<float>(i / 3) * (cardH + gap), cardW, cardH};
    const bool selected = commissionRegion_ == region;
    const bool hovered = CheckCollisionPointRec(mouse, card);
    ui::fillChamfered(card, 4.0f,
                      selected ? ui::pal::SelectedRow
                               : (hovered ? ui::pal::HoverRow : ui::pal::Well));
    ui::outlineChamfered(card, 4.0f,
                         selected ? ui::pal::BrassHi : ui::pal::PlateLo);

    label(regionName(region), card.x + 12.0f, card.y + 8.0f, 17.0f,
          selected ? kAccent : kText, FontWeight::Bold);
    label(regionTag(region), card.x + card.width - 12.0f -
                                  measureText(regionTag(region), 10.0f, FontWeight::Bold).x,
          card.y + 11.0f, 10.0f, kMuted, FontWeight::Bold);
    label(std::to_string(regionNations[i]) + " NATIONS  |  " +
              std::to_string(regionPorts[i]) + " PORTS",
          card.x + 12.0f, card.y + 32.0f, 10.0f, kMuted, FontWeight::SemiBold);
    const std::vector<std::string> waters =
        wrapText(regionWaters(region), 10.0f, card.width - 22.0f);
    float lineY = card.y + 48.0f;
    for (size_t line = 0; line < waters.size() && line < 2; ++line) {
      label(waters[line], card.x + 12.0f, lineY, 10.0f, kMuted);
      lineY += 13.0f;
    }

    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      if (commissionRegion_ != region) {
        commissionRegion_ = region;
        commissionCountry_.clear();
        commissionNationScroll_ = 0.0f;
      }
      clickConsumed_ = true;
    }
  }

  // --- The nation list of the selected theatre --------------------------------
  struct NationRow {
    std::string iso2;
    std::string name;
    int ports = 0;
  };
  std::vector<NationRow> nations;
  for (const auto& entry : countryPorts) {
    if (regionForCountryIso2(entry.first) != commissionRegion_) continue;
    std::string name = catalog_.countryNameFor(entry.first);
    if (name.empty()) name = entry.first;
    nations.push_back({entry.first, name, entry.second});
  }
  std::sort(nations.begin(), nations.end(), [](const NationRow& a, const NationRow& b) {
    if (a.ports != b.ports) return a.ports > b.ports;
    return a.name < b.name;
  });

  const float panelX = margin + leftWidth + 16.0f;
  const Rectangle panel{panelX, contentTop, width - panelX - margin,
                        height - contentTop - 22.0f};
  raisedPanel(panel);
  headerStrip({panel.x + 4.0f, panel.y + 4.0f, panel.width - 8.0f, 30.0f});
  label(regionName(commissionRegion_), panel.x + 20.0f, panel.y + 7.0f, 18.0f, kText,
        FontWeight::Bold);
  label(std::to_string(nations.size()) + " NATIONS",
        panel.x + panel.width - 20.0f -
            measureText(std::to_string(nations.size()) + " NATIONS", 11.0f, FontWeight::Bold).x,
        panel.y + 11.0f, 11.0f, kMuted, FontWeight::Bold);

  const float listTop = panel.y + 44.0f;
  const Rectangle list{panel.x + 6.0f, listTop, panel.width - 12.0f,
                       panel.y + panel.height - listTop - 54.0f};
  const float rowHeight = 34.0f;
  const float total = static_cast<float>(nations.size()) * rowHeight;
  if (CheckCollisionPointRec(mouse, list)) {
    commissionNationScroll_ -= GetMouseWheelMove() * 48.0f;
  }
  commissionNationScroll_ =
      std::max(0.0f, std::min(std::max(0.0f, total - list.height), commissionNationScroll_));

  sunkenPanel(list);
  BeginScissorMode(static_cast<int>(list.x), static_cast<int>(list.y),
                   static_cast<int>(list.width), static_cast<int>(list.height));
  const int firstVisible = static_cast<int>(commissionNationScroll_ / rowHeight);
  const int lastVisible = std::min(
      static_cast<int>(nations.size()) - 1,
      firstVisible + static_cast<int>(list.height / rowHeight) + 2);
  for (int i = std::max(0, firstVisible); i <= lastVisible; ++i) {
    const NationRow& row = nations[static_cast<size_t>(i)];
    const Rectangle bounds{list.x + 4.0f, list.y + static_cast<float>(i) * rowHeight -
                                                commissionNationScroll_ + 2.0f,
                           list.width - 8.0f, rowHeight - 4.0f};
    const bool selected = commissionCountry_ == row.iso2;
    const bool hovered = CheckCollisionPointRec(mouse, bounds);
    ui::listRow(bounds, selected, hovered);
    if (const Texture2D* flag = flagForOrigin(row.name)) {
      drawFlag(*flag, {bounds.x + 8.0f, bounds.y + 8.0f, 30.0f, 17.0f});
    }
    label(trimTo(row.name, 30), bounds.x + 46.0f, bounds.y + 7.0f, 14.0f,
          selected ? kAccent : kText, selected ? FontWeight::Bold : FontWeight::SemiBold);
    const std::string ports = std::to_string(row.ports) + " PORTS";
    label(ports, bounds.x + bounds.width - 10.0f -
                     measureText(ports, 10.0f, FontWeight::Bold).x,
          bounds.y + 10.0f, 10.0f, kMuted, FontWeight::Bold);

    if (hovered && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
      commissionCountry_ = row.iso2;
      clickConsumed_ = true;
    }
  }
  EndScissorMode();

  if (nations.empty()) {
    label("The catalogue holds no harbour in this theatre.", list.x + 10.0f, list.y + 10.0f,
          13.0f, kMuted);
  }

  const float footerY = panel.y + panel.height - 44.0f;
  std::string flagLine = "Choose a nation to commission.";
  if (!commissionCountry_.empty()) {
    std::string name = catalog_.countryNameFor(commissionCountry_);
    if (name.empty()) name = commissionCountry_;
    flagLine = "Flag nation: " + name + "  -  " + regionName(commissionRegion_);
  }
  label(trimTo(flagLine, 60), panel.x + 16.0f, footerY + 10.0f, 13.0f,
        commissionCountry_.empty() ? kMuted : kAccent, FontWeight::SemiBold);
  if (button({panel.x + panel.width - 232.0f, footerY, 216.0f, 34.0f}, "Assume command",
             !commissionCountry_.empty(), true)) {
    game_.newGame(commissionRegion_, commissionCountry_);
    combat_.reset();
    commissionOpen_ = false;
    selectedPort_ = nullptr;
    selectedNaval_.clear();
    navigationOpen_ = false;
    claimListOpen_ = false;
    indexPanelOpen_ = false;
    shipyardPortId_ = 0;
    modulePopupPortId_ = 0;
    armamentPortId_ = 0;
    infoVessel_ = nullptr;
    focusField_ = -1;
    screen_ = Screen::Map;
    map_.resetView(2.4f);
    if (const Port* starter = catalog_.portById(game_.starterPortId())) {
      map_.centerOn(starter->position, 7.5f);
    }
    showToast(std::string(catalog_.countryNameFor(commissionCountry_)) + " commissioned for " +
                  regionName(commissionRegion_) + ".",
              kToastGood);
  }
}

// ---------------------------------------------------------------------------
// Government
// ---------------------------------------------------------------------------

void App::drawGovernmentScreen() {
  mapInputAvailable_ = false;
  const float width = static_cast<float>(GetScreenWidth());
  const float height = static_cast<float>(GetScreenHeight());
  const float top = kTopBar + 12.0f;
  const float bottom = height - kBottomBar - 12.0f;
  const float leftWidth = std::min(430.0f, (width - 32.0f) * 0.35f);
  const Rectangle left{16.0f, top, leftWidth, bottom - top};
  const Rectangle right{16.0f + leftWidth + 14.0f, top, width - 32.0f - leftWidth - 14.0f,
                        bottom - top};
  const Government& gov = game_.government();

  auto percentText = [](double value, bool signedValue) {
    const long long percent = static_cast<long long>(std::llround(value * 100.0));
    return (signedValue && percent >= 0 ? "+" : "") + std::to_string(percent) + "%";
  };

  // --- The commission card ----------------------------------------------------
  raisedPanel(left);
  headerStrip({left.x + 4.0f, left.y + 4.0f, left.width - 8.0f, 30.0f});
  label("THEATRE COMMISSION", left.x + 20.0f, left.y + 5.0f, 15.0f, kText, FontWeight::Bold);
  label(regionTag(game_.playerRegion()),
        left.x + left.width - 20.0f -
            measureText(regionTag(game_.playerRegion()), 11.0f, FontWeight::Bold).x,
        left.y + 10.0f, 11.0f, kAccent, FontWeight::Bold);

  float y = left.y + 46.0f;
  if (const Texture2D* flag = flagForOrigin(game_.playerCountryName())) {
    drawFlag(*flag, {left.x + left.width - 80.0f, y, 60.0f, 34.0f});
  }
  label(regionName(game_.playerRegion()), left.x + 18.0f, y, 27.0f, kAccent,
        FontWeight::Bold);
  y += 34.0f;
  label(game_.playerCountryName(), left.x + 18.0f, y, 17.0f, kText, FontWeight::SemiBold);
  y += 22.0f;
  for (const std::string& line :
       wrapText(regionWaters(game_.playerRegion()), 11.0f, left.width - 36.0f)) {
    label(line, left.x + 18.0f, y, 11.0f, kMuted);
    y += 14.0f;
  }

  y += 6.0f;
  const Rectangle sums{left.x + 14.0f, y, left.width - 28.0f, 56.0f};
  sunkenPanel(sums);
  label("CABINET EFFECT", sums.x + 10.0f, sums.y + 6.0f, 10.0f, kMuted, FontWeight::Bold);
  label("TRADE " + percentText(gov.tradeBonus(), true) + "    GUNS " +
            percentText(gov.damageBonus(), true) + "    DEFENCE " +
            percentText(gov.defenceBonus(), true),
        sums.x + 10.0f, sums.y + 20.0f, 11.0f, kText, FontWeight::SemiBold);
  label("RESEARCH " + percentText(gov.researchBonus(), true) + "    SOLIDARITY x" +
            std::to_string(gov.solidarity()).substr(0, 4),
        sums.x + 10.0f, sums.y + 36.0f, 11.0f, kText, FontWeight::SemiBold);
  y += 68.0f;

  // --- Regional standing ------------------------------------------------------
  sectionTitle("REGIONAL STANDING", left.x + 16.0f, y, left.width - 32.0f);
  y += 24.0f;
  const RegionStanding standing = game_.regionStanding();
  for (int i = 0; i < kRegionCount; ++i) {
    const Region region = static_cast<Region>(i);
    const double share = standing.share(region);
    const bool home = region == game_.playerRegion();
    label(trimTo(regionName(region), 16), left.x + 16.0f, y, 12.0f,
          home ? kAccent : kMuted, home ? FontWeight::Bold : FontWeight::Regular);
    const Rectangle track{left.x + 148.0f, y + 4.0f, 112.0f, 6.0f};
    DrawRectangleRec(track, ui::pal::Well);
    DrawRectangleRec({track.x, track.y, track.width * static_cast<float>(share), track.height},
                     home ? ui::pal::Player : ui::pal::PlateHi);
    const std::string figures =
        std::to_string(static_cast<int>(std::lround(share * 100.0))) + "%  " +
        std::to_string(standing.ports[i]);
    label(figures, left.x + left.width - 18.0f -
                       measureText(figures, 11.0f, FontWeight::Bold).x,
          y, 11.0f, home ? kAccent : kMuted, FontWeight::Bold);
    y += 20.0f;
  }
  label("Held harbours by theatre, of " + std::to_string(standing.total) + " in play.",
        left.x + 16.0f, y + 2.0f, 10.0f, kMuted);
  y += 22.0f;

  // --- Home-region assets -----------------------------------------------------
  sectionTitle("HOME-REGION ASSETS", left.x + 16.0f, y, left.width - 32.0f);
  y += 24.0f;
  const int homePorts = game_.homeRegionPortCount();
  const int homeHulls = game_.homeRegionHullCount();
  label(std::to_string(homePorts) + " PORTS", left.x + 16.0f, y, 14.0f, kBlue,
        FontWeight::Bold);
  label("+2% freight and +0.5 research each, scaled by solidarity", left.x + 16.0f,
        y + 18.0f, 10.0f, kMuted);
  y += 36.0f;
  label(std::to_string(homeHulls) + " HULLS", left.x + 16.0f, y, 14.0f, kGreen,
        FontWeight::Bold);
  label("+1.5% gun damage and hull defence each, scaled by solidarity", left.x + 16.0f,
        y + 18.0f, 10.0f, kMuted);
  y += 36.0f;
  label("TRADE x" + std::to_string(game_.regionTradeMultiplier()).substr(0, 4) +
            "    REGION WINS BY HOLDING MORE HARBOURS",
        left.x + 16.0f, y, 10.0f, kAccent, FontWeight::Bold);

  // --- The cabinet ------------------------------------------------------------
  const float gap = 12.0f;
  const float cardW = (right.width - gap) * 0.5f;
  const float cardH = 196.0f;
  const Vector2 mouse = GetMousePosition();
  for (int i = 0; i < kOfficeCount; ++i) {
    const Office office = static_cast<Office>(i);
    const GovernmentMember* member = gov.memberFor(office);
    const Rectangle card{right.x + static_cast<float>(i % 2) * (cardW + gap),
                         right.y + static_cast<float>(i / 2) * (cardH + gap), cardW, cardH};
    raisedPanel(card);
    headerStrip({card.x + 4.0f, card.y + 4.0f, card.width - 8.0f, 26.0f});
    label(trimTo(officeTitle(office), 26), card.x + 14.0f, card.y + 8.0f, 12.0f, kAccent,
          FontWeight::Bold);
    label(officeName(office), card.x + card.width - 14.0f -
                                  measureText(officeName(office), 10.0f, FontWeight::Bold).x,
          card.y + 10.0f, 10.0f, kMuted, FontWeight::Bold);

    if (member == nullptr) {
      label("Seat vacant.", card.x + 14.0f, card.y + 48.0f, 14.0f, kMuted);
      continue;
    }

    float cardY = card.y + 40.0f;
    label(trimTo(member->fullName(), 30), card.x + 14.0f, cardY, 18.0f, kText,
          FontWeight::Bold);
    cardY += 22.0f;
    label(trimTo(member->nationality, 28) + "  |  " + moneyText(member->salary) + " salary",
          card.x + 14.0f, cardY, 10.0f, kMuted);
    cardY += 18.0f;

    const float competence = static_cast<float>(member->competence) / 100.0f;
    label("COMPETENCE " + std::to_string(member->competence), card.x + 14.0f, cardY, 10.0f,
          kMuted, FontWeight::Bold);
    ui::segBar({card.x + 14.0f, cardY + 13.0f, card.width - 28.0f, 6.0f}, competence,
               competence >= 0.6f ? kGreen : (competence >= 0.4f ? kGold : kRed), 12);
    cardY += 26.0f;

    float chipX = card.x + 14.0f;
    for (const auto& trait : member->traits) {
      const TraitInfo* info = traitInfo(trait.first);
      const std::string text =
          std::string(info != nullptr ? info->label : trait.first.c_str()) + " " +
          std::to_string(trait.second);
      const float chipW = measureText(text, 10.0f, FontWeight::Bold).x + 12.0f;
      if (chipX + chipW > card.x + card.width - 14.0f) break;
      ui::outlineChamfered({chipX, cardY, chipW, 16.0f}, 3.0f, ui::pal::PlateHi);
      label(text, chipX + 6.0f, cardY + 3.0f, 10.0f, kText, FontWeight::Bold);
      chipX += chipW + 5.0f;
    }
    cardY += 24.0f;

    const std::vector<std::string> effect =
        wrapText(memberEffect(*member), 10.0f, card.width - 28.0f);
    for (size_t line = 0; line < effect.size() && line < 2; ++line) {
      label(effect[line], card.x + 14.0f, cardY, 10.0f, kMuted);
      cardY += 13.0f;
    }

    const double cost = game_.ministerReplaceCost(office);
    if (button({card.x + 14.0f, card.y + card.height - 36.0f, card.width - 28.0f, 26.0f},
               "Replace  " + moneyText(cost), game_.money() >= cost)) {
      std::string error;
      if (game_.replaceMinister(office, error)) {
        showToast("Cabinet reshuffled.", kToastGood);
      } else {
        showToast(error, kToastAlarm);
      }
      clickConsumed_ = true;
    }
  }

  // --- Rival commissions ------------------------------------------------------
  const float rivalsTop = right.y + 2.0f * cardH + gap + 12.0f;
  const Rectangle rivals{right.x, rivalsTop, right.width, right.y + right.height - rivalsTop};
  raisedPanel(rivals);
  headerStrip({rivals.x + 4.0f, rivals.y + 4.0f, rivals.width - 8.0f, 28.0f});
  label("RIVAL COMMISSIONS", rivals.x + 20.0f, rivals.y + 5.0f, 15.0f, kText,
        FontWeight::Bold);
  label("NO TWO POWERS SHARE A THEATRE",
        rivals.x + rivals.width - 20.0f -
            measureText("NO TWO POWERS SHARE A THEATRE", 10.0f, FontWeight::Bold).x,
        rivals.y + 10.0f, 10.0f, kMuted, FontWeight::Bold);

  float rivalY = rivals.y + 42.0f;
  for (size_t i = 0; i < game_.factions().size(); ++i) {
    const AIPlayer& power = game_.factions()[i];
    const Rectangle row{rivals.x + 8.0f, rivalY, rivals.width - 16.0f, 34.0f};
    ui::fillChamfered(row, 3.0f, ui::pal::Well);
    ui::outlineChamfered(row, 3.0f, ui::pal::PlateLo);
    label(regionTag(power.region), row.x + 10.0f, row.y + 8.0f, 11.0f, kAccent,
          FontWeight::Bold);
    label(trimTo(power.countryName.empty() ? power.name : power.countryName, 24),
          row.x + 52.0f, row.y + 6.0f, 14.0f, kText, FontWeight::Bold);
    const int home = game_.factionHomePort(static_cast<int>(i));
    const Port* homePort = catalog_.portById(home);
    std::string homeLine = regionName(power.region);
    if (homePort != nullptr) homeLine += "  |  HOME " + homePort->name;
    label(trimTo(homeLine, 46), row.x + 52.0f, row.y + 21.0f, 10.0f, kMuted);
    rivalY += 38.0f;
  }
  label("A theatre wins by holding more of the world's harbours than any other.",
        rivals.x + 12.0f, rivals.y + rivals.height - 22.0f, 10.0f, kMuted);
}

}  // namespace sea
