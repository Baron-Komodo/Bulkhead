#pragma once

#include <deque>
#include <mutex>
#include <string>
#include <variant>
#include <vector>
#include "raylib.h"

namespace sea::view {

// ---------------------------------------------------------------------------
// Commands: Strongly-typed mutation requests submitted by the UI to the sim.
// ---------------------------------------------------------------------------

struct CmdMoveUnits {
  std::vector<int> unitIds;
  Vector2 targetWorld{0.0f, 0.0f};  // lat, lon
};

struct CmdAttackTarget {
  std::vector<int> unitIds;
  int targetUnitId = 0;
};

struct CmdAttackPort {
  std::vector<int> unitIds;
  int portId = 0;
};

struct CmdStopUnits {
  std::vector<int> unitIds;
};

struct CmdReturnToPort {
  std::vector<int> unitIds;
  int portId = 0;
};

struct CmdEngageNearest {
  int unitId = 0;
};

struct CmdRepairShip {
  int unitId = 0;
};

enum class FireOrderCmd { Hold = 0, ReturnFire = 1, FireAtWill = 2, Bombard = 3 };

struct CmdSetFireOrder {
  std::vector<int> unitIds;
  FireOrderCmd order = FireOrderCmd::FireAtWill;
};

struct CmdClaimPort {
  int portId = 0;
};

struct CmdStormPort {
  int portId = 0;
};

struct CmdUpgradePort {
  int portId = 0;
};

struct CmdInstallModule {
  int portId = 0;
  int slotIndex = 0;
  int moduleId = 0;
};

struct CmdHireFisherman {
  int portId = 0;
};

struct CmdBuildShip {
  int portId = 0;
  int vesselId = 0;
  bool isNaval = true;
};

struct CmdCancelBuild {
  int portId = 0;
  int queueIndex = 0;
};

struct CmdDispatchVoyage {
  int fromPortId = 0;
  int toPortId = 0;
  int vesselId = 0;
  std::string cargoCode;
};

struct CmdCancelVoyage {
  std::string voyageId;
};

struct CmdResearchTech {
  int techId = 0;
};

struct CmdCreateFleet {
  std::string name;
};

struct CmdRenameFleet {
  int fleetId = 0;
  std::string newName;
};

struct CmdDisbandFleet {
  int fleetId = 0;
};

struct CmdAssignUnitToFleet {
  int fleetId = 0;
  int unitId = 0;
};

struct CmdRemoveUnitFromFleet {
  int fleetId = 0;
  int unitId = 0;
};

struct CmdRecruitAdmiral {
  int admiralId = 0;
  int fleetId = 0;
};

struct CmdAssignAdmiral {
  int admiralId = 0;
  int fleetId = 0;
};

struct CmdDismissAdmiral {
  int fleetId = 0;
};

struct CmdReleaseAdmiral {
  int admiralId = 0;
};

struct CmdReplaceMinister {
  int ministerIndex = 0;
};

struct CmdNewGame {
  int region = 0;
  std::string countryIso2;
};

struct CmdSetPause {
  bool paused = false;
};

struct CmdSetSpeed {
  int speedMultiplier = 1;  // 1x, 2x, 3x
};

struct CmdSaveGame {
  std::string slotOrPath;
};

struct CmdLoadGame {
  std::string slotOrPath;
};

struct CmdDebugGrant {
  double money = 0.0;
  int researchPoints = 0;
};

using Command = std::variant<
    CmdMoveUnits,
    CmdAttackTarget,
    CmdAttackPort,
    CmdStopUnits,
    CmdReturnToPort,
    CmdEngageNearest,
    CmdRepairShip,
    CmdSetFireOrder,
    CmdClaimPort,
    CmdStormPort,
    CmdUpgradePort,
    CmdInstallModule,
    CmdHireFisherman,
    CmdBuildShip,
    CmdCancelBuild,
    CmdDispatchVoyage,
    CmdCancelVoyage,
    CmdResearchTech,
    CmdCreateFleet,
    CmdRenameFleet,
    CmdDisbandFleet,
    CmdAssignUnitToFleet,
    CmdRemoveUnitFromFleet,
    CmdRecruitAdmiral,
    CmdAssignAdmiral,
    CmdDismissAdmiral,
    CmdReleaseAdmiral,
    CmdReplaceMinister,
    CmdNewGame,
    CmdSetPause,
    CmdSetSpeed,
    CmdSaveGame,
    CmdLoadGame,
    CmdDebugGrant>;

// ---------------------------------------------------------------------------
// CommandBus: Ring buffer / queue for buffering commands between UI and Sim.
// ---------------------------------------------------------------------------
class CommandBus {
 public:
  void push(Command cmd) {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.push_back(std::move(cmd));
  }

  bool pop(Command& cmd) {
    std::lock_guard<std::mutex> lock(mutex_);
    if (queue_.empty()) return false;
    cmd = std::move(queue_.front());
    queue_.pop_front();
    return true;
  }

  template <typename Handler>
  void drain(Handler&& handler) {
    std::deque<Command> local;
    {
      std::lock_guard<std::mutex> lock(mutex_);
      local.swap(queue_);
    }
    for (auto& cmd : local) {
      handler(cmd);
    }
  }

  size_t size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.size();
  }

  bool empty() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return queue_.empty();
  }

  void clear() {
    std::lock_guard<std::mutex> lock(mutex_);
    queue_.clear();
  }

 private:
  mutable std::mutex mutex_;
  std::deque<Command> queue_;
};

}  // namespace sea::view
