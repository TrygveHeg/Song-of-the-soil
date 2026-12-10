# M17 – Naturfarer: flom og snøskred (design)

*20. desember 2026. Valgt av Claude etter M16 på oppfordring fra Trygve («fortsett med anbefalt steg»). «Naturfarer:
ras, flom og dårlige år» sto på parkert-lista. Visjonen sier at hovedmotstanderen er naturen, og pilar 1 sier at
landskapet bestemmer hva som kan bygges hvor. Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de
er merket *(Claudes valg)*.*

## Hensikt
I dag er et sted i dalen bare godt eller dårlig for bygg (helning, jord, vann). Elvebredden er like trygg som
bakken ovenfor, og fjellfoten like trygg som midt i dalen. M17 gir dalen farer som følger landskapet:
lave elvesletter og strender flommer, og bratte, snørike fjellsider sender skred om vinteren. Farene er
synlige som overlegg og i byggemenyen før spilleren bygger («lesbart kaos»), så det er et valg å bygge der.

## Mål
1. **Farekart** regnes ut i dalgeneratoren (`compute_hazards`, uten tilfeldighet) som to lag, `flood_risk` og
   `avalanche_risk` (0–1):
   - **Flomfare**: landruter innen 15 ruter fra elv (vannføring ≥ 2) eller 8 ruter fra innsjø. Faren er
     (1 − høyden over vannet / stigningen) × (1 − (avstand / (rekkevidde + 1))²). Stigningen er 1–4 m for elv
     (etter vannføring opp til 20) og 1,5 m for innsjø. Havet flommer ikke (stormflo er utenfor).
     *(Rettet etter at kartet ble sett på: uten avstandsdemping ble flate innsjøbredder et jevnt bånd med skarp
     kant 15 ruter ut.)*
   - **Rasfare**: utløsning der helningen er 0,6–1,2, snøen ≥ 0,25 og skogen ≤ 0,3 (skog binder snøen). Fra hver
     utløsningsrute følger skredet bratteste fall og stopper 10 ruter etter at helningen er under 0,25, eller ved
     vann. Faren = 1 − e^(−0,05 · sum av styrkene) (styrke = snø / 0,6, høyst 1). Naboruter får 60 % av faren.
2. **Flom** én gang per dag:
   - **Vårflom** dag 30–59 med sjanse 1,2 % per dag (≈ 30 % per vår). **Regnflom** utenom vinteren når det har
     regnet minst 5 dager i strekk, med sjanse 5 % per dag.
   - Styrken s er tilfeldig mellom 0,4 og 1. Ruter med flomfare ≥ 1 − s står under vann.
   - **Virkning**: ferdige bygg som koster tømmer, mister tilstand: 0,4 × andelen av fotavtrykket under vann,
     halvparten med grunnmur. Faller tilstanden til 0, faller bygget sammen. Sådde og modne åkerruter (og slåtteng)
     under vann blir brakk (som ved frost). Gras på hesjer tapes etter andelen under vann. Stokker på bakken under
     vann skylles bort, utenom dem noen er på vei for å hente.
   - Hendelse med antall bygg som ble skadet og åkerruter som ble tapt. Vårflommen meldes alltid, regnflommen
     også.
3. **Snøskred** om vinteren på dager med snø, når det har snødd minst 2 dager i strekk, med sjanse 6 % per dag:
   hvert ferdig bygg med rasfare r i fotavtrykket (største verdi) tas med sjanse 0,3 · r (faller sammen, uansett
   grunnmur). Hver levende person på en rute med rasfare r omkommer med sjanse 0,3 · r (dødsårsak «snøskred»).
   Hendelsen meldes bare når skredet tar noe.
4. **Synlig fare**: overleggene «Flomfare» og «Rasfare» i dalvisningen. Forhåndsvisningen ved bygging viser
   «Flomfare 60 %» / «Rasfare 30 %» når faren er over 5 %. Byggpanelet viser faren der bygget står, og «Bygda»
   viser hvor mange bygg som står i fareområder.

## Ikke-mål
- Stormflo fra havet, jordskred og steinsprang, isgang, skogbrann.
- «Dårlige år» (uår): blir stående på parkert-lista.
- Tiltak mot farer (vollar, skredoverbygg) og varsel før skred.

## Anti-mål
- **Gamle daler endres**: farekartene er nye lag. De andre lagene og tilfeldigheten i dalgeneratoren er uendret
  (sjekksummen holder).
- **Farene endrer annen tilfeldighet**: egen generator (`hazard_rng_`, egen sekvens), som bare trekkes når dalen
  har slik fare og vilkårene holder. Syntetiske testdaler uten farelag får ingen farer.
- **Ulik simulering etter lasting**: generatoren lagres og hashes; farelagene regnes ut på nytt fra dalen.
  Lagringsformat versjon 11.
- **Treg generering**: farene skal ta under 1 s, også i den brattest dalen (målt 0,85 s; ellers 10–300 ms).

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvor farene regnes | **I dalgeneratoren** som lag. Da gir dalens lagliste overlegg gratis, og simuleringen bare leser. *(Claudes valg)* | I `Settlement::start`: må regnes på nytt ved lasting, og gir ikke overlegg uten egen kode. |
| Hvordan skredet treffer | **Per bygg og person med sjanse etter faren** (r · 0,3) på en skreddag. Faren på kartet betyr da direkte hvor farlig det er. *(Claudes valg)* | Ett skred langs ett løp fra en tilfeldig utløsning: tro mot naturen, men nesten aldri i nærheten av bygda; skredfaren blir usynlig i spillet. |
| Flomens utbredelse | **Terskel**: én styrke per flom, og alle ruter med fare over 1 − s er under vann. Det er sammenhengende og lett å lese. *(Claudes valg)* | Tilfeldig per rute: flekkete og vanskelig å forstå. |

## Detaljer
- `HazardParams` og `compute_hazards(Valley&)` i `valley.hpp` / `hazards.cpp`; kalles sist i `generate_valley`.
- `DeathCause::Avalanche = 6`. Hendelser `SpringFlood = 16`, `RainFlood = 17` (a = bygg skadet, b = åkerruter) og
  `Avalanche = 18` (a = bygg tatt, b = omkomne).
- `Settlement::hazard_day()` i `new_day` etter `field_day_tick`. `flood(strength, spring)` og `avalanche()` er
  offentlige for tester. `hazard_at(x, y, w, h)` gir største flom- og rasfare i et fotavtrykk.
- Parametre: `flood_spring_first = 30`, `flood_spring_last = 59`, `flood_spring_per_day = 0.012`,
  `flood_rain_streak = 5`, `flood_rain_per_day = 0.05`, `flood_min_strength = 0.4`, `flood_damage = 0.4`,
  `avalanche_streak = 2`, `avalanche_per_day = 0.06`, `avalanche_hit = 0.3`.
- `Overview::flood_exposed`, `avalanche_exposed`: ferdige bygg med fare > 0,1.

## Godot
- `SotsValley`: lagene `flood_risk` og `avalanche_risk`. `SotsSettlement`: `get_hazard(x, y, w, h)` →
  `{flood, avalanche}`; dødsårsaken «snøskred»; hendelsestekster; oversikten har `flood_exposed` og
  `avalanche_exposed`.
- Overleggene «Flomfare» og «Rasfare». Faren vises i forhåndsvisningen og i byggpanelet, og «Bygda» får linja
  «I fareområder: n bygg (flom), m (ras)».

## Testing
- Kjerne:
  - `compute_hazards` på syntetiske daler: elvebredd lav → høy flomfare, høyt over elva → 0; bratt snøfjell gir
    rasfare i løpet nedenfor, skog i utløsningen gir ingen, og flat dal gir ingen.
  - Flom skader bygg i fareområdet (halvt med grunnmur), tømmer bygg uten tilstand, gjør åkerruter brakk og
    skyller bort stokker. Regnskapet holder.
  - Skred med høy fare tar bygg og folk. Ingen trekk fra generatoren uten fare.
  - Lagring rundt (versjon 10 avvises), og dalens sjekksum er uendret.
- Godot: røyktest (lagene finnes, `get_hazard`), flyttest (tekstene).
