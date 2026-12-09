# M6 – Familier og arv Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Nybyggerne gifter seg, får barn som arver gener, eldes og dør av alderdom; egenskaper kommer fra gener og får virkning; Godot viser gener og slektstre.

**Architecture:** Alt i `core/` (C++17). Ny fil `core/src/settlement_family.cpp` for partnere, graviditet, fødsel, arv og alderdom. `Settlement::add_person` lar alle per-person-vektorer vokse sammen. Daglige trekk i `new_day()` i fast rekkefølge; fødsler i `step()`. Extension og GDScript viser tilstanden.

**Tech Stack:** C++17, CMake/ctest, SCons GDExtension, Godot 4.6.2 GDScript.

**Spec:** `docs/superpowers/specs/2026-12-09-m6-familier-og-arv-design.md`

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF-linjeslutt.
- All simulering i `core/`, deterministisk med bosettingens `Pcg32 rng_`, id-rekkefølge, én tråd.
- Ytelse: < 4 ms maks per tick (ytelsestest med ≥ 150 personer).
- `kTicksPerLifeYear = 6000` (4 leveår per spillår); `kTicksPerYear = 24000` gjelder kalenderen.
- Regnskapet `books_ok()` og reservasjoner må holde hvert tick gjennom fødsel, flytting og død.
- Person-id = indeks i `people()`, endres aldri; døde blir liggende.
- Godot-tester trenger `timeout` (et skriptfeil henger Godot).

## Review Focus
1. **Mor dør gravid / far dør under svangerskapet:** ingen person fødes etter mors død; barnet fødes med farens patronym selv om far er død. Test i Task 2.
2. **Flytting midt i en jobb eller med last:** en person som bytter husholdning beholder jobb og last; huset hun forlater frigjøres om det blir tomt. Test i Task 3.
3. **Barn blir voksne / voksne blir gamle mens de har arbeidsplass:** en som passerer 60 år mister arbeidsplassen ved neste fordeling; barn får ikke jobb før 15. Test i Task 4.
4. **Fullt hus / ingen hus:** ingen graviditet når levende medlemmer + gravide ≥ `beds`, eller husholdningen mangler hus. Test i Task 2.
5. **Navnelister med ett navn / alle navn brukt av søsken:** fødsel går gjennom (likt navn godtas etter 20 forsøk). Test i Task 2.

---

## Filstruktur
| Fil | Ansvar |
|---|---|
| `core/include/sots/people.hpp` | `kTicksPerLifeYear`, `PeopleData::trait_ids/gene_trait`, nye `Person`-felt, `DeathCause::OldAge`, `inherit_genome`, `traits_from_genome` |
| `core/src/people.cpp` | grunnleggere i leveår, egenskaper fra genom, arv |
| `core/include/sots/settlement.hpp` | nye params, hendelser, API (`life_age`, `pregnant`, `siblings`, `close_kin`, debug-kroker) |
| `core/src/settlement_family.cpp` (ny) | `add_person`, `pair_day`, `pregnancy_day`, `births_tick`, `old_age_day`, `move_to_household` |
| `core/src/settlement_needs.cpp` | egenskapsvirkning på sult/helse, barnefaktor, sult i oppveksten |
| `core/src/settlement_jobs.cpp` / `settlement.cpp` | leveår i `can_work`, sterk/flink i arbeid, `state_hash`, rekkefølge i `step` |
| `core/src/buildings.cpp` | `BuildingType::beds` (tømmerhus 8) |
| `core/tests/test_sim.cpp` | nye tester |
| `extension/src/sots_settlement.{h,cpp}` | gener, graviditet, søsken, `get_family_tree`, hendelsestekster, `beds` |
| `game/data/genes.json`, `game/data/buildings.json` | `trait` per gen, `beds` |
| `game/scripts/valley_view.gd`, `game/scenes/valley_view.tscn` | personpanel, slektstre-panel, barn mindre |

---

### Task 1: Leveår og egenskaper fra gener

**Files:**
- Modify: `core/include/sots/people.hpp`, `core/src/people.cpp`, `core/src/settlement_jobs.cpp` (`can_work`)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Produces:
  - `inline constexpr int64_t kTicksPerLifeYear = 6000;`
  - `PeopleData { std::vector<std::string> trait_ids; std::vector<int> gene_trait; }` (trait-indeks per gen, −1 = ingen); `trait_count` beholdes.
  - `int trait_index(const PeopleData&, const std::string& id)` (−1 hvis ukjent).
  - `bool gene_expressed(const Genome&, int gene)` — begge alleler > 0.
  - `std::vector<int> traits_from_genome(const PeopleData&, const Genome&, Pcg32&)` — genstyrte egenskaper der uttrykt, pluss hver egenskap uten gen med 20 % sjanse; sortert stigende.
  - `Genome inherit_genome(const Genome& mother, const Genome& father, Pcg32&)` — per gen `{mother.genes[g][rng 0/1], father.genes[g][rng 0/1]}`.
  - `Person` nye felt: `int64_t pregnant_until = -1; int pregnancy_father = -1; int64_t childhood_hunger_ticks = 0; bool stunted = false;`
  - `DeathCause::OldAge = 4`.

- [ ] **Step 1: Write the failing tests**
  - `test_people_data()` får `trait_ids = {"sterk","utholdende","flink_med_hendene","noysom","frisk","kortlivet","trassig"}` og `gene_trait = {0, 4, 5, 2, 6}` (styrke, helse, levealder, handlag, gemytt).
  - `test_life_years`: `generate_founders(d, 50, 0, rng)`; alle alder i leveår `(0 - birth_tick) / kTicksPerLifeYear` i [0, 71); minst én ≥ 55.
  - `test_traits_from_genes`: for 2000 tilfeldige genomer: egenskap `gene_trait[g]` finnes i `traits_from_genome` ⇔ `gene_expressed(g)`; andelen med «utholdende» (indeks 1) i [0,15, 0,25].
  - `test_inherit_genome`: mor `{{0,0},{1,1},...}`, far `{{1,1},{0,0},...}` → barnet har ett allel fra hver: `genes[0] == {0,1}`, `genes[1] == {1,0}`.
  - Oppdater `age_years` i testene til `kTicksPerLifeYear`.

- [ ] **Step 2: Run** `cmake --build core/build -j && ./core/build/sots_sim_tests.exe` — Expected: kompileringsfeil (manglende symboler).

- [ ] **Step 3: Implement** i `people.hpp/cpp`; grunnleggere: `birth_tick = now - age*kTicksPerLifeYear - rng.integers(0, kTicksPerLifeYear)` og `traits = traits_from_genome(...)` (erstatter 2–3 tilfeldige). `can_work` og andre aldersregnestykker i kjernen bruker `kTicksPerLifeYear`. `PeopleData` uten `gene_trait` (tom) → ingen genstyrte egenskaper.

- [ ] **Step 4: Run** testene — Expected: «Alle M3-tester OK», exit 0 (balansetesten kan endres av nye egenskaper; den skal fortsatt bestå).

- [ ] **Step 5: Commit** `M6: leveår og egenskaper fra gener`.

### Task 2: Personer som legges til, graviditet og fødsel

**Files:**
- Create: `core/src/settlement_family.cpp` (legg i `core/CMakeLists.txt` og `extension/SConstruct` om filene listes der)
- Modify: `core/include/sots/settlement.hpp`, `core/src/settlement.cpp`, `core/src/buildings.cpp`, `core/src/settlement_needs.cpp` (`kill`)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 1 (`inherit_genome`, `traits_from_genome`, `kTicksPerLifeYear`, nye `Person`-felt).
- Produces:
  - `BuildingType::beds` (int, standard 0; `tommerhus` 8 i `default_building_types()`).
  - `SettlementParams`: `fertility_per_year = 0.35f, fertile_min = 18, fertile_max = 42, pregnancy_life_years = 0.75f, birth_health_min = 0.5f`.
  - `EventKind::Birth = 4` (`a` = mor, `b` = barn), `EventKind::Marriage = 5` (`a` = kvinne, `b` = mann).
  - Public: `int life_age(int id) const` (heltall leveår), `bool pregnant(int id) const`, `std::vector<int> siblings(int id) const` (felles forelder, ikke seg selv, id-rekkefølge), `int beds_free(int household) const` (−1 uten hus; ellers `beds − levende medlemmer − gravide i husholdningen`), `void debug_set_age(int id, double life_years)`.
  - Private: `int add_person(Person p, float x, float y)` — legger til i `founders_.people`, `founders_.households[p.household].members`, `agents_` (posisjon x,y), `needs_` (`{0,1,1}`), `workplace_` (−1); returnerer id. `void pregnancy_day()`, `void births_tick()`, `void give_birth(int mother)`, `std::string child_first_name(int mother, Sex)`.
  - Fødsel: `give_birth` lager barn med `patronym(far)` (far = `pregnancy_father`, også om han er død), `inherit_genome`, `traits_from_genome`, husholdning og posisjon = mors, `birth_tick = tick_`; legger barnet i begge foreldres `children`; hendelse Birth; nullstiller `pregnant_until`.
  - Daglig sannsynlighet: `p_day = 1 − (1 − p_year)^(1 / dager_per_leveår)` der `dager_per_leveår = kTicksPerLifeYear / ticks_per_day()`.

- [ ] **Step 1: Write the failing tests**
  - `test_birth`: bosetting 160×160 med `no_needs_params()`, et ferdig tømmerhus (bruk eksisterende testhjelpere `make_done`), `fertility_per_year = 50` (praktisk talt sikker), en gift kvinne 25 år (`debug_set_age`) i husholdning med huset. Kjør til `pregnant(m)`; kjør `pregnancy_life_years * kTicksPerLifeYear + 10` tick til. CHECK: `people().size()` økte med 1, barnet har `mother == m`, `father == partner`, patronym fra far, `household` = mors, Birth-hendelse, `books_ok()`.
  - `test_no_birth_without_bed`: samme, men husholdningen uten hus → aldri gravid over 2000 tick; med hus og `beds` fylt (sett `beds = 2` i typene, husholdning med 2 levende) → aldri gravid.
  - `test_mother_dies_pregnant`: gravid mor, `kill(m, DeathCause::Hunger)`; kjør forbi termin → antall personer uendret.
  - `test_father_dead_birth`: gravid, far drept → barnet fødes med farens patronym og `father` satt.
  - `test_single_name_list`: `PeopleData` med ett mannsnavn og ett kvinnenavn; tre fødsler i samme familie går gjennom.
  - `test_beds_free`: `beds_free` = −1 uten hus; `8 − levende − gravide` med hus.

- [ ] **Step 2: Run** — Expected: kompileringsfeil.

- [ ] **Step 3: Implement.** `pregnancy_day()` kalles fra `new_day()`; `births_tick()` kalles i `step()` før `update_needs`. Vilkår for graviditet (alle må holde): kvinne, ikke død, ikke gravid, alder i `[fertile_min, fertile_max]`, `partner >= 0` og levende og samme husholdning, `beds_free(household) > 0`, `hunger < eat_at`, `health >= birth_health_min`. `child_first_name`: trekk til navnet ikke er likt et levende søskens fornavn, høyst 20 forsøk. `state_hash` får `pregnant_until`, `pregnancy_father`, antall personer.

- [ ] **Step 4: Run** — Expected: alle tester OK.

- [ ] **Step 5: Commit** `M6: graviditet og fødsel`.

### Task 3: Partnere og flytting

**Files:**
- Modify: `core/src/settlement_family.cpp`, `core/include/sots/settlement.hpp`, `core/src/settlement_farm.cpp` (`vacate_if_empty`, `assign_house`)
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 2 (`add_person`, `life_age`, `siblings`, `EventKind::Marriage`).
- Produces:
  - `SettlementParams`: `pair_per_year = 0.5f, pair_age_min = 18, pair_age_gap = 12`.
  - Public: `bool close_kin(int a, int b) const` (forelder/barn, besteforelder/barnebarn, felles forelder), `bool unmarried(int id) const` (levende og partner < 0 eller død), `void debug_unpair(int id)` (setter partner −1 hos begge).
  - Private: `void pair_day()`, `void marry(int woman, int man)`, `void move_to_household(int person, int household)` (flytter medlemskap; tom husholdning → `vacate_if_empty`).
  - Flytteregel (`marry`): ledig ferdig hus (`housing > 0`, `household < 0`, lavest id) → ny `Household{id = households.size()}`, begge (og kvinnens barn < 15) flytter dit, huset tildeles den nye husholdningen. Ellers: kvinnen flytter til mannens husholdning hvis `house_of(hans) >= 0 || house_of(hennes) < 0`; ellers mannen til hennes. Kvinnens barn < 15 følger henne. `home_x/home_y` for ny husholdning = husets midtpunkt.

- [ ] **Step 1: Write the failing tests**
  - `test_marriage`: to ugifte voksne (25 og 28, debug_unpair) i ulike husholdninger, ingen andre ugifte (`pair_per_year = 1000`); kjør 200 tick → partnere med hverandre, Marriage-hendelse, kvinnen i mannens husholdning (ingen hus finnes).
  - `test_marriage_vacant_house`: som over, med ett ferdig tomt tømmerhus → ny husholdning, huset har den nye husholdningen, begge er medlemmer.
  - `test_no_close_kin`: bror og søster (felles foreldre) som eneste ugifte → aldri gift over 2000 tick; forelder/barn likeså. `close_kin` stemmer for søsken, halvsøsken, besteforelder; ikke for søskenbarn.
  - `test_children_follow_mother`: enke med barn 5 år gifter seg → barnet i samme husholdning som mor; barn 16 år blir igjen.
  - `test_move_keeps_job`: en kvinne med last og Deliver-jobb gifter seg → jobb og last uendret, `books_ok()`.
  - `test_widow_remarries`: partner død → `unmarried` sann, hun kan gifte seg igjen.

- [ ] **Step 2: Run** — Expected: kompileringsfeil.

- [ ] **Step 3: Implement.** `pair_day()` fra `new_day()` etter alderdom og før `pregnancy_day()`: for hver ugift kvinne ≥ `pair_age_min` i id-rekkefølge, trekk med daglig sannsynlighet; kandidat = ugift mann ≥ `pair_age_min`, `|aldersforskjell| ≤ pair_age_gap`, `!close_kin`; minst aldersforskjell (i tick), likt → lavest id. `state_hash` får `partner` og `household` per person.

- [ ] **Step 4: Run** — Expected: alle tester OK.

- [ ] **Step 5: Commit** `M6: partnere og flytting`.

### Task 4: Alderdom og egenskapenes virkning

**Files:**
- Modify: `core/src/settlement_family.cpp`, `core/src/settlement_needs.cpp`, `core/src/settlement_jobs.cpp`, `core/src/settlement.cpp`, `core/include/sots/settlement.hpp`
- Test: `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 1 (`trait_index`), Task 2/3.
- Produces:
  - `SettlementParams`: `old_age_start = 50, old_age_base = 0.01f, old_age_scale = 7.f, short_lived_years = 10, frugal_factor = 0.8f, healthy_factor = 0.75f, strong_factor = 0.8f, handy_every = 4, child_hunger_factor = 0.5f, childhood_hunger_days = 20.f`.
  - Private: `void old_age_day()`; `bool has_trait(int id, int trait) const`; trait-indekser `t_short_, t_frugal_, t_healthy_, t_strong_, t_handy_` slått opp i konstruktøren fra `data_.trait_ids` (−1 om de mangler).
  - Alderdom: for levende ≥ `old_age_start` (kortlivet: alder + `short_lived_years`): `p_year = old_age_base · exp((alder − 50) / old_age_scale)`, kappet til 1, omregnet per dag; død via `kill(id, DeathCause::OldAge)`.
  - Sult: rate × `child_hunger_factor` under `work_age_min`, × `frugal_factor` for nøysom. Helsefall ved sult/kulde × `healthy_factor` for frisk. Barn under 15 med sult ≥ 0,9: `childhood_hunger_ticks++`; når den passerer `childhood_hunger_days · ticks_per_day()`: `stunted = true`, fjern sterk og frisk fra `traits`.
  - Arbeid: sterk → `ticks_left` for Fell og Chop × `strong_factor` (avrundet, minst 1). Flink → ved bygging ekstra `++work_done` når `(tick_ + id) % handy_every == 0`.

- [ ] **Step 1: Write the failing tests**
  - `test_old_age`: 200 personer satt til 80 år (`debug_set_age`) med `no_needs_params()`; kjør 2 leveår → ≥ 150 døde av `OldAge`; 200 satt til 40 år → 0 døde av alderdom.
  - `test_short_lived`: 100 på 65 med kortlivet mot 100 på 65 uten; etter 3 leveår flere døde blant kortlivede.
  - `test_frugal_hunger`: etter 1000 tick er nøysom persons sult ≈ 0,8 × vanlig (±2 %); barn under 15 ≈ 0,5 ×.
  - `test_stunted`: barn 5 år med sterk; hold sult ≥ 0,9 (`debug_set_needs` hvert tick) i 21 dager → `stunted`, sterk borte, genomet uendret.
  - `test_old_lose_work`: person med arbeidsplass satt til 61 år → ved neste fordeling uten arbeidsplass; barn 14 år får aldri jobb.
  - `test_strong_fells_faster`: `ticks_left` ved start av Fell for sterk = round(0,8 × vanlig).

- [ ] **Step 2: Run** — Expected: FAIL/kompileringsfeil.

- [ ] **Step 3: Implement** som i Interfaces. `old_age_day()` først i den daglige rekkefølgen. Sjekk at `assign_workers` fjerner arbeidsplass fra den som ikke lenger `can_work` (legg til om den ikke gjør det). `state_hash` får `childhood_hunger_ticks`, `stunted`, `traits`.

- [ ] **Step 4: Run** — Expected: alle tester OK.

- [ ] **Step 5: Commit** `M6: alderdom og egenskapenes virkning`.

### Task 5: Determinisme, ytelse og vekst over generasjoner

**Files:**
- Test: `core/tests/test_sim.cpp`; Modify ved behov: params-standarder i `settlement.hpp`

**Interfaces:**
- Consumes: Task 1–4.

- [ ] **Step 1: Write the tests**
  - `test_m6_determinism`: to bosettinger med samme seed og kommandoer, 3 spillår med rikelig mat (`start_goods` korn 50 000, ved 5000, 15 hus ferdige via `make_done`) → lik `state_hash` hvert 500. tick; antall personer > 50.
  - `test_m6_growth_performance`: samme oppsett, 10 spillår (eller til ≥ 150 levende): CHECK ≥ 150 levende eller ≥ 100 fødsler; maks tick < 4 ms, snitt < 1 ms; `books_ok()` hver tick; skriv `M6-vekst: …` med fødsler, bryllup, døde av alderdom, levende.
  - `test_generations`: etter 10 spillår finnes minst én levende person med besteforelder blant grunnleggerne (tredje generasjon) eller barnebarn; skriv antall generasjoner.

- [ ] **Step 2: Run** — Expected: PASS; om ikke: juster params (rulings i ledger), ikke testene.

- [ ] **Step 3: Commit** `M6: determinisme, ytelse og vekst`.

### Task 6: Extension, Godot og dokumentasjon

**Files:**
- Modify: `extension/src/sots_settlement.{h,cpp}`, `game/data/genes.json`, `game/data/buildings.json`, `game/scripts/valley_view.gd`, `game/scenes/valley_view.tscn`, `game/tests/smoke_test.gd`, `game/tests/settlement_flow_test.gd`, `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`

**Interfaces:**
- Consumes: Task 1–5.
- Produces (GDScript-API):
  - `start()` leser `trait_ids` fra traits.json (`id`), `gene_trait` fra genes.json (`trait` → indeks), `beds` fra buildings.json.
  - `get_person(id)`: `age` i leveår, `pregnant` (bool), `genes` (Array av `{name, alleles: "Aa", expressed: bool}`), `siblings` (Array av ref), `stunted`; `death_cause` får «alderdom».
  - `get_family_tree(id) -> Dictionary` med nøklene `grandparents, parents, self, partner, siblings, children, grandchildren`, hver Array av `{id, name, dead}` (`self` og `partner` Array med 0–1).
  - `get_ages()` i leveår.
  - `take_events()`: Birth → «%mor fikk en sønn/datter: %barn», Marriage → «%kvinne og %mann har giftet seg», Death OldAge → «%navn døde av alderdom».
  - `valley_view.gd`: `show_family_tree(id)`, `family_tree_text() -> String` (for test); panel `UI/FamilyTree` (PanelContainer med VBox/Rows og VBox/Close).

- [ ] **Step 1: Write the failing Godot asserts**
  - `smoke_test.gd`: `get_person(0)` har nøklene `genes`, `pregnant`, `siblings`; `get_family_tree(0)` har `children` og `parents`.
  - `settlement_flow_test.gd`: velg person 0, `view.show_family_tree(0)` → `UI/FamilyTree` synlig og `family_tree_text()` inneholder personens fornavn; personpanelet inneholder «Gener:».

- [ ] **Step 2: Run** smoke og flow (headless, `timeout 110`/`200`) — Expected: FAIL (ukjente metoder/nøkler).

- [ ] **Step 3: Implement** extension og GDScript: personpanel «Gener: Styrke Aa, …» (uttrykt egenskap i parentes), «Gravid», søsken i familieknappene, knapp «Slektstre» i personpanelet, slektstre-panel med en rad per generasjon (knapper, døde med «†», klikk → `select_person` for levende / vis i panel for døde), barn tegnes med skala `0.5 + 0.5 * min(alder, 15) / 15`.
  - `genes.json`: `trait` per gen (styrke→sterk, helse→frisk, levealder→kortlivet, handlag→flink_med_hendene, gemytt→trassig). `buildings.json`: `"beds": 8` på tommerhus.

- [ ] **Step 4: Run** `scons` (extension), røyktest, flyttest headless og med vindu — Expected: «RØYKTEST OK», «FLYTTEST OK».

- [ ] **Step 5: Docs** — `STATUS.md` (M6-avsnitt, «Gjenstår etter M6»), `PORTING.md` (M6 ✅ med gjenstår-liste), `CLAUDE.md` (filer og API).

- [ ] **Step 6: Commit** `M6: familier, gener og slektstre i Godot` (uten `game/project.godot`).
