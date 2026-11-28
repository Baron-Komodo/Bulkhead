#pragma once

// The game's screens and input, all immediate-mode: the top bar, the map, the port panel,
// the navigation planner, the fleet and the research tree.

#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "combat_view.h"
#include "fonts.h"
#include "game.h"
#include "map_view.h"
#include "naval_view.h"
#include "raylib.h"




namespace sea {

enum class Screen { Map, Fleet, Research, FleetCommand, Government };

// The number of weapon kinds an armament chip can represent, for the firing-flash clocks.
constexpr int kDeliveryKinds = static_cast<int>(Delivery::Torpedo) + 1;

class App {
 public:
  bool init();
  void update(float deltaSeconds, double nowMs);
  void draw();
  bool shouldClose() const;
  /// False while the start menu or the pause menu is up, so the shell keeps the game clock
  /// stopped behind either of them.
  bool isPlaying() const { return !startMenu_ && !pauseMenu_ && !commissionOpen_; }

  static std::string cursor;
  // Scripted hooks used by the screenshot smoke test (SEA_BUILDER_DEMO etc).
  void debugDemo();
  void debugStartVoyage();
  void debugShowScreen(const std::string& name);
  std::string debugStatus() const;
  GameState getGameState()const {return game_;}


  GameState game_;


 private:
  void handleGlobalKeys();
  void drawStartMenu();
  /// The region commission: the player claims one theatre and a flag nation inside it before
  /// the war opens. Each rival is then given a different theatre.
  void drawCommission();
  /// The Government desk: the theatre, the regional standing, the cabinet and its effects.
  void drawGovernmentScreen();
  /// Pause overlay opened by ESC when no panel or screen has a claim on the key.
  void drawPauseMenu();
  void drawTopBar();
  void drawBottomBar();
  void drawMapScreen();
  void drawPortPanel();
  /// The harbour index: a Stellaris-style side panel listing every port, naval hull and trade
  /// crossing, each row jumping the chart straight to it.
  void drawIndexPanel();
  Rectangle indexPanelBounds() const;
  /// Glides the chart to a plotted target over a second and a half instead of cutting there.
  void panToSlowly(const LatLng& target, float minScale = 6.0f);
  void drawModulePopup();
  /// The armament screen of an owned port: a modal list of the weapons this port can mount.
  void drawArmementPopup();
  void drawShipyardPanel();
  void drawVoyagePanel();
  void drawNavalPanel();
  /// The map's Stellaris-style status overlays: a health bar and power for a lone hull, or a
  /// single pooled banner when ships are close enough to read as one fleet.
  void drawNavalOverlays(const Rectangle& viewport);

  /// Charts the water a battery covers: a ring on the map at the equirectangular scale. Only
  /// the player's own ports and hulls ever fly one; a rival's reach stays off the chart.
  void drawReachRing(const LatLng& at, float reachKm) const;
  /// Small chart-table radar inset with current contacts and a clickable viewport box.
  void drawRadarScope();
  /// The small hover card for a harbour or a hull
  void drawBatteryCard(Vector2 anchor, const std::string& title, const std::string& tag,
                       Color tagColor, float power = 0.0f, float reachKm = 0.0f,
                       const std::string& services = "");
  /// Simple Age of Empires 3 style hover card for vessels: boat name, country origin, and life
  void drawBoatHoverCard(Vector2 anchor, const std::string& name, const std::string& origin,
                         float hp, float maxHp, Color factionColor);
  /// The one combat-statistic plate the port panel and the shipyard both use: a bold caption,
  /// the figure beneath it, and a segmented gauge showing where that figure sits against a
  /// reference. Health, defence, attack and power all read through this same instrument.
  void drawStatGauge(Rectangle bounds, const std::string& caption, const std::string& value,
                     float fraction, Color color);
  void drawNavalDebugScreen();

  /// Turns the kill events of this frame into kill-feed lines, and draws the lines that have
  /// not expired. The feed is a HUD layer: attacker and victim take their side's colour.
  void recordKillFeed(const std::vector<CombatEvent>& events);
  void drawKillFeed();

  /// The bounds of the selected-units action panel, shared by the drawing and the map's input
  /// guard so a click on the panel never also lands on the map underneath it.
  Rectangle navalPanelBounds() const;

  // Naval selection helpers, used by the map screen.
  int navalUnitAtScreen(Vector2 screen, float radius) const;
  /// The bot boat under the cursor, or 0. Used to turn a right click on an enemy hull into an
  /// attack order instead of a move order.
  int botBoatAtScreen(Vector2 screen, float radius) const;
  bool navalSelected(int unitId) const;
  void selectNavalUnit(int unitId);
  void toggleNavalSelection(int unitId);
  void selectNavalInRect(Vector2 a, Vector2 b);
  void drawFleetScreen();
  void drawFleetCommandScreen();
  void drawResearchScreen();
  void drawNavigationPanel();
  void drawMessages();

  void openNavigation();
  void dispatchVoyage();
  void showToast(const std::string& text, int severity = 0);
  void drainMessages();
  void setTooltip(Vector2 anchor, const std::string& text, const std::string& title = "",
                  float maxWidth = 260.0f);
  void drawQueuedTooltip();

  // --- The motion ledger -------------------------------------------------------
  // Every reworked surface animates from a start time remembered here, keyed by an integer
  // that names the widget. The shell redraws from scratch each frame, so transitions are
  // pure lookups; dropped keys replay their entrance the next time the surface opens.
  float animIn(unsigned long long key, double durationMs);
  void animRestart(unsigned long long key);
  void animDrop(unsigned long long key);
  /// A smoothed 0..1 for hover/press states; remembers both the time and the side it is
  /// easing from, so leaving a widget decays at the same cadence as entering it.
  float hoverEase(unsigned long long key, bool hoveredNow, double durationMs = 90.0);
  /// A value chasing a target through one shared glide so a segmented control's marker
  /// slides between segments instead of teleporting.
  float glide(unsigned long long key, float target, double durationMs = 150.0);
  void kbdChip(const std::string& text, Vector2 at, float alpha = 1.0f);
  void sectionTitle(const std::string& text, float x, float y, float width);
  /// A command bar: one brass marker gliding under the hovered (or active) segment.
  int segmented(Rectangle bounds, const char* const* labels, int count, int active,
                unsigned long long salt, const bool* enabled = nullptr);
  void drawToastStack();


  // Small immediate-mode widgets.
  bool button(Rectangle bounds, const std::string& label, bool enabled, bool primary = false);
  bool textField(int id, Rectangle bounds, std::string& text, const std::string& placeholder);
  void label(const std::string& text, float x, float y, float size, Color color,
             FontWeight weight = FontWeight::Regular);
  void labelCentered(const std::string& text, Rectangle bounds, float size, Color color,
                     FontWeight weight = FontWeight::Regular);
  /// Headings are cut out of the panel: a hard dark outline behind the glyphs, so a title
  /// stays legible over grain, brass or chart paper.
  void labelOutlined(const std::string& text, float x, float y, float size, Color color,
                     FontWeight weight = FontWeight::Bold);
  void labelCenteredOutlined(const std::string& text, Rectangle bounds, float size, Color color,
                             FontWeight weight = FontWeight::Bold);
  Vector2 measureText(const std::string& text, float size,
                      FontWeight weight = FontWeight::Regular);
  // Greedy word wrap into lines no wider than maxWidth, for tooltips and popups.
  std::vector<std::string> wrapText(const std::string& text, float size, float maxWidth);
    const Vessel* infoVessel_ = nullptr;
void drawVesselInfoModal();

  Catalog catalog_;
  SeaRouter router_;
  MapView map_;
  FontBook fonts_;
  NavalView naval_;
  CombatView combat_;

  // The start menu is the first thing drawn: the game screen and its input stay idle until
  // the player chooses Play. The pause menu freezes the clock the same way.
  bool startMenu_ = true;
  bool pauseMenu_ = false;
  bool commissionOpen_ = false;
  Region commissionRegion_ = Region::Europe;
  std::string commissionCountry_;
  float commissionNationScroll_ = 0.0f;
  bool mapInputAvailable_ = true;
  // While the pause overlay is up, every other widget refuses clicks; the overlay raises this
  // flag only while it draws its own buttons.
  bool uiModalBypass_ = false;
  bool quitRequested_ = false;

  Screen screen_ = Screen::Map;
  const Port* selectedPort_ = nullptr;
  int modulePopupPortId_ = 0;  // port whose "fit a module" list is open, 0 when closed
  bool modulePopupJustOpened_ = false;  // ignore the click that opened the list this frame

  int armamentPortId_ = 0;  // owned port whose armament screen is open, 0 when closed
  bool armamentJustOpened_ = false;  // ignore the click that opened the screen this frame

  int shipyardPortId_ = 0;  // owned port whose shipyard screen is open, 0 when closed
  bool shipyardJustOpened_ = false;  // ignore the click that opened the shipyard this frame
  int shipyardSelectedId_ = 0;  // the class pinned in the detail pane, 0 when none
  std::string shipyardQuery_;
  float shipyardScroll_ = 0.0f;
  // The yard's sort order: 0 power, 1 attack, 2 defense, 3 health, 4 nation bonus first.
  int shipyardSort_ = 0;

  bool navigationOpen_ = false;
  bool claimListOpen_ = false;
  // The harbour index side panel, its scroll offset, and the fleet register's filter bar.
  bool indexPanelOpen_ = false;
  float indexScroll_ = 0.0f;
  int fleetFilter_ = 0;
  // Slow chart travel used by the index, and the crossing it is currently following.
  LatLng focusFrom_{};
  LatLng focusTo_{};
  float focusFromScale_ = 3.0f;
  float focusToScale_ = 3.0f;
  double focusStartMs_ = 0.0;
  double focusDurationMs_ = 1600.0;
  float focusMinScale_ = 6.0f;
  bool focusActive_ = false;
  std::string highlightVoyageId_;

  // Naval selection and the map's move orders. Selection lives on the app rather than in the
  // game state: it is a view concern and is not saved.
  std::vector<int> selectedNaval_;

  // One flash clock per weapon kind, indexed by Delivery. A muzzle event lights the armament
  // chip of the hull that fired, so the panel shows which battery is actually in the fight.
  struct ArmamentFlash {
    int unitId = 0;
    double untilMs = 0.0;
  };
  ArmamentFlash armamentFlash_[kDeliveryKinds];
  bool boxSelecting_ = false;
  Vector2 boxStart_{0.0f, 0.0f};
  Vector2 boxCurrent_{0.0f, 0.0f};
  Vector2 rightPressPos_{0.0f, 0.0f};
  bool rightDragged_ = false;
  LatLng moveMarker_{};
  double moveMarkerUntilMs_ = 0.0;
  int attackMarkerBoatId_ = 0;
  double attackMarkerUntilMs_ = 0.0;
  bool debugSprites_ = false;

  int navDeparture_ = 0;
  int navArrival_ = 0;
  int navVessel_ = 0;
  std::string navCargoCode_;
  std::string queryDeparture_;
  std::string queryArrival_;
  std::string queryVessel_;
  std::string queryCargo_;
  float scrollDeparture_ = 0.0f;
  float scrollArrival_ = 0.0f;
  float scrollVessel_ = 0.0f;
  float scrollCargo_ = 0.0f;
  float fleetScroll_ = 0.0f;
  std::string fleetQuery_;

  // Fleet Command / Admiralty screen. The tab is 0 for fleets and 1 for the admiral roster;
  // the selected fleet and the admiral assignment target survive between frames.
  int fleetCommandTab_ = 0;
  int fleetCommandSelected_ = 0;
  int fleetCommandRenameFor_ = 0;
  int admiralAssignTarget_ = 0;
  std::string fleetCommandNewName_;
  std::string fleetCommandRename_;
  float fleetCommandListScroll_ = 0.0f;
  float fleetCommandMemberScroll_ = 0.0f;
  float fleetCommandAvailableScroll_ = 0.0f;
  float admiraltyScroll_ = 0.0f;

  // Research tree view: pan/zoom of the dependency graph and the selected node.
  float researchZoom_ = 1.0f;
  Vector2 researchPan_{0.0f, 0.0f};
  bool researchPanning_ = false;
  bool researchDragged_ = false;
  Vector2 researchDragStart_{0.0f, 0.0f};
  Vector2 researchPanOrigin_{0.0f, 0.0f};
  std::string researchSelectedId_ = "cranes";
  bool researchNeedsCenter_ = true;

  int navDepartureCachedField_ = 0;
  std::shared_ptr<const SeaField> navField_;
  // Per-departure caches for the plot panel. The sea search is expensive, so neither the
  // nearest-arrival list nor the goods catalogue is rebuilt while its key is unchanged.
  int nearestPortsDeparture_ = -1;
  const SeaField* nearestPortsField_ = nullptr;
  std::vector<std::pair<double, int>> nearestPortsCache_;
  std::string cargoCacheKey_;
  std::vector<CargoOption> cargoCache_;

  int focusField_ = -1;
  bool clickConsumed_ = false;

  std::vector<std::string> inbox_;

  /// Toast queue: messages are pushed to the back and consumed front-to-back, each one held
  /// for its slot before the next is shown, so rapid events are never silently dropped.
  /// The severity selects the entry's mark and spine colour in the stack.
  struct ToastEntry {
    int severity = 0;
    std::string text;
    double bornMs = 0.0;
    double expiresAtMs = 0.0;
  };
  std::vector<ToastEntry> toastQueue_;

  // --- Presentation state of the rework ----------------------------------------
  // One-shot entrance clocks and hover transitions, keyed per widget.
  struct HoverEase {
    bool on = false;
    double atMs = 0.0;
  };
  std::unordered_map<unsigned long long, double> animStart_;
  std::unordered_map<unsigned long long, HoverEase> hoverEase_;
  // The brass marker every segmented control glides; the shared slot is safe because only
  // one command bar is under the cursor at a time.
  unsigned long long segGlideKey_ = 0;
  float segGlideX_ = 0.0f;
  float segGlideFromX_ = 0.0f;
  float segGlideTargetX_ = 0.0f;
  double segGlideAtMs_ = 0.0;
  // The bottom bar's active-tab underline glides between its fixed slots.
  float tabMarkerX_ = 16.0f;
  float tabMarkerFromX_ = 16.0f;
  double tabMarkerAtMs_ = 0.0;
  int tabMarkerScreen_ = 0;
  // Tooltip continuity: the same body under the cursor keeps its dwell timer, so moving
  // the pointer a few pixels cannot restart it.
  std::string tooltipId_;
  double tooltipIdAtMs_ = 0.0;
  // Which port the port panel is currently dressed for, so a new selection restarts its
  // entrance.
  const Port* portPanelShown_ = nullptr;
  // Voyages seen last frame, keyed by voyage id: the difference is an arrival worth
  // announcing. The pair is (vessel company, destination name).
  std::unordered_map<std::string, std::pair<std::string, std::string>> voyageRegistry_;
  bool deficitAlerted_ = false;

  struct QueuedTooltip {
    Vector2 anchor{0.0f, 0.0f};
    std::string text;
    std::string title;
    float maxWidth = 260.0f;
    bool active = false;
  };
  QueuedTooltip queuedTooltip_;

  /// The CS-style kill feed: newest line at the top, each one fading out after a few seconds.
  struct KillFeedEntry {
    std::string attacker;
    std::string victim;
    bool attackerIsAlly = false;
    bool victimIsAlly = false;
    double expiresAtMs = 0.0;
  };
  std::vector<KillFeedEntry> killFeed_;
  std::set<int> contestedOwnedPortsLastFrame_;
  // Own assets that have been hit in the last few seconds, so the chart plot can name what
  // is being shot at instead of only announcing that something is.
  std::unordered_map<int, double> portUnderFireUntilMs_;
  double hullUnderFireUntilMs_ = 0.0;
  double nowMs_ = 0.0;
  std::string savePath_;
  bool dataLoaded_ = false;

  public:
  void launchTuto(){
    inbox_.push_back("salut clement");
    inbox_.push_back("Bienvenue dans bulkhead\n basiquement ce jeux c'est un RTS où tu controles des bateaux et vaisseaux de guerre");
    inbox_.push_back("En haut tu as toutes tes ressources\n Treasury: basiquement c'est ton argent, tu l'obtiens en faisant du marchandages avec l'option plot (en haut a droite), tu peux aussi obtenir de l'argent passivement en acquiérant des ports, dans les ports tu peux aussi engager des pêcheurs \n Fleet: est le nombre flottes que tu as (prochaines page j'explique toutes le choses sur les flottes) \n Ports: le nombres de ports que tu as \n Research: obtenir des points de recherche pouvoir rechercher des technologies (améliorations des ports, renforcement des bateaux, débloquer de nouveaux bateaux...) \n Voyages: combien de voyages sont en cours");
    inbox_.push_back("Les bateaux il y a 2 types de bateaux: \n Les bateaux de marchandises: Ils permettent de faire du commerce entre des pays, le problème quand un bateaux marchandent il est occupé et ne peux pas être utilisé pour d'autres voyages \n Bateaux de guerre: Il existe plein de type de bateaux tu commences au début avec plein de bateaux de guerre mais tu devra en débloquer de nouveaux avec les recherches, les bateaux sont formés avec des shipyard qui sont des modules qu'on installent sur les ports qu'on obtien \n - chaque bateaux a de la vie et des armements \n - tu peux choisir pour l'attaque \n  = light->autorise que les attaques légères  \n  = medium->autorise que les attaques moyennes \n  = heavy->autorise que les attaques lourdes \n auto->mix des 3 précédents \n tu peux aussi réparer tes bateaux proches de tes ports");
    inbox_.push_back("tu peux aussi engager des amirals pour groupes tes bateaux et boosté tes flottes");
    inbox_.push_back("Il y a aussi un onglet index qui rappelle tout ce que tu as");
    inbox_.push_back("C'EST QU'UNE BETA DONC C SUR Y A QUE DES BUGS");
    inbox_.push_back("amuse toi bien");
  }
};

}  // namespace sea
