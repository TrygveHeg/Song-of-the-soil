# M8 – Stein og lagerbygg Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Stein som vare, steinbrudd, bygg som koster stein, kornlåve og stabbur, og kornsvinn som gir lagerbyggene en grunn.

**Architecture:** Alt i C++-kjernen (`core/`), eksponert gjennom `SotsSettlement`; Godot tegner og viser. Steinbruddet følger vedskjulets mønster (arbeid på stedet, stakk som bæres med `HaulFromStack`); lagrene får `accepts` og `spoil_factor`; lagringsformatet går til versjon 2.

**Tech Stack:** C++17 (core, ctest-løse tester i `core/tests/test_sim.cpp`), godot-cpp GDExtension, Godot 4.6 GDScript.

**Spec:** `docs/superpowers/specs/2026-12-11-m8-stein-og-lagerbygg-design.md` (med «Avklaringer etter byggersjekk»).

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF-linjeslutt.
- Deterministisk: `sots::Pcg32`, løkker i id-rekkefølge, ingen klokke i simuleringen.
- `books_ok()` holder i alle nye tester (sjekk hvert 50.–100. tick).
- Ingen tick over 4 ms (ytelsestestene som før).
- `state_hash` lik før lagring og etter lasting.
- Verdier: stein `weight` 3, `carry` 2; steinbrudd 3×3, tømmer 8, arbeid 300, 4 plasser, `quarry_ticks` 120, stakk 30; kornlåve 5×4, 24 tømmer + 12 stein, arbeid 800, `capacity_per_tile` 60, `accepts` [korn], `spoil_factor` 0,2; stabbur 2×2, 10 tømmer + 6 stein, arbeid 400, `capacity_per_tile` 60, `accepts` [korn], `spoil_factor` 0; `grain_spoil_per_day` 0,0005; `quarry_min_stone` 0,2.
- Bygg: `cmake --build core/build -j` (ny .cpp: `cmake -S core -B core/build` først); tester `timeout 500 ./core/build/sots_sim_tests.exe` → «Alle M3-tester OK». Extension: `cd extension && python -m SCons platform=windows target=template_debug -j8`. Godot: røyk og flyt som i M7.

## Review Focus
1. **Stein på vei til et lager som rives eller blir fullt:** bæreren bærer videre, ingen stein forsvinner uten å telles. Test i Task 3 (`test_quarry_store_demolished`).
2. **Svinn på korn noen er på vei for å hente/spise:** reservert korn røres aldri, ingen negativ beholdning. Test i Task 4 (`test_spoil_skips_reserved`).
3. **Lasting av lagring med steinbrudd i drift og halvfull tomt med stein:** lik hash og lik fortsettelse. Test i Task 5.
4. **Kornlåve/stabbur som eneste lager med plass:** tømmer og stein havner aldri der. Test i Task 1 (`test_store_accepts`).
5. **Riving av steinbygg på tomt med stein levert og stein på vei:** reservasjoner slippes, stein tilbake, regnskapet holder. Test i Task 2 (`test_demolish_stone_site`).

---

### Task 1: Vare stein, nye byggtyper og `accepts`

**Files:** `core/include/sots/goods.hpp`, `core/src/goods.cpp` (eller der `default_goods` ligger), `core/include/sots/buildings.hpp`, `core/src/buildings.cpp`, `core/src/settlement_jobs.cpp` (`nearest_store`), `core/src/settlement.cpp` (`stock_totals` om nødvendig), `game/data/goods.json`, `game/data/buildings.json`, `extension/src/sots_settlement.cpp` (les nye felt: `cost_stone`, `accepts`, `spoil_factor`, `quarry`, `quarry_ticks`), `core/tests/test_sim.cpp`.

**Interfaces:**
- Produces: `Good::Stone = 3`, `kGoodCount = 4`; `BuildingType::cost_stone` (int), `accepts` (`std::vector<Good>`, tom = alle), `spoil_factor` (float, 1), `quarry` (bool), `quarry_ticks` (int); `bool BuildingType::takes(Good g) const`; typene `steinbrudd`, `kornlave`, `stabbur` (indeks 5, 6, 7) i `default_building_types()`; `SettlementParams::grain_spoil_per_day = 0.0005f`, `quarry_min_stone = 0.2f`.

- [ ] **Step 1: Tests** `test_stone_good_and_types` (default_goods()[3] er «stein», weight 3, carry 2; `default_building_types().size() == 8`; kornlave: 5×4, cost_timber 24, cost_stone 12, takes(Grain) && !takes(Stone) && !takes(Timber), spoil_factor 0,2; stabbur spoil_factor 0; lager takes alt) og `test_store_accepts` (mild dal, `make_done` kornlåve nær opphavet og stabbur; `nearest_store(..., Good::Timber, …)` og `Good::Stone` gir aldri kornlåve/stabbur; korn med plass gir nærmeste av dem når den er nærmere enn lageret).
- [ ] **Step 2: Run** — Expected: kompileringsfeil (`Good::Stone`).
- [ ] **Step 3: Implement**; `nearest_store` hopper over lagre der `!t.takes(g)`. JSON-ene får de nye typene (verdier i Global Constraints); extension leser `accepts` som liste av vare-id (ukjent id → feil som for goods.json). Smoke: `get_building_types().size() == 8` (oppdater 5 → 8 i `smoke_test.gd`), `get_stock_totals()` har `stein`.
- [ ] **Step 4: Run** kjerne + røyk — Expected: OK.
- [ ] **Step 5: Commit** `M8: stein som vare, nye byggtyper og lagre som tar bestemte varer`.

### Task 2: Bygging med stein og riving av steinbygg

**Files:** `core/include/sots/settlement.hpp` (`Job::good`, `Building::stone_delivered`, `stone_reserved`), `core/src/settlement_jobs.cpp` (`HaulToSite`, `check_complete`, `release_job`), `core/src/settlement_build.cpp` (riving), `core/tests/test_sim.cpp`.

**Interfaces:**
- Consumes: Task 1.
- Produces: `Job::good` (`Good`, standard `Good::Timber`); `Building::stone_delivered`, `stone_reserved`; tomt ferdig levert når `timber_delivered >= cost_timber && stone_delivered >= cost_stone`.

- [ ] **Step 1: Tests**
  - `test_build_with_stone`: mild dal, start_goods {60,0,900} + stein 20 i lageret (`SettlementParams::start_goods` får fire plasser), plasser kornlåve → ferdig innen 6000 tick, `stone_delivered == 12`, lageret har 8 stein, `books_ok`.
  - `test_build_waits_for_stone`: samme uten stein → etter 6000 tick er kornlåven tomt med `timber_delivered == 24`, `stone_delivered == 0`, `work_done == 0`.
  - `test_demolish_stone_site` (Review Focus 5): halvt levert kornlåve med bærere på vei → riv → `reservation_count()` tilbake til før, levert stein i lageret (eller tapt om fullt), `books_ok`.
  - `test_demolish_stabbur`: ferdig tomt stabbur → riv → +3 stein i nærmeste lager, +5 tømmer på bakken.
- [ ] **Step 2: Run** — Expected: FAIL/kompileringsfeil.
- [ ] **Step 3: Implement** per avklaring 4 og 7: `HaulToSite` velger tømmer om tomta mangler tømmer og et lager har det, ellers stein; antall = `min(carry, mangler)`; levering legger til riktig felt; riving returnerer stein til nærmeste lager (fra byggets midte) som tar stein og har plass, ellers `lost_`, og det som legges i lager regnes som flyttet (ikke produsert) slik at regnskapet holder.
- [ ] **Step 4: Run** — Expected: «Alle M3-tester OK».
- [ ] **Step 5: Commit** `M8: bygg som koster stein`.

### Task 3: Steinbrudd

**Files:** `core/include/sots/settlement.hpp` (`JobKind::Quarry`, `Building::stone_stack`, `stone_stack_reserved`, `quarry_reserved`, `quarry_richness`, `float quarry_stone(int type, int x, int y) const`, `bool quarry_ok(int type, int x, int y) const`), ny `core/src/settlement_quarry.cpp` (`job_quarry`, `job_from_quarry`, `stack_of`), `core/src/settlement.cpp` (plassering: blokker lov for steinbrudd), `core/src/settlement_jobs.cpp` (Clear tar blokker; `assign`-grenen; `HaulFromStack` via `stack_of`), `core/src/settlement_build.cpp` (riving nektes med stein i stakken), `core/CMakeLists.txt`, `extension/SConstruct`, `extension/src/sots_settlement.cpp` (plassgrunn «for lite stein her (N %)», `get_buildings` får `stone_stack`, `quarry_richness`, `stone_delivered`, `stone_cost`), tester.

**Interfaces:**
- Consumes: Task 1–2.
- Produces: `struct StackRef { Good good; int* stack; int* reserved; }; StackRef stack_of(Building& b);` (åker → korn/`grain_stack`/`stack_reserved`, vedskjul → ved/`firewood`/`firewood_reserved_out`, steinbrudd → stein/`stone_stack`/`stone_stack_reserved`); `demolish_block_reason` «Steinbruddet har stein i stakken».

- [ ] **Step 1: Tests**
  - `test_quarry_place`: frø 42-dalen, opphavet; finn en plass innen 60 ruter der `quarry_ok`; `quarry_stone` på en rute uten stein < 0,2 og `can_place` false (avklaring 12: ryker dette, senk `quarry_min_stone` og før ruling).
  - `test_quarry_produces`: frø 42, steinbrudd ferdig (`make_done`) med 4 arbeidere, 3000 tick → stein i lager > 0, `stone_stack <= 30`, `books_ok` hvert 100. tick.
  - `test_quarry_rate`: to steinbrudd med rikhet r1 < r2 (velg plasser) og 2 arbeidere hver i hver sin bosetting med samme frø → produsert stein etter 4000 tick er størst for r2.
  - `test_quarry_full_stack`: ingen lager med plass (lageret fylt med tømmer via start_goods) → stakken stopper på 30, arbeiderne tar annet arbeid (ingen `Quarry`-jobb når full).
  - `test_quarry_store_demolished` (Review Focus 1): bærer med stein, mål-lageret rives (tomt lager) → bæreren bærer videre/leverer til et annet lager; `books_ok`.
  - `test_quarry_clears_boulders`: steinbrudd plassert over en blokk → blokken er borte når bygget er ferdig.
  - `test_demolish_quarry_blocked`: stein i stakken → grunn «Steinbruddet har stein i stakken».
- [ ] **Step 2: Run** — Expected: kompileringsfeil.
- [ ] **Step 3: Implement** per spec «Steinbrudd i drift» og avklaring 1–3, 8–9. Arbeidstid `round(quarry_ticks / max(quarry_min_stone, richness))`, sterk × `strong_factor`.
- [ ] **Step 4: Run** — Expected: OK; M5/M6-ytelse fortsatt < 4 ms.
- [ ] **Step 5: Commit** `M8: steinbrudd`.

### Task 4: Kornsvinn og oversikt

**Files:** `core/include/sots/settlement.hpp` (`Building::spoil_acc`, `grain_spoiled_year_`, `Overview::stone`, `spoiled_year`), `core/src/settlement_needs.cpp` (`spoil_day()` kalt fra `new_day`, oversikt), tester.

**Interfaces:**
- Produces: `void spoil_day();` `Overview::stone`, `Overview::spoiled_year`.

- [ ] **Step 1: Tests**
  - `test_spoil_store`: mild dal, ingen folk som spiser (alle `kill` etter start? nei – bruk `keep_only(s, {})`-hjelperen eller drep alle), 1000 korn i lageret, 100 dager → tapt ≈ 1000·(1−(1−0,0005)^100) ≈ 49 (±3); `overview().spoiled_year` lik tapet; `books_ok`.
  - `test_spoil_storehouses`: samme med kornlåve (≈ 10 ±2) og stabbur (0).
  - `test_spoil_skips_reserved` (Review Focus 2): sett `stock_reserved_out[korn]` lik beholdningen (en spiser på vei) → ingen svinn den dagen.
  - `test_spoil_resets_year`: `spoiled_year` > 0 dag 364 og 0 etter dag 0.
  - Oversikt: `test_overview` får `o.stone == 0` ved start.
  - `test_balance_two_winters` uendret, skal fortsatt holde.
- [ ] **Step 2: Run** — Expected: FAIL.
- [ ] **Step 3: Implement** per spec «Svinn» og avklaring 6.
- [ ] **Step 4: Run** — Expected: OK (ryker balansen: senk `grain_spoil_per_day`, ruling).
- [ ] **Step 5: Commit** `M8: kornsvinn og stein i oversikten`.

### Task 5: Lagring versjon 2 og hash

**Files:** `core/src/settlement_save.cpp`, `core/src/settlement.cpp` (`state_hash`), tester.

- [ ] **Step 1: Tests** `test_save_quarry_roundtrip`: frø 42 med steinbrudd i drift, halvt levert kornlåve og svinnakkumulator > 0 → lagre → last → lik `state_hash`; begge kjørt 2000 tick → lik hash. `test_save_bad_input` utvides: bytes med versjon 1 → feil «annen versjon (1)».
- [ ] **Step 2: Run** — Expected: FAIL (felt mangler).
- [ ] **Step 3: Implement**: `kSaveVersion = 2`, alle nye felt (avklaring 10) lagres og hashes.
- [ ] **Step 4: Run** — Expected: OK.
- [ ] **Step 5: Commit** `M8: lagring versjon 2`.

### Task 6: Godot og dokumentasjon

**Files:** `extension/src/sots_settlement.cpp` (`get_overview` med `stone`, `spoiled_year`; `get_building_types` med `cost_stone`; `get_buildings` med `accepts`, `spoil_factor`), `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, tester, `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`, `docs/designdokument.md` (M8 ferdig).

- [ ] **Step 1: Tests** flyt: byggemenyen har en knapp med «12 stein»; ressurslinja inneholder «Stein: »; `overview_text()` inneholder «Svinn i år»; `get_place_reason_text("steinbrudd", tile uten stein)` begynner med «for lite stein her»; byggpanelet for en kornlåve-tomt viser «Stein: 0/12». Røyk: `get_overview()` har `stone`, `get_building_types()[6]["cost_stone"] == 12`.
- [ ] **Step 2: Run** — Expected: FAIL.
- [ ] **Step 3: Implement**: byggemeny «(5×4, 24 tømmer, 12 stein)», ressurslinje «Tømmer … Ved … Stein: N   Korn …», byggpanel (spec «Godot»), stein tegnes som grå sirkel ved bæreren, `_draw` for steinbrudd (grå grop med blokker), kornlåve og stabbur.
- [ ] **Step 4: Run** røyk og flyt headless + vindu, skjermbilde (midlertidig skript, slettes) — Expected: OK.
- [ ] **Step 5: Docs og Commit** `M8: stein og lagerbygg i Godot og dokumentasjon`.
