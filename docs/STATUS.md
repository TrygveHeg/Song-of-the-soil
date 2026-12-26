# Status – kartgenerering, nybyggere, økonomi, behov, familier og spillbar MVP (M0–M25)

*Oppsummering for nye tråder, både i Claude Code og i claude.ai-prosjektet «Song Of The Soil».
Sist oppdatert: 26. desember 2026. Samme innhold ligger i prosjektet som `status/kartgenerering-status.md`.*

## Hvor ting ligger
- **Kode:** https://github.com/TrygveHeg/Song-of-the-soil (gren `main`)
- **Design:** `docs/designdokument.md` (v1.15). Hovedkopien ligger i claude.ai-prosjektet.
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

- **M5 – Behov og årstider:** Kalender med fire årstider (år = 24 000 tick, ca. 66 tick per dag)
  og kulde etter dalens vintertemperatur. Tre varer (`game/data/goods.json`): tømmer, ved og korn,
  med vekt og bæremengde; lageret har plass etter vekt. Hver person har sult, varme og helse:
  sultne går og spiser korn fra lageret, kalde varmer seg i et oppvarmet hus; den som sulter eller
  fryser for lenge, dør (hendelse, varsel øverst). Åker (8×8, gangbar, 4 plasser): sås om våren,
  modner etter frostfrie dager, høstes til en kornstakk som bæres til lageret; frost dreper umoden
  åker. Vedskjul (2×2): hogger tømmer til ved, som bæres til husene; hus brenner ved når det er
  kaldt. Startlager: 30 tømmer, 40 ved, 900 korn. Uten bygg dør bygda første vinter; med åker,
  vedskjul og hus overlever den (testet over ett år). I Godot: årstid i klokka, «Tømmer/Ved/Korn/Folk»,
  søyler for sult/varme/helse, åker i farger, vedstabler, røyk, varsler, «Bygda er tom».
  Design: `docs/superpowers/specs/2026-12-09-m5-behov-og-arstider-design.md`.

- **M6 – Familier og arv:** Livsløpet er komprimert: ett spillår = fire leveår (`kTicksPerLifeYear` =
  6000), så en generasjon tar ≈ 2 timer ved 1×. Ugifte voksne finner en partner (ikke søsken,
  foreldre/barn eller besteforeldre) og flytter inn i et ledig hus eller hos den som har hus. Gifte
  kvinner 18–42 år blir gravide når huset har ledig seng (tømmerhus: 8), og mor er mett og frisk;
  barnet arver ett allel per gen fra hver forelder og får fars patronym. Fem gener (`genes.json`) gir
  hver sin egenskap ved «aa»: sterk (feller/hogger raskere), frisk (helsen faller saktere), kortlivet
  (dør tidligere), flink med hendene (bygger raskere), trassig. Nøysom spiser mindre; barn sulter med
  halv fart; et barn som sulter i 20 dager mister sterk og frisk. Alderdom fra 50 år; gamle over 60
  slutter å arbeide. I Godot: gener, «gravid», søsken og slektstre (tre generasjoner, døde med †),
  barn tegnes mindre, hendelser for bryllup og fødsler.
  Design: `docs/superpowers/specs/2026-12-09-m6-familier-og-arv-design.md`.
- **M7 – Lagring, grensesnitt og balanse:** Spillet starter i en hovedmeny (Nytt spill, Fortsett,
  Last inn, Avslutt). Bosettingen lagres binært fra C++ (`Settlement::save/load`, «SOTS» versjon 1,
  all tilstand rått, så `state_hash` er lik etter lasting); Godot skriver én zstd-fil per lagring i
  `user://saves/` med kontinentets seed og valg og dalens rute, så kontinent og dal lages på nytt.
  Autolagring dag 0 hvert år fra år 2. Esc i dalen lukker paneler og åpner så pausemenyen (Fortsett,
  Lagre, Last inn, Tilbake til kontinentet, Hovedmeny); å forlate en ulagret bygd spør først. Bygg kan
  rives og tomter avbrytes («Riv» i byggpanelet; lager, åker og vedskjul må tømmes først): tomta gir
  levert tømmer tilbake, et ferdig bygg halve kostnaden. «Bygda» (B) viser voksne/barn/gamle, hus og
  senger, husløse, mat og ved i dager, fødsler og dødsfall i år; ressurslinja viser dager. Balansen er
  sjekket med to scriptede spill: med åker lever ≥ 90 % etter to år, uten åker overlever de første
  vinteren og dør den andre. `generate_founders` henger ikke lenger med mange personer.
  Design: `docs/superpowers/specs/2026-12-10-m7-lagring-grensesnitt-balanse-design.md`.
- **M8 – Stein og lagerbygg:** Ny vare stein (vekt 3, bæres 2). Steinbrudd (3×3, 8 tømmer) må stå der
  dalens steinverdi er minst 20 %; steinblokker på tomta ryddes, fire arbeidere bryter stein inn i en
  stakk (30), og bærere tar den til lager. Jo mer stein i grunnen, jo raskere brudd. Kornlåve (5×4,
  24 tømmer + 12 stein) og stabbur (2×2, 10 tømmer + 6 stein) tar bare imot korn; bærere fyller dem
  som andre lager. Korn svinner (0,05 % per dag): i vanlig lager fullt, i kornlåven en femtedel, i
  stabburet ikke, og i kornstakken på åkeren fullt. Tomter får stein levert etter tømmeret; riving gir
  levert stein tilbake (ferdig bygg: halvparten). Lagringsformatet er versjon 2 (versjon 1 avvises).
  «Bygda» viser stein og svinn i år; byggpanelet viser steinrikhet, stakk, hva lageret tar imot og
  svinn. Varme hjemover fra 50 % (før 40 %), så folk med hus ikke fryser i hjel med svinn.
  Design: `docs/superpowers/specs/2026-12-11-m8-stein-og-lagerbygg-design.md`.
- **M9 – Husdyr og høy:** To nye varer, høy (vekt 2, bæres 4) og ost (vekt 1, bæres 4). Bygda starter med
  4 kyr uten fjøs; uten fjøs dør de om vinteren (én per 15. sultedag). Fjøs (4×3, 20 tømmer) tar 6 kyr og
  60 høy; om vinteren (dag 210–364) eter hver ku 0,5 høy per dag, og et fjøs uten høy mister en ku hver
  15. dag. Mette kyr gir 0,25 ost per dag; fjøsets to arbeidere henter høy først og yster så, og ledige
  bærer osten til lager. Kalver første sommerdag (én per to kyr, så langt fjøset har plass). Slåtteng
  (8×8) er en åker uten såing: graset er modent dag 80, arbeiderne slår det til en høystakk, og høyet
  bæres til lager; den trenger 70 dagers vekstsesong mot åkerens 90. Én slåtteng ved frø 42 gir ≈ 130 høy,
  nok til ≈ 1,7 kyr en vinter. Kornlåven tar også høy. Folk spiser ost som korn. «Bygda» viser kyr, høy
  (dager om vinteren), ost, kalver og døde kyr; ressurslinja viser høy, ost og kyr. Lagringsformat versjon 3.
  Design: `docs/superpowers/specs/2026-12-12-m9-husdyr-og-hoy-design.md`.
- **M10 – Vær og høyonn:** Hver dag er tørr eller våt (regn, om vinteren snø), trukket fra en egen generator
  (bosettingens seed) som en Markov-kjede: sjansen for nedbør er 0,12 + 0,33 × dalens snittnedbør, og regn
  følger ofte regn. Klokkelinja viser været og et varsel for tre dager. Slått gras er en egen vare, gras (vekt
  2, bæres 4), som aldri lagres: slåttekarene og ledige henger det på nærmeste hesje (1×4, 2 tømmer, plass til
  40); ei nesten tørr hesje (30 %) får ikke nytt vått gras. Graset tørker 1/14 per tørr dag og mister 0,035 per
  våt dag; det kan tas inn når det er tørt og de tre siste dagene var tørre, og blir høy først da (til lager
  eller rett til fjøset). Etter fire våte dager på rad råtner 5 % per dag på hesjene; gras som ligger i
  slåttengas stakk, råtner fra første våte dag. Dag 210 er alt gras ute tapt. Ved frø 42 kommer ≈ 99 % i hus, i en dal med nedbør 1,0 og tolv hesjer ≈ 56 %;
  med to slåttenger og fire hesjer. «Bygda» viser høy i hus og høy som tørker. Lagringsformat versjon 4.
  Design: `docs/superpowers/specs/2026-12-13-m10-vaer-og-hoyonn-design.md`.
- **M11 – Byggevalg, grunnmur og forfall:** Ved plassering velges bredde og dybde innenfor typens grenser
  (Q/E, Z/C), bygget kan snus (R), og tømmerbygg kan få steingrunnmur (F). Tømmer, stein, arbeid,
  arbeidsplasser, senger og kapasiteter følger arealet; store hus brenner mer ved. Grunnmur koster ⌈b·d/2⌉
  stein og 5·b·d arbeid. Ferdige tømmerbygg forfaller: uten grunnmur er de borte etter 4 år, med grunnmur etter
  50. Under 70 % bærer arbeidsfolk tømmer dit (hver stokk gir 2/tømmerkostnad), under 25 % kommer et varsel,
  og ved 0 faller bygget sammen – alt i det er tapt. Riving gir tømmer etter tilstanden. Byggpanelet viser
  tilstanden, «Bygda» slitte bygg; bygg med grunnmur har grå kant, slitte bygg brune flekker.
  Lagringsformat versjon 5. Design: `docs/superpowers/specs/2026-12-14-m11-byggevalg-grunnmur-forfall-design.md`.
- **M12 – Seter og stølsdrift:** Kyr som er hjemme (i fjøs eller løse) beiter på slåttengene fra dag 60 til
  vinteren; hver ku spiser 0,5 gras om dagen, fordelt på alt gras som står, og det avbeitede blir ikke høy
  (fire kyr på én 8×8-eng tar omtrent halvparten). Setra (3×3 til 5×4, 12 tømmer, 8 kyr, 2 budeier) må stå minst
  60 ruter fra startlageret i bygdas område. Hver dag fra dag 60 til 149 fylles ledig plass på setrene (løse kyr
  først, så fra fjøsene), og dag 150 går kyrne hjem til fjøs med plass, ellers blir de løse. Kyr på setra gir
  1,5 ganger melk; budeiene yster der, og arbeidsfolk bærer osten ned. Byggpanelet viser «Beitet» på slåttenga,
  «Bygda» kyr på setra; hendelser for buføring og heimføring. Lagringsformat versjon 6.
  Design: `docs/superpowers/specs/2026-12-15-m12-seter-og-stolsdrift-design.md`.
- **M13 – Bro:** Tømmerbro over elv eller innsjø (ikke hav), 1–2 ruter bred og 2–16 lang (2 tømmer og 25 arbeid
  per rute), kan snus og få steinkar. Begge endene må nå land, og minst én må ligge i bygdas område. Arbeidsfolk
  bygger fra land; tomta endrer ikke vannet (vadesteder er åpne mens broa bygges). Ferdig bro er vei: områdene
  merkes på nytt, og landet på andre siden blir en del av bygda. Rives broa eller faller den sammen, deles
  områdene igjen, og folk på feil side flyttes hjem; tømmeret fra rivingen legges på land. Lagringsformat versjon 7.
  Design: `docs/superpowers/specs/2026-12-16-m13-bro-design.md`.
- **M14 – Fiske:** Ny vare fisk (mat som korn og ost; lik avstand: korn, ost, fisk). Fiskebua (2×2, 6 tømmer, 2
  fiskere, stakk 20) står på land med minst 4 vannruter med fisk innen 6 ruter; fiskevannet er snittet av dem
  (hav fra kontinentet, innsjø 0,25, lakseelv 0,15+). En fangst tar 60 / fiskevann tick; to fiskere gir ≈ 0,5 fisk
  per dag ved innsjø og ≈ 1,4 ved havet. Ferskvann islegges om vinteren (dag 210–364), havet ikke. Arbeidsfolk bærer
  fisken til lager som stein fra steinbruddet. Ressurslinja, lagerpanelet og «Bygda» viser fisk. Lagringsformat
  versjon 8. Design: `docs/superpowers/specs/2026-12-17-m14-fiske-design.md`.
- **M15 – Humør og sorg:** Hver nybygger har et humør (0–1, start 0,6) som én gang per dag går 0,1 mot et mål:
  60 % ± 10 for hus, −20 for sult (fra 0,8), −20 for kulde, +5/+10 for to/tre matvarer i bygda, minus sorg. Når
  noen dør, får partner og foreldre 0,5 sorg, barn 0,3 og søsken 0,2 (største andel gjelder); sorgen avtar 0,01 per
  dag. Glade (≥ 80 %) arbeider ≈ 20 % raskere, triste (< 30 %) ≈ 25 % tregere; spising og varming påvirkes ikke.
  Personpanelet viser humøret og grunnene, «Bygda» snitt og antall i sorg. Lagringsformat versjon 9.
  Design: `docs/superpowers/specs/2026-12-18-m15-humor-og-sorg-design.md`.
- **M16 – Innflytting og utflytting:** En husholdning med trist snitthumør (under 30 %) i 30 dager på rad flytter
  fra bygda; de står i slektstreet som «flyttet», gir ingen sorg og teller ikke som døde, og huset blir ledig.
  Utenom vinteren, med et ledig hus, snitthumør minst 65 % og mat til 20 dager, kommer det med 5 % sjanse per dag
  en ny husholdning (et par med 0–3 barn eller en enslig) som flytter inn i huset. Flyttingen har egen generator.
  Personpanelet varsler «flytter om N dager», «Bygda» viser misfornøyde husstander og inn-/utflyttede i år.
  Lagringsformat versjon 10. Design: `docs/superpowers/specs/2026-12-19-m16-innflytting-og-utflytting-design.md`.
- **M17 – Naturfarer: flom og snøskred:** Dalgeneratoren lager lagene `flood_risk` (lave ruter nær elv og innsjø) og
  `avalanche_risk` (løp ned fra bratte, snørike og skogløse fjellsider), vist som overleggene «Flomfare» og
  «Rasfare». Vårflom (dag 30–59, ≈ 30 % per vår) og regnflom (etter 5 regndager) setter ruter med fare over
  1 − styrken under vann: bygg mister tilstand (halvt med grunnmur), åkerruter blir brakk, gras på hesjer og
  stokker på bakken tapes. Snøskred om vinteren etter to snødager tar bygg og folk med sjanse 0,3 × fare.
  Faren vises i forhåndsvisningen, byggpanelet og «Bygda». Lavlandsdalene har ingen rasfare; fjelldalene mye.
  Lagringsformat versjon 11. Design: `docs/superpowers/specs/2026-12-20-m17-naturfarer-design.md`.
- **M18 – Uår:** Dag 0 hvert år (fra år 2) trekkes årets karakter: godt år 20 % (frost 10 dager senere, avling
  120 %), vanlig 60 % og uår 20 % (våren 10 dager sein, frost 15 dager tidlig, avling 70 %). Gjelder åker og
  slåtteng. Varsel om våren, året i klokka og i «Bygda», og åkerpanelet viser årets frostfrie periode. Egen
  generator. Lagringsformat versjon 12. Design: `docs/superpowers/specs/2026-12-21-m18-uar-design.md`.
- **M19 – Vern mot farer:** Nye byggtyper flomvoll (stein 4, 1×2–2×12, rekkevidde 6) og skredvoll (stein 6,
  rekkevidde 8). Innen rekkevidden ganges dalens fare med 0,25 (`risk_at`), både for flom, skred og visningen.
  En voll kan bare stå der det er fare av sitt slag. Forhåndsvisningen viser rekkevidden, byggpanelet viser
  «Vernet av flomvoll». Vollene teller ikke som utsatte bygg og tas ikke selv av skred. Lagringsformatet er
  uendret (vern regnes fra byggene). Design: `docs/superpowers/specs/2026-12-22-m19-vern-mot-farer-design.md`.
- **Tilbake til bygda (prøvespilling):** Bygda holdes i live når du går til kontinentkartet, med markør og navn,
  knappen «Tilbake til bygda» og større klikkflate. Lagrede bygder for samme kart vises også og kan åpnes.
- **M20 – Nabodaler:** Når man ser kanten av dalen (innen 25 ruter), vises «▶ Nabodalen i øst» osv. midt på
  skjermkanten (ikke der nabodalen er utenfor kartet eller bare hav). Nabodalen har midtrute 3 kontinentruter bort,
  og kameraet fortsetter over kanten. Bygda venter (stoppet) imens; en dal uten bygd lukkes når man går videre, og
  går man inn i bygdas dal, vises bygda. «Tilbake til bygda (vest)» i nabodaler; «Bosett» der spør og lagrer bygda
  først. Bare Godot-laget er endret. Detaljene i terrenget skjøtes ikke sømløst ved kanten (store former gjør det).
  Design: `docs/superpowers/specs/2026-12-23-m20-nabodaler-design.md`.
- **Fra prøvespilling – hvorfor står tomta, og hvem døde:** Byggpanelet for en tomt viser «Venter på: …» med råd
  (stein uten steinbrudd, tomt lager for tømmer/stein, bæring, rydding, byggearbeid, ikke nåbar, ingen ledige folk),
  fra `Settlement::site_wait`. «Hendelser (H)» viser hvor mange som er borte og av hva (fra alle personene, også i
  lastede spill) og alle hendelser med dato, nyeste først (loggen gjelder siden bygda ble åpnet og lagres ikke).
- **M21 – Innerster og kjøp av ku:** Husløse husstander flytter inn der det er ledige senger (tomt hus først, ellers
  flest ledige senger), ved ferdig hus, riving og hver dag. Første innerst tar over når hovedhusstanden dør ut.
  Varsellinja viser «N uten hus» fra dag 150. «Kjøp ku (60 korn)» i fjøspanelet (ikke om vinteren). Byggpanelet
  viser innerster og senger. Lagringsformat 13; versjon 12 lastes fortsatt. Bakgrunn: i Trygves prøvespill frøs
  41 av 50 uten hus mens fire hus hadde ledige senger. Design: `docs/superpowers/specs/2026-12-24-m21-innerster-og-kjop-av-ku-design.md`.
- **Fra prøvespilling – meny og vinduer:** Kartet lages i hovedmenyen («Nytt spill» med seed, grunnform, øygruppe og
  forhåndsvisning) og kan ikke endres i spillet. Alle panelene i dalen og på kartet kan dras med musa. Røyk vises
  bare når husene fyrer, og små forbruk vises med to desimaler. Esc på kartet lagrer bygda som venter.
- **M22 – Utforsker:** Dalen deles i celler på 10×10 ruter; bare cellene innen 50 ruter fra opphavet er kjent ved
  start. Utforskerbua (2×2, 8 tømmer, 2 arbeidsplasser) sender folk til nærmeste ukjente celle de kan nå; etter 150
  tick på stedet blir 5×5 celler kjent, og forekomster som dukker opp meldes («Utforskeren fant kobber (rikhet 80 %)»).
  Overleggene Stein, Torv, Forekomster, Fisk, Rein og Elg skyggelegger ukjent land; ringer, infopanel og musepeker
  viser bare kjente forekomster. «Bygda» viser utforsket andel. Kontinentkartet har ikke lenger overlegg for malm,
  stein, fiske og vilt, eller fiskeplassmarkører. Byggemenyen står i to kolonner. Lagringsformat 14 (12 og 13 lastes
  med startområdet kjent). Design: `docs/superpowers/specs/2026-12-25-m22-utforsker-design.md`.

- **M23 – Lik, begravelse og gravplass:** Den som dør blir liggende som et lik der hun døde. Bygda legger selv ut en
  gravplass (5×5 ruter, 25 graver, gratis, kan ikke rives) ring for ring fra opphavet, helst utenfor flom- og rasfare;
  er den full, legges en ny ut. En ledig arbeidsfør (etter vinterved og kornstakken) henter liket, bærer det dit og
  graver. Nær familie og husstanden legger ned arbeidet og følger; bæreren venter på dem som er på vei (høyst 400 tick),
  og de som er med får sorgen halvert. Lik som blir liggende råtner etter 5 dager (en firedel så fort om vinteren):
  −5 i humør per lik for alle (høyst −20). Etter 40 dager er liket jord. Gravplassens panel viser de gravlagte; «Bygda»
  viser gravlagte og ubegravde. Hendelser 22–25. Lagringsformat 15.
- **Fra prøvespilling – stein:** Steinen ble liggende i fulle steinbrudd fordi bæring fra stakken var sist i køen. Nå
  henter arbeidsfolk stein fra steinbruddet før rydding og bygging når en tomt mangler stein, og steinbryterne bærer
  selv når stakken er full. I Trygves lagring fikk fjøset steinen på halve tiden.

- **M24 – Arbeidsprioriteter:** Fellesarbeidet er delt i ni slag (begravelse, ved til husene, korn fra åkrene, høy fra
  hesjene, byggevarer, bygging, vedlikehold, rydding, varer til lager) med prioritet av/lav/vanlig/høy. Arbeidsfolk tar
  høy før vanlig før lav; høy tas også av folk med fast arbeidsplass, før arbeidsplassen. Begravelse står på høy fra
  start, resten på vanlig. «Prioriteter (P)» åpner et flyttbart vindu med fire knapper per slag. Lagres i format 15.
  Design: `docs/superpowers/specs/2026-12-29-m24-arbeidsprioriteter-design.md`.

## Vinduer som står stille (designdokument v0.45)
- Bygg- og personvinduet har fast størrelse til høyre, tittellinje med ✕, innholdet i et mørkt felt som ruller, og
  knappene samlet nederst; «Riv» står for seg selv nederst og spør først. Byggemenyen er en linje nederst til venstre med
  fire kategorier og faste knapper (navn og kostnad; størrelse og forklaring i verktøytipset). «Bygda», «Hendelser»,
  «Prioriteter» og slektstreet åpnes inntil hovedpanelet, ett om gangen. Temaet har `InsetPanel`, `TitleLabel`,
  `SectionLabel` og `DangerButton`. Design: `docs/superpowers/specs/2026-12-30-vinduer-design.md`.

## M25 – Byggeplan med valg (designdokument v0.46)
- Tomta merkes først: dra et rektangel med musa (innenfor typens størrelser, begge retninger), eller klikk for bygg med
  fast størrelse. Planen vises i gull, og planvinduet til høyre har fire faste avkrysninger (grunnmur, steinvegger, to
  etasjer, møkkakjeller; de typen ikke har, er grå), levende kostnad og hva bygget gir. «Bygg» (Enter) legger ut tomta,
  «Forkast» (Esc, høyreklikk) fjerner planen. Valgene huskes per byggtype.
- Steinvegger: tømmeret blir ¼ og ¾ av det blir stein, 1,5 × arbeid, grunnmur følger med, holder tre ganger så lenge.
  To etasjer: 1,7 × materialer, 1,8 × arbeid, dobbelt så mange senger, dobbel lagerplass og høyloft, huset bruker
  1,5 × ved. Møkkakjeller (fjøs): kyrne gir ¼ møkk per vinterdag (høyst 200); fra såstart til dag 120 bærer åkerfolket
  møkk til åker og slåtteng, og full gjødsling (1 møkk per 4 ruter) gir 30 % mer avling det året.
- Valgene står i `buildings.json` (`"options"`). Lagres i format 16. Design:
  `docs/superpowers/specs/2026-12-31-m25-byggeplan-design.md`.

## Grafikk, første runde (designdokument v0.40)
- Folk er figurer rett ovenfra fra Blender (`tools/blender/build_people.py`): mann med rød topplue, kvinne med skaut
  og forkle, gutt og jente med lyst hår, gammel mann med svart hatt og gammel kone med mørkt skaut. 8 retninger,
  gange, stillestående og arbeidsstilling; valgt person får gul kant. En figur er omtrent en halv rute (1,5 m) bred,
  og dalen kan zoomes inn til 48 piksler per rute. Vinduer har treramme med jernbeslag og
  knappene er planker (`tools/blender/build_ui.py`, felles tema for hele spillet).

## Grafikk, andre runde (designdokument v0.41)
- Bakken i dalen har teksturer fra Blender (`tools/blender/build_ground.py`): eng, barskogbunn, løvskogbunn, berg,
  lynghei, myr, strand, grus, jord, snø og vann. `shaders/terrain.gdshader` blander nabo-rutene med ujevne kanter,
  skyggelegger etter høyden og legger på storskala fargevariasjon; vannet er mørkere jo dypere havet er og beveger
  seg litt. Forekomstene farges ikke lenger inn i terrenget (de er skjult til de er utforsket).

## Grafikk, tredje runde (designdokument v0.47)
- Trær og steinblokker fra Blender (`tools/blender/build_trees.py`): løvtre, gran, bjørk og steinblokk i fire størrelser
  og fire varianter (varianten følger ruta), med skygge mot sørøst; atlaset har mipmaps. Byggene har tak fra Blender
  (`tools/blender/build_roofs.py`): torv, spon og skifer (steinvegger), sømløse langs mønet, med veggkant og skygge.
  Plassholderskriptet `tools/make_object_atlas.py` er fjernet.

## Grafikk, fjerde runde (designdokument v0.48)
- Åker og eng har sømløse teksturer fra Blender (`tools/blender/build_fields.py`, `game/assets/fields/`): brakk, sådd,
  grønn, moden, moden eng og slått eng; hver rute tegner sin del (koordinater mod 4). Varer og kyr er sprites
  (`tools/blender/build_items.py`, `game/assets/items_atlas.png`): tømmer, ved, kornsekker, stein, høy, ost og tørrfisk i
  fire mengder, og kyr i fire farger. Lagrene viser nå også høy, ost og fisk.

## Grafikk, femte runde (designdokument v0.49)
- Hesjer, bro, flom- og skredvoller og steingarden rundt gravplassen er sømløse striper fra Blender
  (`tools/blender/build_structures.py`, `game/assets/structures/`), i to retninger så skyggen faller mot sørøst.
  Hesja viser gras over så stor del som den er full, gult etter tørrheten. Gravene er sprites (`game/assets/graves.png`):
  fersk jordhaug i dødsåret, ellers grodd haug med trekors, bautastein eller jernkors. Ingen plassholdere står igjen i
  dalen utenom lik, tomter og små detaljer (stabbursstolper, fiskehjell, vimpel).

## M26 vannkraft: kvernhus (designdokument v0.50)
- Kvernhus ved bekk eller elv med fall (vannføring × helning ≥ 0,15, overlegget «Vannkraft»): møllerne henter korn og
  maler 5 korn til 6 mel, saktere ved lite fall (ned til 25 %), ikke om vinteren. Mel er mat, råtner ikke og lagres i
  lager, kornlåve og stabbur. Møllere som henter korn, spiser ved lageret når de er sultne (ellers sultet en møller i
  hjel på lange turer).

## M27 sagbruk og bord (designdokument v0.51)
- Sagbruk (3×2, 10 tømmer) ved bekk med fall, laget som et vasshjulsbygg likt kvernhuset: sagerne henter tømmer
  og sager 1 tømmer til 4 bord. Varen bord lagres på lageret.
- Byggevalget «Bordkledning» for tømmerhus (ikke steinhus): koster bredde × dybde × etasjer bord og litt mer arbeid,
  huset bruker 30 % mindre ved og holder 1,5 × så lenge. Tomta sier fra når den venter på bord eller mangler sagbruk.
  Lagringsformat 18; eldre lagringer lastes.

## M28 myrmalm og jern (designdokument v0.52)
- Malmgrop (2×2) graver myrmalm i myr (rikhet 0,25), og mye mer på en myrmalmforekomst utforskeren har funnet.
- Blesterovn (2×2, 6 stein) står hvor som helst og går hele året: 2 myrmalm blir 1 jern.
- Jern på lager gir jernverktøy: alt arbeid går 25 % raskere. Verktøyet slites, 0,004 jern per voksen per dag.
  Lagringsformat 19; eldre lagringer lastes. Ikke med: trekull/ved i ovnen, kobber, kleberstein, skifer og kalk.

## M29 jakt (designdokument v0.53)
- Jegerbu (2×2, 6 tømmer) i skog og fjell: viltet er snittet av elg + rein på utforsket land innen 15 ruter. Gir kjøtt,
  mat som ikke råtner og som lagres på lager og i stabbur. Jakt hele året.
- Hver kjøtt tar 1 % av viltet for alle jegerbuer innen 30 ruter; viltet vokser 2 % av avstanden tilbake per dag.
  Lagringsformat 20; eldre lagringer lastes.

## M30 lin og klær (designdokument v0.54)
- Linåker (som kornåker, men gir lin; 6 lin per rute) og vevstue (3 lin → 1 klær, uten vannkraft, 2 vevere).
- Klær på lager: folk mister varme 30 % saktere i kulda. Klærne slites 0,005 per person per kald dag.
- Lin og klær lagres på lager; nye varebilder fra Blender (linbunter og sammenbrettede plagg).
  Lagringsformat 21; eldre lagringer lastes.

## M31 sau og ull (designdokument v0.55)
- Sauefjøs (4×3, 12 sauer, 40 høy). Sauer kjøpes for 20 korn; en sau eter en femdel av ei ku om vinteren.
- Lam dag 60 (4 per 5 mette søyer, så langt det er plass), klipping dag 70: 2 ull per sau i stakken.
- Vevstua vever ull som lin (3 → 1 klær); den tar lin først. Lagringsformat 22; eldre lagringer lastes.

## Rettet etter første kjøring i Godot
- Forekomster i dalen: antallet fulgte bare kontinentets malmverdier, som er 0 i det meste av
  lavlandet, så startstedsdalene fikk 0 forekomster. Nå følger antallet forholdene i dalen selv
  (myr gir myrmalm, riktig berggrunn gir kobber/kleberstein/skifer/kalk) pluss et tillegg fra
  kontinentet. Omtrent 3 av 4 startstedsdaler får minst én forekomst; resten mangler myr og
  egnet berggrunn. Endringen gir andre daler enn før for samme seed.

## Gjenstår
- Generering i bakgrunnstråd, fargeskalaer og tegnforklaring på overlegg, grunnformer fra JSON.
- Dalkart: spillbarhetskontroll for startsteder, litt stripete bekkemønster i bratte fjordlier.

## Gjenstår etter M25
- Ny milepæl er ikke satt i designdokumentet (lista M0–M25 er ferdig). Flere byggevalg kommer etter hvert som Trygve spiller.
- Tetthet av forekomster (Trygve: for spredt, justeres senere); bruk av forekomster (gruvedrift); utforsking i nabodalene.
- Stormflo, jord- og steinskred; skredoverbygg.
- Egenskaper som endrer humøret; enkeltpersoner (ungdom) som flytter. Sykdom; mutasjoner og innavl. Jakt, båter.
  Flytte og oppgradere bygg.
- Lagringer med annen versjon avvises (ingen konvertering); kontinentkartets visning lagres ikke.
- Balansen sjekkes med balansebot-en (v0.96): `godot --headless --path game --script res://tests/balance_bot.gd -- --seeds=42,7,2026 --years=12 --check=1` (24 bygder, tre seeds, exit 1 når kravene ikke holder); juster ellers etter spilling.
- Plassholdergrafikk som gjenstår: hesjer, broer, voller og gravplassen tegnes fortsatt med `_draw`.

## Tre feil rettet, og balansen før M73 (24. desember 2026)
- **Rettet:** foreldreløse søsken kunne gifte seg i en datterbygd; skipet tok ikke tørrfisk og poteter; egenskapen «Stubborn» gjorde ingenting.
- **Målt på v1.08** med `village_check.gd -- --seeds=42,7,2026 --count=8 --years=35 --stats=1` (tallene M73 og M72 skal måles mot):

| Seed | Lever | Folk år 0 / 5 / 12 / 20 / 35 | Døde av sult / kulde | Inntekt | Markedsbygd | Handlet innen år 5 |
|---|---|---|---|---|---|---|
| 42 | 8 av 8 | 506 / 650 / 715 / 640 / 675 | 37 / 37 | 41 975 | 6 | 8 av 8 |
| 7 | 8 av 8 | 470 / 671 / 717 / 673 / 653 | 9 / 48 | 59 461 | 8 | 8 av 8 |
| 2026 | 8 av 8 | 502 / 707 / 731 / 625 / 665 | 6 / 37 | 51 555 | 8 | 8 av 8 |

## Meldinger og råd (M78, v1.15, 26. desember 2026)
Spilleren forsto ikke meldingen om kyrne og tinget. I lagringen var bygdeloven byttet elleve ganger på en uke etterpå: vinduet «Assembly» skilte ikke saken fra lovene.
Meldingene øverst på skjermen kan nå klikkes. «Events» (H) er historikken, lagres med bygda og forklarer hver melding. «Assembly» viser siste avgjørelse for seg og lovene for seg.
«Advice» (N) gir råd ut fra bygdas tilstand. Bare Godot-laget og tekst; simuleringen og lagringsformat 74 er uendret (historikken er en egen verdi sist i lagringsfila).
Test: `game/tests/messages_test.gd`.

## Rapporter fra spilleren (v1.14.2, 26. desember 2026)
Seks rapporter fra Ctrl+B, alle rettet. Se punkt 70 i designdokumentet og `docs/BUGS.md`. Lagringsformatet er uendret (74).
Test: `game/tests/pause_test.gd` (samme dal som spilleren) og `sots_sim_tests reports`.

## Små bygder over tid og teknisk opprydding (v1.14.1, 25. desember 2026)
- **Målt:** morbygda i ti år, så bryter slekta opp og den nye dalen følges i seks år (15 seeds, sjøveien og over land). Før: 3 av 30 døde ut,
  og i seed 15 frøs over 50 i hjel. Kommando: `daughter_check.gd -- --family=1 --mother=10 --years=6`.
- **Ved:** «hvor lenge veden rekker» var et snitt over alle hus. Nå er det dagen det første bebodde huset går tomt (`firewood_days_now`).
  Styreren, varslene, statistikken og hjelpen fra naboene bruker det. Seed 15: fra 95 frosne til ingen.
- **Modent korn:** styreren bemanner åkeren først når noe er modent i en liten bygd, og spilleren får varsel når ingen høster.
- **Følget:** minst fire arbeidsføre når de finnes (`daughter_adults`). **Brann:** halve vedstabelen følger familien.
- **GitHub:** `core.yml` hadde vært rød siden 8. desember. Sjekksummen for dalen gjelder bare MinGW (matematikkfunksjonene avrunder ulikt),
  andre systemer sammenlignes med slingring. `game.yml` bygger extension på Linux og kjører Godot-testene ved push til `main`, og
  balanse- og datterbygdsjekken om natta.
- **Varelistene:** `test_goods_lists` (kjernen) og `goods_test.gd` krever at hver ny vare er vurdert. **`sots_settlement.cpp`** er delt i seks filer.

## Slektens vei videre (M77, v1.14, 24. desember 2026)

- Når spillet slutter, eller etter ti år fra pausemenyen, kan slekta fortsette i en datterbygd, i en nabobygd der noen av dem bor, eller i en
  ny dal. Den gamle bygda får styrer og blir en av de andre bygdene på kartet: den kan besøkes og handles med, og tiden går der som før.
- Hver bygd er ett kapittel i slektsboka, med egne år, mål og poeng. Er hele slekta borte, sier ettermælet at det er siste siden.
- Prøvd: alle tre valgene etter hverandre, lagring og lasting, og en kopi av spillerens bygd overlatt til styreren (48 folk ble 133 på seks år).

## Saker på tinget (M76, v1.13, 24. desember 2026)
- **Én sak i året** kan reises dag 161, og avgjøres på tinget dag 171: arvestrid, beite på enga, farsott i landet, skogen, veien ut, fattigfolk,
  skolen og kornlån. Bare saker det er grunn til, og samme sak tidligst hvert fjerde år. PC-styrte bygder får ingen.
- **Tinget-vinduet** viser saken, de to valgene med virkning og hvor mange husstander som er for hvert, og det som gjelder nå. Uten valg avgjør flertallet.
  Går spilleren mot flertallet, får taperne −6 humør i 60 dager.
- **To lover samtidig** når bygda har tingstue.
- **Målt** med saker i alle bygdene, avgjort av flertallet (`village_check.gd -- --cases=1`): sak omtrent tre av fire år. Beite, arvestrid og skole er
  vanligst; fattigfolk og kornlån kommer bare i vanskelige tider. 24 av 24 bygder lever.
- **Balansen:** PC-bygdene er uendret over 35 år (de får ingen saker). Med saker i alle bygdene i 35 år: folk 2056 → 2061, sult 28 → 33, kulde 157 → 179.
  Botens bygder over 12 år: 24 av 24 lever, 69 døde av sult og kulde mot 46 i v1.12 (0,24 per bygd og år, krav 1,5), med 14 % flere folk.
- Lagringsformat 73.

## Vennskap og uvennskap (M75, v1.12, 24. desember 2026)
- **Forhold:** hver voksen husker opptil seks andre. Arbeidskamerater og naboer blir venner over tid, og den som slukker brannen eller kommer i
  gravfølget, blir godt likt. Arvestrid, brann som smitter og krangel gir nag. Jul og felles gravferd kan gi forsoning.
- **Virkning:** en venn gir +3 humør, en uvenn i nærheten −4. Folk gifter seg helst med den de liker best, og aldri med en uvenn.
- **Personvinduet** viser «Friends» og «At odds with» med grunnen. Krangel og forsoning står i loggen, krøniken og bygdeboka.
- **Rettet feil fra M40:** kirke, lov, vinduer, røyk, pynt, høytider, brann, sykdom, kår og nytt fra byen sto som humørgrunner, men flyttet aldri humøret.
- **Startsiden** viser versjonen tydelig nede til venstre.
- **Målt over 35 år** mot v1.11: 24 av 24 lever, folk 2047 → 2056, sult 29 → 28, kulde 162 → 157, inntekt 139 817 → 130 198, markedsbygder 21 → 20.
  Snitthumøret er rundt 0,85. Per bygd: 48 vennepar, 1–3 krangler i året, 0–4 uvennepar om gangen. Ekte uvennskap er altså sjeldent.
- Lagringsformat 72. I eldre lagringer kjenner ingen hverandre ennå.

## Jord som slites (M74, v1.11, 24. desember 2026)
- **Jorda:** hver åker har jord fra 40 til 100 %. Samme vekst år etter år sliter, og brakk, vekstskifte og gjødsel hviler den. Korn sju år på rad
  uten gjødsel gir 64 % av full avling.
- **Vekst per åker:** Grain, Potatoes, Flax, Fallow eller Rotate i byggvinduet. Et bytte gjelder fra neste såtid, eller straks når åkeren er urørt.
- **Rotate** skifter selv. Høyst en tredel av åkrene hviler samtidig, og høyst halvparten får samme matvekst. Bygdestyreren bruker den.
- Overlegget «Soil (fields)», og varsel første gang jorda på en åker går under 60 %.
- **Målt over 35 år** mot v1.10: 24 av 24 lever, folk 2109 → 2047, sult 28 → 29, kulde 151 → 162, inntekt 133 903 → 139 817, markedsbygder 20 → 21.
- Lagringsformat 71. Eldre lagringer beholder veksten sin og starter med uthvilt jord.

## Slekt og nabohjelp mellom bygdene (M72, v1.10, 24. desember 2026)
- **Flytting og giftermål:** familier flytter til en nabobygd med ledig hus, og ungdom gifter seg på tvers. Gener, ferdigheter,
  historie og slekt følger med. De går til dalkanten og er på reise i flere dager.
- **Nabohjelp:** en bygd som har mat eller ved til under 30 dager, spør en nabo. Spilleren svarer i handelsvinduet og kan selv trykke
  «Ask for help» på kartet. Hjelpen bæres eller kjøres etter reglene i M73. Flyktninger ber om å få komme etter brann.
- **Målt over 35 år** (`village_check.gd -- --seeds=42,7,2026 --count=8 --years=35 --stats=1`), mot v1.09: 24 av 24 lever, folk 2057 → 2109,
  sult 39 → 28, kulde 137 → 151, inntekt 134 599 → 133 903, markedsbygder 21 → 20. 5–8 giftermål på tvers per bygd og tiår,
  15–29 husstander flyttet per seed.
- **Verdt å vite:** ingen ba om hjelp i løpet av de 35 årene. Styreren holder lagre for flere hundre dager, så nøden oppstår nesten bare
  etter brann eller katastrofe. Nabohjelpen er derfor bare prøvd i testene (`sots_sim_tests kin`, `kin_test.gd`).
- En lagring fra format 37 lastes, lever et år videre og kan lagres på nytt. Lagringsformat 70.

## M73 fase E: grensesnittet, og M73 er ferdig (v1.09, 24. desember 2026)
- Handelsvinduet viser hva som er klart og hva som mangler for hver stor ting, med «Show me» og «Build the road to …». Veiverktøyet gir grønt
  omriss til bygg nær nok veien, varene ligger synlig ved bua og kaia, og innføringen har fått ett råd. Lagringsformatet er uendret (69).
- **Målt over 35 år**, mot fase D: 24 av 24 lever, 2057 folk (2081), sult 39 (36), kulde 137 (128), inntekt 134 599 (138 374),
  21 markedsbygder (22), 23 av 24 handlet innen år 5 (23), 22 av 24 har vei til et tettsted innen år 15. Frakten tar 1,0–1,5 % av arbeidstida.
- **M73 samlet**, mot v1.08: folk 1993 → 2057, sult 52 → 39, kulde 122 → 137, inntekt 152 991 → 134 599, markedsbygder 22 → 21.
  Bygdene tjener altså 12 % mindre, fordi varene må fraktes.

## M73 fase D: driftekar, skip mellom bygdene og datterbygder (24. desember 2026)
- Dyr kjøpt for korn kommer med en driftekar (`settlement_drover.cpp`). Skipet mellom egne bygder tar det folk har båret til naustet eller
  kaia. En datterbygd over land får med det folk, hester og vogner kan bære. Lagringsformat 69.
- **Rettet i styreren:** under 16 folk rydder han åkeren først og bygger ett hus om gangen. Før døde 9 av 32 datterbygder ut det første
  året (3 av 16 sjøveien, 6 av 16 over land), nå ingen (`tests/daughter_check.gd`).
- **Målt over 35 år**, mot fase C: 24 av 24 lever, 2081 folk (1950), sult 36 (34), kulde 128 (138), inntekt 138 374 (134 558),
  22 markedsbygder (22), 23 av 24 handlet innen år 5 (24). Frakten tar 1,1–1,6 % av arbeidstida.

## M73 fase C: vei ut av dalen (24. desember 2026)
- Fra kontinentkartet sendes 2–6 personer ut for å bygge landevei til et tettsted (`settlement_roadout.cpp`, `roads_out.gd`). Lagringsformat 68.
- **Feil rettet:** veien inne i dalen stanset 200–300 ruter fra bygda, fordi hver rute var en egen tur hjemmefra. Nå legges rute etter rute.
- **Målt over 35 år**, mot fase B: 24 av 24 lever, 1950 folk (2074), sult 34 (54), kulde 138 (145), inntekt 134 558 (125 912),
  22 markedsbygder (18), alle handlet innen år 5. 22 av 24 bygder har vei til et tettsted innen år 15 (de fleste lå ved landevei fra før;
  17 km er bygd). Frakten tar 1,1–1,7 % av arbeidstida.

## M73 fase B: store ting krever vogn på vei eller slede (24. desember 2026)
- Ovn, slåmaskin, rive, treskeverk, plog og vogn kjøpes bare når bygda kan få dem hjem, og handelsvinduet viser hva som mangler.
  På snø trekker hestene slede; over 1 m går de saktere, og ved 2 m settes lasset igjen. Lagringsformat 67.
- **Målt over 35 år**, mot fase A: 24 av 24 lever, 2074 folk (1950), sult 54 (61), kulde 145 (159), inntekt 125 912 (133 072),
  18 markedsbygder (18), alle handlet innen år 5. Frakten tar 1,3–2,2 % av arbeidstida.

## M73 fase A: last ved bua og kaia (24. desember 2026)
- Det som kjøpes og selges, ligger ved handelsbua, kaia eller naustet og bæres til og fra lagrene (`settlement_cargo.cpp`). Handelen over
  land gjøres i tettstedet med det den reisende har med. Byggvinduet viser hva som ligger der. Lagringsformat 66.
- **Styreren:** velger ikke lenger en annen bygd for varer han ikke har råd til (100 av 138 slike turer gikk tomme), og legger mer åker
  når maten rekker kort.
- **Målt over 35 år** (samme sjekk som under), mot fase 0: 24 av 24 lever, 1950 folk (1976), sult 61 (75), kulde 159 (130), inntekt
  133 072 (148 118), 18 markedsbygder (23), alle handlet innen år 5. Frakten tar 1,4–2,5 % av arbeidstida. Handelen gir altså litt mindre
  og bygdene når siste trinn noe seinere. Uten den ekstra åkeren var tallene 145 771 og 20, men da sultet 59 i hjel i én bygd.

## M73 fase 0: snødybde etter nedbør (24. desember 2026)
- Snøen har to tall: vannet i den (`swe_`, mm) og dybden. Nedbøren regnes i millimeter. Lagringsformat 65.
- `snow_check.gd` måler snøen per region. Flatbygdene og nordkysten stemmer med tabellen i `docs/SPEK-M73-M77.md` (største dybde 137 og
  121 cm i median).
- **Målt over 35 år** (samme sjekk som under): 24 av 24 lever, 1976 folk (1993 før), sult 75 (52), kulde 130 (122), inntekt 148 118
  (152 991), 23 markedsbygder (22), alle handlet innen år 5. Seed 42 står for det meste av økningen i sult.

## Ånden når noen dør (M71, v1.08)
- `death_spirits.gd` og `spirit.gdshader`: en ånd i svart røyk over den døde, og kameraet glir dit. Av og på i pausemenyen
  («Move the camera to deaths»). Bare visning; lagringsformatet er uendret (63). Test: `spirit_test.gd`.

## Kai, og det som gjensto fra v1.06 (M70, v1.07)
- **Kai** (`kai`, nr. 49): en `bridge` med `quay`, fra stranda og ut i havet. Skipet kommer hver 10. dag og tar 300 varer hver vei.
- **PC-styrte bygder** bygger kolmile, smie, gjestgiveri og kai (ved sjøen), og kjøper jern til smia. Veien kan starte på alle sider av sentrum:
  Granbygd (seed 2026) fikk aldri vei fordi startpunktet lå over elva.
- **Kjøpmannen** går fra skipet, over kaia og til handelsbua.
- **Trinnene:** `stage_check.gd` spiller startstedene fra dag én. Folkekravene er senket (kirkested 70, markedsbygd 85); 13 av 16 steder
  når markedsbygd på 20 år.
- **Ikke prøvd:** ingen av de PC-styrte bygdene på de tre testkartene ligger ved sjøen, så styrerens kai er bare dekket av kjernetesten.

## Oppdrag, trinn, kartliv og ressurslinje (M66–M69, v1.06)
- **Oppdrag:** tettstedene ber om varer bygda lager selv. Ja eller nei i handelsvinduet; 1,7 × verdien, frist, bedre eller dårligere forhold.
- **Trinn:** Hamlet, Village, Parish og Market village med krav og framdrift i målvinduet. Village låser opp gjestgiveriet; Market village har høstmarked.
- **Kartet:** smeden ved ambolten, hest foran plog, slåmaskin og rive, dampskipet ved handelsbua, boder under høstmarkedet.
- **Ressurslinja:** ikoner med tall, rødt når mat eller ved ikke rekker 30 dager, valgfritt innhold (knappen «...»).
- Lagringsformat 63 (eldre lagringer lastes; trinnene de har krav på, nås ett om dagen).

## Handel mellom bygdene, folketall over lang tid og savnede (v1.05)
- **Handel:** bygdestyreren velger en annen bygd når varene passer, ellers tettstedet, og kjøper det bygda mangler. Handelsbua trenger ikke bord.
- **Feil rettet i spillet:** en jobb for langt unna (for eksempel et lik langt ute om vinteren) gjorde hele bygda ledig, og husene slapp opp for ved;
  folk regner nå med omveier når de skal hjem for mat og varme; handelsturer som ikke fant vei til dalkanten, ble betalt, men aldri fullført.
- **Folketall:** styreren holder ledige hus til unge par og innflyttere. Langtidssjekk: `village_check.gd -- --seeds=42,7,2026 --years=35 --stats=1`.
- **Savnet:** den som dør langt fra gården uten vitner, blir liggende til noen tilfeldig går forbi og tar restene med hjem.
- Lagringsformat 62 (eldre lagringer lastes).

## Kjøpmannens varer og smia (M65, v1.04)
- **Kjøpmannen:** egen del i handelsvinduet med glass, ovn, slåmaskin, hund, hesterive, stålplog og treskeverk: virkning, pris og antall
  man vil ha. Varene hentes med handelsturen eller kommer med dampskipet. Billigst i administrasjonsstedene.
- **Smia:** én smed gjør jern og kull til håndverktøy (33 % raskere arbeid) og hestesko. Smeden stopper når bygda har nok.
- Eldre lagringer: en ferdig smie får plass til én smed, som spilleren setter selv. Lagringsformat 61.

## Innføring for nye spillere (M64, v1.03)
- Vinduet «First steps» nede til høyre: 11 steg fra valg av sted til mer lagerplass, med framdrift, «Show me» og «Skip», og råd når noe skjer første gang.
- Av og på i «New game», i vinduet («Turn off tips») og i pausemenyen; valget huskes. Vises til og med år 3, ikke i datterbygder eller på besøk.

## Andre bygder, styrt av PC-en (M63, v1.02)
- **Bygdene:** 0, 4, 8 (standard), 12 eller 16, valgt under «Advanced map settings». De er ekte bosettinger uten dalvisning,
  regnes ut i flere tråder og grunnlegges når spilleren grunnlegger sin første bygd (0–3 år gamle da).
- **Bygdestyreren** (`settlement_steward.cpp`) bygger, bemanner, prioriterer, legger vei og handler. Kan slås på i egne bygder i tinget.
- **Kartet:** grønne markører med folketall, panel med hvordan det går, og «Visit». På besøk ser man alt, men kan ikke gi ordre.
- **Handel:** bygdene kjøper det de mangler og selger det de har til overs; varene flyttes på ordentlig.
- **Målt (i5-11600K):** 16 bygder: 0,5 ms per tick til sammen, 11 s å grunnlegge, 3,2 GB minne på det meste, lagring 64 MB.
- **Styrersjekken** (`village_check.gd -- --seeds=42,7,2026 --count=8 --years=12`): 24 av 24 bygder lever etter 12 år; 11 av dem har solgt varer.
- **Feil funnet og rettet i spillet:** folk gikk 200 ruter rundt ei elv etter én stokk (`long_detour`), og veiarbeidere langt ute
  sultet i hjel (`trip_too_hungry`, niste til veiarbeid).

## Stier, veier og tettsteder (M60–M62, v1.01)
- **Stier:** folk sliter bakken der de går, stien blir lettere å gå på og trekker til seg flere; den gror igjen når den ikke brukes.
- **Veier:** «Road» under «Travel and protection»: dra fra A til B, arbeidsfolk bygger. Dobbel gangfart. «Remove road» fjerner.
- **Kløvsal og vogn:** med hest bærer folk 2 × og 5 × så mye (vogna bare langs vei). Bygg: salmaker og vognmaker.
- **Tettsteder:** rundt 30 per kontinent med landeveier og dampskipsleder. Handel med dampskip fra handelsbua ved sjøen, eller egne
  turer fra en handelsbu ved en vei i innlandet; tettstedet velges i handelsvinduet. Tjenester: lege, postkontor, sorenskriver, bank.
- Lagringsformat 59 (eldre lastes; veiene i dalen legges på ledige ruter).

## Grensesnitt som nybygger-arbeidet (M3) kan bygge på
- Dalen (`sots::Valley`, i Godot `SotsValley`): `height_m`, `slope`, `ground` (hav, innsjø, elv,
  berg, tynt jordlag, morene, leire, elveslette, myr, strand, isbre), `vegetation`, `tree_density`,
  `fertility`, `deposit`, `stone`, `peat`, `fish`, `reindeer`, `elk`, `grow_days`, `t_summer`, `t_winter`.
- Målestokk: 1 rute = 3 m. Et hus ca. 2–4 ruter, en åker 20–60 ruter.
- All simulering skal ligge i `core/` (C++), deterministisk med `sots::Pcg32`.
