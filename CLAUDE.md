# CLAUDE.md – Song Of The Soil

Kontekst for Claude Code. Les dette først.

## Prosjektet
En lett bybygger inspirert av Songs of Syx, i et oppdiktet nordisk landskap (Vestlandet,
Østlandet og Nord-Norge som tre regioner). Designet står i `docs/designdokument.md` – det er
fasiten. Endringer i grunnpilarer eller MVP skal inn i designdokumentet **før** de kodes
(se «Regel for endringer» der).

Eieren (Trygve) skriver norsk. Svar på norsk. Kommentarer i koden og dokumentene skrives på norsk;
identifikatorer (klasser, funksjoner, variabler) på engelsk. **All tekst spilleren ser, er på engelsk**
(v0.75): enkel og nøytral, uten bestemt epoke. Noen få norske ord beholdes og forklares første gang
(seter, stabbur, hesje, skrei, dugnad). Ordlista er `docs/ORDLISTE.md` – bruk den, så samme ting heter
likt overalt. Nøkler og id-er (varer `tommer`, bygg `tommerhus`, tilstand `ferdig`/`tomt`/`revet`, dyr `ku`,
grunnformer i shapes.json) er fortsatt norske og vises aldri; visningsnavn ligger i JSON eller `Words` (words.gd).

## Struktur
```
core/          Ren C++17, ingen Godot-avhengighet. All simulering og kartgenerering.
  include/sots/  rng.hpp (PCG32), grid.hpp, noise.hpp, hydrology.hpp, world.hpp, render.hpp,
                 objects.hpp, pathfinding.hpp, people.hpp, settlement.hpp (M3), buildings.hpp (M4),
                 goods.hpp (varer, M5)
  src/           noise.cpp, hydrology.cpp, world.cpp (trinn 1–5), world_resources.cpp (trinn 6–10),
                 valley.cpp (dalkart, M2), render.cpp, world_internal.hpp,
                 objects.cpp, pathfinding.cpp, people.cpp, settlement.cpp (nybyggere, M3),
                 buildings.cpp, settlement_jobs.cpp (bygg, arbeid og varer, M4),
                 settlement_needs.cpp (kalender og behov), settlement_farm.cpp (åker, ved, hus, M5),
                 settlement_family.cpp (partnere, fødsler, arv, alderdom, M6),
                 settlement_save.cpp (lagring), settlement_build.cpp (riving, M7),
                 settlement_quarry.cpp (steinbrudd, M8), settlement_barn.cpp (fjøs og kyr, M9),
                 settlement_weather.cpp (vær, hesjer, tørking og råte, M10),
                 settlement_decay.cpp (forfall og vedlikehold, M11),
                 settlement_migrate.cpp (innflytting og utflytting, M16),
                 hazards.cpp (farekart i dalen, M17), settlement_hazards.cpp (flom og snøskred, M17),
                 settlement_year.cpp (uår, M18), settlement_explore.cpp (utforsker, M22),
                 settlement_burial.cpp (lik og gravplass, M23), settlement_mill.cpp (kvernhus og sagbruk, M26–M27),
                 settlement_daughter.cpp (M38), settlement_trade.cpp (M39), settlement_politics.cpp (M40),
                 settlement_home.cpp (glass, ovn, hester, M42), settlement_goals.cpp (mål, M46), settlement_fire.cpp (husbrann, M47),
                 settlement_fishrack.cpp (hjell og tørrfisk, M48), settlement_charcoal.cpp (kolmile og tjære, M49),
                 settlement_book.cpp (krønike og gårdsnavn, M50), settlement_sickness.cpp (sykdom og farsott, M51),
                 settlement_predators.cpp (ulv og bjørn, M52), settlement_skills.cpp (ferdigheter, M53), settlement_odel.cpp (odel og kår, M54),
                 settlement_refit.cpp (ombygging av ferdige bygg, v0.86), settlement_holiday.cpp (høytider, M55),
                 settlement_float.cpp (fløting og lense, M56), settlement_ice.cpp (vintervei: is og slede, M57),
                 looks.cpp (utseendegener og `look`, M58), settlement_forest.cpp (skogen vokser igjen, v0.95),
                 settlement_ending.cpp (slutten, ettermælet og katastrofen, M59),
                 towns.cpp (tettsteder, landeveier og skipsleder på kontinentet, M62), settlement_roads.cpp (stier, veier, kløv og vogn, M60–M61),
                 settlement_orders.cpp (oppdrag, trinn, gjestgiveri og høstmarked, M66–M67),
                 settlement_market.cpp (handelsturer over land, M62), settlement_cargo.cpp (last ved bu, kai og naust, M73), settlement_freight.cpp (store ting, slede og dyp snø, M73), settlement_roadout.cpp (veien ut av dalen, M73), settlement_drover.cpp (driftekaren med kjøpte dyr, M73), settlement_steward.cpp (bygdestyreren og handelen mellom bygder, M63), settlement_kin.cpp (flytting, giftermål og nabohjelp mellom bygdene, M72), settlement_soil.cpp (jorda og veksten på åkrene, M74), settlement_bonds.cpp (vennskap og uvennskap, M75), settlement_cases.cpp (saker på tinget, M76). M77 (kapitlene) ligger i settlement_ending.cpp
  tools/         mapgen_cli.cpp – genererer kart fra kommandolinjen og skriver PPM-bilder
  tests/         test_core.cpp (kart) og test_sim.cpp (M3–M18) – enkle tester uten rammeverk (ctest)
extension/     GDExtension: tynt lag mellom core og Godot
  godot-cpp/     git-submodul (gren 4.5, fungerer med Godot 4.5+ inkl. 4.7)
  src/           register_types.cpp, sots_world.{h,cpp} (SotsWorld), sots_valley.{h,cpp} (SotsValley),
                 sots_settlement.{h,cpp} (SotsSettlement: metodelista, oppstart, lagring, klokka) og settlement_*.cpp etter tema
                 (buildings, people, trade, events, stats; delte navn i settlement_shared.h)
  SConstruct     bygger core + extension til game/bin/
game/          Godot-prosjektet (åpne game/project.godot)
  bin/           sots.gdextension + kompilerte biblioteker (ikke i git)
  scenes/        main_menu.tscn – hovedmeny og hovedscene (M7), map_view.tscn – kontinentkart (M1),
                 valley_view.tscn – dalkart (M2)
  scripts/       scenarios.gd (mål og scenarier, M46), main_menu.gd, map_view.gd, valley_view.gd, people_data.gd (leser data/*.json),
                 save_game.gd (lagringsfiler i user://saves/, M7), ui_drag.gd (flyttbare vinduer), sound_player.gd (lyd, M41),
                 title_art.gd (tittelbildet bak hovedmenyen: lag, vær som skifter, tåke, røyk), title_leaves.gd (løvfallet der),
                 buildings_layer.gd (tegner bygg, tomter, stabler, stokker, åker og ved, M4–M5),
                 build_planner.gd (byggelinja, plassering, byggeplan og vegger), build_catalog.gd (byggevalg og byggemeny),
                 info_text.gd (tekstene i bygg- og personvinduet), stats_window.gd/stats_graph.gd/stats_bars.gd (statistikk)
  scripts/windows/ side_window.gd (felles for vinduene) og log/life/priority/trade/ting/goals/book_window.gd,
                 ending_window.gd (ettermælet, M59)
  data/          names.json, traits.json, genes.json, buildings.json (byggtyper, M4),
                 goods.json (varer, M5), shapes.json (grunnformer og spesialformer for kontinentkartet)
  shaders/       objects.gdshader – trær og steinblokker, people.gdshader – folk (grafikk 1),
                 overlay.gdshader – overleggene i farger, ukjent land i ressursoverleggene (M22),
                 terrain.gdshader – bakketeksturer i dalen (grafikk 2),
                 title_land/clouds/mist/sun/trees/shade.gdshader – hovedmenyens landskap, skyer, tåke, sol, bjørker og toning
                 (title_sky.gdshaderinc: skytettheten, felles for skyene og sola)
  assets/        objects_atlas.png (trær og steinblokker, tools/blender/build_trees.py), roofs/ (tak, build_roofs.py),
                 title/ (landskap i to lys, bjørkelag, masker, skystøy, blad.json og title.json fra build_title.py), fonts/ (Cinzel, Alegreya, OFL),
                 people_atlas.png, people_mask.png (hår og hud, M58) og ui/ (panel, knapper, theme.tres = prosjektets tema) fra Blender
  tests/         smoke_test.gd – røyktest (godot --headless --path game --script res://tests/smoke_test.gd)
                 settlement_flow_test.gd – bosetting og bygging av et hus i dalvisningen, headless
                 map_return_test.gd – tilbake til bygda fra kontinentkartet (markør, lagrede bygder), headless
                 neighbour_test.gd – nabodaler fra kanten av dalen (M20), headless
                 goals_test.gd – mål og scenarier (M46), headless
                 fire_test.gd – husbrann og slukking (M47), headless
                 stockfish_test.gd – hjell og tørrfisk (M48), headless
                 charcoal_test.gd – kolmile, tjærebrenneri og tjærebredd tak (M49), headless
                 book_test.gd – gårdsnavn, krønike og bygdebok (M50), headless
                 sickness_test.gd – sykdom, urtebu og farsott i boka (M51), headless
                 predator_test.gd – rovdyrtrykk, vern og ulvegrav (M52), headless
                 skills_test.gd – ferdigheter i personvinduet (M53), headless
                 odel_test.gd – eier, arving, kårstue og arveregel (M54), headless
                 refit_test.gd – «Improve …» legger steingjerde til en ferdig åker (v0.86), headless
                 holiday_test.gd – sankthans og jul i klokka, høytidene i tinget (M55), headless
                 float_test.gd – lense ved elva, «Float the logs» på hogsten, stokker driver til lensa (M56), headless
                 ice_test.gd – is i værlinja og terrengshaderen (M57), headless
                 portrait_test.gd – portrett, beskrivelse, slektstre, merker, logg, gravplass og bok (M58), headless
                 ending_test.gd – valg av slutt, «Dark Times Ahead», ettermælet og pausemenyen (M59), headless
                 roads_test.gd – veiverktøyet, stier i bakkeshaderen, vogn og kløvsal (M60–M61), headless
                 towns_test.gd – tettsteder på kartet og valg av handelspartner (M62), headless
                 villages_test.gd – PC-styrte bygder: takt, besøk, lagring, bygdestyreren (M63), headless (`-- --count=16 --out=<mappe>` i vindu)
                 guide_test.gd – innføringen for nye spillere (M64), headless (`-- --out=<mappe>` i vindu)
                 growth_test.gd – oppdrag, trinn, gjestgiveri, ressurslinja og livet på kartet (M66–M69), headless (`-- --out=<mappe>` i vindu)
                 spirit_test.gd – ånden og kameraet ved dødsfall (M71), headless (`-- --out=<mappe>` i vindu)
                 drover_test.gd – driftekaren, varene til skipet mellom bygdene, datterbygd over land (M73), headless (`-- --out=<mappe>` i vindu)
                 road_out_test.gd – veien ut av dalen: trasé, lag og ferdige km på kontinentkartet (M73), headless (`-- --out=<mappe>` i vindu)
                 freight_test.gd – store ting: hva som mangler, varselet, sleden (M73), headless (`-- --out=<mappe>` i vindu)
                 bonds_test.gd – venner og uvenner i personvinduet, hendelsene, versjonen på startsiden (M75), headless (`-- --out=<mappe>` i vindu)
                 messages_test.gd – klikkbare meldinger, historikken i lagringen, siste avgjørelse på tinget, rådene (M78), headless (`-- --out=<mappe>` i vindu, `-- --village=<fil>` bilder av en lagret bygd)
                 pause_test.gd – ordrer på pause, ramme for startlageret, åkertegning, tak over lagrene (v1.14.2), headless (`-- --out=<mappe>` i vindu)
                 cases_test.gd – sakene på tinget, valget, to lover (M76), headless (`-- --out=<mappe>` i vindu)
                 family_test.gd – slektens vei videre: de tre valgene, slektsboka, lagring (M77), headless (`-- --out=<mappe>` i vindu)
                 soil_test.gd – jorda, valget av vekst og overlegget «Soil» (M74), headless (`-- --out=<mappe>` i vindu)
                 kin_test.gd – forespørsler fra naboene, «Ask for help», hvor folk kom fra (M72), headless (`-- --out=<mappe>` i vindu)
                 bug_report_test.gd – rapportvinduet (Ctrl+B), headless (`-- --out=<mappe>` i vindu)
                 shop_test.gd – kjøpmannens redskap og smia (M65), headless (`-- --out=<mappe>` i vindu, `-- --old=<fil>` laster en v1.03-lagring)
                 daughter_check.gd – datterbygdsjekken: overlever alle det første året, sjøveien og over land (M73, ca. 4 min);
                                    `-- --family=1 --mother=10 --years=6` = slekta som bryter opp (M77)
                 goods_test.gd – hver vare har navn, bilde og plass i ressurslinja (ny vare: også en rad i kGoodTable i test_sim.cpp), headless
                 stage_check.gd – hvor lang tid trinnene tar fra dag én (`-- --seeds=42,7 --years=20`)
                 snow_check.gd – snødybde per region over noen år
                 village_check.gd – styrersjekken: alle bygdene i 12 år (`-- --seeds=42,7,2026 --count=8 --years=12`)
prototype/     mapgen.py – Python-referanse for kartgeneratoren (fasit for formlene)
tools/
  blender/       build_people.py (folkeatlas), build_ui.py (vindusramme og knapper),
                 build_ground.py (bakketeksturer), build_trees.py (trær og steinblokker), build_roofs.py (tak),
                 build_items.py (varer og kyr), build_fields.py (åker og eng),
                 build_structures.py (hesjer, bro, voller, graver), build_title.py (hovedmenyens tittelbilde),
                 trees_real.py (hengebjørk og gran med greinverk, nevertekstur med svarte bånd og lenticeller, bladknipper og nålekvister),
                 render_all.sh [folk|ui|bakke|trær|tak|varer|åker|bygg|tittel]
  sound/         build_sounds.py (alle lydene, numpy → game/assets/sound/)
game/portrait/ portrettet (M58): portrait_rig.gd (look → formnøkler, farger, klær), portrait_stage.gd (studio),
               rig.json, studio.json, shadere, models/ (head.glb, wear/)
art/portrait/  MakeHumans CC0-filer; tools/portrait/ leser dem, `render_all.sh portrett` bygger modellene
docs/          designdokument.md, PORTING.md (arbeidsliste), STATUS.md (oppsummering),
               SPEK-M46-M57.md (nye spillelementer), SPEK-M73-M77.md og SPEK-M72.md (neste milepæler), SPEK-ANSIKTER.md (M58 portretter fra gener),
               ORDLISTE.md (engelske ord i spillet)
```

## Bygging
```bash
git submodule update --init
# Kjernen alene (rask, til utvikling og tester):
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Release && cmake --build core/build -j
ctest --test-dir core/build          # eller ./core/build/sots_tests
./core/build/sots_mapgen --seed 42 --out ut     # skriver ut/seed42_*.ppm
# GDExtension (første gang tar godot-cpp 5–15 min):
cd extension && scons platform=windows target=template_debug   # eller linux / macos
# Åpne så game/project.godot i Godot 4.5+ og kjør (F5).
```

## Arkitekturregler
- **All spill-logikk i `core/`**, aldri i GDScript og aldri med Godot-typer. `extension/` bare
  oversetter mellom core og Godot. GDScript styrer visning, UI og input.
- **Determinisme:** bruk kun `sots::Pcg32` for tilfeldighet. Ingen `rand()`, `std::random_device`,
  ingen avhengighet av hash-rekkefølge eller trådtiming i simuleringen. Samme seed = samme kart.
  Rekkefølgen RNG-trekk gjøres i er en del av kontrakten; endrer du den, endres alle kart.
- **Prototypen er fasit** for kartgeneratorens formler (`prototype/mapgen.py`). C++ skal følge
  samme trinn og konstanter. Resultatene blir ikke identiske rute for rute (annen RNG), men skal
  ha samme karakter. Sammenlign visuelt: `python3 prototype/mapgen.py --seed 42` mot
  `sots_mapgen --seed 42`.
- Enheter: høyde 1.0 = 2000 moh, én rute ≈ 1 km, x = vest→øst, y = nord→sør.
- Data som skal kunne justeres uten ny kompilering (bygg, ressurser, grunnformer, gener,
  navnelister) skal etter hvert ut i JSON under `game/data/`.

## Status
- M0 (oppsett): ferdig – core, GDExtension og Godot-prosjekt er satt opp og kompilerer.
- M1 (kontinentgenerator): hele generatoren (trinn 1–10) er portert til C++ og testet mot
  spillbarhetskontrollene. Extension og røyktest er kjørt i Godot.
- M2 (dalkart): generatoren er laget i C++ og testet; dalvisningen åpnes fra kartet.
- M3 (nybyggere som går): ferdig – bosetting, klokke, veifinning, personer, trær. Se `docs/STATUS.md`.
- M4 (økonomi): ferdig – lager, tømmerhogst, tømmerhus, hogst, bæring, bygging, husholdninger flytter inn.
- M5 (behov og årstider): ferdig – årstider, kulde, sult/varme/helse, død, åker, vedskjul, oppvarming.
- M6 (familier og arv): ferdig – leveår, partnere, fødsler, genarv, egenskaper med virkning, alderdom, slektstre.
- M7 (lagring, grensesnitt, balanse): ferdig – hovedmeny, pausemeny, lagring/autolagring, riving, bygdeoversikt.
- M8 (stein og lagerbygg): ferdig – stein, steinbrudd, kornlåve, stabbur, kornsvinn. MVP-lista er komplett.
- M9 (husdyr og høy): ferdig – kyr, fjøs, slåtteng, høy, ost som mat.
- M10 (vær og høyonn): ferdig – dagsvær med varsel, gras på hesjer, tørking, råte, tap ved vinter.
- M11 (byggevalg, grunnmur og forfall): ferdig – størrelse per bygg, grunnmur, forfall, vedlikehold, sammenfall.
- M12 (seter og stølsdrift): ferdig – seter i utmarka, buføring og heimføring, beite hjemme, mer melk på setra.
- M13 (bro): ferdig – tømmerbro over vann, områdene slås sammen og deles, folk reddes hjem.
- M14 (fiske): ferdig – varen fisk, fiskebu ved vann, is på ferskvann om vinteren.
- M15 (humør og sorg): ferdig – humør mot et mål per dag, sorg ved dødsfall i nær familie, arbeidstempo.
- M16 (innflytting og utflytting): ferdig – triste husstander flytter, ledige hus trekker nye familier.
- M17 (naturfarer): ferdig – flom- og rasfare som dallag, vårflom, regnflom og snøskred.
- M18 (uår): ferdig – godt år, vanlig år eller uår med virkning på vår, frost og avling.
- M19 (vern mot farer): ferdig – flomvoll og skredvoll senker faren rundt seg.
- M20 (nabodaler): ferdig – kantknapper åpner dalen ved siden av mens bygda venter (bare Godot-laget).
- M21 (innerster og kjøp av ku): ferdig – husløse flytter inn der det er senger, ku kan kjøpes for korn.
- M22 (utforsker): ferdig – ressursene er ukjente til en utforsker har vært der; kontinentkartet viser ingen ressurser.
- M23 (lik og begravelse): ferdig – lik, automatisk gravplass, gravferd med følge, råte og jord.
- M24 (arbeidsprioriteter): ferdig – spilleren setter av/lav/vanlig/høy for ni slag fellesarbeid.
- M25 (byggeplan med valg): ferdig – merk tomta, velg grunnmur/steinvegger/to etasjer/møkkakjeller, så «Bygg».
- M26 (vannkraft: kvernhus): ferdig – kvernhus ved bekk med fall maler korn til mel; overlegget Vannkraft.
- M27 (sagbruk og bord): ferdig – sagbruk ved bekk sager tømmer til bord; byggevalget bordkledning for tømmerhus.
- M28 (myrmalm og jern): ferdig – malmgrop i myr, blesterovn gir jern, jern på lager gir jernverktøy (25 % raskere arbeid).
- M29 (jakt): ferdig – jegerbu gir kjøtt fra elg og rein i utforsket land; viltet jaktes ned og vokser tilbake.
- M30 (lin og klær): ferdig – linåker gir lin, vevstue vever klær, klær på lager gjør at folk fryser saktere.
- M31 (sau og ull): ferdig – sauefjøs, sauer kjøpes for korn, lammer og klippes; vevstua vever også ull.
- M32 (fullt gensystem): ferdig – dominans, flere gener, regionale frekvenser, mutasjoner.
- M33 (prospektering): ferdig – halvparten av forekomstene er skjult; utforskeren ser spor, et skjerp finner dem.
- M34 (båter og havfiske): ferdig – naust ved sjøen, båtene finner fiskebanken, skreisesong om vinteren.
- M35 (flere husdyr): ferdig – geit, gris og hest, høstslakt, skinn fra slakt og jakt, klær av skinn.
- M36 (flere naturfarer): ferdig – stormflo, jordskred og steinskred som dallag og hendelser; vollene verner også mot dem.
- M37 (utforsking i nabodalene): ferdig – utforskeren drar på langtur når dalen er kjent; utforskede nabodaler viser ressursene.
- M38 (datterbygder og skipsfart): ferdig – flere bygder samtidig, nybyggere fra morbygda, skip mellom naustene.
- M39 (handel med nabolandet): ferdig – handelsbu, kjøpmann om sommeren, selg/kjøp per vare, forhold og priser.
- M40 (klasser, kirke og bygdelov): ferdig – bønder og husmenn, kirke med humør, tre lover og et årlig ting.
- M41 (lyd): ferdig – syntetisert bakgrunn etter årstid og vær, arbeidslyder nær folk, lyd for hendelser; M slår av og på.
- M42 (bord, glass, ovn og penger): ferdig – kirke/handelsbu/våningshus trenger bord, glass og vedovn kjøpes og settes inn, hester og slåmaskin for penger.
- M43 (tomt med vegger): ferdig – vegg for vegg som i SoS; åker og eng i fri form, hus som rektangel, L eller T.
- M44 (påbygg): ferdig – en tomt inntil et ferdig bygg av samme type blir en del av det når den er ferdig.
- M45 (flere byggevalg og nye bygg): ferdig – bolig, tak, åker, fjøs, kornlåve, én oppgradering per bygg, rask byggemåte, pynt, potetåker, smie, skolestue, tingstue og gjenbruk.
- M46 (mål og scenarier): ferdig – åtte mål, fem startscenarier, vinduet «Goals» (O).
- M47 (husbrann): ferdig – fyrte tømmerhus kan brenne, brannen sprer seg, folk slukker, brønn.
- M48 (tørrfisk): ferdig – hjell på åpen mark, fisk henges om vinteren, tørker til tørrfisk.
- M49 (kolmile og tjære): ferdig – kull til blesterovnen, mila må passes, tjære fra furuskog til tak og båter.
- M50 (bygdebok): ferdig – varig krønike, gårdsnavn etter terrenget, bygdeboka med seks kapitler og eksport.
- M51 (sykdom og farsott): ferdig – smitte etter trangboddhet, kulde og lik, fire sykdommer, urtebu, farsott med skip og kjøpmann.
- M52 (rovdyr): ferdig – ulve- og bjørnetrykk per dal, angrep på dyr på beite, budeie/hund/ulvegrav verner, jegerne feller rovdyr.
- M53 (ferdigheter): ferdig – seks ferdigheter som øves, gjør arbeidet raskere, arves delvis og styrer hvem som får arbeidsplassen.
- M54 (odel og kår): ferdig – arving per hus, generasjonsskifte, kårfolk og kårstue.
- M55 (høytider): ferdig – jul med juleøl, sankthans med bål, slåttegilde; fridager og humør, fattig jul.
- M56 (fløting): ferdig – hogsten fløter tømmeret i vårflommen, stokkene driver nedover, lensa fanger dem.
- M57 (vintervei): ferdig – is på innsjøer, små elver og myr, usikker is, isgang, slede med hest. M46–M57 er ferdige.
- M58 (ansikter fra gener): ferdig – portrett med beskrivelse i personvinduet (levende), stort portrett, slektstre, spor av livet, kartfigurens farger, portretter i hendelseslogg, gravplass og bygdebok. Uten malefilter (Trygves valg). Se `docs/SPEK-ANSIKTER.md`.
- M59 (slutten og katastrofen): ferdig – valg av slutt i startmenyen, ettermælet med poeng og portretter, scenariet «Dark Times Ahead» med en skjult, stor katastrofe.
- M60 (stier): ferdig – folk sliter bakken, stien blir billigere å gå på og folk følger den.
- M61 (veier, kløv og vogn): ferdig – veiverktøyet, dobbel gangfart, kløvsal (2 ×) og vogn (5 × langs vei) med hest, salmaker og vognmaker.
- M62 (handelssteder): ferdig – tettsteder, landeveier og dampskipsleder på kontinentet, handelsturer over land, tjenester.
- M63 (andre bygder): ferdig – 0–16 PC-styrte bygder med ekte simulering, bygdestyrer, besøk og handel; styreren kan slås på i egen bygd.
- M64 (innføring): ferdig – «First steps» med råd i starten, kan slås av; bare Godot-laget.
- M65 (kjøpmannens varer og smia): ferdig – hesterive, stålplog og treskeverk kjøpes i tettstedet, smia lager håndverktøy og hestesko.
- v1.05: ferdig – bygdene handler med hverandre, folketallet holder over 35 år, savnede folk og funn av restene.
- M66 (oppdrag): ferdig – tettstedene ber om varer mot god betaling og bedre forhold.
- M67 (trinn): ferdig – grend, bygd, kirkested og markedsbygd; gjestgiveri og høstmarked.
- M68 (kartliv) og M69 (ressurslinja med ikoner): ferdig – bare Godot-laget.
- M70 (kai): ferdig – dampskipet legger til ved kaia, kommer oftere og tar mer; styreren bygger smie, gjestgiveri og kai (v1.07).
- M71 (ånden): ferdig – en ånd i svart røyk stiger opp fra den som dør, og kameraet glir dit; bare Godot-laget (v1.08).
- Fase 0 i `docs/SPEK-M72.md` (tre feil): ferdig – slekt kjennes igjen i datterbygder, skipet tar all mat, trassige virker. Balansen på v1.08 er målt (`docs/STATUS.md`).
- M73 fase 0 (snødybde etter nedbør), fase A (last ved bua og kaia), fase B (store ting: vogn på vei eller slede), fase C (veien ut av dalen), fase D (driftekar, skip mellom bygdene, lasset til datterbygda) og fase E (sjekklista i handelsvinduet, omriss i veiverktøyet, varene synlige ved bua): ferdig (v1.09).
- M72 (slekt og nabohjelp): ferdig – folk flytter og gifter seg mellom bygdene, bygder i nød og spilleren kan be naboene om hjelp (v1.10).
- M74 (jord som slites): ferdig – åkeren slites av samme vekst, spilleren velger vekst per åker eller «Rotate», overlegget «Soil» (v1.11).
- M75 (vennskap og uvennskap): ferdig – gjensidige forhold som påvirker humør, giftermål og gravfølge (v1.12).
- M76 (saker på tinget): ferdig – åtte saker med to valg, husstandene stemmer, to lover med tingstue (v1.13).
- M77 (slektens vei videre): ferdig – nytt kapittel i en datterbygd, nabobygd eller ny dal, den gamle bygda med styrer, slektsboka (v1.14).
- v1.14.1: ferdig – små bygder klarer seg over tid, ved regnes til første tomme hus, og den tekniske oppryddingen er gjort.
- v1.14.2: ferdig – seks rapporter fra spilleren (pause, ramme for startlageret, åkertegning, tingtekster, tak over lagrene).
- M78 (meldinger og råd): ferdig – meldingene kan klikkes og lagres, tinget viser siste avgjørelse, vinduet «Advice» (v1.15); bare Godot-laget.
- **Neste:** ingen milepæl er planlagt.
- Status for kartarbeidet: `docs/STATUS.md`.
  Gjenstår for M1 og M2: se `docs/PORTING.md`.

## Nyttig å vite
- `SotsWorld` i GDScript: `generate(seed, {shape, lofoten, features, width, height})`,
  `get_terrain_image()`, `get_layer_image(navn)` (FORMAT_RF), `get_layer_preview(navn, lo, hi)`,
  `get_value(navn, x, y)`, `get_info()`, `get_layer_names()`, `get_stats()`,
  `get_fish_features()`, `get_start_sites()`, `get_biome_names()`, `get_region_names()`,
  `get_rock_names()`, `generate_valley(x, y)` → `SotsValley`. Kodelag (`biome`, `geology`,
  `region`, og i dalen `ground`, `vegetation`, `deposit`) gis som heltall i flyttallsbilder.
- `SotsValley`: `get_terrain_image()`, `get_layer_image/preview()`, `get_value()`, `get_info()`,
  `get_deposits()`, `get_river_entries()`, `get_ground_names()`, `get_vegetation_names()`.
- `SotsSettlement` (M3): `start(valley, x, y, PeopleData.load_all(), seed)` → bool, `step(n)`,
  `get_tick()`, `get_calendar()`, `get_positions()`, `get_states()`, `get_sexes()`, `get_ages()`,
  `get_person(id)`, `get_person_at(x, y, r)`, `get_path(id)`, `get_object_image()`, `command_all_go(x, y)`.
  Godot driver klokka (`valley_view.gd: advance()`); simuleringen er én tråd og deterministisk.
  M4: `get_building_types()`, `can_place(type_id, x, y)`, `place_building(type_id, x, y)` (kommando,
  utføres neste tick), `set_workers(id, n)`, `get_buildings()`, `get_building_at(x, y)`,
  `get_ground_items()`, `get_stock_total()`, `get_carrying()`, `take_object_changes()`; `get_person`
  har `job` og `task`. Tømmerregnskapet (`start_timber + felt == lager + bakke + båret + levert`)
  sjekkes hvert tick i testene.
  M5: `get_stock_totals()` (tommer/ved/korn), `get_carrying_goods()`, `get_needs()` (bit 1 sulten,
  2 kald, 4 død), `get_alive_count()`, `is_game_over()`, `take_events()` (med engelsk `text`),
  `get_place_reason(type_id, x, y)`; `get_calendar()` har `season` og `season_day`; `get_buildings()`
  har `stock`, `firewood`, `heated`, `field`, `growth`, `frost_day`, `grain_stack` m.m.; `get_person`
  har `hunger`, `warmth`, `health`, `dead`. Vareregnskapet (`start + produsert == i verden + brukt + tapt`)
  sjekkes i testene (`books_ok`).
  M6: alder er i leveår (`kTicksPerLifeYear` = 6000, 4 per spillår; kalenderen bruker fortsatt
  `kTicksPerYear`). `get_person` har `pregnant`, `genes` (`{name, alleles, expressed}`), `siblings`,
  `stunted`; `get_family_tree(id)` gir `grandparents/parents/self/partner/siblings/children/grandchildren`.
  Personer legges til underveis (fødsler): alle per-person-vektorer vokser, id endres aldri.
  M7: `save_state()` → bytes, `load_state(valley, data, bytes)` → bool (beholder bygda ved feil,
  `get_load_error()`), `demolish(id)` (kommando), `get_demolish_reason(id)` ("" = kan rives),
  `get_overview()` (`adults/children/elders/houses/beds/beds_used/homeless/grain/firewood/
  grain_per_day/firewood_per_day/food_days/firewood_days/births_year/deaths_year`); `get_buildings()`
  har tilstand `revet`. Nytt felt i `Settlement` som endres underveis må også i `settlement_save.cpp`
  (og helst i `state_hash`), ellers blir lastet spill et annet. `class_name`-skript (`SaveGame`) krever
  `godot --headless --path game --import` før skripttestene ser dem første gang.
  M8: varen `stein` (`Good::Stone`); byggtyper har `cost_stone`, `accepts` (tom = alt), `spoil_factor`,
  `quarry`, `quarry_ticks`. `get_buildings()` har `stone_delivered`, `stone_cost`, `stone_stack`,
  `quarry`, `quarry_richness`, `quarry_capacity`, `accepts`, `spoil_factor`; `get_overview()` har
  `stone` og `spoiled_year`. Lagringsformatet er versjon 2.
  M9: varene `hoy` og `ost` (`Good::Hay`, `Good::Cheese`); byggtyper har `meadow` (slåtteng = åker uten
  såing, `crop_good()` er høy), `cows_capacity`, `hay_capacity`, `milk_ticks` (fjøs). `get_loose_cows()`;
  `get_buildings()` har `meadow`, `cows`, `cows_capacity`, `hay`, `hay_capacity`, `cheese_stack`,
  `cheese_capacity`, `hungry_days`, og for åker/slåtteng `crop_days`; `get_overview()` har `cows`,
  `loose_cows`, `hay`, `cheese`, `hay_per_day`, `hay_days`, `calves_year`, `cows_died_year`. Kyr er tall per
  fjøs (ikke agenter) og oppdateres én gang per dag (`barn_day`). Lagringsformatet er versjon 3.
  M10: varen `gras` (`Good::Grass`, lagres aldri; slåttengas `crop_good()` er gras); byggtypen `hesje` har
  `hay_rack` (gras på hesja ligger i `hay`). `get_weather()` → `{weather: "dry"/"rain"/"snow", dry_streak,
  wet_streak, rain_chance: [3]}`; `get_buildings()` har `hay_rack`, `dryness`, `ready`; `get_overview()` har
  `hay_drying`. Været har egen generator (`weather_rng_`), så det endrer ingen annen tilfeldighet; tester
  styrer det med `debug_set_weather`. Lagringsformatet er versjon 4.
  M11: hvert bygg har egen `w`/`h` (fotavtrykk) – bruk alltid byggets, aldri typens; kostnad og kapasitet via
  `cost_timber(b)`, `cost_stone(b)`, `work_of(b)`, `slots_of(b)`, `beds_of(b)` osv. (skalert med arealet).
  Typer har `min_w/max_w/min_h/max_h` (JSON, standard = fast) og `foundation_ok()`. Bygg har `foundation`,
  `condition`, `repairing`. Extension: `place_building(type, x, y, w, h, foundation)`, `can_place`/
  `get_place_reason` med `w`, `h`, `get_build_cost(type, w, h, foundation)`; `get_overview()` har `worn`.
  Hendelser 10 (forfaller) og 11 (falt sammen). Lagringsformatet er versjon 5.
  M12: typer har `seter` (setra er et fjøs uten høy: ingen innflytting, kalving eller vinterfôr der);
  `seter_ok` krever `seter_min_dist` (60) fra opphavet og bygdas område. `seter_day` (buføring dag 60–149,
  heimføring dag 150) og `graze_day` kjøres fra `barn_day`. Bygg har `grazed` (avbeitet andel på slåttenga).
  `get_overview()` har `cows_seter`. Hendelser 12 (buføring) og 13 (heimføring). Lagringsformatet er versjon 6.
  M13: typer har `bridge`; `bridge_problem` (0 lov, 1 ikke vann, 2 ende ikke land, 3 ingen ende i bygda)
  erstatter vanlige plasseringsregler for bro. Brotomta beholder vannets kostnad; `complete()` gir ferdig bro
  kostnad `max(base, min_cost_)` og kjører `relabel_regions()` (ny `label_regions`, bygdas område fra opphavet,
  nullstiller «kan ikke nås», `rescue_agents()`). `remove_building` gjør det samme for ferdig bro. Områdenes
  id-er endres ved ny merking – hold aldri på en område-id over en bro som blir ferdig eller forsvinner.
  Lagringsformatet er versjon 7.
  M14: `Good::Fish` (id `fisk`, `kGoodCount` 8). Typer har `fishery`, `fish_ticks`; bygg har `fish_stack`,
  `fish_stack_reserved`, `fish_reserved`, `fish_richness`, `fish_sea`. `fishing_water`/`fishery_ok` styrer
  plassering; `JobKind::Fish` (sist i lista); `job_from_stack` henter fra steinbrudd og fiskebu. Extension: bygg
  har `fishery`, `fish_stack`, `fish_capacity`, `fish_richness`, `fish_sea`; oversikten har `fish`.
  Lagringsformatet er versjon 8.
  M15: `Needs` har `mood`, `grief`, `grief_for`. `mood_parts`/`mood_target` (hundredeler) gir målet, `mood_day`
  flytter humøret (i `new_day`), `give_grief` kalles fra `kill`. Arbeidskroken i `step` gjelder `Build` og
  tidsur-jobber unntatt `Eat`/`WarmUp`. Extension: personen har `mood`, `grief`, `grief_for` (navn);
  `get_mood_reasons(id)` gir grunnene som tekster (bare for personpanelet – dyrt); oversikten har `mood_avg`, `grieving`. Lagringsformatet er versjon 9.
  M16: utflyttede er `dead` med `DeathCause::MovedAway` (`dead` betyr «ikke lenger i bygda»); `kill` og `leave`
  deler `remove_person`. `Household::unhappy_days`; `migrate_day` (etter `mood_day`), `household_mood`,
  `free_house`, `arrival_allowed`, `immigrate(house)`; nykommere fra `generate_newcomers` med egen generator
  (`migrate_rng_`, trekkes bare når vilkårene holder). Hendelser 14 (`Emigrated`) og 15 (`Immigrated`), a = eldste.
  Extension: personen har `moved`, `unhappy_days`, `leave_in_days`; slektstreet `moved`; oversikten
  `moved_in_year`, `moved_out_year`, `unhappy_households`. Lagringsformatet er versjon 10.
  M17: `Valley::flood_risk`/`avalanche_risk` fra `compute_hazards` (sist i `generate_valley`, uten tilfeldighet;
  tomme i syntetiske testdaler = ingen fare). `hazard_day` (etter `field_day_tick`) trekker fra `hazard_rng_` bare når
  dalen har faren og vilkårene holder; `flood(styrke, vår)`, `avalanche()`, `hazard_at(x, y, w, h)`.
  `DeathCause::Avalanche`, hendelser 16–18. Extension: `get_hazard(x, y, w, h)`, lagene i `SotsValley`, oversikten
  `flood_exposed`/`avalanche_exposed`. Lagringsformatet er versjon 11.
  M18: `YearKind` trekkes i `year_day` (dag 0, fra år 1, egen `year_rng_`). Bruk alltid `sow_start_day()`,
  `frost_day_of(b)` og `year_yield()` – aldri `field_start_day`/`b.frost_day` direkte – for årets vår, frost og
  avling. Extension: `get_year()`; byggets `frost_day`/`sow_start` er årets. Hendelse 19 (`YearOmen`).
  Lagringsformatet er versjon 12.
  M19: typer har `guard` (0 ingen, 1 flom, 2 ras; JSON `"flom"`/`"ras"`) og `guard_reach` (16 typer, vollene sist).
  Bruk alltid `risk_at(x, y, kind)` (dalens fare × `guard_factor` 0,25 når `guarded`) – aldri `flood_risk`/
  `avalanche_risk` direkte – i farelogikken. `guard_ok` krever fare av vollens slag. Voller teller ikke som utsatte
  og tas ikke av skred. Extension: bygg har `guard`, `guard_reach`, `guarded_flood`, `guarded_avalanche`.
  Lagringsformatet er uendret.
  M20: `map_view.open_neighbour(dir, cam)` (nabodal = midtrute ± 3), `neighbour_ok`, `dir_text`; `valley_view` har
  `neighbours`, `home_dir`/`set_home_dir`, `start_camera`/`start_zoom`, `edge_buttons` og signalene `to_neighbour`,
  `home_requested`, `settle_requested`. `_leave_dialog` ligger under kartnoden (ikke `$UI`) og kan ha `_pending_action`.
  Diagnose: `Settlement::site_wait(id)` (bitsett `SiteWait`, bare visning) → byggets `wait` og `site_wait_lines`;
  hendelser har `kind`; `valley_view.event_log`/`log_text()`/`show_log` (H) er hendelsesloggen (bare i GDScript).
  M21: `Building::lodgers` (innerster); bruk `house_of(h)` (tar med innerster) – aldri `b.household == h` alene.
  `house_homeless()` (i `new_day`, `complete`, riving, `vacate_if_empty`), `house_beds_free(b)`, `living_members`.
  `command_buy_cow`/`buy_cow_problem` (0 lov, 1 ikke fjøs, 2 fullt, 3 korn, 4 vinter), `cow_price` 60, hendelse 20.
  Extension: bygg har `households`, `beds`, `beds_free`; `buy_cow`, `get_buy_cow_reason`; `burning` (røyk). Lagringsformat 13
  (versjon 12 lastes fortsatt, uten innerster).
  M22: `Settlement::explored_` (celler på `explore_cell` = 10 ruter), `explored(x, y)`, `known_deposits()`, `explore_cells`
  (gir hendelse 21 `Discovery`, a = indeks i `Valley::deposits`), `job_explore` (`Job::dest_building` = celleindeks),
  `explore_blocked_` (avledet). Typen `utforskerbu` er nr. 17 (`explorer`). Extension: `get_explored_image()` (L8, én
  piksel per celle), `get_explore_cell()`, `is_explored`, `get_known_deposits()`, oversikten `explored_share`.
  GDScript: `RESOURCE_LAYERS` maskeres med `use_mask` i `shaders/overlay.gdshader` (`_add_explored_mask`); `known_deposits()`, `tile_explored()`.
  Lagringsformat 14 (eldre lagringer med færre byggtyper lastes). Byggemenyen er en `GridContainer` med to kolonner.
  Kartet lages i hovedmenyen («Nytt spill»: seed, grunnform, øygruppe, forhåndsvisning); `main_menu.start_new` gir
  kartvisningen `given_world`, `world_seed`, `world_options`. Kartvisningen har ingen kartkontroller; `generate_world`
  brukes bare ved start uten kart (testene: seed 42) og når en lagring fra et annet kart lastes. Paneler gjøres
  flyttbare med `UiDrag.make_draggable(panel)` (ui_drag.gd).
  M23: `Settlement::corpses_` (`Corpse`: person, x, y, `CorpseState` Lying/Carried/Buried/Dust, rot i dager, carrier, grave);
  `kill` → `add_corpse` (legger IKKE ut gravplass – `kill` kan kalles mens `buildings_` gås gjennom; det gjør `corpse_day`
  i `new_day`). Typen `gravplass` er nr. 18 (`graveyard`, `auto_place`: ikke i byggemenyen, Place-kommandoen avvises, kan
  ikke rives). Bygg har `graves` (person-id-er) og `graves_reserved`. `JobKind::Bury` (`dest_building` = lik-indeks;
  stage 0 hent, 1 bær, 2 grav) og `Mourn`; `Needs::mourn_for/mourn_until` (følget). `Needs` hashes som rå bytes: nye felt
  må ikke gi hull i strukturen (fyllfelt `reserved_`). `MoodReason::Corpses`, hendelser 22–25. Extension: `get_corpses()`,
  `debug_kill(id)`, bygg har `graveyard`, `graves` ({id, name, age, year, cause}), `graves_capacity`; typer har `auto`;
  oversikten `unburied/rotting/buried`. Lagringsformat 15 (12–14 lastes uten lik). Stein: `site_needs_stone()` +
  `job_from_stack(id, true)` før bygging i `job_labourer`; steinbrytere med full stakk bærer selv.
  M24: `WorkKind` (Bury, Firewood, Field, Hay, Supply, Build, Repair, Clear, Haul) og `work_priority_` (0 av–3 høy, lagres,
  hashes). `job_labourer(id, only_high)` prøver slagene etter prioritet via `try_work`; `choose_job` kaller først
  `job_labourer(id, true)` (høy går foran arbeidsplassen). Nytt fellesarbeid skal inn som et slag her, ikke som en løs
  `if` i `job_labourer`. Kommando `command_set_priority`. Extension: `get_work_priorities()`, `set_work_priority(kind, p)`;
  GDScript: `valley_view.show_priorities`/`set_work_priority`, tasten P.
  M25: byggevalg er bitsettet `BuildOption` (1 grunnmur, 2 stein, 4 etasjer, 8 møkkakjeller); `BuildingType::options`
  (JSON `"options"`, -1 = bare grunnmur) og `allowed_options()`. Bygg har `stone_walls`, `floors`, `manure_cellar`,
  `manure`, `fertilized` (åker); `apply_options`/`plan_building` – nye valg skal inn der, i `cost_*`/`work_of`/kapasitetene
  og i `life_years`. `Command::f` og `place_building(…, options)` er bitsettet (true = grunnmur som før). `JobKind::FetchManure`
  (`job_manure` fra `job_farmer`), `manure_factor` i høstingen. Extension: `get_build_cost(type, w, h, options)` gir også
  `beds/store/hay_capacity/cows_capacity/slots/life_years/burn/manure_capacity`; typer har `options`. GDScript: planen
  (`_begin_mark`/`_end_mark`/`open_plan`/`set_plan_option`/`confirm_plan`/`discard_plan`, `plan_panel`, `plan_checks`,
  `OPT_*`); `place_at` legger ut straks med valgte valg (brukes av testene). Lagringsformat 16.
  M26: `Good::Flour` (id `mel`, `kGoodCount` 9). Typen `kvernhus` er nr. 19 (`mill`, `mill_ticks/batch/yield/in_capacity`);
  bygg har `mill_in_stock`, `mill_in_reserved`, `grind_reserved`, `mill_stack(_reserved)`, `mill_power`. `waterpower_at`
  (elverute: vannføring × helning), `mill_power`/`mill_ok` (sterkeste elverute innen 1 rute, ≥ `mill_min_power`), `mill_frozen`
  (vinter); `JobKind::FetchToMill`/`Grind` (sist i lista), `job_mill`; møllere spiser ved lageret fra `snack_at`. Mel er mat
  (`food_store`, variert kost, innflytting) og råtner ikke. Extension: lag `waterpower` i `SotsValley`; bygg har `mill_power`,
  `mill_speed`, `mill_in_stock`, `mill_stack`, `mill_capacity`, `mill_frozen`, `mill_dir`; oversikten `flour`. Lagringsformat 17
  (`g_file_goods`: 12–16 lastes med 8 varer).
  M27: `Good::Planks` (id `bord`, `kGoodCount` 10). Typen `sagbruk` er nr. 20, et `mill`-bygg med `mill_in` tømmer og `mill_out` bord
  (JSON `"mill_in"`/`"mill_out"`; kvernhuset har korn → mel) – bruk alltid typens `mill_in`/`mill_out`, aldri Grain/Flour, i
  vasshjulslogikken; `FetchToMill` har `good`. Byggevalget `kOptPlanks` (16, JSON `"bord"`, bare tømmerhus, ikke med steinvegger):
  bygg har `planks`, `planks_delivered`, `planks_reserved`; `cost_planks(b)` = w·h·etasjer, `burn_factor(b)` (etasjer × 0,7 for bord),
  levetid × `planks_life`. Tomta venter på bord (`kWaitPlankStock` 256, `kWaitNoSawmill` 512); bord på en revet tomt går til lager.
  Extension: `get_build_cost` har `planks`, bygg har `planks/planks_cost/planks_delivered/mill_in/mill_out`, oversikten `planks`.
  GDScript: `OPT_PLANKS`, `buildings_layer.Item.PLANKS` (atlaskolonne 9). Lagringsformat 18 (17 lastes med 9 varer).
  M28: `Good::Ore`/`Iron` (`myrmalm`/`jern`, `kGoodCount` 12). Typene `malmgrop` (nr. 21, `quarry` med `quarry_good` = Ore) og
  `blesterovn` (nr. 22, `mill` med `mill_water` = false). Brudd bruker alltid typens `quarry_good` (stakken heter fortsatt
  `stone_stack`); `ore_at(x, y)` = `bog_ore` på myr eller rikheten på en *utforsket* myrmalmforekomst; `quarry_ok` bruker `ore_min`.
  `mill_stopped(b)` (bare vasshjul fryser) i stedet for `mill_frozen()` per bygg. Verktøy: `tools_on_`/`tool_wear_acc_` (lagres,
  hashes), `tools_day` i `new_day`, `tool_extra` i arbeidskroken (hver `tool_every`-te tick dobbelt). Hendelser 26/27
  (`ToolsOn`/`ToolsOff`). Extension: typer/bygg har `quarry_good`, `mill_water`; oversikten `ore/iron/tools/iron_per_day`.
  GDScript: `tools_text`, `GOOD_NAMES`, `Item.ORE`/`IRON` (atlaskolonne 10–11). Lagringsformat 19 (18 lastes med 10 varer).
  M29: `Good::Meat` (`kjott`, `kGoodCount` 13). All mat ramses opp med `kFoodGoods` (goods.hpp) – nye matvarer legges bare der.
  Typen `jegerbu` (nr. 23) er en `fishery` med `hunt`; bruk `t.catch_good()` (Fish/Meat), aldri `Good::Fish`, for fangstbuer.
  `fishing_water` regner vilt (elg + rein på utforsket land innen `hunt_radius`) for jakt; `fish_richness` er viltet som er
  igjen, `game_base` det området gir (lagres). Hver kjøtt tar `hunt_take` for buer innen `hunt_share_dist`; `hunt_day` vokser
  tilbake. Extension: typer/bygg har `hunt`, bygg `game_base`; oversikten `meat`. GDScript: `Item.MEAT` (atlaskolonne 12).
  Lagringsformat 20 (19 lastes med 12 varer).
  M30: `Good::Flax`/`Clothes` (`lin`/`klaer`, `kGoodCount` 15). Typene `linaker` (nr. 24, åker med `field_crop` = Flax) og `vevstue`
  (nr. 25, `mill` uten vann, lin → klær). Bruk alltid `t.crop_good()` (Grass/Grain/Flax) for åkerens vare. `stock_in_stores(good)` og
  `wear_out` (settlement_mill.cpp) brukes av både verktøy og klær; `clothes_on_`/`clothes_wear_acc_` (lagres, hashes), `clothes_day`
  slites bare på kalde dager; varmetapet ganges med `clothes_cold`. Hendelser 28/29. Extension: typer/bygg har `field_crop`; oversikten
  `flax/clothes/clothes_on/clothes_per_day`. GDScript: `clothes_text`, `Item.FLAX`/`CLOTHES` (atlaskolonne 13–14). Lagringsformat 21.
  M31: `Good::Wool` (`ull`, `kGoodCount` 16). Typen `sauefjos` (nr. 26) er et fjøs med `sheep`: `cows` er sauer, `cheese_stack` er ull
  (bruk `stack_of(b).good`, aldri `Good::Cheese` direkte, for fjøsets stakk). Sauer er aldri løse, går ikke til seter og beiter ikke;
  `cows_total()` teller ikke sauer (`sheep_total()`). Lam dag 60 (`lamb_rate`), klipping `shear_day` (hendelse 30 `Sheared`); kalv/ku død/kjøp
  gjenbrukes for sau. `animal_price(t)` (ku 60, sau 20). Mill-bygg har `mill_in_good` (lagres, hashes): bruk det, aldri typens `mill_in`, for
  varen som er inne; `mill_alt`/`mill_in2` (vevstua: lin først, så ull). Extension: typer/bygg har `sheep`, oversikten `sheep/wool/sheep_price`.
  GDScript: `Item.WOOL`/`SHEEP` (atlaskolonne 15–16), `draw_sheep`. Lagringsformat 22 (21 lastes med 15 varer).
  Spilletest (des. 2026, `docs/TODO.md`, `docs/BUGS.md`): `hay_urgent()` (avledet, mellomlagret per tick) setter Hay foran
  Field og enga foran åkeren når tørt høy rekker færre dager enn maten. Kornlåve og stabbur er ikke gåbare; `store_tile` gir da
  en rute langs veggen (`access_tile`), og `block_footprints()` stenger dem i eldre lagringer. `JobKind::Restock` (sist i lista,
  fra `job_restock` i `job_haul`) flytter korn til lageret med minst `spoil_factor`; deretter er det en vanlig `Deliver`.
  v0.56 snø: `temperature(days_ahead)` er en ren funksjon av dag og opphav (t_winter/t_summer, hash-støy, ingen RNG);
  `weather_day` gir snø når temperaturen ≤ `snow_temp`, og `snow_cm_` (lagres, hashes) vokser og smelter bare på plussgrader.
  `debug_set_weather` tvinger nå også været sitt slag (snø/regn). `sow_allowed` krever bar mark. Extension: `get_weather()` har
  `temperature`, `snow_cm`; `terrain.gdshader` har `snow_cm`/`snow_base_h` (`valley_view._update_snow`). Lagringsformat 23.
  Dyr: `animals_layer.gd` (lages i `valley_view._ready`, oppdateres i `_refresh_animals`) tegner kyr og sauer som rusler; bare
  visning. `buildings_layer` tegner ikke lenger dyrene.
  M32: `PeopleData` har `gene_dominance` (`kGeneRecessive/Dominant/Ranked`), `gene_freq`, `gene_region_freq` og `region` (satt
  fra dalen i konstruktøren). Bruk `gene_expressed(data, g, gene)` (med dominans); `gene_phenotype` for utseende; `draw_allele`
  (uten frekvens: samme trekk som før); `mutate_genome` med `gene_rng_` (lagres, hashes). Egenskapene `sykelig` og `utholdende`
  har virkning (`t_sickly_`, `t_enduring_`). `people_data.gd` sender nå `trait` (før ga genene ingen egenskaper i spillet).
  Extension: genet har `phenotype`. Lagringsformat 24.
  M33: `DepositSite::hidden` (satt i `generate_valley` fra seed og indeks, uten RNG; syntetiske testdaler = ikke skjult).
  Bruk alltid `deposit_known(i)` (kjent celle og ikke skjult eller funnet) – aldri `explored` alene – for forekomster;
  `deposit_at(x, y)`, `deposit_hints()`, `deposit_found_` (lagres, hashes). Typen `skjerp` er nr. 26 (0-basert, `prospect` = 12):
  `complete()` kaller `prospect(b)` → `Discovery` eller hendelse 32 `ProspectEmpty`; utforskeren gir hendelse 31 `DepositHint`.
  Extension: `get_deposit_hints()`, typer har `prospect`. GDScript: `deposit_hints()`, stiplet «?»-ring i `_draw_markers`.
  Lagringsformat 26 (eldre: det som var kjent, regnes som funnet).
  M34: `Valley::bank_quality`/`skrei_quality`/`bank_dx`/`bank_dy` (fra kontinentets `fish_features`, uten RNG; 0 uten hav).
  Typen `naust` er nr. 27 (`fishery` + `boat`, krever `FishingWater::sea`). En båttur (`JobKind::Fish` ved et `boat`-bygg) går
  gjennom `boat_trip(b)`: `boat_catch()` fisk (1 + `bank_catch` × bank når `bank_found_`, + `skrei_catch` × skrei når `skrei_season()`),
  `boat_trips_`/`bank_found_`/`skrei_year_` (lagres, hashes). Hendelser 33 `BankFound`, 34 `SkreiArrived`. Extension: typer har `boat`,
  bygg `boat_out`/`sea_dir`, oversikten `bank_found/bank_quality/skrei_quality/skrei_season/boat_trips/boat_catch`, dalens info
  `bank_quality/skrei_quality`. GDScript: `boat_lines(o)`, `fishery_lines(b, o)`, `_draw_boathouse`. Lagringsformat 27.
  M35: `Good::Hide` (`skinn`, `kGoodCount` 17). `BuildingType::animal` (`Animal` Cow/Sheep/Goat/Pig/Horse; `sheep` er fortsatt satt
  for sau) – bruk `t.animal`, aldri `t.sheep`, for «ikke kyr» (bare kyr blir løse, går til seters og beiter), og `t.stack_good()` for
  fjøsets stakk. Typene `geitefjos`, `grisehus`, `stall` er nr. 28–30. `hay_factor(t)`, `hay_need_per_day()` (all høyberegning),
  `animals_total(k)`, `animal_price(t)`, `horse_bonus()` (såing og skurd i `Sow`/`Harvest`), `slaughter()` på `slaughter_day`
  (-1 = av; testenes `barn_params` og setertestene har den av), `store_direct(g, n, x, y)` (varer rett i nærmeste lager, ført som
  produsert, resten tapt), `hunt_meat_count_` (lagres, hashes). Vevstua: `mill_alt3`/`mill_in3` (skinn). Hendelse 35 `Slaughtered`.
  Extension: typer/bygg har `animal` ("ku"/"sau"/"geit"/"gris"/"hest", JSON `"animal"`), oversikten `goats/pigs/horses/hides/
  horse_bonus/goat_price/pig_price/horse_price`. GDScript: `ANIMAL_ONE/MANY/NOTE`, `horse_text`, `Item.HIDE/GOAT/PIG/HORSE`
  (atlaskolonne 17–20), `_draw_sty`. Lagringsformat 28 (22–27 lastes med 16 varer).
  M36: `Valley::surge_risk`/`slide_risk`/`rock_risk` (fra `compute_hazards`, `HazardParams`, uten RNG). Faresorter 1 flom, 2 snøskred,
  3 stormflo, 4 jordskred, 5 steinskred: `risk_grid(kind)`, `risk_at(x, y, kind)`, `guard_kind(kind)` (flomvoll 1+3, skredvoll 2+4+5).
  `flood(styrke, vår, kind)`, `avalanche(kind)`; `hazard_day` trekker fortsatt bare fra `hazard_rng_`. Hendelser 36–38, `DeathCause`
  7 jordskred, 8 steinskred. Extension: lagene i `SotsValley`, `get_hazard` har `surge/slide/rock`, oversikten `surge_exposed/
  slide_exposed/rock_exposed`. Lagringsformatet er uendret.
  M37: langtur til nabodalene. `neighbour_dirs_` (settes fra `valley_view.neighbour_mask()` i `_begin`) og `neighbours_explored_`
  (bitsett, retning 0 nord … 7 nordvest = `kNeighbourDx/Dy`, lagres, hashes). Langtur = `JobKind::Explore` med `dest_building` ≥ antall
  celler (resten er retningen): `job_expedition` (når dalen er utforsket), `expedition_tile`, `expedition_dir(id)`, `away(id)` (på stedet:
  ingen sult/kulde, vises ikke – `get_needs` bit 8). `expedition_days` 30, hendelse 39 `NeighbourExplored` (a = retning, b = person).
  Extension: `set/get_neighbour_dirs`, `get_neighbours_explored`, `debug_set_neighbours_explored`, forekomster har `hidden`, oversikten
  `neighbours/neighbours_explored`. GDScript: `valley_view.neighbour_known` (hele dalen kjent uten bygd), `map_view.neighbour_explored(cell)`.
  Lagringsformat 29.
  M38: datterbygder og skipsfart (`settlement_daughter.cpp`). `daughter_problem(known_by_land, by_sea)`, `send_settlers(min, keep)`
  (hele husstander, nyeste først; id-er og `birth_tick` regnes om til den nye bygda, som starter på tick 0; hendelse 40),
  `set_start_founders`/`set_start_goods`/`set_start_cows` før `start`, `take_from_stores`, `has_harbour`, `receive_ship` (41),
  `note_ship_sent` (42); frie funksjoner `ship_plan`/`ship_between` (mat først, halve forskjellen per innbygger). Extension:
  `found_daughter(valley, x, y, data, seed, mother)`, `get_daughter_reason`, `ship_to(other)`, `has_harbour`, `get_ship_every_days`.
  GDScript: `map_view._villages`/`live_villages()`/`village_at(cell)`/`_activate(v, prev)` (en bygd parkeres, en tom dal lukkes),
  `_on_ticked` (de andre bygdene `background_step` i takt; `sail()` hver `ship_every_days`), `_village_saves`; `valley_view` har
  signalene `settled`/`ticked`, `save_extras`, `found_daughter_at`, `has_sea`. Lagringsfila har de andre bygdene som tredje verdi
  (`villages`). En ny dal fra kartet åpnes mens bygdene venter; bare en annen lagring (eller ny bygd uten datterbygd) lukker dem.
  M39: handel med nabolandet (`settlement_trade.cpp`). `GoodType::value` (JSON `"value"`), typen `handelsbu` nr. 31 (`trade`,
  `trade_ok`: hav innen `trade_sea_reach`). `trade_mode_` (`kTradeOff/Sell/Buy`), `trade_level_`, `trade_credit_`, `trade_relation_`,
  `trade_visits_` (lagres, hashes); `command_set_trade` (`CommandKind::SetTrade`), `trade_day` i `new_day` → `merchant_visit`
  (selg over nivået, kjøp opp til nivået for pengene tilgode; høyst `trade_capacity` hver vei; hendelse 43 `MerchantCame`).
  Priser: `trade_sell_price`/`trade_buy_price` etter forholdet. Extension: `get_trade()`, `set_trade(good, mode, level)`, typer/bygg
  `trade`, oversikten `trade_relation/trade_post`. GDScript: `trade_panel`, `show_trade`, `set_trade`, `trade_head_text`;
  knapperaden `windows_row2` (Prioriteter, Handel). Lagringsformat 30.
  M40: klasser, kirke og bygdelov (`settlement_politics.cpp`). `household_class(h)` (avledet: eget hus = `Farmer`, ellers `Cottar`),
  typen `kirke` nr. 32 (`church`), `near_church(h)` (`church_reach`), `Policy` (None/Dugnad/PoorRelief/ChurchDuty, `policy_` lagres,
  hashes), `command_set_policy` (`CommandKind::SetPolicy`), `politics_mood` legger `MoodReason::Church`/`Policy` til `mood_parts`;
  dugnad gir ekstra tick (`dugnad_every`) i Build/Repair/Clear i arbeidskroken. `ting_day` (dag `ting_day`) → `policy_support()`
  (`votes_for`: tjener på loven eller humør ≥ `ting_content`); hendelser 44–46. Extension: `get_politics()`, `set_policy`, personen
  har `class`. GDScript: `ting_panel`, `show_ting`, `set_policy`, `ting_text`, knappen «Tinget» i `windows_row2`. Lagringsformat 31.
  M41: lyd (bare Godot-laget). `tools/sound/build_sounds.py` (numpy, fast seed) skriver `game/assets/sound/*.wav` (22050 Hz mono;
  nye filer krever `--import`). `scripts/sound_player.gd` (lages i `valley_view._ready` som `view.sound`): bakgrunnslydene går i løkke
  og glir etter årstid/vær, arbeidslyder (JobKind fra `get_job_kinds()`) når zoom ≥ 3, `EVENT_SOUNDS` (hendelsesslag → lyd) via
  `sound.on_event` i `_collect_events`; `static var muted`, `toggle_mute()` (tasten M).
  M42: `Good::Glass`/`Stove`/`Mower` (`glass`/`ovn`/`slamaskin`, `kGoodCount` 20; lages ikke, bare kjøpes). Typer har `cost_planks`
  (skalert som tømmeret, i `cost_planks(b)` sammen med bordkledning) og `fine` (våningshus nr. 33: alltid bordkledd, `MoodReason::FineHouse`).
  Hus har `glass`/`glass_reserved`, `stove`/`stove_reserved`; `glass_need(b)` (én per `glass_tiles` gulvruter per etasje), `has_windows(b)`,
  `house_smoky(h)`; `burn_factor` ganges med `glass_burn`/`stove_burn`. `JobKind::Install` (sist; fra `job_install` under `WorkKind::Build`),
  `home_mood` (Windows 9, Smoke 10, FineHouse 11), røyk ganger helingen med `smoke_heal`. Penger = `trade_credit_`; `horse_order_` (lagres,
  hashes, `command_set_horse_order`, `CommandKind::SetHorseOrder`) leveres i `deliver_horses()` fra `merchant_visit` (hendelse 47).
  `mowers_in_use()` (slåmaskiner med hest, høyst `mower_max`) gjør `Harvest` på slåtteng raskere. Extension: `set_horse_order`, `get_trade`
  har `horse_order/horse_price/horses/has_stall`, bygg `glass/glass_need/windows/stove/fine`, typer `cost_planks/fine`, oversikten
  `houses_done/houses_windows/houses_stove/mowers/money`. GDScript: `home_lines`, `home_text`, `horse_order_text`, `set_horse_order`,
  `Item.GLASS/STOVE/MOWER` (atlaskolonne 21–23). Lagringsformat 32 (28–31 lastes med 17 varer).
  M43: `Building::mask` (`TileMask`, rad for rad i fotavtrykket, tom = hele rektangelet). Bruk alltid `b.covers(x, y)` og
  `b.area()` – aldri `b.w * b.h` eller hele rektangelet – for rutene og arealet; `occupied_` har bare tomtas ruter. Åkerruter
  utenfor tomta er `FieldTile::None` (3): løkker som nullstiller ruter må bare røre `Sown`/`Ripe`. `BuildingType::shape()`
  (`kShapeRect`/`kShapeRoof`/`kShapeFree`), `shape_problem`, `roof_parts` (hoveddel + fløy), `normalize_mask` (buildings.hpp).
  `can_place`/`place_building`/`command_place`/`build_cost`/`plan_building`/`field_ok` tar masken (`Command::mask`). Lagringsformat 34.
  Extension: `can_place`/`place_building`/`get_build_cost`/`get_place_reason` har `mask` (PackedByteArray) sist, `get_roof_parts`,
  typer har `shape`, bygg `mask`/`roof_parts`, kostnaden `area`. GDScript: `walls`, `wall_mode()`, `add_wall(a, b)` (hjørnepunkter),
  `undo_wall`, `enclosed_lot()`, `open_plan(tile, sz, mask)`, `_begin_mark(p, rect)`; `buildings_layer.mask_outline`, `_parts` (takdeler).
  M44: `extension_target(type, x, y, w, h, mask)` (ferdig bygg av samme type inntil, og lov samlet form via `union_footprint`);
  `place_building` setter `Building::extends` og byggets valg; `complete` → `merge_extension` (fotavtrykk, åkerruter og `occupied_`
  over til bygget, jobber mot påbygget slippes, påbygget `Removed` + `merged`, hendelse 48 `Extended`). Lagringsformat 35.
  Extension: `get_extension_target`, bygg har `extends`/`merged`. GDScript: `_plan_extends` (planvinduet «Bygg på …», valgene låst);
  `enclosed_lot` regner bygg som vegger.
  v0.70 sammenbygd gård: `joined_with(b)` (ferdige hus ↔ fjøs/stall som deler vegg), `warm_from_animals(house)` → `burn_factor`
  × `joined_burn`. Extension: bygg har `joined`/`warm_animals`. GDScript: `buildings_layer._draw_joins` (takdal), linje i `home_lines`.
  M45: valgbitene 1<<5 … 1<<23 (`kOptCellar` … `kOptDecor`, `kOptExtra`) ligger i `Building::extra` (`b.opt(o)`, `options()`
  tar med begge); `allowed_options()` legger selv til tak/pynt for `roofed()` og rask byggemåte når `work > 0`. Lager: bruk alltid
  `is_store(b)`/`store_takes(b, g)`/`spoil_of(b)` (jordkjeller i hus). Oppgraderingen (`kOptUpgrade`) har navn og kostnad per type
  (`upgrade`, `upgrade_cost`) og virkning i `upgrade_speed/yield/slots/milk/reach/firewood` (JSON); bruk `upgraded(b, faktor)`,
  `firewood_yield(b)`, `mill_yield_of(b)`, `manure_capacity_of(b)`, `crop_days_of(t)` (tørkeloft), `field_fertility`, `bridge_carry`.
  Humør: `MoodReason` 12 svalgang, 13 utedo, 14 pynt. Nye typer nr. 34–37 (`potetaker`, `smie`, `skolestue`, `tingstue`; flaggene
  `smithy`/`school`/`thing_hall`, `has_done(&BuildingType::flagg)`), `Good::Potato` (`poteter`, `kGoodCount` 21, i `kFoodGoods`),
  `Person::school_days` (`school_day` i `new_day`), `church_level(h)` (2 = tårn). Riving gir `reuse_foundation`/`reuse_plain` tilbake.
  Lagringsformat 37 (`b.extra`, `b.thresh_acc`, `school_days`; 32–36 lastes med 20 varer). GDScript: `_draw_extras`, `Item.POTATO` (kolonne 24).
  v0.72: `good_obtainable(g)` (tømmer alltid; ellers på lager eller et ferdig brudd/mill som lager varen), `type_available(type)`
  (full byggekostnad), `unavailable_options(type)`. Extension `is_type_available`, `get_unavailable_options`; GDScript
  `refresh_build_availability()` (fra `refresh_buildings`) skjuler knapper, og `plan_options()` masker bort valg som mangler materiale.
  Testbygdas lager er fullt: tester som gir varer med `debug_add_goods`, må ha et lager med plass.
  M46: `Goal`/`GoalKind` (settlement.hpp), `goals_` (lagres, hashes; `set_goals` beholder `done` per id), `goals_day` i `new_day`
  (etter `migrate_day`), hendelse 49 `GoalReached` (a = indeks), `daughters_sent_`, `scenario_id_`, `forced_first_year` (brukt av
  `year_day`, som nå også kjøres i `start`). Extension: `data["goals"]` (alle fra `Scenarios.all_goals()`, ekstramål med `scenario`
  tas bare med i sitt scenario) og `data["scenario"]` (`founders`, `goods`, `goods_factor`, `cows`, `first_year`) i `start`;
  `get_goals()`, `get_scenario_id()`. GDScript: `scripts/scenarios.gd` (`find_site` fra kontinentlagene, `goals_text`),
  `map_view.scenario`/`scenario_site`/`_start_scenario`, `valley_view.scenario`/`show_goals`/`goals_panel`, `main_menu.chosen_scenario`.
  Test: `tests/goals_test.gd`. Lagringsformat 38.
  M47: `settlement_fire.cpp` – `fire_day` (i `new_day` etter `hazard_day`), `fire_tick` (i `step` etter `burn_tick`), `fire_rng_`
  (egen sekvens `kFireSeq`, lagres, hashes), `Building::fire/fire_ticks/fire_water`, `Household::burned_until`, `fires_` (avledet).
  Slukking: `job_fight_fire` kalles først i `update_idle` (før `job_needs`, ikke for dem med `needs_urgent`) og i `choose_job`;
  `JobKind::FightFire` (sist), `arrive_fire`/`finish_fire`. `burn_down` → `remove_building(id, true, true)` (grunnmuren gir stein
  tilbake). Typen `bronn` nr. 38 (`well`). Hendelser 50–52, `DeathCause::Fire` 9, `MoodReason::Fire` 15. Extension: `debug_ignite`,
  bygg har `fire`/`fire_water`, `get_hazard` har `fire_near`. GDScript: `buildings_layer._draw_fire`, planlinja «Fire risk».
  Test: `tests/fire_test.gd`. Lagringsformat 39.
  M48: `settlement_fishrack.cpp` – `Good::Stockfish` (`torrfisk`, `kGoodCount` 22, sist i `kFoodGoods`), typen `hjell` nr. 39
  (`fish_rack`), `fish_rack_ok` (`rack_open_share` ≥ `rack_open`), `rack_capacity(b)`, `hang_season()`, `rack_ready(b)`.
  Bygg har `rack_fish`/`rack_dry` (lagres, hashes) og `rack_in`/`rack_out` (avledet). `JobKind::HangFish`/`TakeDownFish` (sist) fra
  `job_haul` før `job_restock`; `fish_rack_day` i `new_day` etter `fire_day` (tørking, råte på `rack_rot_day`, hendelse 53 `FishRotted`).
  Henging krever at maten uten fisken rekker `rack_food_days`. Extension: `debug_set_fish_rack`, bygg `rack_fish/rack_capacity/rack_dry/
  rack_days/rack_ready/hang_season`. GDScript: `stockfish_lines(b)`, `buildings_layer._draw_fish_rack`, `Item.STOCKFISH` (kolonne 25).
  Test: `tests/stockfish_test.gd`. Lagringsformat 40 (37–39 lastes med 21 varer). `rack_in`/`rack_out` regnes om fra jobbene
  ved lasting (`rebuild_fish_rack_reservations`).
  M49: `settlement_charcoal.cpp` – `Good::Charcoal`/`Tar` (`kull`/`tjaere`, `kGoodCount` 24). Mill-typer har `mill_extra`/`mill_extra_n`
  (JSON; bruk alltid `mill_extra_of(b)`, som er 0 for jern når `iron_needs_charcoal` er av – testene for M28 slår den av), bygg
  `mill_extra_stock`/`mill_extra_reserved`; `fetch_to_mill(id, b, vare, plass, &Building::reservert)` henter begge varene. Kolmila
  (`kolmile` nr. 40, `mill_tended`): en avbrutt `Grind` (kølbrenneren har `needs_urgent`) setter `kiln_left`/`kiln_idle_from`,
  `kiln_tick` (i `step`) gir hendelse 54 `KilnRuined` etter `kiln_idle_ticks`. Tjærebrenneriet (`tjarebrenneri` nr. 41, `pine`):
  `pine_ok`/`pine_share` (barskog innen `tar_reach`). Valget `kOptTar` (bit 24, `kOptAll` = 2^25 − 1, JSON `"tjaerebredd"`): `tar_need(b)`,
  `tarred(b)` → levetid × `tar_life`; tjæren bæres med `JobKind::Install` (bygg har `tar`/`tar_reserved`). `tar_day` (dag 0) gir naust
  `boat_tarred`, og `boat_trip` samler fangsten i `boat_acc`. Extension: bygg `mill_extra/mill_extra_n/mill_extra_stock/mill_tended/
  kiln_unattended/tar/tar_need/boat_tarred`, typer `pine`. GDScript: `OPT_TAR`, `_draw_kiln`, `_draw_tar_kiln`, `Item.CHARCOAL/TAR`
  (kolonne 26–27). Test: `tests/charcoal_test.gd`. Lagringsformat 41 (40 lastes med 22 varer).
  M50: `settlement_book.cpp` – `chronicle_` (`std::vector<Event>`, lagres, hashes ikke) fylles av `chronicle_collect()` (etter hvert
  `step`, i `take_events` og i `start`) med slagene i `chronicle_kind`; `chronicle_add` kutter over `chronicle_cap` (aldri
  `chronicle_protected`). Krønikeslagene 55 `Founded` og 56 `BuildingDone` legges bare i krøniken (aldri i `events_`); `MerchantCame`
  får a = besøkets nummer. Hus får `farm_name` (slag × 16 + indeks) og `farm_prefix` i `complete` via `name_farm`/`farm_category`;
  `PeopleData::farm_counts` fra names.json `farms`. Extension: `get_chronicle()`, `get_roster()` (lett personliste), `farm_name_of(id)`,
  bygg `farm`. GDScript: `scripts/village_book.gd` (`VillageBook.build/line/to_text/to_html/to_bbcode/export`), malene i
  `data/book.json`, `valley_view.book_panel`/`show_book`/`export_book` (testene skriver til `user://test_bygdebok/`).
  Test: `tests/book_test.gd`. Lagringsformat 42 (eldre: hus får navn ved lasting, krøniken starter med grunnleggelsen).
  M51: `settlement_sickness.cpp` – `Sickness` per person i `sick_` (egen vektor ved siden av `needs_`: vokser i `add_person`,
  settes i `start`/`load`; `kind` `SickKind` 0–4, `progress`, `length`, `severity`, `immune_until[5]` i dagnummer), `sick_rng_`
  (`kSickSeq`), `epidemic_until_`/`last_epidemic_year_`/`epidemic_check_day_`/`epidemic_deaths_` (alt lagres og hashes).
  `sickness_day` i `new_day` etter `fire_day`; `infection_chance(id)`, `healer_near(id)` (typen `urtebu` nr. 42, `healer`),
  `maybe_epidemic()` fra `merchant_visit` og `receive_ship` (én gang per dag). `can_work` er usann for syke, og helsen bygges ikke
  opp mens man er syk. `SettlementParams::sickness` (av i testenes `no_needs_params`/`uniform_needs`). `DeathCause::Sickness` 10,
  `MoodReason::Sickness` 16, hendelser 57 `EpidemicStarted` og 58 `EpidemicEnded` (i krøniken og boka). Extension: personen har
  `sick`/`sick_day`/`sick_days`/`sick_severity`/`healer_near`, `get_needs` bit 16, oversikten `sick`/`sick_deaths_year`/`epidemic`,
  `debug_make_sick`. GDScript: `sick_line`, blek figur (`custom.w` i `people.gdshader`), «N sick» i `warnings_text`,
  `_draw_herb_hut`. Test: `tests/sickness_test.gd`. Lagringsformat 43.
  M52: `settlement_predators.cpp` – `wolf_pressure_`/`bear_pressure_` og `wolf_base_`/`bear_base_` (fra `predator_base_from_valley()` i
  `start` og ved lasting av eldre lagringer), `predator_rng_` (`kPredatorSeq`), `predator_taken_year_` (alt lagres, trykket og generatoren
  hashes). `predator_day` i `new_day` etter `sickness_day`: tilbakevekst, jegerne (`hunt` med arbeidere), angrep. `pastured(b)`,
  `predator_guard(b)` (budeie, `guard_home` når folk er innen 30 ruter, ulvegrav), `predator_protection(id)` (med hundene, i id-rekkefølge),
  `predator_take` (dyretallet går aldri under 0). `Good::Dog` (`hund`, `kGoodCount` 25), typen `ulvegrav` nr. 43 (`wolf_trap`). Hendelser
  59 `PredatorAttack` (a = dyreslag × 2 + bjørn, b = antall) og 60 `PredatorKilled`. `SettlementParams::predators` (av i `no_needs_params`
  og `barn_params`). Extension: `get_predators()`, `debug_set_predators`, bygg `pastured`/`predator_guard`, oversikten `predator_taken_year`.
  GDScript: `predator_line(b)`, `pressure_word`, `Item.DOG` (kolonne 28). Test: `tests/predator_test.gd`. Lagringsformat 44 (43 lastes med 24 varer).
  M53: `settlement_skills.cpp` – `Person::skills`/`skill_xp` (`SkillKind`, `kSkillCount` 6) og `came_of_age` (lagres, hashes). `skill_of_job(k)`
  (ny JobKind som øver noe, skal inn der), `skill_of_building(t)`, `skill_extra(id, k)` i arbeidskroken (eget mønster, også for Build),
  `practice(id, skill)` i `finish_work` og hvert `skill_build_ticks`-te byggetick, `skills_day` i `new_day` (arv når en forelder har
  `came_of_age`, ellers hash etter alderen). `assign_workers` velger høyest nivå, så nærmest. `LifeKind::Skilled` 11 (a = ferdighet × 100 + nivå).
  Extension: personen har `skills` (PackedInt32Array). GDScript: `skills_text`, `SKILL_NAMES`. Test: `tests/skills_test.gd`. Lagringsformat 45.
  M54: `settlement_odel.cpp` – `household_head(h)`, `heir_of(h)` (`heir_rule_`: `kHeirEldestChild`/`kHeirEldestSon`, lagres, hashes),
  `odel_day` (i `new_day` etter `pair_day`), `new_household`, `set_home`, `inherit_house` (fra `vacate_if_empty`), `Person::kaar` (lagres).
  Typen `karstue` nr. 44 (`retire_house`): bruk `is_kaar_house(b)` – den hoppes over i `marry`, `house_homeless`, `free_house` og `name_farm`.
  `kaar_can_work_at` (bare husdyrbygg), `MoodReason::Kaar` 17, `LifeKind` 12 `TookFarm`/13 `Retired`, hendelse 61 `FarmTaken` (a = hus,
  b = arving, i krøniken). Testhjelpere `debug_person`/`debug_marry`/`debug_move`. Extension: `set_heir_rule`/`get_heir_rule`, personen
  `retired`, hus `owner/owner_name/heir/heir_name/heir_age`, typer/bygg `retire_house`. GDScript: `odel_line`, `heir_rule_text`,
  `_heir_button` i tinget, `VillageBook.K_FARM_TAKEN`. Test: `tests/odel_test.gd`. Lagringsformat 46.
  v0.85 (spilletest): vinteren har havvarme etter `distance_transform(land)` og 10 °C/km (også i `valley.cpp`); kodelag i
  `SotsWorld.get_layer_preview` er ren kode (RGBA, gjennomsiktig hav uten havkategori; `overlay.gdshader` ganger alfa).
  `SotsValley.get_layer_range(navn)` → `valley_view.overlay_fit(o)` (skala etter dalen, `OverlayStyle.value_text/nice_ceil/
  add_note`, o[5] = visningsvalg); `_draw_lot_outlines` (`buildings_layer.lots()`) over overlegget; `overview_sections()`
  (oversikten i kategorier, `_refresh_overview`), `FOOD_KEYS`, ressurslinja med all mat først.
  v0.86 ombygging: `settlement_refit.cpp` – `Building::refit` (valgbiter), `refit_need/got/reserved[3]` (tømmer, stein, bord),
  `refit_units/work/done/working` (lagres; refit/got/done hashes). `refit_allowed(b)` (ikke grunnmur/stein/etasjer/rask),
  `refit_cost`, `command_refit`/`command_cancel_refit` (`CommandKind::Refit/CancelRefit`). Materialene bæres med
  `JobKind::Install` (varen Timber/Stone/Planks = ombygging; `is_refit_good`), `job_refit` under `WorkKind::Build`,
  `arrive_refit` (leverer til `*_delivered` og arbeider, stage 2), `finish_refit_work`, `release_refit`. Hendelse 62
  `Refitted`. Extension `get_refit_options/refit/cancel_refit`, bygg `refit/refit_need/refit_got/refit_progress`.
  GDScript: `refit_button` (MenuButton), `_fill_refit_menu`, `start_refit`, `refit_line`, `option_label`. Lagringsformat 47.
  M55: `settlement_holiday.cpp` – `holiday_day` (i `new_day` etter `weather_day`, når `SettlementParams::holidays`; av i
  `no_needs_params`/`uniform_needs`/`barn_params`), `holidays_on_` (`HolidayBit`), `holiday_today_` (slag + 1, `HolidayKind`),
  `holiday_mood_`/`holiday_mood_hold_`, `yule_ale_`/`yule_poor_`/`feast_year_` (lagres). Fridag: `choose_job` bruker
  `holiday_job` (fjøs, vedskjul, gravferd, ved); julemat × `yule_eat` i `hunger_rate`; partnervalg × `holiday_pair`. `MoodReason::Holiday` 18,
  hendelser 63 `HolidayStarted` (a = slag) og 64 `PoorHoliday` (i krøniken), `bonfire_spot()`. Extension: kalenderen `holiday`,
  `get_holidays()` (`on/today/mood/bonfire/…`), `set_holidays_on(bits)`. GDScript: klokka får «Yule – », `_holiday_checks` i tinget
  (`HOLIDAY_NAMES`/`set_holiday`), `buildings_layer._draw_yule_lights`/`_draw_bonfire`, `VillageBook.K_POOR_YULE`. Test: `tests/holiday_test.gd`. Lagringsformat 48.
  M56: `settlement_float.cpp` – `float_recv_` (avledet i `start`/`load` med `compute_float_receivers`: bredde først fra utløpene,
  -2 = ut av dalen), `floatable(tile)` (elv med `flow ≥ float_min_flow` og vei ut), `floating_` (`FloatGroup` {rute, antall, tap},
  lagres, hashes; telles i `goods_in_world(Timber)`), `float_season_` (`float_day` i `new_day` etter `fish_rack_day`; testene styrer
  den med `debug_set_float_season`, gjelder fra neste dag), `float_tick` (i `step` etter `fire_tick`), `boom_catching`. Typer har
  `floats` (tømmerhogst) og `boom` (`lense` nr. 45, `boom_ok`: fløtingsvann innen `boom_bank`); bygg har `float_logs` (lagres, hashes,
  `command_set_float`/`CommandKind::SetFloat`). `job_deliver` sender tømmer til elva via `job_drop_logs` (`JobKind::DropLogs`, sist);
  `job_boom` (lensearbeideren henter stokker på bakken). Hendelse 65 `FloatingDone` (a = kom fram, b = tapt). Extension:
  `set_float_logs`, `get_floating()` (Vector3i), `get_float_info()`, `debug_float_logs`, `debug_set_float_season`, `is_floatable`;
  bygg `float_logs/float_ok/boom`. GDScript: `float_button`, `_update_float_button`, `float_line`, `buildings_layer._draw_floating`/
  `_draw_boom`. Test: `tests/float_test.gd`. Lagringsformat 49.
  M57: `settlement_ice.cpp` – `ice_day` (i `new_day` rett etter `weather_day`): `cold_streak_`/`warm_streak_`, `ice_`, `ice_unsafe_`,
  `ice_days_`, `ice_warned_`, `ice_rng_` (`kIceSeq`; alt lagres og hashes). `apply_ice()` skriver `cost_` for islagt vann (`iced_water`:
  innsjø og elv med `flow ≤ ice_max_flow`) og myr og kjører `relabel_regions()` (som redder folk ved isgang); kostnadskartet lagres med
  isen, og `rebase_valley` legger isen på igjen. Bruk `tile_cost_now(i)` (tar med isen), aldri `tile_cost`, når en rute i `cost_` regnes om.
  `fishing_frozen` bruker `ice_`. Slede: `sled_on()`, `carry_of(g)` (bruk den, ikke
  `goods_[g].carry`, for tømmer/ved/stein som kan kjøres). `DeathCause::Drowned` 11, hendelser 66 `IceSafe`, 67 `IceBreaking` (a = dager).
  Testhjelpere `debug_set_ice(on, dager)`, `debug_set_snow`, `debug_region_at`. Extension: `get_weather()` har `ice/ice_unsafe/ice_days/sled`.
  GDScript: `weather_text` («safe ice»/«ice unsafe», «sled»), `_update_snow(cm, ice)`; `terrain.gdshader` har `ice`, `flow_map`,
  `ice_max_flow` (bare innsjø og elv med lav vannføring). Test: `tests/ice_test.gd`. Lagringsformat 50.
  M58 fase 0: `core/src/looks.cpp` – `Genome::looks` (to flyttall per anlegg i `PeopleData::looks`, fra `game/data/looks.json`),
  `look_rng_` (`kLookSeq`, lagres, hashes; endrer aldri annen tilfeldighet), `draw_looks`/`inherit_looks`/`look_value`,
  `fill_looks(fixed)` (start, innflytting; fast per person for eldre lagringer), `build_look(id, age)` (ren funksjon), `look_key`.
  Extension: `get_look(id)`, `get_look_at_age(id, age)` (`look`, `sex`, `age`, `region`, `key`), personen har `look_key`.
  Lagringsformat 51.
  M58 fase 1: `build_look` (alder < 0 = nå) har også `gaunt`/`cold`/`sick` i faste trinn, `mood` (neutral/glad/grim/weary/grief),
  `farmer`/`winter`/`wool`/`leather`; `look_key` tar med alt, så nye felt må inn der. `describe_look(id)` (engelsk: grunnsetning,
  to trekk mot bygdas snitt, slektslikhet). Extension: `get_look` har `mood` og `dress`, `describe_look`. Modellene:
  `tools/blender/build_portrait.py [-- navn …]` (hode, delene i `art/portrait/assets/`, skjegg, skaut, hatt og flettene i `BRAIDS`
  fra `tools/portrait/braid.py`: hårkappa fra ponytail01 + tre strenger, COLOR = (hårfeste, skygge, 1 på fletta)), teksturene
  `tools/portrait/textures.py <mpfb/data>` (nøytrale: 0,4 lineært = snittet, shaderen ganger med 2,5 × fargen). Nye deler må
  være merket CC0 i egen fil. `PortraitRig.wear()` velger hår og klær fra `rig.json` med fast hash av id; `cover` er planet et
  hodeplagg dekker (håret over kuttes, skallen trekkes inn; skautets tall står også i build_portrait.py); hår under lue/hatt og skaut velges
  fra `under_cap`/`under_skaut`. Skjegget og kransen til skallede menn (`fringe`, `SHELLS` i portrait_rig.gd) er hudbiter
  tegnet i `BEARD_LAYERS` lag. GDScript: `PortraitStage.render(person, størrelse)` (await), `PortraitCache.show_in(mål, egenskap,
  person, størrelse)` (kø, ett om gangen, ingenting headless), `PortraitPanel`, `valley_view.portraits/portrait_panel/
  portrait_text/show_portrait(id)`. SSS krever ugjennomsiktig bakgrunn. Prøvebenk: `tests/portrait_lab.gd -- --out=<mappe>
  [--only=beards]` og `tests/portrait_sheet.gd` (trenger vindu); test: `tests/portrait_test.gd` (headless, eller `-- --out=` for
  skjermbilder).
  M58 fase 2: `Person::marks` (`PersonMark`: 1 arr, 2 brann, 4 kopparr, 8 frost; lagres, hashes) settes med `mark(id, m)` (én gang,
  `LifeKind::Marked` 14) fra `avalanche`, `burn_down` (begge trekker fra `look_rng_`), `sickness_day` og `update_needs`. `weathered(id, alder)`
  regnes fra `PersonLog::done` (en ny JobKind regnes som utearbeid om den ikke listes der). Extension: `get_look` har `marks`
  (["scar", "burn", "pox", "frost"]), `debug_mark(id, biter)`, `take_events` har `people` (person-id-er). Merkene tegnes i `skin.gdshader`
  i UV. GDScript: `PortraitLive.follow(mål, person)` (`portrait_live`, oppå stillbildet), `PortraitRig.mood_weights/set_weight/breathe`,
  `PortraitCache.ask/draw_all` (det som er ute av syne, venter), `PortraitPanel.face_button`, `event_log` har `faces` (get_look da det
  hendte), `_fill_log`/`log_head`, `VillageBook`-kapitler har `faces` {linje: [id]}, `fill`, `to_html(bok, bilder)`,
  `export_book_with_pictures` (knappen; venter på bildene) og `export_book` (straks, testene). Kartfolk: `_figure_of(id)` → instansfargen
  (hår i rgb, hudtone i a) og barhodet; atlaset har radene 6–9 (voksne barhodet) og maska `people_mask.png` (rød hår, grønn hud), begge fra
  `build_people.py`. Lagringsformat 52.
  v0.93 niste: `Needs::packed` (tidligere fyllfeltet `reserved_`), `pack_meal(id, lager)` fra `finish_work` (Eat) når maten på lager
  er minst ett måltid per innbygger; `update_needs` spiser nista ved `pack_eat_at`. Nista er ført som spist når den pakkes.
  `SettlementParams::pack_meals`/`pack_meals_explorer`. Balansebot: `tests/balance_bot.gd -- --seed=42 --years=10 [--sites=] [--out=] [--debug=1]`.
  Lagringsformat 53.
  v0.94 kulde: `warmth_loss_per_day` (full kulde fra dag 180), `warm_threshold`/`time_to_warm(id, poll)` (som for sulten),
  `trip_too_cold(id)` etter `choose_job` i `update_idle` og før spiseturen i `job_needs` (slipper jobben, `job_warm_up`),
  `warm_house(x, y, eget)` (nærmeste fyrte hus, `house_warm(b)`); WarmUp slutter når *det* huset ikke er fyrt. `Mourn`
  avbrytes av `needs_urgent` (gående og ventende). Parametre `warm_far_margin`, `warm_trip`. `trees_in_reach(b)` → byggets
  `trees_left` (-1 = ikke hogst), «Trees in reach» og varselet i `warnings_text`. Testene `test_packed_food`, `test_cold_trip`.
  v0.95 skogen vokser igjen: `settlement_forest.cpp` – `Regrow` {rute, dag, slag, stage 0 stubbe/1 vokser, full størrelse} i
  `regrow_` (lagres, hashes), `add_stump` fra fellingen (Fell/Clear) i `finish_work`, `forest_day` i `new_day` etter `float_day`,
  `regrow_ok` (ledig skogrute), fast hash i stedet for RNG, `day_number()`. `young_` (avledet, `rebuild_young` ved start/lasting/
  `rebase_valley`): ungskog under `fell_min_size` – `job_woodcutter` og `trees_in_reach` hopper over den, rydding tar den. Bruk
  `young_tree(i)`, aldri størrelsen alene (små trær i urskogen kan felles). `seed_regrowth_from_valley` for lagringer før 54.
  `young_trees_in_reach(b)` → byggets `trees_young`; extension `get_object(i)` (valley_view tegner ungskogen i objektbildet).
  Koie: `house_warm(b)` er sann for ferdig hogst (`radius > 0`), og `warm_house(id, x, y, eget)` tar med personens egen hogst.
  Test `test_forest_regrowth`. Lagringsformat 54.
  v0.96 balansesjekk og lesbarhet: `history_` (`HistoryPoint`, lagres, hashes ikke) fra `history_day()` sist i `new_day`
  (hver 10. dag og dag 364, tynnes over `history_cap`); extension `get_history()` (kolonner). GDScript: `StatsGraph`
  (stats_graph.gd, `set_data(dager, serier)`), `stats_panel`/`show_stats` (T), `STATS_SERIES`, `stats_summary`;
  `season_warnings(dag, matdager, veddager)`, `winter_days_left`, `warning_targets` + `jump_to_warning()` (klikk på
  varsellinja); `resources_text` i grupper skilt med «|». `place_start_store` prøver først ruter med fare ≤
  `start_store_max_risk`. Balansesjekk: `balance_bot.gd -- --seeds=42,7,2026 --years=12 --check=1` (exit 1 når den
  ikke består; kravene `CHECK_*` øverst i skriptet, ca. 10 min). Lagringsformat 55.
  v0.97 statistikkvinduet: `HistoryPoint` er `day` + `v[HistStat]` (`hist_stat_name(i)` gir nøkkelen; nye tall legges
  ALLTID sist i `HistStat` og `kHistStatNames`, lagringen skriver antallet). `get_history()` gir én kolonne per nøkkel.
  GDScript: `StatsWindow` (stats_window.gd, `create(view)`, faner `TABS`, `graphs`/`bars`, `refresh(force)`, `show_tab`,
  `set_range`, `summary(h)`), `StatsGraph` (linjer, `shared`, NAN = hull, `range_of`/`axis`), `StatsBars` (stablede søyler
  per år, rader, `pyramid`). Lagringsformat 56. `save(55)` skriver det gamle formatet (bare for testen av lasting).
  v0.98: `job_chopper` henter stokker fra bakken (`chop_ground_reach`) når ingen lager har tømmer: `FetchTimber` med
  `building` = -1 og `amount` = ruta (reservert i `ground_reserved_`). Husk feltrekkefølgen i `Job{kind, target, building,
  dest_building, ticks_left, stage, amount}`. GDScript: `ground_logs_warning(timber_room)` i `warnings_text`.
  `relabel_regions` velger hjemmeområdet med `village_region(regs, allowed)` (ferdige hus og lagre, så ruteandel); extension
  `debug_region_at`, `get_home_region`. `reachable_after_thaw(x, y, w, h)` (områdene uten is, mellomlagret i `thaw_regions_`,
  nullstilt i `relabel_regions`/`new_day`) → `get_hazard` har `ice_only`, planlinja `ICE_ONLY_TEXT`.
  v0.99 statistikk per år: `HistStat` har fått `MadeGrain` … `MadeWool`, `Sold`, `Bought`, `Income`, `Spent` (alle fra
  `kHistFirstCumulative`: summer siden start, NAN i historikk fra eldre lagringer). `made(g)` = `produced_` − `bought_` − `shipped_in_`;
  `sold_`/`bought_`/`shipped_in_`, `trade_income_`/`trade_spent_` (lagres, hashes; `merchant_visit`, `deliver_horses`, `receive_ship`).
  Tynningen av `history_` beholder dag 364. Extension: `get_trade()` har `income`/`spent`, varene `sold_total/bought_total/made_total`.
  GDScript: fanene «Production» og «Trade» (`MADE_BARS`, `per_year(h, nøkkel, span)` = forskjellen mellom årsskiftene),
  `StatsBars.all_zero()`/`empty_text`, `export_csv()`/`csv_text(h)` (`user://statistikk/`, testene `user://test_statistikk/`). Lagringsformat 57.
  M59: `settlement_ending.cpp` – `EndMode` (Endless/Goals/Line/Years), `EndState` (None/Extinct/Abandoned/GoalsDone/LineEnded/
  YearsDone), `ending_state()` (None etter `keep_playing()` for samme slutt: `ending_ack_`), `founder_count_` (grunnleggerne = id under
  dette; eldre lagringer: til det første barnet født i dalen), `founder_line_alive()`, `generations_ever()`, `peak_alive_`, `legacy()`.
  Katastrofen: `SettlementParams::disaster` (scenariet `"disaster": true`), `plan_disaster()` i `start` fra `disaster_rng_` (`kDisasterSeq`),
  `disaster_day()` først i `new_day`, `strike_disaster()` → `DisasterKind` Plague (`plague_now()` i `sickness_day`), Flood (`great_flood`/
  `great_flood_zone`: bredde først fra store elver/innsjøer/hav, vannstand + `great_flood_rise`), Slide (`great_slide`/`great_slide_zone`:
  skredfare og bratte lier nær bygda, løper nedover), Famine (`famine_left_` i `year_day`, `famine_now()` i `year_yield`), Fire (`ignite`).
  Flom/ras som ikke treffer et bygg (`buildings_in_zone`), blir det andre eller farsott. Hendelse 68 `Disaster` (a = slag, krøniken, vernet),
  `GoalKind::Survived` (`"survived"`, target = dager). Alt lagres (format 58) og hashes (rng bare når planlagt; `peak_alive_` ikke).
  Testhjelpere `debug_disaster(kind, tick)`, `debug_disaster_planned()`. Extension: `data["ending"]`, `get_ending()` ({mode, state} som
  tekst), `set_ending_mode`, `keep_playing`, `get_legacy`, `get_disaster` ({} før den kom). GDScript: `EndingWindow` (er `UI/GameOver`;
  `open(state)`, `fact_rows`, `highlights_text`, `first_and_last`), `valley_view.ending`/`show_ending`/`_check_ending`/`_ending_seen`,
  pauseknappen `EndHere`, `main_menu.ending_pick`/`chosen_ending()`/`ENDINGS`, `map_view.ending`, scenariet `morke_tider`, `VillageBook.K_DISASTER`.
  M60–M61: `settlement_roads.cpp` – `track_` (0/1 tråkk/2 sti/3 vei, `kTrackRoad`), slitasjen (`tread_wear`, `wear_decay`), kostnaden glir
  fra × 1 til × 0,7 (`SettlementParams::tracks`, av i tidsfølsomme tester). Bruk alltid `tile_cost_now(i)`. `road_route` (A*, `road_max`,
  endene flyttes høyst `road_snap` ruter fra bygg), `command_build_road/remove_road`, `road_plan()`, `JobKind::BuildRoad` under
  `WorkKind::Build`. Kjøretøy: `Job::vehicle` (1 kløv, 2 vogn), `haul_for`, `horses_free`, `vehicles_in_use`, `cart_reach`. `Good::Cart`/
  `PackSaddle` (`vogn`/`klovsal`, `kGoodCount` 27); typene `vognmaker` nr. 46 og `salmaker` nr. 47 stopper ved én per hest.
  M62: `towns.cpp` – `World::towns/roads/lanes` fra egen generator, `town_links` → `Valley::links` (`TownLink`), `Valley::road`.
  `settlement_market.cpp` – `JobKind::Market`, `trade_partner(sjø)`, `market_exit_tile`, `market_road`, `market_capacity`, `market_days`,
  `town_services`. Hendelser 69 `RoadDone`, 70 `MarketTrip` (bare den første av hvert slag i krøniken); `MoodReason::News` 19. Extension:
  `SotsWorld.get_towns/get_roads/get_sea_lanes/town_at`, `SotsValley.get_road_image`, `SotsSettlement.get_track_image/take_track_changes/
  get_track/get_road_route/get_road_work/build_road/remove_road/get_road_plan/get_vehicles/get_market_exit/set_trade_partner/debug_set_track`,
  `get_trade()` har `partners`, `land_post`, `trip_*`. GDScript: `view.road_tool` (`RoadTool`: `begin("road"/"remove")`, `press`, `release`,
  `cancel`), byggeknapper med meta `tool` har ikke `type_id`, `set_track_image`/`_apply_track_changes` → `track_map` i `terrain.gdshader`,
  `_draw_team` (hest og vogn), `BuildingsLayer.GOOD_ITEMS`/`item_of_good` (`Item.CART/PACK_SADDLE`, kolonne 29–30), `TradeWindow.partner_rows`/
  `choose_partner`, `map_view.town_panel`/`show_town`/`town_at_point`. Tettstedets dal kan ikke bosettes. Lagringsformat 59.
  M63: `place_villages(world, n)` (towns.cpp, egen sekvens `kVillageSeq`) legger bygdene SIST i `World::towns` med `kTownSettlement` – indeksen er
  id-en (`TownLink::town`). `settlement_steward.cpp`: `steward_` (`StewardMode` Off/Player/Village), `steward_day` i `new_day` → `steward_plan` hver
  `steward_every`-te dag, bare med vanlige kommandoer og uten RNG. `steward_site` krever `steward_reach` (`can_place` godtar tomter i andre områder!),
  og tomter som ikke kan nås, rives. `market_state()` (stock/demand/wants/makes), `set_village_market`, `take_village_deals`, `village_trade`; bruk alltid
  `link_open/link_wants/link_makes`, aldri `l.info.wants/makes`. `long_detour`/`skip_detour` (tømmer over elva) og `trip_too_hungry` (turer over
  `trip_food_min` ruter; `job_eat` med `Job::amount` = måltider å pakke). Lagringens `g_file_*` er `thread_local`: bygder lagres og lastes i tråder.
  Extension: `SotsWorld.generate` med `options["villages"]`, `place_villages`; `SotsSettlement.found_village/set_steward/get_steward/
  get_village_summary/set_village_market/take_village_deals/village_trade`. GDScript: `OtherVillages` (other_villages.gd, `map_view.others`:
  `villages` {town, cell, name, valley, settlement}, `found`, `step` (WorkerThreadPool), `exchange` hver 660. tick, `saves`/`load_saves` – i lagringens
  `villages` med nøkkelen `town`), `map_view.visit_village(town)`, `_found_others`; dalvisning på besøk har `foreign` = bygdas navn (`visit(s, navn)`):
  `is_village(v)` er usann for den, og `save_now` går til `foreign_save`. Menyen: `villages_pick`. Tester uten `options["villages"]` har ingen bygder. Lagringsformat 60.
  M64: `scripts/guide.gd` (`Guide`, `valley_view.guide`): `STEPS` (id, tittel, tekst, bygg for «Show me»), `done(id, state())` og `progress` er rene
  funksjoner av bygdas tilstand; råd i `_new_tip` vises én gang. `Guide.enabled()/set_enabled()` ligger i `user://innstillinger.cfg` (testene egen fil,
  av som standard der). `refresh()` kalles fra `valley_view._process`. Nytt steg: legg det i `STEPS` og i `done` (ukjent id regnes som gjort).
  M65: `Good::HorseRake`/`Plough`/`Thresher`/`HandTools`/`Horseshoes` (`hesterive`/`stalplog`/`treskeverk`/`redskap`/`hestesko`, `kGoodCount` 32 =
  taket for bitsettene wants/makes; flere varer krever uint64_t). `kShopGoods` (goods.hpp) = det bare kjøpmannen har. Typen `smie` er nå et `mill` med to
  produkter (JSON `"mill_out2"` → `mill_two`): bruk alltid `b.mill_out_good`, aldri `t.mill_out`, for varen i et byggs stakk; `smith_wants(g)` styrer valget.
  `fine_tools_` (lagres, hashes) → `tool_fine_every`; `shoe_day`, `horses_shod()` i `horse_bonus()`; `implements_in_use(g, høyst)` (én hest hver) for
  `mowers/rakes/ploughs_in_use`, `threshing()`; `grass_carry()` for bæring til hesja. Extension: varene i `get_trade` har `shop`, oversikten
  `rakes/ploughs/thresher/shod/fine_tools`. GDScript: `TradeWindow.SHOP_EFFECTS`/`_make_shop_row`/`order(k, n)`, `InfoText.equipment_text`. Lagringsformat 61.
  v1.05: `feasible(id, funnet)` rundt alle jobbvalg i `try_work`/`choose_job`: en tur som er umulig selv for den som er varm og mett, slippes og neste
  jobb prøves (nye jobber i `try_work` skal ha `ok(...)` rundt seg). `check_path` (i `process_paths`) prøver turen mot den virkelige veien
  (`TripCheck` Ok/Prepare/Never); `Agent::detour` (lagres, hashes, 1 etter Eat/WarmUp) → `far_tiles_per_day(id)`: bruk den, ikke
  `eat_far_tiles_per_day`, for hjemveien. Savnet: `CorpseState::Missing` (`far_from_farm` = `missing_dist` 40 fra alle bygg, ingen innen `missing_witness`),
  `missing(person)`, `remains_tick()` gir finneren en `Bury` med `amount` = 1 (følget kalles først ved graven), hendelse 71 `RemainsFound` (i krøniken).
  Extension: personen og `get_roster` har `missing`, `get_corpses` har `missing`, oversikten `missing`. Styreren: `steward_partner` (annen bygd når minst
  `market_min_goods` varer passer og det er `steward_village_days` siden sist, ellers `trade_partner(sjø, true)` = det faste stedet, som også veien går mot),
  ledige hus (`steward_spare_houses`, tak etter `steward_max_people`). Handelsbua trenger ikke bord. En handelstur som ikke finner vei til dalkanten,
  gjøres opp i `job_failed`. Langtidssjekk: `village_check.gd -- --seeds=42 --years=35 --stats=1`. Lagringsformat 62.
  v1.06: `settlement_orders.cpp` – `orders_` (`TownOrder`; `due` = dagnummer, før svaret så lenge tilbudet står), `order_rng_` (`kOrderSeq`),
  `order_day` → `offer_order()` (krever `made(g) > 0`, handelsbu og trinn 1; aldri når `steward_ == kStewardVillage`), `command_answer_order`,
  `deliver_orders` først i `sell_surplus`, `order_waiting` i `market_wanted`. `rank_` (`SettlementRank`, synker aldri), `rank_needs(rank)`,
  `rank_day`; `BuildingType::min_rank` i `type_available`, `inn` (typen `gjestgiveri` nr. 48) → `inn_day`, `fair_day`. Alt lagres og hashes.
  Hendelser 72 OrderOffered, 73 OrderDone, 74 OrderFailed, 75 RankReached, 76 FairHeld (73, 75 og 76 i krøniken). Extension: `answer_order`,
  `get_rank()`, `get_trade()` har `orders`, `debug_offer_order`, `debug_set_rank`, `debug_set_money`. GDScript: `TradeWindow.order_text`/`order_box`,
  `GoalsWindow.stage_text`/`RANK_GIVES`, `MapLife` (map_life.gd, `view.map_life`: `teams`, `smithies`, `ship_at`; jobbtallene er JobKind),
  `ResourceBar` (resource_bar.gd, `view.resource_bar`, `ENTRIES`, valget i `user://innstillinger.cfg`). `UI/Resources` er skjult, men teksten
  settes fortsatt (testene leser den). Nye varer legges til i `ResourceBar.ENTRIES`. Lagringsformat 63.
  v1.07: `BuildingType::quay` (typen `kai` nr. 49, også `bridge`: ferdig kai er gåbar, `relabel_regions`). `quay_side(x, y, w, h, self)` gir retningen ut
  (0 øst, 1 vest, 2 sør, 3 nord) eller 10–13 = grunnen til nei (også fra `bridge_problem`), `quay()`, `berth(b)`. Bruk `ship_every()`/`ship_capacity()`,
  aldri `p_.trade_every_days`/`p_.trade_capacity`, for skipet. Extension: bygg `quay/berth/berth_out`, `get_trade()` `every_days/quay`. GDScript:
  `MapLife.merchant_way/merchant_at`, `BuildingsLayer._draw_quay`. Lagringsformatet er uendret (63).
  v1.08: `DeathSpirits` (death_spirits.gd, `view.death_spirits`: `on_death(person, tick)` fra `_collect_events`, `may_move()`, `follow()`/`set_follow`
  i `user://innstillinger.cfg`), `spirit.gdshader` (`t` 0–1). Ikke for savnede eller bygder i bakgrunnen (`_in_background`).
  SPEK-M72 fase 0: `Person::uid/kin/came_from/moved_to/line_place` (fylles av `carry_kin` i `send_settlers`), `place_` (`set_place`, y × verdensbredde + x,
  settes i `valley_view._begin` og `OtherVillages`), `kin_id(id)`, `lineage(id)`; bruk alltid `Settlement::close_kin`, aldri indeksene alene. `kShipGoods` skal ha
  all mat (`test_ship_food`). Trassig: `heeds_high(id)` og ingen `sad_skip`. Lagringsformat 64.
  M73 fase 0: `swe_` (snøens vann i mm, lagres, hashes) ved siden av `snow_cm_`; `precip_mm()` (fast hash per dag, ingen RNG), `snow_day(mm)`
  (snøfall, regn, smelting, setning), `new_snow_cm()`. Extension: `get_weather()` har `precip_mm`, `new_snow_cm`. Lagringsformat 65. Sammendrag av styrersjekken: `python tools/balance_sum.py <logger>`.
  M73 fase A: `settlement_cargo.cpp` – `Building::cargo_in/cargo_out` (kommet / skal ut; lagres, hashes) ved bygg med `trade`, `quay` eller `boat`
  (`cargo_site`), utenfor `stock`: `stock_in_stores`/`take_from_stores` ser dem ikke, `goods_in_world` gjør. Plass i `load_of(g)`
  (`GoodType::load`, ellers `weight`), `cargo_room`. `cargo_place(sjø)` = byggene på handelsstedet. `JobKind::CargoIn/CargoOut` (36–37),
  `cargo_due()` flytter dem fra `Haul` til `Supply`. All handel går gjennom `Hold` (lasten ved bua, eller `Trip::load` på reisen):
  `hold_free/hold_sell/hold_land` – bruk aldri `take_from_stores`/`store_direct` til handel. `trips_`, `dropped_` (lass på bakken).
  «Har bygda nok av varen?» = `stock_in_stores` + `goods_coming(g)`; «hva har den til overs?» = + `cargo_out_total(g)`. Hendelse 77 `CargoLanded`.
  Tester: `debug_add_cargo(bygg, vare, n, ut)`. Extension: bygg `cargo_in/cargo_out/cargo_room/cargo_free`; `InfoText.cargo_lines`. Lagringsformat 66.
  M73 fase B: `settlement_freight.cpp` – `GoodType::freight` (`Freight` Hand/Pack/Cart/Roll/Walk, JSON `"freight"`) og `load`. `is_heavy(g)`,
  `heavy_haul(g, a, b)` (redskap mellom to fotavtrykk, carry 0 = går ikke), `heavy_store`, `heavy_missing(g, lenke, sjø)` → `HeavyMissing`-biter
  (0 = kan kjøpes og hentes hjem). Vei teller når den er innen `heavy_reach` 15 av begge fotavtrykk (`share_road`). Plassen på en reise er
  `Space` (`team_space`, `ship_space`) med `fits`/`fill` – aldri et enkelt antall. `sled_on()` = 20–175 cm snø og en hest; `horse_speed()` ganges
  inn i `move` når `job.vehicle` er satt; `deep_snow_day()` setter igjen lasset (`Dropped`) ved 2 m. Hendelse 78 `HeavyWaiting` (a = vare, b = biter).
  Kjøretøy 3 slede, 4 leid hest. Extension: varene i `get_trade` har `load/heavy/missing_sea/missing_land`, `get_heavy_reason(biter)`,
  `get_dropped()`, `trip_sleds/trip_leads`, været `horse_speed`, `debug_add_cargo`. Lagringsformat 67.
  M73 fase C: `settlement_roadout.cpp` – `RoadOut road_out_` (`cells` = rutene som gjenstår), `JobKind::RoadOut` (38), `command_road_out(sted, lag, ruter)`/
  `command_stop_road_out`, `road_out_wait()` (biter: stanset, vinter, mat, tømmer), `take_built_road()`, `wants_road_out()` (styreren). Bruk alltid
  `links_`/`town_links()` (endres med `set_links`), aldri `v_->links`. `World::built`, `road_gap(w, cx, cy, sted)`, `add_road(w, ruter)`; dalene lages bare av
  `World::roads`. Hendelse 79 `RoadOutDone` (i krøniken). `job_road(id, next)`: langt ute tas neste rute med en gang. Extension: `SotsWorld.road_gap/add_road/
  get_built_roads/set_built_roads`, `SotsSettlement.update_links/order_road_out/stop_road_out/take_built_road/wants_road_out/get_road_out`. GDScript:
  `RoadsOut` (roads_out.gd, `update(world, sites)` hver dag fra `map_view._update_roads`), `built_roads` i hodet på lagringsfila. Lagringsformat 68.
  M73 fase D: `settlement_drover.cpp` – `animal_orders_`/`animals_due_`/`drove_` (`Drove`: fjøs, sti, framdrift), `ordered_animals(b)`, `ordered_grain()`,
  `drover_days_left()` (-1 = ikke bestilt), `drover_tile()`; kornet betales i `deliver_drove` (hendelse 80 `AnimalsCame`, b < 0 = tatt med igjen).
  `buy_cow` gir altså ikke dyret straks: tester kaller `debug_set_drover_days(0)` først. Skip mellom bygdene: `plan_ship(from, to, …)` `ship_plan_days` (8)
  før avgang → `ships_` (`ShipPlan`), folk bærer til `ship_site()`, `ship_between(from, to)` tar det som ligger der. Datterbygd: `daughter_room`,
  `take_daughter_goods(folk, voksne, by_sea, road)`. Styreren har egen plan under `steward_small` (16) folk. Extension: `found_daughter(…, by_sea)`,
  `plan_ship`, `get_ship_plan_days`, `get_drover()`, bygg `ordered`. Lagringsformat 69.
  M73 fase E: `road_break(sjø, biter)` (enden av veien eller lageret den mangler til), `near_roads()` (lagre, hus, buer og kaier innen `heavy_reach`),
  `heavy_waiting(b)`; extension `get_road_break`, `get_near_roads`, bygg `cargo_missing`. GDScript: `TradeWindow.checklist/freight_text/break_of`
  (statiske), `show_break(k)`, `view.road_gap` (Callable fra kartvisningen), signalet `town_requested(town)`, `RoadTool.near`,
  `BuildingsLayer._draw_cargo` (`GOOD_KEYS` = kGoodKeys: nye varer legges til her også), `InfoText.cargo_wait_text`, `Guide.heavy_gap`.
  Setter du `camera.zoom` i kode, kall `view._update_object_detail()` etterpå, ellers tegnes trærne som firkanter. Lagringsformat 69.
  M72: `settlement_kin.cpp` – «sted» = kontinentruta (`place_`). `mingle(parties)` (fri funksjon, `struct Mingler`) er det ENESTE stedet noe går fra en bygd til en annen;
  kjøres på hovedtråden hver tiende dag fra `OtherVillages.exchange(…, meet, homes)` (handel → mingle → varene fordeles), sorteres etter sted. `take_out(ids, sted)` → `MovingGroup`
  → `take_in(gruppe, hus, rute)` (alder, slekts-id, historie og ferdigheter følger med; klokkene regnes om). `depart` → `JobKind::Depart` (39) til dalkanten → `Convoy` (på reise, hører
  til bygda de forlot; tell den med når folk eller varer summeres). `can_move`, `Person::promised_to`, `Household::leaving`. Hjelp: `help_need/surplus/amount/problem`, `HelpPromise` →
  `JobKind::Aid` (40, `job_aid` først i `Supply`), `gift_in`. `neighbours_` (sted → `Neighbour`: `goodwill` = slik vi ser dem, `theirs` = slik de ser oss). Spilleren: `asks_`,
  `command_answer_ask`, `command_ask_help`. Hendelser 81–89 (stedsnavn med `place_name(sted)` i extension). Kjernetestene alene: `sots_sim_tests kin`. Extension: `SotsSettlement.mingle(parties)` (statisk),
  `get_neighbours/get_asks/answer_ask/ask_help/get_help_need/count_from/change_goodwill`, `debug_ask`, `debug_move_to`, personen `came_from/came_year/moved_to`. GDScript: `TradeWindow.ask_text/ask_box`,
  `map_view._homes()/ask_button`, `OtherVillages.tally` (statistikk), styrersjekken `--player=1`. Lagringsformat 70.
  M74: `settlement_soil.cpp` – `Building::soil/crop/crop_plan/crop_last/crop_years/crop_year/harvested/stack_good` (`CropKind`: Grain, Potato, Flax, Fallow, og bare som valg:
  Rotate, Own = det byggtypen gir). Bruk alltid `crop_type_of(b)`, aldri `types_[b.type]`, om dager, tid, avling og vare for det som vokser, og `b.stack_good` for varen i stakken
  (kan være fjorårets). `soil_year(b)` på dag 0 (før gjødslinga nullstilles), `crop_day()` hver dag fra såtida, `set_crop` (`CommandKind::SetCrop`; urørt åker: straks, ellers neste vår),
  `soil_factor(b)` i høstingen, `crop_ok(b, crop)` (rekker sommeren?). Rotate: høyst en tredel brakk og høyst halvparten av samme matvekst. Styreren setter Rotate på åkrer uten valg.
  Hendelse 90 `SoilTired`. Kjernetestene alene: `sots_sim_tests soil`. Extension: `set_crop(id, "grain"/"potatoes"/"flax"/"fallow"/"rotate")`, `get_soil_image(lo, hi)`, `debug_set_soil`,
  bygg `soil/soil_yield/crop/crop_plan/crop_last/crop_years/crop_options/stack_good` (`field_crop` er det som vokser nå). GDScript: `crop_pick`, `set_crop`, `InfoText.soil_lines`,
  overlegget «Soil (fields)» (laget "soil", tegnes i `_update_overlay`, ikke fra dalen). Lagringsformat 71.
  M75: `settlement_bonds.cpp` – `Person::bonds` (`Bond` {other, value, cause}, høyst `kBondMax` 6, alltid samme verdi hos begge): endre bare med `bond_add`/`bond_drop`, aldri direkte.
  `bond_day` hver tiende dag (arbeidskamerater, hvert tredje steg nabohus innen `bond_reach` + `quarrel`, så `bond_fade`), `bond_rng_` (`kBondSeq`). Kroker: `bonds_heir`, `bonds_fire_out/spread`,
  `bonds_funeral`, `bonds_yule`, `bonds_forget` (i `remove_person`; den døde beholder sine til `mourning_relation`), `remap_bonds` ved flytting. `life_about_person(kind)`: nye `LifeKind` der a er en
  person, skal inn der. Hendelser 91/92, `LifeKind` 17/18, `MoodReason` 20/21. **Humør:** `mood_day` bruker nå `mood_parts(id, mood_context())`, så en ny humørgrunn trenger bare å stå i
  `mood_parts`. Kjernetestene alene: `sots_sim_tests bonds`. Extension: personen `friends/foes` ({id, name, value, why}), `debug_bond(a, b, delta, cause)`, `debug_reconcile`. GDScript:
  `InfoText.bonds_text`, `VillageBook.K_QUARREL/K_RECONCILED`. Versjonen på startsiden er `Version` i main_menu.tscn (nede til venstre). Lagringsformat 72.
  M76: `settlement_cases.cpp` – `CaseKind` 1–8 (`case_id(kind)` = nøkkelen i `game/data/cases.json`, som bare har tekstene). `case_day` i `new_day`: dag 160 (`raise_case`, etter
  `case_possible(kind, a, b)` og `case_raised_`, `case_rest_years`), dag 170 `decide_case`. Virkningene spørres med `case_on(kind, choice)` (gjelder til `case_until_`). Stemmene:
  `case_votes_a(h)`. Ny sak: slaget, `case_id`, `case_possible`, `case_votes_a`, virkningen og teksten. `kStewardVillage` får ingen (`debug_cases_in_villages` slår dem på,
  `village_check.gd -- --cases=1`). Lovene: bruk `has_policy(p)`, aldri `policy() == p` (`policy2_` er lov to, med tingstue). `loans_` (`GrainLoan`) går gjennom `mingle`. Hendelser 93/94,
  `MoodReason::Case` 22, `BondCause` 7. Kjernetestene alene: `sots_sim_tests cases`. Extension: `get_case/get_case_effects/get_loans/decide_case/case_id`, `debug_raise_case(kind, a, b)`,
  `debug_decide_case`, `get_politics` har `policy2/support2/hall`. GDScript: `TingWindow.case_def/case_words/effects_text`, `decide(valg)`. Lagringsformat 73.
  M77: kjernen i `settlement_ending.cpp` – `family_line(sted)`/`family_alive`/`family_head` (slekta fra stedet, arves gjennom mor og far; `founder_line()` er bygdas egne grunnleggere),
  `begin_chapter(family, mode, from, navn)` (styrer av, `chapter_from_`, nye mål; det som var nådd, gir ikke poeng) og `hand_over(to, navn)`. Bruk `chapter_years()`, aldri `tick_ / kTicksPerYear`, for
  mål og slutter. `mark_line` når folk flytter. `pick_settlers/send_settlers(min, keep, family)`. `add_village(World&, x, y, navn)` legger den forlatte bygda SIST i `towns` (samme rute = samme nummer);
  `SotsWorld.add_village/get_extra_towns/set_extra_towns`. Hendelse 95 `HandedOver` (b = 0 dro, 1 kom). Kjernetestene alene: `sots_sim_tests family`. GDScript: `FamilyStory` (family_story.gd, `map_view.family`:
  `line`, `home`, `chapters`, `lines(now)`), `map_view.main_village/family_line/family_options/carry_on/_new_chapter/_settle_family`, `family_leaving` (leter etter en ny dal), `OtherVillages.adopt`,
  `view.family_host` (kartvisningen, null i tester uten kart), `view.take_over/family_may_leave`. Hodet på lagringsfila har `family` og `extra_towns`. Lagringsformat 74.
  Rapporter fra spilleren (v1.09.1): Ctrl+B, `scripts/bug_report.gd` (autoload, `get_node("/root/BugReport")`; `open/close/save_report`, `facts()`) pauser treet og skriver
  `user://reports/<tid>_<bug|idea>/` (`report.txt`, `screen.png`, `village.sots`) = `%APPDATA%\Godot\app_userdata\Song Of The Soil\reports\`. **Se der når Trygve ber deg rette
  det som er rapportert**; `village.sots` er en vanlig lagring. Dalvisningene er i gruppa `valley_views`. Versjonen står i project.godot (`config/version`): øk den ved hver utgave.
  Alle tester: `sh tools/test_all.sh [--quick] [--no-build]` (kjernen, 38 Godot-tester, balansesjekken; exit 1 ved feil).
  GitHub: `core.yml` (kjernen på Linux og Windows) og `game.yml` (Godot-testene på Linux ved push til main, balansen om natta). Se etter push: `gh run list`.
  v1.14.1: `firewood_days` = dager til det første bebodde huset går tomt (`firewood_days_now`), aldri snittet. Dalens sjekksum gjelder bare MinGW.
  v1.14.2: `apply_commands()` (extension `flush_commands()`, kalles fra `valley_view.advance` når ingen tick går) utfører ordrene på pause. `survey()`/`survey_at(x, y)` på et eget
  `Settlement` gir plassen `start` ville valgt for lageret (`valley_view.begin_settle/update_settle/settle_rect`). `kPlaceJoin`/`kPlaceSeparate` sendes med valgene i `place_building`;
  `extension_target(…, big)` – uten `big` slås en åker sammen bare når den ikke blir større enn standardbredden + `field_join_extra`. `tile_problem(type, x, y)` (`TileProblem`).
  GDScript: `planner.snap_start/snap_end/loose_ends/_usable_part/set_plan_join/join_check`, `view.notice(tekst)`, `buildings_layer.shelters` (takene over lagrene, over folk).
  Nye saker på tinget trenger `question` og `done` i cases.json. Kjernetestene alene: `sots_sim_tests reports`.
  M78: `MessageHelp` (message_help.gd): forklaringen til en melding etter `kind` i `data/messages.json` (`means`, `do`, `open`, `build`, `cat`, `tone`, `variants` etter `a`, for dødsfall `b`).
  **Ny hendelse trenger en rad der** (testen sjekker 0–95: øk `LAST_KIND`), og gjelder den et bygg: `event_building` i settlement_events.cpp (gir `building`/`pos`). Saker på tinget trenger også `about` og `tip`.
  `view.event_log` er meldingene ({date, text, faces, kind, a, b, tick, …}), `saved_log()`/`restore_log(arr)` (tom = fra krøniken), lagret som fjerde verdi i fila (`log`). `news_box` = meldingene øverst;
  `warnings_text()` har bare varsler og `notice`. `Advice` (advice.gd): `state(view)` → `list(st)` ren funksjon ({id, level, title, why, do, build, open, pos, building}); nye råd legges inn der.
  `view.look_at_place(pos, bygg)`, `build_from_advice(type)`, `open_window(nøkkel)`.
  Balansebot: `--save=<mappe>` (lagring per bygd, `<seed>_<sted>.bin`), `--trace=<år>` (tall hver 20. dag), `--campstore=1`.
  Overlegg: `[navn, lag, lo, hi, stil]` i `OVERLAYS` (kart og dal); stilen er en skala i `overlay_style.gd` (`SCALES`) eller
  `kat:<nøkkel>` (`CATEGORY_COLORS`, navnene fra `overlay_names(o)`). `OverlayStyle.material(o, navn)` og `fill_legend(legend, o, navn)`.
  Kodelag må ha `hi` = antall kategorier − 1.
  Lagring: bruk alltid `SaveGame.dir()` (ikke `DIR`) for mappa. Testskript (`--script`, `SaveGame.testing()`) lagrer i
  `user://test_saves/`, og `real_path` flytter stier i `user://saves/` dit – en test skrev en gang over spillerens
  autolagring. `SaveGame.new_path(navn)`, `SaveGame.remove(path)`; `valley_view.save_name` (navnefeltet i pausemenyen).
  Spillbarhet: `check_valley(v, x, y)` (`ValleyCheck`/`ValleyCheckParams`, valley.hpp) – testen `test_start_valleys` lager
  alle startdalene for tre seeds (ca. 1 min). Extension `SotsValley.get_check()`; GDScript `valley_view.check_text`.
  Grunnformer: `GenParams::shape_defs`/`feature_defs` (null = innebygde), `shape_problem(def)`; extension leser
  `res://data/shapes.json` én gang (`shape_data()`, faller tilbake på innebygde med advarsel), `shapes_from_json()`.
  Rekkefølgen og antallet grunnformer er en del av seed-kontrakten (trekket velger indeks).
  Bakgrunn: `scripts/bg_task.gd` (`BG_TASK.run(host, callable, tekst)` → await, tråd + ventevindu). `map_view` har
  `_valley_cache`/`_valley(x, y)`/`prepare_valleys(cells)` og `open_cell_bg`/`open_saved_bg`/`open_neighbour_bg` (UI-veiene;
  `busy` stenger klikk); de synkrone `open_cell`/`open_saved`/`open_neighbour` brukes av testene. Hovedmenyen: `make_preview_bg`.
  Tester som trykker på knapper eller klikker på kartet, må vente (`_idle(map)`: til `busy` er false).
  Gammel dal (feilliste): lagringen har `objects_`/`cost_`, men dalen lages på nytt. Format 33 lagrer `valley_fingerprint(v)`;
  avviker den (eller, i eldre lagringer, står trær i vann), kjører `load` `rebase_valley()` (trær og veikart på nytt fra dalen,
  ryddet under bygg). Extension `was_rebased()`. Endrer du dalgeneratoren, blir eldre bygder lagt om slik ved lasting.
  Tegnerekkefølge i dalen: terreng, bygg, dyr, folk, bæring, trær, overlegg, markører; været (`buildings_layer._veil`, z 1) øverst.
  Livshistorie: `PersonLog` per person (`logs_`, lagres, hashes ikke): `done[JobKind]` (telles i `finish_work`), `carried[Good]`
  (`count_carry` etter hvert tick), `build_ticks`, `walked`, `events` (`LifeKind`, legges inn med `life(id, kind, a)`). Ny
  JobKind krever et navn i `kWork` i `get_life` (static_assert). GDScript: `show_life`, `show_graves`, `life_text`. Format 25.
  Vinduer (v0.45): bruk variablene i `valley_view` (`building_text`, `building_title`, `person_text`, `person_title`,
  `build_menu`, `build_bar`, `demolish_button`, `workers_row`, `windows_row`), ikke nodestier, i skript og tester.
  Byggvinduet: `UI/Building/VBox/{Header,Body/Inset/Text,Actions}`; knappene i `Actions` har fast plass. Byggeknapper
  har meta `type_id`/`category` (`BUILD_CATEGORIES`, `BUILD_HELP`); `show_build_category(k)`. Venstre vinduer dokkes med
  `_dock_left` og lukker hverandre (`_side_opened`). «Riv» går via `_ask_demolish` (dialog) → `_on_demolish`.
  Oppdeling (des. 2026): `valley_view.gd` har `class_name ValleyView`. Det M-punktene over kaller `valley_view.x`, ligger nå slik:
  byggelinja, plasseringen og planen i `view.planner` (`BuildPlanner`: `begin_placement`, `cancel_placement`, `place_at`,
  `open_plan`, `confirm_plan`, `set_plan_option`, `plan_checks`, `walls`, `add_wall`, `_begin_mark`/`_end_mark`, `types`,
  `show_build_category`; input via `mouse_button`/`mouse_moved`/`key`/`escape`/`process`); valgbitene `OPT_*`, `PLAN_OPTIONS`,
  `UPGRADE_TIPS`, `BUILD_CATEGORIES`, `BUILD_HELP`, `option_label` i `BuildCatalog`; rene tekstfunksjoner (`home_lines`,
  `mill_lines`, `weather_text`, `season_warnings`, `refit_line`, `GOOD_NAMES`, `ANIMAL_*`, `SKILL_NAMES` …) i `InfoText`.
  Vinduene er `SideWindow`-er med `create(view)`, `set_open(on)` og `refresh()`: `log_panel` (`log_text`, `rows`),
  `life_panel` (`show_life`, `show_graves`, `life_text`), `priority_panel` (`buttons`, `set_work_priority`), `trade_panel`
  (`rows`, `set_trade`, `set_horse_order`, `TradeWindow.head_text`), `ting_panel` (`policy_buttons`, `holiday_checks`,
  `heir_button`, `set_policy`, `TingWindow.ting_text`), `goals_panel` (`text`), `book_panel` (`book`, `tabs`, `export_book`).
  `view.show_log/show_trade/show_ting/show_goals/show_priorities/show_book(on)` finnes fortsatt (tastene og testene).
  Nye vinduer: lag en `SideWindow` i `scripts/windows/` og legg den til i `_make_windows`. `view.x` i en skriptklasse
  sjekkes ikke av Godot ved kompilering – stavefeil viser seg først når koden kjøres.
- Engelsk spilltekst (v0.75): kalenderen gir `season` "spring/summer/autumn/winter", året `kind` "good year/normal year/
  bad year", personen `sex` "man/woman", `class` "farmer/cottar", `state` "idle/…", dødsårsaker "hunger/cold/…"; regionene
  heter Fjordland/Lowlands/North Coast (også nøklene i genes.json `region_freq`). Grunnformer og spesialformer beholder
  norske nøkler (seed-kontrakt og lagringer) og vises med `Words.shape()`/`Words.features()`. Bygg-, vare- og byggevalgnavn
  kommer fra JSON.
- Hovedmenyen (v0.74): `main_menu.tscn` har `TitleArt` (`title_art.gd`) bak menyen; knappene ligger fortsatt i
  `Center/VBox/{New,Continue,Load,Quit,Note,LoadList}` (testene bruker stiene). Tittelbildet tegnes med lineær
  filtrering (prosjektet bruker ellers nærmeste piksel). Utsiktspunktet står stille (ingen zoom eller parallakse). Siden «New game» (v0.99): scenario, kartet for en tilfeldig seed lages straks (`show_new_page`),
  «Another map», og seed/kystlinje/øygruppe under «Advanced map settings» (`advanced`, `show_advanced(on)`, lukket som standard).
  Været går i runder (`WEATHER_SECONDS`, 16 min): `clearness` styrer skydekket og glir mellom `bakgrunn.png` og `bakgrunn_sol.png`
  (motlys). Bjørkene er delt i `stamme.png` (fast), `kvist.png` og `blad.png`/`blad_sol.png` (svaier etter `boy.png`); løvet faller i løpet
  av `LEAF_FALL_SECONDS` (90 min) etter `blad_id.png` (rekkefølge per piksel) og `blad.json` (samme rekkefølge, plass og farge) – de to må
  alltid lages sammen (`--only data`). Prøving: `godot --path game -- --title-speed=60` eller `--title-time=400`.
  Nytt bilde: `render_all.sh tittel` (ca. 40 min på to kjerner), så `--import`; `skystoy.png` skal ha `mipmaps/generate=true`.
  `build_title.py --only sol` rendrer bare ett lag på nytt (bakgrunn/sol/himmel/skyer/forgrunn eller stamme/kvist/blad/bladsol/data);
  `--post` gjør bare etterbehandlingen av det. Skogen er
  instanser (Geometry Nodes) av noen få trær fra `trees_real.py`; de tre bjørkene i forgrunnen er i full detalj.
- Når Godot-editoren er åpen, er `game/bin/libsots…dll` låst. Gi den nytt navn (`.dll.old`) før
  `scons`, og slett `.old`-fila når editoren er lukket.
- Veisøk har et telt budsjett (`SettlementParams::path_budget`, 6000 utvidede ruter per tick) i
  stedet for tidsgrense, slik at determinismen holder. Ytelsestesten krever under 4 ms per tick.
- Generering av 320×448 tar ca. 1,5 s i Release. Flytt den til en bakgrunnstråd
  (`WorkerThreadPool` i GDScript, eller tråd i extension) før kartet blir større.
- Godot lager `.uid`-filer (f.eks. `*.gd.uid`, `sots.gdextension.uid`) og `.import`-filer. Begge
  skal i git. `game/.godot/` skal ikke.
- Blender brukes til sprites: enkle modeller rendret rett ovenfra med fast lys (se designdokumentet).
  Grafikk 1: `sh tools/blender/render_all.sh` (Cycles på CPU, under ett minutt). Folkeatlas: 32 px-celler,
  kolonne = retning × 6 + bilde (0 står, 1–4 gange, 5 arbeid), rad = type (mann, kvinne, gutt, jente, gammel mann,
  gammel kone). `valley_view._update_settlers` gir cella i `INSTANCE_CUSTOM`. Lys fra nordvest. UI-temaet
  `game/assets/ui/theme.tres` er satt i `project.godot` (`gui/theme/custom`); nye PNG-er krever `--import`.
  Grafikk 2: `game/assets/ground/NN_navn.png` (sømløse, 4×4 ruter per bilde; NN = lag i `terrain.gdshader`).
  `valley_view.terrain_material(valley)` gir shaderen lagene ground/vegetation/tree_density/height_m.
  `render_valley` i C++ brukes bare til kontinentkartets forhåndsvisning og som størrelse på spriten.
  Grafikk 3: objektatlaset har celler på 96 px (3×3 ruter), kolonne = slag × 4 + variant, rad = størrelse; varianten
  velges i `objects.gdshader` fra rutas koordinater (`textureGrad`, mipmaps). Tak: `game/assets/roofs/<torv|spon|skifer>_<ew|ns>.png`,
  256 px = 4 ruter langs mønet; `buildings_layer._draw_house` gjentar dem (`texture_repeat`) og velger skifer for `stone_walls`.
  Grafikk 4: `items_atlas.png` (64 px = 1 rute; kolonne = `buildings_layer.Item`, rad = mengde ¼–full, for kua farge),
  `buildings_layer.draw_item(item, p, n, full)`; åker/eng: `game/assets/fields/*.png`, `_draw_field_tile` (koordinater mod 4).
  `build_fields.py` importerer `build_ground.py` (som bare kjører `main()` når det startes selv).
  Grafikk 5: `game/assets/structures/<navn>_<ns|ew>.png` (hesje_tom/vat/torr, bro_1/2, flomvoll_1/2, skredvoll_1/2, steingard),
  sømløse langs lengden (256 px = 4 ruter), (bredde + 1) ruter på tvers med skyggen i den ekstra ruta;
  `buildings_layer._draw_strip(key, r, from, length, a)`. Graver: `graves.png` (4 celler). `build_structures.py` importerer `build_items.py`.
  Nye PNG-er: kjør `--import` og sett `mipmaps/generate=true` i `.import`-fila. `debug_finish_building(id)` finnes i extension (skjermbilder).
