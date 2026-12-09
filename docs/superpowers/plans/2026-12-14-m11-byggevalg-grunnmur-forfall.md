# M11 – Byggevalg, grunnmur og forfall Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Spilleren velger størrelse og grunnmur for bygg; trebygg forfaller (fort uten grunnmur), arbeidsfolk vedlikeholder med tømmer, og bygg som når null, faller sammen.

**Architecture:** `Building` får eget fotavtrykk (`w`, `h`), `foundation` og `condition`; all kode som brukte typens fotavtrykk, bruker byggets. Kostnad og kapasitet skaleres med arealfaktoren gjennom hjelpere i `Settlement`. Ny fil `core/src/settlement_decay.cpp` har forfall, vedlikeholdsjobben og sammenfall.

**Tech Stack:** C++17 core med egne tester, GDExtension, GDScript (Godot 4.6.2).

**Spec:** `docs/superpowers/specs/2026-12-14-m11-byggevalg-grunnmur-forfall-design.md` (inkl. «Avklaringer etter byggersjekk» 1–8)

## Global Constraints
- Norsk i kommentarer og UI, engelske identifikatorer, LF.
- Deterministisk; id-rekkefølge; alt nytt lagres og hashes.
- `books_ok()` holder i alle tester (vedlikehold = tømmer brukt, sammenfall = tapt).
- Standard (ingen valg) = typens størrelse og ingen grunnmur: samme kostnad og kapasitet som før.
- Avrunding: `std::lround` (halve opp); `⌈w·h/2⌉ = (w·h + 1) / 2`.
- Verdier: størrelsesgrensene i spekens tabell; grunnmur stein `(w·h+1)/2`, arbeid `+5·w·h`; `life_bare_years 4`, `life_founded_years 50`, `decay_warn 0.25f`, `repair_at 0.7f`, `repair_ticks 60`; `restore = 2 / cost_timber(b)`; `kSaveVersion` 5.
- `game/project.godot` committes aldri.

## Review Focus
1. **Sammenfall mens folk har jobber mot bygget** (bærer til lageret, henter fra stakken, reparerer, bor der): alle reservasjoner slippes, ingen vare forsvinner uten å føres som tapt. Test i Task 3 (`test_collapse_with_jobs`).
2. **Reparasjon avbrutt** (bæreren flyttes til en arbeidsplass, bygget rives eller faller): tømmeret leveres tilbake, ingen reservasjon henger igjen. Test i Task 3 (`test_repair_interrupted`).
3. **Lite bygg der typen har mange plasser / stort hus med mye ved**: arbeidsplasser og vedforbruk følger byggets størrelse. Test i Task 1 (`test_size_scaling`, `test_house_burn_scales`).
4. **Snudd hesje og snudd fjøs**: henging, tilgang og tegning virker med byggets egne mål. Test i Task 1 (`test_turned_rack_hang`).
5. **To vintre med forfall** (M7-balansen): bygda klarer seg fortsatt. Eksisterende `test_balance_two_winters` i Task 3.

---

### Task 1: Størrelse per bygg

**Files:** `core/include/sots/buildings.hpp` (`min_w, max_w, min_h, max_h`; `Building::w, h`), `core/src/buildings.cpp` (grensene), `core/include/sots/settlement.hpp`, `core/src/settlement.cpp` (place, can_place, commands, store_capacity), alle `core/src/settlement_*.cpp` som bruker `t.w`/`t.h` for et bygg, `core/src/pathfinding.cpp` om nødvendig, `game/data/buildings.json`, `extension/src/sots_settlement.cpp` (lese grensene; byggets `w`/`h` i `get_buildings`); tests.

**Interfaces – Produces:**
- `bool BuildingType::size_ok(int w, int h) const` (snudd også lov); `float Settlement::area_factor(const Building&) const`; `int Settlement::scaled(const Building&, int base) const` (`base > 0 ? max(1, lround(base·f)) : 0`).
- `int slots_of(const Building&) const`, `beds_of`, `cows_capacity_of`, `hay_capacity_of`, `stack_capacity_of`, `firewood_capacity_of`, `timber_capacity_of` (alle `scaled`, unntatt steinbruddets stakk som er fast).
- `void command_place(int type, int x, int y, int w = -1, int h = -1, bool foundation = false)`; `bool can_place(int type, int x, int y, int w = -1, int h = -1) const`; `bool field_ok(int type, int x, int y, int w, int h) const`. `Command` får feltene `d, e, f`.
- Brennved per hus: `burn_per_cold × area_factor(b)`.

- [ ] **Step 1: Failing tests**
  - `test_size_rules`: lager 4–10, tommerhus 3–6×3–5, hesje 1×2–8; `size_ok` for 4×1 hesje (snudd) sann, 2×2 hesje usann; `can_place(type, x, y, 11, 6)` for lager usann; tommerhogst bare 2×2.
  - `test_size_scaling`: lager 8×8 kapasitet 2560; hus 4×4: senger 14, ved 36, tømmer 36, arbeid 1067; åker 12×12: 144 ruter, 9 plasser, stakk 450; fjøs 3×3: 5 kyr, høy 45, ost 15, tømmer 15; hesje 1×8 plass 80. Standardstørrelse gir alle dagens tall.
  - `test_default_size_unchanged`: `command_place(type, x, y)` gir `b.w == t.w`, `b.h == t.h`, samme kostnad.
  - `test_turned_rack_hang` (Review Focus 4): slåtteng + hesje 4×1: gras henges på den (`hay > 0`), `books_ok()`.
  - `test_house_burn_scales` (Review Focus 3): to hus, 3×3 og 6×3, samme husholdningsstørrelse, kulde: 6×3 brenner dobbelt så mye ved over 20 vinterdager (±1).
  - `test_workers_clamped`: `command_set_workers` på en 4×4-åker (plasser 1) gir høyst 1 arbeider.
- [ ] **Step 2: Run** `cmake --build core/build -j && timeout 900 ./core/build/sots_sim_tests.exe` → kompileringsfeil/FEIL.
- [ ] **Step 3: Implement** per spek «Størrelse» og avklaring 3, 6, 7, 8. Felter sendes gjennom `Command{Place, type, x, y, w, h, foundation}`.
- [ ] **Step 4: Run** → `Alle M3-tester OK`; bygg extension og røyktest → `RØYKTEST OK`.
- [ ] **Step 5: Commit** «M11: størrelse per bygg».

### Task 2: Grunnmur

**Files:** `buildings.hpp` (`Building::foundation`; `BuildingType::foundation_ok()`), `settlement.hpp/.cpp` (place, `cost_timber(b)`, `cost_stone(b)`, `work_of(b)`, `BuildCost build_cost(type, w, h, foundation)`), `settlement_jobs.cpp` (tomtene bruker byggets kostnad), `settlement_build.cpp` (riving etter avklaring 2); tests.

**Interfaces – Produces:** `struct BuildCost { int timber, stone, work; }`; `int cost_timber(const Building&) const`, `int cost_stone(const Building&) const` (inkl. grunnmur), `int work_of(const Building&) const`; `bool BuildingType::foundation_ok() const`.

- [ ] **Step 1: Failing tests**
  - `test_foundation_cost`: hus 3×3 med grunnmur: stein 5, arbeid 645, tømmer 20; hus uten: stein 0; `foundation_ok` sann for tommerhus, vedskjul, tommerhogst, steinbrudd, fjøs, usann for lager, aker, slatteng, hesje, kornlave, stabbur; kornlåve har `foundation == true` uten ekstra stein (12).
  - `test_foundation_waits_for_stone`: hus med grunnmur blir ikke ferdig uten stein i lager; med stein blir det ferdig og `stone_delivered == 5`.
  - `test_foundation_ignored`: `command_place(aker, …, foundation = true)` gir `foundation == false`.
  - `test_demolish_refund_scaled`: ferdig hus 6×3 (tømmer 40) rives: 20 tømmer på bakken; med grunnmur (stein 9) kommer 4 stein tilbake til lager.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement** per spek «Grunnmur» og avklaring 2, 4.
- [ ] **Step 4: Run** → `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M11: grunnmur».

### Task 3: Forfall, vedlikehold og sammenfall

**Files:** create `core/src/settlement_decay.cpp` (CMakeLists, SConstruct); `settlement.hpp` (`Building::condition, repairing, repair_reserved, decay_warned`; `JobKind::Repair`; `EventKind::BuildingDecaying = 10`, `BuildingCollapsed = 11`; params), `settlement_needs.cpp` (new_day), `settlement_jobs.cpp` (labourer-lista, arrive, release, failed, finish_work), `settlement_build.cpp` (felles kode for riving/sammenfall, refusjon × tilstand), `settlement_farm.cpp` (`complete` setter `condition = 1`); tests.

**Interfaces – Produces:** `void decay_day()`; `bool job_repair(int id)`; `void collapse(int id)`; `float restore_of(const Building&) const`; `void debug_set_condition(int b, float c)` (test).

- [ ] **Step 1: Failing tests**
  - `test_decay_rates`: hus uten grunnmur etter 365 dager: tilstand 0,75 (±0,005); med grunnmur 0,98 (±0,001); lager med `cost_timber 0` og åker: 1,0.
  - `test_decay_warning`: tilstand satt til 0,2505 → neste dag `BuildingDecaying` én gang; ikke igjen neste dag.
  - `test_repair`: hus (tømmer 20) satt til 0,5, ingen andre jobber: repareres til 1,0; `consumed(Timber)` øker med 5; `repairing` usann etterpå; `books_ok()`.
  - `test_repair_interrupted` (Review Focus 2): reparatøren får en arbeidsplass i steg 1: tømmeret hun bærer, havner i lager; `repair_reserved == 0`; bygget repareres senere av en annen.
  - `test_collapse`: lager med korn og fjøs med kyr og høy, tilstand 0,0001 → neste dag: `state == Removed`, korn og høy ført som tapt, kyr løse, `BuildingCollapsed`, `books_ok()`; hus faller: husholdningen husløs.
  - `test_collapse_with_jobs` (Review Focus 1): lager faller mens noen bærer til det og noen henter fra det: ingen reservasjon igjen (`stock_reserved_in` hos andre lager riktig), bærerne leverer andre steder, `books_ok()`.
  - `test_demolish_refund_condition`: hus 3×3 på tilstand 0,5 rives: 5 tømmer tilbake.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement** per spek «Forfall», «Vedlikehold», «Sammenfall» og avklaring 1, 5. `job_repair` etter «bygge» og før «rydde tomt».
- [ ] **Step 4: Run** → `Alle M3-tester OK` (inkl. `test_balance_two_winters`).
- [ ] **Step 5: Commit** «M11: forfall, vedlikehold og sammenfall».

### Task 4: Lagring versjon 5 og oversikt

**Files:** `settlement_save.cpp`, `settlement.cpp` (state_hash), `settlement_needs.cpp` + `settlement.hpp` (`Overview::worn`); tests.

- [ ] **Step 1: Failing tests** `test_save_m11_roundtrip`: bygg i ulike størrelser, med og uten grunnmur, en reparasjon i gang og en byggetomt med grunnmur; lagre → last (samme parametre) → hash og bytes like, 2000 tick → hash lik; versjon 4 avvises «annen versjon (4)». `test_overview_m11`: `worn` = ferdige bygg med tilstand under 0,5.
- [ ] **Step 2: Run** → FEIL.
- [ ] **Step 3: Implement**.
- [ ] **Step 4: Run** → `Alle M3-tester OK`.
- [ ] **Step 5: Commit** «M11: lagringsformat versjon 5».

### Task 5: Godot og dokumentasjon

**Files:** `extension/src/sots_settlement.{h,cpp}`, `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, `game/tests/{smoke_test,settlement_flow_test}.gd`, docs.

- [ ] **Step 1: Failing script tests**: smoke – `get_build_cost("tommerhus", 4, 4, true)` = `{timber 36, stone 8, work 1147}`; type har `min_w`/`max_w`/`foundation_ok`; bygg har `foundation`, `condition`, `repairing`; `place_building` med størrelse gir et bygg med de målene; oversikt `worn`. Flow – i plasseringsmodus endrer E/C/R/F størrelse og grunnmur (`placement_size()`, `placement_foundation()`), statuslinja viser «4×3» og «stein»; forhåndsvisningen bruker valgt størrelse; byggpanelet viser «Tilstand: 100 %»; `condition_lines(b)` (statisk) gir «uten grunnmur – råtner» / «grunnmur»; «Bygda» viser «Slitte bygg».
- [ ] **Step 2: Run** → assert.
- [ ] **Step 3: Implement** per spek «Godot».
- [ ] **Step 4: Run** smoke + flow headless og i vindu; skjermbilde med midlertidig skript (slettes) → `RØYKTEST OK`, `FLYTTEST OK`.
- [ ] **Step 5: Docs** STATUS, PORTING, CLAUDE.md, designdokument (M11 ferdig, v0.17). Commit «M11: byggevalg og forfall i Godot og dokumentasjon».
