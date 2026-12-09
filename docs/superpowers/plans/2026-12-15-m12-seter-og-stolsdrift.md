# M12 – Seter og stølsdrift Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Kyr hjemme om sommeren beiter ned slåttenga; en seter i utmarka tar kyrne dag 60–149 og gir mer melk.

**Architecture:** Setra er en byggtype med `seter`-flagg som gjenbruker fjøsets felt (kyr, stakk, melk, `job_barn`).
`barn_day` får buføring/heimføring og beite; slåttengas slått bruker `grazed`. Ny lagringsversjon 6.

**Tech Stack:** C++17 kjerne (`core/`), GDExtension (`extension/`), Godot 4.6 GDScript (`game/`).

**Spec:** `docs/superpowers/specs/2026-12-15-m12-seter-og-stolsdrift-design.md` (inkl. «Avklaringer etter byggersjekk»).

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF.
- Kjerne: `cmake --build core/build -j` og `timeout 900 ./core/build/sots_sim_tests.exe` → `Alle M3-tester OK`.
- Extension: `cd extension && python -m SCons platform=windows target=template_debug -j8` → `done building`.
- Godot: røyktest → `RØYKTEST OK`, flyttest → `FLYTTEST OK` (headless og i vindu).
- `books_ok()` og determinisme (`state_hash`) holder; `game/project.godot` committes aldri.
- Parametre: `seter_min_dist 60`, `graze_start 60`, `graze_per_cow_day 0.5`, `seter_milk_factor 1.5`, seterperiode dag 60–149 (heimføring dag 150).

## Review Focus
1. Seter rives eller faller med kyr og ost mens budeier og bærere har jobber der: kyr løse, reservasjoner slippes (`test_seter_collapse`).
2. Heimføring når fjøsene er fulle eller revet: kyr blir løse, ingen kyr forsvinner (`test_cows_home`).
3. Beite uten slåttenger, eller når all eng er slått: ingen deling på null, `grazed` endres ikke (`test_grazing_no_meadow`).
4. Gamle M9/M10-tester som måler høy: beite slått av med en ført avgjørelse, ikke svekket påstand.
5. Seter bygd midt på sommeren får kyr dagen etter (`test_seter_midsummer`).

---

### Task 1: Byggtypen seter og plassering
**Files:** `core/include/sots/buildings.hpp` (`bool seter`), `core/src/buildings.cpp` (standardtype + grenser), `game/data/buildings.json`, `core/include/sots/settlement.hpp` + `core/src/settlement.cpp` (`seter_ok`, params `seter_min_dist`), `core/src/settlement_build.cpp` (rivegrunn), `extension/src/sots_settlement.cpp` (lese `seter`, grunn «for nær bygda …» / «kan ikke nås fra bygda»); tests.

**Produces:** `bool BuildingType::seter`; `bool Settlement::seter_ok(int type, int x, int y, int w = -1, int h = -1) const`.

- [ ] Failing tests: `test_seter_type` (typen finnes, 3×3, 12 tømmer, 8 kyr, stakk 30, `seter`, `foundation_ok`); `test_seter_placement` (59 ruter unna: `can_place` usann, 60+: sann; annet område: usann; standardtype `fjos` påvirkes ikke); rivegrunn «Setra har ost i stakken».
- [ ] Run → FEIL. Implement. Run → `Alle M3-tester OK`. Commit «M12: byggtypen seter».

### Task 2: Buføring, heimføring og melk på setra
**Files:** `core/src/settlement_barn.cpp`, `settlement.hpp` (params `buforing_day 60`, `heimforing_day 150`, `seter_milk_factor`; `EventKind::CowsToSeter = 12`, `CowsHome = 13`; `Overview::cows_seter`), `settlement_needs.cpp` (oversikt); tests.

- [ ] Failing tests: `test_buforing` (løse kyr først, så fjøs i id-rekkefølge, dag 60, hendelse med antall); `test_seter_midsummer` (seter ferdig dag 80 får kyr neste dag); `test_cows_home` (dag 150 til fjøs med plass, resten løse, hendelse; ingen kyr tapt); `test_seter_milk` (8 kyr på setra gir 1,5× melk mot fjøs; budeie yster, ost når lager); `test_seter_not_barn` (løse kyr flytter ikke inn i setra om vinteren/våren, ingen kalving eller vinterfôring der); `test_seter_collapse` (kyr løse, `books_ok`); oversikt `cows_seter`.
- [ ] Run → FEIL. Implement. Run → OK. Commit «M12: buføring, heimføring og melk på setra».

### Task 3: Beite hjemme
**Files:** `buildings.hpp` (`float grazed`), `settlement_barn.cpp` (beite i `barn_day`, nullstilling dag 0), `settlement_jobs.cpp` (slått × (1 − grazed)), `settlement.hpp` (`graze_start`, `graze_per_cow_day`); tests (og eksisterende høy-tester).

- [ ] Failing tests: `test_grazing_cuts_hay` (én 8×8-eng, fire kyr hjemme: høy 40–85 % av uten kyr, > 0; med seter fra dag 60: ≥ 95 %); `test_grazing_reset` (`grazed` 0 dag 0); `test_grazing_no_meadow` (kyr uten eng: ingen krasj, `books_ok`).
- [ ] Run → FEIL. Implement. Eksisterende tester som måler høy per eng: sett `graze_per_cow_day = 0` og før avgjørelse. Run → OK (inkl. M7-balansen). Commit «M12: beite hjemme».

### Task 4: Lagring versjon 6
**Files:** `settlement_save.cpp`, `settlement.cpp` (hash); tests.
- [ ] Failing test `test_save_m12_roundtrip` (kyr på setra, `grazed` > 0, lagre → last → hash og bytes like, 2000 tick like; versjon 5 avvises «annen versjon (5)»).
- [ ] Run → FEIL. Implement. Run → OK. Commit «M12: lagringsformat versjon 6».

### Task 5: Godot og dokumentasjon
**Files:** `extension/src/sots_settlement.{h,cpp}`, `game/scripts/valley_view.gd`, `game/scripts/buildings_layer.gd`, `game/tests/{smoke_test,settlement_flow_test}.gd`, docs (STATUS, PORTING, CLAUDE.md, designdokument v0.18).
- [ ] Failing script tests: smoke – type `seter` med `seter: true`; bygg har `seter`, `grazed`; oversikt `cows_seter`; grunn for nær bygda. Flow – setrepanel (`seter_lines(b)` statisk: «Kyr: 6/8 (på setra dag 61–150)»), slåttengpanel «Beitet: 30 %» (via `meadow_lines`), «Bygda» viser «på setra».
- [ ] Run → assert. Implement (hendelsestekster, oppgavetekst «budeie ved», tegning av setra). Run smoke + flow headless og i vindu; skjermbilde med midlertidig skript (slettes).
- [ ] Docs. Commit «M12: seter i Godot og dokumentasjon».
