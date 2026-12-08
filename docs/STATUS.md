# Status – kartgenerering (M0–M2)

*Oppsummering for nye tråder, både i Claude Code og i claude.ai-prosjektet «Song Of The Soil».
Sist oppdatert: 8. desember 2026. Samme innhold ligger i prosjektet som `status/kartgenerering-status.md`.*

## Hvor ting ligger
- **Kode:** https://github.com/TrygveHeg/Song-of-the-soil (gren `main`)
- **Design:** `docs/designdokument.md` (v0.9). Hovedkopien ligger i claude.ai-prosjektet.
- **Python-prototype av kontinentgeneratoren:** `prototype/mapgen.py`
- **Arbeidsliste:** `docs/PORTING.md`. **Kontekst for Claude Code:** `CLAUDE.md`

## Ferdig
- **M0 – Oppsett:** C++17-kjerne (`core/`, ingen Godot-avhengighet), GDExtension (`extension/`,
  godot-cpp 4.5, fungerer i Godot 4.5–4.7), Godot-prosjekt (`game/`), tester og CI.
  Extension og røyktest er kjørt i Godot.
- **M1 – Kontinentgenerator:** Hele generatoren i C++ (ca. 1,5 s per kart, 320×448 ruter à ca. 1 km):
  grunnformer, spesialformasjoner (øygruppe, skjærgård, store innsjøer, høyfjellsvidde), fjellplatå,
  erosjon og fjorder, vann, klima, jordsmonn, biomer, geologi, fiske, vilt, vannkraft, regioner og
  startsteder. Spillbarhetskontrollene er automatiske tester.
- **M2 – Dalkart:** 3×3 km rundt valgt landrute, 1000×1000 ruter à 3 m (ca. 2–3 s). Arver høyde,
  klima, innsjøer, elver (inn- og utløp etter kontinentets avrenning), geologi m.m. og legger på
  knauser, bekker, grunntyper, fruktbarhet, vegetasjon, skog og forekomster.
- **Godot:** Kontinentvisning (29 overlegg, startsteder, fiskeplasser) og dalvisning (venstreklikk på land).

## Rettet etter første kjøring i Godot
- Forekomster i dalen: antallet fulgte bare kontinentets malmverdier, som er 0 i det meste av
  lavlandet, så startstedsdalene fikk 0 forekomster. Nå følger antallet forholdene i dalen selv
  (myr gir myrmalm, riktig berggrunn gir kobber/kleberstein/skifer/kalk) pluss et tillegg fra
  kontinentet. Omtrent 3 av 4 startstedsdaler får minst én forekomst; resten mangler myr og
  egnet berggrunn. Endringen gir andre daler enn før for samme seed.

## Gjenstår
- Generering i bakgrunnstråd, fargeskalaer og tegnforklaring på overlegg, grunnformer fra JSON.
- Dalkart: spillbarhetskontroll for startsteder, litt stripete bekkemønster i bratte fjordlier.

## Grensesnitt som nybygger-arbeidet (M3) kan bygge på
- Dalen (`sots::Valley`, i Godot `SotsValley`): `height_m`, `slope`, `ground` (hav, innsjø, elv,
  berg, tynt jordlag, morene, leire, elveslette, myr, strand, isbre), `vegetation`, `tree_density`,
  `fertility`, `deposit`, `stone`, `peat`, `fish`, `reindeer`, `elk`, `grow_days`, `t_summer`, `t_winter`.
- Målestokk: 1 rute = 3 m. Et hus ca. 2–4 ruter, en åker 20–60 ruter.
- All simulering skal ligge i `core/` (C++), deterministisk med `sots::Pcg32`.
