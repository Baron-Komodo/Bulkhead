#include "ui_core.h"

#include <algorithm>
#include <cstdint>

#include "ui_layout.h"
#include "ui_theme.h"

namespace sea::ui {

namespace {

// The chrome heights the shell already uses. A screen can start reading the zones today and
// keep its own drawing until its milestone lands.
constexpr float kTopBarPx = 64.0f;
constexpr float kConsolePx = 56.0f;

UIContext* gContext = nullptr;

uint64_t mix(uint64_t hash, uint64_t value) {
  // FNV-1a over one 64-bit word, then a final avalanche so neighbouring ids spread out.
  hash ^= value;
  hash *= 1099511628211ull;
  hash ^= hash >> 29;
  hash *= 0xBF58476D1CE4E5B9ull;
  hash ^= hash >> 32;
  return hash;
}

}  // namespace

const char* screenName(ScreenId id) {
  switch (id) {
    case ScreenId::Map:
      return "map";
    case ScreenId::Nav:
      return "nav";
    case ScreenId::Port:
      return "port";
    case ScreenId::Shipyard:
      return "shipyard";
    case ScreenId::Fleet:
      return "fleet";
    case ScreenId::Research:
      return "research";
    case ScreenId::Admiralty:
      return "admiralty";
    case ScreenId::Government:
      return "government";
    case ScreenId::Settings:
      return "settings";
    case ScreenId::Confirm:
      return "confirm";
    case ScreenId::Diplomacy:
      return "diplomacy";
    case ScreenId::Count:
      break;
  }
  return "map";
}

// --- Hotkeys --------------------------------------------------------------- //

void HotkeyMap::bind(int key, uint64_t id) { byKey_[key] = id; }

uint64_t HotkeyMap::find(int key) const {
  const auto it = byKey_.find(key);
  return it == byKey_.end() ? 0 : it->second;
}

void HotkeyMap::clear() { byKey_.clear(); }

// --- Lifecycle ------------------------------------------------------------- //

void UI_Init(UIContext& context) {
  context = UIContext{};
  context.screenT = 1.0f;
  context.screen = ScreenId::Map;
  context.prevScreen = ScreenId::Map;
  gContext = &context;
}

void UI_Shutdown() { gContext = nullptr; }

UIContext& Context() {
  // A static fallback keeps a stray call outside a frame harmless rather than a crash.
  static UIContext fallback;
  return gContext != nullptr ? *gContext : fallback;
}

void UI_SetDesignSpace(UIContext& context, float width, float height) {
  context.designWidth = std::max(0.0f, width);
  context.designHeight = std::max(0.0f, height);
}

Vector2 UI_VirtualMouse(const UIContext& context, Vector2 physical) {
  if (context.scale <= 0.0f) return physical;
  return {(physical.x - context.offset.x) / context.scale,
          (physical.y - context.offset.y) / context.scale};
}

void UI_BeginFrame(UIContext& context, int windowWidth, int windowHeight, float dt,
                   double nowMs, const InputState& input) {
  context.dt = dt;
  context.nowMs = nowMs;

  const float width = static_cast<float>(windowWidth);
  const float height = static_cast<float>(windowHeight);
  // Zero design space means the window is the design space: the identity mapping the
  // existing screens are authored against. Setting a design space switches the context to
  // the letterboxed transform without any call site changing.
  if (context.designWidth <= 0.0f) context.designWidth = width;
  if (context.designHeight <= 0.0f) context.designHeight = height;

  context.scale = std::min(width / context.designWidth, height / context.designHeight);
  if (!(context.scale > 0.0f)) context.scale = 1.0f;
  context.offset = {(width - context.designWidth * context.scale) * 0.5f,
                    (height - context.designHeight * context.scale) * 0.5f};
  context.virtualScreen = {0.0f, 0.0f, context.designWidth, context.designHeight};

  context.input = input;
  context.input.mouse = UI_VirtualMouse(context, input.mouse);

  context.hotId = 0;
  context.idDepth = 0;

  UI_UpdateTransitions(context);
  UI_LayoutZones(context);
}

void UI_EndFrame(UIContext& context) {
  // A capture nothing claimed (the widget stopped drawing mid-drag) is released here, so a
  // stale active id can never swallow the next click.
  if (context.input.released) context.activeId = 0;
  context.hotId = 0;
  context.idDepth = 0;
}

// --- Routing --------------------------------------------------------------- //

void UI_SetScreen(UIContext& context, ScreenId id) {
  if (context.screen == id) return;
  context.prevScreen = context.screen;
  context.screen = id;
  context.screenT = 0.0f;
}

void UI_UpdateTransitions(UIContext& context) {
  if (context.screenT < 1.0f) {
    const float step = theme::TimeScreen > 0.0f ? context.dt / theme::TimeScreen : 1.0f;
    context.screenT = std::min(1.0f, context.screenT + step);
  }
}

// --- Identity -------------------------------------------------------------- //

uint64_t HashId(uint64_t seed, const char* text) {
  uint64_t hash = 1469598103934665603ull ^ seed;
  if (text != nullptr) {
    for (const char* c = text; *c != '\0'; ++c) {
      hash ^= static_cast<unsigned char>(*c);
      hash *= 1099511628211ull;
    }
  }
  return mix(hash, 0x9E3779B97F4A7C15ull);
}

uint64_t HashId(uint64_t seed, int value) {
  return mix(1469598103934665603ull ^ seed, static_cast<uint64_t>(static_cast<unsigned int>(value)));
}

uint64_t PushId(UIContext& context, const char* text) {
  const uint64_t seed = context.idDepth > 0 ? context.idStack[context.idDepth - 1] : 0u;
  const uint64_t id = HashId(seed, text);
  if (context.idDepth < 32) context.idStack[context.idDepth++] = id;
  return id;
}

uint64_t PushId(UIContext& context, int value) {
  const uint64_t seed = context.idDepth > 0 ? context.idStack[context.idDepth - 1] : 0u;
  const uint64_t id = HashId(seed, value);
  if (context.idDepth < 32) context.idStack[context.idDepth++] = id;
  return id;
}

void PopId(UIContext& context) {
  if (context.idDepth > 0) --context.idDepth;
}

uint64_t WidgetId(UIContext& context, const char* text) {
  const uint64_t seed = context.idDepth > 0 ? context.idStack[context.idDepth - 1] : 0u;
  return HashId(seed, text);
}

// --- Interaction ----------------------------------------------------------- //

bool UI_IsBlocked(const UIContext& context) { return context.modalOpen; }

void UI_SetModal(UIContext& context, bool open) {
  context.modalOpen = open;
  if (open) {
    // A modal takes the capture: nothing underneath keeps the mouse mid-drag.
    context.activeId = 0;
    context.hotId = 0;
  }
}

float UI_Anim(UIContext& context, uint64_t id, AnimChannel channel, float target,
              float speed) {
  WidgetState& state = context.widgets[id];
  state.lastSeenMs = context.nowMs;

  const int index = static_cast<int>(channel);
  float& value = state.value[index];
  const float t = std::clamp(context.dt * speed, 0.0f, 1.0f);
  value += (target - value) * t;
  return value;
}

bool UI_ButtonBehavior(UIContext& context, uint64_t id, Rectangle bounds, bool enabled,
                       bool& hovered, bool& held, bool& released) {
  hovered = false;
  held = false;
  released = false;

  if (!enabled || UI_IsBlocked(context)) {
    if (context.hotId == id) context.hotId = 0;
    return false;
  }

  const bool inside = layout::Contains(bounds, context.input.mouse);

  // Later widgets are drawn on top, so an overlapping widget that the mouse is inside takes
  // hot from the one before it: last one wins, unless something already captured the mouse.
  if (inside && (context.activeId == 0 || context.activeId == id)) {
    context.hotId = id;
    hovered = true;
  }

  if (inside && context.input.pressed && context.activeId == 0) {
    context.activeId = id;
    context.hotId = id;
    hovered = true;
  }

  held = context.activeId == id && context.input.down;

  if (context.activeId == id && context.input.released) {
    released = true;
    context.activeId = 0;
    // A press that ends outside the widget is a cancelled press, the way every desktop
    // toolkit reads it: the click only counts if the release lands where it started.
    return inside;
  }
  return false;
}

void UI_GCWidgets(UIContext& context, double ttlSeconds) {
  const double ttlMs = ttlSeconds * 1000.0;
  for (auto it = context.widgets.begin(); it != context.widgets.end();) {
    if (context.nowMs - it->second.lastSeenMs > ttlMs) {
      it = context.widgets.erase(it);
    } else {
      ++it;
    }
  }
}

// --- Layout zones ---------------------------------------------------------- //

void UI_LayoutZones(UIContext& context) {
  Rectangle rest = context.virtualScreen;
  context.topBar = layout::SplitTop(rest, kTopBarPx);
  context.console = layout::SplitBottom(rest, kConsolePx);
  context.mapRegion = rest;

  Rectangle console = context.console;
  context.minimapRegion = layout::SplitLeft(console, 260.0f);
  context.commandRegion = layout::SplitRight(console, 236.0f);
  context.centerRegion = console;
}

}  // namespace sea::ui
