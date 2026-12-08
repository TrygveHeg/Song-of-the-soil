# M3 – Nybyggere som går: implementeringsplan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** 50 nybyggere med navn, familie og genom finner vei i dalkartet, i en deterministisk C++-simulering med egen klokke, og trær og steinblokker finnes som enkeltobjekter.

**Architecture:** Ny kode i `core/` (objekter i dalen, kostnadsgrid + A* som kan fortsette over flere tick, personer, `Settlement` med tick). `extension/` får `SotsSettlement` og et objektlag i `SotsValley`. Godot driver klokka fra `_process`, tegner trær med shader og nybyggere med `MultiMeshInstance2D`.

**Tech Stack:** C++17, CMake + ctest (core), SCons + godot-cpp 4.5 (extension), Godot 4.6.2 / GDScript, Python 3 stdlib (plassholdergrafikk).

**Spec:** `docs/superpowers/specs/2026-12-08-m3-nybyggere-design.md` (les den først).

## Global Constraints
- All spill-logikk i `core/`, ingen Godot-typer der. `extension/` oversetter bare. GDScript: visning, UI, input.
- All tilfeldighet med `sots::Pcg32`. Ingen `rand()`, `std::random_device`, `unordered_map`-iterasjon, tråder eller tidsmålte budsjetter i simuleringen.
- Determinisme innenfor samme bygg. Ikke `-ffast-math`/`/fp:fast`. Fast rekkefølge: personer oppdateres i id-rekkefølge; A*-uavgjort brytes på (f, så rute-indeks).
- **Eksisterende dalgenerering skal gi identiske lag som før** (ny RNG for objekter, ikke `generate_valley` sin `rng`).
- `kTicksPerSecond = 20` ved 1×; `kTicksPerYear = 24000`; 365 dager per år.
- Gangfart 4 ruter per spillsekund på kostnad 1 (= 0,2 rute per tick).
- 50 nybyggere i ca. 10–14 husholdninger.
- Ytelse (Release): snitt < 1 ms per tick, **ingen tick > 4 ms**, også rett etter «alle hit».
- Kommentarer og brukertekster på norsk, identifikatorer på engelsk. Filer med LF (`.gitattributes` finnes).
- Bygg: `cmake --build core/build -j && ctest --test-dir core/build`; extension: `cd extension && python -m SCons platform=windows target=template_debug -j8`. Godot: `E:/Godot/Godot_v4.6.2-stable_win64_console.exe`.

## Review Focus
1. **Bosett på vann, stup eller en liten holme:** `start` skal finne nærmeste framkommelige rute (innen 50 ruter) i et område med minst 10 000 ruter, ellers returnere `false` – og UI viser en melding. Test i Task 5.
2. **«Alle hit» mot uframkommelig/utilgjengelig rute (innsjø, steinblokk, annen side av dyp elv):** ingen heng, ingen tick > 4 ms, nybyggerne blir ledige. Test i Task 5.
3. **Dal med lite land (kyst, mye vann):** tilfeldige mål som feiler skal ikke spinne – maks 10 forsøk, så vent på nytt. Test på syntetisk kart i Task 5.
4. **Lukke dalen mens bosettingen går, og åpne en ny:** ingen krasj, gammel bosetting kastes. Headless-test i Task 8.
5. **Pause lenge, så 10×:** akkumulert tid kappes (maks 0,25 s), maks 40 tick per frame; spillet tar ikke igjen etterslep i et rykk. Headless-test i Task 8.

---

## Filstruktur

| Fil | Ansvar |
|---|---|
| `core/include/sots/objects.hpp`, `core/src/objects.cpp` | Objektkoding (trær, steinblokker) og generering fra dalen |
| `core/include/sots/valley.hpp` (endres) | `Valley::objects`; `generate_valley` kaller `generate_objects` til slutt |
| `core/include/sots/pathfinding.hpp`, `core/src/pathfinding.cpp` | Kostnadsgrid, sammenhengende områder, A* som kan fortsette |
| `core/include/sots/people.hpp`, `core/src/people.cpp` | Person, husholdning, genom, navnedata, patronym, grunnleggere |
| `core/include/sots/settlement.hpp`, `core/src/settlement.cpp` | Klokke, kommandoer, bevegelse, målvalg, veisøk-kø |
| `core/tests/test_sim.cpp` | Ny testkjørbar `sots_sim_tests` (samme `CHECK`-stil som `test_core.cpp`) |
| `extension/src/sots_settlement.{h,cpp}` | `SotsSettlement` for Godot |
| `extension/src/sots_valley.{h,cpp}` (endres) | `shared_ptr<Valley>`, objektlag |
| `game/data/names.json`, `traits.json`, `genes.json` | Navn, egenskaper, gener |
| `game/scripts/people_data.gd` | Leser JSON til `Dictionary` for `SotsSettlement.start` |
| `tools/make_object_atlas.py`, `game/assets/objects_atlas.png` | Plassholdergrafikk for objekter |
| `game/shaders/objects.gdshader` | Tegner trær/steinblokker fra objektteksturen |
| `game/scripts/valley_view.gd`, `game/scenes/valley_view.tscn` (endres) | Bosett, klokke, nybyggere, infopanel, feilsøking |
| `game/tests/settlement_flow_test.gd` | Headless test av hele flyten i Godot |

---

### Task 1: Trær og steinblokker i dalen (core)

**Files:**
- Create: `core/include/sots/objects.hpp`, `core/src/objects.cpp`, `core/tests/test_sim.cpp`
- Modify: `core/include/sots/valley.hpp` (felt `objects`), `core/src/valley.cpp` (kall før `return v;` i `generate_valley`), `core/CMakeLists.txt` (ny kilde + `sots_sim_tests`), `extension/SConstruct` (ny kilde)

**Interfaces:**
- Produces:
  ```cpp
  enum ObjectKind : uint8_t { kONone = 0, kODeciduous = 1, kOConifer = 2, kOBirch = 3, kOBoulder = 4, kObjectKindCount };
  inline uint8_t make_object(ObjectKind k, int size);   // (k << 4) | (size & 15)
  inline ObjectKind object_kind(uint8_t o);             // o >> 4
  inline int object_size(uint8_t o);                    // o & 15
  inline bool is_tree(uint8_t o);
  const std::vector<std::string>& object_names();       // "ingen","løvtre","bartre","bjørk","steinblokk"
  void generate_objects(Valley& v);                     // fyller v.objects
  // i Valley: Grid<uint8_t> objects;
  ```

- [ ] **Step 1: Lås dagens dal med sjekksum.** I `test_sim.cpp`: hjelper `uint64_t fnv(const std::vector<T>&)` over bytene. `test_valley_unchanged()`: seed 42, `w.starts[0]`, beregn `fnv(height_m.d) ^ fnv(ground.d) ^ fnv(vegetation.d) ^ fnv(tree_density.d)`. Kjør én gang **før** endringer, lim tallet inn som konstant `kValleyChecksum`, `CHECK(sum == kValleyChecksum)`.
- [ ] **Step 2: Skriv feilende test `test_objects()`** (samme dal):
  - `CHECK(a.objects.w == 1000)`; to genereringer gir like `objects.d`.
  - Ingen objekter der `ground` er hav, innsjø, elv, strand eller isbre.
  - Trær bare der `tree_density > 0`; treslag følger vegetasjon (løvskog→løvtre, barskog→bartre, bjørkeskog→bjørk).
  - Antall trær innen ±10 % av `0.5 * sum(tree_density)`.
  - Minst én steinblokk hvis `sum(stone) > 1000`.
  - Bjørk har `object_size <= 10`.
- [ ] **Step 3: Kjør `ctest --test-dir core/build` – forventet: FEIL (objects finnes ikke).**
- [ ] **Step 4: Implementer.** `generate_objects` bruker `Pcg32 rng(v.seed ^ 0x0B1EC75EEDULL)`, rad for rad (y, så x). Tre: sannsynlighet `0.5 * tree_density`, størrelse `rng.integers(0, 16)` (bjørk `0..10`). Ellers steinblokk: `0.03 * stone` på berg/tynt jordlag, `0.01` på morene. Én gjenstand per rute.
- [ ] **Step 5: Kjør testene – forventet: PASS, også `test_valley_unchanged` og alle i `sots_tests`.**
- [ ] **Step 6: Commit** `M3: trær og steinblokker som objekter i dalen`.

### Task 2: Kostnadsgrid og sammenhengende områder

**Files:** Create `core/include/sots/pathfinding.hpp`, `core/src/pathfinding.cpp`; Modify `core/CMakeLists.txt`, `extension/SConstruct`, `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: `Valley`, `objects` fra Task 1.
- Produces:
  ```cpp
  inline constexpr float kImpassable = std::numeric_limits<float>::infinity();
  struct CostParams {
      float base = 1.0f, meadow_heath = 1.1f, forest_per_density = 0.5f, bog = 2.0f, beach = 1.2f;
      float slope_factor = 4.0f, slope_max = 1.2f;   // helning i m/m
      float wade = 4.0f, wade_max_flow = 30.0f;      // elv ≈ 8 m bred ved flow 30
      float glacier = 3.0f, tree = 0.5f;
  };
  float tile_cost(const Valley& v, const Grid<uint8_t>& objects, size_t i, const CostParams& p);
  GridF build_cost(const Valley& v, const Grid<uint8_t>& objects, const CostParams& p = {});
  GridI label_regions(const GridF& cost);              // -1 = uframkommelig, ellers 0,1,2… (4-naboskap)
  std::vector<int> region_sizes(const GridI& regions);
  ```
  Regel: hav, innsjø, elv med `flow > wade_max_flow`, steinblokk, `slope > slope_max` → `kImpassable`. Elv med lav vannføring → `wade` (erstatter grunnkost). Ellers grunnkost etter grunntype/vegetasjon + `slope_factor * slope` + `forest_per_density * tree_density` + `tree` hvis tre i ruta.

- [ ] **Step 1: Hjelper `Valley make_test_valley(int w, int h)`** i testfila: alle lag satt (ground = morene, slope 0, flow 0, alle masker 0, vegetasjon eng). Brukes av Task 2–5.
- [ ] **Step 2: Feilende tester `test_cost()`:**
  - Flat morene uten tre: `cost == 1.0f`. Myr: `2.0f`. Rute med tre: `+0.5f`. Helning 0,5: `1 + 2 = 3`.
  - Innsjø, hav, steinblokk, helning 1,3, elv med flow 50 → `isinf`. Elv med flow 10 → `4.0f`.
  - `label_regions`: 32×32-kart med en vegg av innsjø på x = 16 gir 2 områder; med en elv (flow 10) i stedet → 1 område.
- [ ] **Step 3: Kjør – FEIL.** **Step 4: Implementer.** **Step 5: Kjør – PASS.**
- [ ] **Step 6: Commit** `M3: kostnadsgrid og sammenhengende områder`.

### Task 3: A* som kan fortsette over flere tick

**Files:** Modify `core/include/sots/pathfinding.hpp`, `core/src/pathfinding.cpp`, `core/tests/test_sim.cpp`

**Interfaces:**
- Produces:
  ```cpp
  class Pathfinder {
  public:
      Pathfinder(const GridF& cost, float min_cost);    // holder referanse til cost
      enum class Status { Idle, Running, Found, NotFound };
      void begin(int sx, int sy, int tx, int ty, int max_expansions = 400000);
      Status run(int& budget);                          // utvider til budget er brukt opp eller ferdig; trekker fra budget
      Status status() const;
      const std::vector<int>& path() const;             // rute-indekser start→mål (inkl. begge), gyldig ved Found
      float path_cost() const;
  };
  ```
  8 retninger, diagonal koster `1.41421356 * (cost[a] + cost[b]) / 2`, rett `(cost[a] + cost[b]) / 2`. Ingen diagonal forbi uframkommelig ortogonal nabo. Heuristikk: oktil-avstand × `min_cost`. Binær haug på `(f, index)`. `g`/forelder/lukket i arrays av full størrelse med generasjonsstempel (ingen nullstilling per søk). Uframkommelig start eller mål → `NotFound` straks.

- [ ] **Step 1: Feilende tester `test_astar()`** på `make_test_valley`-kart:
  - Rett linje 64×64 uten hindre: `path.front()==start`, `path.back()==mål`, kostnad lik oktil-avstanden (±1e-3).
  - Tilfeldige hindre (Pcg32(3), 25 % innsjø-ruter): for 20 par, kostnaden fra A* er lik kostnaden fra en enkel Dijkstra i testfila (±1e-3); `NotFound` nøyaktig når Dijkstra ikke når fram.
  - Stien går aldri over `isinf`-rute og skjærer aldri hjørner.
  - **Fortsettelse:** samme søk kjørt med `budget = 50` per kall i løkke gir identisk `path()` som ett kall med stort budsjett.
  - Mål i innsjø → `NotFound` etter 0 utvidelser. Mål bak lukket vegg → `NotFound` (ved `max_expansions` eller tom kø), ikke heng.
  - Vadested: kart delt av dyp elv med ett grunt sted → stien går gjennom det grunne stedet.
- [ ] **Step 2: Kjør – FEIL.** **Step 3: Implementer.** **Step 4: Kjør – PASS.**
- [ ] **Step 5: Commit** `M3: A* med budsjett per tick`.

### Task 4: Personer, husholdninger og genom

**Files:** Create `core/include/sots/people.hpp`, `core/src/people.cpp`; Modify `core/CMakeLists.txt`, `extension/SConstruct`, `core/tests/test_sim.cpp`

**Interfaces:**
- Produces:
  ```cpp
  enum class Sex : uint8_t { Male = 0, Female = 1 };
  struct MaleName { std::string name; std::string genitive; };   // tom genitive → regel
  struct PeopleData {
      std::vector<MaleName> male; std::vector<std::string> female;
      int trait_count = 0;                     // egenskaper indekseres 0..trait_count-1
      std::vector<int> gene_allele_counts;     // ett tall per gen (antall alleler)
  };
  struct Genome { std::vector<std::array<uint8_t, 2>> genes; };   // to alleler per gen
  struct Person {
      int id = -1; std::string first_name, patronym; Sex sex = Sex::Male;
      int64_t birth_tick = 0; std::vector<int> traits;
      int household = -1, mother = -1, father = -1, partner = -1; std::vector<int> children;
      Genome genome;
  };
  struct Household { int id = -1; std::vector<int> members; int home_x = 0, home_y = 0; };
  struct Founders { std::vector<Person> people; std::vector<Household> households; };
  std::string patronym(const MaleName& father, Sex child);
  Founders generate_founders(const PeopleData& data, int count, int64_t now_tick, Pcg32& rng);
  inline constexpr int64_t kTicksPerYear = 24000;
  ```
  Patronym: genitiv = `genitive` om satt, ellers `name + "s"`, men bare `name` om navnet slutter på «s»; så `+ "son"` / `+ "dotter"`. Husholdninger trekkes til `count` er nådd: par med 0–4 barn (vekt 0,7), enslig voksen (0,15), eldre par uten barn hjemme (0,15). Siste husholdning kuttes (barn først) så summen blir nøyaktig `count`. Aldre: voksne 18–50, barn 0–15 (yngre enn mor − 16), eldre 55–70. Barn får farens fornavn i patronym; foreldrene får patronym fra tilfeldig trukket «far»-navn. 2–3 ulike egenskaper per person. Genom: allele `rng.integers(0, n)` per gen.

- [ ] **Step 1: Feilende tester `test_people()`:**
  - `patronym({"Olav",""}, Male) == "Olavsson"`, `patronym({"Olav",""}, Female) == "Olavsdotter"`, `patronym({"Torkjells",""}, Male) == "Torkjellson"`, `patronym({"Sigurd","Sigurdar"}, Male) == "Sigurdarson"`.
  - Data: 20 mannsnavn, 20 kvinnenavn, 7 egenskaper, 5 gener à 2 alleler. `generate_founders(data, 50, 0, rng)`: nøyaktig 50 personer, id = indeks; 10–14 husholdninger; hver person i nøyaktig én husholdning.
  - Partnere peker på hverandre og har ulikt kjønn; hvert barn har `father`/`mother` i samme husholdning, og `children` hos foreldrene inneholder barnet; barnets patronym == `patronym(farens navn, barnets kjønn)`.
  - Alder (`(now - birth)/kTicksPerYear`) innen grensene; mor minst 16 år eldre enn barnet.
  - 2–3 ulike egenskaper i `[0,7)`; genom med 5 gener, alleler i `[0,2)`.
  - Samme seed → identiske personer (navn, alder, egenskaper, genom).
- [ ] **Step 2: Kjør – FEIL.** **Step 3: Implementer.** **Step 4: Kjør – PASS.**
- [ ] **Step 5: Commit** `M3: personer, husholdninger og genom`.

### Task 5: Settlement – klokke, bevegelse og målvalg

**Files:** Create `core/include/sots/settlement.hpp`, `core/src/settlement.cpp`; Modify `core/CMakeLists.txt`, `extension/SConstruct`, `core/tests/test_sim.cpp`

**Interfaces:**
- Consumes: Task 1–4.
- Produces:
  ```cpp
  inline constexpr int kTicksPerSecond = 20;
  enum class AgentState : uint8_t { Idle = 0, WaitingForPath = 1, Walking = 2 };
  struct Agent { float x, y; AgentState state; int tx, ty; std::vector<int> path; size_t path_i; int wait; };
  struct Calendar { int day; int year; };                 // day = (tick % kTicksPerYear) * 365 / kTicksPerYear
  struct SettlementParams {
      int settler_count = 50; int path_budget = 20000; int max_expansions = 400000;
      float speed = 0.2f;                                  // ruter per tick på kostnad 1
      int wander_min = 50, wander_max = 250, idle_min = 20, idle_max = 200, target_tries = 10;
      int min_region = 10000, origin_search = 50; CostParams cost;
  };
  class Settlement {
  public:
      Settlement(std::shared_ptr<const Valley> v, const PeopleData& data, uint64_t seed, const SettlementParams& p = {});
      bool start(int origin_x, int origin_y);             // false hvis ingen egnet rute innen origin_search
      int origin_x() const; int origin_y() const;
      void command_all_go(int x, int y);                  // utføres ved starten av neste step()
      void step();
      int64_t tick() const; Calendar calendar() const;
      const std::vector<Person>& people() const; const std::vector<Household>& households() const;
      const std::vector<Agent>& agents() const;           // indeks = person-id
      const Grid<uint8_t>& objects() const; const GridF& cost() const;
      int person_at(float x, float y, float radius) const; // nærmeste innen radius, ellers -1
      uint64_t state_hash() const;                        // FNV over tick, posisjoner (bit), tilstander, mål
  };
  ```
  `start`: nærmeste rute (Chebyshev-ringer, så laveste indeks) innen `origin_search` som er framkommelig og i et område ≥ `min_region`; alle husholdningers hjem = den ruta; nybyggerne plasseres på framkommelige ruter innen 5 ruter i samme område. `step`: (1) utfør køede kommandoer, (2) personer i id-rekkefølge: Idle teller ned `wait`, så velger mål (vinkel + radius i `[wander_min, wander_max)` fra hjemmet, framkommelig og samme område, maks `target_tries`, ellers ny `wait`) og legges i FIFO-kø; Walking flytter med `speed / cost(rute)` langs stien; (3) veisøk-kø behandles med `path_budget` utvidelser fordelt på de første i køen (ett aktivt søk av gangen; et uferdig søk fortsetter neste tick). `NotFound` → Idle med ny `wait`. «Alle hit» erstatter alle mål og legger alle i køen (personer i gang med søk avbrytes).

- [ ] **Step 1: Feilende tester `test_settlement()`:**
  - Syntetisk 200×200: `start(100,100)` er `true`; 50 agenter innen 5 ruter fra opphavet; etter 2000 tick har minst 40 vært `Walking` minst én gang (tell i testen) og ingen agent står på en `isinf`-rute.
  - `start` på innsjø-rute med land 3 ruter unna → `true`, `origin` er landruta. Holme på 20×20 omgitt av vann i et ellers stort kart, `min_region` 10000 → `false`.
  - **Determinisme:** to `Settlement` med samme dal/data/seed, `command_all_go(150,150)` ved tick 500 i begge, 10 000 tick → `state_hash()` lik. Annen seed → ulik.
  - **Alle hit til innsjø:** ingen heng, alle Idle innen 200 tick.
  - **Lite land:** kart der 95 % er hav og land-øya er 120×120 (≥ min_region): 5000 tick uten heng; ingen agent i hav.
  - `calendar()` ved tick 24000 → `{0, 1}`; ved tick 12000 → `{182, 0}`.
  - `person_at` finner agenten man står på, −1 langt unna.
  - **Ytelse (bare `#ifdef NDEBUG`):** ekte dal (seed 42, `starts[0]`, opphav 500,500), 10 000 tick med `command_all_go` til motsatt hjørnes nærmeste framkommelige rute ved tick 100: snitt < 1 ms, maks < 4 ms (`std::chrono::steady_clock` i testen, ikke i simuleringen).
- [ ] **Step 2: Kjør – FEIL.** **Step 3: Implementer.** **Step 4: Kjør i Release – PASS.** Hvis maks > 4 ms: senk `path_budget` (ikke tidsmål).
- [ ] **Step 5: Commit** `M3: Settlement med klokke, veisøk og vandring`.

### Task 6: Extension `SotsSettlement`, objektlag og data

**Files:**
- Create: `extension/src/sots_settlement.{h,cpp}`, `game/data/names.json`, `game/data/traits.json`, `game/data/genes.json`, `game/scripts/people_data.gd`
- Modify: `extension/src/sots_valley.{h,cpp}`, `extension/src/sots_world.cpp` (`set_valley`), `extension/src/register_types.cpp`, `game/tests/smoke_test.gd`

**Interfaces:**
- Consumes: Task 1–5.
- Produces (GDScript):
  - `SotsValley`: lagrer `std::shared_ptr<sots::Valley>` (ikke verdi); `get_shared()` (C++ bare). Nye: `get_object_image() -> Image` (FORMAT_R8, rå byte), `get_object_names() -> PackedStringArray`; `get_value("objects", x, y)` gir byten.
  - `SotsSettlement` (RefCounted):
    - `start(valley: SotsValley, x: int, y: int, data: Dictionary, seed: int) -> bool`
    - `step(n: int)`, `get_tick() -> int`, `get_calendar() -> Dictionary {day, year}`, `get_origin() -> Vector2i`
    - `get_person_count() -> int`, `get_positions() -> PackedVector2Array` (ruter, sentrum = x+0.5), `get_states() -> PackedByteArray`, `get_sexes() -> PackedByteArray`, `get_ages() -> PackedFloat32Array` (år)
    - `get_person(id) -> Dictionary`: `id, name ("Fornavn Patronym"), first_name, patronym, sex ("mann"/"kvinne"), age (int år), traits (PackedStringArray, navn fra data), household, mother/father/partner ({id, name} eller null), children (Array av {id, name}), state ("ledig"/"venter på vei"/"går"), target (Vector2i)`
    - `get_person_at(x: float, y: float, radius: float) -> int`, `get_path(id) -> PackedVector2Array`
    - `get_object_image() -> Image` (FORMAT_R8), `command_all_go(x: int, y: int)`
  - `data`-format (fra `people_data.gd` `static func load_all() -> Dictionary`):
    `{"male": [{"name": "Olav", "genitive": ""}], "female": PackedStringArray, "traits": [{"id","name","description"}], "genes": [{"id","name","alleles": PackedStringArray}]}`
  - JSON: `names.json` `{"male":[{"name":"Olav"}, …], "female":["Ingrid", …]}` (minst 40 + 40 norrøne/gammelnorske navn, valgfritt `"genitive"`); `traits.json` med de sju fra designdokumentet (sterk, utholdende, flink med hendene, nøysom, frisk, kortlivet, trassig); `genes.json` med 5 gener (styrke, helse, levealder, håndlag, gemytt), hver `["A","a"]`.

- [ ] **Step 1: Utvid `smoke_test.gd` (feiler først):** etter dalen: `var s := SotsSettlement.new()`; `assert(s.start(v, 500, 500, PeopleData.load_all(), 1))`; `s.step(1000)`; `assert(s.get_positions().size() == 50)`; `var p := s.get_person(0)`; `assert(p["name"] != "" and p["traits"].size() >= 2)`; `assert(v.get_object_image().get_format() == Image.FORMAT_R8)`; skriv ut kalender og første persons navn.
- [ ] **Step 2: Kjør** `"$G" --headless --path game --script res://tests/smoke_test.gd` – forventet: feil (klassen finnes ikke).
- [ ] **Step 3: Implementer** extension, JSON-filer og `people_data.gd` (`class_name PeopleData`, `preload`-vennlig).
- [ ] **Step 4: Bygg extension og kjør røyktesten – forventet: `RØYKTEST OK`, ingen `ERROR`/`SCRIPT ERROR` i utdata.** Kjør også `ctest`.
- [ ] **Step 5: Commit** `M3: SotsSettlement, objektlag og navnedata`.

### Task 7: Trær og steinblokker i dalvisningen

**Files:** Create `tools/make_object_atlas.py`, `game/assets/objects_atlas.png`, `game/shaders/objects.gdshader`; Modify `game/scenes/valley_view.tscn` (ny `Sprite2D` «Objects» mellom Terrain og Overlay), `game/scripts/valley_view.gd`

**Interfaces:**
- Consumes: `SotsValley.get_object_image()`, `SotsSettlement.get_object_image()`.
- Atlas: 4 kolonner (kind 1–4 → kolonne kind−1) × 4 rader (størrelse 0–3, 4–7, 8–11, 12–15), 32×32 px per celle, gjennomsiktig bakgrunn, ovenfra, dempet nordisk palett. Lages av `python tools/make_object_atlas.py game/assets/objects_atlas.png` (bare stdlib: zlib + struct). Kan senere byttes mot Kenney/egen grafikk i samme oppsett.
- Shader (`canvas_item`) på en `Sprite2D` med objektteksturen (filter nearest, 1 px = 1 rute): uniform `atlas`, `detail` (0/1), `tint`. `detail = 1`: per rute tegnes sprite fra atlas; kroner for størrelse ≥ 8 kan nå inn i naboruter (sjekk 3×3 naboer, tegn største øverst). `detail = 0`: flat farge per type med alfa etter størrelse.

- [ ] **Step 1: Skriv og kjør atlasskriptet; åpne PNG-en med Read-verktøyet og se at 16 sprites ligger i rutenett.**
- [ ] **Step 2: Shader og node.** `valley_view.gd`: sett objekttekstur i `_ready`; `detail = 1` når `camera.zoom.x >= 4`, ellers 0 (oppdater i `_zoom`). Når en bosetting finnes, hentes teksturen fra den (samme bilde i M3).
- [ ] **Step 3: Visuell sjekk:** midlertidig skript (ikke commit) som åpner dalen med vindu, zoomer til 8 og lagrer `get_viewport().get_texture().get_image()` til `user://objects_zoom.png`; se på bildet. Forventet: trær synlige og atskilte, ingen trær i vann.
- [ ] **Step 4: Kjør røyktesten – fortsatt OK.**
- [ ] **Step 5: Commit** `M3: trær og steinblokker i dalvisningen`.

### Task 8: Bosetting, klokke, nybyggere og infopanel i Godot

**Files:** Modify `game/scripts/valley_view.gd`, `game/scenes/valley_view.tscn`; Create `game/tests/settlement_flow_test.gd`; Modify `docs/STATUS.md`, `docs/PORTING.md`, `CLAUDE.md`

**Interfaces:**
- Consumes: `SotsSettlement` (Task 6), shader (Task 7).
- Nye metoder i `valley_view.gd` (brukes av testen):
  - `settle_at(tile: Vector2i) -> bool` – starter bosetting med seed = dalens seed; viser «Kan ikke bosette her» i `hover` ved `false`.
  - `set_speed(mult: int)` – 0 (pause), 1, 3, 10.
  - `advance(delta: float)` – klokkelogikken (kalles fra `_process`): `acc = min(acc + delta * mult * 20, 5.0 * mult)` (≈ 0,25 s), `n = min(int(acc), 40)`, `step(n)`, `acc -= n`.
  - `select_person(id: int)`.

UI (i `valley_view.tscn`):
- Knapp «Bosett» i panelet → neste venstreklikk på dalen kaller `settle_at`. Skjules etter bosetting.
- Hastighetsrad: ⏸ 1× 3× 10×; mellomrom veksler pause/forrige fart. Kalender: «Dag N, år M».
- Nybyggere: `MultiMeshInstance2D` med `QuadMesh` 1×1 (én rute), `use_colors`; mann blå-grå, kvinne rødbrun, barn (<15) lysere. Oppdatert hver frame fra `get_positions()`.
- Venstreklikk (etter bosetting) → `get_person_at(mus, 2.0)` → infopanel til høyre: navn, kjønn, alder, egenskaper, familie (knapper som bytter valgt person), tilstand, mål.
- F1: feilsøkingsvisning (sti og mål for valgt person tegnes i `Markers`). G (bare i feilsøkingsvisning): `command_all_go` til ruta under musa.
- Tilbake/Esc: bosettingen slippes sammen med dalvisningen.

- [ ] **Step 1: Skriv `settlement_flow_test.gd`** (`extends SceneTree`, mønster som den midlertidige testen i M2-kjøringen): generer verden 42, dal for start 0, instansier `valley_view.tscn` med `setup`, legg inn i treet; `assert(view.settle_at(Vector2i(500,500)))`; `set_speed(10)`; kall `advance(1.0/60)` 600 ganger; `assert(tick > 0)`; `select_person(0)`; **pause lenge:** `set_speed(0)`, `advance(30.0)`, `set_speed(10)`, `advance(1.0/60)` → tick økte med høyst 40; **lukk:** `closed.emit()`, slipp scenen, lag ny dal og ny visning, bosett igjen → ingen feil. Avslutt med `print("FLYTTEST OK")`.
- [ ] **Step 2: Kjør headless – forventet: feil (metodene finnes ikke).**
- [ ] **Step 3: Implementer UI og logikk.**
- [ ] **Step 4: Kjør `settlement_flow_test.gd` headless og med vindu – forventet `FLYTTEST OK`, ingen `ERROR`. Kjør røyktesten og `ctest`.**
- [ ] **Step 5: Visuell sjekk:** midlertidig skript lagrer skjermbilde etter 300 tick ved zoom 6 rundt opphavet; se på det. Forventet: figurer spredt rundt opphavet, på land.
- [ ] **Step 6: Oppdater dokumentasjon:** `docs/STATUS.md` (M3 ferdig/gjenstår), `docs/PORTING.md` (M3-seksjon med avkrysning), `CLAUDE.md` (struktur + `SotsSettlement`-API + `sots_sim_tests`).
- [ ] **Step 7: Commit** `M3: bosetting, klokke, nybyggere og infopanel i Godot`.
