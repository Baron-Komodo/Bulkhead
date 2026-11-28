#include "fonts.h"

#include <algorithm>
#include <cmath>
#include <vector>

#include "data.h"  // resolveDataFile

namespace sea {
namespace {

constexpr int kFontCount = 7;

const char* kPrimaryFiles[kFontCount] = {
    "fonts/AlegreyaSans-Regular.ttf",         // Regular
    "fonts/BarlowSemiCondensed-SemiBold.ttf",  // SemiBold
    "fonts/Cinzel.ttf",                       // Bold
    "fonts/Cinzel.ttf",                       // Display
    "fonts/CrimsonPro.ttf",                   // Header
    "fonts/AlegreyaSans-Italic.ttf",          // Italic
    "fonts/JetBrainsMono.ttf"                 // Mono
};

const char* kFallbackFiles[kFontCount] = {
    "fonts/BarlowCondensed-Regular.ttf",
    "fonts/BarlowCondensed-SemiBold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Bold.ttf",
    "fonts/BarlowCondensed-Regular.ttf",
    "fonts/BarlowCondensed-Regular.ttf"
};

/// Letter spacing, in pixels
constexpr float kSpacing = 1.0f;

/// Glyph sizes are rounded to whole pixels. Minimum 14px floor guarantees legibility across all panels.
int snappedSize(float pixelSize) {
  if (!std::isfinite(pixelSize)) return 16;
  return std::clamp(static_cast<int>(std::lround(pixelSize)), 14, 200);
}

/// ASCII, Latin-1 and Latin Extended-A, plus typographic punctuation and symbols.
std::vector<int>& codepoints() {
  static std::vector<int> list = [] {
    std::vector<int> built;
    built.reserve(400);
    for (int c = 0x20; c <= 0x7E; ++c) built.push_back(c);
    for (int c = 0xA0; c <= 0x17F; ++c) built.push_back(c);
    for (int c : {0x2013, 0x2014, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2026,
                  0x20AC, 0x2264, 0x2265, 0x00B7}) {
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
      // Try fallback file
      path_[index] = resolveDataFile(kFallbackFiles[index]);
      if (GetFileLength(path_[index].c_str()) <= 0) {
        TraceLog(LOG_WARNING, "FONT: %s and fallback missing; using built-in font", kPrimaryFiles[index]);
        path_[index].clear();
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

void FontBook::drawOutlined(const std::string& text, float x, float y, float pixelSize,
                            Color color, Color outline, FontWeight weight, float thickness) {
  const Font& face = get(weight, pixelSize);
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0) continue;
      DrawTextEx(face, text.c_str(),
                 {x + static_cast<float>(dx) * thickness, y + static_cast<float>(dy) * thickness},
                 pixelSize, kSpacing, outline);
    }
  }
  DrawTextEx(face, text.c_str(), {x, y}, pixelSize, kSpacing, color);
}

}  // namespace sea
