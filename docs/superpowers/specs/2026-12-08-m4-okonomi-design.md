# M4 – Økonomi: hogst → lager → hus (design)

*8. desember 2026. Bygger på M3 (`docs/superpowers/specs/2026-12-08-m3-nybyggere-design.md`) og
`docs/designdokument.md` v0.10. Spillflyten er Claudes forslag, godtatt av Trygve («fortsett»).*

## Hensikt
Det første produksjonsløpet: nybyggerne feller trær, bærer tømmeret til et lager og bygger tømmerhus
av det. Spilleren styrer indirekte – plasserer bygg og velger hvor mange som jobber på hvert sted –
slik pilar 3 krever. M4 er fortsatt fundament: arbeidssystemet, bygg på kartet og et landskap som
endrer seg mens folk går i det. Behov (sult, kulde) kommer i M5, så ingen *må* jobbe ennå.

## Spillflyt
1. Ved bosetting legges et **lager** (6×6 ruter) automatisk ved bosettingspunktet, med en
   **startbeholdning på 30 tømmer** (det nybyggerne hadde med seg).
2. Spilleren plasserer en **tømmerhogst** (bu, 2×2 ruter) med et arbeidsområde (radius 40 ruter) og
   velger antall arbeidere (0–4) med + og −. De blir tømmerhoggere.
3. Spilleren plasserer et **tømmerhus** (3×3 ruter) som en byggetomt.
4. Nybyggere uten fast arbeidsplass er **arbeidsfolk**: de rydder tomta, bærer tømmer fra lageret til
   tomta og bygger. Barn under 15 og eldre over 60 arbeider ikke (de vandrer som i M3).
5. Når huset står, flytter en husholdning uten hus inn. Huset blir familiens hjem.
Spilleren kan også plassere flere lagre og flere tømmerhogster.

## Mål
1. Bygg på kartet: lager, tømmerhogst, tømmerhus – plassering, byggetomt, bygging, ferdig bygg.
2. Varer: tømmer, som stokker på bakken, i lager og båret av en nybygger (én stokk om gangen).
3. Arbeidssystem i C++: arbeidsplasser med plasser, jobber (felle, bære, rydde, bygge) med reservasjon.
4. Landskap som endrer seg: felte trær, bygg som stenger ruter, stier som må søkes på nytt.
5. Godot: byggemeny med forhåndsvisning, byggpanel (arbeidere, fremdrift, innhold), ressurslinje
   («Tømmer: N»), tegning av bygg, stokker og byggetomter, oppdatering av trelaget når trær felles.

## Ikke-mål
- Ved, vedskjul, åker, kornlåve, stabbur, steinbrudd, stein, mat – M5 eller senere.
- Behov og årstider (M5). Ingen er sultne eller fryser.
- Rive bygg, flytte bygg, avbryte en byggetomt, oppgradere. (Kan komme i M7.)
- Trær som vokser opp igjen.
- Lagring (M7).

## Anti-mål
- **Styre enkeltpersoner.** Spilleren velger antall arbeidere, aldri hvem eller hva de gjør.
- **Logikk i GDScript.** Jobbvalg, reservasjon, varer og byggefremdrift ligger i `core/`.
- **Ikke-determinisme** (som M3): samme seed + samme kommandoer = samme forløp.
- **Ticks over 4 ms** (som M3), også når et bygg plasseres.
- **Nybyggere som går gjennom bygg** eller står fast på en sti som et nytt bygg har stengt.

## Begrensninger
- Alt fra M3 gjelder (C++17 i `core/`, `Pcg32`, én tråd, Godot driver klokka, determinisme i samme bygg).
- `Settlement` eier byggene, varene og jobbene. `SotsSettlement` oversetter.
- Byggdata (størrelse, kostnad, arbeid, plasser) i `game/data/buildings.json`, sendt inn fra Godot
  som navnelistene i M3. `core/` har ikke JSON-bibliotek.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Landskap som endrer seg | **Lokale oppdateringer:** felt tre endrer bare kostnaden i ruta; et bygg setter fotavtrykket uframkommelig og merker rutene område −1 **uten ny områdeinndeling**. En nybygger som får en stengt rute foran seg, søker vei på nytt. | Full ny områdeinndeling (10–20 ms, bryter 4 ms-kravet); trinnvis vedlikehold av områder (mye kode). Følge av valget: deler et bygg et område i to, oppdages det først når et søk ikke finner fram (`NotFound`), og nybyggeren velger noe annet. I M4 frigjøres aldri ruter (ingen riving), så områder trenger aldri å slås sammen. |
| Arbeid | **Jobbliste i kjernen:** ledige nybyggere tar nærmeste tillatte jobb, jobben reserveres. | Bygg som sender ut arbeidsordrer til navngitte personer (mer kode, samme effekt). |
| Grafikk | Plassholdere tegnet av skript, i samme stil som trærne. | Kenney (nettavhengig, passer ikke målestokken). |

## Design

### Bygg (`core/`)
- `BuildingType` fra data: `id`, navn, `w`, `h`, `cost_timber`, `work` (arbeids-tick), `slots`
  (arbeidsplasser), `walkable` (lager), `radius` (arbeidsområde, tømmerhogst), `capacity` (lager:
  tømmer per rute), `housing` (antall husholdninger).
  Utgangsverdier i `buildings.json`:

  | id | navn | størrelse | tømmer | arbeid | plasser | annet |
  |---|---|---|---|---|---|---|
  | `lager` | Lager | 6×6 | 0 | 0 | 0 | gangbart, 10 tømmer per rute (360) |
  | `tommerhogst` | Tømmerhogst | 2×2 | 6 | 200 | 4 | radius 40 |
  | `tommerhus` | Tømmerhus | 3×3 | 20 | 600 | 0 | 1 husholdning |

- `Building`: id, type, x, y (øvre venstre hjørne), tilstand (`site` → `done`), levert tømmer,
  utført arbeid, ønsket og faktisk antall arbeidere, lagerinnhold, husholdning (hus).
- **Plassering:** hele fotavtrykket innenfor kartet, framkommelig, ikke vann/elv, ingen steinblokk,
  helning ≤ 0,3, ikke overlapp med andre bygg, og fotavtrykket må ligge i ett område med minst
  `min_region` ruter. Trær på fotavtrykket er lov – de må ryddes før byggingen starter.
  `can_place(type, x, y)` svarer straks (for forhåndsvisning); selve plasseringen er en kommando som
  utføres ved neste tick og sjekkes på nytt.
- **Lager** følger samme løp som andre bygg (tomt → rydding → ferdig), men med kostnad 0 og arbeid 0:
  det er ferdig så snart trærne på fotavtrykket er ryddet, og ferdig straks om det ikke står trær der.
  Lagerruter er gangbare også som tomt. *(Claudes valg: ett felles løp for alle bygg.)*
  Det første lageret legges ved bosettingspunktet; finnes ikke plass der, nærmeste lovlige plass innen
  30 ruter (ellers ingen startlager – `start` lykkes likevel). **Trær på startlageret fjernes ved
  oppstart** (før tick 0, uten stokker), så startlageret er ferdig fra første tick og har
  startbeholdningen (30). Tømmerregnskapet i testene starter ved tick 0.
- **Tilgang:** man jobber med et bygg fra en framkommelig rute inntil fotavtrykket (8-naboskap). Lager
  er gangbart; man leverer/henter når man står på en lagerrute.
- **Når en byggetomt plasseres:** fotavtrykket blir uframkommelig (unntatt lager) og område −1
  straks, også før ryddingen. Trær på tomta blir ryddejobber.

### Varer
- Én varetype i M4: tømmer. Felt tre gir tømmer etter størrelse: 0–7 → 1, 8–11 → 2, 12–15 → 3.
- **Stokker på bakken:** `std::map<int, int>` rute → antall (sortert, deterministisk). Når et tre
  felles, legges stokkene på treets rute.
- **Lager:** ett tall per lager (sum), med kapasitet. Tegnes som stabler fordelt på rutene.
- **Båret:** en nybygger bærer høyst 1 tømmer.

### Jobber og arbeidsplasser
- **Tømmerhogger** (fast plass ved en ferdig tømmerhogst). Rekkefølge:
  1. Bærer hun noe: lever til nærmeste lager med plass.
  2. Ellers: hent nærmeste ureserverte stokk på bakken innenfor arbeidsområdet.
  3. Ellers: felle nærmeste ureserverte tre innenfor arbeidsområdet (ikke trær på byggetomter).
     Felling tar `fell_ticks = 60 + 8 × størrelse`. Treet fjernes, stokkene legges på bakken.
  4. Ingenting å gjøre: vent ved bua (vandre i liten radius).
- **Arbeidsfolk** (alle voksne 15–60 uten fast plass). Første ledige jobb i denne rekkefølgen,
  nærmeste først:
  1. Bærer hun noe: lever det dit det er reservert for (tomt eller lager).
  2. **Bære til byggetomt:** tomt som mangler tømmer (levert + reservert < kostnad) → hent fra
     nærmeste lager med tømmer, bær til tomta.
  3. **Bygge:** tomt med alt tømmer levert og ryddet → stå ved tomta og legge til arbeid hvert tick.
     Flere kan bygge samtidig.
  4. **Rydde tomt:** tre på en tomts fotavtrykk → felle det (som tømmerhogger), stokkene havner på
     bakken ved siden av tomta.
  5. **Bære stokker til lager:** stokk på bakken hvor som helst → nærmeste lager med plass.
  6. Ellers: vandre rundt hjemmet som i M3.
- **Reservasjon:** hver stokk, hvert tre og hver tømmerenhet til en tomt reserveres av den som tar
  jobben, og frigjøres om jobben avbrytes (stien finnes ikke, mål stengt, arbeidsplass fjernet).
- **Tildeling av faste plasser** *(Claudes valg: fortløpende)*: hvert 20. tick fylles manglende plasser
  (faktisk < ønsket) ved ferdige tømmerhogster med nærmeste voksne arbeidsfolk som er i tilstanden
  *ledig* (ikke midt i en jobb og bærer ingenting); avstand til bygget, så lavest id. En jobb avbrytes
  aldri for å fylle en plass – plassen fylles når noen blir ledig. Senkes antallet, frigjøres de med
  høyest id først; den som frigjøres, slipper det hun bærer på bakken der hun står.
- **Ingen lager med plass / ingen tømmer i lager:** jobben velges ikke; nybyggeren tar neste type.
- Jobbvalg skjer bare for nybyggere i tilstanden *ledig*, i id-rekkefølge, høyst én gang per tick per
  person. Søket etter nærmeste kandidat er avgrenset (radius eller antall), så et tick holder seg under
  4 ms.

### Landskap som endrer seg
- `Settlement` fører en **endringsliste** over objektruter (felte trær) som Godot henter med
  `take_object_changes()` og bruker til å oppdatere trelaget. (Utsatt fra M3.)
- Felt tre: kostnaden i ruta regnes på nytt (`tile_cost`).
- Nytt bygg: fotavtrykket `kImpassable` (unntatt lager: kostnad 1), område −1.
- **Mål som ikke kan nås** *(Claudes valg)*: finner veisøket ikke fram til et jobbmål (tre, stokk,
  lager eller tomt), merkes målet *utilgjengelig* i 2000 tick (ca. 100 s ved 1×), for alle, og
  reservasjonen frigjøres. Jobbvalget hopper over utilgjengelige mål. En byggetomt eller et lager som
  er merket, vises med «Kan ikke nås» i byggpanelet. Merket faller bort av seg selv, så en tomt som
  senere blir tilgjengelig (f.eks. etter at et nytt bygg er på plass), blir ferdig likevel.
  Søk etter jobbmål bruker et lavere tak (`job_max_expansions = 100 000`) enn vandring, så ett
  mislykket søk ikke holder køen lenge.
- **Gående på stengt sti:** før et steg inn i neste rute sjekkes kostnaden. Er ruta stengt, søkes
  ny vei til samme mål (inn i køen). Står nybyggeren selv på en rute som blir stengt (bygg plassert
  oppå henne), flyttes hun straks til nærmeste framkommelige nabo.

### Hus og husholdninger
- Når et tømmerhus blir ferdig, får husholdningen med lavest id som ikke har hus, huset.
  Husholdningens hjem = nærmeste framkommelige rute inntil huset; medlemmene vandrer rundt det.

### Extension (`SotsSettlement`, nytt)
- `start(valley, x, y, data, seed)` – `data` får også `"buildings"` (fra `buildings.json`).
- `get_building_types() -> Array` (id, navn, w, h, kostnad).
- `can_place(type_id: String, x: int, y: int) -> bool`, `place_building(type_id, x, y)` (kommando).
- `set_workers(building_id: int, n: int)` (kommando).
- `get_buildings() -> Array` av `{id, type, x, y, w, h, state ("tomt"/"ferdig"), timber_delivered,
  timber_cost, work_done, work_total, workers, workers_wanted, stock, capacity, household}`.
- `get_ground_items() -> Array` av `{x, y, count}`; `get_stock_total() -> int`.
- `get_carrying() -> PackedByteArray` (antall båret per person).
- `take_object_changes() -> PackedInt32Array` (rute-indekser; listen tømmes).
- `get_person(id)` får `"job"` («tømmerhogger ved Tømmerhogst 2», «arbeidsfolk», «barn», «eldre») og
  `"task"` («feller tre», «bærer tømmer til lager», «bygger Tømmerhus 3» …).

### Godot
- **Byggemeny** i panelet (Lager, Tømmerhogst, Tømmerhus) etter bosetting. Valgt bygg følger musa
  som forhåndsvisning (grønn/rød etter `can_place`); venstreklikk plasserer, høyreklikk/Esc avbryter.
- **Ressurslinje** øverst: «Tømmer: N» (sum i lagre).
- **Byggpanel** ved klikk på et bygg: navn, tilstand, fremdrift (tømmer levert, arbeid), arbeidere
  med + og −, lagerinnhold, hvem som bor der.
- **Tegning:** bygg som sprites fra et nytt plassholderatlas (`tools/make_building_atlas.py`):
  lager som gjerdet plass med stabler, bu, hus med torvtak; byggetomt som omriss med fremdriftsstolpe.
  Stokker på bakken og båret tømmer som små markører. Bygg tegnes med noder (få), stokker med én
  `_draw` eller MultiMesh.
- **Trelaget** oppdateres fra `take_object_changes()` (endre piksler i objektbildet, oppdatere teksturen).

## Tester og akseptkriterier
- **Utilgjengelig mål:** tomt bak en vegg av vann → merket «Kan ikke nås», ingen evig prøving
  (antall søk mot den er begrenset), merket faller bort etter 2000 tick.
- **Plassering:** avvises på vann, steinblokk, bratt, overlapp, utenfor kart; godtas med trær på
  fotavtrykket; fotavtrykket blir uframkommelig (lager: framkommelig).
- **Hogst:** én tømmerhogst med 2 arbeidere på et syntetisk kart med skog: etter N tick er trær felt
  (bare innenfor radius), lageret har fått tømmer, summen av tømmer (felt − på bakken − båret − i lager
  − brukt) går opp. **Ingen tømmer forsvinner eller dukker opp av seg selv.**
- **Bygging:** et tømmerhus på tomt med to trær: trærne ryddes, 20 tømmer leveres, arbeidet fullføres,
  huset blir ferdig, en husholdning får det som hjem.
- **Reservasjon:** ingen stokk hentes av to; ingen tomt får mer tømmer enn kostnaden.
- **Stengt sti:** et bygg plasseres midt på en nybyggers sti → hun kommer fram eller gir opp, går
  aldri gjennom bygget.
- **Arbeidere:** antall faste ≤ ønsket ≤ plasser; barn og eldre får aldri jobb; senke antallet frigjør.
- **Determinisme:** som M3, med bygg og arbeid: samme kommandoer → samme `state_hash` (som nå tar
  med bygg, varer og objekter).
- **Ytelse:** ekte dal, 50 nybyggere, 2 tømmerhogster med 4 arbeidere, 2 hus under bygging, 10 000
  tick: snitt < 1 ms, ingen tick > 4 ms (samme målemetode som M3).
- **Godot:** flyttesten utvides: bosett, plasser tømmerhogst og hus, kjør til huset står (10×),
  sjekk at byggpanelet og ressurslinja viser riktige tall.

## Overlatt til den som bygger
- Eksakte tall (felletid, arbeid, radius, startbeholdning) – justeres ved testing, ligger i data.
- Datastruktur for jobber og reservasjoner, så lenge rekkefølgen er deterministisk.
- Hvordan stablene i lageret og byggene tegnes.
- Hvor tett søket etter nærmeste jobb avgrenses, så lenge 4 ms-kravet holder.
