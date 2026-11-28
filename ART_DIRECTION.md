# BULKHEAD — art direction & implementation roadmap

## North star

**Bulkhead is a naval RTS played over a navigator’s chart table.** Keep the information hierarchy and decisive commands of a real-time strategy interface, but make its material and symbols belong to a working naval plotting room rather than a generic dashboard. Reference games are useful for principles—not assets or layouts to copy.

- **Command & Conquer:** quick scanning and immediate orders.
- **Age of Empires III:** crafted material and strategic overview.
- **StarCraft / Warcraft III:** recognizable unit silhouettes and clear confirmation/rejection.
- **Bulkhead:** chart paper, brass dividers, hull compartments, signal lamps, plotted bearings and yard stamps.

## Identity kit: “The Plot Room”

- **Chart:** near-black deep water, restrained bathymetric shelves, bone land, fine ink coasts and a quiet graticule.
- **Shell:** dark gunmetal, small hard chamfers, recessed wells and occasional brass. Avoid glass cards, soft gradients, oversized rounding, bloom and decorative noise.
- **Signals:** brass means an actionable control or an active plot. Phosphor green means friendly reach or ready/healthy. Vermilion means hostile threat, invalid action or alarm. Allegiance remains shape-coded, not colour-only.
- **Surface jobs:** plate = raised command, well = recessed data, paper plate = map note, list row = selectable catalogue item.
- **Feedback:** short, situational bridge language. Animate only changes caused by an order or game event, briefly and without delaying control.

### Signature language

1. Hull and harbour damage read as segmented watertight compartments, not generic pills.
2. Contacts use distinct silhouettes; routes use plotting-pencil dashes, with bearing and route distance on preview.
3. The radar is a global navigation instrument: contacts and coastlines align with its clickable world projection, and its frame marks the current chart viewport.
4. Selected forces expose key-backed controls, live ammunition/reload state and a plain reason for unavailable actions.
5. Repeated modules, services and orders should use authored silhouettes—not initials or ASCII stand-ins.

## Current prototype foundation

The current working tree contains a first Plot Room pass in `src/ui.cpp`, `src/ui_theme.h` and `src/map_view.*`:

- shared palette and plate/well/list/paper drawing primitives, faced with baked materials
  (`src/ui_assets.*`): dark walnut for plates and title bands, forged brass rails and rivets
  for panel edges, aged paper for chart notes, all generated at start-up and overridable with
  PNGs in `data/ui/`;
- layered chart water, paper land, coast strokes and graticule;
- shape-coded harbour signals, selection brackets, reach rings and dashed routes;
- selected-force status, armour/health compartments, weapon state and key-labelled controls;
- global radar projection, viewport frame and click-to-jump;
- shipyard hull previews, module/service marks, research dependency/status lamps;
- refreshed fleet, harbour, research, navigation, start and pause treatments.

This is a visual/control prototype, not a claim that every screen, input, asset or target resolution is finished. Keep data and unrelated gameplay work untouched during the visual pass.

## Roadmap

### Phase 1 — Make the current map/HUD play like an RTS

- [ ] Verify radar hit regions, edge wrapping, polar behavior and viewport frame at several window sizes and around the antimeridian.
- [ ] Consolidate naval actions into a compact command card with an actual four-way fire selector, readable reload state and reachable key bindings. Text/modal focus must keep ownership of input.
- [ ] Finish world/tactical contact recognition, targeting, siege segments and non-overlapping labels.
- [ ] Keep order preview, invalidity, attack target, sea route and arrival feedback consistent with game rules.
- [ ] Read state changes clearly at selection, firing, damage, sinking and arrival.

**Done when:** players can select, order and engage ships without textual help, and contacts remain distinguishable in monochrome.

### Phase 2 — Bring every screen into the same world

- [ ] Harbour: concise service lamps, revealable harbour data, coherent defence compartments and clear upgrade requirements.
- [ ] Slipway: preserve select-then-build; show hull/class eligibility, cost, home-nation advantage and berth/build status.
- [ ] Fleet register: distinguish owned merchantmen, catalogue classes and naval forces without overlapping text/actions.
- [ ] Wardroom: make fleet readiness, damage, roster assignment, class and admiral signals clear.
- [ ] Naval architect: blueprint sheet, distinct dependencies, costs and named prerequisites; preserve label legibility while zooming.
- [ ] Plot planner: clear departure → arrival → vessel → cargo sequence, live route summary and focused background dimming.
- [ ] Start/pause: restrained plot-table composition, working resume/save/load and no pretend settings.

**Done when:** screens share surface, symbol, type and action rules while remaining purpose-built for their task.

### Phase 3 — Identity assets with provenance

- [ ] Select display/tabular faces only after checking licensing and bundling notices.
- [ ] Author a consistent stencil family for orders, classes, weapons, resources, modules and services.
- [ ] Prefer model-derived silhouettes until class-specific art has provenance; do not disguise a generic icon pack as naval identity.
- [ ] Align ensigns across map, ship panel, register and faction readouts. Keep hue secondary to shape and label.
- [ ] Source or synthesize a small original sound palette with documented licensing and working volume/mute controls.

**Done when:** repeated symbols are consistent, authored or sourced with documented licenses, and legible at target scale.

### Phase 4 — Feedback, access and finishing

- [ ] Centralize hover/press/disabled feedback and delayed tooltips; show situational rejection reasons.
- [ ] Replace blocking delivery popups with brief log/toast and map-position feedback when alert lifecycle is defined.
- [ ] Test 1280×720, 1366×768, 1920×1080, 2560×1440 and 3840×2160 for clipping and inaccessible controls.
- [ ] Check desaturated play and common colour-vision deficiencies.
- [ ] Profile representative busy map scenes before optimizing.
- [ ] Playtest a short claim → build → plot → engage → research loop and record hesitation/misclicks.

**Done when:** a short session remains clear and controllable at target sizes, not merely attractive in a menu.

## Recommended order

1. Stabilize and verify map/selection/order, especially radar and naval hotkeys.
2. Finish command card and contact/hostility language.
3. Pass through harbour, slipway, fleet/wardroom, research, navigation and menus.
4. Author icons/silhouettes against stable UI geometry.
5. Add sourced sound and notification history after the control loop is reliable.
6. Run resolution, accessibility, performance and first-session checks.

## Explicitly out of scope for this visual pass

A full bottom-console rebuild, time-scale simulation changes, notification-history service, portrait shader pipeline, unique illustrated key art, comprehensive icon production and newly recorded naval audio require separate design and implementation work. Do not claim those complete because the palette and chart changed.
