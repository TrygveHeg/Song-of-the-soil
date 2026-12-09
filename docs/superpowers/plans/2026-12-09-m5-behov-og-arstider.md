# M5 – Behov og årstider: implementeringsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Nybyggerne blir sultne og fryser; året har fire årstider; åker gir korn, vedskjul gir ved, hus varmes opp; sult og kulde dreper.

**Architecture:** Alt i `sots::Settlement` (C++). Nye filer: `core/include/sots/goods.hpp` (varer), `core/src/settlement_needs.cpp` (kalender, behov, død, hendelser), `core/src/settlement_farm.cpp` (åker, vedskjul, oppvarming). Varer blir `std::array<int, kGoodCount>` overalt. `SotsSettlement` og Godot utvides som i M4.

**Tech Stack:** C++17/CMake/ctest, SCons + godot-cpp, Godot 4.6.2/GDScript.

**Spec:** `docs/superpowers/specs/2026-12-09-m5-behov-og-arstider-design.md` (les den først; M4-spec og -kode er grunnlaget).

## Global Constraints
- Alt fra M3/M4: logikk i `core/`, `Pcg32`, én tråd, determinisme i samme bygg, fast rekkefølge (id-orden, (avstand, indeks)), ingen tidsmålte budsjetter.
- **Ingen tick > 4 ms, snitt < 1 ms** (Release, to like bosettinger i takt, laveste tid per tick).
- År 24 000 tick, 365 dager; dag 0 = første vårdag = tick 0. Vår 0–59, sommer 60–149, høst 150–209, vinter 210–364.
- Kulde `cold = max(0, −t_winter ved opphavet)/10`; full om vinteren, halv dag 180–209, ellers 0.
- Varer: tømmer (vekt 4, bæres 1), ved (vekt 2, bæres 4), korn (vekt 1, bæres 5). Lager 40 vektenheter per rute. Start: 30 tømmer, 900 korn, 40 ved.
- Åker 8×8 gangbar, 4 plasser, `crop_days` 80, `sow_ticks`/`harvest_ticks` 20, `korn_per_tile` 16, stakk 200, frostfri dag 20 til 20 + snitt `grow_days` (høyst 190), krever snitt `grow_days ≥ crop_days + 10`. Vedskjul 2×2, 4 tømmer, 150 arbeid, 2 plasser, 1 tømmer → 4 ved på 120 tick, stakk 40 ved / 4 tømmer. Hus: vedstakk 20, brenner `0,5 × cold` ved per dag.
- Behov: sult +1/10 dager, spis ved ≥ 0,6 (30 tick, korn −1, sult 0). Varme −cold/4 dager uten oppvarmet hus, −cold/12 dager med, +1/dag mens hun varmer seg, +1/2 dager når cold = 0; varm deg ved ≤ 0,4 til ≥ 0,95. Helse −1/8 dager når sult ≥ 1, −1/3 dager når varme ≤ 0, +1/10 dager når sult < 0,8 og varme > 0,3. Helse ≤ 0 → død.
- Arbeidsfolkets rekkefølge og åkerarbeidernes reserve som i specen.
- Kommentarer/brukertekst på norsk, identifikatorer på engelsk. LF. Ved uklarheter: gjør som Songs of Syx og før det som en ruling.

## Review Focus
1. **Død midt i en jobb** (bærer, har reservert, har arbeidsplass, varmer seg): ingen reservasjon lekker, regnskapet holder. Test i Task 3.
2. **Fullt lager når korn skal høstes / tomt lager når noen er sulten:** ingen spinning; sultne uten mat vandrer. Test i Task 3 og 4.
3. **Frost mens noen står og sår eller høster en rute:** jobben avsluttes uten lekkasje; korn som allerede er i stakken beholdes. Test i Task 4.
4. **Husholdning der alle dør:** huset blir ledig og neste husholdning flytter inn; ingen ved leveres til tomme hus. Test i Task 5.
5. **Vekttall og kapasitet:** et lager fullt av korn tar ikke imot tømmer; vekter regnes riktig også for reservert inn. Test i Task 2.

---

## Filstruktur
| Fil | Ansvar |
|---|---|
| `core/include/sots/goods.hpp` (ny) | `enum Good`, `GoodType {id, name, weight, carry}`, `default_goods()`, `using Goods = std::array<int, kGoodCount>` |
| `core/include/sots/buildings.hpp` (endres) | nye felt i `BuildingType` og `Building` (varer, åkerruter, vedstakk) |
| `core/include/sots/settlement.hpp` (endres) | `Season`, behov, død, hendelser, nye jobber |
| `core/src/settlement_needs.cpp` (ny) | kalender, kulde, behov, spis/varm deg, død, hendelser |
| `core/src/settlement_farm.cpp` (ny) | åker, vedskjul, ved til hus, oppvarming |
| `core/src/settlement_jobs.cpp`, `settlement.cpp` (endres) | varer per type, ny jobbrekkefølge |
| `core/tests/test_sim.cpp` (endres) | M5-tester |
| `extension/src/sots_settlement.{h,cpp}` (endres) | nye metoder |
| `game/data/goods.json` (ny), `buildings.json` (endres), `game/scripts/people_data.gd` | data |
| `game/scripts/valley_view.gd`, `buildings_layer.gd`, `valley_view.tscn` | UI og tegning |

---

### Task 1: Kalender, årstider og kulde

**Files:** Create `core/src/settlement_needs.cpp`; Modify `settlement.hpp`, `CMakeLists.txt`, `SConstruct`, `test_sim.cpp`

**Interfaces:**
- Produces: `enum class Season : uint8_t { Spring, Summer, Autumn, Winter }`; `int Settlement::day_of_year() const` (`tick_ % kTicksPerYear * 365 / kTicksPerYear`); `Season season() const`; `float cold() const`; `float base_cold() const` (fra `t_winter` ved opphavet, satt i `start`); `static constexpr int64_t kTicksPerDay`-erstatning: `double ticks_per_day() const` = 24000/365.

- [ ] **Step 1: Test `test_seasons()`:** syntetisk dal med `t_winter = −10` overalt: tick 0 → vår, dag 0, `cold() == 0`; dag 59 vår, 60 sommer, 150 høst, 179 cold 0, 180 cold 0,5, 210 vinter cold 1, 364 vinter, dag 365 → vår igjen; dal med `t_winter = +2` → cold 0 hele året.
- [ ] **Step 2–4:** FEIL → implementer → PASS (`ctest --test-dir core/build`).
- [ ] **Step 5: Commit** `M5: kalender, årstider og kulde`.

### Task 2: Varer og vektet lager

**Files:** Create `core/include/sots/goods.hpp`; Modify `buildings.hpp/.cpp`, `settlement.hpp/.cpp`, `settlement_jobs.cpp`, `test_sim.cpp`

**Interfaces:**
- Produces: `enum class Good : uint8_t { Timber, Firewood, Grain }`, `kGoodCount = 3`, `using Goods = std::array<int, 3>`; `const std::vector<GoodType>& default_goods()`; `Building::stock` → `Goods`, `stock_reserved_out` → `Goods`, `stock_reserved_in` → `int` (vektenheter); `Agent::carry_good`; `Settlement::stock_totals() -> Goods` (ferdige lagre), `stock_total()` = tømmer; `goods_in_world(Good) -> int64_t`; tellere `produced_[g]` (felt/hugget/høstet), `consumed_[g]` (hugget til ved / brent / spist), `lost_[g]`; `bool books_ok() const` = for alle g: `start[g] + produced[g] == in_world[g] + consumed[g] + lost[g]`. `SettlementParams::start_goods = {30, 40, 900}`. `int store_free(const Building&) const` (vektenheter), `nearest_store(x, y, Good g, int need_space_units, bool need_stock)`.
- Konstruktøren tar også `std::vector<GoodType>` (standard `default_goods()`).

- [ ] **Step 1: Tester:** `test_goods_store()`: start → `stock_totals() == {30, 40, 900}`, `books_ok()`; lager-kapasitet 1440 vektenheter: brukt = 30·4 + 40·2 + 900 = 1100. En testtype med lager 2×2 (160 enheter) og start {40, 0, 0} → lageret er fullt for tømmer (`store_free == 0`), og en tømmerhogger kan ikke levere (stokkene blir på bakken). Alle M4-tester går fortsatt (regnskapet deres skrives om til `books_ok()`).
- [ ] **Step 2–4:** FEIL → implementer → PASS.
- [ ] **Step 5: Commit** `M5: varer og vektet lager`.

### Task 3: Behov, spising og død

**Files:** Modify `settlement_needs.cpp`, `settlement.hpp`, `settlement.cpp`, `settlement_jobs.cpp`, `people.hpp`, `test_sim.cpp`

**Interfaces:**
- Produces: `struct Needs { float hunger, warmth, health; }` per person (`needs()`), `Person::dead`, `death_tick`, `death_cause` (`enum DeathCause { None, Hunger, Cold, Both }`); `AgentState::Dead`; `JobKind::Eat`, `JobKind::WarmUp`; `int alive_count() const`; `bool game_over() const`; `struct Event { int64_t tick; EventKind kind; int a, b; }` (`Death`, `FrostLoss`, `NoFirewood`, `NewSeason`), `std::vector<Event> take_events()`; `bool household_heated(int h) const` (Task 5 fyller inn; her alltid false); `void kill(int id, DeathCause)`.
- Behovene oppdateres i `step()` før agentløkka. Jobbvalg: `choose_job` sjekker Eat, så WarmUp, så arbeid. Barn og eldre kaller også `choose_job` (bare behovsdelen).

- [ ] **Step 1: Tester:**
  - `test_eating()`: sett sult 0,7 på alle (testkrok `debug_set_needs`); innen 600 tick har alle spist (sult < 0,1), korn i lager har gått ned med antall levende, `books_ok()` hvert tick.
  - `test_starvation()`: start med 0 korn, varm dal: ingen dør før dag 10; alle er døde før dag 10 + 8 + 2; dødsårsak `Hunger`; `game_over()`; en `Death`-hendelse per person.
  - `test_freezing()`: kald dal (t_winter −10), nok korn, ingen hus: hopp til dag 205 (`debug_set_tick`); alle dør innen dag 230 av `Cold`.
  - `test_death_mid_job()`: tømmerhogst med 4 arbeidere og hus under bygging, så drepes alle (`kill`) i ulike tilstander: ingen reservasjon igjen (alle `*_reserved` = 0, `tree_reserved_`/`ground_reserved_` tomme), `books_ok()`, ingen arbeidsplass holdt.
- [ ] **Step 2–4:** FEIL → implementer → PASS.
- [ ] **Step 5: Commit** `M5: behov, spising og død`.

### Task 4: Åker

**Files:** Create `core/src/settlement_farm.cpp`; Modify `buildings.hpp/.cpp`, `settlement.hpp`, `settlement_jobs.cpp`, `test_sim.cpp`

**Interfaces:**
- Produces: `BuildingType::field` (bool), `crop_days`, `stack_capacity`; `enum class FieldTile : uint8_t { Fallow, Sown, Ripe }`; `Building::field` (`std::vector<FieldTile>`), `sow_day` (`std::vector<int16_t>`), `reserved_tile` (`std::vector<uint8_t>`), `frost_day`, `grain_stack`; `JobKind::Sow`, `Harvest`, `HaulFromStack`; `bool Settlement::field_ok(int type, int x, int y) const` (vekstsesong) brukt av `can_place`; `int field_frost_day(const Building&)`; `void field_day_tick()` (kalles når dagen skifter: modning og frost).
- Åkerarbeidere: høste → så → arbeidsfolk-jobber (beholder `workplace_`). Arbeidsfolk trinn 3: korn fra åkerstakk.

- [ ] **Step 1: Tester:**
  - `test_field_cycle()`: varm dal (`grow_days` 150, fertilitet 0,5), åker med 4 arbeidere (`debug_finish_building`): innen dag 20 + 10 er alle 64 ruter sådd; ingen rute sådd før dag 20; ved dag 20 + 80 + 15 er de fleste høstet; korn i lager har økt med ≥ 64 × 8 × 0,8 − spist; `books_ok()` hvert tick.
  - `test_field_frost()`: `grow_days` 95 (frostdag 115): sådd dag 20–34 rekker (modner ≤ 114), men med bare 1 arbeider blir noen ikke høstet: etter dag 115 er ingen rute `Sown`/`Ripe`, en `FrostLoss`-hendelse, ingen reservasjon lekker.
  - `test_field_placement()`: `grow_days` 85 → `can_place(aker) == false`; 95 → true.
  - Åkerarbeidere uten noe å gjøre om vinteren tar arbeidsfolk-jobber (bærer, bygger).
- [ ] **Step 2–4:** FEIL → implementer → PASS.
- [ ] **Step 5: Commit** `M5: åker`.

### Task 5: Vedskjul, ved til hus og oppvarming

**Files:** Modify `settlement_farm.cpp`, `settlement_jobs.cpp`, `settlement_needs.cpp`, `settlement.hpp`, `test_sim.cpp`

**Interfaces:**
- Produces: `BuildingType::firewood_per_timber`, `chop_ticks`, `firewood_capacity`; `Building::firewood_stack`, `timber_in`, `firewood` (hus), `burn_acc`, `last_burn_tick`; `JobKind::FetchTimber`, `Chop`, `HaulFirewood`; `household_heated(h)` = huset har ved eller brant siste dag; `void burn_tick()` (hvert tick, akkumulerer); hus blir ledig når husholdningen er død (`check_vacant_houses()`).

- [ ] **Step 1: Tester:**
  - `test_firewood()`: vedskjul (ferdig) med 2 arbeidere, lager med 40 tømmer: tømmer → ved i skjulet → bæres til lager; `books_ok()`.
  - `test_heating()`: kald dal, 1 hus med husholdning 0, start ved 40, hopp til dag 210: huset får ved levert, brenner ≈ `0,5 × cold` per dag (±1 over 20 dager), husholdning 0 overlever til dag 260, husholdninger uten hus dør.
  - `test_vacant_house()`: drep alle i husholdning 0 (som har hus) → huset får neste husholdning; ingen ved leveres til hus uten levende beboere.
- [ ] **Step 2–4:** FEIL → implementer → PASS.
- [ ] **Step 5: Commit** `M5: vedskjul og oppvarming`.

### Task 6: Determinisme, ytelse og et helt år

**Files:** Modify `settlement.cpp` (`state_hash`), `test_sim.cpp`

- [ ] **Step 1: Tester:** `state_hash` tar med behov, varer, åkerruter, vedstakker, døde, `workplace_`, `workers_wanted`, reservasjoner og `job.stage/building/ticks_left` (M4-funn M5); determinismetesten legger ut åker og vedskjul; ytelsestesten (ekte dal, 50 nybyggere, 3 åkrer, 1 vedskjul, 4 hus, 10 000 tick) snitt < 1 ms, maks < 4 ms; `test_year_balance()` i dalen fra `valley42()`: (a) 4 åkrer, 1 vedskjul, 6 hus plassert dag 0 → etter 24 000 tick lever ≥ 60 %; (b) ingen åker og ingen hus → < 40 % lever. Logg tallene. Juster parametre (ruling) hvis utfallene ikke skjer.
- [ ] **Step 2–4:** FEIL → implementer → PASS (5 av 5 kjøringer).
- [ ] **Step 5: Commit** `M5: determinisme, ytelse og balanse`.

### Task 7: Extension og data

**Files:** Modify `extension/src/sots_settlement.{h,cpp}`, `game/scripts/people_data.gd`, `game/data/buildings.json`, `game/tests/smoke_test.gd`; Create `game/data/goods.json`

**Interfaces (GDScript):** som specen: `get_calendar()` med `season`/`season_day`; `get_stock_totals()` (`{tommer, ved, korn}`); `get_buildings()` med `stock` som Dictionary, `firewood`, `heated`, `field`, `frost_day`, `grain_stack`, `firewood_stack`; `get_person()` med `hunger`, `warmth`, `health`, `dead`, `death_cause`; `get_needs()`; `get_alive_count()`, `is_game_over()`, `take_events()` (`{tick, text}` ferdig formulert på norsk); `get_carrying_goods()`; `can_place` gir false for åker med for kort vekstsesong og `get_place_reason(type, x, y) -> String`.

- [ ] **Step 1:** Røyktesten: `get_stock_totals()["korn"] == 900`, `get_calendar()["season"] == "vår"`, `get_building_types().size() == 5`, `get_needs().size() == 50`. FEIL → implementer → `RØYKTEST OK`.
- [ ] **Step 2: Commit** `M5: SotsSettlement med behov, årstider og nye bygg`.

### Task 8: Godot – årstid, ressurser, behov, åker og varsler

**Files:** Modify `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, `game/scenes/valley_view.tscn`, `game/tests/settlement_flow_test.gd`, `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`

**Interfaces:** `valley_view.gd`: `warnings_text() -> String`, `show_game_over()`; nodene `UI/Resources` («Tømmer: N   Ved: N   Korn: N   Folk: N»), `UI/Warnings`, `UI/GameOver`.

- [ ] **Step 1: Flyttest (feiler først):** bosett, plasser åker (finn lovlig plass), `set_workers(åker, 4)`, kjør til dag 120; korn i lager > 0 er høstet (via `take_events` eller `grain_stack`), ressurslinja stemmer med `get_stock_totals()` og `get_alive_count()`, klokka inneholder årstiden, personpanelet viser «Sult».
- [ ] **Step 2–4:** FEIL → implementer → PASS (headless og med vindu), røyktest OK.
- [ ] **Step 5: Visuell sjekk** (midlertidig skript, skjermbilde ved zoom 16: åker med fargede ruter, vedskjul, røyk fra hus; sletter skriptet).
- [ ] **Step 6:** Oppdater STATUS (M5), PORTING (M5-seksjon), CLAUDE.md (filer og API).
- [ ] **Step 7: Commit** `M5: årstider, behov og åker i Godot`.
