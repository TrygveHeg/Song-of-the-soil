# Spesifikasjon M58: Ansikter fra gener

*16. desember 2026. **Språk (v0.75):** all tekst spilleren ser, er på engelsk (`docs/ORDLISTE.md`).*

*Ønske fra Trygve: portretter som viser hvordan folk ser ut ut fra genene, slik han fikk det til
i Rumours, men raffinert videre. Designdokumentet (v0.74) har en kort oppføring som viser hit. Tallene er startverdier.*

**Plass i planen:** M58, men kan kodes før M46–M57: det berører ikke spillbalansen. Det bør komme **før M50
Bygdebok** (boka viser portrettene), og det gir mest når M51 (sykdom, kopparr) og M47 (brannskader) finnes.

**Status (17. desember 2026): alle tre fasene er ferdige.** Trygve så prøvearket og syntes bildene var bedre *før* malingen:
**malefilteret og detaljmasken er droppet**, og portrettet er studiobildet slik det er, tegnet i minst dobbel størrelse og
skalert ned. Arkene er `docs/portrettark_merker.jpg` (fase 2), `docs/portrettark_slekt.jpg` (en familie) og `docs/portrettark_folk.jpg` (aldre, skjegg og klær).
Avvik fra teksten under (som ellers gjelder):
- 3.4: kravet til slektslikhet er < 0,8, ikke 0,6: med én av to alleler fra hver forelder er forventet avstand mellom
  søsken √½ ≈ 0,71 av tilfeldige par. Målt: søsken 0,70, barn–forelder 0,71.
- 4.1: sju kroppsformer (baby, barn, voksen og gammel for hvert kjønn), glidende etter alder. De minste vises litt større.
- 4.2 og 4.6: hår, bryn, vipper og klær er MakeHuman-deler (bare dem som selv er merket CC0) bundet til hodet, ikke hårkort
  vi lager selv. Skjegget er huden tegnet i 24 lag med tverrsnitt av strå; skautet er eget.
- Kvinnene har egne flettefrisyrer (v0.92): to fletter over skuldrene, kronflette og oppsatt knute, laget som tre strenger
  langs en bane (`tools/portrait/braid.py`) oppå hårkappa fra ponytail01. Den runde filthatten er også egen. Krøllene og
  stråhatten fra MakeHuman så moderne ut og er tatt ut, og stripene er fjernet fra skjorta, jakka og blusen.
- En skallet mann har ikke hårflater: kransen av kortklipt hår er tegnet på huden som skjegget (delen `fringe`), og den malte
  hårskyggen i hudteksturen er dempet fra tinningene. Hårflatene til frisyrene hadde et indre lag som ble flekkete og
  blåhvitt der vikene skar gjennom. Menn med hatt eller lue har den flate frisyren short04, og håret går opp under hatten.
- 4.4: porer og rynker kommer fra hudteksturer for ung, middelaldrende og gammel, ikke bakte normalkart.
- 5.2 og 5.3 (maling, tvilling, referansebilder) utgår. Prøvebenken er `tests/portrait_lab.gd`.
- 5.4: portrettene ligger bare i minnet (høyst 600): et bilde tar 10–15 ms, så det er ikke raskere å lese PNG fra disk.
- 5.5 (levende portrett) er laget i fase 2: blunk hvert 3.–6. sekund, pust og humør som glir over ett sekund, 20 bilder i
  sekundet. Det virker både i personvinduet og i det store portrettet, og bare mens det vises. Døde er stillbilder.

Fase 2 slik den ble:
- `weathered` er andelen utearbeid (fra livshistorien) ganget med alderen, i tideler. Huden blir grovere, rødere og mørkere,
  og rynkene kommer inntil ti år tidligere. Det er hudteksturene som brukes, ikke bakte normalkart.
- Merkene tegnes i hudshaderen i teksturkoordinater, så de følger alle ansiktsformer: arr på kinnet (sto i rasløpet og
  overlevde), brannsår ved tinningen (kom seg ut av et hus som brant ned, eller slukket til det siste), kopparr (et tydelig
  tilfelle av farsott) og frostskadd nese (helsa under halv mens en frøs). De nevnes i beskrivelsen og livshistorien.
- Kartfiguren har hårfarge, hudtone og bart eller dekket hode som i portrettet.
- Portretter i hendelsesloggen og under varsellinja (slik folk så ut da det hendte), på gravplassen (bleknet) og i
  bygdeboka (eieren med ektefelle per gard, paret per slekt), også i HTML-eksporten.

---

## 1. Hva Rumours har i dag (gren `feat/lineage`, ikke flettet inn i `master`)

Rumours valgte **metode C** (`docs/specs/client/PORTRAIT.md`, versjon 2, godkjent 29.11.2026). Fase 1 er ferdig:

| Del | Filer i Rumours | Hva den gjør |
|---|---|---|
| Hode | `tools/portrait/makehuman.py`, `fetch_makehuman.py`, `art/blender/portrait_head.py` | MakeHumans CC0-grunnmodell (byste) med 44 formnøkler fra 80 formmål, øyeepler som følger øyehulen, bakt AO og masker (rødme, bryn, skjeggstubb, lepper, fregner) som punktattributter. Eksport til `head.glb`. |
| Hår, skjegg, klær | `tools/portrait/wear.py`, `art/blender/portrait_wear.py` | 23 deler som egne `.glb`: fire frisyrer, flette, knute, tre skjegg, skjorte, vest, trøye, kofte, frakk, liv, prestekjole, topplue, skaut, hatt, sydvest. Hår i lokker med tjafset kant og Kajiya–Kay-glans. |
| Rigg | `godot_client/assets/portrait/rig.json`, `PortraitRig.gd`, `tools/portrait/rig.py` | `look` → formvekter (to nøkler per kanal, modellert ved −0,4/1,4), farger, valg av hår og klær etter fast hash av id. Samme regler i Godot og i Blender-tvillingen. |
| Studio og maling | `studio.json`, `PortraitStage.gd`, `portrait_paint.gdshader`, `tools/portrait/paint.py` | `SubViewport` med kamera i trekvart og tre lys, 2× supersampling, Kuwahara-maling, kontur, palett og lerret. Numpy-tvilling av shaderen, testet mot hverandre. |
| Mellomlager og visning | `PortraitCache.gd`, `LargePortrait.gd`, `PortraitLab.tscn` | Kø (18 ms per portrett), 300 teksturer, PNG ved lagringsfila; stort portrett med beskrivelse og slektsrad; prøvebenk med glidere, «Mutasjon» og «Barn av to». |
| Gener | `entities/genome.py`, `entities/phenotype.py` | 63 kontinuerlige gener (to flyttallsalleler, modus blend/dominant/ekstrem), 30 av dem utseende, regionale snitt. |

Jeg har rendret Rumours' fase 0-familie med Blender-tvillingen. Det som går igjen, er notert i Rumours' egen
STATUS, og det samme ses på arket:

| # | Svakhet | Kilde |
|---|---|---|
| S1 | Håret leser som en tett hette eller lue i kortstørrelse; kinnskjegget som en stropp. | STATUS 29.11 (runde 2–4), arket |
| S2 | Store mørke øyne gir mørke flekker i øyekroken; brune iriser blir klatter etter malingen. | STATUS 1f |
| S3 | Malefilteret behandler øyne, munn og hud likt, så ansiktet mister blikk og uttrykk; fregnene får kanter. | arket, STATUS 1b |
| S4 | Med få gener ser alle like ut; et spedbarn ser ut som en tiåring. | STATUS 1e |
| S5 | Værbitt, rynker og arr finnes i `look`, men ikke i tegningen (normalkartene ble aldri laget). | STATUS 1b |
| S6 | Bare ett lysoppsett, og `GL Compatibility`: hard, flat hud uten lys gjennom huden. | B9 i PORTRAIT.md |
| S7 | Det levende portrettet (blunk, pust, humør som glir) ble aldri laget. | STATUS 1g |
| S8 | Wear-mappen er 22 MB, fordi hårdelene har fire ganger så mange punkter. | STATUS runde 2 |
| S9 | To tvillinger (Godot og Blender) som må holdes like for hånd; det har kostet mange runder. | STATUS 1b, 1f |

---

## 2. Hva som flyttes over, og hva som gjøres annerledes i SotS

**Beholdes fra Rumours** (kopieres og tilpasses, med kilde og lisens i `art/portrait/SOURCES.md`):

- MakeHuman-bysten og formmålene (CC0), `makehuman.py`, `fetch_makehuman.py`, `portrait_head.py`.
- `rig.json`-ideen: én fil med kanaler, nøkler og farger som både Godot og Blender leser.
- Studioet, mellomlageret, prøvebenken og det store portrettet, tilpasset SotS' stil.
- Vektformelen `vekt_høy = clamp((v − 0,5) / 0,9)` og regelen om nøkler modellert ved −0,4/1,4.

**Annerledes i SotS:**

| Rumours | SotS | Hvorfor |
|---|---|---|
| Python-serveren lager `look` | `core/` (C++) lager `look`, extension gir den videre | Arkitekturregelen: all logikk i `core/` |
| 63 gener, de fleste ikke i bruk i SotS | 26 utseendegener som nytt, eget lag i genomet (3.1) | SotS har bare 10 gener, to av dem utseende |
| `GL Compatibility` | **Forward+** (SotS bruker det allerede): lys gjennom huden, SSAO, myke skygger | S6 løses gratis |
| Ett levende portrett «senere» | Levende portrett i personvinduet fra start (5.5) | S7 |
| 1800-tallets klær og yrker (prest, smed) | Klær fra bygdas *varer*: lin, ull, skinn, og stand som bonde/husmann (M40) | Klærne forteller om økonomien |
| Merker bare planlagt | Merker fra hendelser som finnes: skred, brann (M47), kopparr (M51), frost | S5 |

---

## 3. Data i simuleringen (`core/`)

### 3.1 Utseendegener

Nytt lag i genomet: `Genome::looks` (`std::vector<std::array<float, 2>>`), separat fra de diskrete genene,
slik at de gamle genene, egenskapene og deres RNG-rekkefølge er uendret.

Tabellen ligger i `game/data/looks.json` (gjennom `PeopleData`, som de andre JSON-filene):

```json
{"loci": [
  {"id": "face_width",  "mode": "blend", "mean": 0.5, "std": 0.22},
  {"id": "face_length", "mode": "blend", "mean": 0.5, "std": 0.22},
  {"id": "jaw", ...}, {"id": "chin", ...}, {"id": "cheekbones", ...},
  {"id": "nose_length", ...}, {"id": "nose_width", ...}, {"id": "nose_bridge", ...},
  {"id": "mouth_width", ...}, {"id": "lips", ...}, {"id": "eye_spacing", ...}, {"id": "eye_size", ...},
  {"id": "brow", ...}, {"id": "ears", ...},
  {"id": "build", "mode": "blend", "std": 0.15}, {"id": "height", "mode": "extreme", "weight": 0.3},
  {"id": "hair_shade", "mode": "blend", "std": 0.12},
  {"id": "hair_curl", "std": 0.2}, {"id": "hair_thick", "std": 0.2}, {"id": "hairline", "std": 0.2},
  {"id": "beard", "mean": 0.85, "std": 0.2, "sex": "male"},
  {"id": "skin_tone", "mean": 0.25}, {"id": "freckling", "mean": 0.35, "std": 0.2},
  {"id": "ruddiness", "std": 0.2}, {"id": "eye_shade", "std": 0.12}, {"id": "greying", "std": 0.15}
 ],
 "regions": {
  "Fjordlandet": {"hair_curl": 0.55, "ruddiness": 0.58, "face_length": 0.56},
  "Flatbygdene": {"build": 0.56, "face_width": 0.56, "skin_tone": 0.22},
  "Nordkysten":  {"skin_tone": 0.36, "cheekbones": 0.6, "eye_size": 0.45, "hair_curl": 0.4}
 }}
```

- **Hår- og øyefarge** beholder de diskrete genene `harfarge` (M/L/R) og `oyefarge` (B/b) som grunntone, slik at
  arven er like lett å lese i slektstreet som før. `hair_shade` og `eye_shade` gir glidende variasjon rundt
  grunntonen, så søsken ikke blir identiske: `hair_dark = {mørkt 0,78, lyst 0,22, rødt 0,40} + (hair_shade − 0,5)`,
  `hair_red = rødt ? 0,9 : 0,05 + 0,1 × hair_shade`, `eye_dark = {brune 0,8, blå 0,15} + (eye_shade − 0,5) × 0,6`,
  `eye_green = clamp((eye_shade − 0,6) × 2)` for blå øyne.
- **Arv:** barnet får én allel fra hver forelder, trukket med egen generator `look_rng_` (lagres, hashes).
  Grunnleggere og innflyttere trekker allelene fra regionens snitt med samme generator. Mutasjon:
  `look_mutation` (0,002 per allel) flytter allelen ± 0,25, innenfor −0,5..1,5.
- **Modus** som i Rumours' `genome.py`: `blend` (snitt), `extreme` (mot den ytterste allelen med `weight`),
  `dominant_high/low`. Ingen nye egenskaper og ingen påvirkning på simuleringen ellers (rent kosmetisk).

### 3.2 `look` – hva portrettet får

`core/src/looks.cpp`: `Look build_look(const Settlement&, int person)` – ren funksjon, ingen tilfeldighet.

| Felt | Kilde |
|---|---|
| Formkanalene (14), `build`, `height`, hår, hud, øyne | Genene (3.1) |
| `age` (leveår, desimal) | `birth_tick` |
| `grey` | `clamp((alder − 40 + 15 × (greying − 0,5)) / 30)` |
| `gaunt` | `1 − health` når sulten, pluss `stunted` × 0,3 (varig) |
| `weathered` | Andel arbeid ute i `PersonLog::done` (hogst, åker, slått, fiske, jakt, steinbrudd) × alder/50 |
| `cold` | Kald nå (`needs bit 2`): rød nese og kinn, blålige lepper |
| `sick` (M51) | Blek, svette, mørke ringer |
| `grief` | `Needs::grief`: røde øyekanter, senket blikk |
| `mood` | `neutral` / `glad` (humør ≥ 0,7) / `grim` (≤ 0,3) / `weary` (lav helse eller sliten) / `grief` |
| `marks` | Liste: `scar_cheek` (overlevde skred eller ras, M17/M36), `burn` (M47), `pox` (overlevde farsott, M51), `frost_nose` (overlevde frostskade) – lagres i `Person::marks` (bitsett) når hendelsen skjer |
| `dress` | Klasse (bonde/husmann, M40), årstid, bygdas klær på lager (lin, ull, skinn), alder og kjønn |
| `region` | Bygdas region (bakgrunnsfarge og klesskikk) |

Nye felt i `Person`: `marks` (uint16). Lagringsformat (neste ledige, se SPEK-M46-M57 tabellen) med `looks` og `marks`;
eldre lagringer får utseendegener trukket fra regionens snitt ved lasting med en fast seed per person-id
(`hash(seed, id)`), så de ser like ut hver gang lagringen lastes.

### 3.3 Extension

- `SotsSettlement.get_look(id) → Dictionary` (feltene over; `look` som underordbok med tall).
- `get_look_at_age(id, age)` for aldersglideren i utviklermodus.
- `get_person` får `look_key` (hash av `look`), så GDScript vet når portrettet må tegnes på nytt.

### 3.4 Tester (`test_sim.cpp`)

- Determinisme: samme seed gir samme `look` for alle; `look_rng_` endrer ikke `rng_`-forløpet (state_hash på
  gamle felt er lik med og uten utseendegener).
- **Slektslikhet, målt:** i en simulert bygd på 40 år er snittavstanden (formkanalene) mellom søsken < 0,6 × snittet
  mellom tilfeldige par, og barn–forelder < 0,75 ×. Dette er akseptansekriteriet «Trygve kan peke ut barna» gjort målbart.
- Regioner: snittet av `cheekbones` på Nordkysten > Fjordlandet etter 30 år.
- Merker settes ved hendelsene og forsvinner aldri.

---

## 4. Hodet i Blender (`tools/portrait/`, `tools/blender/portrait_*.py`)

Hentes fra Rumours og forbedres slik:

1. **Spedbarn og småbarn (S4).** Nytt aldersspor med MakeHuman-målene for baby og barn: `baby` (0–2 år),
   `child` (2–14), `young`, `old` som glidende vekter etter alder i stedet for én barnenøkkel. Barn får større
   øyne og panne, rundere kinn, kortere nese – kontinuerlig over årene, så en toåring og en tiåring er ulike.
2. **Hår som korte kort i stedet for skall (S1, S8).** Hår, bart og skjegg bygges som *hårkort*: smale strimler
   med en malt alfatekstur (12–20 strå per kort), lagt i lag langs hårretningen fra Rumours' `wear.py`-felt.
   Omrisset blir luftig også i 128 × 160. Mindre punktdata enn skallene (mål: wear-mappen under 8 MB).
   Kortene sorteres fra hodet og ut, så de fungerer uten gjennomsiktighetssortering i Forward+ (alfa-sakse
   med `alpha_antialiasing`).
3. **Øyne (S2).** Iris med lysere ring ytterst (limbus) og lys stråling fra pupillen; brune øyne får gylden
   indre ring, så de ikke blir klatter. Et fast glanspunkt fra hovedlyset (to piksler i kortet) gir liv.
   Øyehulen får egen AO-tak (minst 0,45), så ytterkroken aldri blir svart.
4. **Hudens alder og vær (S5).** Normalkart for rynker (panne, kråketær, nasolabialfold, hals) og værbitt
   (grov hud på kinn og nese) bakes i Blender fra MakeHumans `old`-mål mot nøytralt hode, og blandes inn i
   shaderen med `age` og `weathered`. Arr, brannmerker og kopparr som små masker i samme tekstur.
5. **Uttrykk.** Humørnøklene fra Rumours (smil, rynket panne, sliten, redd) pluss **sorg** (indre bryn opp,
   munnviker ned, senket blikk) – SotS har sorg som egen tilstand.
6. **Klær etter bygdas varer.** Linskjorte (lys, grov), vadmel av ull (grå, brun, farget for bønder), skinnkofte
   og skinnlue når bygda har skinnklær, kofte med mønster om vinteren, skaut og hodeplagg etter årstid. Husmenn
   får lappede klær (en lappemaske i klesshaderen). Klærne er få og enkle; det er ansiktet som skal skille folk.

---

## 5. Portrettet i Godot (`game/portrait/`)

1. **Studio i Forward+ (S6).** Hud med `subsurf_scatter` (Godot 4: `SubsurfaceScattering`), SSAO i studioets
   egne `Environment`, og ett mykt hovedlys i trekvart fra venstre (som sola i tittelbildet). Studioet har egen
   `World3D`, så kartet påvirkes ikke.
2. **Malefilter med detaljmaske (S3).** Studioet rendrer en ekstra maske (øyne, øyebryn, munn, neseåpning) i en
   egen `SubViewport` med enkle farger. `portrait_paint.gdshader` bruker Kuwahara med radius 1 der masken er hvit
   og full radius ellers, og legger en tynn, myk kontur bare langs masken. Blikket og munnen overlever malingen,
   resten blir malerisk. Samme logikk i numpy-tvillingen.
3. **Én tvilling, ikke to (S9).** Blender-studioet beholdes bare til slektsark og sammenligning, ikke som fasit.
   Testen sammenligner Godot-bildet med en lagret referanse (`tests/portrait_ref/*.png`, avvik < 2 %), i stedet
   for å holde to rendere like linje for linje.
4. **Mellomlager** som i Rumours, med nøkkel `look_key + størrelse`. Portretter lages i kø, høyst ett per bilde.
   Lagres som PNG i `user://saves/<lagring>.portretter/`.
5. **Levende portrett (S7)** for personen i personvinduet: blunk hvert 3–6 sekund, pust (skuldre ± 1 %), og humøret
   glir over et sekund når det endres. Talebobler finnes ikke i SotS; munnen står stille.
6. **Bakgrunn** etter region: Fjordlandet grønnblå, Flatbygdene okerbrun, Nordkysten kald grå – dempet, med
   vignett, som et gammelt bygdemaleri.

### Hvor portrettene vises

| Sted | Størrelse |
|---|---|
| Personvinduet (øverst, ved navnet) | 128 × 160, levende |
| Stort portrett (klikk) med beskrivelse og slektsrad | 384 × 480 |
| Slektstreet (M6) | 48 × 60 per person |
| Hendelseslogg og varsler (fødsel, død, giftermål) | 48 × 60 |
| Gravplassvinduet (M23) | 48 × 60, falmet |
| Bygdeboka (M50) | 96 × 120 per gard og slekt, i HTML-eksporten |

**Beskrivelse** fra `core/` (`describe_look(id)`), på engelsk: en grunnsetning og de to–tre trekkene som avviker mest
fra bygdas snitt, pluss merker og hvem personen ligner (på engelsk): «A tall, slender woman with red hair and freckles. She has
her father's nose.» «Ligner på» velges blant foreldre og besteforeldre med minst avstand i en kanalgruppe (nese, øyne,
kjeve, hår).

### Kartfiguren

Folkeatlaset (grafikk 1) tegnes i dag i faste farger per type. Figuren får hår- og hudfarge fra `look` via
`INSTANCE_CUSTOM` (to farger), og atlaset rendres på nytt med hår og hud som masker (`build_people.py`).

---

## 6. Rekkefølge

**Fase 0 – prøve (godkjennes av Trygve før resten)**
1. Kopier hodet og verktøyene fra Rumours (`feat/lineage`) til `tools/portrait/`, med lisens og kilde.
2. `looks.json` og `Genome::looks` med arv og `look_rng_`; `build_look` for formkanalene, farger og alder.
3. Godot-studio i Forward+ med detaljmaske og malefilter. Ett ark: seks personer fra en SotS-bygd (to foreldre,
   tre barn i ulik alder, én fra en annen region), som kort og stort portrett, mot Rumours' gamle utgave.
4. Trygve godkjenner stil og likhet. **Ingen videre arbeid før det er gjort.**

**Fase 1 – fullt portrett**
5. Hårkort, skjegg, øyne, babyspor, uttrykk med sorg.
6. Klær etter varer og klasse, hodeplagg etter årstid.
7. Personvinduet, stort portrett med beskrivelse og slektsrad, slektstreet.

**Fase 2 – livet setter spor**
8. `weathered`, `gaunt`, `cold`, rynker og værbitt-normalkart.
9. Merker fra hendelser (skred, brann, kopparr, frost).
10. Levende portrett, kartfigurens farger, portretter i hendelseslogg, gravplass og bygdebok.

## 7. Akseptansekriterier

- Samme `look` gir samme bilde på samme maskin; portrettet fra mellomlageret vises innen ett bilde.
- Slektslikhetstesten i 3.4 består; i et ark med 12 personer fra tre familier kan Trygve sortere barna til
  riktige foreldre.
- En toåring, en tiåring og en tjueåring fra samme familie er tydelig ulike i alder og tydelig i slekt.
- Øynene har blikk i 128 × 160: iris, pupill og glanspunkt er synlige for både blå og brune øyne.
- Kortklipt lyst hår har luftig omriss i kortstørrelse (ikke lue).
- 60 små portretter (slektstre) lages uten merkbar hakking; minnet for portrettene holdes under 120 MB.
- Ingen deler uten CC0- eller egen lisens.
