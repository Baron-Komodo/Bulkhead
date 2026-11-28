#include <cmath>
#include <iostream>
#include <string>

#include "game.h"
#include "view/commands.h"
#include "view/events.h"
#include "view/game_view.h"

using namespace sea;
using namespace sea::view;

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

void checkNear(double actual, double expected, const std::string& label,
               double tolerance = 1e-2) {
  check(std::fabs(actual - expected) <= tolerance,
        label + " (got " + std::to_string(actual) + ", want " + std::to_string(expected) + ")");
}

}  // namespace

int main() {
  std::cout << "sim-contract & view-model parity tests\n";

  // Setup a mock game state
  GameState game;
  game.newGame();

  Catalog catalog;
  // Initialize GameView
  GameView view;
  GameViewBuilder::build(game, &catalog, 1000.0, 1, view);

  // 1. Resources parity
  check(view.revision == 1, "revision tracked");
  checkNear(view.res.money, game.money(), "money parity");
  check(view.res.researchPoints == game.researchPoints(), "research points parity");
  check(view.res.ownedPortCount == static_cast<int>(game.ownedPortCount()), "owned port count parity");
  check(view.res.ownedVesselCount == static_cast<int>(game.ownedVesselCount()), "owned vessel count parity");
  check(view.res.hiredAdmiralCount == game.hiredAdmiralCount(), "hired admiral count parity");

  // 2. CommandBus operations
  std::cout << "command bus operations\n";
  CommandBus cmdBus;
  check(cmdBus.empty(), "command bus starts empty");
  check(cmdBus.size() == 0, "size is zero");

  cmdBus.push(CmdDebugGrant{1500.0, 50});
  cmdBus.push(CmdCreateFleet{"1st Home Fleet"});
  check(cmdBus.size() == 2, "command bus queued 2 commands");
  check(!cmdBus.empty(), "command bus not empty");

  EventBus eventBus;
  int commandsExecuted = 0;
  cmdBus.drain([&](const Command& cmd) {
    ++commandsExecuted;
    CommandDispatcher::execute(game, cmd, eventBus, 2000.0);
  });

  check(commandsExecuted == 2, "drained 2 commands");
  check(cmdBus.empty(), "command bus empty after drain");

  // Re-build view to verify command effect
  GameViewBuilder::build(game, &catalog, 2000.0, 2, view);
  checkNear(view.res.money, kBaseMoney + 1500.0, "grant money reflected in GameView");
  check(view.res.researchPoints == 50, "grant research points reflected in GameView");
  check(view.fleets.size() == 1, "created fleet reflected in GameView");
  if (!view.fleets.empty()) {
    check(view.fleets[0].name == "1st Home Fleet", "fleet name matches");
  }

  // 3. Command rejection testing
  std::cout << "command rejection and event bus\n";
  // Try to claim an invalid port that hasn't been defeated
  Command rejectCmd = CmdClaimPort{999999};
  bool result = CommandDispatcher::execute(game, rejectCmd, eventBus, 2500.0);
  check(!result, "invalid port claim rejected");
  check(!eventBus.empty(), "rejection published to EventBus");

  bool sawRejectedEvent = false;
  std::string rejectionReason;
  eventBus.drain([&](const GameEvent& ev) {
    if (std::holds_alternative<EvCommandRejected>(ev)) {
      sawRejectedEvent = true;
      rejectionReason = std::get<EvCommandRejected>(ev).reason;
    }
  });

  check(sawRejectedEvent, "EvCommandRejected event received");
  check(!rejectionReason.empty(), "rejection reason is descriptive: " + rejectionReason);
  check(eventBus.empty(), "event bus empty after drain");

  // 4. Fire order command and view model
  std::cout << "fire order command\n";
  Command fireCmd = CmdSetFireOrder{{}, FireOrderCmd::ReturnFire};
  check(CommandDispatcher::execute(game, fireCmd, eventBus, 3000.0), "set fire order accepted");

  // 5. Fast lookup indexing
  std::cout << "fast lookup indices\n";
  if (!view.fleets.empty()) {
    const int fleetId = view.fleets[0].id;
    const FleetVM* found = view.fleetById(fleetId);
    check(found != nullptr, "fleetById fast lookup succeeds");
    if (found) {
      check(found->name == "1st Home Fleet", "fast lookup returns correct fleet");
    }
  }
  check(view.fleetById(999999) == nullptr, "invalid id lookup safely returns nullptr");

  std::cout << "\n" << g_checks - g_failures << "/" << g_checks << " contract checks passed\n";
  return g_failures == 0 ? 0 : 1;
}
