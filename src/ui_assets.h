#pragma once

// The interface's materials.
//
// The shell is a naval plotting room: dark walnut for the desk, forged brass for anything
// that can be touched, aged paper for chart notes and iron for recessed furniture. Those four
// surfaces are baked here at start-up as small tileable textures, so the old-school weight of
// painted panels is available without shipping an art atlas.
//
// Authored artwork wins: drop `wood.png`, `brass.png`, `parchment.png` or `iron.png` into
// `data/ui/` and that file is used instead of the generated tile. The generated textures are
// periodic, so drawTiled() can repeat them across any panel without a visible seam.

#include "raylib.h"

namespace sea::ui {

struct Materials {
  Texture2D wood{};
  Texture2D brass{};
  Texture2D parchment{};
  Texture2D iron{};
};

/// The shared material set, baked on first use. Must be called after the window exists,
/// because the tiles are uploaded to the GPU.
const Materials& materials();

/// Repeats `texture` across `dst`. The source rectangle is clipped on the trailing edge
/// instead of using a scissor, so this is safe to call inside another scissored draw.
/// `offset` shifts the pattern so two neighbouring panels share one continuous grain.
void drawTiled(const Texture2D& texture, Rectangle dst, Color tint, float offset = 0.0f);

}  // namespace sea::ui
