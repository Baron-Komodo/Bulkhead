#include "ui_input.h"

#include "raylib.h"

namespace sea::ui {

void ReadInput(InputState& out) {
  out.mouse = GetMousePosition();
  out.mouseDelta = GetMouseDelta();
  out.down = IsMouseButtonDown(MOUSE_BUTTON_LEFT);
  out.pressed = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
  out.released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
  out.rightPressed = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
  out.wheel = GetMouseWheelMove();
}

bool DispatchHotkeys(UIContext& context, uint64_t& commandId) {
  if (UI_IsBlocked(context)) return false;
  for (const auto& binding : context.hotkeys.bindings()) {
    if (!IsKeyPressed(binding.first)) continue;
    commandId = binding.second;
    return true;
  }
  return false;
}

void FocusStep(UIContext& context, bool forward, const uint64_t* focusables, int count) {
  if (focusables == nullptr || count <= 0) return;

  int current = -1;
  for (int index = 0; index < count; ++index) {
    if (focusables[index] == context.focusId) {
      current = index;
      break;
    }
  }

  if (current < 0) {
    context.focusId = focusables[forward ? 0 : count - 1];
    return;
  }

  const int step = forward ? 1 : -1;
  const int next = ((current + step) % count + count) % count;
  context.focusId = focusables[next];
}

}  // namespace sea::ui
