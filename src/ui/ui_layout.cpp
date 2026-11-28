#include "ui_layout.h"

#include <algorithm>
#include <cmath>

namespace sea::ui::layout {

Rectangle SplitLeft(Rectangle& rest, float width) {
  const float w = std::max(0.0f, std::min(width, rest.width));
  const Rectangle slice{rest.x, rest.y, w, rest.height};
  rest.x += w;
  rest.width -= w;
  return slice;
}

Rectangle SplitRight(Rectangle& rest, float width) {
  const float w = std::max(0.0f, std::min(width, rest.width));
  const Rectangle slice{rest.x + rest.width - w, rest.y, w, rest.height};
  rest.width -= w;
  return slice;
}

Rectangle SplitTop(Rectangle& rest, float height) {
  const float h = std::max(0.0f, std::min(height, rest.height));
  const Rectangle slice{rest.x, rest.y, rest.width, h};
  rest.y += h;
  rest.height -= h;
  return slice;
}

Rectangle SplitBottom(Rectangle& rest, float height) {
  const float h = std::max(0.0f, std::min(height, rest.height));
  const Rectangle slice{rest.x, rest.y + rest.height - h, rest.width, h};
  rest.height -= h;
  return slice;
}

Rectangle Inset(Rectangle rect, float pad) { return Inset(rect, pad, pad); }

Rectangle Inset(Rectangle rect, float x, float y) {
  rect.x += x;
  rect.y += y;
  rect.width = std::max(0.0f, rect.width - 2.0f * x);
  rect.height = std::max(0.0f, rect.height - 2.0f * y);
  return rect;
}

Rectangle GridCell(Rectangle rect, int columns, int rows, int index, float gutter) {
  const int cols = std::max(1, columns);
  const int rowCount = std::max(1, rows);
  const int cell = std::clamp(index, 0, cols * rowCount - 1);

  const float totalGutterX = gutter * static_cast<float>(cols - 1);
  const float totalGutterY = gutter * static_cast<float>(rowCount - 1);
  const float cellWidth = std::max(0.0f, (rect.width - totalGutterX) / static_cast<float>(cols));
  const float cellHeight = std::max(0.0f, (rect.height - totalGutterY) / static_cast<float>(rowCount));

  const int col = cell % cols;
  const int row = cell / cols;

  // The last column and row absorb whatever sub-pixel remainder is left over, so a grid
  // that must tile a panel exactly never leaves a one-pixel crack on its right edge.
  const float x = rect.x + static_cast<float>(col) * (cellWidth + gutter);
  const float y = rect.y + static_cast<float>(row) * (cellHeight + gutter);
  const float width = (col == cols - 1) ? rect.x + rect.width - x : cellWidth;
  const float height = (row == rowCount - 1) ? rect.y + rect.height - y : cellHeight;
  return {x, y, width, height};
}

Rectangle Anchored(Rectangle rect, Vector2 size, Anchor anchor, float pad) {
  const float w = std::min(size.x, rect.width);
  const float h = std::min(size.y, rect.height);

  float x = rect.x;
  float y = rect.y;
  switch (anchor) {
    case Anchor::TopLeft:
    case Anchor::CenterLeft:
    case Anchor::BottomLeft:
      x = rect.x;
      break;
    case Anchor::TopCenter:
    case Anchor::Center:
    case Anchor::BottomCenter:
      x = rect.x + (rect.width - w) * 0.5f;
      break;
    case Anchor::TopRight:
    case Anchor::CenterRight:
    case Anchor::BottomRight:
      x = rect.x + rect.width - w;
      break;
  }
  switch (anchor) {
    case Anchor::TopLeft:
    case Anchor::TopCenter:
    case Anchor::TopRight:
      y = rect.y;
      break;
    case Anchor::CenterLeft:
    case Anchor::Center:
    case Anchor::CenterRight:
      y = rect.y + (rect.height - h) * 0.5f;
      break;
    case Anchor::BottomLeft:
    case Anchor::BottomCenter:
    case Anchor::BottomRight:
      y = rect.y + rect.height - h;
      break;
  }

  // The pad always pulls toward the middle of the rect it is anchored in, which is what
  // "8 px of breathing room from that edge" means whichever corner it is.
  switch (anchor) {
    case Anchor::TopLeft:
    case Anchor::CenterLeft:
    case Anchor::BottomLeft:
      x += pad;
      break;
    case Anchor::TopRight:
    case Anchor::CenterRight:
    case Anchor::BottomRight:
      x -= pad;
      break;
    case Anchor::TopCenter:
    case Anchor::Center:
    case Anchor::BottomCenter:
      break;
  }
  switch (anchor) {
    case Anchor::TopLeft:
    case Anchor::TopCenter:
    case Anchor::TopRight:
      y += pad;
      break;
    case Anchor::BottomLeft:
    case Anchor::BottomCenter:
    case Anchor::BottomRight:
      y -= pad;
      break;
    case Anchor::CenterLeft:
    case Anchor::Center:
    case Anchor::CenterRight:
      break;
  }

  return {x, y, w, h};
}

Rectangle ScrollRegion(Rectangle viewport, float contentHeight, float scrollY) {
  return {viewport.x, viewport.y - scrollY, viewport.width, std::max(0.0f, contentHeight)};
}

float ClampScroll(float scrollY, float viewportHeight, float contentHeight) {
  const float overflow = std::max(0.0f, contentHeight - viewportHeight);
  return std::clamp(scrollY, 0.0f, overflow);
}

bool Contains(Rectangle rect, Vector2 point) {
  return point.x >= rect.x && point.x < rect.x + rect.width && point.y >= rect.y &&
         point.y < rect.y + rect.height;
}

Rectangle ClampInside(Rectangle rect, Rectangle bounds) {
  rect.x = std::clamp(rect.x, bounds.x, std::max(bounds.x, bounds.x + bounds.width - rect.width));
  rect.y = std::clamp(rect.y, bounds.y, std::max(bounds.y, bounds.y + bounds.height - rect.height));
  return rect;
}

}  // namespace sea::ui::layout
