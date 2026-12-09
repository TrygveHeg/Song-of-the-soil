# M15 – Humør og sorg Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Humør per person som følger hus, mat, varme, variert kost og sorg, og som endrer arbeidstempoet.

**Architecture:** `Needs` får `mood`, `grief`, `grief_for`. `mood_day()` i `new_day`; sorg gis i `kill`; arbeidskroken i `step` (Working). Lagringsversjon 9.

**Tech Stack:** C++17 kjerne (`core/`), GDExtension (`extension/`), Godot 4.6 GDScript (`game/`).

**Spec:** `docs/superpowers/specs/2026-12-18-m15-humor-og-sorg-design.md` (inkl. «Avklaringer etter byggersjekk»).

## Global Constraints
- Kommentarer og UI-tekst på norsk, identifikatorer på engelsk, LF.
- Kjerne: `cmake --build core/build -j` og `timeout 900 ./core/build/sots_sim_tests.exe` → `Alle M3-tester OK`.
- Extension: `cd extension && python -m SCons platform=windows target=template_debug -j8` → `done building`.
- Godot: røyktest → `RØYKTEST OK`, flyttest → `FLYTTEST OK` (headless og i vindu).
- Parametre: start 0,6, `mood_rate` 0,1, `grief_decay` 0,01, `mood_happy` 0,8, `mood_sad` 0,3; sorg partner/foreldre 0,5, barn 0,3, søsken 0,2.

## Review Focus
1. Bygging av glad arbeider som blir ferdig på første steg: ingen dobbel `build_tick` på avsluttet jobb (`test_mood_work_speed`).
2. Dødsfall blant grunnleggere: ingen falsk søskensorg (`test_grief`).
3. Enke som dør: hennes døde partner får ingen sorg (`test_grief`).
4. Spising går i vanlig tempo for triste (`test_mood_work_speed`).
5. Ytelsestesten (< 4 ms per tick) holder med `mood_day`.

---

### Task 1: Humør og mål
**Files:** `settlement.hpp` (`Needs`, params, `mood_target`, `mood_reasons`, `Overview::mood_avg`, `grieving`), `settlement_needs.cpp` (`mood_day`, oversikt); tests.
- [ ] Failing tests: `test_mood_target` (husløs med én matvare → 50; med hus → 70; tre matvarer og hus → 80; sult 0,85 → −20; varme 0,4 → −20; sorg 0,3 → −30); `test_mood_moves` (0,6 → mot 0,5 med 0,1 per dag og stopper; `mood_rate = 0` holder); oversikt `mood_avg`.
- [ ] Run → FEIL. Implement. Run → OK (før avgjørelser for flyttede tester). Commit «M15: humør og mål».

### Task 2: Sorg
**Files:** `settlement_needs.cpp` (`kill` → `give_grief`), `mood_day` (avtar); tests.
- [ ] Failing tests: `test_grief` (partner 0,5, foreldre 0,5, barn 0,3, søsken med felles forelder 0,2; grunnleggere ikke søsken; døde får ingenting; største andel ved flere roller; `grief_for`; avtar 0,01 per dag; barn født etter får ingen sorg).
- [ ] Run → FEIL. Implement. Run → OK. Commit «M15: sorg ved dødsfall i nær familie».

### Task 3: Arbeidstempo
**Files:** `settlement.cpp` (`step`, Working); tests.
- [ ] Failing test `test_mood_work_speed` (samme tidsur-jobb med humør 0,2 / 0,6 / 0,9 og `mood_rate = 0`: tid ≈ 4/3, 1, 5/6; spising uendret; glad bygger blir ferdig uten krasj).
- [ ] Run → FEIL. Implement. Run → OK. Commit «M15: humøret endrer arbeidstempoet».

### Task 4: Lagring versjon 9
- [ ] Failing test `test_save_m15_roundtrip` (sorg og humør, lagre → last → like; versjon 8 avvises). Implement. Commit «M15: lagringsformat versjon 9».

### Task 5: Godot og dokumentasjon
**Files:** extension (`get_person`: `mood`, `grief`, `grief_for`, `mood_reasons`; `get_overview`: `mood_avg`, `grieving`), `valley_view.gd` (personpanel, «Bygda»), tester, docs (STATUS, PORTING, CLAUDE.md, designdokument v0.24).
- [ ] Failing script tests: smoke – felt i person og oversikt; flow – `mood_lines(p)` statisk gir «Humør: 72 % (nøytralt)» og grunner, «Bygda» viser «Humør:».
- [ ] Run → assert. Implement. Run smoke + flow headless og i vindu.
- [ ] Docs. Commit «M15: humør i Godot og dokumentasjon».
