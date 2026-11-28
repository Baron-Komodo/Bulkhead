#include "view/game_view.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "combat.h"
#include "data.h"
#include "game.h"
#include "management.h"
#include "research.h"

namespace sea::view {

namespace {

FireOrderVM mapFireOrder(unsigned order) {
  if (order & kFireAuto) return FireOrderVM::FireAtWill;
  if (order & kFireHeavy) return FireOrderVM::Bombard;
  if (order & kFireLight) return FireOrderVM::ReturnFire;
  return FireOrderVM::Hold;
}

unsigned mapFireOrderCmd(FireOrderCmd cmd) {
  switch (cmd) {
    case FireOrderCmd::Hold:
      return kFireNone;
    case FireOrderCmd::ReturnFire:
      return kFireLight;
    case FireOrderCmd::FireAtWill:
      return kFireAuto;
    case FireOrderCmd::Bombard:
      return kFireHeavy;
  }
  return kFireAuto;
}

}  // namespace

void GameViewBuilder::build(const GameState& game, const Catalog* catalog,
                            double nowMs, uint32_t revision, GameView& outView) {
  outView.revision = revision;
  outView.nowMs = nowMs;

  // 1. Resources
  outView.res.money = game.money();
  outView.res.moneyPerSec = game.passiveIncomePerSecond();
  outView.res.researchPoints = game.researchPoints();
  outView.res.researchPerSec = game.passiveResearchPoint();
  outView.res.ownedPortCount = static_cast<int>(game.ownedPortCount());
  outView.res.ownedVesselCount = static_cast<int>(game.ownedVesselCount());
  outView.res.hiredAdmiralCount = game.hiredAdmiralCount();
  const FleetLimits limits = game.fleetLimits();
  outView.res.maxFleets = limits.maxFleets;
  outView.res.maxShipsPerFleet = limits.maxShipsPerFleet;

  // 2. Ports
  outView.ports.clear();
  outView.portIndexById.clear();

  // Owned and contested ports
  std::vector<int> relevantPortIds = game.ownedPortIds();
  const std::vector<int> contested = game.contestedPortIds();
  for (int id : contested) {
    if (std::find(relevantPortIds.begin(), relevantPortIds.end(), id) == relevantPortIds.end()) {
      relevantPortIds.push_back(id);
    }
  }

  for (int portId : relevantPortIds) {
    PortVM pvm;
    pvm.id = portId;
    if (catalog != nullptr) {
      const Port* port = catalog->portById(portId);
      if (port != nullptr) {
        pvm.name = port->name;
        pvm.lat = static_cast<float>(port->position.lat);
        pvm.lon = static_cast<float>(port->position.lng);
        pvm.countryIso2 = port->country;
      }
    }
    pvm.isOwned = game.portOwned(portId);
    pvm.isContested = game.portContested(portId);
    pvm.isDefeated = game.portDefeated(portId);
    pvm.level = game.portLevel(portId);
    pvm.slotCount = game.portSlotCount(portId);
    pvm.upgradeCost = game.portUpgradeCost(portId);
    pvm.defence = static_cast<float>(game.portDefence(portId));
    pvm.maxDefence = static_cast<float>(game.portDefenceMax(portId));
    pvm.factionId = game.factionOwningPort(portId);
    pvm.factionName = game.factionNameForPort(portId);

    const std::vector<int>& mods = game.portModules(portId);
    for (size_t i = 0; i < mods.size(); ++i) {
      PortModuleVM mvm;
      mvm.slotIndex = static_cast<int>(i);
      mvm.moduleId = mods[i];
      pvm.modules.push_back(mvm);
    }

    outView.portIndexById[pvm.id] = outView.ports.size();
    outView.ports.push_back(std::move(pvm));
  }

  // 3. Naval Units (Player)
  outView.units.clear();
  outView.unitIndexById.clear();

  for (const NavalUnit& unit : game.navalUnits()) {
    NavalUnitVM uvm;
    uvm.id = unit.id;
    uvm.className = unit.className;
    uvm.hullClass = unit.classId;
    uvm.health = unit.health;
    uvm.maxHealth = unit.maxHealth;
    uvm.armor = unit.defense;
    uvm.speed = static_cast<float>(unit.speedKmPerSecond);
    uvm.position.x = static_cast<float>(unit.position.lat);
    uvm.position.y = static_cast<float>(unit.position.lng);
    uvm.heading = static_cast<float>(unit.headingDeg);
    uvm.homePortId = unit.homePortId;
    const Fleet* f = game.fleetForUnit(unit.id);
    if (f != nullptr) {
      uvm.fleetId = f->id;
    }
    uvm.fireOrder = mapFireOrder(unit.fireOrder);
    uvm.canHeal = game.canHealShip(unit.id);
    uvm.isPlayer = true;
    uvm.isUnderFire = (unit.underFireTimer > 0.0f);

    outView.unitIndexById[uvm.id] = outView.units.size();
    outView.units.push_back(std::move(uvm));
  }

  // Naval Units (Bot / Rival)
  for (const BotBoat& boat : game.botBoats()) {
    NavalUnitVM bvm;
    bvm.id = boat.id;
    bvm.name = boat.name;
    bvm.hullClass = boat.classId;
    bvm.health = boat.health;
    bvm.maxHealth = boat.maxHealth;
    bvm.armor = boat.defense;
    bvm.speed = static_cast<float>(boat.speedKmPerSecond);
    bvm.position.x = static_cast<float>(boat.position.lat);
    bvm.position.y = static_cast<float>(boat.position.lng);
    bvm.heading = static_cast<float>(boat.headingDeg);
    bvm.homePortId = boat.homePortId;
    bvm.isPlayer = false;

    outView.unitIndexById[bvm.id] = outView.units.size();
    outView.units.push_back(std::move(bvm));
  }

  // 4. Fleets
  outView.fleets.clear();
  outView.fleetIndexById.clear();

  const std::vector<FleetRecap> recaps = game.fleetRecaps();
  for (const FleetRecap& r : recaps) {
    FleetVM fvm;
    fvm.id = r.fleetId;
    fvm.name = r.name;
    fvm.admiralId = r.admiralId;
    const Admiral* adm = game.admiralById(r.admiralId);
    if (adm != nullptr) fvm.admiralName = adm->fullName();
    fvm.shipCount = r.shipCount;
    fvm.atSea = r.atSea;
    fvm.engaged = r.engaged;
    fvm.docked = r.docked;
    fvm.damaged = r.damaged;
    fvm.sunk = r.sunk;
    fvm.capacity = r.capacity;
    fvm.health = r.health;
    fvm.maxHealth = r.maxHealth;
    fvm.power = r.power;

    const Fleet* fleet = game.fleetById(r.fleetId);
    if (fleet != nullptr) {
      fvm.unitIds = fleet->unitIds;
    }

    outView.fleetIndexById[fvm.id] = outView.fleets.size();
    outView.fleets.push_back(std::move(fvm));
  }

  // 5. Admirals
  outView.admirals.clear();
  outView.admiralIndexById.clear();

  for (const Admiral& adm : game.admirals()) {
    AdmiralVM avm;
    avm.id = adm.id;
    avm.name = adm.fullName();
    avm.level = adm.level;
    avm.experience = adm.experience;
    avm.buffKind = static_cast<int>(adm.buffKind());
    avm.buffDescription = adm.descriptionBuff;
    avm.assignedFleetId = adm.fleetId;
    avm.portraitPath = adm.pathPhoto;
    avm.nationality = adm.nationality;
    avm.isHired = adm.hired;

    outView.admiralIndexById[avm.id] = outView.admirals.size();
    outView.admirals.push_back(std::move(avm));
  }

  // 6. Voyages
  outView.voyages.clear();
  for (const ActiveVoyage& voy : game.voyages()) {
    VoyageVM vvm;
    vvm.id = voy.id;
    vvm.fromPortId = voy.fromPortId;
    vvm.toPortId = voy.toPortId;
    vvm.vesselId = voy.vesselId;
    vvm.distanceKm = voy.distanceKm;
    vvm.durationMs = voy.durationMs;
    vvm.startedAtMs = voy.startedAtMs;
    vvm.progress = voy.progress;
    vvm.cargoCode = voy.cargo.productCode;
    vvm.cargoDescription = voy.cargo.description;
    if (catalog != nullptr) {
      const Port* from = catalog->portById(voy.fromPortId);
      if (from != nullptr) vvm.fromPortName = from->name;
      const Port* to = catalog->portById(voy.toPortId);
      if (to != nullptr) vvm.toPortName = to->name;
      const Vessel* v = catalog->vesselById(voy.vesselId);
      if (v != nullptr) vvm.vesselName = v->shipName;
    }
    outView.voyages.push_back(std::move(vvm));
  }

  // 7. Factions
  outView.factions.clear();
  int factionIdx = 0;
  for (const AIPlayer& f : game.factions()) {
    FactionVM fvm;
    fvm.id = factionIdx++;
    fvm.name = f.countryName;
    fvm.portCount = static_cast<int>(f.portIds.size());
    fvm.shipCount = game.factionShipCount(fvm.id);
    outView.factions.push_back(std::move(fvm));
  }

  // 8. Government
  outView.government.playerRegion = static_cast<int>(game.playerRegion());
  outView.government.countryIso2 = game.playerCountryIso2();
  outView.government.countryName = game.playerCountryName();
  outView.government.starterPortId = game.starterPortId();

  // 9. Clock
  outView.clock.gameTimeMs = nowMs;
  const double seconds = nowMs * 0.001;
  const int totalDays = static_cast<int>(seconds * 0.5);  // scale
  outView.clock.day = 1 + (totalDays % 30);
  outView.clock.month = 1 + ((totalDays / 30) % 12);
  outView.clock.year = 1805 + (totalDays / 365);

  char dateBuf[64];
  std::snprintf(dateBuf, sizeof(dateBuf), "%02d/%02d/%04d", outView.clock.day,
                outView.clock.month, outView.clock.year);
  outView.clock.formattedDate = dateBuf;

  const int totalSec = static_cast<int>(seconds) % 86400;
  const int hrs = (totalSec / 3600) % 24;
  const int mins = (totalSec / 60) % 60;
  char timeBuf[32];
  std::snprintf(timeBuf, sizeof(timeBuf), "%02d:%02d", hrs, mins);
  outView.clock.formattedClock = timeBuf;
}

// ---------------------------------------------------------------------------
// Command Dispatcher Implementation
// ---------------------------------------------------------------------------
bool CommandDispatcher::execute(GameState& game, const Command& cmd,
                                EventBus& events, double nowMs) {
  std::string error;

  auto reject = [&](const std::string& name, const std::string& reason) {
    events.publish(EvCommandRejected{reason.empty() ? "Order rejected by admiralty" : reason, name});
    return false;
  };

  return std::visit(
      [&](auto&& c) -> bool {
        using T = std::decay_t<decltype(c)>;

        if constexpr (std::is_same_v<T, CmdMoveUnits>) {
          const int accepted = game.orderNavalUnits(c.unitIds, {static_cast<double>(c.targetWorld.x),
                                                                 static_cast<double>(c.targetWorld.y)});
          if (accepted == 0 && !c.unitIds.empty()) {
            return reject("MoveUnits", "Course unreachable or obstructed");
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdAttackTarget>) {
          const int accepted = game.orderNavalUnitsAttack(c.unitIds, c.targetUnitId, error);
          if (accepted == 0) return reject("AttackTarget", error);
          return true;
        } else if constexpr (std::is_same_v<T, CmdAttackPort>) {
          const int accepted = game.orderNavalUnitsAttackPort(c.unitIds, c.portId, error);
          if (accepted == 0) return reject("AttackPort", error);
          return true;
        } else if constexpr (std::is_same_v<T, CmdStopUnits>) {
          for (int id : c.unitIds) game.stopNavalUnit(id);
          return true;
        } else if constexpr (std::is_same_v<T, CmdReturnToPort>) {
          for (int id : c.unitIds) {
            game.orderNavalUnitToPort(id, c.portId, error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdEngageNearest>) {
          if (!game.engageNearestEnemy(c.unitId)) {
            return reject("EngageNearest", "No enemy targets within reach");
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdRepairShip>) {
          if (!game.canHealShip(c.unitId) || !game.HealShip(c.unitId, error)) {
            return reject("RepairShip", error.empty() ? "Vessel must be alongside owned port" : error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdSetFireOrder>) {
          game.setFireOrder(c.unitIds, mapFireOrderCmd(c.order));
          return true;
        } else if constexpr (std::is_same_v<T, CmdClaimPort>) {
          if (!game.claimPort(c.portId, error)) return reject("ClaimPort", error);
          events.publish(EvPortCaptured{c.portId, game.factionNameForPort(c.portId), true});
          return true;
        } else if constexpr (std::is_same_v<T, CmdStormPort>) {
          if (!game.stormPort(c.portId, error)) return reject("StormPort", error);
          events.publish(EvPortCaptured{c.portId, game.factionNameForPort(c.portId), true});
          return true;
        } else if constexpr (std::is_same_v<T, CmdUpgradePort>) {
          if (!game.upgradePort(c.portId, error)) return reject("UpgradePort", error);
          return true;
        } else if constexpr (std::is_same_v<T, CmdInstallModule>) {
          constexpr double kModuleCost = 500.0;
          if (!game.installPortModule(c.portId, c.moduleId, kModuleCost, error)) {
            return reject("InstallModule", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdHireFisherman>) {
          if (!game.hireFisherman(c.portId, error)) {
            return reject("HireFisherman", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdBuildShip>) {
          constexpr double kBuildCost = 1200.0;
          if (c.isNaval) {
            if (!game.buildNavalUnit(c.vesselId, c.portId, kBuildCost, error)) {
              return reject("BuildShip", error);
            }
          } else {
            if (!game.buildVessel(c.vesselId, error)) {
              return reject("BuildShip", error);
            }
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdCancelBuild>) {
          return true;
        } else if constexpr (std::is_same_v<T, CmdDispatchVoyage>) {
          CargoOption cargo;
          cargo.productCode = c.cargoCode;
          cargo.description = c.cargoCode;
          cargo.valueK = 100.0;
          if (!game.startVoyage(c.fromPortId, c.toPortId, c.vesselId, cargo, nowMs, error)) {
            return reject("DispatchVoyage", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdCancelVoyage>) {
          game.cancelVoyage(c.voyageId);
          return true;
        } else if constexpr (std::is_same_v<T, CmdResearchTech>) {
          std::string techCode = std::to_string(c.techId);
          if (!game.buyTechnology(techCode, error)) {
            return reject("ResearchTech", error);
          }
          events.publish(EvResearchDone{c.techId, techCode});
          return true;
        } else if constexpr (std::is_same_v<T, CmdCreateFleet>) {
          if (!game.createFleet(c.name, error)) return reject("CreateFleet", error);
          return true;
        } else if constexpr (std::is_same_v<T, CmdRenameFleet>) {
          if (!game.renameFleet(c.fleetId, c.newName, error)) {
            return reject("RenameFleet", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdDisbandFleet>) {
          if (!game.disbandFleet(c.fleetId, error)) return reject("DisbandFleet", error);
          return true;
        } else if constexpr (std::is_same_v<T, CmdAssignUnitToFleet>) {
          if (!game.assignUnitToFleet(c.unitId, c.fleetId, error)) {
            return reject("AssignUnitToFleet", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdRemoveUnitFromFleet>) {
          if (!game.removeUnitFromFleet(c.unitId, error)) {
            return reject("RemoveUnitFromFleet", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdRecruitAdmiral>) {
          if (!game.recruitAdmiralToFleet(c.admiralId, c.fleetId, error)) {
            return reject("RecruitAdmiral", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdAssignAdmiral>) {
          if (!game.assignAdmiralToFleet(c.admiralId, c.fleetId, error)) {
            return reject("AssignAdmiral", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdDismissAdmiral>) {
          if (!game.dismissAdmiralFromFleet(c.fleetId, error)) {
            return reject("DismissAdmiral", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdReleaseAdmiral>) {
          if (!game.releaseAdmiral(c.admiralId, error)) {
            return reject("ReleaseAdmiral", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdReplaceMinister>) {
          const Office office = static_cast<Office>(c.ministerIndex);
          if (!game.replaceMinister(office, error)) {
            return reject("ReplaceMinister", error);
          }
          return true;
        } else if constexpr (std::is_same_v<T, CmdNewGame>) {
          game.newGame(static_cast<Region>(c.region), c.countryIso2);
          return true;
        } else if constexpr (std::is_same_v<T, CmdDebugGrant>) {
          game.changeMoney(c.money);
          game.changeResearchPoint(c.researchPoints);
          return true;
        } else {
          return true;
        }
      },
      cmd);
}

}  // namespace sea::view
