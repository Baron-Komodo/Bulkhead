#include "ui_screens.h"

namespace sea::ui {

ScreenId screenFromName(const std::string& name) {
  if (name == "nav") return ScreenId::Nav;
  if (name == "port" || name == "modules") return ScreenId::Port;
  if (name == "shipyard") return ScreenId::Shipyard;
  if (name == "fleet") return ScreenId::Fleet;
  if (name == "research") return ScreenId::Research;
  if (name == "admiralty") return ScreenId::Admiralty;
  if (name == "government") return ScreenId::Government;
  if (name == "pause" || name == "settings") return ScreenId::Settings;
  if (name == "confirm") return ScreenId::Confirm;
  if (name == "diplomacy") return ScreenId::Diplomacy;
  return ScreenId::Map;
}

void UI_Route(UIContext& context) { UI_UpdateTransitions(context); }

}  // namespace sea::ui
