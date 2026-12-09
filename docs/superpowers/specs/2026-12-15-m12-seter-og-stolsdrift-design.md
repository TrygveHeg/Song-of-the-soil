# M12 – Seter og stølsdrift (design)

*15. desember 2026. Bygger på M9 (kyr, fjøs, slåtteng, ost), M10 (høyonn) og M11 (byggevalg og forfall), og på
`docs/designdokument.md` (v0.17), milepæl 13: «Kyrne på fjellbeite om sommeren, slik at bygda kan slå høy på
heimebøen.» Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de er merket *(Claudes valg)*.*

## Hensikt
I dag gir kyrne melk hele sommeren uten å spise noe, og slåttenga gir like mye høy uansett hvor mange kyr bygda
har. Da er det ingen grunn til å drive seter. I virkeligheten beitet kyrne på heimebøen om våren og sommeren, og
graset de åt, ble ikke til vinterhøy. Derfor ble buskapen ført til setra i utmarka midt på sommeren («buføring»),
der budeia mjølket og ystet, og ført hjem igjen om høsten («heimføring»). M12 gir dette et valg med pris og
gevinst: kyr hjemme om sommeren beiter ned slåttenga, kyr på setra gir mer melk, men setra må ligge langt unna,
og budeia og osten må gå den lange veien.

## Mål
1. **Beite hjemme**: fra sommerens første dag og til vinteren beiter kyr som er hjemme (i fjøs eller løse), på
   slåttengene. Graset de spiser, blir ikke høy.
2. **Seter**: en ny byggtype i utmarka, minst 60 ruter fra startlageret. Den har plass til kyr, arbeidsplasser
   for budeier og en oststakk.
3. **Buføring og heimføring**: første sommerdag (dag 60, etter kalvingen) flytter kyr fra fjøsene til setrene så
   langt det er plass; første høstdag (dag 150) går de hjem til fjøsene (eller blir løse om det ikke er plass).
4. **Melk på setra**: kyr på setra gir 1,5 ganger så mye melk som hjemme. Budeiene yster på setra, og osten
   bæres ned til lager av arbeidsfolk.
5. Godot: setra i byggemenyen med grunn når plassen er for nær; byggpanel for setra; «Beitet» i panelet for
   slåttenga; kyr på setra i «Bygda»; hendelser for buføring og heimføring; tegning av setra med kyr.

## Ikke-mål
- Høyde over havet som krav (dalkartene er nesten flate; det høyeste punktet ligger 10–80 m over bygda).
- Budeier som bor på setra (hus der oppe), egne seterveier, sel og fjøs som to bygg.
- Utmarksslått, lauving, beite som tømmes eller vokser (beitet på setra er ubegrenset).
- Geiter, sauer og andre dyr (parkert).
- Melk som vare (melk er fortsatt ikke en vare; den blir ost der den mjølkes).

## Anti-mål
- **Regnskapet ryker**: `books_ok()` holder; avbeitet gras er aldri produsert, så det føres ikke.
- **Ulik simulering etter lasting**: nye felt lagres og hashes; lagringsformat versjon 6.
- **Gamle tester mister poenget**: tester som måler M9/M10-mekanikk (høy per eng, høyonn i hus) skal fortsatt
  måle det; der beite forstyrrer, setter testen `graze_per_cow_day = 0` og det føres som en avgjørelse.
- **Ingen seter = ingen høy**: uten seter skal bygda fortsatt få høy, bare mindre.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hva gjør setra verdt det | **Beite hjemme spiser av slåttenga** + **mer melk på setra**. *(Claudes valg)* | Bare mer melk: setra blir en ostefabrikk uten sammenheng med høyonna. Bare beite: ingen gevinst for de som ikke har eng. |
| Hvor setra kan stå | **Minst `seter_min_dist` (60) ruter fra opphavet** (Chebyshev, nærmeste rute i fotavtrykket), ellers vanlige plasseringsregler. *(Claudes valg)* | Høyde over bygda: dalkartene har nesten ingen stigning (sjekket for frø 42, alle startdaler). Vegetasjon/åpen mark: ekstra regler uten spillverdi nå. |
| Hvordan beitet virker | **Avbeitet andel per slåtteng** (`grazed`, 0–1): hver beitedag spiser hjemmekyrne `graze_per_cow_day` (0,5) gras hver, fordelt likt på alle ruter med gras som står (modent eller voksende) på alle slåttenger; slått gir `avling × (1 − grazed)`. *(Claudes valg)* | Kyr som egne figurer som går og beiter: dyrt og uten mer spill. |
| Hvem flytter | **Hele fjøs tømmes i id-rekkefølge** til setrene er fulle (løse kyr først). Hjem: til fjøs med plass i id-rekkefølge, resten løse. *(Claudes valg)* | Spilleren velger kyr per fjøs: mer UI uten mer valg. |
| Melk og ost | **Setra er et fjøs uten høy** (`cows_capacity`, `stack_capacity`, `milk_ticks`, arbeidsplasser) med melkefaktor 1,5; budeiene yster med vanlig `Milk`-jobb; osten hentes av arbeidsfolk som fra fjøs. *(Claudes valg)* | Melk som vare som bæres ned: ny vare og nye jobber for lite gevinst. |

## Detaljer

### Byggtypen seter
- JSON: `{"id": "seter", "name": "Seter", "w": 3, "h": 3, "min_w": 3, "max_w": 5, "min_h": 3, "max_h": 4,
  "cost_timber": 12, "work": 400, "slots": 2, "walkable": false, "cows_capacity": 8, "stack_capacity": 30,
  "milk_ticks": 60, "seter": true}`. *(Claudes valg)*
- `BuildingType::seter` (bool). Setra er et tømmerbygg: den forfaller og kan få grunnmur (M11).
- `seter_ok(type, x, y, w, h)`: for typer med `seter` er avstanden (Chebyshev) fra opphavet `(ox_, oy_)` til
  nærmeste rute i fotavtrykket minst `p_.seter_min_dist` (60). `can_place` krever den. Grunn i Godot: «for nær
  bygda (setra må stå minst 60 ruter unna)».

### Beite hjemme
- Beitedager: dag `p_.graze_start` (60) til og med dag 209 (alt utenom vinter og vår).
- Hjemmekyr = kyr i ferdige fjøs (ikke seter) + løse kyr.
- Hver beitedag i `barn_day` (etter buføringen): `G = hjemmekyr × p_.graze_per_cow_day`. Stående ruter `S` =
  ruter på ferdige slåttenger som er modne (`Ripe`), eller brakk før modningsdagen (graset vokser). Er `S > 0`:
  hver slåtteng med stående ruter får `grazed = min(1, grazed + G / (S × yield_per_tile))`.
- Slått (`finish_work`, Harvest på slåtteng): `n = lround(yield_per_tile × fertility × (1 − grazed))`; er `n ≤ 0`
  blir ruta brakk uten avling (graset er spist). Åker (korn) er uendret (`max(1, …)` som før).
- `grazed` nullstilles dag 0.
- `Building::grazed` (float).

### Buføring og heimføring
- `barn_day` dag `p_.buforing_day` (60), etter kalvingen: for hver ferdig seter i id-rekkefølge fylles plassen
  (`cows_capacity_of(b) − b.cows`) med løse kyr først, så fra ferdige fjøs i id-rekkefølge. Hendelse
  `CowsToSeter = 12` (a = seter, b = antall) når antallet > 0.
- Dag `p_.heimforing_day` (150): for hver seter i id-rekkefølge går kyrne til ferdige fjøs med plass i
  id-rekkefølge; resten blir løse. Hendelse `CowsHome = 13` (a = seter, b = antall).
- Setra er aldri med i: løse kyr som flytter inn (steg 1), vinterfôring, kalving, henting av høy.
- Riving eller sammenfall av setra: kyrne blir løse (som fjøs, M9/M11).

### Melk på setra
- Steg 4 i `barn_day`: melk per dag = `kyr × cheese_per_cow_day × (seter ? p_.seter_milk_factor : 1)` (1,5).
- Budeiene (arbeidere på setra) bruker `job_barn` (ingen høy å hente, `hay_capacity` er 0): de yster. Osten i
  setras stakk hentes av `job_from_barn` som fra fjøs.

### Oversikt, lagring og hash
- `Overview::cows_seter` (kyr på setre). `cows` er fortsatt alle kyr.
- `kSaveVersion = 6`; `grazed` lagres og hashes. Lagring fra M11 (versjon 5) avvises.

### Godot
- Extension: byggtyper har `seter`; bygg har `seter`, `grazed`; `get_overview()` har `cows_seter`; hendelser
  «Buføring: 6 kyr til Seter 5» og «Heimføring: 6 kyr hjem fra Seter 5»; oppgavetekst «budeie ved Seter 5».
- Byggpanel for setra: «Kyr: 6/8 (på setra dag 61–150)», «Ost i stakken: n/30». Slåtteng: «Beitet: 30 %» når
  `grazed > 0`.
- «Bygda»: «Kyr: 12 (6 på setra, 0 uten fjøs)».
- Tegning: setra som lite hus med torvtak og et gjerde rundt, kyrne ved siden av.

## Testing
- Kjerne: seter for nær gir `can_place == false`, langt unna `true`; buføring fyller setra (løse kyr først, så
  fjøs i id-rekkefølge) og hendelse; heimføring til fjøs med plass, resten løse; beite: slåtteng med fire
  hjemmekyr gir mindre høy enn uten kyr, og med kyrne på setra like mye som uten kyr; `grazed` nullstilles dag 0;
  melk på setra 1,5×; budeie yster og osten kommer til lager; sammenfall av seter med kyr; lagring rundt, versjon
  5 avvises; `books_ok()` gjennom en sommer.
- Godot: røyktest (nye felt, kostnad for seter), flyttest (grunn for nær bygda, setrepanel, «Bygda»).

## Avklaringer etter byggersjekk
1. **Hvor mye høy beitet tar**: `graze_per_cow_day` 0,5 står. Mål: én slåtteng (8×8) med fire kyr hjemme hele
   sommeren gir 40–85 % av høyet den gir uten kyr (et sted mellom en sjettedel og drøyt halvparten tapt), og
   aldri 0. Med kyrne på setra fra dag 60 gir den minst 95 %. Testen vokter dette anti-målet. *(Claudes valg)*
2. **Budeiene** følger vanlig regel for arbeidsplasser (som i SoS): har setra ingenting å gjøre, tar de
   arbeidsfolk-jobber. Med 8 kyr kommer ≈ 3 melk per dag mot ≈ 1,1 ystet per budeie per dag, så de er stort
   sett opptatt. Osten hentes som fra fjøs (nærmeste stakk). *(Claudes valg)*
3. **Buføring hver dag i seterperioden** (dag 60–149), ikke bare dag 60: en seter med ledig plass fylles (løse
   kyr først, så fjøs i id-rekkefølge). En seter som blir ferdig midt på sommeren, får kyr dagen etter.
   Hendelsen kommer bare når noen flytter. *(Claudes valg)*
4. **Setra må kunne nås**: `seter_ok` krever at fotavtrykket ligger i bygdas område (`home_region_`). Grunn i
   Godot: «kan ikke nås fra bygda». *(Claudes valg)*
5. **Dager i panelet** vises fra 1 (som resten av Godot-grensesnittet), så «på setra dag 61–150» tilsvarer
   dag 60–149 i kjernen. Setra legges både i `buildings.cpp` (standardtypene) og `buildings.json`, og rives
   ikke med ost i stakken («Setra har ost i stakken»). *(Claudes valg)*
