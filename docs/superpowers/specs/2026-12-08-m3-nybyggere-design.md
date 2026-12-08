# M3 – Nybyggere som går: design

*8. desember 2026. Grunnlag: `docs/designdokument.md` v0.9, `docs/STATUS.md`. Skrevet etter samtale med Trygve.*

## Hensikt
M3 er det **tekniske fundamentet** for alt som har folk i seg (M4–M7). Når M3 er ferdig, finnes det
en simulering i C++ med egen klokke, 50 nybyggere med navn, egenskaper, familie og genom, som finner
vei i dalkartet, og trær og steinblokker som enkeltobjekter som M4 kan hogge og bryte.
Målet er ikke at dalen skal «leve» ennå – målet er at grunnmuren holder: deterministisk, rask nok,
og med datamodeller som ikke må rives når behov, økonomi og arv kommer.

## Mål
1. **Simuleringsklokke** i C++ med fast tick-rate, uavhengig av FPS, med hastighetene pause, 1×, 3×, 10×.
2. **Nybyggere:** 50 personer i husholdninger, med navn, kjønn, alder, 2–3 egenskaper,
   familierelasjoner og et genom (4–6 gener à to alleler) som lagres men ennå ikke uttrykkes.
3. **Veifinning:** A* på dalens 1000×1000 ruter med terrengkostnad. Nybyggerne går langs ruta
   med fart som følger terrenget.
4. **Trær og steinblokker** som enkeltobjekter i et rutenett, generert deterministisk fra dalen.
5. **Visning i Godot:** trær (shader), nybyggere som små figurer, klikk på nybygger → infopanel,
   hastighetskontroll.

## Ikke-mål (kommer senere)
- Behov (mat, varme, husly), årstider og vær – M5.
- Bygg, soner, hogst, lager – M4. (Trærne finnes, men ingen feller dem ennå.)
- Fødsler, aldring, død, genuttrykk, slektstre – M6.
- Lagring og lasting – M7.
- **Dyr i dalen.** «Husdyr og jakt» er parkert i designdokumentet. Viltlagene (`elk`, `reindeer`)
  vises bare som overlegg, som i dag.

## Anti-mål (ville vært feil selv om det virker)
- **Spilleren styrer enkeltpersoner.** Pilar 3 (indirekte styring). Et feilsøkingsverktøy som sender
  alle til et punkt er greit, men skal være merket som feilsøking og ikke være en spillmekanikk.
- **Spill-logikk i GDScript.** Bevegelse, veivalg, målvalg og generering av personer ligger i `core/`.
- **Ikke-determinisme:** tidsstyrte budsjetter (millisekunder), tråder i simuleringen, `rand()`,
  hash-rekkefølge. Samme seed + samme kommandoer = samme tilstand etter N tick.
- **Synlig hakking** når mange søker vei samtidig (f.eks. «alle hit»). Snittet er ikke nok.
- **Én sprite/node per tre.** Det skalerer ikke til hundretusenvis av trær.

## Begrensninger
- C++17 i `core/`, ingen Godot-typer der. `extension/` oversetter bare.
- All tilfeldighet med `sots::Pcg32`. Rekkefølgen på RNG-trekk er en del av kontrakten.
- Godot 4.5+ (testet på 4.6.2), Windows primært, men koden skal bygge på Linux/macOS.
- Data som skal kunne justeres uten kompilering (navnelister, egenskaper, gener) i JSON under
  `game/data/`. `core/` skal ikke ha et JSON-bibliotek: Godot leser JSON og sender lister inn
  gjennom extension (se under).
- Dalen er 1000×1000 ruter à 3 m. Et menneske går ca. 1–1,5 m/s.
- **Determinismens rekkevidde** *(Claudes valg)*: samme bygg (samme kompilator, plattform og
  konfigurasjon) gir samme forløp. Determinisme på tvers av plattformer kreves ikke: kartgeneratoren
  bruker allerede flyttall, og lagring (M7) skal lagre tilstanden, ikke spille av kommandoer.
  Flyttall er derfor greit i simuleringen, men uten `-ffast-math`/`/fp:fast`, og all rekkefølge
  (oppdatering av personer, uavgjort i A\*) skal være fast.

## Valgte tilnærminger (avgjort med Trygve)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Kobling simulering–Godot | **Godot driver klokka:** GDScript kaller `step()` et antall ganger per frame etter hastighet; alt i én tråd. Godot leser posisjoner som pakkede lister. | Egen simuleringstråd med dobbelbuffer: jevnere på høy hastighet, men mer kode og trådfeil. Kan legges til senere bak samme grensesnitt. |
| Lagring av trær | **Rutenett** (1 byte per rute: type + størrelse), tegnet med shader fra en tekstur. | Liste med treobjekter + MultiMesh: fleksibelt, men tregt og tungt med 100–300 tusen trær. |
| Veifinning | **A\*** på hele rutenettet (fra designdokumentet), kostnadsgrid regnet én gang og oppdatert lokalt. | HPA\* (hierarkisk) og flow fields: legges til bak samme grensesnitt om målinger viser behov. |

## Design

### Simuleringen (`core/`)
Ny klasse `sots::Settlement` (filer `settlement.hpp/.cpp`, `pathfinding.hpp/.cpp`, `people.hpp/.cpp`)
som eier all spilltilstand for én bosetting: en referanse/kopi av `Valley`, objektgrid, kostnadsgrid,
personer, husholdninger, RNG og tick-teller.

- **Tick:** fast `kTicksPerSecond = 20` ved 1×. 3× og 10× betyr flere tick per sekund, ikke lengre tick.
  `step()` går ett tick fram. Én tick = 1/20 spillsekund «ved 1×»; all bevegelse regnes i tick.
- **Klokke/kalender:** tick-teller og en avledet dag/år-teller etter designdokumentets tidsskala
  (et år ≈ 20 min ved 1× → 24 000 tick per år, ca. 66 tick per dag). Kalenderen brukes ikke til noe
  i M3, men vises i UI, så M5 kan bygge på den. Konstanten ligger ett sted og kan justeres.
- **Gangfart:** frikoblet fra kalenderen (som i Songs of Syx). Basisfart ≈ 4 ruter per spillsekund
  ved 1× på flat, fri mark (å krysse hele dalen tar da ca. 4 minutter). Farten deles på rutens kostnad.
- **Kommandoer fra Godot** (bosetting, feilsøking «alle hit», hastighet) går inn som kommandoer som
  utføres ved starten av neste tick, slik at et opptak av kommandoer + seed gjenskaper forløpet.

### Objekter: trær og steinblokker
- **Lages sammen med dalen** *(Claudes valg)*: trærne skal synes når spilleren leser dalen og velger
  bosted (kjernesløyfen: «les landskapet → velg bosted»). Objektgridet genereres derfor i
  `generate_valley` som et nytt lag i `sots::Valley`, og treshaderen virker i dalvisningen før
  bosetting. `Settlement` tar over en kopi av gridet og eier endringene etter det.
- `Grid<uint8_t> objects` (1000×1000). Koding: 0 = ingenting; ellers type i høye bits
  (løvtre, bartre, bjørk, steinblokk) og størrelse/alder 0–15 i lave bits.
- Genereres fra `vegetation` og `tree_density` (sannsynlighet for tre per
  rute ≈ tetthet), og steinblokker fra `stone` på berg/tynt jordlag/morene. Deterministisk med
  `Pcg32` seedet fra dalens seed.
- Trær står ikke i vann, elv eller på isbre. Én gjenstand per rute.
- En **endringsteller/«dirty»-liste** lar Godot oppdatere teksturen bare der noe er endret (trengs i M4).

### Kostnadsgrid og veifinning
- `GridF cost` (eller `uint16_t` i fast komma) per rute, regnet ved oppstart fra:
  grunntype, helning, vegetasjon, objekter og vann. Uframkommelig = uendelig.
- **Utgangsverdier** (justeres under testing, samlet i én tabell i koden):
  - fri mark 1,0; eng/lynghei 1,1; tett skog +0,5 × tetthet; myr 2,0; strand 1,2;
  - helning: + 4 × slope, og uframkommelig over ca. 1,2 (≈ 50°);
  - **vann:** bekker og grunne elver (vannføring under en grense) kan vades med kostnad 4,0;
    dype elver, innsjøer og hav er uframkommelige; isbre 3,0;
  - rute med tre: +0,5 (man går mellom stammene); steinblokk: uframkommelig.
- **A\***: 8 retninger, ingen hjørneskjæring forbi uframkommelige ruter, oktil-heuristikk ganget
  med minste mulige kostnad (slik at den er tillatt). Binær haug; gjenbrukte arrays med
  generasjonsstempel så hver søk ikke nullstiller 1 M ruter. Uavgjort brytes deterministisk.
- **Budsjett per tick er telt, ikke tidsmålt** *(Claudes valg)*: A\*-søket kan stoppe og fortsette
  neste tick. Hvert tick får et fast antall utvidede ruter totalt (start ca. 20 000, justeres så et
  tick holder seg godt under en frame). Søk tas fra en FIFO-kø; den som venter, står stille.
  Et langt søk fordeles da over flere tick i stedet for å fryse en frame, også når «alle hit» gir
  50 søk på en gang.
- **Utilgjengelige mål:** søket stopper ved et tak på utvidede ruter; nybyggeren velger nytt mål.
  For å unngå mange slike søk merkes **sammenhengende områder** (flood fill over framkommelige ruter)
  ved oppstart; mål velges bare i samme område som nybyggeren.
- **Stiglatting:** valgfri (line-of-sight-glatting) – builder bestemmer.

### Personer
- **Person:** id, fornavn, patronym/etternavn, kjønn, fødselstick (alder avledes), 2–3 egenskaper
  (id-er), husholdning-id, mor/far/partner/barn (id-er, −1 om ukjent), genom, posisjon (flyttall i
  ruter), sti, tilstand (`idle`, `walking`, `waiting_for_path`) og mål.
- **Genom:** fast antall gener fra datafil (MVP 4–6), hver med to alleler (små heltall).
  Grunnleggerne får tilfeldige alleler. Ingen uttrykk i M3, men strukturen er den M6 bruker.
- **Husholdninger:** 50 personer fordelt på ca. 10–14 husholdninger: par med 0–4 barn, noen
  enslige voksne og et par eldre. Partnere og barn henger sammen (barnas patronym følger farens
  fornavn). Grunnleggernes foreldre er ukjente; deres patronym trekkes fra navnelisten.
- **Patronym** *(fra designdokumentet: «Olavsson/Olavsdotter»)*: modernisert form, farens fornavn +
  «sson»/«sdotter» (Olav → Olavsson; navn som ender på -s får bare «son»/«dotter»). Et mannsnavn i
  `names.json` kan ha et valgfritt felt med egen genitivform for unntak.
- **Navn og egenskaper fra data:** `game/data/names.json` (norrøne mannsnavn, kvinnenavn),
  `game/data/traits.json` (id, navn, beskrivelse – egenskapene fra designdokumentet: sterk,
  utholdende, flink med hendene, nøysom, frisk, kortlivet, trassig) og `game/data/genes.json`
  (id, navn, alleler). Egenskapene påvirker ingenting i M3.
  Godot leser filene og sender dem til `core` som enkle lister ved oppstart av bosettingen.
- **Atferd i M3** (bare for å prøve fundamentet): ledig nybygger venter en tilfeldig kort stund og
  velger et tilfeldig framkommelig mål innen en radius (f.eks. 50–250 ruter) fra husholdningens
  «hjem»-punkt, som er bosettingspunktet. Familien holder seg dermed samlet.
  Feilsøkingskommando: «alle går hit».
- Nybyggere kolliderer ikke med hverandre (som i Songs of Syx).

### Extension (`extension/`)
Ny klasse **`SotsSettlement`** (RefCounted), laget fra en `SotsValley`:
- `start(origin_x, origin_y, data: Dictionary)` – data inneholder navn, egenskaper og gener fra JSON.
- `step(n)` – kjør n tick; `get_tick()`, `get_calendar()` (dag, år).
- `get_positions()` → `PackedVector2Array`, `get_person(id)` → Dictionary (navn, alder, egenskaper,
  familie med navn, tilstand, mål), `get_person_at(x, y, radius)` → id eller −1.
- `get_object_image()` → `Image` FORMAT_R8 over objektgridet; `get_object_changes()` for senere.
- `command_all_go(x, y)` (feilsøking).

### Godot (`game/`)
- **Dalvisningen** får en knapp **«Bosett»**. Spilleren klikker en framkommelig rute; bosettingen
  starter der. (Å velge bosted er en spillerhandling i kjernesløyfen, ikke styring av personer.)
- **Klokke:** `_process` legger opp tid × hastighet og kaller `step()` for hvert hele tick, med et
  tak på antall tick per frame (så spillet ikke henger seg opp; da går det tregere enn valgt fart).
  Hastighetsknapper: pause, 1×, 3×, 10×. Mellomrom = pause.
- **Trær og steinblokker:** en shader over dalen leser objektteksturen. For hver rute tegnes en
  sprite fra et atlas; kronen til store trær kan nå inn i naborutene (shaderen sjekker naboer).
  Plassholdergrafikk: Kenney (CC0), ovenfra-perspektiv. Når man zoomer langt ut, tegnes bare en
  fargetone etter tetthet.
- **Nybyggere:** `MultiMeshInstance2D` med én liten figur per person (farge etter kjønn/alder i M3),
  posisjoner oppdatert hver frame fra `get_positions()`. Interpolasjon mellom tick er valgfri.
- **Infopanel:** klikk på en nybygger viser navn, alder, kjønn, egenskaper, familie (klikkbare navn),
  tilstand og mål. Tastatur F1 eller en knapp slår på feilsøkingsvisning (sti og mål).

## Tester og akseptkriterier
- **Determinisme:** samme dal + samme seed + samme kommandoer → identiske posisjoner etter 10 000 tick.
- **Veifinning:** stien går aldri over uframkommelige ruter; kostnaden er ikke større enn en kjent
  referanse på små testkart (f.eks. Dijkstra); vadesteder brukes; utilgjengelige mål gir ikke heng.
- **Personer:** 50 personer; alle barn har foreldre i samme husholdning; partnere peker på hverandre;
  patronym stemmer med farens navn; genomet har riktig antall gener.
- **Objekter:** ingen trær i vann; antall trær følger skogtettheten (grov sjekk); deterministisk.
- **Ytelse (Release):** et tick med 50 nybyggere i snitt under 1 ms og **ingen tick over 4 ms**,
  også rett etter «alle hit». 10× fart holder 60 FPS uten synlig hakking på Trygves maskin (GTX 1060).
- **Godot:** røyktesten utvides: start en bosetting, kjør 1000 tick headless, les posisjoner og
  personinfo uten feil.

## Endringer i designdokumentet (før koding, jf. «Regel for endringer»)
- M3 i milepælslista: «50 nybyggere med navn finner vei i dalkartet, **med trær og steinblokker som
  objekter**.» Endringsloggen får en v0.10-linje. Hovedkopien i claude.ai-prosjektet må oppdateres
  av Trygve.

## Overlatt til den som bygger
- Eksakte kostnadstall, radius for tilfeldige mål, N søk per tick (alt justeres ved testing).
- Om stier glattes, og om posisjoner interpoleres mellom tick i visningen.
- Kenney-pakke og sprite-atlas; detaljer i treshaderen.
- Intern struktur i `Settlement` (ECS eller struct-of-arrays osv.), så lenge determinismen holdes.
- Om `Settlement` kopierer `Valley` eller deler den (shared_ptr).
