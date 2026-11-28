// Headless tests for the UI subsystem core (master prompt v2, section 8.3).
//
// Everything exercised here is pure logic: the layout algebra, id hashing, the button rule,
// the virtual-resolution transform and the screen vocabulary. No window, no drawing, so this
// runs in CI exactly like the logic suite and a hit-test regression fails the build.

#include <cmath>
#include <iostream>
#include <string>

#include "ui/ui_core.h"
#include "ui/ui_layout.h"
#include "ui/ui_screens.h"

using namespace sea::ui;

namespace {

int g_failures = 0;
int g_checks = 0;

void check(bool condition, const std::string& label) {
  ++g_checks;
  if (!condition) {
    ++g_failures;
    std::cout << "  FAIL: " << label << "\n";
  }
}

void checkNear(float actual, float expected, const std::string& label,
               float tolerance = 1e-3f) {
  check(std::fabs(actual - expected) <= tolerance,
        label + " (got " + std::to_string(actual) + ", want " + std::to_string(expected) + ")");
}

InputState mouseAt(float x, float y, bool down = false, bool pressed = false,
                   bool released = false) {
  InputState state;
  state.mouse = {x, y};
  state.down = down;
  state.pressed = pressed;
  state.released = released;
  return state;
}

}  // namespace

int main() {
  // ----------------------------------------------------------------------- //
  std::cout << "layout algebra\n";

  {
    Rectangle root{0.0f, 0.0f, 1920.0f, 1080.0f};
    const Rectangle top = layout::SplitTop(root, 64.0f);
    checkNear(top.height, 64.0f, "top bar keeps its height");
    checkNear(root.y, 64.0f, "the remainder starts under the top bar");
    checkNear(root.height, 1016.0f, "the remainder keeps what is left");

    Rectangle console = layout::SplitBottom(root, 260.0f);
    checkNear(console.y, 820.0f, "the console sits on the bottom edge");
    checkNear(root.height, 756.0f, "the map keeps the band between the bars");

    const Rectangle minimap = layout::SplitLeft(console, 260.0f);
    checkNear(minimap.width, 260.0f, "minimap socket width");
    checkNear(minimap.x, 0.0f, "minimap socket on the left");
    const Rectangle command = layout::SplitRight(console, 236.0f);
    checkNear(command.x + command.width, 1920.0f, "command socket reaches the right edge");
    checkNear(console.width, 1920.0f - 260.0f - 236.0f, "centre falls between the sockets");

    // A split cannot take more than there is: the clamp keeps a bad call from producing a
    // negative-sized rect that later everything inherits.
    Rectangle thin{0.0f, 0.0f, 40.0f, 10.0f};
    checkNear(layout::SplitLeft(thin, 100.0f).width, 40.0f, "an oversized split clamps to the rect");
    checkNear(thin.width, 0.0f, "the clamped remainder is empty, not negative");
  }

  {
    const Rectangle inset = layout::Inset({10.0f, 20.0f, 100.0f, 50.0f}, 5.0f);
    checkNear(inset.x, 15.0f, "inset pulls x in");
    checkNear(inset.y, 25.0f, "inset pulls y in");
    checkNear(inset.width, 90.0f, "inset narrows the width");
    checkNear(inset.height, 40.0f, "inset shortens the height");
    checkNear(layout::Inset({0.0f, 0.0f, 10.0f, 10.0f}, 8.0f).width, 0.0f,
              "an over-inset rect clamps to zero");
  }

  {
    const Rectangle grid{0.0f, 0.0f, 300.0f, 300.0f};
    const Rectangle first = layout::GridCell(grid, 3, 3, 0, 10.0f);
    checkNear(first.x, 0.0f, "grid cell 0 starts at the left");
    checkNear(first.width, 280.0f / 3.0f, "grid cell width shares the gutters");
    const Rectangle second = layout::GridCell(grid, 3, 3, 1, 10.0f);
    checkNear(second.x, 280.0f / 3.0f + 10.0f, "grid cell 1 clears the gutter");
    const Rectangle lastColumn = layout::GridCell(grid, 3, 3, 2, 10.0f);
    checkNear(lastColumn.x + lastColumn.width, 300.0f, "the last column reaches the right edge");
    const Rectangle lastRow = layout::GridCell(grid, 3, 3, 6, 10.0f);
    checkNear(lastRow.y + lastRow.height, 300.0f, "the last row reaches the bottom edge");
    const Rectangle clampedCell = layout::GridCell(grid, 3, 3, 99, 10.0f);
    const Rectangle bottomRight = layout::GridCell(grid, 3, 3, 8, 10.0f);
    checkNear(clampedCell.x, bottomRight.x, "an out-of-range cell clamps to the last column");
    checkNear(clampedCell.y, bottomRight.y, "an out-of-range cell clamps to the last row");
    checkNear(bottomRight.x, lastColumn.x, "the last cell shares the last column's x");
    checkNear(lastRow.y, bottomRight.y, "the last cell shares the last row's y");
  }

  {
    const Rectangle slot{0.0f, 0.0f, 400.0f, 300.0f};
    const Rectangle centre = layout::Anchored(slot, {100.0f, 50.0f}, layout::Anchor::Center);
    checkNear(centre.x, 150.0f, "centred horizontally");
    checkNear(centre.y, 125.0f, "centred vertically");
    const Rectangle corner =
        layout::Anchored(slot, {100.0f, 50.0f}, layout::Anchor::TopRight, 10.0f);
    checkNear(corner.x, 290.0f, "top-right anchor inset from the right");
    checkNear(corner.y, 10.0f, "top-right anchor inset from the top");
    checkNear(layout::Anchored(slot, {900.0f, 900.0f}, layout::Anchor::Center).width, 400.0f,
              "an oversized anchor clamps to the rect");
  }

  {
    const Rectangle viewport{0.0f, 64.0f, 400.0f, 300.0f};
    const Rectangle content = layout::ScrollRegion(viewport, 900.0f, 100.0f);
    checkNear(content.y, -36.0f, "scrolling moves the content up");
    checkNear(content.height, 900.0f, "the content keeps its own height");
    checkNear(content.width, viewport.width, "the content takes the viewport width");
    checkNear(layout::ClampScroll(1000.0f, 300.0f, 900.0f), 600.0f, "clamped to the overflow");
    checkNear(layout::ClampScroll(-20.0f, 300.0f, 900.0f), 0.0f, "clamped at the top");
    checkNear(layout::ClampScroll(50.0f, 300.0f, 200.0f), 0.0f,
              "content shorter than the viewport cannot scroll");
  }

  {
    const Rectangle r{0.0f, 0.0f, 100.0f, 50.0f};
    check(layout::Contains(r, {50.0f, 25.0f}), "a point inside is contained");
    check(layout::Contains(r, {0.0f, 0.0f}), "the top-left corner is contained");
    check(!layout::Contains(r, {100.0f, 25.0f}), "the far edge is exclusive");
    check(!layout::Contains(r, {-1.0f, 25.0f}), "a point left of the rect is outside");

    const Rectangle clamped =
        layout::ClampInside({380.0f, 280.0f, 100.0f, 50.0f}, {0.0f, 0.0f, 400.0f, 300.0f});
    checkNear(clamped.x, 300.0f, "clamped inside on the right");
    checkNear(clamped.y, 250.0f, "clamped inside on the bottom");
    checkNear(clamped.width, 100.0f, "clamping keeps the size");
  }

  // ----------------------------------------------------------------------- //
  std::cout << "identity\n";

  {
    UIContext ui;
    UI_Init(ui);

    check(HashId(0, "cranes") == HashId(0, "cranes"), "the same text hashes the same");
    check(HashId(0, "cranes") != HashId(0, "cannon"), "different text hashes differently");
    check(HashId(0, "a") != HashId(0, "b"), "neighbouring text does not collide");
    check(HashId(0, "panel") != HashId(1, "panel"), "the seed is part of the identity");

    // The same nesting path produces the same ids from one frame to the next, which is what
    // lets hover and press state survive a redraw.
    const uint64_t panelA = PushId(ui, "panel");
    const uint64_t rowA = PushId(ui, "row");
    PopId(ui);
    PopId(ui);

    const uint64_t panelB = PushId(ui, "panel");
    const uint64_t rowB = PushId(ui, "row");
    PopId(ui);
    PopId(ui);

    check(panelA == panelB && rowA == rowB, "ids are stable across frames");
    check(panelA != rowA, "a nested widget has its own id");
    check(ui.idDepth == 0, "the id stack unwinds");

    const uint64_t first = PushId(ui, "first");
    const uint64_t nested = PushId(ui, "row");
    PopId(ui);
    // The same leaf name under a different parent must not collide: two panels can both have
    // a "Close" button.
    const uint64_t second = PushId(ui, "second");
    const uint64_t nestedOther = PushId(ui, "row");
    PopId(ui);
    PopId(ui);
    check(nested != nestedOther, "the same leaf under different parents is a different widget");
    check(first != second, "sibling namespaces differ");

    check(WidgetId(ui, "gold") == WidgetId(ui, "gold"), "a widget id is stable");
    check(WidgetId(ui, "gold") != WidgetId(ui, "research"), "a widget id follows its name");

    // An index-keyed namespace is the other half of the system: list rows are keyed by the
    // row's own id, so a row that moves keeps its state.
    const uint64_t row3 = PushId(ui, 3);
    const uint64_t row4 = PushId(ui, 4);
    PopId(ui);
    PopId(ui);
    check(row3 != row4, "index-keyed ids differ per row");
  }

  // ----------------------------------------------------------------------- //
  std::cout << "button behaviour\n";

  {
    UIContext ui;
    UI_Init(ui);
    const Rectangle bounds{0.0f, 0.0f, 100.0f, 40.0f};

    auto frame = [&](InputState input, bool enabled, uint64_t id, bool& hovered, bool& held,
                     bool& released) {
      UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, ui.nowMs + 16.0, input);
      const bool clicked = UI_ButtonBehavior(ui, id, bounds, enabled, hovered, held, released);
      UI_EndFrame(ui);
      return clicked;
    };

    bool hovered = false;
    bool held = false;
    bool released = false;

    // Hover alone marks the widget hot but never clicks it.
    check(!frame(mouseAt(20.0f, 20.0f), true, 7, hovered, held, released),
          "hover alone does not click");
    check(hovered && !held && !released, "hover is reported");
    // Press captures, hold reports held, release inside is the click.
    check(!frame(mouseAt(20.0f, 20.0f, true, true), true, 7, hovered, held, released),
          "press alone does not click");
    check(ui.activeId == 7, "the press captures the mouse");
    check(held, "the second frame reports the hold");

    check(!frame(mouseAt(20.0f, 20.0f, true), true, 7, hovered, held, released),
          "still held is not a click");
    check(held, "held stays true while the button is down");

    check(frame(mouseAt(20.0f, 20.0f, false, false, true), true, 7, hovered, held, released),
          "release inside clicks");
    check(ui.activeId == 0, "the click releases the capture");
    check(released, "the release is reported");

    // A press that ends outside the widget is cancelled, the way every desktop toolkit
    // reads a drag-off release.
    frame(mouseAt(20.0f, 20.0f, true, true), true, 7, hovered, held, released);
    check(ui.activeId == 7, "the drag-off press captured");
    check(!frame(mouseAt(400.0f, 300.0f, false, false, true), true, 7, hovered, held, released),
          "releasing outside cancels the click");
    check(ui.activeId == 0, "a cancelled press still releases the capture");

    // A disabled widget never takes hot and never captures.
    check(!frame(mouseAt(20.0f, 20.0f, true, true), false, 7, hovered, held, released),
          "a disabled widget does not click");
    check(!hovered, "a disabled widget is not hovered");
    check(ui.activeId == 0, "a disabled widget does not capture");

    // A modal blocks everything underneath it.
    UI_SetModal(ui, true);
    check(UI_IsBlocked(ui), "the modal flag is readable");
    check(!frame(mouseAt(20.0f, 20.0f, true, true), true, 7, hovered, held, released),
          "a modal blocks the widget underneath");
    check(!hovered, "a blocked widget is not hovered");
    UI_SetModal(ui, false);
    check(!UI_IsBlocked(ui), "the modal flag clears");

    // A capture belongs to one widget: a second widget under the cursor must not take it.
    frame(mouseAt(20.0f, 20.0f, true, true), true, 7, hovered, held, released);
    check(ui.activeId == 7, "the first widget owns the capture");
    UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, 1000.0, mouseAt(20.0f, 20.0f, true));
    bool otherHovered = false;
    bool otherHeld = false;
    bool otherReleased = false;
    check(!UI_ButtonBehavior(ui, 8, bounds, true, otherHovered, otherHeld, otherReleased),
          "an overlapping widget cannot click while another has the capture");
    check(!otherHeld, "an overlapping widget does not report the hold");
    UI_EndFrame(ui);
  }

  // ----------------------------------------------------------------------- //
  std::cout << "virtual resolution\n";

  {
    // The default design space is the window: the identity mapping the screens are authored
    // against today.
    UIContext ui;
    UI_Init(ui);
    UI_BeginFrame(ui, 1440, 860, 1.0f / 60.0f, 0.0, mouseAt(700.0f, 400.0f));
    checkNear(ui.scale, 1.0f, "identity scale");
    checkNear(ui.input.mouse.x, 700.0f, "the mouse is untouched in identity space");
    checkNear(ui.virtualScreen.width, 1440.0f, "the design space follows the window");

    // A locked 1920x1080 design space letterboxes the pointer instead.
    UIContext scaled;
    UI_Init(scaled);
    UI_SetDesignSpace(scaled, 1920.0f, 1080.0f);
    UI_BeginFrame(scaled, 1440, 860, 1.0f / 60.0f, 0.0, mouseAt(0.0f, 25.0f));
    checkNear(scaled.scale, 0.75f, "1440 wide fits 1920 at three quarters", 1e-4f);
    checkNear(scaled.offset.x, 0.0f, "no horizontal letterbox at 4:3-ish", 1e-4f);
    checkNear(scaled.offset.y, 25.0f, "the vertical letterbox is cent loose", 1e-3f);
    checkNear(scaled.input.mouse.x, 0.0f, "the top-left of the design space maps to the origin");
    checkNear(scaled.input.mouse.y, 0.0f, "the letterbox offset is removed from the pointer");

    UI_BeginFrame(scaled, 1440, 860, 1.0f / 60.0f, 16.0, mouseAt(720.0f, 430.0f));
    checkNear(scaled.input.mouse.x, 960.0f, "the pointer maps into design space");
    checkNear(scaled.input.mouse.y, 540.0f, "vertically centred");

    checkNear(UI_VirtualMouse(scaled, {1440.0f, 835.0f}).x, 1920.0f, "the far edge maps across");
    checkNear(UI_VirtualMouse(scaled, {0.0f, 835.0f}).y, 1080.0f, "the bottom edge maps down");

    // The zones come from the design space, not the window, so a widget can be authored
    // against 1920x1080 and stay put at every resolution in the matrix.
    checkNear(scaled.topBar.height, 64.0f, "top bar zone");
    checkNear(scaled.console.y, 1080.0f - 56.0f, "console zone sits at the design bottom");
    checkNear(scaled.mapRegion.height, 1080.0f - 64.0f - 56.0f, "map zone fills the middle");
    checkNear(scaled.minimapRegion.width, 260.0f, "minimap zone on the left");
    checkNear(scaled.commandRegion.x + scaled.commandRegion.width, 1920.0f,
              "command zone on the right");
  }

  // ----------------------------------------------------------------------- //
  std::cout << "animated values\n";

  {
    UIContext ui;
    UI_Init(ui);
    float previous = 0.0f;
    bool monotonic = true;
    for (int frame = 0; frame < 120; ++frame) {
      UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, static_cast<double>(frame) * 16.0,
                    mouseAt(0.0f, 0.0f));
      const float value = UI_Anim(ui, 11, AnimChannel::Hover, 1.0f, 12.0f);
      if (value < previous) monotonic = false;
      if (value > 1.0f + 1e-4f) monotonic = false;
      previous = value;
    }
    check(monotonic, "the hover channel eases toward its target without overshoot");
    checkNear(previous, 1.0f, "the hover channel settles at its target", 1e-3f);

    UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, 3000.0, mouseAt(0.0f, 0.0f));
    check(UI_Anim(ui, 11, AnimChannel::Press, 1.0f, 12.0f) > 0.0f,
          "channels are independent per widget");

    // Garbage-collector: state untouched for longer than the TTL is dropped, so a long
    // session does not accumulate a state entry for every row ever hovered.
    UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, 100.0, mouseAt(0.0f, 0.0f));
    UI_Anim(ui, 99, AnimChannel::Hover, 1.0f);
    UI_GCWidgets(ui, 10.0);
    check(ui.widgets.count(11) == 1, "recent state survives collection");
    check(ui.widgets.count(99) == 1, "the just-touched widget is kept");

    UI_BeginFrame(ui, 800, 600, 1.0f / 60.0f, 30000.0, mouseAt(0.0f, 0.0f));
    UI_GCWidgets(ui, 10.0);
    check(ui.widgets.count(99) == 0, "stale state is collected");
  }

  // ----------------------------------------------------------------------- //
  std::cout << "hotkey map and router\n";

  {
    HotkeyMap map;
    map.bind(KEY_A, 42);
    map.bind(KEY_B, 43);
    check(map.find(KEY_A) == 42, "a bound key resolves to its command");
    check(map.find(KEY_C) == 0, "an unbound key resolves to nothing");
    map.bind(KEY_A, 44);
    check(map.find(KEY_A) == 44, "rebinding replaces the command");
    map.clear();
    check(map.find(KEY_A) == 0, "clearing the map drops every binding");
  }

  {
    check(screenFromName("port") == ScreenId::Port, "the harness name maps to the port screen");
    check(screenFromName("modules") == ScreenId::Port, "modules is the port screen's overlay");
    check(screenFromName("nav") == ScreenId::Nav, "the harness name maps to the planner");
    check(screenFromName("shipyard") == ScreenId::Shipyard, "the harness name maps to the yard");
    check(screenFromName("research") == ScreenId::Research, "the harness name maps to the tree");
    check(screenFromName("admiralty") == ScreenId::Admiralty, "the harness name maps to the desk");
    check(screenFromName("pause") == ScreenId::Settings, "pause is the settings surface");
    check(screenFromName("nonsense") == ScreenId::Map, "an unknown name falls back to the chart");

    check(std::string(screenName(ScreenId::Admiralty)) == "admiralty", "names round-trip");
    check(std::string(screenName(ScreenId::Shipyard)) == "shipyard", "names round-trip again");

    UIContext ui;
    UI_Init(ui);
    checkNear(ui.screenT, 1.0f, "the router starts settled");

    UI_SetScreen(ui, ScreenId::Fleet);
    check(ui.screen == ScreenId::Fleet && ui.prevScreen == ScreenId::Map, "the router records the change");
    checkNear(ui.screenT, 0.0f, "a change restarts the transition");
    UI_SetScreen(ui, ScreenId::Fleet);
    checkNear(ui.screenT, 0.0f, "re-setting the same screen does not restart it twice");

    UI_BeginFrame(ui, 800, 600, 0.45f, 0.0, mouseAt(0.0f, 0.0f));
    checkNear(ui.screenT, 1.0f, "the transition completes in one screen-length step");
  }

  // ----------------------------------------------------------------------- //
  std::cout << "\n" << (g_checks - g_failures) << "/" << g_checks << " checks passed\n";
  return g_failures == 0 ? 0 : 1;
}
