#include "fonts.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "data.h"  // resolveDataFile

namespace sea {
namespace {

constexpr int kFontCount = 8;

const char* kPrimaryFiles[kFontCount] = {
    "fonts/Eurostile-Regular.ttf",         // Regular
    "fonts/Eurostile-Medium.ttf",          // SemiBold
    "fonts/Eurostile-Bold.ttf",            // Bold
    "fonts/Eurostile-BoldExtended.ttf",    // Display
    "fonts/Eurostile-Bold.ttf",            // Header
    "fonts/Eurostile-Regular.ttf",         // Italic
    "fonts/Eurostile-Condensed.ttf",       // Mono
    "fonts/Eurostile-Condensed.ttf"        // Condensed
};

const char* kFallbackFiles[kFontCount] = {
    "fonts/Michroma-Regular.ttf",
    "fonts/Orbitron-Medium.ttf",
    "fonts/Orbitron-Bold.ttf",
    "fonts/Michroma-Regular.ttf",
    "fonts/Orbitron-Bold.ttf",
    "fonts/Eurostile-Regular.ttf",
    "fonts/BarlowCondensed-SemiBold.ttf"
};

const char* kSecondFallbackFiles[kFontCount] = {
    "fonts/BarlowCondensed-Regular.ttf",
    "fonts/BarlowCondensed-SemiBold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Regular.ttf",
    "fonts/BarlowCondensed-Regular.ttf",
    "fonts/BarlowCondensed-SemiBold.ttf"
};

/// Letter spacing, in pixels
constexpr float kSpacing = 1.0f;

/// Glyph sizes are rounded to whole pixels. Minimum 14px floor guarantees legibility across all panels.
int snappedSize(float pixelSize) {
  if (!std::isfinite(pixelSize)) return 16;
  return std::clamp(static_cast<int>(std::lround(pixelSize)), 14, 200);
}

/// ASCII, Latin-1, Latin Extended-A, plus tactical, mathematical and nautical symbols.
std::vector<int>& codepoints() {
  static std::vector<int> list = [] {
    std::vector<int> built;
    built.reserve(450);
    for (int c = 0x20; c <= 0x7E; ++c) built.push_back(c);
    for (int c = 0xA0; c <= 0x17F; ++c) built.push_back(c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
                  0x20AC, 0x2264, 0x2265, 0x00B7, 0x00B0, 0x00B1, 0x00D7, 0x00F7,
                  0x2212, 0x2190, 0x2191, 0x2192, 0x2193, 0x2194, 0x2195, 0x2196,
                  0x2197, 0x2198, 0x2199, 0x25A0, 0x25A1, 0x25C6, 0x25C7, 0x25CF,
                  0x25CB, 0x25B2, 0x25BC}) {
      built.push_back(c);
    }
    return built;
  }();
  return list;
}

}  // namespace

void FontBook::load() {
  for (int index = 0; index < kFontCount; ++index) {
    path_[index] = resolveDataFile(kPrimaryFiles[index]);
    if (GetFileLength(path_[index].c_str()) <= 0) {
      // Try first fallback
      path_[index] = resolveDataFile(kFallbackFiles[index]);
      if (GetFileLength(path_[index].c_str()) <= 0) {
        // Try second fallback
        path_[index] = resolveDataFile(kSecondFallbackFiles[index]);
        if (GetFileLength(path_[index].c_str()) <= 0) {
          TraceLog(LOG_WARNING, "FONT: %s and fallbacks missing; using built-in font", kPrimaryFiles[index]);
          path_[index].clear();
        }
      }
    }
  }
}

const Font& FontBook::get(FontWeight weight, float pixelSize) {
  const int index = std::clamp(static_cast<int>(weight), 0, kFontCount - 1);
  const int size = snappedSize(pixelSize);
  const int key = index * 1000 + size;

  const auto cached = cache_.find(key);
  if (cached != cache_.end()) return cached->second;

  Font font{};
  if (!path_[index].empty()) {
    font = LoadFontEx(path_[index].c_str(), size, codepoints().data(),
                      static_cast<int>(codepoints().size()));
  }

  const Font builtIn = GetFontDefault();
  if (font.texture.id == 0 || font.texture.id == builtIn.texture.id) {
    font = builtIn;
  } else {
    SetTextureFilter(font.texture, TEXTURE_FILTER_BILINEAR);
  }

  return cache_.emplace(key, font).first->second;
}

Vector2 FontBook::measure(const std::string& text, float pixelSize, FontWeight weight) {
  return MeasureTextEx(get(weight, pixelSize), text.c_str(), pixelSize, kSpacing);
}

void FontBook::draw(const std::string& text, float x, float y, float pixelSize, Color color,
                    FontWeight weight) {
  DrawTextEx(get(weight, pixelSize), text.c_str(), {x, y}, pixelSize, kSpacing, color);
}

void FontBook::drawTabular(const std::string& text, float x, float y, float pixelSize,
                           Color color, FontWeight weight, float cellWidth) {
  const Font& font = get(weight, pixelSize);
  // The digit cell is the widest numeral in the face plus a hair of air. An arbitrary
  // fraction of the point size used to be used here, which on a condensed face left a visible
  // gap between every digit ("$4,5 0 0"). Measuring the face keeps the figures tight while
  // still landing every numeral on the same advance, so readouts do not wobble as they tick.
  float digitWidth = 0.0f;
  for (char digit = '0'; digit <= '9'; ++digit) {
    const char buf[2] = {digit, '\0'};
    digitWidth = std::max(digitWidth, MeasureTextEx(font, buf, pixelSize, 0.0f).x);
  }
  const float advance =
      (cellWidth > 0.0f) ? cellWidth : digitWidth + std::max(0.5f, pixelSize * 0.03f);
  float currentX = x;

  for (char ch : text) {
    const char buf[2] = {ch, '\0'};
    if (ch >= '0' && ch <= '9') {
      DrawTextEx(font, buf, {currentX, y}, pixelSize, 0.0f, color);
      currentX += advance;
    } else {
      DrawTextEx(font, buf, {currentX, y}, pixelSize, 0.0f, color);
      currentX += MeasureTextEx(font, buf, pixelSize, 0.0f).x + kSpacing;
    }
  }
}

void FontBook::drawOutlined(const std::string& text, float x, float y, float pixelSize,
                            Color color, Color outline, FontWeight weight, float thickness) {
  const Font& font = get(weight, pixelSize);
  const float t = std::max(1.0f, thickness);

  for (float dx = -t; dx <= t; dx += t) {
    for (float dy = -t; dy <= t; dy += t) {
      if (dx == 0.0f && dy == 0.0f) continue;
      DrawTextEx(font, text.c_str(), {x + dx, y + dy}, pixelSize, kSpacing, outline);
    }
  }
  DrawTextEx(font, text.c_str(), {x, y}, pixelSize, kSpacing, color);
}

}  // namespace sea
