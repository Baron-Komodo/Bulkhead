// Ocean Builder, desktop edition: a C++ / raylib port of the maritime trading game.
//
// The game is single-player and offline. It loads the same data the web build ships
// (ports, vessels, the sea-routing grid, trade flows and country outlines) and keeps its
// progress in a local save file instead of an account.

#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <string>
#include <iostream>
#include "raylib.h"
#include "rlgl.h"
#include <vector>
#include "ui.h"
#include "ui/ui_core.h"
#include "ui/ui_input.h"

namespace {

int envInt(const char* name, int fallback) {
  const char* value = std::getenv(name);
  if (value == nullptr || *value == '\0') return fallback;
  return std::atoi(value);
}

}  // namespace


namespace {

// The slogan appended to the window title. This used to be called `random()`, which collides
// with libc's `int random(void)`; MinGW does not declare that function, so the clash only
// showed up when the game was built with a compiler that does.
std::string windowSlogan() {
  std::srand(static_cast<unsigned>(std::time(nullptr)));
  std::vector<std::string> sentences = {"Now on MS DOS", "75 20 6E 65 72 64", "Admin is doing it sideways! ", "There is nothing we can do", "another 2000 hour of joy", "Duke fishron approved", "好久没见"};
  return sentences.at(static_cast<size_t>(std::rand()) % sentences.size());
}

}  // namespace

int main() {
  // The game opens full screen. The screenshot automation still needs a plain window at a
  // known size (a fullscreen mode ignores the requested width and height), so it opts out.
  const bool windowedForCapture = std::getenv("SEA_BUILDER_SCREENSHOT") != nullptr ||
                                  std::getenv("SEA_BUILDER_WIDTH") != nullptr ||
                                  std::getenv("SEA_BUILDER_HEIGHT") != nullptr;
  SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_WINDOW_RESIZABLE | FLAG_VSYNC_HINT |
                 (windowedForCapture ? 0 : FLAG_FULLSCREEN_MODE));

  // The window size can be overridden so the screenshot automation can run on a display
  // smaller than the default 1440x860 (a drawable smaller than the window would clip the
  // right-hand panels out of every capture).
  // SEA_BUILDER_RES holds the resolution matrix from the UI master prompt (1280x720,
  // 1920x1080, 2560x1440, ...). It sets both axes, unless WIDTH or HEIGHT was given
  // explicitly, which keeps the existing single-axis recipe working.
  int windowWidth = envInt("SEA_BUILDER_WIDTH", 1920);
  int windowHeight = envInt("SEA_BUILDER_HEIGHT", 1080);
  const char* resolution = std::getenv("SEA_BUILDER_RES");
  if (resolution != nullptr && std::getenv("SEA_BUILDER_WIDTH") == nullptr &&
      std::getenv("SEA_BUILDER_HEIGHT") == nullptr) {
    int matrixWidth = 0;
    int matrixHeight = 0;
    if (std::sscanf(resolution, "%dx%d", &matrixWidth, &matrixHeight) == 2 &&
        matrixWidth >= 320 && matrixHeight >= 240) {
      windowWidth = matrixWidth;
      windowHeight = matrixHeight;
    }
  }
  InitWindow(windowWidth, windowHeight,
             ("Ocean Builder - " + windowSlogan()).c_str());
  SetTargetFPS(60);

  sea::App app;
  app.init();

  // The UI subsystem's per-frame context: pointer identity, hover/press capture, screen
  // routing and the named layout zones. The screens still draw themselves for now; this is
  // the frame they will be migrated into, one screen at a time.
  sea::ui::UIContext uiContext;
  sea::ui::UI_Init(uiContext);

  // Scripted smoke test: SEA_BUILDER_DEMO claims ports and plots a route, and
  // SEA_BUILDER_SCREENSHOT saves a frame to disk, so the game can be exercised without a
  // person at the keyboard.
  const bool demo = std::getenv("SEA_BUILDER_DEMO") != nullptr;
  const bool startVoyage = std::getenv("SEA_BUILDER_START_VOYAGE") != nullptr;
  const char* screen = std::getenv("SEA_BUILDER_SCREEN");
  const char* screenshot = std::getenv("SEA_BUILDER_SCREENSHOT");
  const int captureFrame = envInt("SEA_BUILDER_FRAME", 40);
  const int stopFrame = envInt("SEA_BUILDER_FRAMES", -1);

  int frame = 0;
  double secondTimer = 0.0;

  // The pointer is loaded once, in both of its artworks: the arrow for ordinary use and the
  // attack reticle for anything hostile under it. The old code read only the path current at
  // startup, so switching to the reticle never took effect. ESC is reserved for the pause
  // menu, so it must not also close the window.
  const Texture2D basicCursor = LoadTexture("data/cursor/basic.png");
  const Texture2D attackCursor = LoadTexture("data/cursor/attack.png");
  HideCursor();

  InitAudioDevice();              // Initialize audio device
   Music music = LoadMusicStream("data/audio/Rule Britannia.mp3");
   PlayMusicStream(music);
   float volume = 0.8f;            // Default audio volume [0.0f..1.0f]

  SetExitKey(KEY_NULL);
     SetMusicVolume(music, volume);


  bool tutorial = true;
  app.launchTuto();

  while (!app.shouldClose()) {
    UpdateMusicStream(music);  // no stream until the audio device is initialised above

    // Elapsed time since the window opened, in milliseconds: the game clock every voyage
    // is measured against.
    const double nowMs = GetTime() * 1000.0;

    // One UI frame: the pointer is read once and every widget hit-tests against the same
    // snapshot, so a frame can never see two different mouse positions.
    sea::ui::InputState uiInput;
    sea::ui::ReadInput(uiInput);
    sea::ui::UI_BeginFrame(uiContext, GetScreenWidth(), GetScreenHeight(), GetFrameTime(),
                           nowMs, uiInput);



    if (demo && frame == 2) app.debugDemo();
    if (startVoyage && demo && frame == 6) app.debugStartVoyage();
    if (screen != nullptr && frame == 8) app.debugShowScreen(screen);


    BeginDrawing();
    // std::cout << std::to_string(GetFrameTime()) << " " << std::to_string(nowMs) << std::endl;



    app.update(GetFrameTime(), nowMs);

    secondTimer += GetFrameTime();
    // Trigger each second, but only once the start menu has handed over to the game.
    if (secondTimer >= 1.0) {
        secondTimer -= 1.0;
        if (app.isPlaying()){
          app.game_.changeMoney(app.game_.passiveIncomePerSecond());

          app.game_.changeResearchPoint(app.game_.passiveResearchPoint());
        }

    }

    app.draw();
    if (screenshot != nullptr && frame == captureFrame) {
      // TakeScreenshot reads the framebuffer directly and raylib only flushes its draw
      // batch in EndDrawing, so force the flush first or the capture comes back empty.
      rlDrawRenderBatchActive();
      TakeScreenshot(screenshot);
    }

    // The frame picks whichever artwork the interface asked for this frame: the arrow by
    // default, the reticle whenever a hostile target sits under the pointer.
    const Texture2D& texture =
        sea::App::cursor.find("attack") != std::string::npos ? attackCursor : basicCursor;
    const Vector2 mouse = GetMousePosition();
    const float cursorScale = 1.0f;
    // DrawTextureEx places the texture's top-left corner at the position, which leaves the
    // art hanging down-right of the real pointer. Shift by its own hot-third so the tip
    // stays on the true pointer position, and cast a one-pixel drop so the white artwork
    // stays legible over chart paper.
    const Vector2 cursorOffset = {texture.width * cursorScale * 0.38f,
                                  texture.height * cursorScale * 0.31f};
    DrawTextureEx(texture, {mouse.x - cursorOffset.x + 1.0f, mouse.y - cursorOffset.y + 1.0f},
                  0.0f, cursorScale, Color{0, 0, 0, 90});
    DrawTextureEx(texture, {mouse.x - cursorOffset.x, mouse.y - cursorOffset.y}, 0.0f,
                  cursorScale, WHITE);

    // DrawCircleV(GetMousePosition(), 40, ballColor);

    sea::ui::UI_EndFrame(uiContext);
    EndDrawing();


    if (demo && (frame == 3 || frame == captureFrame || (frame % 600) == 0)) {
      std::printf("[demo] frame %d: %s\n", frame, app.debugStatus().c_str());
      std::fflush(stdout);
    }

    ++frame;



    if (screenshot != nullptr && frame > captureFrame) break;
    if (stopFrame > 0 && frame > stopFrame) break;
  }

  sea::ui::UI_Shutdown();
  UnloadTexture(basicCursor);
  UnloadTexture(attackCursor);
  CloseWindow();
  return 0;
}
