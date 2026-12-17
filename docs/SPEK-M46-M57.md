# Spesifikasjon M46–M57: nye spillelementer

*16. desember 2026. **Språk (v0.75):** all tekst spilleren ser, skal være på engelsk (enkel og nøytral, se `docs/ORDLISTE.md`). Sitatene i «» nedenfor viser meningen; skriv dem på engelsk i koden.*

*Utdyping av forslagene i `docs/INNSPILL.md` kapittel 5, skrevet for å kunne kodes direkte.
Designdokumentet (v0.73) har en kort oppføring per milepæl som viser hit. Alle tall er **startverdier** som
balanseres etter spilletest – legg dem i `SettlementParams` (og JSON der det står), ikke som konstanter i koden.*

## 0. Felles regler for alle milepælene

**Rekkefølge.** Anbefalt: M46 → M47 → M48 → M49 → M50, deretter fritt. Avhengigheter er merket per milepæl.
Én milepæl = én commit-serie med eget lagringsformat og egne tester, som tidligere.

**Ledige numre i dag** (tell videre i rekkefølgen milepælene faktisk kodes, og oppdater tabellen):

| Hva | Siste i bruk | Nye starter på |
|---|---|---|
| Lagringsformat (`kSaveVersion`) | 37 | 38 |
| `EventKind` | 48 `Extended` | 49 |
| `DeathCause` | 8 `Rockfall` | 9 |
| `MoodReason` | 14 `Decor` | 15 |
| `LifeKind` | 10 `Widowed` | 11 |
| `Good` (`kGoodCount`) | 20 `Potato` (21 varer) | 21 |
| Byggtyper (0-basert nr.) | 37 `tingstue` | 38 |
| `JobKind` | `Install` (sist) | legg til sist |
| `WorkKind` | `Haul` (9 slag + `Count`) | legg til foran `Count` |

**Determinisme.** Alt som trekker tilfeldig, får **egen** `Pcg32` (som `weather_rng_`, `hazard_rng_`), lagres og
hashes, og trekkes bare når vilkårene holder, slik at nye systemer ikke endrer eksisterende forløp. Egen seed
avledes fra bygdas seed med en fast konstant per system.

**Kalender** (365 dager, `kTicksPerYear` = 24 000, ca. 66 tick per dag): vår dag 0–59, sommer 60–149, høst
150–209, vinter 210–364. Dag 0 ≈ 6. april, dag 78 ≈ sankthans, dag 262 ≈ julaften, dag 300–364 ≈ februar–april
(skreisesongen i M34). Leveår: 6000 tick (4 per spillår).

**For hver ny vare:** `goods.hpp`, `goods.json` (med `value`), `g_file_goods` for eldre lagringer,
`buildings_layer.Item` + kolonne i `items_atlas.png` (`build_items.py`), `GOOD_NAMES`, ressurslinja,
handelsvinduet og skipsfarten (`ship_plan`). Vareregnskapet (`books_ok`) må gå opp.

**For hver ny byggtype:** `buildings.json` **og** `default_building_types()` (se innspill 4: test som sammenligner),
`BUILD_CATEGORIES`/`BUILD_HELP`, tegning i `buildings_layer.gd`, røyktest.

**For hver ny hendelse:** norsk tekst i `take_events`, eventuell lyd i `EVENT_SOUNDS`, filter for bygdeboka (M50).

---

## M46 – Mål og scenarier

**Hvorfor:** Spillet har bare et tapsvilkår. Mål gir retning, og scenarier gir gjenspillbarhet. (Pilar 5, 6)

### Mål
Data i `game/data/goals.json` (sendes inn via `PeopleData` som de andre JSON-filene):
```json
[{"id": "ti_vintre", "name": "Ten winters", "text": "The settlement has lived through ten winters.", "kind": "winters", "target": 10},
 {"id": "hundre", "name": "A hundred souls", "text": "100 people living at once.", "kind": "alive", "target": 100},
 {"id": "kirke", "name": "A church of our own", "text": "The settlement has raised a church.", "kind": "built", "type": "kirke"},
 {"id": "tre_ledd", "name": "Three generations", "text": "A grandchild of a founder lives in the settlement.", "kind": "generation", "target": 3},
 {"id": "handel", "name": "Friends across the border", "text": "Relations with the neighbouring land are at least 60.", "kind": "trade_relation", "target": 60},
 {"id": "datter", "name": "The settlement grows", "text": "The settlement has founded a daughter settlement.", "kind": "daughters", "target": 1},
 {"id": "godt_forberedt", "name": "Well prepared", "text": "Food and firewood for 200 days when winter comes.", "kind": "winter_stock", "target": 200},
 {"id": "storgard", "name": "The big farm", "text": "A farmhouse with glass windows and a stove.", "kind": "fine_house"}]
```
Slag (`GoalKind` i C++): `winters` (antall dag 0 som er passert, fra år 1), `alive`, `built` (`has_done` på typen),
`generation` (generasjon = 1 for grunnleggere og innflyttere, ellers 1 + maks for foreldrene; avledet, regnes ved
behov), `trade_relation`, `daughters` (teller `send_settlers`), `winter_stock` (min(`food_days`, `firewood_days`) på
dag 210), `fine_house` (et ferdig `fine`-hus med `has_windows` og ovn).

- `goals_day()` i `new_day` (etter `mood_day`) sjekker mål som ikke er nådd. `goal_done_`: `std::vector<int64_t>`
  (tick, −1 = ikke nådd), lagres og hashes. Hendelse **49 `GoalReached`** (a = målets indeks).
- Ingen belønning i simuleringen (mål skal ikke endre balansen). Lyd og en egen varsellinje i Godot.
- Extension: `get_goals()` → `[{id, name, text, done, tick, progress}]` (`progress` 0–1 der det gir mening).

### Scenarier
Data i `game/data/scenarios.json`. Valg i hovedmenyen før «Nytt spill» (standard: «Fri bygd» = som i dag).
```json
{"id": "karrig_nordkyst", "name": "Barren North Coast",
 "text": "Eight settlers on a weather-beaten coast. There is plenty of fish – and little grain.",
 "region": "North Coast", "needs_sea": true, "founders": 8,
 "goods": {"korn": 40, "tommer": 20, "ved": 30}, "cows": 0, "first_year": "normal",
 "goals": ["ti_vintre", "datter"], "extra_goal": {"kind": "built", "type": "naust", "name": "Out to sea"}}
```
Forslag til fem: **Fri bygd**; **Karrig nordkyst**; **Flomdalen** (Flatbygdene, startsted der flomfaren innen 60 ruter
fra midten er over 0,5 – mål: flomvoll og ti vintre); **Etter uåret** (første år tvunget uår, halve lagre);
**Brattlendt fjordgard** (Fjordlandet, startsted med under 15 % flate ruter innen 100 ruter – mål: steingjerder og
storgarden).

- Valg av startsted: `map_view` går gjennom `get_start_sites()` og deretter landruter i fast rekkefølge til en rute
  oppfyller scenariets krav (region, hav, `SotsValley.get_check()`, fare). Deterministisk fra kartets seed.
- Simuleringen: `set_start_goods`/`set_start_cows` finnes; nytt `SettlementParams::founders` (antall) og
  `forced_first_year` (`YearKind`, −1 = av) brukt i `year_day` for år 1. Scenariets id og mål lagres i bygda
  (`scenario_id_`, liste over mål-id-er), så lastede spill viser riktige mål.
- Lagringsformat 38.

### Grensesnitt
- Vindu **«Mål»** (tast **O**, knapp i vindusraden): liste med hake, tekst og framdrift («63 av 100»).
- Når et mål nås: varsel, lyd (kirkeklokke eller fanfare fra `build_sounds.py`), og linje i hendelsesloggen.
- Tapsvinduet viser hvilke mål som ble nådd og hvor lenge bygda levde.

### Tester
Hvert slag nås i en testbygd (`debug_add_goods`, `debug_finish_building`); mål nås bare én gang; lagring/lasting
beholder `goal_done_`; scenario setter folk, varer og første år; samme kart + scenario gir samme startsted.

---

## M47 – Husbrann

**Hvorfor:** Gir byggeplanen en ny avveining: tett tun er varmt og kort å gå, men farlig. (Pilar 1, 2, 5)

### Regler
- **Antennelse:** hver dag om vinteren (dag 210–364) og i sein høst (dag 180–209 med `burning`) trekker
  `fire_rng_` for hvert *fyrt* tømmerhus (`burning` = true):
  `p = fire_base (0,0006) × grue (åpen grue 1,5; vedovn 0,5) × etasjer (2 → 1,3) × tørr kulde (temperatur < −15 °C → 1,5)`.
  Bygg med steinvegger (`stone_walls`) og bygg uten ildsted antennes aldri.
- **Brann i et bygg:** `Building::fire` (0–1, framdrift) og `fire_ticks`. Brannen vokser med `fire_grow` per tick
  (ca. 1 dag til nedbrent uten slukking).
- **Spredning:** én gang per spilltime (`ticks_per_day/24`) trekkes for hvert brennbart bygg innen
  `fire_spread_dist` (3 ruter, kant til kant) fra et bygg med `fire > 0,3`: `p = 0,12 × (1 − avstand/4)`.
  Brennbart = alle trebygg (hus, fjøs, låve, stabbur, sagbruk …), ikke åker, eng, voller, bro eller steinbygg.
  Snø på taket (`snow_cm > 30`) halverer spredningen.
- **Slukking:** nytt fellesarbeid **`WorkKind::Fire`**, alltid først (som høy prioritet, kan ikke slås av).
  Voksne innen 60 ruter går dit (`JobKind::FightFire`): henter vann ved nærmeste vann (innsjø, elv, hav eller **brønn**)
  og bærer det til brannen. Hvert levert spann senker `fire` med `fire_bucket` (0,04). Uten vann innen 40 ruter
  slår de med granbar: `fire_beat` (0,01 per arbeidsøkt).
- **Nedbrent** (`fire ≥ 1`): bygget blir `revet` som ved sammenfall, varene inne (`stock`, høy, korn) føres som tapt,
  grunnmuren står igjen (gjenbruk som ved riving med `reuse_foundation`). Folk i huset om natta da brannen startet:
  `fire_death` (5 %) hver, ellers redder de seg. Husstanden blir husløs (`house_homeless`).
- **Humør:** husstanden som mistet huset: **`MoodReason::Fire` (15)** −20 i 40 dager.

### Nytt bygg
**Brønn** (nr. 38, 1×1, 4 stein + 1 tømmer, arbeid 150, ingen arbeidsplasser): vannkilde for slukking og (M51)
reint vann. Teller som vann innen `well_reach` (40 ruter).

### Hendelser og lagring
50 `FireStarted` (a = bygg), 51 `FireOut` (a = bygg), 52 `BurnedDown` (a = bygg, b = døde). `DeathCause::Fire` (9).
Lagring: `fire`, `fire_ticks` per bygg, `fire_rng_`. Format 39.

### Grensesnitt
- Flammer og røyk i `buildings_layer` (oransje flimmer over taket, mer røyk enn `_draw_smoke`); varsel som pauser
  spillet når innstillingen er på (innspill 3); lyd: kirkeklokke i rask takt.
- Planvinduet: linje «Brannfare: X tømmerbygg innen 3 ruter – vurder avstand, brønn eller steinvegger».
- Overlegg «Brannfare» (sum av nabobygg innen 3 ruter per bygg) – valgfritt.

### Tester
Steinhus brenner aldri; spredning skjer til nabo innen 3 ruter og ikke til et bygg 6 ruter unna; slukking med brønn
redder bygget, uten vann brenner det ned; varene føres som tapt (`books_ok`); `fire_rng_` påvirker ikke `rng_`.

---

## M48 – Tørrfisk

**Hvorfor:** Nordkystens store handelsvare (designdokumentet lover den); i dag finnes hjellen bare som tegning. (Pilar 1, 2)

### Regler
- Ny vare **`Good::Stockfish`** (`torrfisk`, verdi 8, mat som aldri råtner og spises sist: legg den sist i
  `kFoodGoods`-rekkefølgen, eller gi maten en `eat_last`-markering).
- Nytt bygg **hjell** (nr. 39, 4×2, 6 tømmer, arbeid 200, ingen arbeidsplasser, må stå ute på vind: minst
  `hjell_open` 70 % av rutene innen 6 ruter uten skog og bygg). Kapasitet 40 fisk per hjell (skalert med areal).
- **Henging:** dag 300–364 og 0–20 bærer folk fisk fra fiskebu/naust/lager til hjellen (`JobKind::HangFish`,
  under `WorkKind::Haul`). Hver fisk på hjellen får tørketid.
- **Tørking:** `stockfish_days` 70 dager; en regndag teller 0,3, en tørr dag 1, frost 1. Ferdig fisk tas ned
  (`JobKind::TakeDownFish`) og blir **1 tørrfisk per 2 fisk** til lager.
- Fisk som henger på hjellen ved dag 150 og ikke er tørr nok (< 80 %), råtner (tap).
- Handel: kjøpmannen betaler fullt; skipsfarten flytter tørrfisk som mat.

### Lagring og grensesnitt
Bygg: `rack_fish`, `rack_dry` (snittet tørking), reservasjoner. Format 40 (`g_file_goods` for 21 varer).
Hjellen tegnes med fisk (gjenbruk tegningen fra fiskebua, flere rader jo mer som henger). Byggvinduet: «32 fisk
henger, 64 % tørr, ferdig om ca. 25 dager».

### Tester
2 fisk → 1 tørrfisk etter 70 tørre dager; regn forsinker; ikke henging om sommeren; råte ved dag 150; regnskapet går opp.

---

## M49 – Kolmile og tjære

**Hvorfor:** Jernet blir en kjede som tar skog, og Flatbygdene (store furuskoger) får en eksportvare. (Pilar 1, 3)

Nye varer **`Good::Charcoal`** (`kull`, verdi 1,5) og **`Good::Tar`** (`tjaere`, verdi 7).

### Kolmile
Nytt bygg (nr. 40, 3×3, ingen tømmer, arbeid 100, 1 arbeidsplass), et `mill`-bygg uten vann: `mill_in` tømmer,
`mill_out` kull, `mill_batch` 6 tømmer → `mill_yield` 4 kull, `mill_ticks` = 2 dager. Mila må passes: uten
kølbrenner på plass står den stille, og står den ubemannet mer enn en halv dag mens den brenner, går halve batchen tapt.

### Blesterovnen trenger kull
Generelt tillegg til `mill`-bygg: **`mill_extra`** (vare) og **`mill_extra_n`** (antall per batch), JSON
`"mill_extra": "kull", "mill_extra_n": 2`. Blesterovnen: 2 myrmalm + 2 kull → 1 jern. `FetchToMill` henter begge.
Parameter `iron_needs_charcoal` (standard sann) – testene for M28 kan slå den av.

### Tjærebrenneri
Nytt bygg (nr. 41, 3×3, 4 stein, arbeid 200, 1 arbeidsplass), `mill` uten vann: 5 tømmer → 1 tjære, 3 dager.
Krever furuskog: minst `tar_pine` 40 % barskog (`kVConifer`) innen 15 ruter.
**Bruk av tjære:** byggevalget **«tjærebredd»** (bit 24, `kOptTar`) for trebygg: 1 tjære per 10 ruter tak, levetid × 1,4.
Naust med tjære på lager (1 per år, trekkes dag 0) gir båtene 20 % bedre fangst (godt vedlikeholdte båter).

### Lagring og tester
Format 41 (23 varer). Tester: blesterovn uten kull står; med kull 2+2 → 1; mila taper halve batchen ubemannet;
tjærebrenneri avvises uten furuskog; `kOptTar` gir 1,4 × levetid.

---

## M50 – Bygdebok

**Hvorfor:** Knytter slekt (pilar 4) til en historie spilleren vil lese og dele. Lite simulering, mye sjarm.

### Krønike i simuleringen
Hendelsesloggen i Godot gjelder bare siden bygda ble åpnet. Bygdeboka trenger en varig krønike:
- `chronicle_`: `std::vector<ChronicleEntry>` `{tick, kind, a, b}`, lagres (format 42), hashes ikke, tak 20 000
  (eldste vanlige hendelser kuttes først, aldri grunnleggelse, dødsfall eller mål).
- Hvilke hendelser: grunnleggelse, fødsler, giftermål, dødsfall (med årsak), første ferdige bygg av hver type, alle
  hus og gårder, naturfarer, uår og gode år, ting og lover, kjøpmann (første gang og hvert tiende), mål (M46),
  brann (M47), datterbygder, farsott (M51), odelsskifter (M54). Filteret er en tabell `chronicle_kinds` i C++.

### Gårdsnavn
- Hvert tømmerhus/våningshus får et **gårdsnavn** når det blir ferdig: `farm_name` (indeks i en liste i
  `names.json`, `"farms"`), valgt deterministisk etter terrenget rundt: ved vann *Vik/Strand/Nes*, i li *Li/Bakken/Brekke*,
  høyt *Haugen/Rud/Lia*, flatt *Moen/Vollen/Jordet*, ellers *Tun/Gard*. Finnes navnet, får det forledd *Øvre/Nedre/Søndre/Nordre*
  etter beliggenhet, så *Vestre* osv. Lagres i bygget (format 42).
- Brukes i byggvinduet, i bygdeboka og (valgfritt, innstilling) som etternavn: «Ola Haugen» i stedet for «Ola Olsson».

### Selve boka (GDScript, `scripts/village_book.gd`)
Lages av `get_chronicle()`, slektstrærne, gravplassen og livshistoriene. Kapitler:
1. **Grunnleggelsen** – år 1, husstandene som kom, hva de hadde med.
2. **Gardene** – én side per gard: hvem som har bodd der, hvem som tok over (M54), ulykker.
3. **Slektene** – per grunnlegger: etterkommere i tre ledd, med fødsels- og dødsår.
4. **År for år** – årets slag (godt år/uår), fødte, døde, ting, store hendelser.
5. **Ulykker og farsotter** – flom, skred, brann, sykdom, med navn på de omkomne.
6. **Gravlagte** – alfabetisk, med dødsår og årsak.

Tekstene er setninger med variasjon («Våren år 3 kom flommen og tok to åkre på Moen.»), maler i
`game/data/book.json`. **Eksport:** HTML med enkel CSS til `user://bygdebok/<bygd>_år<N>.html` (skrives ut som PDF fra
nettleseren) og ren tekst. Knapp «Bygdebok» i bygdeoversikten; visning i et `RichTextLabel` med kapittelfaner.

### Tester
Krøniken overlever lagring; kuttet tar aldri dødsfall; samme lagring gir samme bok (byte for byte); gårdsnavn er
deterministiske og unike i bygda.

---

## M51 – Sykdom og farsott

*Ferdig (v0.81). Avvik: urtebua har ingen arbeidsplass; hendelsene er 57/58 (53/54 var tatt).*

**Hvorfor:** Gjør gensystemet (helse, arvelig svakhet) og trangboddhet merkbart. (Pilar 4, 2) Avhenger av M47 (brønn).

### Regler
- Per person `sick` (0 = frisk, 1 forkjølelse, 2 lungebetennelse, 3 blodgang, 4 farsott), `sick_days`, `sick_severity`.
  Ligger i `Needs` (hashes som rå bytes: bruk fyllfeltet `reserved_`, ingen hull) eller i `Person`.
- **Smitte** én gang per dag (`sick_rng_`) for friske:
  `p = sick_base (vinter 0,0015, ellers 0,0003)`
  `× trangt (personer per seng i huset > 1 → 1 + 2 × (forhold − 1); husløs × 3)`
  `× smittede i husstanden (+0,04 per syk)` `× kald (varme < 0,5 → 2)` `× ubegravde lik innen 40 ruter (+0,002 per lik)`
  `× egenskaper (frisk 0,5, sykelig 2) × alder (barn < 5 og eldre > 60: 1,5)`.
  Blodgang (3) bare om sommeren og bare når husstanden ikke har brønn innen `well_reach` og henter vann fra stillestående vann.
- **Forløp:** 5–15 dager. Den syke arbeider ikke (hviler hjemme), helsen synker med `severity × 0,03` per dag
  (lungebetennelse og farsott høyere). Helse 0 → død, **`DeathCause::Sickness` (10)**. Frisk igjen → ingen ny smitte
  av samme slag på 60 dager.
- **Farsott:** høyst én gang per `epidemic_min_years` (8) år, startes av skip eller kjøpmann (M38/M39) med `p = 0,1`
  per besøk når bygda har minst 30 innbyggere. I 40 dager er smitten for alle × 5.
- **Mottiltak:** nytt bygg **urtebu** (nr. 42, 2×2, 6 tømmer, 1 arbeidsplass, «klok kone»): syke innen 60 ruter
  har −30 % alvorlighet og blir friske 30 % raskere. Gravlegging (M23) og brønn (M47) senker smitten.
- **Humør:** **`MoodReason::Sickness` (16)** −5 når noen i husstanden er syke.

### Hendelser, lagring, grensesnitt
53 `EpidemicStarted`, 54 `EpidemicEnded`. Format 43. Personvinduet: «Syk: lungebetennelse (dag 4 av ca. 9)»; figuren
ligger/sitter (bruk stå-bildet med blek farge); varsellinja «4 syke»; oversikten: syke nå, døde av sykdom i år.

### Tester
Trangboddhet øker smitten målbart over 200 simulerte dager; «frisk» halverer; brønn fjerner blodgang; urtebu
forkorter forløpet; farsott kommer ikke før 30 innbyggere og ikke oftere enn hvert 8. år.

---

## M52 – Rovdyr

*Ferdig (v0.82). Avvik: hendelsene er 59/60; folk nær fjøset verner også (30 %); ulvehylet er ikke laget.*

**Hvorfor:** Naturen som motstander også i utmarka; gir jakta og seterlivet en ny side. (Pilar 1, 3)

### Regler
- **Rovdyrtrykk** per dal: `wolf_pressure` og `bear_pressure` (0–1), regnet ved `start` fra dalen (andel skog,
  vilt i `elk`/`reindeer`, avstand til riksgrensen for ulv, nord og fjell for bjørn) – uten RNG, lagres. Endrer ikke dalen
  (ingen ny fingeravtrykk-endring).
- **Angrep** én gang per dag om sommeren (dag 60–149) for hver seter og hvert fjøs med dyr på beite (`predator_rng_`):
  `p = pressure × 0,02 × (1 − vern)`. Ulv tar 1–3 sauer/geiter, bjørn 1 ku eller 1–2 sauer. Om vinteren: ulv kan ta dyr
  fra et fjøs uten folk innen 30 ruter om natta (`p = wolf_pressure × 0,003`).
- **Vern:** budeie på setra (finnes) gir 0,3; **gjeterhund** (kjøpes av kjøpmannen, ny vare `hund`, eller fås av
  innflyttere) gir 0,4 per seter; **ulvegrav** (nytt bygg nr. 43, 2×2, 3 stein, arbeid 300) innen 80 ruter gir 0,3.
  Vern legges sammen, høyst 0,9.
- **Jakt på rovdyr:** jegerbuer (M29) senker trykket med `hunt_predator` (0,001 per jegerdag), og en felt bjørn gir 3 skinn
  og 4 kjøtt. Trykket vokser tilbake mot utgangsverdien med 0,0005 per dag.

### Hendelser, lagring, grensesnitt
55 `PredatorAttack` (a = dyreslag, b = antall), 56 `PredatorKilled` (a = 0 ulv / 1 bjørn). Format 44.
Setervinduet: «Rovdyr: ulv høy, bjørn lav – vern 30 %». Bygdeoversikten: dyr tatt av rovdyr i år. Lyd: ulvehyl om natta
i nærheten av setra når ulvetrykket er høyt.

### Tester
Ingen angrep med trykk 0; vern 0,9 gir nær null; jakt senker trykket; trykket vokser tilbake; dyretall går ikke under 0.

---

## M53 – Ferdigheter som øves

*Ferdig (v0.83). Avvik: tempoet gis som ekstra tick (opptil en tredjedel ved nivå 100); ferdighetene vises som tall, ikke søyler; ved likt nivå får den nærmeste arbeidsplassen.*

**Hvorfor:** Livshistorien teller allerede arbeidet; la det gjøre folk flinkere. (Pilar 4, 3)

### Regler
- Seks ferdigheter per person (`Person::skills[6]`, `uint8_t` 0–100): **hogst** (felle, kløyve), **jordbruk** (så, skjære,
  slå), **bygging** (bygge, reparere), **håndverk** (kvern, sag, vev, smie, blesterovn), **fangst** (fiske, jakt), **stell**
  (fjøs, seter).
- **Øving:** hver fullført arbeidsøkt (`finish_work`) gir 1 poeng i ferdigheten jobben hører til; nivået øker med 1 når
  poengene når `10 + nivå` (avtakende vekst). Poengene ligger i `PersonLog` (finnes) eller eget felt.
- **Virkning:** arbeidstempo × (1 + 0,4 × nivå/100), ganges med egenskapene (sterk, flink med hendene) og verktøy.
- **Arv og læring:** ved 15 leveår (ungdom blir voksen) får personen 25 % av den beste forelderens nivå i hver ferdighet;
  skolestue (M45) gir i tillegg +10 i håndverk og bygging.
- **Arbeidsfordeling:** når et bygg trenger arbeider (automatisk utvalg), velges den ledige med høyest nivå i bygget
  sin ferdighet (lik → lavest id).

### Lagring, grensesnitt, tester
Format 45 (`skills` og poeng). Personvinduet: seks små søyler; livshistorien: «Ble dyktig tømmerhogger år 6» (ny
`LifeKind::Skilled` (11) ved nivå 50 og 80). Tester: tempo stiger; arv ved 15 år; utvalget velger den flinkeste.

---

## M54 – Odel og kår

*Ferdig (v0.84). Avvik: hendelsen er 61 (57 var tatt); skiftet krever også at arvingens ektefelle bor i huset; arveregelen settes direkte (ikke som kommando) fra tinget-vinduet; kårfolk kan ha arbeid ved fjøs og dyr (stell), ellers bare egne gjøremål.*

**Hvorfor:** Garden går i arv, de gamle får kår – slekt (pilar 4) blir synlig i hvem som bor hvor.

### Regler
- **Arving:** eldste levende barn som bor i bygda (innstilling: «eldste barn», standard, eller «eldste sønn», historisk).
- **Generasjonsskifte:** når arvingen gifter seg, og minst én av foreldrene er over `retire_age` (55 leveår): arvingens nye
  husstand tar over huset (`Building::household`), foreldrene blir **kårfolk**. Finnes en **kårstue** (nytt bygg nr. 44, 2×3,
  10 tømmer, 2 senger) innen 20 ruter fra huset, flytter de dit; ellers blir de innerster i huset (finnes, `lodgers`).
- **Kår:** kårfolk arbeider ikke med tungt arbeid (bare stell og lett arbeid), og får **`MoodReason::Kaar` (17)**: +6 med egen
  kårstue og mat og ved for over 20 dager, −6 uten kårstue.
- **Søsken som ikke arver:** gifter de seg, trenger de nytt hus (som i dag) og regnes som husmenn til de har det.
- **Dødsfall:** dør begge eierne uten skifte, går huset til arvingens husstand om den bor i bygda, ellers blir det boende
  den som er igjen (som i dag).

### Hendelser, lagring, grensesnitt, tester
57 `FarmTaken` (a = hus, b = arving). `LifeKind::TookFarm` (12), `LifeKind::Retired` (13). Format 46 (`kaar` per person,
`heir_rule`). Byggvinduet: «Odelsgarden til X. Arving: Y (14 år)». Tester: skiftet skjer ved giftermål og alder;
kårfolk flytter til kårstue; arv ved dødsfall; søsken blir husmenn.

---

## M55 – Høytider

**Hvorfor:** Noe å spare til gjennom året, og et pusterom i vinteren. (Pilar 2, 4)

### Regler
| Høytid | Dager | Krav | Virkning |
|---|---|---|---|
| **Jul** | 262–268 | 2 korn per voksen til juleøl (tas dag 255), mat for minst 30 dager | 7 dager uten annet arbeid enn mat, ved, dyrestell og gravferd; folk spiser × 1,5; humør +15, synker 1 per dag i 20 dager etter |
| **Sankthans** | 78 | ingen | én dag fri, bål ved vann, +6 |
| **Slåttegilde** | første tørre dag etter at all slått er i hus (tidligst dag 130) | 1 ost eller kjøtt per husstand | én dag fri, +8 |

- Ikke nok til jul: «fattig jul» – **`MoodReason::Holiday` (18)** −8 i 20 dager i stedet for +15.
- Partnervalg (M6) er × 3 i høytidsdagene.
- Spilleren kan slå hver høytid av i «Tinget»-vinduet (som en sedvane): `holidays_on_` (bitsett), lagres og hashes.

### Hendelser, lagring, grensesnitt, tester
58 `HolidayStarted` (a = slag), 59 `PoorHoliday`. Format 47. Klokka viser «Jul»; lys i vinduene i juledagene
(gult skjær i `buildings_layer` for hus med glass), bål ved sankthans. Tester: arbeidet stopper i julen men dyra stelles;
korn trekkes; fattig jul gir minus; av i tinget gir ingen høytid.

*Ferdig (v0.87). Avvik: hendelsene er 63 `HolidayStarted` og 64 `PoorHoliday` (58/59 var tatt), lagringsformat 48; slåttegildet godtar en blanding av ost og kjøtt; høytidene slås av direkte fra tinget-vinduet (ikke som kommando).*

---

## M56 – Fløting

**Hvorfor:** Elvene blir en ferdselsvei for tømmer i vårflommen. (Pilar 1, 2)

### Regler
- **Fløtingsplass:** en tømmerhogst med elv innen 20 ruter der vannføringen er minst `float_min_flow` (60) kan sette
  «fløt tømmeret» (knapp i byggvinduet). Da bærer hoggerne stokkene til nærmeste slik elverute (`JobKind::DropLogs`)
  i stedet for til lageret, i fløtingstida.
- **Fløtingstid:** vårflommen, dag 15–50 (bare når isen er gått og snøen smelter, `snow_cm` synkende), og etter tre
  regndager på rad om sommeren.
- **Drift:** stokkene følger elva nedover (D8-mottakerne regnet fra `height_m` ved `start`, avledet, ikke lagret) med
  `float_speed` 2 ruter per tick, i grupper (`floating_`: liste {rute, antall}). 2 % tapes per 100 ruter (setter seg fast).
- **Lense:** nytt bygg nr. 45 over en elv (som bro: ender på land, `bridge_problem`-reglene), 6 tømmer, 1 arbeidsplass.
  Stokker som når lensa, blir liggende som bakkevarer ved lensa og bæres til lager av lensearbeideren og bærerne.
  Stokker som går forbi alle lenser, eller ut av dalen, er tapt.
- Stokker i elva utenfor fløtingstida blir liggende (fast) til neste fløtingstid.

### Hendelser, lagring, grensesnitt, tester
60 `FloatingDone` (a = kom fram, b = tapt) når fløtingstida slutter. Format 48 (`floating_`, fløtingsvalg per hogst).
Stokkene tegnes som små brune streker langs elva. Tester: stokker kommer fram til lensa; uten lense tapes de; ingen
fløting om vinteren; regnskapet går opp (tap føres).

*Ferdig (v0.88). Avvik: `float_min_flow` er 4, ikke 60 – de fleste daler har bare bekker (høyst 5–10), og med 60 kunne nesten
ingen fløte; lensa står på elvebredden (innen 3 ruter fra fløtingsvannet, ikke over elva som en bro) og fanger stokkene i
vannrutene innen 3 + 4 ruter; mottakerne går fra utløpene (hav eller kanten av dalen) oppover gjennom elv og innsjø, så
stokkene driver også over innsjøer; tapet regnes uten tilfeldighet (2 % per 100 ruter som akkumulert brøk); hendelsen er 65
og lagringsformatet 49; vårflommen krever døgntemperatur over 0 °C i stedet for synkende snødybde.*

---

## M57 – Vintervei

**Hvorfor:** Vinteren blir mer enn en trussel: is og snø åpner nye veier. (Pilar 1, 2)

### Regler
- **Is på innsjøer og myr:** islegging når døgntemperaturen (finnes, `temperature`) har vært under −2 °C i 10 dager på rad;
  isgang etter 5 dager over +2 °C. Elveruter med vannføring over `ice_max_flow` (40) fryser ikke. Gjenbruk islegginga for
  fiske (M14), så de to er samme tilstand.
- **Kostnadskart:** når isen er trygg, blir innsjøruter gåbare med kostnad `ice` (0,8 × `base`), og myrruter får `base`
  (i stedet for `bog`). Ved islegging og isgang bygges `cost_` for de berørte rutene om og `relabel_regions()` kjøres (som
  ved bro). Ved isgang reddes folk på isen (`rescue_agents`).
- **Usikker is:** de første og siste 7 dagene av isperioden er isen usikker: gåbar, men hver person som står på en isrute
  trekker én gang per dag (`ice_rng_`) `p = 0,004` for å gå gjennom: **`DeathCause::Drowned` (11)**. Veisøket unngår usikker is
  når det finnes vei innen 1,5 × lengden.
- **Slede:** med minst 20 cm snø og hest i stallen (M35) bærer folk tømmer, ved og stein dobbelt så mye (én hest per fire bærere).
  Gir den gamle skikken med vinterhogst og tømmerkjøring en grunn.

### Hendelser, lagring, grensesnitt, tester
61 `IceSafe`, 62 `IceBreaking` (varsel 3 dager før ventet isgang ut fra varselet). Format 49 (istilstand, dager i strekk,
`ice_rng_`). Isen tegnes i terrengshaderen (lys blågrå over vann når `ice` = 1, som snøen). Tester: islegging etter 10
kalde dager; vei over isen kortere enn rundt; isgang redder folk; usikker is kan ta liv; slede dobler bæring.

*Ferdig (v0.89). Avvik: hendelsene er 66 `IceSafe` og 67 `IceBreaking` (61/62 var tatt), dødsårsaken er 11, lagringsformatet 50;
veisøket unngår usikker is med 3 × kostnad i stedet for en egen regel om 1,5 × lengden; den siste usikre uka regnes fra
varselet (milde dager i vente) og fra første milde dag; frossen myr får `base` pluss skog, ikke mindre enn før; med slede
dobles bæringen fra lager til tomt, ved til husene og stein fra bruddet (stokkene fra skogen bæres fortsatt én og én);
store elver fryser bare langs kantene (der vannføringen er lav), og terrengshaderen får vannføringen så bildet stemmer;
ved isgang havner også stokker og døde på isen på land, og ei bro kan ikke ende ute på isen.*

---

## Oppsummering: nye numre (hvis kodet i rekkefølgen over)

| Milepæl | Format | Hendelser | Dødsårsak | Humør | Varer | Bygg (nr.) |
|---|---|---|---|---|---|---|
| M46 Mål og scenarier | 38 | 49 | – | – | – | – |
| M47 Husbrann | 39 | 50–52 | 9 Brann | 15 Brann | – | 38 brønn |
| M48 Tørrfisk | 40 | – | – | – | 21 tørrfisk | 39 hjell |
| M49 Kolmile og tjære | 41 | – | – | – | 22 kull, 23 tjære | 40 kolmile, 41 tjærebrenneri |
| M50 Bygdebok | 42 | – | – | – | – | – |
| M51 Sykdom | 43 | 53–54 | 10 Sykdom | 16 Sykdom | – | 42 urtebu |
| M52 Rovdyr | 44 | 55–56 | – | – | 24 hund | 43 ulvegrav |
| M53 Ferdigheter | 45 | – | – | – | – | – |
| M54 Odel og kår | 46 | 57 | – | 17 Kår | – | 44 kårstue |
| M55 Høytider | 47 | 58–59 | – | 18 Høytid | – | – |
| M56 Fløting | 48 | 60 | – | – | – | 45 lense |
| M57 Vintervei | 49 | 61–62 | 11 Druknet | – | – | – |

`LifeKind`: 11 `Skilled` (M53), 12 `TookFarm`, 13 `Retired` (M54). `JobKind` (sist i lista): `FightFire` (M47),
`HangFish`, `TakeDownFish` (M48), `DropLogs` (M56). `WorkKind` (foran `Count`): `Fire` (M47, alltid først).
