# Arbeidsliste: M0 og M1

Referanse for alle formler: `prototype/mapgen.py`. Funksjons- og trinnavn under viser til den.

## Fra prøvespilling (Trygve, 10. desember 2026)
1. [x] **Finne tilbake til bygda på kontinentkartet.** *(Gjort: bygda holdes i live, skjult og stoppet, mens kartet
       vises; markør «Din bygd» med fast skjermstørrelse og knappen «Tilbake til bygda»; klikk nær markøren åpner
       den; lagrede bygder for samme kontinent får grå markør og kan åpnes derfra; en ny dal åpnes først etter
       spørsmål og autolagring. Test: `game/tests/map_return_test.gd`.)* Etter at man har gått fra dalen til kartet, ser man ikke hvor
       bygda ligger, og man må treffe nøyaktig riktig rute for å komme tilbake. I dag lukkes også bygda når man går
       til kartet: klikker man på samme rute igjen, lages en ny, tom dal (bygda kommer bare tilbake via «Last inn»).
       Forslag: markør og navn på bygdas rute (og setre/andre bygder) på kartet, en knapp «Tilbake til bygda»,
       klikk på markøren åpner den kjørende eller sist lagrede bygda, og større klikkflate rundt markøren.
2. [x] **Nabodaler.** *(Ferdig i M20: knapper ved kanten av dalen, bygda venter.)* Når man går (eller ser) til kanten av dalkartet, skal det kunne lages dalkart for
       naborutene på kontinentet, slik at verden henger sammen. Lagt på parkert-lista i designdokumentet (v0.31).
3. [x] **Utforsker.** *(Ferdig i M22: utforskerbu, kjent-kart, funn i hendelsene; bare i egen dal.)* En nybygger som går rundt i dalen og nabodalene og ser etter gode steder (seter,
       fiskeplasser, steinbrudd) og melder fra. Må passe med pilar 3 (indirekte styring): utforskeren bør være en
       jobb/et bygg spilleren setter folk til, med et område eller mål, ikke en figur man styrer direkte. Henger
       sammen med punkt 2 og med «Prospektering» på parkert-lista. Lagt på parkert-lista i designdokumentet (v0.31).

## M0 – Oppsett ✅
- [x] Repo-struktur: `core/`, `extension/`, `game/`, `prototype/`, `docs/`
- [x] godot-cpp som submodul (gren 4.5)
- [x] `core` som eget C++17-bibliotek med CMake, tester og kommandolinjeverktøy
- [x] GDExtension `SotsWorld` og SConstruct som bygger til `game/bin/`
- [x] Godot-prosjekt med kartvisning (panorering, zoom, seed, grunnform, øygruppe, overlegg)
- [ ] **Første kjøring på Trygves maskin:** bygg extension for Windows/Linux og åpne prosjektet
      i Godot. Sjekk at kartet vises. (Sti i `sots.gdextension` må matche filnavnet scons lager.)

## M1 – Kontinentgenerator i C++

### Portert (core/src/world.cpp)
- [x] Støy (Perlin, fBm, ridged), PCG32
- [x] Trinn 1: grunnformer (PCHIP-kurver, kapsler), kontinentmaske, fjellplatå/alpint,
      øygruppe (`lofoten_chain`), skjærgård, normalisering, riksgrense
- [x] Trinn 2: klima (`climate`)
- [x] Trinn 3: erosjon (istid + elver), fjordtrinn, platåvann, høyfjellsvidde, store innsjøer
- [x] Trinn 4: hav, priority-flood, innsjøer (åpning + minstestørrelse), D8, vannføring, elver,
      helning, havdybde
- [x] Trinn 5: sesong (`season_stats`), snø

### Portert i runde 2 (core/src/world_resources.cpp)
- [x] Trinn 6 jordsmonn: alluvium, marin leire, jorddybde, myr, fruktbarhet, bart berg
- [x] Trinn 7 vegetasjon: biomer 0–10 (`sots::Biome`), skogtetthet. `render_terrain` bruker biomene
- [x] Trinn 8 geologi: 46 bergartsprovinser, malm/stein (`ore_names()`), kalkbonus
- [x] Trinn 9 fiske (kyst, fjord, fiskebanker, skrei, laks), rein, elg, torv, vannkraft
- [x] Trinn 10 regioner (vannskille, Nordkyst-grense, median 9×9, kystfiks, øygruppe, nabolandet),
      dyrkbarhet, startsteder
- [x] Statistikk (`compute_stats`, `SotsWorld.get_stats()`)
- [x] `SotsWorld`: alle lag, `get_fish_features()`, `get_start_sites()`, navnelister
- [x] Kartvisning: 29 overlegg, markører for startsteder/fiskebanker/skrei, regionstatistikk,
      info om ruta under musepekeren
- [x] Tester for spillbarhetskontrollene (seed 42, 7, 1234)

### Gjenstår i M1
1. [ ] **Kjør i Godot** (ikke testet ennå): bygg extension, kjør `game/tests/smoke_test.gd` og
       hovedscenen. Rett eventuelle GDScript-feil.
2. [ ] Generering i bakgrunnstråd med fremdriftsvisning (designkrav)
3. [ ] Grunnformer og spesialformasjoner fra JSON (`game/data/shapes.json`)
4. [ ] Fargeskalaer på overleggene (nå gråtoner). Lag gjerne en shader som tar `get_layer_image()`
       (FORMAT_RF) og en fargegradient, så slipper vi å lage nye bilder ved hvert bytte.
5. [ ] Tegnforklaring for biomer og regioner i UI

### Kjente forskjeller fra prototypen
- RNG: PCG32 i stedet for numpy. Kartene får samme karakter, men ikke samme utseende for samme seed.
- `ocean_mask` bruker 4-naboskap (som `scipy.ndimage.label` sin standard).
- `percentile` bruker lineær interpolasjon som numpy.

## M2 – Dalkart
### Gjort (core/src/valley.cpp, extension/src/sots_valley.*, game/scenes/valley_view.tscn)
- [x] `sots::generate_valley(world, x, y)`: 1000×1000 ruter à 3 m over 3×3 kontinentruter
- [x] Høyde arvet + detaljer, kontinentinnsjøer, innløp/utløp av elver, lokal erosjon, elver og bekker
- [x] Klima korrigert for høyde, grunntype, jorddybde, fruktbarhet, vegetasjon og skogtetthet
- [x] Geologi, forekomster (myrmalm, kobber, kleberstein, skifer, kalk), stein, torv, fisk, vilt
- [x] `sots_mapgen --valley X Y` / `--valley-start N` skriver dalbilde og statistikk
- [x] `SotsValley` i Godot + `SotsWorld.generate_valley(x, y)`; dalvisning åpnes med venstreklikk
- [x] Tester (determinisme, arv, variasjon, vannføring)

### Gjenstår
1. [ ] **Kjør i Godot** (ikke testet): venstreklikk på land i kartet → dal. Esc/knapp → tilbake.
2. [ ] Generering i bakgrunnstråd (dalen tar 2–3 s i Release; i debug-bygg mer)
3. [ ] Spillbarhetskontroller for dalen: nok dyrkbar jord, skog og vann nær midten når dalen er et
       foreslått startsted
4. [ ] Visuelt: bratte fjordlier får fortsatt litt stripete bekkemønster; strandsone kan bli finere
5. [ ] Ruteinfo i UI (tegnforklaring for grunntype og vegetasjon)
6. [ ] Vurder: lagre dalen som seed + endringer når spilleren begynner å bygge (M3/M4)

## M3 – Nybyggere som går ✅
Design: `docs/superpowers/specs/2026-12-08-m3-nybyggere-design.md`, plan: `docs/superpowers/plans/2026-12-08-m3-nybyggere.md`.
- [x] Trær og steinblokker som objekter i dalen (`core/src/objects.cpp`), egen RNG så dalen ellers er uendret
- [x] Kostnadsgrid, sammenhengende områder og A* med budsjett per tick (`core/src/pathfinding.cpp`)
- [x] Personer, husholdninger, patronym og genom (`core/src/people.cpp`); data i `game/data/*.json`
- [x] `Settlement`: klokke, kalender, vandring, «alle hit», veisøk-kø (`core/src/settlement.cpp`)
- [x] Tester: `sots_sim_tests` (determinisme, veifinning mot Dijkstra, ytelse < 4 ms per tick)
- [x] `SotsSettlement` i extension, objektlag i `SotsValley`
- [x] Godot: treshader, Bosett, hastighet, nybyggere (MultiMesh), infopanel, F1/G feilsøking
- [x] `game/tests/settlement_flow_test.gd` (headless flyt)

### Gjenstår / ideer
1. [ ] Ekte sprites for trær, steinblokker og nybyggere
2. [ ] Interpolasjon av posisjoner mellom tick (glattere bevegelse på 1×)
3. [ ] Stiglatting (line-of-sight) om stiene ser for kantete ut
4. [ ] HPA* om veisøkene blir for trege med flere nybyggere
5. [x] Endringsliste for objekter – løst i M4 (`take_object_changes()`)
6. [ ] «Alle hit» over hele dalen: 50 like søk tar ca. 2300 tick før alle går. Del ett søk fra målet når M4 får arbeidsordrer
7. [x] `generate_founders` med mer enn ca. 110 personer (løst i M7) (flere husholdninger), og `Settlement::start()` kalt to ganger
8. [ ] Utzoomet trelag: tone etter tetthet med mipmaps i stedet for én rute per piksel (kan flimre ved panorering)
9. [x] Esc i «Bosett»-modus avbryter bosettingen – løst i M4

## M4 – Økonomi (tømmer → hus) ✅
Design: `docs/superpowers/specs/2026-12-08-m4-okonomi-design.md`, plan: `docs/superpowers/plans/2026-12-08-m4-okonomi.md`.
- [x] Byggtyper, plassering, byggetomter og kartendringer (`core/src/buildings.cpp`)
- [x] Tømmer: stokker på bakken, lager, båret, levert; regnskapet testes hvert tick
- [x] Arbeidsplasser og tømmerhogger, arbeidsfolk og bygging (`core/src/settlement_jobs.cpp`)
- [x] Stengte stier og mål som ikke kan nås («Kan ikke nås» i 2000 tick)
- [x] Determinisme (`state_hash` med bygg, varer og jobber) og ytelse med arbeid (< 1 ms snitt, < 4 ms maks)
- [x] `SotsSettlement`: bygg og varer; `game/data/buildings.json`
- [x] Godot: byggemeny, forhåndsvisning, byggpanel, ressurslinje, felte trær, båret tømmer

### Gjenstår / ideer
1. [ ] Ekte sprites for bygg (plassholderne tegnes med `_draw` i `buildings_layer.gd`)
2. [ ] Arbeidsfolk søker gjennom alle stokker og tomter ved hvert jobbvalg; avgrens søket om det blir mange
3. [ ] Stokker som havner under et nytt bygg kan ikke hentes (merkes utilgjengelige); flytt dem ut ved plassering
4. [ ] Rive, flytte og avbryte bygg

## M5 – Behov og årstider ✅
Design: `docs/superpowers/specs/2026-12-09-m5-behov-og-arstider-design.md`, plan: `docs/superpowers/plans/2026-12-09-m5-behov-og-arstider.md`.
- [x] Kalender, årstider og kulde (`core/src/settlement_needs.cpp`)
- [x] Varer (tømmer, ved, korn) med vekt og lager etter vekt (`core/include/sots/goods.hpp`)
- [x] Sult, varme og helse; spising, oppvarming og død med hendelser
- [x] Åker med såing, vekst, frost, høsting og kornstakk; vedskjul og oppvarmede hus (`core/src/settlement_farm.cpp`)
- [x] Determinisme, ytelse og årsbalanse (med bygg overlever bygda, uten dør den)
- [x] `SotsSettlement` og Godot: ressurslinje, årstid, behovssøyler, åker, ved, røyk, varsler, «Bygda er tom»

### Gjenstår / ideer
1. [ ] Fødsler, aldring og arv (genene er ennå ikke uttrykt)
2. [ ] Jakt, fiske og flere matvarer; kosthold
3. [ ] Balanse etter spilling (sult, vedforbruk, avling)

## M6 – Familier og arv ✅
Design: `docs/superpowers/specs/2026-12-09-m6-familier-og-arv-design.md`, plan: `docs/superpowers/plans/2026-12-09-m6-familier-og-arv.md`.
- [x] Leveår (4 per spillår) og egenskaper fra gener (`core/src/people.cpp`)
- [x] Graviditet, fødsel og arv; partnere og flytting; alderdom (`core/src/settlement_family.cpp`)
- [x] Egenskapenes virkning (kortlivet, nøysom, frisk, sterk, flink med hendene) og sult i oppveksten
- [x] Determinisme og vekst over 10 spillår (≈ 180 levende, < 1 ms maks)
- [x] Godot: gener, graviditet, søsken, slektstre, hendelser, barn mindre

### Gjenstår / ideer
1. [ ] Humør og sorg ved dødsfall i familien; utholdende og trassig får virkning
2. [ ] Mutasjoner, innavlsrisiko, regionale trekk
3. [ ] Grunnleggersøsken kan få samme fornavn

## M7 – Lagring, grensesnitt og balanse ✅
Design: `docs/superpowers/specs/2026-12-10-m7-lagring-grensesnitt-balanse-design.md`, plan: `docs/superpowers/plans/2026-12-10-m7-lagring-grensesnitt-balanse.md`.
- [x] `generate_founders` legger til familier i stedet for å henge (M3 #7)
- [x] Lagring og lasting i C++ (`core/src/settlement_save.cpp`, `core/include/sots/serialize.hpp`)
- [x] Riving og avbrutte tomter (`core/src/settlement_build.cpp`)
- [x] Bygdeoversikt (`Settlement::overview`) og balansetest over to vintre
- [x] Godot: hovedmeny (ny hovedscene), pausemeny, lagringsfiler (`save_game.gd`), autolagring, Riv-knapp, «Bygda»-panel

### Gjenstår / ideer
1. [x] M8: stein, steinbrudd, kornlåve, stabbur
2. [ ] Flere lagringer med navn; lagre kontinentkartets visning
3. [ ] Balanse for flere daler og regioner

## M8 – Stein og lagerbygg ✅
Design: `docs/superpowers/specs/2026-12-11-m8-stein-og-lagerbygg-design.md`, plan: `docs/superpowers/plans/2026-12-11-m8-stein-og-lagerbygg.md`.
- [x] Varen stein; byggekostnad i stein, levering av stein til tomter, stein tilbake ved riving
- [x] Steinbrudd (`core/src/settlement_quarry.cpp`): plassering etter steinverdi, rydding av steinblokker, stakk
- [x] Kornlåve og stabbur (lager som bare tar imot korn), kornsvinn per dag
- [x] Lagringsformat versjon 2
- [x] Godot: byggmeny, ressurslinje, bygdeoversikt, byggpanel og tegning av de nye byggene

### Gjenstår / ideer
1. [ ] Steinbrudd tømmes ikke; steinverdien er fast
2. [ ] Stein brukes ennå bare til kornlåve og stabbur

## M9 – Husdyr og høy ✅
Design: `docs/superpowers/specs/2026-12-12-m9-husdyr-og-hoy-design.md`, plan: `docs/superpowers/plans/2026-12-12-m9-husdyr-og-hoy.md`.
- [x] Varene høy og ost; kornlåven tar også høy
- [x] Slåtteng: åker uten såing, modnes dag 80, høy til stakk og lager
- [x] Fjøs og kyr (`core/src/settlement_barn.cpp`): løse kyr, fôring om vinteren, sult, kalver, ysting, henting av høy
- [x] Ost som mat; «Bygda» med kyr, høy og ost
- [x] Lagringsformat versjon 3
- [x] Godot: byggmeny, ressurslinje, oversikt, byggpanel, tegning av fjøs, slåtteng og kyr, hendelser

## M10 – Vær og høyonn ✅
Design: `docs/superpowers/specs/2026-12-13-m10-vaer-og-hoyonn-design.md`, plan: `docs/superpowers/plans/2026-12-13-m10-vaer-og-hoyonn.md`.
- [x] Dagsvær (Markov-kjede, egen generator) og varsel for tre dager (`core/src/settlement_weather.cpp`)
- [x] Varen gras og hesja; henging fra slåttengas stakk, nærmest slåttenga, ikke vått gras på nesten tørt
- [x] Tørking, inn som høy etter tre tørre dager (til lager eller fjøs), råte i regnperioder, tap dag 210
- [x] Lagringsformat versjon 4
- [x] Godot: vær og varsel i klokkelinja, hesje i menyen, hesjepanel, tegning av hesjer, regnslør og snø

## M11 – Byggevalg, grunnmur og forfall ✅
Design: `docs/superpowers/specs/2026-12-14-m11-byggevalg-grunnmur-forfall-design.md`, plan: `docs/superpowers/plans/2026-12-14-m11-byggevalg-grunnmur-forfall.md`.
- [x] Størrelse per bygg (grenser per type, snuing); kostnad, arbeid og kapasiteter skaleres med arealet
- [x] Grunnmur (stein og arbeid), alltid for steinbygg
- [x] Forfall, varsel, vedlikehold med tømmer, sammenfall (`core/src/settlement_decay.cpp`); riving etter tilstand
- [x] Lagringsformat versjon 5; «Slitte bygg» i oversikten
- [x] Godot: Q/E, Z/C, R og F i plasseringsmodus, kostnad i statuslinja, tilstand i byggpanelet, grunnmur og slitasje i tegningen

## M12 – Seter og stølsdrift ✅
Design: `docs/superpowers/specs/2026-12-15-m12-seter-og-stolsdrift-design.md`, plan: `docs/superpowers/plans/2026-12-15-m12-seter-og-stolsdrift.md`.
- [x] Byggtypen seter, minst 60 ruter fra bygda og i bygdas område (`seter_ok`)
- [x] Buføring hver dag i seterperioden (dag 60–149), heimføring dag 150, melk × 1,5 på setra
- [x] Beite hjemme: `grazed` per slåtteng, slått × (1 − grazed), nullstilles dag 0
- [x] Lagringsformat versjon 6
- [x] Godot: setrepanel, «Beitet» på slåttenga, kyr på setra i «Bygda», hendelser, «budeie ved», tegning

## M13 – Bro ✅
Design: `docs/superpowers/specs/2026-12-16-m13-bro-design.md`, plan: `docs/superpowers/plans/2026-12-16-m13-bro.md`.
- [x] Byggtypen bro med egen plasseringsregel (`bridge_problem`: vann, land i begge ender, én ende i bygda)
- [x] Ferdig bro er vei; `relabel_regions()` slår sammen områdene og redder folk som står innestengt
- [x] Riving og sammenfall deler områdene igjen; tømmer på land
- [x] Lagringsformat versjon 7
- [x] Godot: bro i menyen, grunner, tegning med planker og rekkverk

## M14 – Fiske ✅
Design: `docs/superpowers/specs/2026-12-17-m14-fiske-design.md`, plan: `docs/superpowers/plans/2026-12-17-m14-fiske.md`.
- [x] Varen fisk som mat (`food_store` velger nærmeste av korn, ost og fisk)
- [x] Fiskebu med fiskevann (`fishing_water`, `fishery_ok`), hav eller ferskvann
- [x] Fiske (`JobKind::Fish`), is om vinteren, felles henting `job_from_stack`
- [x] Lagringsformat versjon 8
- [x] Godot: fisk i ressurslinja, lagerpanel og «Bygda», fiskebupanel, tegning med hjell

## M15 – Humør og sorg ✅
Design: `docs/superpowers/specs/2026-12-18-m15-humor-og-sorg-design.md`, plan: `docs/superpowers/plans/2026-12-18-m15-humor-og-sorg.md`.
- [x] Humør og humørmål i `Needs` (`mood_parts`, `mood_target`, `mood_day`)
- [x] Sorg ved dødsfall i nær familie (`give_grief` fra `kill`), avtar per dag
- [x] Arbeidstempo: glade tar et ekstra steg hver 5. tick, triste hopper over hver 4.
- [x] Lagringsformat versjon 9
- [x] Godot: humør og grunner i personpanelet, snitt og antall i sorg i «Bygda»

### Gjenstår / ideer (M9)
1. [x] M12: seter og stølsdrift (kyrne på fjellbeite om sommeren)
2. [ ] Kyr som egne figurer; beite som tømmes; slakt, kjøtt og skinn
3. [ ] Balanse: ost er en sterk matkilde (6 kyr ≈ 1,5 ost per dag mot ≈ 2 måltider per dag for 50 folk)
