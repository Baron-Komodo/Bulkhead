# BULKHEAD — Phase 0 UI Audit (Master Prompt v3, §0.1)

Produced by the coding agent. **No code changes were made.** Every claim cites `file:line`
against the working tree at commit `05ef115` ("fix a large bug"), branch `main`.

The working tree already contains a partial v2 rework. Its deliverables are inventoried here
because v3 inherits them:

| v2 artefact | State |
|---|---|
| `src/ui/ui_core.{h,cpp}` | Context, id stack (FNV-1a + avalanche), hot/active capture, modal flag, anim channels, zone computation. Headless-tested. |
| `src/ui/ui_layout.{h,cpp}` | Rect algebra: Split/Inset/GridCell/Anchored/ScrollRegion/ClampScroll/Contains/ClampInside. Tested. |
| `src/ui/ui_text.{h,cpp}` | Measure cache + outlined/ellipsized draw. Outline is still the 9-copy method. |
| `src/ui/ui_input.{h,cpp}` | `ReadInput` snapshot, hotkey dispatch, focus step. |
| `src/ui/ui_screens.{h,cpp}` | Router vocabulary + transition clock only; dispatch still lives in `App::draw`. |
| `src/ui/ui_theme.h` | Palette + scales + type roles + 5 theme variants (v3 §3.1 tokens already match). |
| `src/ui/ui_skin.h` | Drawing chrome primitives (`plate`, `well`, `lamp`, `segBar`, `brassRail`, `brassFrame`, `listRow`, `paperPlate`, `rivet`, `brackets`, `floatPlate`, `fillChamfered`, stat glyphs) + a flat-colour `pal::` namespace (~90 inline constexpr colours). |
| `src/ui_assets.{h,cpp}` | Procedural 256² wood/brass/parchment/iron tiles, `data/ui/*.png` override, `drawTiled`. This is v3's placeholder generator in embryo (no 9-slice yet). |
| `src/ui_anim.h` | Easings (outCubic/outQuart/outBack/inOutSine/breathe/window). |
| `tests/ui_tests.cpp` | 394-line headless suite: layout algebra, identity, button rule, virtual resolution, anim GC, hotkeys, router. |
| `tools/frame_report.cpp` | Screenshot analyser: content bbox, histogram, flat-row metric, `--count` colour census, ASCII dump. |

Build targets (`CMakeLists.txt`): `sea_logic` (pure logic), `sea_ui_core` (5 ui/ TUs),
`sea_builder` (main + map_view + **ui.cpp** + fonts + ui_assets + naval_view + combat_view),
`frame_report`, `logic_tests`, `ui_tests`. raylib 5.5 via FetchContent fallback.
`third_party/json.hpp` is already vendored (used by `data.cpp`/`save.cpp`, not yet by the UI).

Harness confirmed (`main.cpp:74-79,120-122`, `ui.cpp:6788-7136`): `SEA_BUILDER_RES`,
`SEA_BUILDER_WIDTH/HEIGHT`, `SEA_BUILDER_DEMO`, `SEA_BUILDER_START_VOYAGE`,
`SEA_BUILDER_SCREEN`, `SEA_BUILDER_SCREENSHOT`, `SEA_BUILDER_FRAME`, `SEA_BUILDER_FRAMES`.
`SEA_BUILDER_SCREEN` names accepted today (`ui.cpp:6851-7135`): `nav`, `pause`, `port`,
`modules`, `shipyard`, `armement`, `index`, `fleet`, `admiralty`, `fleetcommand`, `vessel`,
`navy`, `siege`, `combat`, `sprites`, `research`, `government`, `commission`, (default = map).

---

## 1. Screen inventory

Every surface the player can see. Line ranges are the drawn function bodies in `src/ui.cpp`
(7,934 lines). Call sites are in `App::draw()` (1284–1364) unless noted.

### 1.1 App-shell screens

| Screen | Function | Lines | Notes |
|---|---|---|---|
| Main menu | `App::drawStartMenu` | 541–610 | Full-bleed photo/painted seascape backdrop (`pickMenuArt` 106–134, `drawCover` 144–158, `drawPaintedSeascape` 162–253), left band, PLAY + QUIT only. No Continue/Load/Settings/Credits. |
| New game (commission) | `App::drawCommission` | 7523–7730 | Region + flag-nation picker. Doubles as v3's NewGame screen; no difficulty/seed. |
| Pause | `App::drawPauseMenu` | 616–684 | Dimmer + raised panel: Resume/Save/Load/Main menu. |
| Boot | — | — | **Does not exist.** `App::init` (504–533) loads everything synchronously on frame 1. |
| Load/Save browser | — | — | **Does not exist.** Single fixed save slot via hotkeys F5/F9 (`handleGlobalKeys` 1230–1243) and top-bar/pause buttons (1476–1493, 647–662). `save.h:13-16` is a one-path API. |
| Settings | — | — | **Does not exist.** No settings struct, no persistence of any UI preference. |
| Game over | — | — | **Does not exist.** No victory/defeat condition is surfaced by the UI. |
| Credits | — | — | **Does not exist.** Licences exist on disk (`data/fonts/OFL.txt`, `data/icon/CREDITS.md`, `data/models/CREDITS.md`, `data/asset/explosions/CREDITS.md`) but no screen shows them. |

### 1.2 In-game screens

| Screen | Function | Lines | Notes |
|---|---|---|---|
| Map | `App::drawMapScreen` | 1591–2464 | Largest surface (874 lines). Ports, voyage routes, harbour defence bars, ship sprites, box-select, orders. Also opens `drawIndexPanel` (2460) and `drawVoyagePanel` (2462). |
| Port panel | `App::drawPortPanel` | 2763–3174 | Side panel on owned/contested port: stat gauges, upgrade, modules, buy/claim. Theme is fixed; no `ThemeForPort`. |
| Shipyard | `App::drawShipyardPanel` | 3374–3815 | Modal class catalogue + 3D preview well + build queue. |
| Nav (plot voyage) | `App::drawNavigationPanel` | 6364–6749 | Route planner: departure/arrival/vessel/cargo pickers, ETA preview, dispatch. |
| Fleet | `App::drawFleetScreen` | 5081–5289 | Owned merchant/naval vessel register. |
| Fleet Command / Admiralty | `App::drawFleetCommandScreen` | 5289–5794 | Two tabs in one screen (`fleetCommandTab_`): fleets (roster, rename, assign) and admiral roster. |
| Research | `App::drawResearchScreen` | 5794–6352 | Pan/zoom dependency graph (blueprint style), detail card, buy. |
| Government | `App::drawGovernmentScreen` | 7730–7934 | Theatre standing, cabinet with replace. **v3's screen list omits this screen; it exists and must be kept.** |

### 1.3 Chrome

| Zone | Function | Lines | Notes |
|---|---|---|---|
| Top bar | `App::drawTopBar` | 1370–1495 | Crest plate + TREASURY/FLEET/PORTS/RESEARCH/VOYAGES readouts + Plot/Index/Save/Load buttons. Width-adaptive (`wideCommands` 1390). |
| Bottom bar | `App::drawBottomBar` | 1496–1585 | 5 tab strip (CHART/FLEET/NAVAL ARCHITECT/ADMIRALTY/GOVERNMENT) with gliding brass underline (1537–1545), hint line, Main Menu button. Not v3's console: no minimap/command-card sockets (those live elsewhere). |
| Ticker | — | — | **Does not exist.** Alerts are toasts + kill feed only. |
| Console | — | — | **Does not exist as v3 spec.** `ui_core.cpp:15-16` reserves `kConsolePx = 56` zones but nothing draws into them. |

### 1.4 Overlays, modals, HUD

| Surface | Function | Lines | Notes |
|---|---|---|---|
| Harbour index (side panel) | `App::drawIndexPanel` | 2546–2763 | Stellaris-style register of ports/hulls/crossings with filter bar. |
| Voyage ticker (map HUD) | `App::drawVoyagePanel` | 3815–3940 | In-flight crossings list on the map. |
| Naval action panel | `App::drawNavalPanel` | 4062–4453 | Selected-units command card: stats, armament chips with flash + reload, posture/fire selectors, key-labelled orders. Opens `drawRadarScope` at 4063. |
| Radar scope | `App::drawRadarScope` | 4453–4559 | Clickable global radar inset. |
| Reach ring | `App::drawReachRing` | 4559–4594 | Weapon-range circle on the chart. |
| Battery hover card | `App::drawBatteryCard` | 4594–4633 | Small hover plate for port/hull. |
| Naval overlays | `App::drawNavalOverlays` | 4633–4851 | Health capsules, power pips, nameplates, fleet pooling banner. |
| Naval debug sheet | `App::drawNavalDebugScreen` | 4851–4920 | Sprite atlas debug (harness name `sprites`). |
| Vessel info modal | `App::drawVesselInfoModal` | 5007–5081 | Photo + stats modal from the fleet register. |
| Armament screen | `App::drawArmementPopup` | 3174–3269 | Owned port weapon mounts. |
| Module popup | `App::drawModulePopup` | 3269–3374 | Fit-a-module list. |
| Kill feed | `App::drawKillFeed` | 7221–7289 | CS-style top-right feed (max 5). |
| Message modal | `App::drawMessages` | 7289–7351 | Delivery/inbox modal with queue counter; opens toast stack at 7348. |
| Toast stack | `App::drawToastStack` | 7351–7445 | Severity-graded queue. |
| Tooltip | `App::drawQueuedTooltip` (+`setTooltip` 7456) | 7473–7523 | Deferred, dwell-timed (333 ms class). |

### 1.5 Widget primitives (all inline in `ui.cpp`, not the widget kit)

| Widget | Function | Lines |
|---|---|---|
| Label / centred / outlined | `App::label`, `labelCentered`, `labelOutlined`, `labelCenteredOutlined` | 690–715 |
| Measure / wrap | `App::measureText`, `wrapText` | 715–737 |
| Button | `App::button` | 737–792 |
| Text field | `App::textField` | 792–856 |
| Anim ledger | `animIn`, `animRestart`, `animDrop`, `hoverEase`, `glide` | 856–899 |
| Kbd chip / section title | `kbdChip`, `sectionTitle` | 899–919 |
| Stat gauge | `drawStatGauge` | 919–952 |
| Segmented control | `App::segmented` | 952–997 |
| Panel chrome | `raisedPanel`/`sunkenPanel` (defined in the anonymous namespace, called from 1385, 2995…), `headerStrip` 277–287, `gradientV` 265–277 |
| Icon/flag/portrait helpers | `drawModuleGlyph` 408–468, `drawIconByName` 4920–4938, `drawAdmiralPortrait` 4938–4982, `flagForOrigin` 4982–4984, `drawFlag` 4982–5007 |

---

## 2. State inventory

### 2.1 File-scope / function-local statics (ui.cpp)

| Location | Owner | Writers | Readers |
|---|---|---|---|
| `App::cursor` (ui.h:40, def ui.cpp:26) | App class static | `App::init` (524), combat_view sets it per frame | `main.cpp:154` |
| `pickMenuArt` statics (107–108) | function-local | first call | every menu frame |
| `kLight[3]` (166), `kAliases[]` (348), `kWaters[]` (1776) | immutable data | — | helpers |
| `modules` catalogue (2521) | function-local, built once by `generateAllModules` (2465–2525) | init | port/shipyard screens. **The module definition catalogue lives in UI code, not data.** |
| photo cache (4904) | function-local `unordered_map<string,Texture2D>` | first use | menus/fleet |
| `kSuccessors` (4969) | immutable data | — | government screen |

### 2.2 App instance state (declared `ui.h:171–369`)

Grouped by owner → writers → readers. "W/R" lists the member functions that touch it.

**Shell / flow**
- `startMenu_`, `pauseMenu_`, `commissionOpen_` — W: init, menu buttons (591, 597, 642–679), `handleGlobalKeys` ESC ladder (1210–1228), `drawBottomBar` Main Menu (1570), `debugShowScreen` (6844, 6853, 7131). R: `App::update` (1001, 1031), `App::draw` (1288–1296), `isPlaying` (ui.h:38).
- `quitRequested_` — W: QUIT button (597). R: `shouldClose` (535).
- `commissionRegion_`, `commissionCountry_`, `commissionNationScroll_` — W/R: commission screen.
- `uiModalBypass_` — W/R: pause menu only (641–680); legacy of the pre-UIContext modal flag.
- `dataLoaded_` — W: `App::init` (526). R: menu buttons, top bar.
- `savePath_` — W: init (522). R: save/load calls.
- `nowMs_` — W: `App::update` (998). R: ~40 sites (animation clocks, toasts, feeds).

**Screen routing**
- `screen_` (`Screen::Map|Fleet|Research|FleetCommand|Government`, ui.h:25) — W: bottom-bar tabs (1526), ESC ladder (1222), `debugShowScreen`, Main Menu resets (678, 1583). R: `draw` dispatch (1327–1331), top bar, bottom bar, hint text.
- `selectedPort_` — W: map click, ESC ladder, debug. R: port panel, draw dispatch, kill-feed right edge (7232).
- `mapInputAvailable_` (ui.h:186) — **dead field** (no reader found; input gating is done by explicit flag conjunctions).
- `indexPanelOpen_`, `indexScroll_`, `fleetFilter_` — W/R: map screen, top bar, ESC ladder.
- `navigationOpen_` + `claimListOpen_` — W/R: nav panel, top bar Plot, ESC ladder.
- `focusFrom/To/Scale/StartMs/Duration/MinScale/focusActive_` — W/R: `panToSlowly` (2525–2536), `App::update` glide (1013–1027), any new focus request (disabled while a glide runs).

**Popups / modals**
- `modulePopupPortId_`/`modulePopupJustOpened_`, `armamentPortId_`/`armamentJustOpened_`, `shipyardPortId_`/`shipyardJustOpened_` — W: map/port clicks, ESC ladder, debug. R: draw dispatch, `drawKillFeed` (7224), input guards. The `justOpened` pairs are the click-through guard the ID stack replaces.
- `shipyardSelectedId_`, `shipyardQuery_`, `shipyardScroll_`, `shipyardSort_` — W/R: shipyard.
- `infoVessel_` — W: fleet register click, ESC ladder, debug (`vessel`). R: modal + draw guard.
- `focusField_` (index of the focused text field, −1 = none) — W: clicks (1360–1362), ESC (1213), text fields. R: `handleGlobalKeys` (1153, 1205), text fields.

**Map / naval interaction**
- `selectedNaval_` (vector of unit ids) — W: selection helpers (4002–4061), right-click attack, ESC, debug scripts. R: naval panel, order loops, hotkeys, draw guards. Pruned of sunk hulls every frame (1072–1078).
- `boxSelecting_`, `boxStart_/Current_`, `rightPressPos_`, `rightDragged_`, `moveMarker_/UntilMs_`, `attackMarkerBoatId_/UntilMs_` — W/R: map input path in `drawMapScreen` and `update` (1136–1145).
- `armamentFlash_[kDeliveryKinds]` — W: combat events (1044–1054). R: naval panel chips.
- `portUnderFireUntilMs_`, `hullUnderFireUntilMs_`, `contestedOwnedPortsLastFrame_` — W: combat events + ownership diffing (1059–1094). R: map + naval panel alarms.
- `debugSprites_` — W: debug/sprites harness + a dev key in `drawMapScreen`. R: `drawNavalDebugScreen`.

**Nav planner caches**
- `navDeparture_/Arrival_/Vessel_`, `navCargoCode_`, `queryDeparture/Arrival/Vessel/Cargo_`, `scrollDeparture/Arrival/Vessel/Cargo_`, `navDepartureCachedField_`, `navField_`, `nearestPortsDeparture_/Field_/Cache_`, `cargoCacheKey_`, `cargoCache_` — W/R: nav panel + `openNavigation` (6352) + `dispatchVoyage` (6749). These are per-panel search caches; they become view-model caches.
- `highlightVoyageId_` — W: index panel click. R: map route highlight.

**Fleet command / research**
- `fleetCommandTab_/Selected_/RenameFor_/NewName_/Rename_`, `admiralAssignTarget_`, `fleetCommandListScroll_/MemberScroll_/AvailableScroll_`, `admiraltyScroll_` — W/R: fleet command screen.
- `researchZoom_/Pan_/Panning_/Dragged_/DragStart_/PanOrigin_/SelectedId_`, `researchNeedsCenter_` — W/R: research screen.

**Fleet register**
- `fleetScroll_`, `fleetQuery_` — W/R: fleet screen.

**Feedback systems**
- `inbox_` — W: tutorial (`launchTuto`, ui.h:371–380), `drainMessages` (7196). R: message modal.
- `toastQueue_` (`ToastEntry`: severity, text, born/expires) — W: `showToast` (7445) + ~60 call sites, expiry in `update` (1131). R: `drawToastStack`.
- `killFeed_` — W: `recordKillFeed` (7199). R: `drawKillFeed`.
- `voyageRegistry_` — W: arrival diffing (1098–1111). R: same.
- `deficitAlerted_` — W/R: deficit toast (1118–1126).
- `queuedTooltip_` — W: `setTooltip` call sites, reset each frame (1286). R: `drawQueuedTooltip`.

**Animation ledger**
- `animStart_`, `hoverEase_` — W: `animIn/hoverEase/glide`. R: same.
- `segGlide*` (single shared slot, ui.h:321–325), `tabMarker*` (327–330) — W/R: `segmented`, `drawBottomBar`. The shared-segment glide is safe only because one command bar is hovered at a time (comment 319–320); a real widget kit must key glides per control.
- `kAnim*` constants (47–55) + `kSalt*` (57–60) + `keyOf(Rectangle,salt)` (65–76) — the rectangle-hash identity scheme this rework used; the v3 ID-stack scheme supersedes it (audited as a divergence in §8).

### 2.3 State that already lives in the v2 context (`ui_core.h:67–104`)
`hotId/activeId/idStack/widgets map/hotkeys/modalOpen/screen/screenT` + zones
(`topBar, console, mapRegion, minimapRegion, centerRegion, commandRegion`).
Writers: `UI_Init/BeginFrame/EndFrame/SetScreen/SetModal/ButtonBehavior/Anim/GC`.
Readers: `ui_tests.cpp` (headless) — **no gameplay code writes to it yet except `UI_SetScreen` from `App::draw` (1325) and `UI_Init` from `main.cpp:69`.**

---

## 3. Simulation touch points

`App::game_` (`GameState`, `game.h:363–849`) is referenced **~380 times** across ui.cpp.
Classification below; the method names are exactly the sim API, so the M2 `GameView`/`Command`
design can be generated from this table. Counts from a whole-file scan.

### 3.1 READ — becomes a view-model field (`GameView` builder)

| Method | Reads | Primary consumers |
|---|---|---|
| `money()` | 20 | top bar, port panel, shipyard affordability, nav |
| `portOwned` | 24 | map markers, port panel, panels gating |
| `navalUnitById` | 21 | selection, orders, overlays |
| `fleetById` / `fleetForUnit` | 8/8 | fleet command |
| `fleets()` | 18 | fleet command, naval panel |
| `navalUnits()` | 16 | map, panel, debug scripts |
| `voyages()` | 13 | top bar, map HUD, nav |
| `factions()` | 10 | government, map owner colours, debug |
| `isTechAcquired` / `researchLevels()` | 8/8 | research tree, shipyard gating, fishing |
| `admiralById` / `admirals()` | 5/4 | admiralty |
| `researchPoints()` | 5 | top bar, research |
| `ownedPortCount` | 5 | top bar |
| `portSlotCount` / `portLevel` / `portModules` / `portHasModule` / `portUpgradeCost` | 5/5/2/3/1 | port panel, shipyard, modules |
| `portContested` / `contestedPortIds` | 5/1 | map defence bars, alarms |
| `portDefence` / `portDefenceMax` / `portDefeated` | 2/2/1 | map + port panel |
| `vesselOwned` / `ownedVesselCount` | 5/1 | fleet register |
| `hiredAdmiralCount` / `fleetLimits` / `fleetRecaps` / `fleet()` | 4/3/1/2 | fleet command, top bar |
| `factionNameForPort` / `factionOwningPort` / `factionHomePort` / `factionShipCount` | 4/2/2/1 | map, government, debug |
| `botBoats()` / `botBoatById` | 4/3 | map, radar, targeting |
| `playerRegion` / `playerCountryIso2` / `playerCountryName` / `starterPortId` | 6/1/3/1 | commission, government |
| `homeRegionPortCount` / `homeRegionHullCount` | 2/2 | government |
| `regionStanding` / `regionTradeMultiplier` | 1/1 | government |
| `ministerReplaceCost` / `government()` | 1/1 | government |
| `merchantRuns()` / `projectiles()` | 2/1 | map |
| `canHealShip` / `fishermanHireCost` | 3/1 | naval panel, port |
| `readyVessels()` / `navalUnitCount()` / `passiveIncomePerSecond()` / `passiveResearchPoint()` | 1/1/1/1 | nav, top bar, main loop |
| `navalCourse` | 1 | route preview |
| `calculatePower` | (via call sites in panels) | stat displays |
| `technologies_` (`getTechnologies`) | 1 | research tree |
| `lastGameTimeMs` (indirect via update loop) | — | — |

Static data read directly by UI (not sim state, listed for completeness): `catalog_.ports()`,
`vessels()`, `navalVessels()`, `countryNames()`, `worldExports()`, `portById/vesselById/…`
(`data.h:198–236`); `router_.field/isLandAt` (`sea_route.h:59–82`). These become part of the
`GameView` snapshot or stay as immutable catalog reads.

### 3.2 WRITE — becomes a `Command` variant

| Method | Writes | Command mapping (proposal) |
|---|---|---|
| `update(nowMs)` | advances the whole sim (called from `App::update` 1036 **and** directly from `main.cpp:130`) | stays in the shell, not a command |
| `takeCombatEvents()` / `takeMessages()` | drain event queues | become `EventBus` sources |
| `changeMoney` / `changeResearchPoint` | 4/4 — **called directly by main.cpp:137-138 and debug scripts** | `CmdDebugGrant` (dev only); production UI must not have these |
| `newGame()` / `newGame(region, country)` | 2 | `CmdNewGame` |
| `claimPort` / `stormPort` | 1/5 | `CmdClaimPort` / `CmdStormPort` (test/scripted only) |
| `orderNavalUnitsAttackPort` / `orderNavalUnitsAttack` / `orderNavalUnitAttack` / `orderNavalUnit` / `orderNavalUnitToPort` / `orderNavalUnits` / `stopNavalUnit` / `engageNearestEnemy` | 2/1/1/1/2/1/2/2 | `CmdMoveFleet`, `CmdAttack` |
| `setFireOrder` / `setPosture` (posture not called) | 2/0 | `CmdSetFireOrder`, `CmdSetPosture` |
| `HealShip` / `canHealShip` (read+act) | 2 | `CmdRepair` |
| `buildNavalUnit` / `buildVessel` | 5/1 | `CmdBuildShip` |
| `buyTechnology` | 1 | `CmdResearch` |
| `startVoyage` / `cancelVoyage` | 1/1 | `CmdDispatchVoyage`, `CmdCancelVoyage` |
| `installPortModule` / `upgradePort` / `hireFisherman` | 7/5/1 | `CmdInstallModule`, `CmdUpgradePort`, `CmdHireFisherman` |
| `createFleet` / `renameFleet` / `disbandFleet` | 3/1/1 | `CmdFleetCreate/Rename/Disband` |
| `assignUnitToFleet` / `removeUnitFromFleet` | 3/1 | `CmdAssign`, `CmdDismiss` |
| `recruitAdmiralToFleet` / `assignAdmiralToFleet` / `dismissAdmiralFromFleet` / `releaseAdmiral` | 4/3/2/1 | `CmdRecruitAdmiral`, `CmdAssignAdmiral`, `CmdDismissAdmiral`, `CmdReleaseAdmiral` |
| `replaceMinister` | 1 | `CmdReplaceMinister` |
| `attach` | 1 | shell wiring |

**Current contract violations to fix during M2** (all harmless today because the game is
single-threaded, but they block the v3 rule "UI never mutates simulation"):
- `main.cpp:137–138` applies passive income **in the shell loop**, bypassing `GameState::update`.
- `debugDemo/debugShowScreen` (6788–7136) mutate the sim heavily (`changeMoney(50000)`,
  `stormPort`, `upgradePort`…). These must move behind a dev-only command path or stay in the
  harness layer, clearly marked.
- Error `std::string&` out-params are the only rejection channel today; there is no event for
  "command rejected" — `showToast(error, kToastAlarm)` sites (e.g. 1232–1242, 1488–1490) are the
  de-facto rejection UX and will map to `EvCommandRejected`.

---

## 4. Draw-call census

Raw raylib draw calls per translation unit (whole-file counts, `regex` over the source).
The hot screen (`drawMapScreen` + helpers) is the draw-call budget driver.

| File | DrawRectangle(Rect/Ex) | DrawLineEx | DrawCircle(V/Lines) | DrawTexture(Pro/Ex/Rec) | DrawText(Ex) | Scissor | Triangle fan/mesh |
|---|---|---|---|---|---|---|---|
| `src/ui.cpp` | 52 + 30 `DrawRectangleRec` (+ skin helpers `plate/well/brassRail/brassFrame/listRow/paperPlate/floatPlate`, each 2–5 quads, ~170 call sites) | 41 | 11 + circle-lines | 7 (+drawTiled/drawCover wrappers) | 1 raw (+`label*` funnel 287 call sites → `FontBook::draw`) | 15 Begin/End pairs | 4 |
| `src/map_view.cpp` | 1 (+ triangle draws) | 4 | 0 | 0 | 0 | 1 | many (land triangles) |
| `src/naval_view.cpp` | 0 | 0 | 0 | 3 | 0 | 1 | 0 |
| `src/combat_view.cpp` | 0 | 9 | 6 | 2 | 0 | 0 | particles |
| `src/main.cpp` | 0 | 0 | 1 | 2 | 0 | 0 | 0 |
| `src/ui/ui_text.cpp` | 0 | 0 | 0 | 4 (glyph quads via DrawTextCodepoint) | 4 | 0 | 0 |

Notes for the §10.2 metric:
- **The 9-copy outline is live** (`fonts.cpp drawOutlined`, `ui_text.cpp drawOutlined`): every
  outlined label is 9 `DrawTextCodepoint` batches. This is the v3 §3.3 correction target.
- `drawTiled` issues up to `ceil(w/256)*ceil(h/256)` quads per call (ui_assets.cpp:190–207);
  the 64 top-bar call sites make this the biggest hidden quad source.
- The flat-row/colour histogram baseline is measurable today with
  `frame_report --count` once a golden capture exists; M1's acceptance re-uses it.
- Text rendering outside `ui_text`: `FontBook::draw` (fonts.cpp) is the single funnel for
  labels — good. Raw `DrawTextEx` appears only in `ui_text.cpp` and font bake code.

---

## 5. Input census

Every raylib input call in the shell, with its effect. (`ui_input.cpp:ReadInput` already
funnels mouse+wheel for the context; the screens still read raylib directly.)

| Call | Sites | Effect |
|---|---|---|
| `IsKeyPressed` | 18 | ESC ladder (1210), F5/F9 save/load (1230/1235), naval hotkeys H/R/E/T + fire orders 1-4 (1160–1200), index toggle I (1206), pause Enter (643), research F-center, top-bar keys |
| `IsKeyDown` | 28 | map pan WASD/arrows (1274–1277), Ctrl+S (1230), F3 FPS plate (1342), modifier guard (1157), text-field caret/selection in `textField` (792–856) |
| `IsMouseButtonPressed` | 24 | map clicks (port/unit/route pick), bottom-bar tabs (1525), panel close buttons, context opens |
| `IsMouseButtonDown` | 8 | right-drag pan (1254, 1140), middle-drag (1259), box-select, research drag |
| `IsMouseButtonReleased` | 3 | box-select commit, right-click-vs-drag decision |
| `GetMouseWheelMove` | 13 | map zoom (1264), research zoom, every scrollable list (port, shipyard, index, fleet, fleet-command ×3, admiralty, nav ×4, modules, armament) |
| `GetMousePosition` | 60 | hit-tests everywhere; **each call re-reads live state**, hence the per-frame snapshot rule in main.cpp:112–116 |
| `GetMouseDelta` | 2 | map pan (1255, 1260) |
| `GetCharPressed` | 1 | text field input (textField) |
| `SetMousePosition` | 1 | harness parks the cursor for shipyard capture (6895) |
| `IsGamepad*` / gamepad | 0 | **No gamepad support exists.** |

Keyboard focus is ad-hoc: `focusField_` is a single index shared by every text field; there is
no focus ring, no Tab cycling, no modal focus trap (pause menu uses the `uiModalBypass_` bool).
Wheel routing is per-widget `GetMouseWheelMove` — the first widget to read it wins; there is no
routing rule, so the map under a panel can also zoom if the panel forgets to consume it.

---

## 6. Magic-number census

`src/ui.cpp` contains **~1,700 numeric-literal matches** and **~543 string literals**.
Representative layout literals that must become tokens/layout rules (v3 §3.2, §5.3):

| Literal family | Where | Proposed token/rule |
|---|---|---|
| `kTopBar = 64`, `kBottomBar = 56` (36–37) + duplicated `SplitTop(64)`/`SplitBottom(56)` in `ui_core.cpp:15-16` | chrome heights | already zone fields; delete the duplicated constants at M6 |
| Panel widths `356, 812, 420, 940, 620, 520, 300, 430, 236, 260` | index/kill-feed/nav/pause/shipyard/messages/menu/command sockets | layout JSON or named constants per screen |
| Row heights `28, 30, 34, 40, 42, 48, 54` | list rows everywhere | `layout::` row metric |
| Font sizes `10, 11, 12, 13, 14, 15, 16, 17, 18, 20, 22, 44` ad hoc | every label call | v3 type roles (Display 40/28/22, Header 24/20, Body 18/16, Numeric, Caption 14). **Today 9 sizes coexist in one panel (top bar alone uses 11/13/18).** Note: current sizes violate the 14 px virtual minimum (11/12/13 px labels exist in top bar, tabs, chips). |
| `kUiTextScale = 1.26`, `kUiIconScale = 1.24` (34–35) | global text bump | becomes the UI-scale setting's seed value |
| Socket rects `260/236` console split (ui_core.cpp:278–279) | console zones | nine_slice.json + layout rule |
| Timing literals `1600, 700, 180, 220, 120, 90, 150` ms | anim ledger | v3 T_FAST/BASE/SLOW/SCREEN |
| Toast/kill-feed dwell `7000, 180, 6000` ms | feedback | token table |
| Icon sizes `14, 18, 20, 22, 48, 64` | icons | icon atlas spec (64² canvas) |
| Colour literals `Color{18,20,22}`, `Color{4,8,10}` etc. | ~40 inline constructions in ui.cpp outside `pal::` | fold into `pal::`/`Palette` |

String literals: 543 in ui.cpp (screens draw their copy directly). Sample inventory by screen
shows all user-facing strings are English hardcoded, plus a **French tutorial** in
`launchTuto` (ui.h:371–380) — the only non-English content, and a l10n violation today.

---

## 7. Mapping table — every function in `src/ui.cpp` → target → milestone → risk

Milestones refer to v3 §8. "→ widget" means the function becomes part of a `src/ui/widgets`
implementation; "→ shell" an app-shell screen; "→ screens" an in-game screen.

| ui.cpp function | Lines | Target | M | Risk |
|---|---|---|---|---|
| `App::init` | 504–533 | `src/app/app.cpp` (boot sequence) + `src/app/sh_boot` progress display | M7 | med |
| `App::shouldClose` | 535 | `src/app/app.cpp` | M7 | low |
| `App::drawStartMenu` | 541–610 | `src/ui/shell/sh_mainmenu` | M7 | med |
| `App::drawPauseMenu` | 616–684 | `src/ui/shell/sh_pause` | M7 | low |
| `App::label*`/`measureText`/`wrapText` | 690–737 | `src/ui/ui_text` (already exists; merge) | M3 | low |
| `App::button` | 737–792 | `src/ui/widgets/w_button` | M5 | low |
| `App::textField` | 792–856 | `src/ui/widgets/w_textfield` | M5 | med |
| `animIn/Restart/Drop/hoverEase/glide` | 856–899 | `src/ui/core/ui_anim` (TweenPool) — delete rectangle-keyed ledger | M5 | med |
| `kbdChip` | 899–908 | `src/ui/widgets/w_button` (hotkey badge) | M5 | low |
| `sectionTitle` | 908–919 | `src/ui/widgets/ui_widgets.h` helper | M5 | low |
| `drawStatGauge` | 919–952 | `src/ui/widgets/w_progress` (gauge variant) | M5 | low |
| `segmented` | 952–997 | `src/ui/widgets/w_tabs` (segmented variant) | M5 | med |
| `App::update` | 997–1148 | shell update (`src/app/app.cpp`) + event drain (`EvAlert` sources) | M2/M7 | **high** |
| `App::handleGlobalKeys` | 1150–1282 | `src/ui/core/ui_input` (HotkeyMap) + per-screen input | M5 | **high** |
| `App::draw` | 1284–1364 | `src/app/app.cpp` + `src/ui/screens/ui_screens` router | M1/M7 | **high** |
| `App::drawTopBar` | 1370–1495 | `src/ui/chrome/chrome_topbar` | M6 | med |
| `App::drawBottomBar` | 1496–1585 | `src/ui/chrome/chrome_console` (tabs become the console's contextual strip) | M6 | med |
| `App::drawMapScreen` | 1591–2464 | `src/ui/screens/screen_map` (largest; do last) | M8 | **high** |
| `generateAllModules` | 2465–2525 | **moves out of UI** → `src/data.cpp`/catalog (divergence §8.6) | M2 | med |
| `App::panToSlowly` | 2525–2536 | `src/ui/core/ui_anim` (camera tween) | M8 | low |
| `App::indexPanelBounds` | 2536–2546 | `screen_map` layout rule | M8 | low |
| `App::drawIndexPanel` | 2546–2763 | `src/ui/screens/screen_map` (index overlay) | M8 | med |
| `App::drawPortPanel` | 2763–3174 | `src/ui/screens/screen_port` | M8 | med |
| `App::drawArmementPopup` | 3174–3269 | `screen_port` (armament tab/modal) | M8 | med |
| `App::drawModulePopup` | 3269–3374 | `screen_port` (module modal) | M8 | med |
| `App::drawShipyardPanel` | 3374–3815 | `src/ui/screens/screen_shipyard` | M8 | **high** |
| `App::drawVoyagePanel` | 3815–3940 | `screen_map` HUD widget (`w_ticker` variant) | M8 | low |
| `armamentRows` | 3940–3946 | `screen_port` helper | M8 | low |
| `App::navalPanelBounds` | 3946–3968 | `screen_map` zone rule | M8 | low |
| `navalUnitAtScreen` / `botBoatAtScreen` / selection helpers | 3968–4062 | `screen_map` input + selection (UI-owned) | M8 | **high** |
| `App::drawNavalPanel` | 4062–4453 | `screen_map` command card (`w_grid` + chips) | M8 | **high** |
| `App::drawRadarScope` | 4453–4559 | `src/ui/widgets/w_minimap` | M6 | med |
| `App::drawReachRing` | 4559–4594 | `screen_map` map overlay | M8 | low |
| `App::drawBatteryCard` | 4594–4633 | `w_tooltip` compare mode | M5 | low |
| `App::drawNavalOverlays` | 4633–4851 | `screen_map` markers (nameplates, capsules) | M8 | **high** |
| `App::drawNavalDebugScreen` | 4851–4920 | `src/ui/dev/dev_inspector` | M10 | low |
| `drawIconByName` | 4920–4938 | `src/ui/core/ui_assets` icon atlas | M4 | low |
| `drawAdmiralPortrait` / `flagForOrigin` / `drawFlag` | 4938–5007 | `src/ui/widgets/w_portrait` | M5 | low |
| `App::drawVesselInfoModal` | 5007–5081 | `src/ui/screens/screen_modals` | M8 | low |
| `App::drawFleetScreen` | 5081–5289 | `src/ui/screens/screen_fleet` | M8 | med |
| `App::drawFleetCommandScreen` | 5289–5794 | `screen_fleet` (command) + `screen_admiralty` (split the two tabs) | M8 | **high** |
| `App::drawResearchScreen` | 5794–6352 | `src/ui/screens/screen_research` + `w_tree` | M8 | **high** |
| `App::openNavigation` | 6352–6364 | `screen_nav` (router action) | M8 | low |
| `App::drawNavigationPanel` | 6364–6749 | `src/ui/screens/screen_nav` | M8 | **high** |
| `App::dispatchVoyage` | 6749–6788 | `CmdDispatchVoyage` builder in `screen_nav` | M8 | low |
| `App::debugDemo/StartVoyage/ShowScreen/Status` | 6788–7195 | `src/ui/dev/dev_replay` + harness glue (stays, marked dev-only) | M10 | med |
| `App::drainMessages` | 7195–7199 | `EventBus` source | M2 | low |
| `App::recordKillFeed`/`drawKillFeed` | 7199–7289 | `EventBus` + `screen_map` HUD (kill feed) | M2/M9 | low |
| `App::drawMessages` | 7289–7351 | `screen_modals` (inbox modal) | M8 | low |
| `App::drawToastStack` | 7351–7445 | `src/ui/widgets` toast queue (layer) | M5 | low |
| `App::showToast` | 7445–7456 | `UI_Play`/toast enqueue API | M5 | low |
| `App::setTooltip`/`drawQueuedTooltip` | 7456–7523 | `src/ui/widgets/w_tooltip` (deferred, per-id dwell) | M5 | med |
| `App::drawCommission` | 7523–7730 | `src/ui/shell/sh_newgame` | M7 | med |
| `App::drawGovernmentScreen` | 7730–7934 | `src/ui/screens/screen_government` (v3 list lacks it — see §8.1) | M8 | med |
| `severityTone`, `rivalColor`, `mixColor`, `gradientV`, `headerStrip`, `number`, `twoDecimals`, `lower`, `match`, `trimTo`, `batteryPower/Reach`, `reachRadiusPixels`, `drawModuleGlyph`, `healthRamp`, `healthBar`, `compartmentBoard`, `keyOf`, `pickMenuArt`, `drawCover`, `drawPaintedSeascape`, `cachedPhoto`, `raised/sunkenPanel`, `MenuArt` | misc | die or merge into `ui_skin`/`ui_text`/`ui_assets`/view-models | M3–M5 | low–med |

**`src/ui.cpp` deletion gate (M10):** the table above covers 100% of the file's functions;
`ui.h`'s App class is replaced by `src/app/app.h` + `src/view/*` + `src/ui/screens/*`.

---

## 8. Divergence report — v3 master prompt vs the real code

Where this document and the repo disagree, **the audit wins** and the master prompt should be
amended as noted. Ordered by impact.

1. **`Government` screen exists and v3's screen list omits it** (ui.h:25, draw at 7730; bottom
   bar tab 1509; harness name `government`). *Fix: add `screen_government` to §7.2 and to the
   M8 milestone; `ScreenId::Government` already exists in ui_core.h:28.*
2. **No `save/load` browser today and `save.h` is single-slot** (`defaultSavePath`, one file).
   The M7 LoadSave screen needs a slot model (N slots + metadata + thumbnails). *Fix: M7 adds
   `src/app/savegame_ui` and extends `save.h` with a slot listing API; keep the legacy F5/F9
   path working until the browser ships.*
3. **The commission screen already implements most of v3's NewGame** (region + nation picker).
   *Fix: M7 evolves `drawCommission` into `sh_newgame` (add difficulty + seed) instead of
   building from scratch.*
4. **Passive income is applied in `main.cpp:134-141`, outside `GameState::update`**, using
   `changeMoney/changeResearchPoint`. v3 says the sim is only driven by its own update.
   *Fix: move the per-second accrual into `GameState::update` (or a shell tick command) at M2;
   the sim parity test must cover income.*
5. **`generateAllModules` (2465–2525) and the `modules` catalogue (2521) live in UI code.** v3
   says data lives in data/; the module definitions (id, name, cost, effects, icons) are game
   content the shipyard/port screens and the sim both need. *Fix: move to `src/data.cpp` +
   `data/` JSON (or keep the C++ table but in the logic layer) at M2, before GameView lands.*
6. **The tutorial (`launchTuto`, ui.h:371) pushes hard-coded French strings into `inbox_`** and
   `App::init` pushes two English toasts (530). *Fix: M3 string table gets a `tuto.*` key set;
   the inbox modal renders `T()` results.*
7. **Zones are computed twice with different constants**: `ui_core.cpp:15-16` (`kConsolePx=56`)
   vs v3 §6 (console 260 px). v2's 56 px bottom bar is a tab strip, not the v3 console.
   *Fix: M6 rebuilds chrome to the v3 zones (64 top / 24 ticker / 260 console); M1 keeps v2's
   zones and renames nothing, so screens can migrate incrementally.*
8. **`ui_screens.cpp:13` maps harness name "pause" to `ScreenId::Settings`** — wrong now that
   v3 defines separate Settings and Pause shells. *Fix: at M7, add `ScreenId::Pause`,
   `MainMenu`, `NewGame`, `LoadSave`, `GameOver`, `Credits`, `Boot` to the router vocabulary.*
9. **`focusField_` is a single int shared by all text fields**, and `textField` keys its caret
   state by rect-hash (`keyOf`). Two fields can never be focused; Tab never moves focus.
   *Fix: M5 replaces it with the `focusId` ring; `textField` becomes `w_textfield`.*
10. **Fonts are Barlow Condensed only** (3 weights, `fonts.h:21`), no Cinzel/Alegreya, no
    outlined atlas (9-copy outline), and the font cache is `std::map<int,Font>` keyed by
    integer size — sizes are unrestricted, so cache keys can proliferate (top bar uses 11/13/18
    px; v3 requires a fixed role ladder). *Fix: M3 as specified in §3.3; cap sizes per role.*
11. **`ScreenId::Settings/Confirm/Diplomacy` exist in the router (ui_core.h:29-31) but no code
    draws them**; `debugShowScreen("confirm"/"diplomacy")` no-ops. *Fix: M7/M8 wires them to
    real modals or drops the ids until then.*
12. **`App::draw` calls `UI_SetScreen` after BeginFrame each frame (1325)** — fine, but the
    router's transition clock (`screenT`) is not consumed by any drawing code yet. *Fix: M8
    screens adopt it for the 0.96→1 scale/fade entrances.*
13. **`uiModalBypass_` (ui.h:189) is the old modal mechanism** and coexists with
    `UI_SetModal`. *Fix: M5 deletes `uiModalBypass_` when widgets route through
    `UI_IsBlocked`.*
14. **v3 §10.1 harness matrix (`SEA_BUILDER_THEME`, `SEA_BUILDER_LANG`, `SEA_BUILDER_PSEUDOLOC`)
    is unimplemented**; only RES/SCREEN/SCREENSHOT/DEMO exist. *Fix: THEME/LANG land with M9/M3
    respectively; add them to the §10.1 table as they arrive.*
15. **`map_view`/`naval_view`/`combat_view` draw with raw raylib and are called from screens** —
    allowed by v3 only for the world layer. The world layer rule (§2, "screens never call
    raylib") needs an explicit carve-out: *the map/naval/combat view classes remain the world
    renderer and are invoked from `screen_map` through a `MapWidget` hook*, exactly as §4's
    file architecture already plans (`map_view.cpp exposes MapWidget hooks`).
16. **`naval_ships.cpp` is an empty file (0 bytes)** and `src/test_file.c` is stray scratch.
    *Fix: delete at M10 housekeeping.*
17. **Ultrawide**: nothing in the current code letterboxes; the window-as-design-space identity
    mapping stretches panels across any aspect ratio. *Fix: M1 design-space decision (v3 §5.2
    method A vs B) resolves this; the harness already accepts `SEA_BUILDER_RES=3440x1440`.*
18. **Audio**: `InitAudioDevice` is commented out (main.cpp:92-95); one music file ships
    (`data/audio/Rule Britannia.mp3`) but no sound plays. No UI sound bank exists. *Fix: M5
    audio hooks + `src/app/audio_ui` per §5.13.*
19. **Settings persistence does not exist** (no settings file, no user/ dir). v3 §5.12 is fully
    greenfield. *Fix: M7.*
20. **`SEA_BUILDER_SCREEN` triggers scripted sim mutations** (storming ports, granting money)
    at frame 8 (`main.cpp:122`, `debugShowScreen`). This is the golden-screenshot seeding
    mechanism and it is UI-code-embedded. *Fix: keep the behaviour, move the script bodies to
    `src/ui/dev/dev_replay.cpp`/harness glue so screens stay pure (M10).*

### Verified-against-v3 (no divergence)

- Palette/scales/type-role numeric values already match §3.1–3.2 exactly (`ui_theme.h`).
- FNV-1a id hashing, id stack, hot/active semantics, widget GC TTL 10 s match §5.4/§5.8.
- Zone names in §6 match the v2 zone fields (`topBar, console, mapRegion, minimapRegion,
  centerRegion, commandRegion`) modulo console height (see divergence 7).
- The screenshot harness env names and the `frame_report` tool match §10.1's spirit; the
  golden-threshold (<0.5 % pixels) is new tooling to add to `frame_report`.
- `third_party/json.hpp` already satisfies the "vendored single-header JSON" constraint.

### Risk register (from §13 of the prompt, localised)

1. **State coupling in `App::update/draw/handleGlobalKeys`** (high): ~60 interdependent member
   fields; the ESC ladder alone (1210–1228) reads 8 flags in priority order. Mitigation: the
   state inventory above; migrate screen-by-screen so the ladder shrinks per PR.
2. **Outlined-font atlas memory** (med): 6 roles × ~4 sizes; cap and measure at M3.
3. **Render-texture softness at 1280×720** (med): validate M1 visually before committing.
4. **M7 scope**: the shell is 8 new screens with zero existing counterparts except
   menu/pause/commission; the single-slot save API is the hard dependency.

---

## Approval

Per §0.1: human review required before M1. Suggested review order: §8 divergences (especially
1, 4, 5, 7) → §7 mapping (M8 ordering of the map screen last) → §3.2 metrics baseline.
