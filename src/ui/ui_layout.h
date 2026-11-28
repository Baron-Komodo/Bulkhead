#pragma once

// Rect algebra for the layout tree (master prompt v2, section 4.3).
//
// Screens compose their zones from these helpers instead of writing pixel literals, so a
// change to the console height or a resolution reflow is one edit rather than a sweep. Every
// function here is pure arithmetic: no drawing, no raylib calls, so the whole algebra is
// exercised by the headless tests with no window.

#include "raylib.h"

namespace sea::ui::layout {

/// Takes `width` from the left of `rest`, shrinking `rest` to what is left.
Rectangle SplitLeft(Rectangle& rest, float width);
/// Takes `width` from the right of `rest`, shrinking `rest` to what is left.
Rectangle SplitRight(Rectangle& rest, float width);
/// Takes `height` off the top of `rest`, shrinking `rest` to what is left.
Rectangle SplitTop(Rectangle& rest, float height);
/// Takes `height` off the bottom of `rest`, shrinking `rest` to what is left.
Rectangle SplitBottom(Rectangle& rest, float height);

/// The same rect pulled in by `pad` on every side.
Rectangle Inset(Rectangle rect, float pad);
/// The same rect pulled in by `x` horizontally and `y` vertically.
Rectangle Inset(Rectangle rect, float x, float y);

/// Cell `index` of a `columns` by `rows` grid, in row-major order, with `gutter` between
/// cells. Any rounding remainder stays on the right and bottom cells, so the grid always
/// covers the rect exactly.
Rectangle GridCell(Rectangle rect, int columns, int rows, int index, float gutter);

enum class Anchor { TopLeft, TopCenter, TopRight, CenterLeft, Center, CenterRight,
                    BottomLeft, BottomCenter, BottomRight };

/// A rect of `size` placed inside `rect` against one of nine anchor points, inset by `pad`.
Rectangle Anchored(Rectangle rect, Vector2 size, Anchor anchor, float pad = 0.0f);

/// The content rect of a scroll region: the viewport with `scrollY` applied to its top.
Rectangle ScrollRegion(Rectangle viewport, float contentHeight, float scrollY);

/// The largest legal scroll offset for a content height inside a viewport.
float ClampScroll(float scrollY, float viewportHeight, float contentHeight);

bool Contains(Rectangle rect, Vector2 point);

/// `rect` moved so it sits entirely inside `bounds`, keeping its size.
Rectangle ClampInside(Rectangle rect, Rectangle bounds);

}  // namespace sea::ui::layout
