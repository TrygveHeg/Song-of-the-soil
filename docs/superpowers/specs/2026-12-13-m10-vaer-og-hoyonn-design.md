# M10 – Vær og høyonn (design)

*13. desember 2026. Bygger på M9 (`docs/superpowers/specs/2026-12-12-m9-husdyr-og-hoy-design.md`) og
`docs/designdokument.md` (v0.15, kapittelet «Vær, høyonn og byggeskikk»). Trygve ba om dette: «Gress som skal
lagres nå tørkes på hesjer før det tas inn i løa … vil kreve noen uker og tørt vær den siste tiden før det bæres
inn.» Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de er merket *(Claudes valg)*.*

## Hensikt
I M9 går slått gras rett til en høystakk og bæres inn samme dag. Slik var det ikke: graset hengtes på hesjer og
tørket i flere uker, og det kunne bare tas inn etter noen tørre dager. Regn satte tørkingen tilbake, og lange
regnperioder fikk høyet til å råtne. M10 gir dalen **vær** og gjør **høyonna** værutsatt: nok folk på slåtten, nok
hesjer og litt flaks (pilar 2). Været følger landskapet (pilar 1): Fjordlandet er vått, Flatbygdene tørrere.

## Mål
1. **Dagsvær**: hver dag er tørr eller våt (regn; om vinteren snø), trukket deterministisk fra bosettingens seed
   og dalens nedbør, med vedvarende værtyper (regn følger ofte regn).
2. **Varsel**: sannsynligheten for nedbør de neste tre dagene (ærlig usikkerhet, ikke fasit).
3. **Hesje** (ny byggtype): staur og streng som slått gras henges på.
4. **Høyonn**: slått gras ligger på slåttenga til det henges på ei hesje; der tørker det i noen uker og kan tas
   inn når det er tørt **og** de siste dagene har vært tørre. Regn setter tørkingen tilbake; lange regnperioder
   gir råte (tapt). Gras som ikke er tatt inn når vinteren kommer, er tapt.
5. Fjøset henter høy fra lager og fra hesjer med tørt høy (ikke lenger fra slåttenga).
6. Godot: vær og varsel i klokkelinja, hesje i byggemenyen, panel for hesje (gras, tørrhet, «kan tas inn»),
   tegning av hesjer og vær (regn/snø), hendelser for råte og tapt gras.

## Ikke-mål
- Vær som påvirker annet enn høyonna (vekst, åker, ved, ras, flom, fiske, humør) – kommer senere.
- Temperatur per dag, vind, tåke; ulikt vær i ulike deler av dalen.
- Høystakk/høyløe ute på slåttenga, høyvogn, hest.
- Ulike høykvaliteter (dårlig høy gir mindre melk).

## Anti-mål
- **Balansen ryker**: M7-balansetesten (frø 42) skal holde. Den bruker ikke slåtteng.
- **Høy blir umulig**: i et normalt år med to slåttenger, nok hesjer og folk skal mesteparten av høyet komme i
  hus (test med frø 42 og typisk vær).
- **Regnskapet ryker**: `books_ok()` med høy på bakken, på hesjer, råte og tap ved vinter.
- **Ulik simulering etter lasting**: været, værets tilfeldighet og alle nye felt lagres og hashes; versjon 4.
- **Endret eksisterende tilfeldighet**: været har sin egen generator, så alle andre forløp (fødsler, par,
  egenskaper) er de samme som før med samme seed.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan vær trekkes | **Markov-kjede med to tilstander** (tørt/vått): sannsynligheten for nedbør `p = rain_base + rain_per_precip × dalens snittnedbør`, og vedvarenhet `rain_persist` (P(vått i morgen \| vått i dag) = p + r(1−p), P(vått \| tørt) = p(1−r)). Egen `Pcg32` fra seed. *(Claudes valg)* | Uavhengige dager: ingen regnperioder, råte ville nesten aldri skje. Vær fra en fast tabell per år: lite variasjon. |
| Varsel | **Markov-sannsynlighet** for de neste tre dagene fra dagens vær – ærlig usikkerhet. *(Claudes valg)* | Å vise fasit fra generatoren: ingen usikkerhet. |
| Hva ei hesje er | **Egen byggtype** (1×4, 2 tømmer, plass til 40 høy) som spilleren setter der hun vil, gjerne langs slåttenga. *(Claudes valg)* | Hesjer som en egenskap ved slåttenga: spilleren kan ikke velge hvor mange eller hvor. |
| Hvordan tørking telles | **Én tørrhet per hesje** (0–1, snitt vektet etter mengde når nytt gras henges på). Tørr dag: `+1/dry_days`. Våt dag: `−rain_setback`. Tas inn når tørrhet ≥ 1 og de siste `dry_last_days` dagene var tørre. *(Claudes valg)* | Tørrhet per vasse: mye tilstand og lite spill. |
| Råte | **Etter `rot_after` våte dager på rad** mister hver hesje `rot_rate` av graset per videre våt dag; gras som ligger slått på bakken (slåttengas stakk) mister `ground_rot_rate` per våt dag fra første dag. Tapt føres som tapt. *(Claudes valg)* | Råte bare ved frost: regnet ville bare forsinke. |
| Vinter | **Dag 210** (vinterens første dag): gras på bakken og på hesjer som ikke er tatt inn, er tapt (hendelse). *(Claudes valg)* | Frostdag per hesje: hesja har ingen vekstsesong; dag 210 er enklere å forstå. |

## Detaljer

### Vær
- `Weather : uint8_t { Dry = 0, Rain = 1, Snow = 2 }`. Våt = Rain utenom vinteren, Snow om vinteren.
- Ny `Pcg32 weather_rng_` (seed fra bosettingens seed, egen sekvens), `Weather weather_` (dagens),
  `int dry_streak_` (dager i strekk tørt, dagens med), `int wet_streak_`, `float wetness_` (dalens snittnedbør over
  land, regnet ved `start`).
- Nytt vær trekkes først i `new_day()` (før alt annet som bruker været). Dag 0 i spillet: tørt.
- `SettlementParams`: `rain_base = 0.12f`, `rain_per_precip = 0.33f`, `rain_persist = 0.5f`.
- `float rain_chance(int days_ahead) const` (1–3): Markov fra dagens vær. `Weather weather() const`.
- Hendelse `WeatherChange` kun når det går fra tørt til vått eller omvendt? Nei – for mye støy. Ingen
  hendelse; været vises i klokkelinja. *(Claudes valg)*

### Hesje
- `BuildingType`: `bool hay_rack`, og `hay_capacity` (fra M9) brukes som plass på hesja.
- **hesje**: «Hesje», 1×4, 2 tømmer, arbeid 40, 0 plasser, ikke gåbar, `hay_rack`, `hay_capacity` 40.
- `Building`: `hay` (gras/høy på hesja) og `hay_reserved_in` (fra M9), ny `hay_reserved_out`, ny `float dryness`.
- **Henging**: ny jobb `HangHay` fra slåttengas stakk (`grain_stack`, reservert med `stack_reserved`) til
  nærmeste hesje med plass (`hay + hay_reserved_in + n ≤ hay_capacity`), `n = min(carry, tilgjengelig, plass)`.
  Ved ankomst: `dryness = (dryness × hay) / (hay + n)`, `hay += n`.
- **Slåttekarene**: 1. henge gras fra egen slåttengs stakk når en hesje har plass; 2. slå. Arbeidsfolk henger også
  (`job_from_field` for slåtteng går til hesje i stedet for lager).
- **Tørking** (én gang per dag, etter været): hesjer med `hay > 0`: tørr dag `dryness = min(1, dryness +
  1/dry_days)`; våt dag `dryness = max(0, dryness − rain_setback)`.
- **Klar**: `hay_ready(b)` = `dryness ≥ 1 && dry_streak_ ≥ dry_last_days`.
- **Inn**: ledige bærere tar klart høy fra hesja til nærmeste lager som tar høy (`HaulFromStack` via `stack_of`:
  hesje → `{Hay, &hay, &hay_reserved_out}`), `n = min(carry, tilgjengelig)`. Fjøsets arbeidere henter fra lager
  eller klare hesjer.
- **Råte**: når `wet_streak_ > rot_after` (4): hver hesje mister `floor(rot_acc)` der `rot_acc += (hay −
  hay_reserved_out) × rot_rate` (0,1); slåttengas stakk (ikke reservert del) mister likt med `ground_rot_rate`
  (0,1) fra første våte dag. Hendelse `HayRotted` (a = bygg, b = mengde) én gang per bygg per regnperiode.
- **Vinter**: dag 210 går alt gras på hesjer og slåttengstakker (ikke reservert del) tapt; hendelse `HayLost`.
- `SettlementParams`: `dry_days = 14`, `dry_last_days = 3`, `rain_setback = 0.07f`, `rot_after = 4`,
  `rot_rate = 0.1f`, `ground_rot_rate = 0.1f`.
- Riving av hesje: «Hesja har høy» når `hay > 0`.

### Følger for M9
- Slåttengas stakk er nå slått gras som ikke er hengt opp: den bæres til hesjer, ikke til lager, og er ikke
  høykilde for fjøset. Spoil (korn) gjelder fortsatt ikke.
- `goods_in_world(Hay)` teller også `hay` på hesjer (allerede generelt via `b.hay`).
- `Overview`: `hay` (i lager og fjøs), ny `hay_drying` (på bakken og hesjer). `hay_days` regnes av `hay`.

### Lagring og hash
- `kSaveVersion = 4`. Lagres og hashes: `weather_rng_`, `weather_`, `dry_streak_`, `wet_streak_`, `wetness_`,
  nye byggfelt (`hay_reserved_out`, `dryness`, `rot_acc`), og `rot_reported` per bygg (bool for hendelsen).

### Godot
- Extension: `get_weather()` → `{weather: "tørt"/"regn"/"snø", dry_streak, rain_chance: [p1, p2, p3]}`;
  hesje-felt i `get_buildings()` (`hay_rack`, `dryness`, `ready`); `hay_drying` i oversikten; hendelser
  «Regnet har råtnet N høy på Hesje 3» og «N gras ble ikke tørt før vinteren»; oppgavetekst «henger gras på …».
- Klokkelinja: «Sommer, dag 26 – år 1  Regn (3 tørre dager)… Varsel: 40 %, 35 %, 30 %».
- Hesjepanel: «Gras: n/40», «Tørrhet: 60 %», «Kan tas inn: ja/nei (k av 3 tørre dager)».
- «Bygda»: «Høy: N i hus, M tørker».
- Tegning: hesje som brun strek med grønt gras (gulere jo tørrere); lett blått regnslør eller hvite snøprikker over
  kartet på våte dager.

## Testing
- Kjerne: været er deterministisk og uavhengig av andre trekk (samme fødsler som uten vær-koden: hash for et
  løp uten slåtteng lik mellom to kjøringer og M7-balansen uendret); andelen våte dager følger nedbøren (våt dal
  ≥ tørr dal + 0,15 over 3 år); vedvarenhet (P(vått|vått) > P(vått|tørt)); varsel er Markov-tall; henging til
  hesje; tørking 14 tørre dager → klar etter 3 tørre dager; regn setter tilbake; råte etter 4 våte dager; tap dag
  210; fjøset henter fra klar hesje, ikke fra uklar; riving; lagring rundt med vær; versjon 3 avvises; et år med
  to slåttenger og fire hesjer ved frø 42 gir minst 60 % av det slåtte høyet i hus.
- Godot: røyktest (vær, hesjetype), flyttest (vær i klokkelinja, hesje i menyen, hesjepanel).
