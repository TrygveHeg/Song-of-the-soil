# M7 – Lagring, grensesnitt og balanse (design)

*10. desember 2026. Bygger på M6 (`docs/superpowers/specs/2026-12-09-m6-familier-og-arv-design.md`) og
`docs/designdokument.md`. Trygve har bedt Claude ta uklare valg selv med Songs of Syx (SoS) som rettesnor;
alle slike valg er merket *(Claudes valg)*.*

## Hensikt
Designdokumentets M7: «Spillbar MVP: Grensesnitt, balanse og lagring. Det skal være mulig å vinne en vinter
og tape den neste.» Etter M6 har spillet alle kjernesystemene, men det kan ikke lagres, det starter rett i et
kontinentkart uten meny, Esc kaster bygda, bygg kan ikke rives, og spilleren ser ikke om maten holder vinteren.

## Omfang og deling *(Claudes valg)*
MVP-lista i designdokumentet nevner også stein, steinbrudd, kornlåve og stabbur. De er et eget arbeid (nye
varer og bygg) og flyttes til en ny milepæl **M8 – Stein og lagerbygg**. Designdokumentet oppdateres med
delingen før koden skrives (regelen «Endringer i MVP-listen skrives inn … før de kodes»).

## Mål
1. **Lagring og lasting** av en bosetting, også midt i året, og **autolagring** hver vår.
2. **Hovedmeny** (Nytt spill, Fortsett, Last inn, Avslutt) og **pausemeny** i dalen (Esc).
3. **Rive bygg og avbryte byggetomter.**
4. **Bygdeoversikt:** folk (voksne, barn, gamle), hus og senger, mat og ved i dager.
5. **Balanse:** et scriptet spill med god plan overlever to vintre; et med for lite åker overlever den første
   og taper den andre.
6. **Retting:** `generate_founders` henger ikke lenger med mange personer (PORTING M3 #7).

## Ikke-mål
- Stein, steinbrudd, kornlåve, stabbur (M8).
- Flere lagringsplasser med navn som spilleren skriver; skylagring; lagring av kontinentkartets visning.
- Flytting av bygg, oppgradering. Humør, utvandring («flytter»).
- Lagringsformat som tåler at koden endres: eldre lagringer med annen versjon avvises med melding.

## Anti-mål
- **Lagring som ikke gir samme spill.** Etter lasting skal `state_hash` være lik den før lagring.
- **Tap av arbeid uten advarsel:** «Tilbake til kontinentet» og «Hovedmeny» spør om bekreftelse.
- **Logikk i GDScript**, ikke-determinisme, ticks over 4 ms – som før.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Lagringsformat | **Binært fra C++** (`Settlement::save()` → bytes, `Settlement::load(...)`), med magi «SOTS» og versjonsnummer. Godot skriver én komprimert fil (zstd) med kontinentets seed og valg, dalens rute og bosettingens bytes. Dalen og kontinentet lages på nytt fra seed (deterministisk). *(Claudes valg; designdokumentet: «Simuleringen serialiseres i C++. Kartet kan lagres som seed + endringer.»)* | JSON fra GDScript (logikk i GDScript, stort og tregt); kommando-reprise (M3-designet valgte bort). |
| Hva lagres | **All endrbar tilstand rått**, også rutenett som endres underveis (`objects_`, `cost_`, `regions_`, `occupied_`), så lastet tilstand er bit-lik. Pågående veisøk lagres ikke: den aktive søkeren legges først i køen igjen. | Bygge rutenettene på nytt fra dalen og byggene (regionsnumrene ville bli andre). |
| Lagringsplasser | **Fil per lagring** i `user://saves/`: «autolagring.sots» (hver vår) og «<dato tid>.sots» for manuelle. Last inn-lista viser alle, nyeste først. *(Claudes valg; som SoS.)* | Tre faste plasser. |
| Rive | **Kommando `demolish(id)`**: tomt → levert tømmer legges på bakken; ferdig bygg → halve tømmerkostnaden legges på bakken. Lager med korn/ved, åker med korn i stakken og vedskjul med ved/tømmer kan ikke rives før de er tomme (grunn vises). Bygget får tilstand `Removed`; id-en beholdes. *(Claudes valg; SoS gir tilbake en del av materialene.)* | Slette bygget fra lista (alle id-er forskyves). |
| Oversikt | **Beregnet i C++:** korn per dag fra sultraten til alle levende og hvor mye ett måltid metter; ved per dag fra husene og kulden nå (om vinteren) eller full vinterkulde (ellers). | Beregne i GDScript. |

## Detaljer

### Lagring (kjernen)
- `std::vector<uint8_t> Settlement::save() const` og
  `static std::unique_ptr<Settlement> Settlement::load(std::shared_ptr<const Valley>, const PeopleData&,
  std::vector<BuildingType>, const SettlementParams&, const uint8_t* data, size_t n, std::string* error)`.
- Format: «SOTS», `uint32 version = 1`, deretter feltene i fast rekkefølge, små-endian. En hjelper
  `ByteWriter`/`ByteReader` (`core/include/sots/serialize.hpp`) med `u8/i32/i64/f32/str/vec` og lengder.
  Leseren sjekker lengder og gir feil i stedet for å krasje på avkuttede eller feil filer.
- Lagres: tick, `rng_`-tilstand, origo, `home_region_`, `base_cold_`, `last_day_`, rutenett (`objects_`,
  `cost_`, `regions_`, `region_sizes_`, `occupied_`), bygg (alle felt), bakken, regnskap
  (`produced/consumed/lost`), personer og husholdninger (alle felt), agenter (alle felt, også sti),
  behov, arbeidsplasser, reservasjoner, `unreachable_tiles_`, ventende kommandoer og hendelser, stikøen.
- Ikke lagret: `pf_` (Pathfinder) og `active_search_` – ved lasting settes `active_search_` = −1 og den som
  søkte, legges først i køen *(Claudes valg)*. `object_changes_` lagres ikke (Godot tegner hele objektkartet
  på nytt etter lasting).
- Param og byggtyper kommer fra JSON som før (lagres ikke).

### Rive (kjernen)
- `BuildingState::Removed`. `command_demolish(int id)` (utføres neste tick som andre kommandoer) og
  `std::string demolish_block_reason(int id) const` («Tøm lageret først», «Åkeren har korn i stakken»,
  «Vedskjulet har ved eller tømmer», tom streng = kan rives).
- Ved riving: alle agenter med jobb mot bygget (som `building` eller `dest_building`) får jobben sluppet
  (`release_job`) og blir ledige; arbeidere mister arbeidsplassen; husets husholdning blir husløs og får
  neste ledige hus (`assign_house` på andre ledige hus); fotavtrykket blir ledig (`occupied_` = −1, kost
  tilbake til terrengets, region gjenopprettes til nabolagets) og tømmer legges på bakken ved bygget.
- Regnskapet holder: tømmer som legges på bakken telles ikke som produsert (det var allerede i verden som
  levert/brukt) – byggets tømmer flyttes fra «brukt» tilbake til «bakken».

### Oversikt (kjernen)
- `float grain_per_day() const`, `float firewood_per_day(bool winter) const`, `int grain_total() const`
  (lager + stakker + båret), `int firewood_total() const` (lager + vedskjul + hus + båret).
- `struct Overview { int adults, children, elders, houses, beds, beds_used, homeless; float food_days,
  firewood_days; int births_year, deaths_year; }` via `Overview overview() const`. Fødsler og dødsfall telles
  per kalenderår (nullstilles dag 0).

### Balanse
- Test `test_balance_two_winters`: strategi A (2 åkrer med 4 arbeidere, vedskjul, tømmerhogst, hus til alle)
  har ≥ 90 % i live etter to år; strategi B (samme uten åker) har ≥ 90 % i live etter første vinter og
  < 50 % etter andre. Konstanter justeres til dette holder; justeringer føres som rulings.

### Grunnleggere (retting)
- `generate_founders` legger til familiehusholdninger når barna ikke får plass, i stedet for å gå i løkke.
  Test: 120 og 200 personer gir riktig antall og avslutter.

### Godot
- **Hovedmeny** (`scenes/main_menu.tscn`, ny hovedscene): Nytt spill (åpner kontinentkartet), Fortsett
  (nyeste lagring), Last inn (liste), Avslutt. Bakgrunn: enkel farge og tittel «Song of the Soil».
- **Pausemeny** i dalen (Esc når ingen plassering, slektstre eller panel er åpent): Fortsett, Lagre,
  Last inn, Tilbake til kontinentet, Hovedmeny. Spillet pauses mens menyen er åpen. Bekreftelse før man
  forlater en bygd som ikke er lagret siden siste endring av tick.
- **Lagring**: `SaveGame`-skript (`scripts/save_game.gd`) med `save(path, info)`, `list()`,
  `load(path) -> Dictionary`. Fil: `FileAccess.open_compressed(…, COMPRESSION_ZSTD)` med `store_var` av
  `{version: 1, seed, options, valley_x, valley_y, tick, saved_at, settlement: PackedByteArray}`.
- **Lasting**: kontinentet genereres med seed og valg, dalen lages, dalvisningen åpnes med den lastede
  bosettingen (`SotsSettlement.load_state(valley, data, bytes) -> bool`).
- **Autolagring** dag 0 hvert år (fra år 2), til `autolagring.sots`.
- **Rive**: knapp «Riv» i byggpanelet (deaktivert med grunnen som verktøytips når det ikke går).
- **Oversikt**: panel «Bygda» (tast B og knapp i venstre panel): folk, hus og senger, husløse, mat og ved
  i dager, fødsler og dødsfall i år. Ressurslinja får «(N dager)» etter Korn og Ved.

## Tester (kjernen)
- Lagring: lagre midt i et år med bygg, åker, gravide og bærende → last → lik `state_hash`, like personer og
  bygg; to lastinger av samme bytes kjørt 2000 tick gir lik hash; avkuttet eller feil fil gir feil, ikke krasj.
- Rive: tomt med levert tømmer → tømmeret på bakken, regnskap holder; ferdig hus → husholdningen husløs,
  halv kostnad på bakken; lager med korn kan ikke rives; arbeidere og jobber slippes; ruten blir framkommelig.
- Oversikt: tallene stemmer med et kjent oppsett.
- Balanse som over. Grunnleggere som over.

## Overlatt til byggeren
- Layout og stil på menyene og oversiktspanelet.
- Rekkefølgen feltene skrives i (så lenge den er fast og versjonert).
