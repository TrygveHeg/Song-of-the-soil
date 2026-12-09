# M9 – Husdyr og høy (design)

*12. desember 2026. Bygger på M8 (`docs/superpowers/specs/2026-12-11-m8-stein-og-lagerbygg-design.md`)
og `docs/designdokument.md` (v0.12). Trygve har bedt Claude ta uklare valg selv med Songs of Syx (SoS) som
rettesnor; alle slike valg er merket *(Claudes valg)*.*

## Hensikt
MVP-lista er ferdig. Designdokumentet peker på «Seter og stølsdrift» som første kandidat etter MVP, men en
seter er ingenting uten dyr. M9 legger grunnen: **kyr i fjøs, slått av høy om sommeren og ost som mat**.
Det gir året en ny syklus (pilar 2: høyet må i hus før vinteren, ellers dør dyrene), en ny matkilde som ikke
svinner, og en ny grunn til å lese landskapet (pilar 1: slåtteng trenger vekstsesong, men mindre enn åker).
Setra (kyrne på fjellbeite om sommeren) blir M10. I SoS er dyrehold en egen produksjonskjede (beite/dyr →
vare); her er kjeden høy → kyr → ost.

## Mål
1. **To nye varer**: `hoy` (Høy, vekt 2, bæres 4) og `ost` (Ost, vekt 1, bæres 4). Ost er mat.
2. **Slåtteng** (`slatteng`, 8×8, 0 tømmer, 4 arbeidere): en åker uten såing. Graset er modent på én dag
   om sommeren, arbeiderne slår rute for rute til en høystakk, og bærere tar høyet til lager.
3. **Fjøs** (`fjos`, 4×3, 20 tømmer, 2 arbeidere): rom til 6 kyr og 60 høy. Om vinteren eter kyrne høy;
   uten høy sulter de og dør. Mette kyr gir melk som arbeiderne gjør til ost i en stakk.
4. **Kyr**: bygda starter med 4 kyr uten fjøs. Kyrne flytter inn når et fjøs er ferdig. Hver vår får
   mette kyr kalver.
5. **Folk spiser ost** som korn (ett måltid = 1 ost), fra nærmeste lager med korn eller ost.
6. Godot: byggemeny, ressurslinje (høy, ost, kyr), «Bygda» (kyr, høy, høydager), byggpanel for fjøs og
   slåtteng, tegning av fjøs, slåtteng og kyr, hendelser for kalver og døde kyr.

## Ikke-mål
- Setra og fjellbeite (M10), geiter, sauer, griser, hester, slakt, kjøtt, ull, skinn.
- Kyr som går rundt som egne figurer med veisøk; kyrne er et tall per fjøs (pluss løse kyr).
- Beite som tømmes; kyr som trenger beiteareal om sommeren.
- Melk som egen vare, smør, ysting som eget bygg.
- Svinn på høy og ost.

## Anti-mål
- **Balansen ryker**: M7-balansetesten (frø 42) skal holde. Kyrne er et tillegg; en bygd som overser dem
  skal klare seg like godt som før (bare kyrne dør).
- **Regnskapet ryker**: `books_ok()` skal holde med høy og ost (produsert ved slått og ysting, brukt når
  kyr og folk eter, tapt ved død og riving).
- **Ulik simulering etter lasting**: alle nye felt lagres og hashes; lagringsformat versjon 3.
- Logikk i GDScript, ikke-determinisme, ticks over 4 ms – som før.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan kyr finnes | **Et tall per fjøs** (`cows`) og et tall for løse kyr i bygda (`loose_cows_`). Tegnes som prikker ved fjøset. *(Claudes valg)* | Kyr som agenter med veisøk: mye kode, ytelse, og ingen spillverdi før beite/seter. |
| Hvordan høy lages | **Slåtteng = åker uten såing** (`field` + `meadow`): alle ruter blir modne samme dag, arbeiderne slår dem som høsting, høyet går i stakken (`grain_stack`, nå «avlingsstakk») og bæres med `HaulFromStack`. *(Claudes valg)* | Eget beitesystem med gressvekst per rute: mer kode, samme spill. |
| Når kyrne trenger høy | **Bare om vinteren** (dag 210–364): da står de inne. Resten av året beiter de fritt. *(Claudes valg)* | Høy også om våren: bygda starter dag 0 om våren og ville miste kyrne før første sommer. |
| Hvordan høy kommer til fjøset | **Fjøsets arbeidere henter høy** fra nærmeste lager eller slåttengstakk (som vedskjulet henter tømmer). *(Claudes valg)* | Ledige bærere som for ved til hus: fjøset konkurrerer da med alt annet bærearbeid. |
| Ost som mat | **Lik korn**: 1 ost = ett måltid; folk går til nærmeste lager med korn eller ost. *(Claudes valg)* | Kosthold med variasjon og humør: humør finnes ikke ennå. |

## Detaljer

### Varer
- `Good::Hay = 4`, `Good::Cheese = 5`, `kGoodCount = 6`. `goods.json` og `default_goods()`:
  `{"id": "hoy", "name": "Høy", "weight": 2, "carry": 4}`, `{"id": "ost", "name": "Ost", "weight": 1, "carry": 4}`.
- `start_goods` får to nuller til: `{30, 40, 900, 0, 0, 0}`.
- Høy og ost ligger aldri på bakken. Dør en som bærer høy eller ost, er det tapt (som ved og korn i dag).
- **Kornlåven tar imot høy** i tillegg til korn (`accepts: ["korn", "hoy"]`): låven er der høyet ligger.
  Stabburet tar bare korn. *(Claudes valg)*

### Byggtyper (nye felt i `BuildingType`, `buildings.json` og `default_building_types()`)
- `meadow` (bool): slåtteng. Krever `field = true`. Avlingen er høy i stedet for korn.
- `crop_good()` (metode): `Hay` når `meadow`, ellers `Grain`.
- `cows_capacity`, `hay_capacity`, `milk_ticks` (int, 0 som standard): fjøs når `cows_capacity > 0`.
- **slatteng**: «Slåtteng», 8×8, 0 tømmer, arbeid 0, 4 plasser, gåbar, `field`, `meadow`,
  `crop_days` 60, `harvest_ticks` 20 (slått per rute), `yield_per_tile` 4, `stack_capacity` 200,
  `sow_ticks` 0.
- **fjos**: «Fjøs», 4×3, 20 tømmer, arbeid 500, 2 plasser, ikke gåbar, `cows_capacity` 6,
  `hay_capacity` 60, `milk_ticks` 60, `stack_capacity` 20 (ost).

### Slåtteng
- Plassering som åker: `field_ok` (snitt `grow_days` ≥ `crop_days` + `field_margin_days`, altså 70 mot
  åkerens 90). Frostdag som åker.
- Ingen såing. Dag `field_start_day + crop_days` (dag 80) blir alle brakkruter modne (`Ripe`). Arbeiderne
  slår modne ruter (`Harvest`, `harvest_ticks`), og ruta gir `max(1, round(yield_per_tile × fertilitet))`
  høy til stakken (produsert). Frostdagen tar det som står (hendelsen `FrostLoss` som for åker).
- Ledige bærere tar høy fra stakken til nærmeste lager som tar høy (`job_from_field`, med varen fra
  `crop_good()`). Svinn gjelder bare korn: slåttengstakken svinner ikke.

### Fjøs og kyr
- Nye felt i `Building`: `cows`, `hay`, `hay_reserved_in`, `hay_acc` (float), `milk_acc` (float),
  `milk_ready`, `milk_reserved`, `cheese_stack`, `cheese_stack_reserved`, `hungry_days`.
- Nye felt i `Settlement`: `loose_cows_` (start `p_.start_cows` = 4), `calves_year_`, `cows_died_year_`
  (nullstilles dag 0 som fødsler og dødsfall).
- **Innflytting**: hver dag (i `new_day`) flytter løse kyr inn i ferdige fjøs med plass, i id-rekkefølge.
- **Fôring (dag 210–364)**: per fjøs `hay_acc += cows × hay_per_cow_day` (0,5); så mye som finnes av
  `floor(hay_acc)` tas fra `hay` (brukt), og `hay_acc` trekkes. Manglet det høy, øker `hungry_days`;
  ellers settes den til 0. Når `hungry_days` når `cow_starve_days` (15), dør én ku (`cows_died_year_`,
  hendelse `CowDied`) og `hungry_days` settes til 0.
- **Løse kyr om vinteren** har ikke høy: samme regel med en egen teller `loose_hungry_days_`.
- **Melk**: hver dag, når fjøset ikke sulter (`hungry_days == 0`), `milk_acc += cows × cheese_per_cow_day`
  (0,25); hele enheter flyttes til `milk_ready`, men bare så langt `cheese_stack + milk_ready` ≤
  `stack_capacity` (resten av melka er borte – ikke en vare).
- **Arbeiderne i fjøset** (som vedskjulet): 1. yste: når `milk_ready − milk_reserved > 0`, jobb `Milk`
  (`milk_ticks`) ved fjøset, gir 1 ost i `cheese_stack` (produsert); 2. hente høy: når
  `hay + hay_reserved_in + carry ≤ hay_capacity`, hent `min(carry, tilgjengelig)` høy fra nærmeste lager
  med høy eller slåttengstakk (ny jobb `FetchHay`, reservasjon ut fra kilden og inn til fjøset);
  3. arbeidsfolk-jobber.
- **Oststakken** bæres til nærmeste lager som tar ost av ledige bærere (`HaulFromStack` via `stack_of`),
  alltid `min(carry, tilgjengelig)` (ingen fulle bører – lærdom fra M8).
- **Kalver**: dag 60 (sommerens første dag) får hvert fjøs `min(cows / 2, cows_capacity − cows)` kalver
  (`calves_year_`, hendelse `Calves`). Løse kyr får ikke kalver.
- **Riving av fjøs**: kyrne blir løse, høyet i fjøset går tapt (tapt), høy på vei inn slippes. Riving
  stoppes med «Fjøset har ost i stakken» når `cheese_stack > 0`.

### Mat
- `needs_urgent` og `job_needs`: nærmeste lager med korn eller ost som ikke er reservert; ved lik avstand
  korn. `Job::good` (fra M8) sier hva hun spiser; ankomst og slipp bruker `j.good`.
- `Overview`: `food_days` regnes av korn + ost. Nye felt `cows`, `hay`, `cheese`, `hay_per_day`
  (`cows × 0,5`, også løse kyr), `hay_days`, `calves_year`, `cows_died_year`.

### Lagring og hash
- `kSaveVersion = 3`; versjon 2 avvises. Alle nye felt i `Building` og `Settlement` lagres og blandes inn i
  `state_hash`.

### Godot
- Extension: `kGoodKeys` får `hoy` og `ost`; nye typefelt leses fra JSON (`meadow`, `cows_capacity`,
  `hay_capacity`, `milk_ticks`); `get_buildings()` får `meadow`, `cows`, `cows_capacity`, `hay`,
  `hay_capacity`, `cheese_stack`, `hungry_days`; `get_overview()` får de nye feltene; hendelsestekster
  «N kalver ble født i fjøset» og «En ku døde av sult»; oppgavetekster «slår gras», «yster», «henter høy».
  Ny metode `get_loose_cows()`.
- Ressurslinja: «… Korn: N (d dager)   Høy: N   Ost: N   Kyr: N   Folk: N».
- «Bygda»: «Kyr: N (L uten fjøs)», «Høy: N (d dager om vinteren)», «Ost: N», «Kalver i år / døde kyr i år».
- Byggpanel: fjøs – «Kyr: n/6», «Høy: n/60», «Ost i stakken: n/20», «Sulter: n dager» når > 0;
  slåtteng – som åker, men «Høy i stakken».
- Tegning: fjøs (rødt tak, større enn hus), slåtteng (lysegrønn; modne ruter høyt gras, slåtte ruter
  stripete), kyr som små brune prikker ved fjøset (løse kyr ved startlageret).

## Testing
- Kjerne: slått gir høy til stakken og lager; frost tar umodent; fjøset tar inn løse kyr; fôring om
  vinteren trekker høy; uten høy dør en ku etter 15 dager; mette kyr gir ost; kalver på dag 60; folk spiser
  ost når korn mangler; riving av fjøs; lagring rundt (hash og fortsettelse); versjon 2 avvises; balanse
  (M7-testen) holder.
- Godot: røyktest (nye typer og felt), flyttest (byggemeny med fjøs og slåtteng, ressurslinja med høy,
  ost og kyr, panel for fjøs).

## Avklaringer etter byggersjekk
1. **Slåtteng modnes én gang i året**: bare når `day_of_year() == field_start_day + crop_days`, og bare
   brakkruter. En slått rute blir brakk og står slik til neste år; en slåtteng som blir ferdig etter dag 80,
   gir ikke høy før året etter. Slåtteng sås aldri (`job_farmer` hopper over såing når `meadow`).
   *(Claudes valg)*
2. **Fjøsarbeiderne henter høy først** når fjøset har plass til en full bør og en kilde finnes, ellers
   yster de. Regnestykke: 6 kyr gir 1,5 ost per dag (≈ 90 arbeids-tick av ≈ 131 for to arbeidere), mens de
   eter 3 høy per dag om vinteren (≈ 0,75 turer); med ysting først måtte høykilden ligge innen ≈ 5 ruter.
   *(Claudes valg)*
3. **Fôring uten gjeld**: `floor(hay_acc)` trekkes alltid fra `hay_acc`; høy som manglet, er ikke spist
   og skyldes ikke (som veden i husene). `hungry_days` (og løse kyrs teller) settes til 0 hver dag utenom
   vinteren. Kalver bare i fjøs med `hungry_days == 0`. *(Claudes valg)*
4. **Løse kyr** sulter hver vinterdag (de har ikke høy): `loose_hungry_days_` øker hver vinterdag, og ved
   15 dør én løs ku og telleren settes til 0 (uten fjøs dør de fire første kyrne dag 225, 240, 255 og 270).
   `loose_hungry_days_` lagres og hashes. *(Claudes valg)*
5. **Avlingsstakken følger `crop_good()` overalt**: `goods_in_world`, `stack_of`, produsert ved slått,
   `job_from_field` (bæring, vekt og lager), svinn (bare korn), riving («Slåttenga har høy i stakken»),
   og extension (`growth`/`sow_ok` vises ikke for slåtteng).
6. **Spising**: `Job::good` settes til korn eller ost; slipp og ankomst bruker `j.good`.
7. **Fjøs i `choose_job`**: egen gren når `cows_capacity > 0` (`job_barn`). `FetchHay` skiller kilde
   lager/slåttengstakk ved slipp og ankomst som `HaulFirewood` gjør.
8. **Bæring av oststakk** ligger rett etter steinbruddet i arbeidsfolkets jobbliste. **«Høy» i oversikten**
   er høy i lager, slåttengstakker og fjøs. Balansetesten skriver ut hvor mange kyr én slåtteng fôrer.
   *(Claudes valg)*
9. Tester som endres: antall varer (6) og byggtyper (10), avvist versjon (nå 2).
10. **Etter sluttgjennomgangen:** kalver som ikke får plass i fjøset, blir løse kyr (som flytter inn i neste
    fjøs med plass); ellers kunne buskapen aldri vokse forbi ett fjøs. *(Claudes valg)*
