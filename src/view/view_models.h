#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include "raylib.h"

namespace sea::view {

// ---------------------------------------------------------------------------
// View Models: Read-only, UI-safe data representations of simulation state.
// ---------------------------------------------------------------------------

struct ResourcesVM {
  double money = 0.0;
  double moneyPerSec = 0.0;
  int researchPoints = 0;
  int researchPerSec = 0;
  int ownedPortCount = 0;
  int ownedVesselCount = 0;
  int hiredAdmiralCount = 0;
  int maxFleets = 0;
  int maxShipsPerFleet = 0;
};

struct PortModuleVM {
  int slotIndex = 0;
  int moduleId = 0;
  std::string name;
  std::string icon;
};

struct PortVM {
  int id = 0;
  std::string name;
  float lat = 0.0f;
  float lon = 0.0f;
  std::string countryIso2;
  std::string countryName;
  int level = 1;
  int maxLevel = 4;
  int slotCount = 1;
  double upgradeCost = 0.0;
  float defence = 0.0f;
  float maxDefence = 0.0f;
  bool isOwned = false;
  bool isContested = false;
  bool isDefeated = false;
  int factionId = 0;
  std::string factionName;
  std::vector<PortModuleVM> modules;
};

enum class FireOrderVM { Hold = 0, ReturnFire = 1, FireAtWill = 2, Bombard = 3 };

struct NavalUnitVM {
  int id = 0;
  std::string name;
  std::string className;
  int hullClass = 0;
  float health = 0.0f;
  float maxHealth = 100.0f;
  float armor = 0.0f;
  float speed = 0.0f;
  float power = 0.0f;
  float reachKm = 0.0f;
  Vector2 position{0.0f, 0.0f};  // lat, lng
  float heading = 0.0f;
  int homePortId = 0;
  int fleetId = 0;
  FireOrderVM fireOrder = FireOrderVM::FireAtWill;
  bool canHeal = false;
  bool isPlayer = true;
  bool isUnderFire = false;
};

struct FleetVM {
  int id = 0;
  std::string name;
  int admiralId = 0;
  std::string admiralName;
  int shipCount = 0;
  int atSea = 0;
  int engaged = 0;
  int docked = 0;
  int damaged = 0;
  int sunk = 0;
  int capacity = 0;
  float health = 0.0f;
  float maxHealth = 0.0f;
  float power = 0.0f;
  std::vector<int> unitIds;
};

struct AdmiralVM {
  int id = 0;
  std::string name;
  int level = 1;
  int experience = 0;
  int buffKind = 0;
  std::string buffDescription;
  int assignedFleetId = 0;
  std::string portraitPath;
  std::string nationality;
  bool isHired = false;
};

struct TechVM {
  int id = 0;
  std::string code;
  std::string name;
  std::string description;
  int category = 0;
  int cost = 0;
  bool acquired = false;
  bool available = false;
  std::vector<int> prereqIds;
};

struct VoyageVM {
  std::string id;
  int fromPortId = 0;
  int toPortId = 0;
  std::string fromPortName;
  std::string toPortName;
  int vesselId = 0;
  std::string vesselName;
  std::string cargoCode;
  std::string cargoDescription;
  double distanceKm = 0.0;
  double durationMs = 0.0;
  double startedAtMs = 0.0;
  double progress = 0.0;  // 0.0 to 100.0
};

struct FactionVM {
  int id = 0;
  std::string name;
  std::string homePortName;
  int portCount = 0;
  int shipCount = 0;
  Color crestColor{200, 200, 200, 255};
};

struct GovernmentVM {
  int playerRegion = 0;
  std::string countryIso2;
  std::string countryName;
  int starterPortId = 0;
  double ministerReplaceCost = 0.0;
};

struct DateTimeVM {
  double gameTimeMs = 0.0;
  int day = 1;
  int month = 1;
  int year = 1805;
  std::string formattedDate;
  std::string formattedClock;
};

}  // namespace sea::view
