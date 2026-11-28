#pragma once

// Typography engine (master prompt v2, section 4.6).
//
// The outline pass is the same nine-copy trick FontBook uses; what is new here is the
// measurement cache, so a screen full of labels does not re-measure identical strings every
// frame. Lookups are keyed on the font texture, size, spacing and text, and the stored string
// is compared on a hash hit, so a collision can never draw a wrong width.

#include <cstddef>
#include <string>

#include "raylib.h"

namespace sea::ui::text {

Vector2 measure(Font font, const std::string& text, float size, float spacing = 0.0f);

/// measure(), memoised. Falls through to a real measurement on a miss.
Vector2 cachedMeasure(Font font, const std::string& text, float size, float spacing = 0.0f);

/// Text with a hard dark outline behind it, for anything painted on wood.
void drawOutlined(Font font, const std::string& text, Vector2 at, float size, float spacing,
                  Color fill, Color outline, float thickness = 1.0f);

/// Text cut to fit `bounds`, with an ellipsis when it does not.
void drawEllipsized(Font font, const std::string& text, Rectangle bounds, float size,
                    float spacing, Color color);

void clearCache();
std::size_t cachedEntries();

}  // namespace sea::ui::text
