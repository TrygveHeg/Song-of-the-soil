# Innspill etter gjennomgang – 16. desember 2026

Gjennomgang av `main` (208 commits, M0–M45, designdokument v0.71) i claude.ai-tråden om kartgenerering.
Koden er lest, bygget og testet her; Godot-delen er bare lest (Godot kan ikke kjøres i det miljøet).
Punktene er forslag – ta det som passer, og før endringer i grunnpilarer/MVP inn i designdokumentet først.

## Kort status
- Bygger rent (bare `-Wmissing-field-initializers` i `buildings.cpp` og `settlement_home.cpp`).
- Alle tester går: `sots_tests` (77 s) og `sots_sim_tests` (29 s).
- Ytelse i simuleringen er god: ytelsestesten viser 0,075 ms per tick med 300 folk. Kontinent 1,1 s, dal 2,2 s.
- Determinisme ser trygg ut: ingen `rand()`/klokke, `unordered_map` brukes bare til oppslag.
- Spillet dekker langt mer enn MVP-en; hele parkert-lista er tatt. **Det største gapet nå er spilletesting og lesbarhet, ikke flere systemer.**

## 1. Det viktigste først

1. **En autospiller for balanse (headless, C++).** En enkel «bot» som følger en fast byggerekkefølge
   (lager → hogst → hus → åker → eng/hesjer → fjøs …) og kjører 20 seeds × 20 år, med rapport over
   folketall, dødsårsaker, mat- og veddager per år og når bygda dør. Da kan balansen (som ost per ku,
   kornpris, vinterkulde) testes uten å spille i timevis, og kjøres i CI som regresjon:
   «median folketall etter 10 år ≥ X, ingen seed dør før år 3».
2. **Lesbarhet i grensesnittet** (pilar 5, *lesbart kaos*) – se kapittel 3. Mye informasjon finnes, men
   mest som lange tekstlinjer.
3. **Dele opp `game/scripts/valley_view.gd`** (3288 linjer). Det blir stadig dyrere å endre. Se kapittel 4.
4. **Minnebruk per bygd** (over 100 MB) før det blir mange datterbygder. Se kapittel 2.

## 2. Optimalisering

| Hva | Funn | Forslag |
|---|---|---|
| Minne per dal | Dalens egne lag er ca. 75 MB (24 flyttall/byte-rutenett à 1 M ruter); bygda legger til kostnadskart, regioner, fareskart (`risk_grid`) og `occupied_` – godt over 100 MB per bygd | Lagre langsomt varierende lag kvantisert (`uint8`/`uint16`: helning, temperatur, nedbør, fruktbarhet, jorddybde, farer); beregn sjeldne lag ved behov (vilt, `t_winter`); frigjør nabodaler som ikke vises |
| Bygningslaget | `buildings_layer.refresh()` henter alle bygg som Dictionary og tegner alt på nytt 4 ganger i sekundet, uten å se om noe er endret | «Skittent»-flagg/versjonsnummer fra simuleringen (bygg, bakkevarer, lik); tegn bare det som er i synsfeltet |
| Snøvær | `_draw_weather` tegner ca. 5000 sirkler ved hver oppdatering | Flytt snø og regn til en shader (terrengshaderen har allerede snødekke) |
| Data per frame | `_update_clock` lager tre Dictionary hver frame (kalender, år, vær); `get_overview()` kalles flere ganger per oppdatering | Én «øyeblikksbilde»-henting per 0,25 s (PackedArrays + én Dictionary), som alle panelene leser fra |
| Bakgrunnsbygder | Datterbygdene tikker på hovedtråden | Greit nå; ved mange bygder kan hver bygd tikkes i `WorkerThreadPool` mellom synkpunktene (skip/handel), uten å bryte determinismen |
| Testtid | 77 s + 29 s | Del i rask og treg suite (`ctest -L rask`); kjør rask i CI ved hver push, treg om natten/ved milepæl. Legg gjerne til headless Godot-røyktest i CI |
| Advarsler | Manglende feltinitialisering | Gi `BuildingType`/`Command` standardverdier (`= {}`), så kan `-Werror` slås på |

## 3. Grensesnitt

**Ressurser og varsler**
- Ressurslinja er én lang tekst («Tømmer: 12   Ved: 40 (12 dager) …»). Del den i grupper (*byggevarer*, *mat*,
  *dyr*, *folk*) med små ikoner, **trendpil** (endring siste 10 dager) og rød farge når noe rekker under
  f.eks. 20 dager. Verktøytips med forbruk per dag og «rekker til …».
- Varsellinja: gjør varslene klikkbare så kameraet hopper til stedet/personen (som i Songs of Syx og RimWorld),
  og la kritiske varsler (sult, frost, skred) kunne pause spillet (innstilling).
- **«Hvorfor?» for hele bygda.** Personvinduet viser allerede grunnene til humøret (`get_mood_reasons`), og
  byggvinduet hva en tomt venter på (`site_wait`). Det som mangler, er en samlet oversikt: hvor mange som går
  ledige og hvorfor (ingen arbeid, ingen vei, venter på materialer), de vanligste grunnene til dårlig humør i bygda,
  og hvilke tomter som står stille. I personvinduet: hva hen venter på akkurat nå.

**Hjelp og innlæring**
- F1 er i dag feilsøkingsmodus. Flytt den til Ctrl+F1 og gi F1 en hjelpeside med alle hurtigtaster
  (B, H, P, M, Space, Q/E/Z/C …) og en kort «slik spiller du».
- En valgfri **første vår**-veileder: små mål med pil på kartet (lager → hogst → hus → åker → ved før vinteren).
  Spillet har mange systemer, og en ny spiller vet ikke hva som haster.

**Byggemeny og plassering**
- Verktøytips på hver knapp: pris, arbeid, hva bygget gir, og hvorfor det er grått (mangler sagbruk osv.).
- Tall-taster for de vanligste byggene og «sist brukt».
- Vis under plassering hva tomta får (fruktbarhet, fare, avstand til lager/vann) i et lite felt ved musa,
  ikke bare i statuslinja.

**Vinduer**
- 14 paneler. Samle sidepanelene i én stabel/fane-rad til venstre (det finnes `_dock_left`), lukk øverste med Esc,
  og husk hvilke som var åpne mellom øktene (som kartet gjør med kamera og overlegg).
- **Statistikkvindu med grafer** over år: folketall, fødte/døde, mat-, ved- og høylager, humør. Lesbart kaos
  handler mye om å se trender.

**Tekst og tall**
- Feltinfoen viser rå tall («helning 0.23, fruktbarhet 0.41»). Legg til ord: *flatt / bratt*, *god / dårlig jord*,
  *flomfare*.
- UI-skala som innstilling (store skjermer og laptoper).

## 4. Kodestruktur

- **`valley_view.gd` (3288 linjer)**: del i egne skript/scener per panel (person, bygg, handel, ting, prioriteter,
  logg, livshistorie, byggeplan, pausemeny), ett for kamera/inndata og ett for plassering. Kommuniser med signaler
  og det felles øyeblikksbildet fra kapittel 2. Gjør det gjerne i små steg med røyktesten som sikkerhetsnett.
- **`extension/src/sots_settlement.cpp` (1882 linjer)**: del etter tema som i `core/` (bygg, folk, handel, lagring).
- **Byggevalgene finnes to ganger**: bitflaggene (`OPT_*`) er skrevet både i GDScript og C++. Eksponer dem fra
  extension (eller les dem fra `buildings.json`) så de ikke kan komme i utakt.
- **Byggdata finnes to ganger**: `buildings.json` og `default_building_types()` i `buildings.cpp` har de samme
  verdiene skrevet for hånd. Legg til en test som sammenligner dem, eller la C++-testene lese JSON-fila.
- **Lagring**: format 37 med lesing helt fra 12. Vurder å skrive en migreringstest per versjon (lagre gamle
  testfiler i `core/tests/saves/`), eller kutt støtten for de eldste når spillet er stabilt.

## 5. Forslag til nye spillelementer

Valgt etter pilarene og det som *ikke* finnes ennå (sjekket i koden). Merket med hvilken pilar de styrker.

| Forslag | Kort | Pilar |
|---|---|---|
| **Husbrann** | Tømmerhus med åpne ildsteder kan ta fyr om vinteren; brannen sprer seg til hus tett inntil. Brønn/vannkar og avstand mellom husene verner; steinvegger brenner ikke. Gir byggeplanen en ny avveining (tett tun er varmt og kort å gå, men farlig) | 1, 2, 5 |
| **Sykdom og helse** | Smitte om vinteren der folk bor tett (innerster!), med genet for helse/arvelig svakhet som teller. Urtebu/«klok kone» senker dødeligheten. Gjør gensystemet merkbart i hverdagen | 4, 2 |
| **Rovdyr** | Ulv og bjørn tar sau og geit på setra og i utmarka, mer i nord og i store skoger. Gjeter, hund eller kve om natta verner | 1, 3 |
| **Kolmile og tjærebrenning** | Kull fra skogen trengs i blesterovnen (jernet blir en kjede som tar skog); tjære fra furu er en dyr eksportvare til kjøpmannen. Gir Flatbygdene en eksportvare | 1, 3 |
| **Tørrfisk som vare** | Hjellen ved fiskebua finnes bare som tegning. Gjør tørrfisk til en egen vare: skreien henges på hjell om våren, er ferdig om sommeren, holder i årevis og er Nordkystens store handelsvare (designdokumentet lover det) | 1, 2 |
| **Fløting** | Tømmer fra lia slippes i elva i vårflommen og samles ved en lense nedstrøms – rask transport som bare virker noen uker om våren | 1, 2 |
| **Vintervei** | Når innsjøer og myrer fryser, blir de vei (raskere enn om sommeren); slede og hest om vinteren. Gjør vinteren til mer enn en trussel | 1, 2 |
| **Ferdigheter som øves** | Folk blir flinkere i det de gjør ofte (hogger, sår, bygger) og kan lære det bort til barna. Livshistorien teller allerede arbeidet – det kan bli ferdighet | 4, 3 |
| **Odel og kår** | Gården går i arv til eldste barn; de eldre flytter i kårstue og får kår (mat og ved) av arvingen. Søsken blir husmenn eller grunnlegger datterbygd | 4 |
| **Høytider** | Jul og slåttegilde: et par dager uten arbeid, ekstra mat og øl (korn), stor humørbonus og flere giftermål. Spilleren må spare til det | 2, 4 |
| **Mål og scenarier** | Spillet har i dag bare et tapsvilkår. Legg til frivillige mål («10 vintre», «100 innbyggere», «kirke og handel med nabolandet», «tre generasjoner») og noen startscenarier (karrig nordkyst, flomdal, bygd etter uår) | 5 |
| **Bygdebok** | En lesbar bok som lages av livshistoriene og hendelsesloggen: gårdene, slektene, ulykkene og årene – kan eksporteres som tekst/PDF. Lite arbeid, mye sjarm, og knytter slekt (pilar 4) til en historie spilleren vil lese | 4 |

**Anbefalt rekkefølge** hvis noe skal velges: *mål og scenarier* (gir retning i spillet), *husbrann*
(ny avveining i bygging), *tørrfisk og tjære* (regionene får hver sin eksportvare), og *bygdebok*.

## 6. Forslag til arbeidsrekkefølge
1. Autospiller + balansetest i CI.
2. Øyeblikksbilde fra simuleringen + dele opp `valley_view.gd` (gjøres sammen).
3. Ressurslinje, klikkbare varsler, «Hvorfor?», F1-hjelp.
4. Minne (kvantiserte lag) og bygningslag med skittent-flagg.
5. Nye spillelementer etter spilletest.
