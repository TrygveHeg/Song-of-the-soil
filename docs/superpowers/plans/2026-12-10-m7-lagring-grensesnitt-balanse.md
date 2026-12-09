# M7 – Lagring, grensesnitt og balanse Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Bygda kan lagres og lastes (også autolagres), spillet har hovedmeny og pausemeny, bygg kan rives, spilleren ser om maten og veden holder, og balansen gjør det mulig å vinne en vinter og tape den neste.

**Architecture:** Binær lagring i C++ (`serialize.hpp` + `settlement_save.cpp`), riving og oversikt i kjernen, tynne bindinger i extension, menyer og paneler i GDScript. Godot lagrer én zstd-komprimert fil per lagring med seed, dalrute og bosettingens bytes.

**Tech Stack:** C++17, CMake/ctest, SCons GDExtension, Godot 4.6.2 GDScript.

**Spec:** `docs/superpowers/specs/2026-12-10-m7-lagring-grensesnitt-balanse-design.md`

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF-linjeslutt.
- All simulering i `core/`, deterministisk, én tråd, < 4 ms maks per tick.
- `books_ok()` holder hvert tick, også gjennom riving, lagring og lasting.
- Lagringsformat: «SOTS» + `uint32 version = 1`, små-endian; feil fil gir feilmelding, aldri krasj.
- Godot-tester trenger `timeout`; `game/project.godot` holdes utenfor commits bortsett fra `run/main_scene`-endringen i Task 5 (commit bare den linjen hvis mulig, ellers hele fila og noter det).

## Review Focus
1. **Lagring rett etter en fødsel, et bryllup eller midt i et veisøk:** lastet spill har like mange personer, husholdninger og hus-tildelinger; den som søkte vei får sti. Test i Task 2.
2. **Riving av et bygg noen er på vei til (levering, bygging, ved, spising):** ingen reservasjon lekker; regnskapet holder. Test i Task 3.
3. **Riving av et hus i vinterkulden:** husholdningen fryser ikke i hjel umiddelbart; får neste ledige hus. Test i Task 3.
4. **Lasting av lagring fra annen versjon / avkuttet fil:** Godot viser melding og blir i menyen. Test i Task 2 (kjerne) og Task 5 (Godot).
5. **Oversikt når ingen spiser (alle døde) eller ingen hus:** ingen deling på null; «–» i stedet for uendelig. Test i Task 4.

---

## Filstruktur
| Fil | Ansvar |
|---|---|
| `core/include/sots/serialize.hpp` (ny) | `ByteWriter`, `ByteReader` |
| `core/src/settlement_save.cpp` (ny) | `Settlement::save`, `Settlement::load` |
| `core/src/settlement_build.cpp` (ny) eller `settlement_jobs.cpp` | `demolish`, `demolish_block_reason` |
| `core/src/settlement_needs.cpp` | `overview`, `grain_per_day`, `firewood_per_day` |
| `core/src/people.cpp` | retting av `generate_founders` |
| `extension/src/sots_settlement.{h,cpp}` | `save_state`, `load_state`, `demolish`, `get_demolish_reason`, `get_overview` |
| `game/scenes/main_menu.tscn`, `game/scripts/main_menu.gd` (nye) | hovedmeny |
| `game/scripts/save_game.gd` (ny) | filer i `user://saves/` |
| `game/scripts/map_view.gd`, `valley_view.gd`, `valley_view.tscn` | lasting, pausemeny, autolagring, riv, oversikt |

---

### Task 1: Grunnleggere uten heng

**Files:** Modify `core/src/people.cpp`; Test `core/tests/test_sim.cpp`; Modify `docs/PORTING.md` (M3 #7 avkrysset).

**Interfaces:** Produces: `generate_founders` virker for 1–200 personer.

- [ ] **Step 1: Test** `test_many_founders`: for count i {100, 120, 200} og seed 1–5: `generate_founders(d, count, 0, rng).people.size() == count`, alle i en husholdning, barn har foreldre i samme husholdning. Kjør med `timeout 60`.
- [ ] **Step 2: Run** — Expected: henger (exit 124) eller feiler.
- [ ] **Step 3: Implement**: etter at alle typer er gjort om til familier, legg til nye familiehusholdninger (`types.push_back(Family)`) til `count - base_size() <= kMaxKids * families()`.
- [ ] **Step 4: Run** hele suiten — Expected: «Alle M3-tester OK».
- [ ] **Step 5: Commit** `M7: grunnleggere uten heng ved mange personer`.

### Task 2: Lagring og lasting i kjernen

**Files:** Create `core/include/sots/serialize.hpp`, `core/src/settlement_save.cpp` (legg i CMakeLists og SConstruct); Modify `core/include/sots/settlement.hpp`; Test `core/tests/test_sim.cpp`.

**Interfaces:**
- Produces:
  - `class ByteWriter { void u8(uint8_t); void i32(int32_t); void i64(int64_t); void u64(uint64_t); void f32(float); void str(const std::string&); template<class T> void pod_vec(const std::vector<T>&); std::vector<uint8_t> take(); }`
  - `class ByteReader { ByteReader(const uint8_t*, size_t); bool ok() const; uint8_t u8(); int32_t i32(); int64_t i64(); uint64_t u64(); float f32(); std::string str(); template<class T> std::vector<T> pod_vec(); }` — ved for kort data settes `ok = false` og verdier blir 0/tomme; lengder over gjenværende bytes gir `ok = false`.
  - `Pcg32::state() const -> std::pair<uint64_t,uint64_t>` og `Pcg32::set_state(uint64_t state, uint64_t inc)`.
  - `std::vector<uint8_t> Settlement::save() const;`
  - `static std::unique_ptr<Settlement> Settlement::load(std::shared_ptr<const Valley> v, const PeopleData& data, std::vector<BuildingType> types, const SettlementParams& p, const uint8_t* bytes, size_t n, std::string* error);` — returnerer nullptr og setter `*error` («ikke en lagringsfil», «annen versjon (N)», «filen er ødelagt») ved feil; sjekker også at dalens størrelse og antall byggtyper stemmer.
  - `inline constexpr uint32_t kSaveVersion = 1;`
- Lagres (fast rekkefølge): se spec «Lagring (kjernen)». `active_search_` lagres ikke: er den ≥ 0 ved lagring, skrives den først i stikøen.

- [ ] **Step 1: Tests**
  - `test_save_roundtrip`: bosetting med `m5_commands` (bygg og åker) og standardparams, kjør til dag 120 (gravide og bærende finnes); `auto bytes = s.save()`; `load(...)` → ikke null; `state_hash()` lik; `people().size()`, `buildings().size()`, `households().size()` like; `books_ok()`.
  - `test_save_continue`: last samme bytes to ganger, kjør begge 2000 tick → lik `state_hash` hvert 100. tick.
  - `test_save_bad_input`: `load` med 0 bytes, «XXXX…», versjon 2 (endre byte 4) og bytes avkuttet ved halvparten → nullptr og ikke-tom feilmelding.
  - `test_save_mid_search`: lagre straks etter `command_all_go` (søk pågår), last, kjør 300 tick → alle har sti eller er framme (ingen står fast i WaitingForPath).
- [ ] **Step 2: Run** — Expected: kompileringsfeil.
- [ ] **Step 3: Implement.** `Building`, `Person`, `Household`, `Agent`, `Job`, `Needs`, `Event`, `Command` skrives felt for felt (ikke `memcpy` av structs med vektorer). Rutenett som `pod_vec` av `.d` med `w,h`.
- [ ] **Step 4: Run** — Expected: alle tester OK.
- [ ] **Step 5: Commit** `M7: lagring og lasting i kjernen`.

### Task 3: Rive bygg

**Files:** Modify `core/include/sots/buildings.hpp` (`BuildingState::Removed`), `core/include/sots/settlement.hpp`, `core/src/settlement.cpp` (`apply_command`, kommando `Demolish`), `core/src/settlement_jobs.cpp` eller ny `settlement_build.cpp`; Test.

**Interfaces:**
- Produces: `void command_demolish(int id);`, `std::string demolish_block_reason(int id) const;` (tom = kan rives; også «Finnes ikke» for ugyldig/revet id), privat `void demolish(int id)`.
- Riving: (1) agenter med `job.building == id || job.dest_building == id` → `release_job`, `drop_carry` bare for tømmer (annet beholdes og leveres senere), idle; (2) arbeidsplass fjernet for `workers`; (3) hus: `household = -1` → husholdningen får neste ledige hus via eksisterende `assign_house` på andre ledige hus; (4) fotavtrykk: `occupied_ = -1`, `cost_` = terrengkost (samme funksjon som ved start, med objekter), `regions_` = regionen til en framkommelig nabo (den bygget sto i); (5) tømmer på bakken ved fotavtrykkets midtpunkt (`ground_`): tomt → `timber_delivered`; ferdig → `cost_timber / 2`; regnskapet justeres slik at `books_ok()` holder; (6) `state = Removed`.
- Alle løkker over bygg som ikke allerede sjekker `state == Done/Site` må hoppe over `Removed` (gjennomgå `buildings_`-løkker).

- [ ] **Step 1: Tests**
  - `test_demolish_site`: tomt med 6 levert tømmer → `command_demolish`, `step` → `Removed`, 6 tømmer på bakken innen fotavtrykk/nabo, `books_ok()`, ruta framkommelig (`passable`) og plasserbar igjen.
  - `test_demolish_house`: ferdig hus med husholdning → husholdning husløs (`house_of == -1`), 10 tømmer på bakken; med et annet ledig hus → husholdningen flytter dit.
  - `test_demolish_blocked`: lager med korn → grunn «Tøm lageret først»; åker med korn i stakken → grunn; vedskjul med ved → grunn; `command_demolish` gjør ingenting.
  - `test_demolish_busy`: riv en tomt mens arbeidsfolk bærer tømmer dit og bygger → ingen jobb peker på bygget etterpå, `reservation_count()` som før minus byggets, `books_ok()` hver tick i 500 tick.
  - `test_demolish_winter_house`: riv et hus dag 220 med ett annet ledig hus → husholdningen får det, ingen død innen 3 dager.
- [ ] **Step 2: Run** — Expected: kompileringsfeil.
- [ ] **Step 3: Implement.** `state_hash` tar med `state`.
- [ ] **Step 4: Run** — Expected: OK.
- [ ] **Step 5: Commit** `M7: rive bygg og avbryte tomter`.

### Task 4: Oversikt og balanse

**Files:** Modify `core/include/sots/settlement.hpp`, `core/src/settlement_needs.cpp`, `core/src/settlement_family.cpp` (tellere per år); Test.

**Interfaces:**
- Produces:
  - `struct Overview { int adults = 0, children = 0, elders = 0, houses = 0, beds = 0, beds_used = 0, homeless = 0; int grain = 0, firewood = 0; float grain_per_day = 0, firewood_per_day = 0; float food_days = -1, firewood_days = -1; int births_year = 0, deaths_year = 0; };` (`*_days = -1` når forbruket er 0).
  - `Overview overview() const;` `float grain_per_day() const;` `float firewood_per_day(bool winter) const;`
  - Korn per dag = Σ over levende `hunger_rate(id) · ticks_per_day / meal` der `meal` = hvor mye sult ett korn fjerner (les spisekoden). Ved per dag = antall bebodde hus · `burn_per_cold` · (`cold()` om vinteren, ellers `base_cold_`).
  - `int births_year_, deaths_year_` nullstilles dag 0; økes i `give_birth` og `kill`.

- [ ] **Step 1: Tests**
  - `test_overview`: start (50 personer, 900 korn) → `adults + children + elders == 50`, `grain == 900`, `food_days ≈ 900 / grain_per_day` (±1), `houses == 0`, `homeless == households`; alle drept → `grain_per_day == 0` og `food_days == -1`.
  - `test_balance_two_winters`: strategi A (2 åkrer à 4, vedskjul à 2, tømmerhogst à 2, 12 hus plassert tick 1500) → ≥ 90 % av de opprinnelige 50 lever etter 2 år; strategi B (som A uten åkrer) → ≥ 90 % etter dag 364 i år 1 og < 50 % ved slutten av år 2. Skriv begge forløp.
- [ ] **Step 2: Run** — Expected: kompileringsfeil; deretter balansen: juster params (rulings) til den holder.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** hele suiten — Expected: OK.
- [ ] **Step 5: Commit** `M7: bygdeoversikt og balanse over to vintre`.

### Task 5: Lagring, hovedmeny og pausemeny i Godot

**Files:** extension (`save_state() -> PackedByteArray`, `load_state(valley, data, bytes) -> bool`, `get_load_error() -> String`), `game/scripts/save_game.gd`, `game/scenes/main_menu.tscn`, `game/scripts/main_menu.gd`, `game/scripts/map_view.gd`, `game/scripts/valley_view.gd`, `game/scenes/valley_view.tscn`, `game/project.godot` (`run/main_scene`), tester.

**Interfaces:**
- `SaveGame` (class_name, statiske funksjoner): `save(path: String, info: Dictionary) -> Error`, `list() -> Array[Dictionary]` (`{path, name, saved_at, tick}` nyeste først), `read(path) -> Dictionary` (tom ved feil), `DIR := "user://saves/"`, `AUTOSAVE := "autolagring.sots"`.
- `map_view.gd`: `open_saved(info: Dictionary) -> bool` (genererer kontinent med seed/valg, åpner dalen, laster bosettingen); `world_seed`, `world_options` husket fra siste generering.
- `valley_view.gd`: `save_now(path := "") -> String` (returnerer filsti), `show_pause_menu(on: bool)`, `load_settlement(bytes) -> bool`, signal `to_main_menu`.
- `main_menu.gd`: knapper; `start_new()`, `continue_latest()`, `show_load_list()`.

- [ ] **Step 1: Tests** i `settlement_flow_test.gd`: lagre (`save_now`) → fil finnes; `SaveGame.read` gir `settlement`-bytes; ny dalvisning med `load_settlement` → samme tick og `get_person_count()`; `show_pause_menu(true)` → `UI/Pause` synlig og speed 0; ødelagt fil → `SaveGame.read` tom / `load_settlement` false. I `smoke_test.gd`: `save_state()` ikke tom, `load_state` med de bytene → true og lik `get_tick()`.
- [ ] **Step 2: Run** — Expected: FAIL.
- [ ] **Step 3: Implement**; Esc i dalen åpner pausemenyen (i stedet for å lukke); «Tilbake til kontinentet» og «Hovedmeny» spør med `ConfirmationDialog` hvis tick har endret seg siden siste lagring; autolagring dag 0 fra år 2.
- [ ] **Step 4: Run** røyk og flyt (headless + vindu) — Expected: OK.
- [ ] **Step 5: Commit** `M7: lagring, hovedmeny og pausemeny i Godot`.

### Task 6: Riv-knapp, bygdeoversikt og dokumentasjon

**Files:** extension (`demolish(id)`, `get_demolish_reason(id)`, `get_overview() -> Dictionary`), `valley_view.gd/.tscn`, tester, `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`.

**Interfaces:** `get_overview()` gir nøklene fra `Overview`. `valley_view.gd`: `show_overview(on)`, `overview_text() -> String`, knapp «Riv» i byggpanelet (`UI/Building/VBox/Demolish`).

- [ ] **Step 1: Tests** i flyttesten: `show_overview(true)` → `UI/Overview` synlig, tekst inneholder «Mat» og «dager»; riv en tomt via knappen (`_on_demolish`) → bygget får state «revet» etter et `step`. Røyktest: `get_overview()` har `food_days`.
- [ ] **Step 2: Run** — Expected: FAIL.
- [ ] **Step 3: Implement**; ressurslinja: «Korn: N (D dager)», «Ved: N (D dager)»; revne bygg tegnes ikke.
- [ ] **Step 4: Run** røyk og flyt (headless + vindu) og skjermbilde av oversikt/pausemeny med et midlertidig skript (slettes) — Expected: OK.
- [ ] **Step 5: Docs** (M7-avsnitt, gjenstår, API) og **Commit** `M7: riv-knapp, bygdeoversikt og dokumentasjon`.
