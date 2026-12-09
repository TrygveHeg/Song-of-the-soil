# M10 – Vær og høyonn Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dagsvær fra seed og nedbør, og høyonn der slått gras henges på hesjer, tørker i uker og bare tas inn etter tørre dager.

**Architecture:** Været er en Markov-kjede med egen `Pcg32` i `Settlement`, trukket først i `new_day`. Slått gras er varen `Grass`; ny byggtype hesje (`hay_rack`) holder gras med en tørrhet. Ny fil `core/src/settlement_weather.cpp` har vær, tørking, råte, vinter-tap og hesjejobbene.

**Tech Stack:** C++17 core med egne tester, GDExtension, GDScript (Godot 4.6.2).

**Spec:** `docs/superpowers/specs/2026-12-13-m10-vaer-og-hoyonn-design.md` (inkl. «Avklaringer etter byggersjekk» 1–10)

## Global Constraints
- Norsk i kommentarer og UI, engelske identifikatorer, LF.
- Deterministisk; været har egen generator (`Pcg32(seed, kWeatherSeq)`), `rng_` røres ikke.
- `books_ok()` holder for alle varer (gras og høy) i alle tester.
- Verdier: `rain_base 0.12f`, `rain_per_precip 0.33f`, `rain_persist 0.5f`, `dry_days 14`, `dry_last_days 3`, `rain_setback 0.035f`, `rot_after 4`, `rot_rate 0.1f`, `ground_rot_rate 0.1f`, `dry_mix_max 0.3f`; hesje 1×4, 2 tømmer, arbeid 40, `hay_capacity` 40; gras vekt 2 bæres 4; tap dag 210; `kSaveVersion` 4.
- `game/project.godot` committes aldri.

## Review Focus
1. **Hesje rives mens gras henger eller noen er på vei med gras:** graset går til annen hesje/slåtteng eller er tapt, aldri i lager. Test i Task 2 (`test_grass_never_stored`).
2. **Regn begynner mens bæreren går for å hente klart høy:** hun tar det hun har reservert; det reserverte råtner ikke. Test i Task 3 (`test_reserved_hay_safe`).
3. **Vinteren kommer midt i henging:** alt gras ute og i hendene er tapt, ingen reservasjon henger igjen. Test i Task 3 (`test_winter_loses_grass`).
4. **Lasting under en regnperiode med halvtørre hesjer:** samme vær og samme forløp etter lasting. Test i Task 4.
5. **Våt dal (Fjordlandet):** høy er fortsatt mulig å berge med nok hesjer. Test i Task 3 (`test_hay_season_42`).

---

### Task 1: Vær

**Files:** Create `core/src/settlement_weather.cpp` (CMakeLists, SConstruct); modify `core/include/sots/settlement.hpp`, `core/src/settlement.cpp` (start, konstruktør), `core/src/settlement_needs.cpp` (new_day); test `core/tests/test_sim.cpp`.

**Interfaces – Produces:** `enum class Weather : uint8_t { Dry = 0, Rain = 1, Snow = 2 }`; `Weather weather() const`; `bool wet() const`; `int dry_streak() const`; `int wet_streak() const`; `float rain_chance(int days_ahead) const` (1–3); `float wetness() const`; `uint64_t rng_state() const` (test); private `void weather_day()`, `Pcg32 weather_rng_`, `Weather weather_`, `int dry_streak_, wet_streak_`, `float wetness_`.

- [ ] **Step 1: Failing tests**
  - `test_weather_share`: testdaler med `precip` 0,2 og 1,0, 3 år: andel våte dager tørr ∈ [0,12; 0,26], våt ∈ [0,38; 0,52], våt − tørr ≥ 0,15; om vinteren er våte dager `Snow`, ellers `Rain`.
  - `test_weather_persist`: over 3 år: P(vått|vått) > P(vått|tørt) + 0,2.
  - `test_weather_forecast`: `rain_chance(1)` = p + r(1−p) når vått, p(1−r) når tørt; `rain_chance(3)` ligger nærmere p enn `rain_chance(1)`.
  - `test_weather_independent`: to løp (mild dal, 1 år, ingen slåtteng), `rain_base = rain_per_precip = 0` mot `rain_base = 1`: `rng_state()` lik, alle personer (død, partner, barn) like.
  - `test_weather_streaks`: `dry_streak()`/`wet_streak()` stemmer med dagene som er trukket.
- [ ] **Step 2: Run** `cmake --build core/build -j && timeout 900 ./core/build/sots_sim_tests.exe` → kompileringsfeil/FEIL.
- [ ] **Step 3: Implement** per spec «Vær»; `wetness_` = snitt `precip` over landruter (ikke hav/innsjø) ved `start`; `weather_day()` først i `new_day`.
- [ ] **Step 4: Run** → `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M10: dagsvær».

### Task 2: Gras og hesjer

**Files:** `goods.hpp`, `buildings.hpp/.cpp`, `settlement.hpp`, `settlement_weather.cpp`, `settlement_farm.cpp` (job_farmer, job_from_field), `settlement_jobs.cpp` (nearest_store, job_deliver, release, failed, arrive), `settlement_quarry.cpp` (stack_of), `settlement_build.cpp`, `game/data/*.json`, `extension/src/sots_settlement.cpp` (kGoodKeys, `hay_rack`); tests.

**Interfaces – Produces:** `Good::Grass = 6`, `kGoodCount = 7`; `BuildingType::hay_rack`; type `hesje` (indeks 10); `Building::hay_reserved_out, dryness, rot_acc, rot_reported`; `JobKind::HangHay`; `int rack_for(float mx, float my, int n) const` (hesje å henge på, -1); `bool job_hang(int id, Building& meadow)` (slåttekar); harvest på slåtteng gir `Grass`.

- [ ] **Step 1: Failing tests**
  - `test_rack_type`: varer 7, gras {"gras","Gras",2,4}; typer 11, hesje 1×4, 2 tømmer, arbeid 40, `hay_rack`, `hay_capacity` 40, ikke gåbar; `nearest_store(…, Grass, …) == -1`.
  - `test_hang_grass`: slåtteng (4 arbeidere) + 2 hesjer: etter dag 80 + 10: `produced(Grass) > 0`, gras på hesjer > 0, `stock_totals()[Grass] == 0`, `stock_totals()[Hay] == 0`; første hesje fylles før den andre får gras.
  - `test_grass_never_stored` (Review Focus 1): hesje rives mens en bærer gras til den: graset havner på den andre hesja eller i slåttengstakken; `goods_in_world(Grass)` uendret, lager har 0 gras; uten hesjer og slåtteng er graset tapt.
  - `test_rack_mix`: ei hesje med tørrhet 0,5 får ikke nytt gras; ei med 0,2 får, og tørrheten blir vektet snitt.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement** per avklaring 1, 3, 6, 10. Slåttekar: 1. henge fra egen stakk, 2. slå. `job_from_field` for slåtteng → `HangHay`. `job_deliver` for gras → hesje / slåtteng / tapt. Test-hjelper `debug_set_rack(int b, int grass, float dryness)` (gras føres som produsert).
- [ ] **Step 4: Run** → `Alle M3-tester OK`. Smoke (11 typer, `gras` i totals) etter extension-bygg → `RØYKTEST OK`.
- [ ] **Step 5: Commit** «M10: gras og hesjer».

### Task 3: Tørking, inn, råte og vinter

**Files:** `settlement_weather.cpp` (`hay_day()`), `settlement_barn.cpp` (job_barn kilder), `settlement_jobs.cpp` (FetchHay/HaulFromStack fra hesje: gras → høy, labourer-liste), `settlement_needs.cpp` (new_day), `core/include/sots/settlement.hpp` (EventKind `HayRotted = 8`, `HayLost = 9`), tests; `debug_set_weather(Weather)` for tester (styrer neste dags vær via en kø `forced_weather_`).

**Interfaces – Produces:** `bool hay_ready(const Building&) const`; `bool job_from_rack(int id)`.

- [ ] **Step 1: Failing tests**
  - `test_drying`: hesje med 40 gras tørrhet 0, tvunget tørt vær: dag 13 ikke klar, dag 14 tørrhet 1 og klar (streak ≥ 3); én våt dag → ikke klar før 3 nye tørre; våt dag trekker 0,035.
  - `test_hay_in`: klar hesje + lager: høyet bæres inn, `consumed(Grass)` og `produced(Hay)` øker likt, hesja tom; fjøset henter fra klar hesje, ikke fra uklar.
  - `test_reserved_hay_safe` (Review Focus 2): reservert høy råtner ikke i en regnperiode.
  - `test_rot`: 8 våte dager på rad: hesje mister ≈ 10 % per dag fra 5. dag; stakk på bakken fra 1. dag; hendelser `HayRotted` én per bygg.
  - `test_winter_loses_grass` (Review Focus 3): dag 210 med gras på hesje, i stakk og i hendene: alt tapt, ingen `HangHay`-jobb igjen, reservasjoner 0, `books_ok()`.
  - `test_hay_season_42` (Review Focus 5): frø 42, to slåttenger (4 arbeidere hver), fire hesjer, ett år: høy i lager ≥ 60 % av `produced(Grass)`; skriver ut andel og våte dager.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement** per spec «Hesje» og avklaring 4, 5, 7, 8.
- [ ] **Step 4: Run** → `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M10: tørking, inn i løa, råte og vintertap».

### Task 4: Lagring versjon 4 og oversikt

**Files:** `settlement_save.cpp`, `settlement.cpp` (state_hash), `settlement_needs.cpp` (overview), `settlement.hpp` (Overview `hay_drying`); tests.

- [ ] **Step 1: Failing tests** `test_save_weather_roundtrip` (Review Focus 4): mild dal, slåtteng, hesjer, kjør til en våt dag med halvtørre hesjer; lagre → last (samme parametre) → hash lik, 2000 tick → hash lik, `weather()` og `rain_chance` like; versjon 3 avvises «annen versjon (3)». `test_overview_m10`: `hay_drying` = gras i verden, `hay` = høy.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement**.
- [ ] **Step 4: Run** → `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M10: lagringsformat versjon 4».

### Task 5: Godot og dokumentasjon

**Files:** `extension/src/sots_settlement.{h,cpp}`, `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, `game/tests/{smoke_test,settlement_flow_test}.gd`, docs.

- [ ] **Step 1: Failing script tests**: smoke – `get_weather()` har `weather`, `dry_streak`, `rain_chance` (3 tall i [0,1]); type 10 `hay_rack`; oversikt `hay_drying`. Flow – klokkelinja inneholder «Varsel:»; menyen har «Hesje (1×4, 2 tømmer)»; hesjepanel på tomt viser «Gras: 0/40»; `rack_lines(b, ready)` (statisk) gir «Kan tas inn: ja» / «nei».
- [ ] **Step 2: Run** → assert.
- [ ] **Step 3: Implement** per spec «Godot».
- [ ] **Step 4: Run** smoke + flow headless og i vindu; skjermbilde med midlertidig skript (slettes) → `RØYKTEST OK`, `FLYTTEST OK`.
- [ ] **Step 5: Docs** STATUS, PORTING, CLAUDE.md, designdokument (M10 ferdig, v0.16). Commit «M10: vær og høyonn i Godot og dokumentasjon».
