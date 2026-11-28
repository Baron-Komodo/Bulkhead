#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

#include "view/commands.h"
#include "view/events.h"
#include "view/view_models.h"

// Forward declaration so UI never needs game.h
namespace sea {
class GameState;
class Catalog;
}

namespace sea::view {

// ---------------------------------------------------------------------------
// GameView: Immutable snapshot of the simulation presented to the UI.
// ---------------------------------------------------------------------------
struct GameView {
  uint32_t revision = 0;
  double nowMs = 0.0;

  ResourcesVM res;
  std::vector<PortVM> ports;
  std::vector<NavalUnitVM> units;
  std::vector<FleetVM> fleets;
  std::vector<TechVM> techs;
  std::vector<AdmiralVM> admirals;
  std::vector<VoyageVM> voyages;
  std::vector<FactionVM> factions;
  GovernmentVM government;
  DateTimeVM clock;

  bool paused = false;
  int speed = 1;

  // Quick lookup indices (rebuilt during build)
  std::unordered_map<int, size_t> portIndexById;
  std::unordered_map<int, size_t> unitIndexById;
  std::unordered_map<int, size_t> fleetIndexById;
  std::unordered_map<int, size_t> techIndexById;
  std::unordered_map<int, size_t> admiralIndexById;

  const PortVM* portById(int id) const {
    auto it = portIndexById.find(id);
    return it != portIndexById.end() ? &ports[it->second] : nullptr;
  }

  const NavalUnitVM* unitById(int id) const {
    auto it = unitIndexById.find(id);
    return it != unitIndexById.end() ? &units[it->second] : nullptr;
  }

  const FleetVM* fleetById(int id) const {
    auto it = fleetIndexById.find(id);
    return it != fleetIndexById.end() ? &fleets[it->second] : nullptr;
  }

  const TechVM* techById(int id) const {
    auto it = techIndexById.find(id);
    return it != techIndexById.end() ? &techs[it->second] : nullptr;
  }

  const AdmiralVM* admiralById(int id) const {
    auto it = admiralIndexById.find(id);
    return it != admiralIndexById.end() ? &admirals[it->second] : nullptr;
  }
};

// ---------------------------------------------------------------------------
// GameViewBuilder: Constructs the GameView from GameState.
// ---------------------------------------------------------------------------
class GameViewBuilder {
 public:
  static void build(const GameState& game, const Catalog* catalog, double nowMs,
                    uint32_t revision, GameView& outView);
};

// ---------------------------------------------------------------------------
// CommandDispatcher: Executes commands against GameState, logging events.
// ---------------------------------------------------------------------------
class CommandDispatcher {
 public:
  static bool execute(GameState& game, const Command& cmd, EventBus& events,
                      double nowMs);
};

}  // namespace sea::view
