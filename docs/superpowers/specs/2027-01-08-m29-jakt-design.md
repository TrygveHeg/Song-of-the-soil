# M29 – Jakt (design)

*8. januar 2027. Valgt av Claude fra parkert-lista («Jakt, og flere husdyr»). Dalen har allerede lagene elg og rein, og
utforskeren gjør dem kjent (M22). Jakt gir innlandsbygder uten fiskevann en ekstra matkilde, og dyrene kan jaktes ut.*

## Hensikt
- Ny matvare, kjøtt, fra ei jegerbu i skog og fjell med vilt.
- Viltet tar slutt der det jaktes hardt og kommer langsomt tilbake, så jegerbuer bør spres.
- Ikke-mål: skinn og pels, jakt med fangstgraver, husdyrslakt, sau og geit (står fortsatt på parkert-lista).

## Spillregler
- **Vare:** `kjott` (Kjøtt, vekt 1, bør 4). Mat som ikke råtner (tørket og saltet); lagres på lager og i stabbur.
  Kjøtt teller som eget slag i variert kost, i «mat for N dager», i innflytting og i matbiten ved lageret.
- **Jegerbu** (2×2, 6 tømmer, arbeid 150, 2 arbeidsplasser): «Mat og dyr». Viltet er snittet av elg + rein (høyst 1)
  over *utforskede* landruter med vilt innen 15 ruter fra bua. Den må ha minst 20 slike ruter og et snitt på minst 0,15.
  Én kjøtt tar 100 / viltrikhet arbeids-tick (som fiskebua). Jakt hele året. Stakken tar 20 kjøtt.
- **Utjakting:** Hver kjøtt senker buas vilt med 1 % (av det som er igjen). Hver dag vokser viltet 2 % av avstanden opp
  mot det området gir (som da bua ble bygd). Jegerbuer innen 30 ruter fra hverandre deler skaden: alle buer i nærheten
  mister det samme.

## Kode (core)
- `Good::Meat` (`kGoodCount` 13). En felles liste `kFoodGoods` (korn, mel, ost, fisk, kjøtt) brukes alle steder der mat
  ramses opp.
- `BuildingType::hunt` (jegerbua er en `fishery` med `hunt`): `catch_good()` gir Fish eller Meat. `fishing_water` regner
  vilt for jaktbuer; `fishing_frozen` er aldri sann for jakt. Bygg har `game_base` (viltet da bua ble bygd, lagres).
  `hunt_day` i `new_day` lar viltet vokse tilbake. Typen er nr. 23.
- Lagringsformat 20 (19 lastes med 12 varer, `game_base` = dagens vilt).

## Grensesnitt
- Panelet: «Vilt: 64 % (fullt: 80 %)», «Kjøtt i stakken: 3/20». Plassering: «for lite vilt her (12 %)».
- Ressurslinja og «Bygda»: kjøtt.
- Grafikk: kjøtt (tørket kjøtt på hjell / skinker) i varebildet; jegerbua som en lav bu med torvtak og et gevir over døra.
