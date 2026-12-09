# M5 – Behov og årstider (design)

*9. desember 2026. Bygger på M4 (`docs/superpowers/specs/2026-12-08-m4-okonomi-design.md`) og
`docs/designdokument.md` v0.10. Omfanget er Claudes forslag, godtatt av Trygve, med tilnærming A
(sult per person, ved per hus). Uklare valg er tatt med Songs of Syx (SoS) som rettesnor og merket
*(Claudes valg)*.*

## Hensikt
Pilar 2: «Året er en syklus … alt handler om å forberede seg til mørketida.» Etter M4 kan bygda
hogge og bygge, men ingen trenger noe. M5 gir nybyggerne behov (mat og varme), gir året fire
årstider, og lar vinteren drepe. Spilleren må så åker om våren, høste før frosten, lage ved og få
alle i hus før vinteren. Det skal være mulig å se hvorfor noen dør (pilar 5).

## Spillflyt
1. Bygda grunnlegges **første vårdag**. Startlageret har tømmer (30), korn (900) og ved (40).
2. Spilleren legger ut **åkrer** (8×8 ruter). Arbeiderne pløyer og sår om våren; kornet vokser;
   arbeiderne høster når det er modent. Høsten havner i åkerens stakk og bæres til lageret.
3. Spilleren bygger **vedskjul**. Arbeiderne henter tømmer og hugger ved; arbeidsfolk bærer veden til
   husene og lageret.
4. Hver nybygger blir **sulten** og går til nærmeste lager og spiser (1 korn).
5. Om vinteren **fryser** den som ikke har et oppvarmet hus. Husene bruker ved.
6. Den som sulter eller fryser for lenge, **dør**. Når alle er døde, er spillet tapt.

## Mål
1. Årstider ut fra kalenderen, og en frostfri periode per åker ut fra dalens `grow_days`.
2. Flere varer: tømmer, ved og korn – i lager, i byggenes egne stakker, båret og på bakken (tømmer).
3. Nye bygg: **åker** og **vedskjul**; **tømmerhus** får vedlager og bruker ved.
4. Behov per person: sult, varme og helse. Spise-jobb og varme seg-jobb.
5. Død og tap.
6. Godot: årstid i klokka, ressurslinje med tre varer, behov i personpanelet, varsellinje, åker- og
   vedskjul-tegning, byggpanel for åker, vedskjul og hus.

## Ikke-mål
- Søvn, dag/natt, humør, sykdom, egenskaper som påvirker behov (M6/M7).
- Fødsler, aldring utover dagens alder, partnere (M6). Døde forsvinner, men personen blir liggende i
  datamodellen (flagg `dead`) slik at M6 kan bygge slektstre.
- Steinbrudd, stein, kornlåve og stabbur som egne bygg (M7). Lageret tar alle varer.
- Snø på kartet, frosne elver, vintergrafikk.
- Matvariasjon, matlaging, flere matvarer, husdyr, jakt og fiske.
- Lagring av spill (M7).

## Anti-mål
- **Abstrakt forbruk som ingen ser.** Mat spises av en person som går til et lager; ved bæres til et
  hus. (Tilnærming B ble valgt bort av denne grunn.)
- **Død uten forklaring.** Personpanelet og varsellinja viser sult, kulde og helse før noen dør.
- **Logikk i GDScript**, ikke-determinisme, ticks over 4 ms – som i M3/M4.
- **Tømmer/korn/ved som forsvinner eller dukker opp.** Regnskapet per vare testes hvert tick.

## Begrensninger
- Alt fra M3/M4 gjelder (C++17 i `core/`, `Pcg32`, én tråd, Godot driver klokka, fast rekkefølge).
- Data i JSON: `buildings.json` får de nye byggene og feltene; ny `game/data/goods.json` med varer.
- Året er fortsatt 24 000 tick (≈ 20 min ved 1×), 365 dager à ≈ 65,75 tick.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Behov | **A: sult per person, ved per hus.** Personen går til lageret og spiser; ved bæres til husene og brennes der. Som i SoS. | **B:** husholdningen trekker mat og ved fra lageret uten bevegelse – enklere og raskere, men usynlig (bryter pilar 5). |
| Varer | **Fast liste med 3 varer** (`enum Good { Timber, Firewood, Grain }`), lagret som `std::array<int, 3>` overalt. | Fritt antall varer fra JSON (mer kode; kommer når MVP får stein). |
| Lagerplass | **Vektet kapasitet:** hvert lager har plass i enheter, hver vare har en vekt (tømmer 4, ved 2, korn 1). *(Claudes valg; SoS bruker ruter per vare, men det krever fordeling av ruter.)* | Én kapasitet per vare per rute. |
| Åker | **Bygg med per-rute-tilstand** (pløyd/sådd/voksende/moden), arbeid per rute. | Åker som én helhet med én fremdrift (mister synlig vekst). |

## Design

### Kalender og årstider
- Dag 0 = første vårdag. Bygda starter på dag 0 (tick 0), år 1. *(Claudes valg: start om våren som i SoS.)*
- Årstider *(Claudes valg, nordisk: lang vinter)*:

  | Årstid | Dager |
  |---|---|
  | Vår | 0–59 (60) |
  | Sommer | 60–149 (90) |
  | Høst | 150–209 (60) |
  | Vinter | 210–364 (155) |

- `Settlement::season()` → `Season { Spring, Summer, Autumn, Winter }`, `day_of_year()`.
- **Kulde:** `cold = max(0, -t_winter_bygd) / 10` der `t_winter_bygd` er dalens `t_winter` ved
  bosettingspunktet. Kulden gjelder fullt om vinteren og halvt de siste 30 dagene av høsten; ellers 0.
  (Varmere dal = mindre ved.) *(Claudes valg: ingen kulde om våren, så nybyggerne rekker å bygge hus
  før første vinter – som i SoS, der første vinter er prøven.)*

### Varer
- `Good`: `Timber` («tømmer»), `Firewood` («ved»), `Grain` («korn»). Data i `goods.json`:
  `{id, name, weight, carry}`:

  | Vare | Vekt | Bæres per tur |
  |---|---|---|
  | tømmer | 4 | 1 |
  | ved | 2 | 4 |
  | korn | 1 | 5 |

- **Lager** (`capacity_per_tile` = 40 vektenheter per rute; 6×6 → 1440). Et lager tar alle varer.
  «Plass» for x enheter av vare g = `used + reserved_in_weight + x × weight(g) ≤ capacity`.
- **Byggenes egne stakker:** åker (korn, maks 200), vedskjul (ved, maks 40; tømmer inn, maks 4),
  tømmerhus (ved, maks 20). De er ikke lagre (man spiser ikke fra dem), men arbeidsfolk henter fra
  åker- og vedskjulstakken.
- **Bakken:** bare tømmer (som i M4).
- **Båret:** `Agent::carry_good`, `carry` (antall, ≤ `carry` for varen).
- **Regnskap per vare** (testes hvert tick):
  - tømmer: `start + felt == i verden + hugget til ved + tapt`
  - ved: `start + hugget == i verden + brent + tapt`
  - korn: `start + høstet == i verden + spist + tapt`
  «I verden» = lagre + byggstakker + levert til tomter + bakke + båret. Reservasjoner er tall, ikke varer.

### Nye bygg (`buildings.json`)
| id | Navn | Str. | Tømmer | Arbeid | Plasser | Annet |
|---|---|---|---|---|---|---|
| `aker` | Åker | 8×8 | 0 | 0 | 4 | gangbar, rydding som lager, `field: true` |
| `vedskjul` | Vedskjul | 2×2 | 4 | 150 | 2 | `firewood_per_timber: 4`, `chop_ticks: 120` |
| `tommerhus` | (som M4) | | | | | `firewood_capacity: 20` |

- **Åker:** gangbar (folk går over den). Plassering som andre bygg, pluss `grow_days ≥ crop_days + 10`
  i snitt på fotavtrykket (ellers rødt i forhåndsvisningen, med grunnen «for kort vekstsesong»).
  Trær ryddes først (tomt → ferdig straks ryddet, som lageret).
- **Åkerens frostfrie periode:** fra dag `frost_free_start = 20` til `20 + gd` der `gd` = snitt av
  `grow_days` på fotavtrykket, høyst 190. *(Claudes valg; grov modell, justeres i testing.)*
- **Per rute** i åkeren: `Fallow → Sown(dag) → Ripe → Fallow`.
  - **Så:** en åkerarbeider går til en `Fallow`-rute (reservert), arbeider `sow_ticks = 20`, ruta blir
    `Sown` med sådag. Bare innenfor frostfri periode og bare hvis `dag + crop_days < frostdag`
    (det er ingen vits å så det som ikke rekker å modnes).
  - **Vokse:** `Sown` → `Ripe` når `dag ≥ sådag + crop_days` (`crop_days = 80`).
  - **Høste:** en arbeider går til en `Ripe`-rute, arbeider `harvest_ticks = 20`, legger
    `round(korn_per_tile × fertilitet(ruta))` korn i åkerstakken (minst 1), ruta → `Fallow`.
    `korn_per_tile = 16`. Er stakken full, høstes ikke.
  - **Frost:** på frostdagen blir alle `Sown`- og `Ripe`-ruter `Fallow` (avlingen er tapt). Et
    varsel «Frosten tok N ruter på Åker 3».
- **Åkerarbeidernes rekkefølge:** høste nærmeste modne rute → så nærmeste brakkrute → ellers
  **arbeidsfolk-jobber** (de beholder plassen på åkeren og går tilbake så snart det er noe å gjøre der).
  *(Claudes valg: ingen står ledige ved åkeren hele vinteren.)* Det samme gjelder vedskjularbeidere
  som ikke har tømmer å hente, og tømmerhoggere uten trær.
- **Vedskjul:** arbeiderens rekkefølge: (1) er det tømmer i skjulet og plass til ved: hugg (arbeid
  `chop_ticks`, 1 tømmer → 4 ved i stakken); (2) ellers hent 1 tømmer fra nærmeste lager til skjulet
  (reservert, hvis skjulet har plass til tømmer); (3) vent ved skjulet.
- **Tømmerhus:** vedstakk (maks 20). Bare hus med en levende husholdning får ved og brenner ved.
  Huset brenner ved når kulden > 0: `burn_per_day = 0,5 × cold`
  ved per dag per hus (brøk akkumuleres, trekkes i hele enheter). Huset er **oppvarmet** når det har
  ved eller brant ved i løpet av siste dag.

### Arbeidsfolkets rekkefølge (oppdatert)
*(Claudes valg, nær SoS sin «nødvendig først»: det som ellers går tapt, kommer først.)*
1. Bærer hun noe: lever det dit det er reservert, ellers til nærmeste lager med plass.
2. **Om vinteren:** ved til hus (se trinn 6).
3. **Korn fra åkerstakken** → nærmeste lager med plass (ellers stopper høstingen og frosten tar resten).
4. Bære tømmer til byggetomt (M4).
5. Bygge (M4).
6. **Ved til hus** (høst og vinter): hus med levende husholdning og `ved + reservert < 20` → hent ved
   fra nærmeste vedskjul- eller lagerstakk med ved, bær inntil `carry` (4) til huset.
7. Rydde tomt (M4).
8. **Ved fra vedskjulstakken** (når skjulet har ≥ 8 ved) → nærmeste lager med plass.
9. Stokker på bakken → lager (M4).
10. Vandre rundt hjemmet.

### Behov
Hver person har tre tall i [0, 1], oppdatert hvert tick, i id-rekkefølge:
- **Sult** `hunger`: øker med `1 / (10 dager)` per tick. **Spis** ved `hunger ≥ 0,6` (se under).
- **Varme** `warmth`: endres per tick med
  - `−cold / (4 dager)` når hun er ute og husholdningen ikke har oppvarmet hus, eller hun ikke har hus;
  - `−cold / (12 dager)` når husholdningen har oppvarmet hus (folk er ute og jobber);
  - `+1 / (1 dag)` mens hun **varmer seg** i et oppvarmet hus;
  - `+1 / (2 dager)` når `cold == 0`.
- **Helse** `health`: synker med `1 / (8 dager)` når `hunger ≥ 1` og med `1 / (3 dager)` når
  `warmth ≤ 0` (begge kan gjelde); stiger med `1 / (10 dager)` når `hunger < 0,8` og `warmth > 0,3`.
  `health ≤ 0` → død.
- Startverdier: sult tilfeldig 0–0,3, varme 1, helse 1.
- **Behov foran arbeid:** ved jobbvalg (alle, også faste arbeidere, barn og eldre) sjekkes først:
  1. `hunger ≥ 0,6` og det finnes korn i et lager: **Spis** – gå til nærmeste lager med korn
     (reservert), spis i 30 tick: korn −1, `hunger = 0`.
  2. `warmth ≤ 0,4`, husholdningen har oppvarmet hus: **Varm deg** – gå til husets tilgangsrute,
     stå der (Working) til `warmth ≥ 0,95`.
  3. Ellers: jobb som før (barn og eldre vandrer).
- En jobb avbrytes ikke for å spise; jobbene er korte (et par hundre tick).
  *(Claudes valg; SoS avbryter heller ikke arbeid midt i en handling.)*
- **Barn og eldre** spiser og varmer seg selv.

### Død og tap
- `Person::dead`, `death_tick`, `death_cause` («sult», «kulde», «sult og kulde»). Agenten slipper
  jobb, reservasjoner og arbeidsplass. Det hun bærer: tømmer legges på bakken der hun står; ved og
  korn går tapt og føres som `lost` per vare i regnskapet. *(Claudes valg: enkelt og synlig i
  regnskapet.)* Agenten får tilstand `Dead` og hoppes over i alt.
- Husholdningens hus beholdes så lenge minst ett medlem lever; da alle er døde, blir huset ledig og
  neste husholdning uten hus flytter inn.
- `Settlement::alive_count()`, `game_over()` = `alive_count() == 0`.
- **Hendelseslogg** (for varsellinja): `std::vector<Event>` {tick, kind, person/bygg, tekst-id};
  Godot henter med `take_events()`. Hendelser: død, frost tok åker, hus uten ved, ny årstid.

### Ytelse
- Behovsoppdateringen er O(personer) per tick. «Oppvarmet hus» beregnes én gang per tick per hus.
- Ingen nye globale søk: spise- og vedjobber velger blant lagre og hus (få), åkerjobber blant rutene
  i egen åker (64).
- Kravet står: snitt < 1 ms, maks < 4 ms med 50 nybyggere, 3 åkrer, 1 vedskjul, 4 hus.

### Extension (`SotsSettlement`)
- `get_calendar()` får `"season"` («vår», «sommer», «høst», «vinter») og `"season_day"`.
- `get_stock_totals() -> Dictionary` {tommer, ved, korn} (sum i lagre). `get_stock_total()` beholdes
  (tømmer).
- `get_buildings()`: `"stock"` blir Dictionary per vare; nye felt: `"firewood"` (hus), `"heated"`,
  `"field"` (PackedByteArray med rutetilstander, rad for rad), `"frost_day"`, `"sow_ok"`.
- `get_person(id)`: `"hunger"`, `"warmth"`, `"health"`, `"dead"`, `"death_cause"`; `"task"` med nye
  tekster («spiser», «varmer seg», «sår», «høster», «hugger ved», «bærer ved til Tømmerhus 3» …).
- `get_needs() -> PackedByteArray` (bit 1 = sulten, bit 2 = fryser, bit 4 = død) for alle.
- `get_alive_count()`, `is_game_over()`, `take_events() -> Array` av `{tick, text}`.
- `get_carrying()` blir antall; ny `get_carrying_goods()`.

### Godot
- **Klokka:** «Vår, dag 12 – år 1 (1×)».
- **Ressurslinja:** «Tømmer: N   Ved: N   Korn: N   Folk: N».
- **Varsellinja** under ressurslinja: «3 sulter, 2 fryser» (rødt når > 0), og siste hendelser
  («Ingrid Olavsdotter døde av kulde», «Frosten tok 12 ruter på Åker 3») i 10 s.
- **Personpanel:** sult, varme og helse som korte stolper; dødsårsak for døde.
- **Byggpanel:** åker (frostfri periode «dag 20–145», brakk/sådd/moden-tall, stakk), vedskjul (tømmer
  inn, ved), hus (ved x/20, oppvarmet ja/nei).
- **Tegning:** åker i `buildings_layer.gd` med en farge per rute (brakk brun, sådd mørk, voksende grønn
  etter fremdrift, moden gul) og et gjerde; vedskjul som bu med vedstabel; hus med røyk (liten grå
  prikk) når oppvarmet. Sultne/frosne nybyggere får rød/blå kant i MultiMesh-fargen; døde fjernes.
- **Tap:** «Bygda er tom.» i et panel midt på skjermen med «Tilbake til kontinentet».

## Tester og akseptkriterier
- **Kalender:** tick 0 er vår dag 0; årstidsgrenser stemmer; kulde 0 om sommeren, full om vinteren.
- **Regnskap per vare** hvert tick i alle tester med arbeid (tømmer, ved, korn).
- **Spising:** en sulten person går til lageret og spiser; korn −1; uten korn sulter hun, helsen
  synker, hun dør etter ≈ 10 + 8 dager; dødsårsak «sult».
- **Kulde:** en vinter uten hus i en kald dal (t_winter −10) dreper; med oppvarmet hus overlever
  alle; huset bruker ved ≈ `0,5 × cold` per dag.
- **Åker:** plassert, sådd om våren, moden etter 80 dager, høstet, kornet havner i lageret; frost
  tar det som ikke er høstet; for kort vekstsesong avvises ved plassering.
- **Vedskjul:** tømmer inn, ved ut, ved bæres til hus.
- **Død:** døde slipper reservasjoner og arbeidsplass (ingen lekkasje); hus blir ledig når hele
  husholdningen er død.
- **Et helt år** (24 000 tick) i en startstedsdal med 4 åkrer, 1 vedskjul, nok hus: de fleste
  overlever; uten åkrer: mange dør i vinter. (Balansetest, logger tall; krever bare at begge
  utfallene skjer.)
- **Determinisme** (`state_hash` med behov, varer og åkerruter) og **ytelse** som før.
- **Godot:** flyttesten utvides: bosett, legg ut åker, kjør til høst, sjekk korn i lager og
  ressurslinje; røyktesten sjekker `get_stock_totals()` og `season`.

## Overlatt til den som bygger
- Eksakte tall (alle rater og mengder over er startverdier i `SettlementParams`/JSON og justeres i
  balansetesten).
- Datastruktur for åkerruter og hendelser, så lenge rekkefølgen er deterministisk.
- Hvordan stolper, røyk og åkerfarger tegnes.
- Om M4-funn M2 (lagerruter kost 1) og M5 (`state_hash`) rettes underveis – anbefalt når filene
  likevel endres.
