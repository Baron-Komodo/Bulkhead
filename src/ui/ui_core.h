#pragma once

// The UI context: one source of truth per frame (master prompt v2, section 4.1).
//
// The interface is still immediate-mode drawing, but identity, hover/press tracking, screen
// routing and the layout zones now live here rather than in scattered statics. Nothing in
// this translation unit calls raylib: the input state is read by ui_input.cpp and passed in,
// so every rule below is exercised by the headless tests with a synthetic mouse.

#include <cstdint>
#include <string>
#include <unordered_map>

#include "raylib.h"

namespace sea::ui {

/// The surfaces the router knows about. Port, Nav and Shipyard are overlays on the chart in
/// the current build; Government is the theatre desk, which the v2 screen list did not name.
enum class ScreenId {
  Map = 0,
  Nav,
  Port,
  Shipyard,
  Fleet,
  Research,
  Admiralty,
  Government,
  Settings,
  Confirm,
  Diplomacy,
  Count,
};

const char* screenName(ScreenId id);

/// Mouse and key state for one frame, already in virtual space where it matters.
struct InputState {
  Vector2 mouse{0.0f, 0.0f};
  Vector2 mouseDelta{0.0f, 0.0f};
  bool down = false;      // left button held
  bool pressed = false;   // left button went down this frame
  bool released = false;  // left button came up this frame
  bool rightPressed = false;
  float wheel = 0.0f;
};

/// Per-widget animated values, keyed by widget id.
enum class AnimChannel { Hover = 0, Press = 1, Focus = 2, Flash = 3, Count };

struct WidgetState {
  float value[static_cast<int>(AnimChannel::Count)]{0.0f, 0.0f, 0.0f, 0.0f};
  double lastSeenMs = 0.0;
};

/// A key bound to a command. The command card shows the letter; this map fires it.
struct HotkeyMap {
  void bind(int key, uint64_t id);
  uint64_t find(int key) const;
  void clear();
  const std::unordered_map<int, uint64_t>& bindings() const { return byKey_; }

 private:
  std::unordered_map<int, uint64_t> byKey_;
};

struct UIContext {
  // --- Frame ---
  float dt = 0.0f;
  double nowMs = 0.0;
  Rectangle virtualScreen{0.0f, 0.0f, 0.0f, 0.0f};
  float scale = 1.0f;
  Vector2 offset{0.0f, 0.0f};
  InputState input;
  /// Design space for the virtual resolution. Zero means "the design space is the window",
  /// which is the identity mapping the current screens are authored against.
  float designWidth = 0.0f;
  float designHeight = 0.0f;

  // --- Identity ---
  uint64_t hotId = 0;     // under the cursor this frame
  uint64_t activeId = 0;  // captured the mouse on press
  uint64_t focusId = 0;   // keyboard focus
  uint64_t idStack[32]{};
  int idDepth = 0;

  // --- Routing ---
  ScreenId screen = ScreenId::Map;
  ScreenId prevScreen = ScreenId::Map;
  float screenT = 1.0f;

  // --- Layout zones, rebuilt every frame from the virtual screen ---
  Rectangle topBar{};
  Rectangle console{};
  Rectangle mapRegion{};
  Rectangle minimapRegion{};
  Rectangle centerRegion{};
  Rectangle commandRegion{};

  // --- Shared state ---
  std::unordered_map<uint64_t, WidgetState> widgets;
  HotkeyMap hotkeys;
  bool modalOpen = false;
};

// --- Lifecycle ------------------------------------------------------------- //

/// Resets the context and clears the global pointer used by Context().
void UI_Init(UIContext& context);
void UI_Shutdown();

/// The context the current frame draws into.
UIContext& Context();

/// Authored design space for the virtual resolution transform (1920x1080 in the v2 spec).
void UI_SetDesignSpace(UIContext& context, float width, float height);

/// Starts a frame: stores the timestep and input, recomputes the virtual transform, clears
/// the per-frame hot state and rebuilds the layout zones.
void UI_BeginFrame(UIContext& context, int windowWidth, int windowHeight, float dt,
                   double nowMs, const InputState& input);

/// Ends a frame: releases a capture nothing claimed and clears hot so it is rebuilt next
/// frame by whatever the mouse is actually over.
void UI_EndFrame(UIContext& context);

/// A physical (window) point mapped into design space.
Vector2 UI_VirtualMouse(const UIContext& context, Vector2 physical);

// --- Routing --------------------------------------------------------------- //

void UI_SetScreen(UIContext& context, ScreenId id);
void UI_UpdateTransitions(UIContext& context);

// --- Identity -------------------------------------------------------------- //

uint64_t HashId(uint64_t seed, const char* text);
uint64_t HashId(uint64_t seed, int value);

/// Pushes a namespace for every widget drawn until PopId().
uint64_t PushId(UIContext& context, const char* text);
uint64_t PushId(UIContext& context, int value);
void PopId(UIContext& context);

/// The id of a widget inside the current namespace, without pushing anything.
uint64_t WidgetId(UIContext& context, const char* text);

// --- Interaction ----------------------------------------------------------- //

/// True when a modal owns the input and ordinary widgets must stay inert.
bool UI_IsBlocked(const UIContext& context);
void UI_SetModal(UIContext& context, bool open);

/// The animated value for one channel of one widget, easing toward `target`.
float UI_Anim(UIContext& context, uint64_t id, AnimChannel channel, float target,
              float speed = 12.0f);

/// The shared button rule: hot on hover, capture on press, click only when the release lands
/// inside the widget that captured the mouse. This is the single hit-test path every widget
/// in the kit will use.
bool UI_ButtonBehavior(UIContext& context, uint64_t id, Rectangle bounds, bool enabled,
                       bool& hovered, bool& held, bool& released);

/// Drops widget state that has not been touched for `ttlSeconds`.
void UI_GCWidgets(UIContext& context, double ttlSeconds = 10.0);

/// Rebuilds the named zones from the virtual screen. Chrome heights match the shell as it
/// stands, so a screen can adopt the zones before its own layout is rewritten.
void UI_LayoutZones(UIContext& context);

}  // namespace sea::ui
