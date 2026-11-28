#include "ui_assets.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "data.h"  // resolveDataFile, for the optional authored tiles in data/ui

namespace sea::ui {
namespace {

constexpr int kTile = 256;
constexpr float kTau = 6.28318531f;

/// Values in [0,1) on a wrapping lattice, smoothly interpolated.
///
/// The tile is seamless only when the sampling coordinates span a whole number of lattice
/// cells: `sample(x / kTile * periodX, y / kTile * periodY)` lands back on cell zero at the
/// right-hand and bottom edges. The bake functions below all sample that way, which is what
/// keeps the grain continuous when a panel repeats the tile.
struct Lattice {
  int periodX = 1;
  int periodY = 1;
  std::vector<float> cells;

  Lattice(int px, int py, std::uint32_t seed)
      : periodX(std::max(1, px)), periodY(std::max(1, py)),
        cells(static_cast<size_t>(periodX * periodY)) {
    for (float& cell : cells) {
      seed = seed * 1664525u + 1013904223u;
      cell = static_cast<float>((seed >> 8) & 0xFFFFu) / 65535.0f;
    }
  }

  float value(int x, int y) const {
    const int wrappedX = ((x % periodX) + periodX) % periodX;
    const int wrappedY = ((y % periodY) + periodY) % periodY;
    return cells[static_cast<size_t>(wrappedY * periodX + wrappedX)];
  }

  float sample(float x, float y) const {
    const int xi = static_cast<int>(std::floor(x));
    const int yi = static_cast<int>(std::floor(y));
    const float fx = x - static_cast<float>(xi);
    const float fy = y - static_cast<float>(yi);
    const float sx = fx * fx * (3.0f - 2.0f * fx);
    const float sy = fy * fy * (3.0f - 2.0f * fy);
    const float top = value(xi, yi) + (value(xi + 1, yi) - value(xi, yi)) * sx;
    const float bottom = value(xi, yi + 1) + (value(xi + 1, yi + 1) - value(xi, yi + 1)) * sx;
    return top + (bottom - top) * sy;
  }

  /// The sampling coordinate for pixel `p` along one axis of the tile.
  float at(int p, int period) const {
    return static_cast<float>(p) / static_cast<float>(kTile) * static_cast<float>(period);
  }
};

unsigned char channel(float value) {
  return static_cast<unsigned char>(std::clamp(value, 0.0f, 255.0f));
}

Color shade(Color base, float k) {
  return Color{channel(static_cast<float>(base.r) * k), channel(static_cast<float>(base.g) * k),
               channel(static_cast<float>(base.b) * k), 255};
}

Texture2D upload(Image image) {
  Texture2D texture = LoadTextureFromImage(image);
  UnloadImage(image);
  return texture;
}

/// The baked tile, unless an authored one is present in data/ui.
Texture2D authored(const char* file, Image (*bake)()) {
  const std::string path = resolveDataFile(std::string("ui/") + file);
  if (GetFileLength(path.c_str()) > 0) {
    const Texture2D texture = LoadTexture(path.c_str());
    if (texture.id != 0) return texture;
  }
  return upload(bake());
}

/// Dark walnut: rings running with the plank, warped slowly, with a fine fibre across them.
/// The contrast is deliberately low - this is furniture under text, not a photograph - so a
/// wall of panels still reads as one quiet material.
Image bakeWood() {
  Image image = GenImageColor(kTile, kTile, Color{58, 41, 29, 255});
  Color* pixels = static_cast<Color*>(image.data);
  const Lattice warp(6, 6, 0x9E3779B9u);
  const Lattice fibre(64, 64, 0x85EBCA6Bu);
  const Color base{58, 41, 29, 255};

  for (int y = 0; y < kTile; ++y) {
    const float warpY = warp.at(y, warp.periodY);
    const float fibreY = fibre.at(y, fibre.periodY);
    const float phase = static_cast<float>(y) / kTile * kTau * 5.0f;
    for (int x = 0; x < kTile; ++x) {
      const float bend = (warp.sample(warp.at(x, warp.periodX), warpY) - 0.5f) * 5.0f;
      const float ring = 0.5f + 0.5f * std::sin(phase + bend);
      const float hair = fibre.sample(fibre.at(x, fibre.periodX), fibreY);
      const float k = 0.93f + 0.07f * ring + 0.05f * (hair - 0.5f);
      pixels[y * kTile + x] = shade(base, k);
    }
  }
  return image;
}

/// Brushed brass: features stretched along the rail, with a fine scuff over them.
Image bakeBrass() {
  Image image = GenImageColor(kTile, kTile, Color{186, 140, 66, 255});
  Color* pixels = static_cast<Color*>(image.data);
  const Lattice streak(6, 24, 0xC2B2AE35u);
  const Lattice scuff(48, 48, 0x27D4EB2Fu);
  const Color base{186, 140, 66, 255};

  for (int y = 0; y < kTile; ++y) {
    const float streakY = streak.at(y, streak.periodY);
    const float scuffY = scuff.at(y, scuff.periodY);
    for (int x = 0; x < kTile; ++x) {
      const float longStreak = streak.sample(streak.at(x, streak.periodX), streakY);
      const float fine = scuff.sample(scuff.at(x, scuff.periodX), scuffY);
      const float k = 0.90f + 0.10f * (longStreak - 0.5f) + 0.05f * (fine - 0.5f);
      pixels[y * kTile + x] = shade(base, k);
    }
  }
  return image;
}

/// Aged chart paper: warm cream with slow mottling rather than a flat fill.
Image bakeParchment() {
  Image image = GenImageColor(kTile, kTile, Color{240, 223, 178, 255});
  Color* pixels = static_cast<Color*>(image.data);
  const Lattice mottle(5, 5, 0x165667B1u);
  const Lattice speck(40, 40, 0xD3A2646Cu);
  const Color base{240, 223, 178, 255};

  for (int y = 0; y < kTile; ++y) {
    const float mottleY = mottle.at(y, mottle.periodY);
    const float speckY = speck.at(y, speck.periodY);
    for (int x = 0; x < kTile; ++x) {
      const float cloud = mottle.sample(mottle.at(x, mottle.periodX), mottleY);
      const float grain = speck.sample(speck.at(x, speck.periodX), speckY);
      const float k = 0.95f + 0.06f * (cloud - 0.5f) + 0.03f * (grain - 0.5f);
      pixels[y * kTile + x] = shade(base, k);
    }
  }
  return image;
}

/// Gunmetal for recessed furniture: vertical brushing, no colour.
Image bakeIron() {
  Image image = GenImageColor(kTile, kTile, Color{52, 56, 60, 255});
  Color* pixels = static_cast<Color*>(image.data);
  const Lattice streak(32, 6, 0x2545F491u);
  const Lattice scuff(48, 48, 0x94D049BBu);
  const Color base{52, 56, 60, 255};

  for (int y = 0; y < kTile; ++y) {
    const float streakY = streak.at(y, streak.periodY);
    const float scuffY = scuff.at(y, scuff.periodY);
    for (int x = 0; x < kTile; ++x) {
      const float vertical = streak.sample(streak.at(x, streak.periodX), streakY);
      const float fine = scuff.sample(scuff.at(x, scuff.periodX), scuffY);
      const float k = 0.92f + 0.12f * (vertical - 0.5f) + 0.04f * (fine - 0.5f);
      pixels[y * kTile + x] = shade(base, k);
    }
  }
  return image;
}

Materials build() {
  Materials set;
  set.wood = authored("wood.png", bakeWood);
  set.brass = authored("brass.png", bakeBrass);
  set.parchment = authored("parchment.png", bakeParchment);
  set.iron = authored("iron.png", bakeIron);
  return set;
}

}  // namespace

const Materials& materials() {
  static const Materials set = build();
  return set;
}

void drawTiled(const Texture2D& texture, Rectangle dst, Color tint, float offset) {
  if (texture.id == 0 || dst.width <= 0.0f || dst.height <= 0.0f) return;
  const float tw = static_cast<float>(texture.width);
  const float th = static_cast<float>(texture.height);
  const float startX = -std::fmod(offset, tw);

  for (float y = 0.0f; y < dst.height; y += th) {
    const float height = std::min(th, dst.height - y);
    for (float x = startX; x < dst.width; x += tw) {
      const float left = std::max(x, 0.0f);
      const float sourceX = left - x;
      const float width = std::min(tw - sourceX, dst.width - left);
      if (width <= 0.0f) continue;
      DrawTexturePro(texture, {sourceX, 0.0f, width, height},
                     {dst.x + left, dst.y + y, width, height}, {0.0f, 0.0f}, 0.0f, tint);
    }
  }
}

}  // namespace sea::ui
