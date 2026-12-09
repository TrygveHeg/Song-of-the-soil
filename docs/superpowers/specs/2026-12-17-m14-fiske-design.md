# M14 – Fiske (design)

*17. desember 2026. Valgt av Claude fra parkert-lista («Fiske og båter») etter at M0–M13 var ferdige, på
oppfordring fra Trygve om å bare fortsette. Bygger på M8 (steinbrudd: bryting på stedet og stakk som bæres til
lager), M9 (ost som mat) og `docs/designdokument.md` (v0.21), milepæl 15. Uklare valg tar Claude selv med Songs of
Syx (SoS) som rettesnor; de er merket *(Claudes valg)*.*

## Hensikt
Dalkartet har et fiskelag (`Valley::fish`, 0–1) fra M2: havet arver kontinentets fiskeverdi, innsjøer har 0,25, og
elver med mye vann (flow > 40) har 0,15 pluss laks. Det brukes ikke i dag. Bygda har to matkilder, korn og ost, og
begge krever innmark. Fiske gir en tredje matkilde som følger landskapet (kyst og sjø er verdt mer) og året
(ferskvann islegges om vinteren, havet ikke).

## Mål
1. **Varen fisk** (`Good::Fish`, id `fisk`): mat som korn og ost, vekt 1, bæres 4.
2. **Byggtypen fiskebu** (2×2, 6 tømmer, 150 arbeid, 2 fiskere, stakk 20) ved vann med fisk. Fiskerne fisker ved
   bua og legger fisken i stakken; arbeidsfolk bærer den til lager (som steinbruddet).
3. **Fiskevann**: gjennomsnittlig fisk i vannrutene innen 6 ruter fra bua. Fangsttiden er `fish_ticks / fiskevann`.
4. **Is**: ei bu ved ferskvann fisker ikke om vinteren; ei bu ved havet fisker hele året.
5. **Mat**: folk spiser fisk som korn og ost (nærmeste lager med mat); «Bygda» viser fisk og regner den med i matdager.
6. Godot: fiskebu i menyen med grunn «for lite fiskevann her (n %)», panel med fiskevann og stakk, «fisker ved …»,
   tegning av bua med en tørkehjell.

## Ikke-mål
- Båter, fiskebanker, skreifiske, garn og fiskeplasser ute på vannet.
- Overfiske (fisken tar ikke slutt) og fisk som råtner (tørrfisk holder).
- Fisk som egen sesong (vårfiske, laksegang); bare is om vinteren.

## Anti-mål
- **Regnskapet ryker**: `books_ok()` holder; fisk føres som produsert når den fanges, som brukt når den spises.
- **Gamle daler endres**: uten fiskebu er simuleringen som før (ingen ny tilfeldighet; hash endres bare av nye felt).
- **Fisk utkonkurrerer alt**: ei bu ved havet (fiskevann 0,6) med to fiskere gir omtrent 1,3 fisk per dag om
  sommeren, ei ved innsjø (0,25) omtrent 0,5; femti folk spiser rundt to måltider per dag.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan fisket foregår | **Som steinbruddet**: fiskeren står ved bua i `fish_ticks / fiskevann` tick og legger én fisk i stakken. *(Claudes valg)* | Fiskere som går ut til en vannrute: mer veisøk og spesialtilfeller ved strand, lite mer spill. |
| Hvor bua kan stå | **Vanlig plassering på land**, og minst 4 vannruter med fisk innen 6 ruter, med snitt ≥ `fish_min` (0,1). *(Claudes valg)* | Bua delvis i vannet (naust): plasseringsregel som broa, mer arbeid uten mer spill. |
| Is | **Hav eller ferskvann avgjøres ved plassering** (flest vannruter med fisk innen 6 ruter er hav → havbu). Ferskvannsbu fisker ikke om vinteren. *(Claudes valg)* | Is per rute fra temperatur: dalene er kalde nok til at alt ferskvann fryser uansett. |
| Bæring | **Felles henting fra stakk** (`job_from_quarry` gjøres generell for steinbrudd og fiskebu). *(Claudes valg)* | Fiskeren bærer selv: fiskeren blir bærer halve tiden. |

## Detaljer

### Varen fisk
- `Good::Fish = 7`, `kGoodCount = 8`; `goods.json` får `{"id": "fisk", "name": "Fisk", "weight": 1, "carry": 4}`.
- Lageret tar fisk (det tar alle varer unntatt gras); kornlåve og stabbur tar fortsatt bare korn (`accepts`).
- `food_store(x, y)`: nærmeste lager med korn, ost eller fisk; lik avstand: korn, så ost, så fisk.
- `Overview::fish`; `food_days = (korn + ost + fisk) / grain_per_day`.

### Fiskebu
- JSON: `{"id": "fiskebu", "name": "Fiskebu", "w": 2, "h": 2, "cost_timber": 6, "work": 150, "slots": 2,
  "walkable": false, "fishery": true, "fish_ticks": 60, "stack_capacity": 20}`. Størrelse fast (2×2). Tømmerbygg:
  grunnmur og forfall som M11.
- `BuildingType::fishery` (bool), `fish_ticks` (int).
- `fishing_water(type, x, y, w, h)` → `{richness, count, sea}`: alle vannruter (hav, innsjø, elv) med `fish > 0`
  innen Chebyshev-avstand 6 fra fotavtrykket; `richness` = snitt, `count` = antall, `sea` = flere havruter enn
  ferskvannsruter.
- `fishery_ok(type, x, y, w, h)`: sann for andre typer; for fiskebu `count ≥ 4` og `richness ≥ p_.fish_min` (0,1).
  `can_place` krever den.
- `Building::fish_richness` (float), `fish_sea` (bool), settes ved plassering. `fish_stack`, `fish_stack_reserved`,
  `fish_reserved` (som steinbruddets felt).

### Fiske
- `job_fishery(id, b)` (arbeidsplassjobb): ferdig bu, ikke full stakk (`fish_stack + fish_reserved < stack_capacity`),
  og ikke (vinter og ferskvannsbu). Fiskeren går til `access_tile`, arbeider
  `lround(fish_ticks / max(fish_min, richness))` tick og legger 1 fisk i stakken (`produced_[Fish]`).
- Finnes ingen fiskejobb (is, full stakk), tar fiskeren arbeidsfolk-jobber (vanlig regel).
- Henting: `job_from_quarry` blir `job_from_stack` for steinbrudd og fiskebu (via `stack_of`).
- Riving: som steinbruddet (se avklaring 1).

### Lagring og hash
- `kSaveVersion = 8`; nye byggfelt lagres og hashes; `Goods`-arrayene får ett felt til.

### Godot
- Extension: varenøkkel `fisk` (lager og oversikt), byggtyper har `fishery`, bygg har `fish_stack`,
  `fish_richness`, `fish_sea`; `get_overview()` har `fish`; grunn «for lite fiskevann her (n %)»; oppgavetekst
  «fisker ved Fiskebu 7».
- Byggpanel: «Fiskevann: 45 % (hav)» eller «Fiskevann: 25 % (ferskvann, islagt om vinteren)», «Fisk i stakken:
  n/20».
- «Bygda»: «Fisk: n».
- Tegning: lite hus med skifertak og en tørkehjell (staur med fisk) ved siden av; fisk i stakken som små grå streker.

## Testing
- Kjerne: typen finnes; plassering (ved innsjø sann, langt fra vann usann, for få vannruter usann); fiskevann og hav
  ved hav; fiske legger fisk i stakken, arbeidsfolk bærer den til lager, folk spiser den (`consumed`), `books_ok()`;
  ferskvannsbu fisker ikke om vinteren, havbu gjør; lagring rundt (versjon 7 avvises).
- Godot: røyktest (vare `fisk`, type `fiskebu`), flyttest (grunn for lite fiskevann, panel, «Bygda»).

## Avklaringer etter byggersjekk
1. **Riving som steinbruddet**: riving hindres med «Fiskebua har fisk i stakken»; ved sammenfall (M11) går fisken i
   stakken tapt (`lost_[Fish]`), og `fish_stack`, `fish_stack_reserved` og `fish_reserved` nullstilles.
2. **Felles henting** (`job_from_stack`): går over steinbrudd og fiskebu, med bære- og vektverdier fra varen i
   `stack_of(b)`. En stakk regnes som stille (resten tas, også under én full bør) når ingen produserer nå: ingen
   reservasjon og (ingen arbeidere eller ferskvannsbu om vinteren). `stack_of` får fiskebu før ved-tilfellet.
   Rekkefølge og sjekker for steinbrudd er uendret. *(Claudes valg)*
3. **Ny jobb `JobKind::Fish`** sist i lista (lagres som tall); tilfeller i `release_job` (`--fish_reserved`),
   `job_failed`, ankomst (bu ikke ferdig → slipp) og `finish_work` (`++fish_stack`, `++produced_[Fish]`).
4. **Tekster**: arbeid «fisker ved Fiskebu 7» (`job_text`), oppgave «fisker» (`task_text`); henting «henter fisk
   fra Fiskebu 7».
5. **Is** = `season() == Season::Winter` (dag 210–364), sjekket når jobben velges; en fangst som er i gang, gjøres
   ferdig. Ferskvannsbu gir da ≈ 0,5 fisk per dag i 210 dager (≈ 105 i året) med to fiskere ved fiskevann 0,25.
6. **Godot viser fisk** i ressurslinja («Fisk: n» sist), lagerpanelet («fisk n») og «Bygda»; fisk tegnes ikke i
   lagerbygget. *(Claudes valg)*
7. Extension leser `fishery` og `fish_ticks`; `fiskebu` og `fisk` legges sist i standardlistene (tester bruker
   posisjon).
8. **Prioritet**: henting fra fiskebua står der steinbruddets henting står i dag (lav; fisk råtner ikke). En full
   stakk (20) stopper fisket til noen henter.
9. **«Sterk»** påvirker ikke fiske (det handler ikke om styrke).
10. `goods_in_world(Fish)` tar med `fish_stack`; `fish_richness` og `fish_sea` lagres og hashes.
