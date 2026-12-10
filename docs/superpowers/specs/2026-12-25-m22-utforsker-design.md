# M22 – Utforsker (design)

*25. desember 2026 · ønske fra Trygve etter prøvespilling, design og valg av Claude*

## Hvorfor
Trygve: «Ideen med utforskeren er at den skal finne ressurser. Nå er de markert i kartet. Det vil jeg at fjernes,
så det må en utforsker til for å finne dette.» I dag viser dalkartet forekomster (ringer og liste), og overleggene
viser stein, fisk, torv og vilt overalt. Kontinentkartet har overlegg for malm, stein, fiske og vilt, og markører
for fiskeplasser. Da er det ingenting å lete etter.

## Mål
- Ressursene er ukjente til noen har vært der: bygda kjenner bare nærområdet ved start.
- En **utforskerbu** der spilleren setter folk til å lete (en jobb, ikke en figur man styrer – pilar 3).
- Utforskeren går selv til nærmeste ukjente område, undersøker det og gjør det kjent; funn meldes i hendelsene.

## Ikke-mål
- Utforsking i nabodalene (krever simulering over flere daler; kan komme senere).
- Gruvedrift: forekomstene har ennå ingen bruk utover å være kjent. Tetthet og sjanse for funn justeres senere.
- At plasseringsreglene for steinbrudd og fiskebu skjules: de sier fortsatt «for lite stein her».

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Kjent-kart i grove ruter (10×10 dalruter) + utforskerbu med jobb** *(valgt)* | Lite data (100×100), deterministisk, lett å vise som maske på overleggene. |
| Synsfelt fra alle folk (de oppdager det de går forbi) | Gjør utforskeren unødvendig; mye regning hvert tick. |
| Tilfeldige funn per tur (som SoS-prospektering uten kart) | Mister koblingen til landskapet. |

## Regler
- **Kjent område:** rutenett med celler på 10×10 dalruter. Ved start er alle celler med sentrum innen 50 ruter fra
  opphavet kjent. Det som ligger i ukjente celler, vises ikke.
- **Utforskerbu:** 2×2, 8 tømmer, 200 arbeid, 2 arbeidsplasser (fast størrelse, ingen grunnmur).
- **Jobben:** utforskeren velger den ukjente cellen nærmest seg (ring for ring utover; lik avstand: lavest indeks)
  som har en framkommelig rute i samme område, og som ingen annen utforsker er på vei til. Utforskeren går dit,
  undersøker i 150 tick og gjør alle celler innen 2 celler (5×5) kjent, og velger så neste.
  Celler uten framkommelig rute i området hoppes over (de blir kjent når noen kommer nær nok, eller etter en bro).
- **Funn:** når en forekomst blir kjent, kommer hendelsen «Utforskeren fant myrmalm (rikhet 96 %)».
- **I spillet:** overleggene Stein, Torv, Forekomster, Fisk, Rein og Elg viser bare kjente celler; ukjent land er
  skyggelagt. Ringene for forekomster og lista i infopanelet viser bare kjente forekomster. Før bosetting er
  ressursoverleggene tomme. «Bygda» viser hvor stor del av dalen som er utforsket.
- **Kontinentkartet** mister overleggene for malm, stein, fiske, skrei, laks, rein, elg og torv, og markørene for
  fiskeplasser (startstedene blir).

## Teknisk
- `Settlement::explored_` (`Grid<uint8_t>`, celle = `p_.explore_cell` = 10), `explore_known_radius` = 50,
  `explore_ticks` = 150, `explore_reach` = 2. `explored(x, y)`, `explore_cells(cx, cy, r)` (gir funn-hendelser).
- `BuildingType::explorer`; byggtypen `utforskerbu` legges sist (17 typer). `JobKind::Explore` sist i lista.
  Reservasjon av målcelle per utforsker (`Job::target` = celleindeks, i jobben), ikke lagret separat.
- Hendelse 21 `Discovery` (a = forekomstens indeks i `Valley::deposits`).
- Lagringsformat 14 (kjent-kartet). Versjon 12 og 13 lastes med startområdet som kjent.
- Extension: `get_explored_image()` (L8, én piksel per celle), `is_explored(x, y)`, `get_known_deposits()`;
  oversikten `explored_share`. Typen har `explorer`.
