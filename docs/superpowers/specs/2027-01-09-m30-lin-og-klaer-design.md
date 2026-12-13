# M30 – Lin og klær (design)

*9. januar 2027. Valgt av Claude: kulda var det som tok flest liv da Trygve spilte (41 frøs i hjel). Ved og hus er de
eneste svarene i dag. Klær gir et tredje svar og en ny vareskjede på gården, i samme form som jernverktøyet (M28):
en vare på lager som gjelder hele bygda og slites.*

## Hensikt
- Linåker gir lin; vevstua gjør lin til klær; klær på lager gjør at folk fryser saktere.
- Ikke-mål: sau og ull, skinn fra jakt, klær per person (klær er felles, som verktøyet), farging og handel.

## Spillregler
- **Varer:** `lin` (Lin, vekt 1, bør 5) og `klaer` (Klær, vekt 1, bør 4). Lagres på lager.
- **Linåker** (som åkeren: 8×8, 4–12 ruter, gratis, 4 arbeidsplasser): sås og høstes som korn, med samme vår, frost,
  uår og møkk. Gir 6 lin per rute ved fertilitet 1 (åkeren gir 16 korn). Under «Mat og dyr».
- **Vevstue** (2×2, 8 tømmer, arbeid 200, 2 arbeidsplasser): bygg uten vasshjul (som blesterovnen). 3 lin blir 1 klær på
  150 tick. Går hele året. Under «Råvarer».
- **Klær:** Når det finnes klær på lager, har bygda klær: alle mister varme 30 % saktere i kulda (ute og inne).
  Klærne slites bare på kalde dager: 0,005 klær per person (også barn) per kald dag – ca. 39 klær for 50 personer i en
  vinter på 155 dager. Hendelser når bygda får klær og når klærne er slitt ut.

## Kode (core)
- `Good::Flax`, `Good::Clothes` (`kGoodCount` 15). `BuildingType::field_crop` (Grain; Flax for linåkeren) –
  `crop_good()` gir Grass for slåtteng, ellers `field_crop`.
- `stock_in_stores(Good)` (erstatter `iron_in_stores`). `clothes_on_`, `clothes_wear_acc_` (lagres, hashes),
  `clothes_day` i `new_day`. Varmetapet i `update_needs` ganges med `clothes_cold` når bygda har klær.
- Typene `linaker` (nr. 24) og `vevstue` (nr. 25). Hendelser 28 (`ClothesOn`) og 29 (`ClothesOff`).
- Lagringsformat 21 (20 lastes med 13 varer, uten klær).

## Grensesnitt
- «Bygda»: «Lin: N, klær: N» og «Klær: ja – folk fryser 30 % saktere, slites N klær per kald dag» / «nei».
- Ressurslinja: lin og klær når bygda har noe av dem (som malm og jern).
- Grafikk: lin (bunter av linstrå) og klær (brettede vadmels- og linplagg) i varebildet; linåkeren tegnes som åkeren med
  et blått skjær mens den vokser (linblomstene); vevstua som et lite hus med en vevstol utenfor.
