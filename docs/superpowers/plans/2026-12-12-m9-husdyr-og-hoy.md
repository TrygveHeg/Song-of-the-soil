# M9 – Husdyr og høy Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Kyr i fjøs, slåtteng og høy, ost som mat – i C++-kjernen, lagring og Godot.

**Architecture:** Slåtteng er en åker med `meadow` (avlingsstakken følger `BuildingType::crop_good()`). Fjøs er en byggtype med `cows_capacity > 0`; kyrne er tall per fjøs pluss `loose_cows_`, oppdatert én gang per dag i `new_day`. Fjøsarbeidere henter høy (`FetchHay`) og yster (`Milk`) i ny fil `core/src/settlement_barn.cpp`. Ost spises som korn via `Job::good`.

**Tech Stack:** C++17 (core, egne tester uten rammeverk), GDExtension (godot-cpp), GDScript (Godot 4.6.2).

**Spec:** `docs/superpowers/specs/2026-12-12-m9-husdyr-og-hoy-design.md` (inkl. «Avklaringer etter byggersjekk» 1–9)

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF-linjeslutt.
- Deterministisk: løkker i id-rekkefølge, ingen ny tilfeldighet; alt nytt felt lagres og blandes inn i `state_hash`.
- `books_ok()` (start + produsert == i verden + brukt + tapt) holder for alle varer i alle tester.
- Ingen spillogikk i GDScript. Tick under 4 ms (ytelsestesten).
- Verdier: høy vekt 2 bæres 4; ost vekt 1 bæres 4; slåtteng 8×8, 4 plasser, `crop_days` 60, `harvest_ticks` 20, `yield_per_tile` 4, `stack_capacity` 200; fjøs 4×3, 20 tømmer, arbeid 500, 2 plasser, `cows_capacity` 6, `hay_capacity` 60, `milk_ticks` 60, `stack_capacity` 20; `start_cows` 4, `hay_per_cow_day` 0.5, `cheese_per_cow_day` 0.25, `cow_starve_days` 15, `kSaveVersion` 3.
- `game/project.godot` committes aldri.

## Review Focus
1. **Fjøs rives mens noen henter høy til det / bærer ost fra det:** reservasjoner slippes, høyet i hånda leveres til lager, regnskapet holder. Test i Task 3 (`test_barn_demolish`).
2. **Slåttengstakk og lager som kilde for høy samtidig, og kilden tømmes underveis:** ingen negativ beholdning. Test i Task 3 (`test_barn_fetch_from_meadow`).
3. **Slåtteng ferdig etter dag 80:** ingen høy før neste år, og ingen evig slått. Test i Task 2 (`test_meadow_ripens_once`).
4. **Bare ost igjen i bygda:** folk spiser ost og sulter ikke. Test i Task 4 (`test_eat_cheese`).
5. **Lasting midt i vinteren med sultne kyr og ost i stakken:** samme hash og fortsettelse. Test i Task 5.

---

### Task 1: Varer og byggtyper

**Files:**
- Modify: `core/include/sots/goods.hpp`, `core/include/sots/buildings.hpp`, `core/src/buildings.cpp`, `core/include/sots/settlement.hpp` (params)
- Modify: `game/data/goods.json`, `game/data/buildings.json`, `extension/src/sots_settlement.cpp` (kGoodKeys, parsing)
- Test: `core/tests/test_sim.cpp`, `game/tests/smoke_test.gd`

**Interfaces:**
- Produces: `Good::Hay = 4`, `Good::Cheese = 5`, `kGoodCount = 6`; `BuildingType::meadow` (bool), `cows_capacity`, `hay_capacity`, `milk_ticks` (int), `Good crop_good() const`; types `slatteng` (indeks 8), `fjos` (indeks 9); kornlåve `accepts = {Grain, Hay}`; `SettlementParams::start_cows = 4`, `hay_per_cow_day = 0.5f`, `cheese_per_cow_day = 0.25f`, `cow_starve_days = 15`; `start_goods = {30, 40, 900, 0, 0, 0}`.

- [ ] **Step 1: Write failing test `test_goods_m9`**: `default_goods().size() == 6`, `[4]` = `{"hoy","Høy",2,4}`, `[5]` = `{"ost","Ost",1,4}`; `default_building_types().size() == 10`; slatteng: 8×8, `field && meadow`, `crop_good() == Good::Hay`, `crop_days 60`, `harvest_ticks 20`, `yield_per_tile 4`, `stack_capacity 200`, `slots 4`; fjos: 4×3, `cost_timber 20`, `work 500`, `slots 2`, `cows_capacity 6`, `hay_capacity 60`, `milk_ticks 60`, `stack_capacity 20`; aker `crop_good() == Good::Grain`; kornlave `takes(Hay) && takes(Grain) && !takes(Timber)`; stabbur `!takes(Hay)`. Update the existing count checks (4 goods → 6, 8 types → 10).
- [ ] **Step 2: Run** `cmake --build core/build -j && timeout 600 ./core/build/sots_sim_tests.exe` — Expected: compile error / FEIL.
- [ ] **Step 3: Implement** the enum, fields, `crop_good()` (`meadow ? Hay : Grain`), defaults and params; same in JSON; extension `kGoodKeys` + `static_assert`, parses `meadow`, `cows_capacity`, `hay_capacity`, `milk_ticks`; `get_building_types()` exposes them. Smoke test: 10 types, `get_stock_totals()` has `hoy` and `ost`.
- [ ] **Step 4: Run** core tests — Expected: `Alle M3-tester OK`. Build extension, smoke — `RØYKTEST OK`.
- [ ] **Step 5: Commit** «M9: varene høy og ost, slåtteng og fjøs som byggtyper».

### Task 2: Slåtteng

**Files:**
- Modify: `core/src/settlement_farm.cpp` (field_day_tick, job_farmer, job_from_field), `core/src/settlement.cpp` (goods_in_world), `core/src/settlement_quarry.cpp` (stack_of), `core/src/settlement_jobs.cpp` (Harvest arrival: produced), `core/src/settlement_needs.cpp` (spoil_day), `core/src/settlement_build.cpp` (demolish reason)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 1 `crop_good()`, `meadow`.
- Produces: meadow stacks carry hay everywhere a field stack is touched; demolish reason «Slåttenga har høy i stakken».

- [ ] **Step 1: Write failing tests**
  - `test_meadow_ripens_once`: meadow placed and `debug_finish_building` before day 80 on a `mild_valley()`; no workers; at day 79 all tiles Fallow; at day 80 all Ripe. Second meadow finished on day 90: all Fallow through day 200 (Review Focus 3). With 4 workers on the first meadow: after all tiles are cut, they stay Fallow 30 more days; `buildings()[m].grain_stack > 0`.
  - `test_meadow_not_sown`: workers on a meadow from day 20 to day 79: no tile is ever `Sown`.
  - `test_meadow_hay_to_store`: meadow with workers, run to day 150: `stock_totals()[Hay] > 0`, `stock_totals()[Grain]` unchanged by the meadow (≤ start), `books_ok()` each 100 ticks.
  - `test_meadow_no_spoil`: `p.grain_spoil_per_day = 0.5f`; meadow with 4 workers run to day 150: no hay is ever counted as lost (`lost_` for Hay stays 0, via the existing accessor or a test getter), `books_ok()`.
  - `test_meadow_demolish_reason`: meadow with `grain_stack > 0` → `demolish_block_reason == "Slåttenga har høy i stakken"`.
- [ ] **Step 2: Run** — Expected: FEIL on the new checks.
- [ ] **Step 3: Implement**: ripen only on `d == field_start_day + crop_days` for Fallow tiles of meadows; skip sow pass when `meadow`; `goods_in_world` adds `grain_stack` to `crop_good()`; `stack_of` returns `crop_good()`; Harvest arrival adds to `produced_[crop_good()]`; `job_from_field` uses `crop_good()` carry/weight/store; `spoil_day` skips meadows.
- [ ] **Step 4: Run** — Expected: `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M9: slåtteng gir høy».

### Task 3: Fjøs og kyr

**Files:**
- Create: `core/src/settlement_barn.cpp` (add to `core/CMakeLists.txt` and `extension/SConstruct`)
- Modify: `core/include/sots/buildings.hpp` (Building fields), `core/include/sots/settlement.hpp` (JobKind `FetchHay`, `Milk` appended; EventKind `Calves = 6`, `CowDied = 7`; members), `core/src/settlement_jobs.cpp` (choose_job, release_job, job_failed, arrival, labourer list), `core/src/settlement_needs.cpp` (new_day, kill), `core/src/settlement_quarry.cpp` (stack_of for barn), `core/src/settlement_build.cpp` (demolish), `core/src/settlement.cpp` (goods_in_world)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 1 types/params, Task 2 meadow stacks.
- Produces: `Building::cows, hay, hay_reserved_in, milk_ready, milk_reserved, cheese_stack, cheese_stack_reserved, hungry_days` (int), `hay_acc, milk_acc` (float); `Settlement::loose_cows() const`, `calves_year_`, `cows_died_year_`, `loose_hungry_days_`; `void barn_day()` (called from `new_day` after `spoil_day`); `bool job_barn(int id, Building& b)`; `bool job_from_barn(int id)`; `int cows_total() const` (fjøs + løse).

- [ ] **Step 1: Write failing tests** (helpers `barn_at(s, x, y, workers)` like `quarry_at`; `run_days(s, n)` exists)
  - `test_barn_takes_loose_cows`: start → `loose_cows() == 4`; fjøs done → after 1 day `cows == 4`, `loose_cows() == 0`. Second start with `start_cows = 8`: one fjøs → 6 inside, 2 loose.
  - `test_loose_cows_starve`: no fjøs, run to day 271: `loose_cows() == 0`, `cows_died_year_`/events `CowDied` = 4; at day 224 still 4.
  - `test_barn_feeds_in_winter`: fjøs with 4 cows, `hay` set to 60 via `debug_set_hay(b, 60)`, workers 0: after 10 winter days hay == 40, `hungry_days == 0`, `consumed[Hay] == 20`. With hay 0: cow dies after 15 winter days (`cows == 3`).
  - `test_barn_no_food_outside_winter`: day 100, hay 0, 4 cows: no change in 30 days; `hungry_days` reset to 0 on first non-winter day after a hungry winter.
  - `test_barn_makes_cheese`: summer, 4 cows, 2 workers, store present: after 40 days `produced[Cheese] ≥ 30` (40 × 4 × 0.25 = 40 minus work lag) and `stock_totals()[Cheese] > 0`; `books_ok()`.
  - `test_barn_fetches_hay_first`: winter, store with 40 hay (`debug_move_stock`), fjøs with 6 cows, 2 workers: hay in fjøs never reaches 0 over 30 days and cows stay 6.
  - `test_barn_fetch_from_meadow` (Review Focus 2): only source is a meadow stack (no hay in stores); fjøs workers fetch from it; stack ≥ 0, `books_ok()`.
  - `test_barn_calves`: 4 fed cows on day 59 → day 60: `cows == 6` (min(2, 2)); hungry barn → no calves.
  - `test_barn_demolish` (Review Focus 1): fjøs with hay 30 and someone en route with `FetchHay`: demolish → cows become loose, hay lost (`lost[Hay]` += 30), carried hay ends in a store, `books_ok()`; with `cheese_stack > 0` → reason «Fjøset har ost i stakken».
  - `test_cheese_stack_drains`: workers 0, `cheese_stack` 3 → haulers empty it to 0.
- [ ] **Step 2: Run** — Expected: compile errors, then FEIL.
- [ ] **Step 3: Implement** per spec «Fjøs og kyr» and Avklaringer 2–4, 7. `barn_day()` order: move loose cows in (id order) → if winter: feed barns, loose cows hunger; else reset hunger counters → if day 60: calves → milk. `job_barn`: 1. `FetchHay` when `hay + hay_reserved_in + carry ≤ hay_capacity` and a source (store with hay or meadow stack) exists, `n = min(carry, avail)`; 2. `Milk` when `milk_ready − milk_reserved > 0`. Cheese stack haul `n = min(carry, avail)` (any ≥ 1). Test helpers `debug_set_hay(int, int)` count hay as produced so the books hold.
- [ ] **Step 4: Run** — Expected: `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M9: fjøs og kyr: fôring, sult, kalver, ost».

### Task 4: Ost som mat og oversikt

**Files:**
- Modify: `core/src/settlement_needs.cpp` (needs_urgent, job_needs, overview), `core/src/settlement_jobs.cpp` (Eat release/arrival), `core/include/sots/settlement.hpp` (Overview)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 3 `cows_total()`, `loose_cows()`.
- Produces: `Overview::cows, loose_cows, hay, cheese, calves_year, cows_died_year` (int), `hay_per_day, hay_days` (float); `food_days` counts grain + cheese.

- [ ] **Step 1: Write failing tests**
  - `test_eat_cheese` (Review Focus 4): `start_goods = {30, 40, 0, 0, 0, 200}`: after 60 days nobody died of hunger, `consumed[Cheese] > 0`, `books_ok()`.
  - `test_eat_nearest_food`: store A with only grain far, store B with only cheese near → hungry person reserves cheese (`job.good == Cheese`).
  - `test_overview_m9`: start → `cows == 4`, `loose_cows == 4`, `hay_per_day == 2.0`, `cheese == 0`; with 100 cheese in store `food_days` = (grain + 100)/grain_per_day.
  - Balance: the M7 balance test prints «slåtteng: N høy, fôrer K kyr» from one meadow over a year at seed 42 and still passes.
- [ ] **Step 2: Run** — Expected: FEIL.
- [ ] **Step 3: Implement**: choose nearest of `nearest_store(Grain)` / `nearest_store(Cheese)` (tie → grain), set `Job::good`; release and arrival use `j.good`; overview fields (hay = stores + meadow stacks + barns).
- [ ] **Step 4: Run** — Expected: `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M9: ost som mat, oversikt med kyr og høy».

### Task 5: Lagring versjon 3

**Files:**
- Modify: `core/src/settlement_save.cpp`, `core/src/settlement.cpp` (state_hash)
- Test: `core/tests/test_sim.cpp`

- [ ] **Step 1: Write failing test `test_save_barn_roundtrip`** (Review Focus 5): seed 42, fjøs with 4 cows, meadow, workers; run into winter until a fjøs has `hungry_days > 0` or day 240, with `cheese_stack > 0`; save → load → `state_hash` equal, 2000 more ticks on both → equal hash. A version-2 header is rejected with «annen versjon (2)».
- [ ] **Step 2: Run** — Expected: FEIL.
- [ ] **Step 3: Implement** `kSaveVersion = 3`; save/load/hash every new Building field, `loose_cows_`, `loose_hungry_days_`, `calves_year_`, `cows_died_year_`; validate counts non-negative.
- [ ] **Step 4: Run** — Expected: `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M9: lagringsformat versjon 3».

### Task 6: Godot og dokumentasjon

**Files:**
- Modify: `extension/src/sots_settlement.cpp`, `extension/src/sots_settlement.h`, `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, `game/tests/smoke_test.gd`, `game/tests/settlement_flow_test.gd`, `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`, `docs/designdokument.md`

- [ ] **Step 1: Write failing script tests**: flow – build menu has «Fjøs (4×3, 20 tømmer)» and «Slåtteng»; `resources_text()` contains «Høy: », «Ost: », «Kyr: 4»; overview text contains «Kyr: 4 (4 uten fjøs)»; fjøs panel after `debug`-free placement + steps shows «Kyr: »; smoke – `get_overview()` has `cows`, `hay`, `cheese`, `hay_days`; buildings have `cows`, `hay`, `cheese_stack`, `meadow`; `get_loose_cows() == 4`.
- [ ] **Step 2: Run** smoke/flow headless — Expected: SCRIPT ERROR / assert.
- [ ] **Step 3: Implement** extension fields and texts per spec «Godot» (events «N kalver ble født i fjøset», «En ku døde av sult»; tasks «slår gras», «yster», «henter høy»), UI lines, drawing (fjøs, slåtteng, cows as brown dots, loose cows at the start store).
- [ ] **Step 4: Run** smoke + flow headless and windowed, screenshot with a temporary script (deleted). Expected: `RØYKTEST OK`, `FLYTTEST OK`.
- [ ] **Step 5: Docs** STATUS (M9 section), PORTING (M9 ✅ list), CLAUDE.md (settlement_barn.cpp, API), designdokument (M9 done, v0.14). Commit «M9: husdyr og høy i Godot og dokumentasjon».
