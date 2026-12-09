# M8 – Stein og lagerbygg (design)

*11. desember 2026. Bygger på M7 (`docs/superpowers/specs/2026-12-10-m7-lagring-grensesnitt-balanse-design.md`)
og `docs/designdokument.md` (v0.11). Trygve har bedt Claude ta uklare valg selv med Songs of Syx (SoS) som
rettesnor; alle slike valg er merket *(Claudes valg)*.*

## Hensikt
Siste del av MVP-lista: «Ressurser: tømmer, ved, korn, mat og stein» og «Bygg: … kornlåve og stabbur …
steinbrudd og lager». Etter M7 kan alt korn ligge i ett lager for alltid uten tap, og stein finnes bare som
hindringer. M8 gir stein en kilde (steinbrudd) og en bruk (lagerbygg som koster stein), og gir kornlåve og
stabbur en grunn til å finnes: **korn får svinn** i vanlig lager og i stakken på åkeren, mindre i kornlåven
og ikke noe i stabburet (som i SoS, der varer forringes og lagerbygg demper det).

## Mål
1. **Stein** som fjerde vare (`stein`): bæres, lagres, telles i regnskapet, vises i ressurslinja.
2. **Steinbrudd**: plasseres der dalen har stein; arbeidere bryter stein på stedet i en stakk som bæres
   til lager, raskere jo rikere steinen er.
3. **Bygg kan koste stein** i tillegg til tømmer (levering til tomta som for tømmer).
4. **Kornlåve** (stor, bare korn, lite svinn) og **stabbur** (lite, bare korn, ikke svinn), begge koster
   tømmer og stein.
5. **Kornsvinn**: korn i lager og åkerstakker forsvinner sakte; tapet føres som tapt i regnskapet og vises
   i bygdeoversikten («svinn i år»).
6. Godot: byggemeny med steinkostnad, ressurslinje med stein, byggpanel for steinbrudd og lagerbygg,
   plassgrunn «For lite stein her».

## Ikke-mål
- «Mat» som egen vare (tilberedt mat, fisk, kjøtt): kommer med jakt/fiske. Stabburet tar bare korn nå,
  men lagerreglene lages generelle (liste over varer et lager tar imot).
- Steinblokker som gir stein når de ryddes, steinhus, grunnmur og murer.
- Lagerinnstillinger (spilleren velger varer per lager), prioritet mellom lagre, oppgradering av lager.
- Svinn på ved og tømmer.

## Anti-mål
- **Balansen ryker**: svinnet skal ikke gjøre M7-balansen (to scriptede spill, frø 42) feil.
- **Regnskapet ryker**: `books_ok()` skal holde med svinn, stein og riving av steinbygg.
- **Ulik simulering etter lasting**: nye felt lagres; `state_hash` lik etter lasting.
- Logikk i GDScript, ikke-determinisme, ticks over 4 ms – som før.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvor kommer stein fra | **Steinbrudd plassert på steingrunn** (snitt av dalens `stone`-lag over fotavtrykket ≥ `quarry_min_stone`), uendelig kilde, fart etter rikhet – som SoS' steinbrudd. Steinblokker i fotavtrykket er lov og ryddes som trær (gir ingen stein). *(Claudes valg)* | Bryte enkeltblokker i en radius (som tømmerhogst): endelig kilde, nye jobber og blokker som går tom; mer kode og dalen tømmes. |
| Hvordan stein bæres | **Steinbruddet får en stakk** (som åkerens kornstakk); ledige bærer den til nærmeste lager med plass med `HaulFromStack`, som allerede tar korn og ved. *(Claudes valg)* | Arbeiderne bærer selv: de står stille mens de går. |
| Hva skiller lagrene | **Svinn per lagertype** (`spoil_factor`: lager 1, kornlåve 0,2, stabbur 0; åkerstakk 1) og **hvilke varer de tar** (`accepts`: kornlåve og stabbur bare korn). Kornlåven er stor og billig per plass, stabburet lite og uten svinn. *(Claudes valg)* | Avstand alene (stabbur nær husene): nærmeste lager velges allerede, så byggene ville vært like lager. |
| Hvor raskt svinn | **`grain_spoil_per_day` = 0,0005** (≈ 17 % per år i vanlig lager) × `spoil_factor`, regnet én gang per dag per lager/stakk med brøkakkumulator. Reservert korn (på vei ut) tas ikke. Justeres om balansetesten ryker (ruling). *(Claudes valg)* | 0,1–0,2 % per dag: strategi B fra M7 dør før første vinter er over. |
| Hva stein brukes til | **Kostnad i nye bygg**: kornlåve 24 tømmer + 12 stein, stabbur 10 tømmer + 6 stein. Eksisterende bygg uendret (balansen). *(Claudes valg)* | Stein i tømmerhus (grunnmur/peis): endrer M7-balansen. |

## Detaljer

### Vare
- `Good::Stone = 3`, `kGoodCount = 4`. `goods.json`: `{"id": "stein", "name": "Stein", "weight": 3, "carry": 2}`.
  `default_goods()` får samme.
- Alt som løper over varer (lager, regnskap, `goods_in_world`, lagring) får stein uten egen kode der det
  allerede er generelt. Stein ligger aldri på bakken (bakken er bare tømmer), unntatt: se riving.

### Byggtyper (nye felt i `BuildingType`, også i `buildings.json` og `default_building_types()`)
- `cost_stone` (int, 0 som standard).
- `accepts` (liste over vare-id; tom = alle). Lageret: tom. Kornlåve, stabbur: `["korn"]`.
- `spoil_factor` (float, 1 som standard for lagre).
- Steinbrudd: `quarry: true`, `quarry_ticks` (arbeids-tick per stein ved rikhet 1), `stack_capacity`.
- Nye typer (rekkefølge etter de fem gamle):
  - `steinbrudd` «Steinbrudd»: 3×3, `cost_timber` 8, `work` 300, `slots` 4, `quarry` true,
    `quarry_ticks` 120, `stack_capacity` 30, ikke gåbar.
  - `kornlave` «Kornlåve»: 5×4, `cost_timber` 24, `cost_stone` 12, `work` 800, `capacity_per_tile` 60,
    `accepts` ["korn"], `spoil_factor` 0,2, ikke gåbar.
  - `stabbur` «Stabbur»: 2×2, `cost_timber` 10, `cost_stone` 6, `work` 400, `capacity_per_tile` 60,
    `accepts` ["korn"], `spoil_factor` 0, ikke gåbar.

### Plassering
- Steinbrudd: snittet av `valley.stone` over fotavtrykket ≥ `SettlementParams::quarry_min_stone` (0,2);
  ellers grunn «For lite stein her (N %)». Steinblokker er lov i fotavtrykket for steinbrudd (andre bygg
  som før); de ryddes av `Clear`-jobben som trær, men gir ingen stein. *(Claudes valg)*
- Rikheten (`quarry_richness`, snittet, maks 1) lagres i bygget ved plassering.

### Bygging med stein
- `Building` får `stone_delivered`, `stone_reserved`. Tomta er ferdig levert når både tømmer og stein er
  levert. `HaulToSite` henter tømmer eller stein (det tomta mangler mest av, tømmer først ved likhet) fra
  nærmeste lager som har varen. Byggearbeid starter når begge er levert.
- Riving: tomt → levert tømmer på bakken som før, levert stein tilbake som produsert stein i nærmeste lager
  med plass, ellers tapt; ferdig bygg → halve tømmerkostnaden på bakken som før, halve steinkostnaden til
  nærmeste lager med plass, ellers tapt *(Claudes valg: bakken er bare tømmer)*. Steinbrudd med stein i
  stakken kan ikke rives («Steinbruddet har stein i stakken»).

### Steinbrudd i drift
- Arbeidere (`set_workers`) går til steinbruddet og bryter: jobb `Quarry` med `ticks = round(quarry_ticks /
  max(quarry_min_stone, richness))` × arbeidsfaktor (sterk: som hogst). Ferdig → +1 stein i stakken
  (produsert). Ingen arbeid når stakken er full.
- Stakken bæres av ledige med `HaulFromStack` til nærmeste lager som tar stein og har plass.

### Lagre
- `nearest_store(x, y, good, need_space, need_stock)` tar bare lagre der `accepts` er tom eller har varen.
  Leveranser (høstet korn, bæring) velger dermed kornlåve/stabbur om de er nærmest.
- Spising, oversikt og ressurslinja teller korn i alle lagre (`stock_totals` summerer alle ferdige lagre).

### Svinn
- Én gang per dag (i `new_day`): for hvert ferdig lager med korn og hver åker med korn i stakken:
  `acc += (korn − reservert ut) × grain_spoil_per_day × spoil_factor` (åkerstakk: faktor 1); hele enheter
  trekkes fra og legges i `lost_[korn]`; `grain_spoiled_year_` øker. Nullstilles dag 0 som fødsler/dødsfall.
- `Building::spoil_acc` (float). Lagres.

### Oversikt
- `Overview` får `stone` (stein i verden) og `spoiled_year`. Ressurslinja: «Stein: N» etter Ved.
  Bygdepanelet: «Stein: N» og «Svinn i år: N korn».

### Lagring
- `kSaveVersion` = 2 (M7-lagringer avvises med «annen versjon (1)»). Nye felt: `stone_delivered`,
  `stone_reserved`, `spoil_acc`, `quarry_richness` i `Building`, `grain_spoiled_year_`; vare-arrayene har
  fire plasser.

### Godot
- Byggemenyen: «Kornlåve (5×4, 24 tømmer, 12 stein)».
- Byggpanelet: tomt «Stein: levert/kostnad» når `cost_stone` > 0; steinbrudd «Steinrikhet: 45 %»,
  «Stein i stakken: n/30»; lagre «Tar imot: korn» og «Svinn: lite/ingen/vanlig».
- Ressurslinja: «Tømmer: … Ved: … (D dager)   Stein: N   Korn: … (D dager)   Folk: …».
- Bæring av stein: grå stein ved siden av personen. Tegning: steinbrudd (grå grop med blokker), kornlåve
  (stort tak), stabbur (lite hus på stolper) med `_draw` som de andre.

## Tester (kjernen)
- Stein: steinbrudd på steingrunn → stein i stakken → i lager; fart følger rikheten; ikke plass på grunn
  uten stein (grunnen); regnskapet holder.
- Bygging med stein: kornlåve blir ferdig når tømmer og stein er levert og arbeidet gjort; uten stein i
  lager blir den stående som tomt.
- Lagre: korn går til kornlåve/stabbur; stein går ikke til kornlåve; spising fra stabbur.
- Svinn: 1000 korn i lager taper ≈ 0,05 % per dag (tolerert innen avrunding) over 100 dager; stabbur 0;
  kornlåve ≈ en femtedel; reservert korn røres ikke; regnskapet holder; `spoiled_year` nullstilles.
- Riving av steinbrudd med stein i stakken nektes; riving av stabbur gir halv stein tilbake.
- Lagring rundtur med steinbrudd i drift og svinnakkumulator → lik `state_hash`.
- M7-balansen holder fortsatt (med svinn).
- Frø 42-dalen har en lovlig steinbruddplass innen 60 ruter fra opphavet.

## Overlatt til byggeren
- Utseende på de nye byggene og steinbæring.
- Nøyaktig rekkefølge på lagrede felt (så lenge versjonen er 2).

## Avklaringer etter byggersjekk *(alle Claudes valg)*
1. **Stakken i steinbruddet** får egne felt `stone_stack` og `stone_stack_reserved` i `Building`.
   `HaulFromStack` får en hjelper `stack_of(b) -> {good, stack&, reserved&}` med tre tilfeller (åker: korn,
   vedskjul: ved, steinbrudd: stein), brukt i `release_job`, henting og riving – ikke tre kopier av koden.
2. **Arbeid i steinbruddet** (`job_quarry`, valgt i `assign`-grenen ved siden av `job_chopper`): arbeideren
   går til en adkomstrute og jobber der (som i vedskjulet). `quarry_reserved` teller stein under arbeid,
   så `stone_stack + quarry_reserved ≤ stack_capacity`; er stakken full, gir `job_quarry` false og
   arbeideren tar annet arbeid som i dag. Stakken bæres av ledige med `job_from_quarry` (som
   `job_from_shed`: minst `goods[stein].carry` i stakken, plass i nærmeste lager som tar stein).
3. **Enheter:** stakken og `Job::amount` er i stk. stein; plass i lager er `amount × weight` (3). Én tur
   = `carry` (2) stein. En som bærer stein og ikke finner plass, bærer videre som i dag for ved og korn
   (`drop_carry` legger bare tømmer på bakken); regnskapet teller det båret.
4. **Levering til tomt:** `Job` får feltet `good` (standard tømmer). `HaulToSite` henter tømmer når tomta
   mangler tømmer og et lager har det, ellers stein; antall per tur = `min(carry, mangler)`; tomta får
   `stone_reserved` som `timber_reserved`. `FetchTimber` (vedskjul) er uendret. `Build` starter når begge
   er levert.
5. **`accepts`:** et lager som ikke tar varen, finnes ikke for den varen. Finnes ingen lager som tar den,
   venter jobbene som i dag når lageret er fullt (ingen ny oppførsel). Å rive det eneste vanlige lageret
   er spillerens valg.
6. **Svinn:** gjelder ferdige lagre og ferdige åkre, i id-rekkefølge i `new_day`; reservert ut
   (`stock_reserved_out[korn]`, `stack_reserved`) røres ikke; trekkes rett fra `stock`/`grain_stack`.
   `grain_spoiled_year_` er en egen teller (nullstilles dag 0); `lost_` brukes også av riving, men
   oversikten viser bare svinntelleren. Balansetesten beholder M7-kravene (A ≥ 90 % etter 2 år; B ≥ 90 %
   etter år 1 og < 50 % etter år 2); ryker den, senkes `grain_spoil_per_day` (ruling).
7. **Riving:** «nærmeste lager» regnes fra byggets midte. Lager med varer kan som før ikke rives. En tomt
   under riving: levert stein tilbake som over; bærere på vei slippes med `release_job` som før.
8. **Steinblokker:** `Clear` tar også steinblokker i fotavtrykket til et steinbrudd (`site_has_trees`
   blir «trær eller blokker» for steinbrudd); samme arbeidstid som et tre av samme størrelse; gir ingenting.
   Rikheten er dalens `stone`-snitt ved plassering og endres ikke.
9. **Fart:** `quarry_ticks` 120 per stein ved rikhet 1 (≈ 1,8 dager à 65,75 tick); ved rikhet 0,2 er det 600.
   Fire arbeidere ved rikhet 0,5 gir ≈ 1 stein per dag – en kornlåve (12 stein) på ca. to uker.
   Balansetesten bygger ikke steinbrudd.
10. **Lagring og hash:** `state_hash` får de nye feltene (`stone_*`, `quarry_*`, `spoil_acc`,
   `grain_spoiled_year_`, `Job::good`). Versjonsavvisningen finnes fra M7.
11. **Plassgrunn** går gjennom dagens `place_block_reason`/`get_place_reason`.
12. **Frø 42:** finnes ingen lovlig plass innen 60 ruter, senkes `quarry_min_stone` (ruling); dalgeneratoren
   endres ikke (det ville endret M7-balansen).
