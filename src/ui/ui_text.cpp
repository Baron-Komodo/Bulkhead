#include "ui_text.h"

#include <cstdint>
#include <unordered_map>

namespace sea::ui::text {

namespace {

struct Entry {
  std::string text;
  Vector2 size{0.0f, 0.0f};
};

std::unordered_map<uint64_t, Entry> gCache;

uint64_t cacheKey(Font font, const std::string& text, float size, float spacing) {
  uint64_t hash = 1469598103934665603ull;
  hash ^= static_cast<uint64_t>(font.texture.id);
  hash *= 1099511628211ull;

  // The size and spacing are hashed as raw bits: two different sizes must never share an
  // entry, and a float's bit pattern is stable for the values a layout produces.
  const uint32_t sizeBits = [](float value) {
    union {
      float f;
      uint32_t u;
    } bits{value};
    return bits.u;
  }(size);
  const uint32_t spacingBits = [](float value) {
    union {
      float f;
      uint32_t u;
    } bits{value};
    return bits.u;
  }(spacing);
  hash ^= sizeBits;
  hash *= 1099511628211ull;
  hash ^= spacingBits;
  hash *= 1099511628211ull;

  for (const char c : text) {
    hash ^= static_cast<unsigned char>(c);
    hash *= 1099511628211ull;
  }
  return hash;
}

}  // namespace

Vector2 measure(Font font, const std::string& text, float size, float spacing) {
  return MeasureTextEx(font, text.c_str(), size, spacing);
}

Vector2 cachedMeasure(Font font, const std::string& text, float size, float spacing) {
  const uint64_t key = cacheKey(font, text, size, spacing);
  const auto it = gCache.find(key);
  if (it != gCache.end() && it->second.text == text) return it->second.size;

  Vector2 measured = MeasureTextEx(font, text.c_str(), size, spacing);
  gCache[key] = Entry{text, measured};
  return measured;
}

void drawOutlined(Font font, const std::string& text, Vector2 at, float size, float spacing,
                  Color fill, Color outline, float thickness) {
  for (int dy = -1; dy <= 1; ++dy) {
    for (int dx = -1; dx <= 1; ++dx) {
      if (dx == 0 && dy == 0) continue;
      DrawTextEx(font, text.c_str(),
                 {at.x + static_cast<float>(dx) * thickness,
                  at.y + static_cast<float>(dy) * thickness},
                 size, spacing, outline);
    }
  }
  DrawTextEx(font, text.c_str(), at, size, spacing, fill);
}

void drawEllipsized(Font font, const std::string& text, Rectangle bounds, float size,
                    float spacing, Color color) {
  const Vector2 full = cachedMeasure(font, text, size, spacing);
  if (full.x <= bounds.width) {
    DrawTextEx(font, text.c_str(), {bounds.x, bounds.y}, size, spacing, color);
    return;
  }

  const char* kEllipsis = "...";
  const float ellipsisWidth = MeasureTextEx(font, kEllipsis, size, spacing).x;
  std::string trimmed = text;
  while (!trimmed.empty()) {
    trimmed.pop_back();
    const Vector2 candidate = cachedMeasure(font, trimmed, size, spacing);
    if (candidate.x + ellipsisWidth <= bounds.width) break;
  }
  DrawTextEx(font, (trimmed + kEllipsis).c_str(), {bounds.x, bounds.y}, size, spacing, color);
}

void clearCache() { gCache.clear(); }

std::size_t cachedEntries() { return gCache.size(); }

}  // namespace sea::ui::text
