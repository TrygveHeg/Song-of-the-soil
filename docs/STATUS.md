# Status – kartgenerering, nybyggere og økonomi (M0–M4)

*Oppsummering for nye tråder, både i Claude Code og i claude.ai-prosjektet «Song Of The Soil».
Sist oppdatert: 9. desember 2026. Samme innhold ligger i prosjektet som `status/kartgenerering-status.md`.*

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

- **M3 – Nybyggere som går:** `sots::Settlement` med klokke (20 tick/s ved 1×, år = 24 000 tick),
  50 nybyggere i 10–14 husholdninger med navn (patronym), alder, egenskaper, familie og genom
  (5 gener, ikke uttrykt ennå). A* på 1000×1000 ruter med terrengkostnad (helning, myr, skog,
  vadesteder; dype elver, innsjøer og steinblokker stenger) og telt budsjett per tick, så et langt
  søk fordeles over flere tick. Trær og steinblokker er enkeltobjekter i dalen (`Valley::objects`),
  tegnet med shader. I Godot: «Bosett», hastighet (pause/1×/3×/10×, mellomrom), infopanel med
  familie, F1 feilsøking (sti), G = alle hit. Design: `docs/superpowers/specs/2026-12-08-m3-nybyggere-design.md`.

- **M4 – Økonomi (tømmer → hus):** Bygg fra `game/data/buildings.json`: lager (6×6, gangbart,
  10 tømmer per rute), tømmerhogst (2×2, 6 tømmer, 4 plasser, radius 40) og tømmerhus (3×3,
  20 tømmer, 1 husholdning). Startlager med 30 tømmer ved bosettingspunktet. Tømmerhoggere feller
  trær og bærer stokker til lageret; arbeidsfolk (15–60 år uten fast plass) bærer tømmer til tomter,
  rydder trær på tomta, bygger og bærer løse stokker til lager. Alt er reservert, så ingen stokk
  hentes av to og ingen tomt får for mye. Mål som ikke kan nås merkes «Kan ikke nås» i 2000 tick.
  Ferdig hus → husholdningen med lavest id uten hus flytter inn. I Godot: byggemeny med
  forhåndsvisning, byggpanel (fremdrift, arbeidere −/+, lager, beboere), «Tømmer: N» øverst,
  felte trær forsvinner fra kartet. Design: `docs/superpowers/specs/2026-12-08-m4-okonomi-design.md`.

## Rettet etter første kjøring i Godot
- Forekomster i dalen: antallet fulgte bare kontinentets malmverdier, som er 0 i det meste av
  lavlandet, så startstedsdalene fikk 0 forekomster. Nå følger antallet forholdene i dalen selv
  (myr gir myrmalm, riktig berggrunn gir kobber/kleberstein/skifer/kalk) pluss et tillegg fra
  kontinentet. Omtrent 3 av 4 startstedsdaler får minst én forekomst; resten mangler myr og
  egnet berggrunn. Endringen gir andre daler enn før for samme seed.

## Gjenstår
- Generering i bakgrunnstråd, fargeskalaer og tegnforklaring på overlegg, grunnformer fra JSON.
- Dalkart: spillbarhetskontroll for startsteder, litt stripete bekkemønster i bratte fjordlier.

## Gjenstår etter M4
- Ingen behov, mat eller årstider ennå (M5). Ledige nybyggere vandrer rundt hjemmet.
- Bare én vare (tømmer). Rive, flytte eller avbryte bygg kommer senere.
- Plassholdergrafikk: trær fra `tools/make_object_atlas.py`, bygg tegnes med `_draw`; byttes mot ekte sprites.

## Grensesnitt som nybygger-arbeidet (M3) kan bygge på
- Dalen (`sots::Valley`, i Godot `SotsValley`): `height_m`, `slope`, `ground` (hav, innsjø, elv,
  berg, tynt jordlag, morene, leire, elveslette, myr, strand, isbre), `vegetation`, `tree_density`,
  `fertility`, `deposit`, `stone`, `peat`, `fish`, `reindeer`, `elk`, `grow_days`, `t_summer`, `t_winter`.
- Målestokk: 1 rute = 3 m. Et hus ca. 2–4 ruter, en åker 20–60 ruter.
- All simulering skal ligge i `core/` (C++), deterministisk med `sots::Pcg32`.
