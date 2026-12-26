# Song Of The Soil – Designdokument v1.11

*Sist oppdatert: 24. desember 2026. Hovedkopien ligger i Claude-prosjektet «Song Of The Soil»; hold denne i takt.*

## Visjon

En bybygger i 2D sett ovenfra, inspirert av Songs of Syx, men mye mindre. Du leder et lite samfunn som skal overleve og vokse i et nordisk landskap. **Hovedmotstanderen er naturen, ikke fiender.** Nybyggerne er ekte personer med navn, egenskaper og familier, som fører arv og slekt videre gjennom generasjoner.

## Grunnpilarer

Alle nye ideer måles opp mot disse seks. Passer en idé ikke inn i minst én av dem, blir den ikke med.

1. **Landskapet bestemmer.** Høyde, helning, jordsmonn, klima og vann avgjør hva som kan bygges hvor. Hver region og hver dal skal kjennes forskjellig.
2. **Året er en syklus.** Sommeren er kort og hektisk, og vinteren er lang og nådeløs. Alt handler om å forberede seg til mørketida.
3. **Indirekte styring.** Du gir bygg, soner og prioriteringer, og nybyggerne gjør jobben selv. Du styrer aldri én enkelt person.
4. **Slekt og arv.** Nybyggerne har navn, egenskaper og familier. Egenskapene går i arv gjennom et gensystem, slik at samfunnet endrer seg over generasjoner.
5. **Lesbart kaos.** Mange små folk i sving, men spilleren skal alltid kunne se hvorfor noe går galt.
6. **Lite og ferdig framfor stort og halvferdig.** Det er bedre med én dal som fungerer enn et kontinent som ikke gjør det.

## Kjernesløyfe

> Les landskapet → velg bosted → plasser soner og bygg → nybyggerne høster, produserer og lagrer → årstiden skifter → overlev vinteren → familier vokser og nye generasjoner arver egenskaper → ekspander oppover og utover

## Med i første spillbare versjon (MVP)

- **Kartgenerator (første steg):** Prosedyregenerert kontinent og dalkart fra seed, med ressursoverlegg. Ingen folk eller bygg i dette steget. Se kapittelet *Kart og kartgenerering*.
- **Nybyggere:** 10–50 stykker med tre behov: **mat**, **varme** og **husly**.
- **Personer:** Navn, kjønn, alder, 2–3 egenskaper og familierelasjoner (foreldre, partner, barn). Barn fødes inn i husholdninger og arver egenskaper etter en enkel regel.
- **Ressurser:** Tømmer, ved, korn, mat og stein.
- **Bygg:** Tømmerhogst, vedskjul, åker, kornlåve og stabbur, bolighus (tømmerhus), steinbrudd og lager.
- **Årstider:** Vår, sommer, høst og vinter. Åkeren gir bare avling om sommeren og høsten, og vedforbruket øker om vinteren.
- **Tap:** Alle nybyggerne dør eller flytter.
- **Grensesnitt:** Byggemeny, ressursoversikt, kartoverlegg, et infopanel for hver nybygger og et enkelt slektstre.
  Byggemenyen og planvinduet viser bare bygg og valg bygda kan skaffe materialene til (v0.72): stein krever et ferdig
  steinbrudd eller stein på lager, bord et ferdig sagbruk eller bord på lager (kjøpt eller fra skip).

## Ute av MVP (parkert, ikke glemt)

- Fullt gensystem med mange gener, dominans og mutasjoner. Datamodellen bygges for det allerede i MVP.
- Prospektering: leting etter skjulte ressurser (malm, fiskeplasser) – malm kom i M33, fiskeplasser (bankene) i M34
- Fiske og båter: båter, fiskebanker og skreifiske (fiskebu fra land kom i M14) – kom i M34
- Flere husdyr enn kyr (geit, sau, gris, hest), slakt og ull; skinn og pels fra jakt (jakt kom i M29, sau og ull i M31) – resten kom i M35
- Naturfarer: stormflo, jord- og steinskred (flom og snøskred kom i M17, uår i M18) – kom i M36
- Utforsking i nabodalene (utforskeren i dalen kom i M22) – kom i M37
- Bosetting i flere regioner, skipstrafikk mellom dem – kom i M38
- Handel med nabolandet over riksgrensen – kom i M39
- Handel, diplomati og krig
- Sosiale klasser, religion og politikk – en lett utgave kom i M40

## Tid og kamera

Begge deler kopierer Songs of Syx.

- **Kamera:** Rett ovenfra (ortografisk), 2D. Ingen skrå vinkel. Dybde og volum kommer fra lys og skygge i spritene (eventuelt normal maps senere).
- **Zoom:** Fra oversikt over hele dalen og ned til enkeltpersoner.
- **Tidsskala:** Komprimert år med fire årstider og flere hastigheter (pause, 1×, 3×, 10× osv.). Et år ved 1× skal ta omtrent 15–25 minutter.
- **Aldring:** Livsløpet komprimeres slik at en generasjon går på noen timers spill. Det er nødvendig for at familier og arv skal bli synlige. De eksakte tallene justeres under testing.

## Kart og kartgenerering

### Prinsipp
Realisme kommer av å simulere **årsakene** i landskapet, ikke av tilfeldig støy. Ressursene følger av geologi, vann og klima, og blir dermed troverdige og lesbare. Unntakene er grunnformen (valgt fra en liste), spesialformasjonene og fiskebanker og gyteplasser, som plasseres tilfeldig med en kvalitetsverdi.

### To nivåer (som i SoS)
- **Kontinentkart:** Grovt kart over hele kontinentet. Hver rute har høyde, klima, geologi og biom.
- **Dalkart:** Når spilleren bosetter seg i en rute, genereres et detaljert kart ut fra rutens egenskaper og naboene. Nivåene henger sammen uten at hele kontinentet simuleres i full oppløsning.

### Fjellene og terrengprofilen
- **Profil vest–øst:** Bratt stigning fra fjordene opp til fjellplatået, så en **slak, gradvis senkning** østover over 100–150 km ned til nivået i Flatbygdene (ca. 200–300 moh). Skråningen er konkav: den flater ut mot lavlandet. Ingen stup på østsiden.
- **Fjellplatå er standard.** Hovedfjellet er et avsleppet platå (ca. 1000–1400 moh) med bølgende overflate, avrundede topper, daler og mange småvann skurt ut av isen. Kanten mot vest er bratt og kløyvd av fjorder.
- **Alpine tinder bare i nord** (Nordland-typen), med en myk overgang fra platå til tinder. Isbreer på de høyeste delene.
- Fjellbeltet følger vestkysten uansett grunnform, og ligger nær vestkysten slik at Flatbygdene får store lavland.
- Elvene på østsiden skjærer lange dalfører ned skråningen.

### Grunnformer
Seed velger én av seks forhåndsdefinerte grunnformer for kystlinjen. Kontrollpunktene får tilfeldig slingring, og støy legges oppå, slik at samme grunnform aldri blir helt lik. Vridningen av terrenget er dempet slik at grunnformen tydelig preger kartet.

| Grunnform | Kjennetegn |
|---|---|
| **Rett kyst** | Vestkyst omtrent nord–sør, nordkyst øst–vest |
| **Diagonal** | Kysten går fra sørvest mot nordøst, fjellet følger skrått |
| **Stor bukt** | En stor havbukt skjærer dypt inn i vestkysten |
| **Sørvesthalvøy** | Lang halvøy som stikker ut mot vest-sørvest |
| **Nordkapp** | Tydelig halvøy som stikker langt nordover |
| **Smal midje** | Vestkysten buer kraftig innover på midten, landet blir smalt |

Grunnform kan også velges manuelt (for testing og egne kart).

### Spesialformasjoner
Hver formasjon har en egen sannsynlighet, og et kart kan få ingen, én eller flere:

| Formasjon | Sannsynlighet | Beskrivelse |
|---|---|---|
| **Øygruppe (Lofoten-type)** | 60 % | Se under. Hører til Nordkysten. Skreien gyter her. |
| **Skjærgård** | 50 % | Tusenvis av holmer og skjær på en grunn strandflate langs en del av vestkysten. Tettest inntil land, glisnere utover. |
| **Store innsjøer** | 60 % | 1–3 lange, smale innsjøer i Flatbygdene (som Mjøsa). Gir ferdselsåre og sentrum for bygder. |
| **Høyfjellsvidde** | 50 % | Ekstra stor og flat vidde øst for hovedfjellet med mange småvann, i tillegg til det vanlige platået. Myke kanter. Snaufjell, rein og lite annet. |

Ideer til senere spillmekanikk: skjærgården gir skjermet seilled og godt kystfiske men er farlig for store skip; innsjøene gir transport om vinteren på isen; vidda er reinens og jegerens land og en hard ferdselsvei mellom øst og vest.

### Øygruppen – laget ved erosjon
Øygruppen bygges slik naturen gjorde det, ikke som enkeltøyer satt på rad:
1. En lang, uregelmessig fjellrygg stikker sørvestover fra fastlandet. Den er bredest innerst, smalner utover og slynger seg litt.
2. 3–6 isbre-sund skjærer på skrå tvers over ryggen med ulik avstand og bredde. Omtrent 70 % går helt gjennom (sund), resten stopper halvveis (fjorder og bukter).
3. Holmer og skjær ligger igjen langs kantene, og den vanlige erosjonen former resten.

Resultatet varierer: noen ganger én stor øy med små rundt, andre ganger en buet halvøy med fjorder, eller flere middels store øyer. Innenfor ligger et skjermet fjordhav (som Vestfjorden).

### Kartets form og riksgrensen
- **Hav bare i vest og nord.** Landet fortsetter østover og sørover ut over kartkanten.
- **Riksgrense** i øst og sør, med en litt slynget linje. Utenfor ligger **nabolandet**, som vises nedtonet og ikke er spillbart. Elver kan renne ut over grensen.
- Statistikk, startsteder og ressurser regnes bare innenfor grensen.

### Generering lag for lag
1. **Høyde:** Grunnform, øygruppe og skjærgård gir kystlinjen. Fjellplatå (alpint i nord) med asymmetrisk profil, fraktal støy og et svakt fall østover.
2. **Isbreer og erosjon:** Enkel istidssimulering og elveerosjon. Et eget fjordtrinn graver dalene som drenerer vestover under havnivå.
3. **Etter erosjonen:** Småvann skures ut på platået. Høyfjellsvidde og store innsjøer legges inn.
4. **Vann:** Regn renner nedover terrenget (flow accumulation). Elver der mye vann samles, innsjøer i forsenkninger og fosser der det er bratt.
5. **Klima:** Temperatur fra breddegrad og høyde (om vinteren 1 °C per 100 m, og havet – Golfstrømmen – varmer kysten etter avstanden til havet, også bak kystfjellene; v0.85). Nedbør med vestavind som regner ut mot fjellene, og regnskygge i øst. Snødybde fra temperatur og nedbør.
6. **Jordsmonn:** Elvesletter og marin leire gir rik jord, morene middels jord, flate våte områder blir myr og bratte høyder blir bart fjell.
7. **Vegetasjon:** Løvskog lavest, så furu og gran, bjørk ved tregrensen og snaufjell og isbreer over. Tregrensen synker mot nord.
8. **Geologi og ressurser:** Bergartsområder gir ulik stein og malm. Myrmalm i myr, kleberstein, skifer og kobber i fjell, torv, rein på fjellet og elg i skogen.
9. **Fiske:** Se under.
10. **Regioner:** Følger hovedvannskillet. Vann som renner vestover hører til Fjordlandet, vann som renner østover til Flatbygdene, og nord er Nordkysten. Flatbygdene får aldri kyst.

### Fiskeressurser
Eget ressurskart for fiske, med verdier fra 0 til 1:
- **Kystfiske:** Grunt vann nær land, bedre mot nord.
- **Fjordfiske:** Beskjeden verdi inne i fjordene.
- **Fiskebanker:** 9–14 stykker, plassert tilfeldig på grunt vann et stykke fra land. Hver har en **kvalitet** (0–1), flere og bedre mot nord.
- **Gyteplasser for skrei:** 3–5 stykker på nordkysten, helst ved øygruppen. Svært rike, men bare om **vinteren (februar–april)**.
- **Lakseelver:** Elvemunninger i Fjordlandet og på Nordkysten.

### Ressursoverlegg
Hvert lag kan vises som eget overlegg: høyde, helning, nedbør, vintertemperatur, vekstsesong, snømengde, fruktbarhet, dyrkbarhet, skogtetthet, mineraler, vilt, vannkraft og fiske. Spilleren skal kunne lese landskapet før bostedet velges.

### Spillbarhetskontroller
- Hvert startsted har jord, skog, vann og stein innenfor rekkevidde, og ligger innenfor riksgrensen. Dalen til
  startstedet har dyrkbar jord, skog og stein innen 600 m og vann innen 1,2 km fra midten (kontinentet krever vann
  høyst to ruter unna startstedet).
- Minst to foreslåtte startsteder i hver region.
- Flatbygdene har ingen kystruter, og klart mest dyrkbar jord av regionene.
- Hver region har minst én sterk ressurs de andre mangler, slik at handel blir nødvendig.
- Alle havner kan nås med skip.
- Samme seed gir alltid samme kart, slik at kart kan deles og feil kan reproduseres.

### Prototype
Python-prototypen ligger i `prototype/mapgen.py`. Den lager kontinentkart, overlegg, fiskekart og statistikk (JSON) fra en seed på ca. 20 sekunder. Valg kan tvinges: `--shape`, `--lofoten ja|nei` og `--features alle|ingen|<liste>`. `--shapes-sheet` lager et oversiktsbilde av alle grunnformene.

## Dalkartet (M2)

Dalkartet er der spillet foregår. Spilleren kan bosette seg på **hvilken som helst landrute**; startstedene på kontinentet er bare forslag.

### Størrelse og målestokk
- **3×3 km** (3×3 kontinentruter rundt valgt rute), **1000×1000 ruter à 3 m**.
- Et vanlig hus blir 2–4 ruter, en åker 20–60 ruter på hver led. Nær Songs of Syx i følelse.
- Deterministisk: samme verden og samme rute gir alltid samme dal.

### Arv fra kontinentet
- **Høyde:** kontinenthøyden (Catmull-Rom-interpolert) pluss detaljer der amplituden følger lokalt relieff: store former (~1 km), mellomstore (~200 m) og avslepne knauser (rundsva, ~150 m). Flatere dalbunn langs store elver.
- **Innsjøer** på kontinentet blir forsenkninger med omtrent samme vannflate.
- **Elver:** vann fra kontinentruter utenfor som renner inn i dalen, kommer inn ved kanten med kontinentets vannføring. Bare havet og stedene der kontinentets vann renner ut av dalen er utløp, så elvene følger samme løp som på kontinentet.
- **Klima:** temperatur, nedbør og vekstsesong fra kontinentet, korrigert for lokal høyde (6,5 °C per km om sommeren, 10 °C per km om vinteren).
- **Geologi, myr, skog, fisk og vilt** fra kontinentet, med uregelmessige grenser.

### Lokal forming
- Kort elveerosjon i full oppløsning (5 runder): bekker graver små daler, groper fylles delvis. Dempet i bratte lier.
- Elver og bekker får bredde etter vannføring (bekk 1 rute, stor elv 20+ ruter). Innsjøer: forsenkninger dypere enn 1 m og større enn ca. 0,15 ha.

### Lag i dalkartet
| Lag | Innhold |
|---|---|
| **Grunntype** | hav, innsjø, elv, berg, tynt jordlag, morene, leire, elveslette, myr, strand, isbre |
| **Jorddybde og fruktbarhet** | Elveslette og leire best, morene middels, tynt jordlag og myr dårlig. Fruktbarhet tar med vekstsesong og helning |
| **Vegetasjon** | løvskog, barskog, bjørkeskog, eng, lynghei, myrvegetasjon, isbre, med skogtetthet (tømmer) |
| **Forekomster** | myrmalm (i myr), kobber, kleberstein, skifer, kalk som avgrensede forekomster med rikhet. Antallet styres av kontinentets malmverdier. Omtrent halvparten ligger skjult under jorda (M33) |
| **Stein og torv** | Brytbar stein på berg og tynt jordlag, torv i myr |
| **Fisk og vilt** | Fisk i hav (fra kontinentet), innsjøer og større elver (laks). Rein og elg fra kontinentet |

## Kontinentet

Et **kompakt, oppdiktet kontinent** inspirert av norske landskap, ikke en kopi av Norge. Regionene ligger tett nok til at samhandling er overkommelig.

| Region | Inspirasjon | Styrker | Svakheter |
|---|---|---|---|
| **Fjordlandet** | Vestlandet | Kortere og mildere vintre, mye vannkraft (sagbruk, kverner), fjordfiske og laks | Bratt, lite og spredt dyrkbar jord |
| **Flatbygdene** | Østlandet | Rikt og flatt jordsmonn, store åkre, store skoger, lange dalfører | Kalde og snøtunge vintre, **ingen kyst og intet havfiske** |
| **Nordkysten** | Nord-Norge | Rikt fiske: fiskebanker, skrei ved øygruppen, tørrfisk som handelsvare | Svært kort vekstsesong, mørketid, lite korn |

- Regionene er avhengige av hverandre: korn går nordover og vestover, fisk sørover og innover i landet, og plank og mel fra Fjordlandet.
- **Skipstrafikk** binder Fjordlandet og Nordkysten sammen. Flatbygdene må nå havet over land, over fjellet eller via nabo-regionene.
- Regionene oppstår av vannskillet og klimaet, ikke tegnet inn for hånd.
- Første bosetting skjer i Fjordlandet.

## Nybyggere

### Behov og arbeid
- Hver nybygger har behov, et yrke (tildeles av bygget de jobber i) og en enkel tilstand: *jobber, bærer, spiser, sover, fryser*.
- Behovene styrer prioriteringene. Den som er sulten, går og spiser før vedkomne fortsetter å jobbe.

### Identitet
- **Navn:** Fornavn fra en norrøn/gammelnorsk navneliste. Etternavn som patronym (Olavsson/Olavsdotter) og/eller gårdsnavn etter bostedet.
- **Egenskaper:** For eksempel sterk, utholdende, flink med hendene, nøysom, frisk, kortlivet og trassig. Egenskapene påvirker arbeidstempo, matbehov, sykdom og humør.
- **Familie:** Foreldre, partner, barn og søsken lagres som relasjoner. Husholdninger bor sammen; har et hus ledige senger, flytter husløse husholdninger inn som innerster. Dødsfall i nær familie påvirker humøret.

### Gensystem
- Hver person har et lite genom: et sett gener med to alleler hver, ett fra hver forelder.
- Gener gir **anlegg**, ikke garantier. Uttrykket påvirkes av oppvekst, for eksempel mat i barndommen.
- **MVP:** 4–6 gener med enkel dominant/recessiv arv.
- **Senere:** Flere gener, mutasjoner, innavlsrisiko i små og isolerte samfunn, og regionale trekk som utvikler seg over tid.
- **M32 (v0.57):** Hvert gen har en dominans: *recessivt* (egenskapen bare med to like anlegg, «aa»), *dominant*
  (ett anlegg er nok) eller *rangert* (utseende: det sterkeste anlegget vises, f.eks. mørkt hår over lyst over rødt).
  Nye gener: utholdenhet (går raskere), nøysomhet, en sjelden arvelig svakhet (sykelig: tåler sult og kulde dårligere
  og blir seinere frisk), hårfarge og øyefarge. Grunnleggerne og innflytterne trekker anleggene etter frekvenser som
  varierer med regionen (Nordkysten mørkere, Fjordlandet flere rødhårede). Ved hver fødsel kan et anlegg mutere (sjelden).
  Søskenbarn kan gifte seg; i en liten bygd blir arvelig svakhet da vanligere – innavlsrisikoen følger av genene selv.
  Nærmere slekt (søsken, foreldre, besteforeldre, onkel/tante og nevø/niese) gifter seg ikke.

## Vær, høyonn og byggeskikk

### Vær
- Hver dag i dalen har vær: **tørt**, **regn** eller (om vinteren) **snø**. Været trekkes fra dalens seed, så samme
  bygd får samme år, og følger regionen: Fjordlandet er vått, Flatbygdene tørrere. Spilleren ser dagens vær og en
  kort varsel (noen dager fram, usikker som i virkeligheten).
- Været påvirker først og fremst høyonna. Senere kan det styre andre ting (vekst, ras, flom, fiske).
- **Temperatur og snødekke (v0.56, fra spilletest):** Hver dag har en temperatur ved bygda, fra dalens klima
  (vinter- og sommertemperatur) med variasjon fra dag til dag. Fra M73 regnes nedbøren i millimeter, og snødybden
  følger mengden: 1 mm gir 1–2 cm etter kulden. Regn på snø tar dybde i tillegg. Nedbør faller som snø når det er kuldegrader,
  ellers som regn. Snøen blir liggende på bakken og smelter bare på dager med plussgrader, fortere jo varmere
  det er og når det regner på snøen. Mye snø tar derfor lang tid å smelte. Snøen vises på kartet (mer i høyden),
  og værfeltet viser temperatur og snødybde. Åkrene kan ikke sås før snøen er borte.

### Høyonn med hesjer
- Gras som skal bli høy, **slås og henges på hesjer** på slåttenga. Ei hesje er en innretning av staur og streng
  (koster litt tømmer) med plass til en viss mengde gras.
- Graset må henge **i noen uker** for å tørke. Det kan bare tas inn når **de siste dagene har vært tørre**; regn
  setter tørkingen tilbake, og langvarig regn gjør at noe av graset råtner (tapt).
- Først når graset er tørt, **bæres høyet inn i løa** (låve eller fjøs). Gras som ikke er tørt innen frosten, er tapt.
- Dette gjør sommeren hektisk og værutsatt (pilar 2): nok folk på slåtten, nok hesjer og litt flaks med været.

### Byggevalg og forfall
- Spilleren velger **størrelse** innenfor grenser for hver byggtype (lengde og bredde), og kostnad, arbeid og
  kapasitet følger arealet.
- Spilleren velger **utførelse**, først og fremst om bygget skal stå på **steingrunnmur** (koster stein og arbeid).
- **Tre som står på bakken, råtner**: et trebygg uten grunnmur forfaller og blir ubrukelig etter få år. Med
  grunnmur holder det i mange tiår. Bygg har en tilstand som synker over tid; arbeidsfolk kan vedlikeholde
  (koster tømmer), og et bygg som når null, faller sammen. Som i SoS slites bygg og må holdes ved like.

## Språk

**All tekst spilleren ser, er på engelsk** (Trygve, 16. desember 2026): knapper, vinduer, hendelser, navn på bygg, varer,
gener og egenskaper. Tonen er enkel og nøytral, uten bestemt tidsepoke. Noen få norske ord beholdes og forklares første
gang: *seter*, *stabbur*, *hesje*, *skrei* og *dugnad*. Personnavn er norske. Ordlista står i `docs/ORDLISTE.md`.
Designdokumentet, spesifikasjonene og kommentarene i koden er fortsatt på norsk. Nøkler og id-er i koden og JSON
(for eksempel `tommer`, `tommerhus`, `ferdig`) er norske og vises aldri.

## Teknisk arkitektur

- **Motor:** Godot 4 (MIT, gratis).
- **Simulering:** C++ som en GDExtension. Den eier all spilltilstand: kart, nybyggere, familier, genom, lager og tid. Den skal være deterministisk og kjøre på en fast tick-rate, uavhengig av FPS.
- **Kartgenerator:** C++ i samme GDExtension, deterministisk fra seed (egen RNG, ikke plattformens). Kjøres i bakgrunnstråd med fremdriftsvisning. Grunnformer og spesialformasjoner (med sannsynligheter) defineres i JSON.
- **Godot-siden:** Tegning (TileMapLayer eller shader-basert terreng, MultiMesh/batching for nybyggerne), grensesnitt, input og lyd. Leser tilstanden fra simuleringen og sender kommandoer inn.
- **Pathfinding:** A* på rutenettet til å begynne med, med flow fields til vanlige mål (lager, hjem) når antallet nybyggere øker.
- **Data:** Bygg, ressurser, oppskrifter, gener, egenskaper, navnelister og generatorparametre defineres i JSON-filer, ikke i kode.
- **Lagring:** Simuleringen serialiseres i C++. Kartet kan lagres som seed + endringer.

## Grafikk og lyd

- **Stil:** Pikselgrafikk rett ovenfra, med et dempet nordisk fargevalg.
- **Arbeidsflyt:** Enkle modeller i Blender, rendret rett ovenfra til sprites med fast lys. Det gir lik stil og enkle animasjoner.
- **Plassholdere:** Kenney-assets (CC0) til vi har egen grafikk.
- **Første runde (v0.40):** folk som figurer rett ovenfra (man, kvinne, gutt, jente, gammel mann, gammel kone; 8 retninger, gange og arbeid) og felles vindus- og knappestil (treramme med jernbeslag, planke-knapper). Design: `docs/superpowers/specs/2026-12-26-grafikk-1-folk-og-rammer-design.md`.
- **Andre runde (v0.41):** bakketeksturer i dalen (eng, skogbunn, berg, lynghei, myr, strand, grus, jord, snø, vann) med myke overganger. Design: `docs/superpowers/specs/2026-12-27-grafikk-2-bakke-design.md`.
- **Tredje runde (v0.47):** trær og steinblokker fra Blender i fire varianter, og tak (torv, spon, skifer) på byggene. Design: `docs/superpowers/specs/2027-01-02-grafikk-3-trær-og-tak-design.md`. ✅
- **Fjerde runde (v0.48):** åker og eng med teksturer, varer på lagrene og kyr fra Blender. Design: `docs/superpowers/specs/2027-01-03-grafikk-4-jorder-varer-og-kyr-design.md`. ✅
- **Femte runde (v0.49):** hesjer, bro, flom- og skredvoller og gravplassen fra Blender (sømløse striper og gravatlas). Design: `docs/superpowers/specs/2027-01-04-grafikk-5-hesjer-bro-voller-graver-design.md`. ✅
- **Lyd:** Syntetisert med numpy i `tools/sound/build_sounds.py` (M41); kan suppleres med CC0-lyd (f.eks. Freesound) senere.

## Milepæler

1. **M0 – Oppsett:** Godot-prosjekt og GDExtension-skjelett som kompilerer og kan kalles fra GDScript. Git-repo.
2. **M1 – Kontinentgenerator:** Grunnformer, spesialformasjoner, fjellplatå, høyde, isbreer/erosjon, vann, klima, regioner, riksgrense og fiskeressurser fra seed. Kontinentkartet vises med panorering, zoom og overlegg.
3. **M2 – Dalgenerator og ressurser:** Detaljert dalkart fra en valgt kontinentrute, med jordsmonn, vegetasjon, geologi, alle ressursoverlegg og spillbarhetskontroller. Ingen folk eller bygg.
4. **M3 – Nybyggere som går:** 50 nybyggere med navn finner vei i dalkartet, med trær og steinblokker som objekter.
5. **M4 – Økonomi:** Hogst → lager → bygging av hus. Det første produksjonsløpet fungerer.
6. **M5 – Behov og årstider:** Mat, varme og husly. Vinteren kan drepe.
7. **M6 – Familier og arv:** Partnere, fødsler, aldring, død og enkel genarv. Slektstre i grensesnittet.
8. **M7 – Spillbar MVP:** Grensesnitt, balanse og lagring. Det skal være mulig å vinne en vinter og tape den neste.
9. **M8 – Stein og lagerbygg:** Stein, steinbrudd, kornlåve og stabbur – siste del av MVP-lista. *(Skilt ut fra M7 i v0.11: nye varer og bygg er et eget arbeid, og lagring/grensesnitt/balanse bør være på plass først.)*

Etter MVP:

10. **M9 – Husdyr og høy:** Kyr i fjøs, slåtteng og høy, ost som mat. Høyet må i hus før vinteren, ellers dør dyrene. Grunnlaget for setra.
11. **M10 – Vær og høyonn:** Dagsvær (tørt, regn, snø) fra seed og region, med varsel. Slått gras henges på hesjer og tørker i noen uker; det tas inn i løa bare etter tørre dager, og regn gir tap. *(Lagt inn i v0.15: M9 bærer høyet rett fra stakken, det er for enkelt.)* ✅ Ferdig i v0.16.
12. **M11 – Byggevalg, grunnmur og forfall:** Spilleren velger størrelse og utførelse på bygg. Trebygg uten steingrunnmur råtner og forfaller etter få år; vedlikehold koster tømmer. ✅ Ferdig i v0.17.
13. **M12 – Seter og stølsdrift:** Kyrne på fjellbeite om sommeren, slik at bygda kan slå høy på heimebøen. ✅ Ferdig i v0.18.
14. **M13 – Bro:** Bygda kan bygge bro av tømmer over elver og smale sund, slik at folk kommer over vann de ikke kan vade, og bygdas område vokser til landet på andre siden. *(Lagt inn i v0.19 etter ønske fra Trygve.)* ✅ Ferdig i v0.20.
15. **M14 – Fiske:** Fiskebu ved hav, innsjø eller lakseelv; fiskerne gir fisk som er mat. Ferskvann islegges om vinteren, havet ikke – kysten blir verdt mer. *(Valgt av Claude fra parkert-lista i v0.21: fiskelaget finnes allerede, og det gir en matkilde som følger landskapet og årstiden.)* ✅ Ferdig i v0.22.
16. **M15 – Humør og sorg:** Hver nybygger har et humør som følger mat, varme, hus og variert kost, og sorg når noen i nær familie dør. Godt humør gir raskere arbeid, dårlig humør tregere. *(Valgt av Claude i v0.23: kapittelet «Nybyggere» lover allerede humør og sorg, og det knytter slekt (pilar 4) til arbeidet.)* ✅ Ferdig i v0.24.
17. **M16 – Innflytting og utflytting:** Husholdninger som er triste lenge, flytter fra bygda; en bygd med ledig hus, mat og godt humør får nye familier. *(Valgt av Claude i v0.25 fra parkert-lista: MVP-ens tapsvilkår sier allerede «dør eller flytter», og som i SoS gir humøret da virkning på folketallet.)* ✅ Ferdig i v0.26.
18. **M17 – Naturfarer: flom og snøskred:** Farekart fra landskapet (lave elvesletter flommer, bratte snøfjell sender skred), vist som overlegg før man bygger. Vårflom og regnflom skader bygg og åkre; snøskred tar bygg og folk om vinteren. *(Valgt av Claude i v0.27 fra parkert-lista: visjonen sier at naturen er hovedmotstanderen, og pilar 1 at landskapet bestemmer.)* ✅ Ferdig i v0.28.
19. **M18 – Uår:** Hvert år er godt, vanlig eller et uår (sein vår, tidlig frost, lav avling), og det merkes om våren. Lager fra gode år berger bygda gjennom dårlige. *(Valgt av Claude i v0.29 fra parkert-lista: pilar 2 sier at alt handler om å forberede seg.)* ✅ Ferdig i v0.30.
20. **M19 – Vern mot farer:** Flomvoll og skredvoll av stein senker faren rundt seg, så spilleren kan ta i bruk elvesletter og fjellfot. *(Valgt av Claude i v0.32 som oppfølging av M17.)* ✅ Ferdig i v0.33.
21. **M20 – Nabodaler:** Fra kanten av dalen åpnes dalen ved siden av (3×3 nye kontinentruter), mens bygda venter. Man kan gå videre fra dal til dal og alltid tilbake til bygda; bygda bruker ikke nabodalene ennå. *(Ønske fra Trygve etter prøvespilling, v0.34.)* ✅ Ferdig i v0.35.
22. **M21 – Innerster og kjøp av ku:** Husløse husstander flytter inn der det er ledige senger, og «N uten hus» varsles før vinteren. Bygda kan kjøpe en ku for 60 korn til et fjøs med plass. *(Fra Trygves prøvespilling, v0.36: 41 av 50 frøs i hjel uten hus mens sengene sto tomme, og døde kyr kunne ikke erstattes.)* ✅ Ferdig i v0.37.
23. **M22 – Utforsker:** Ressursene (forekomster, stein, fisk, torv, vilt) er ukjente utenfor nærområdet til noen har vært der. En utforskerbu gir jobben å lete; utforskeren går til nærmeste ukjente område, gjør det kjent og melder funn. Kontinentkartet viser ikke lenger ressurser. *(Ønske fra Trygve, v0.38.)* ✅ Ferdig i v0.39.
24. **M23 – Lik, begravelse og gravplass:** De døde blir liggende som lik. En gravplass lages automatisk og holder oversikt over de gravlagte. En ledig bærer liket dit og graver; nær familie og husstand følger og får sorgen lettet. Uten folk til å begrave råtner likene (humøret synker), og etter 40 dager blir de til jord. *(Ønske fra Trygve, v0.42.)* ✅ Ferdig i v0.43.
25. **M24 – Arbeidsprioriteter:** Fellesarbeidet (begravelse, ved til husene, korn, høy, byggevarer, bygging, vedlikehold, rydding, varer til lager) får prioritet av/lav/vanlig/høy som spilleren setter. Høy betyr at også folk med fast arbeid hjelper til. *(Ønske fra Trygve etter prøvespilling, v0.44: kornet ble båret inn mens høyet ble liggende på hesjene.)* ✅ Ferdig i v0.44.
26. **M25 – Byggeplan med valg:** Tomta merkes først (dra et rektangel), så velges hvordan bygget skal være (grunnmur, steinvegger, to etasjer, møkkakjeller i fjøset …) med levende pris og fordeler, og «Bygg» starter byggingen. Møkk fra fjøset gjødsler åker og slåtteng. *(Ønske fra Trygve, v0.46, etter SoS.)* ✅ Ferdig i v0.46.
27. **M26 – Vannkraft: kvernhus:** Et kvernhus ved en bekk med fall maler korn til mel (5 korn → 6 mel); mel er mat som ikke råtner. Overlegget «Vannkraft» viser hvor fallet er. Bekken fryser om vinteren. *(Valgt av Claude i v0.50 fra parkert-lista: pilar 1, landskapet bestemmer.)* ✅ Ferdig i v0.50.
28. **M27 – Vannkraft: sagbruk og bord:** Et sagbruk ved bekk med fall sager tømmer til bord (1 stokk → 4 bord). Bordkledning blir et valg for tømmerhus i byggeplanen: 0,7 × ved og 1,5 × levetid. *(Valgt av Claude i v0.51: fullfører vannkraften og gir et svar på kulden spilleren møtte.)*
29. **M28 – Myrmalm og jern:** Malmgrop i myr gir myrmalm, mye mer på en funnet myrmalmforekomst. Blesterovnen gjør 2 myrmalm til 1 jern. Jern på lager gir jernverktøy: alt arbeid går 25 % raskere, og verktøyet slites. *(Valgt av Claude i v0.52: gir utforskeren og forekomstene en nytte.)*
30. **M29 – Jakt:** Jegerbu i skog og fjell med elg og rein gir kjøtt, ny mat som ikke råtner. Viltet jaktes ned der det jaktes hardt og vokser langsomt tilbake. *(Valgt av Claude i v0.53: matkilde for innlandsbygder, bruker viltlagene som utforskeren gjør kjent.)*
31. **M30 – Lin og klær:** Linåker gir lin, vevstua gjør 3 lin til 1 klær. Klær på lager gjør at folk fryser 30 % saktere; klærne slites på kalde dager. *(Valgt av Claude i v0.54: kulda tok flest liv i prøvespillingen.)*
32. **M31 – Sau og ull:** Sauefjøs med sauer som kjøpes for korn, eter lite høy, lammer om sommeren og klippes for ull. Vevstua vever klær av ull som av lin. *(Valgt av Claude i v0.55 etter Trygves spørsmål om flere husdyr.)*
33. **M32 – Fullt gensystem:** Dominans per gen, flere gener (utholdenhet, nøysomhet, arvelig svakhet, hårfarge, øyefarge), regionale allelfrekvenser og mutasjoner; innavl gir mer arvelig svakhet. *(Valgt av Claude i v0.57 fra parkert-lista etter Trygves ønske om å ta hele lista.)*
34. **M33 – Prospektering:** Omtrent halvparten av forekomstene i dalen ligger skjult. Valget er fast for dalen (fra dalens seed og forekomstens nummer, ingen tilfeldighet i spillet). Utforskeren ser ikke en skjult forekomst, bare *spor* av den (hendelse og et spørsmålstegn på kartet). Spilleren graver et **skjerp** (1×1 rute, 2 tømmer, kort arbeid, ingen arbeidsplasser) der sporene er. Når skjerpet er ferdig, blir alle skjulte forekomster det når (innen 12 ruter fra forekomstens kant) funnet og kan brukes; ellers kommer meldingen «ingenting funnet». Skjerpet blir stående som en grop og kan rives. Fiskeplasser til havs hører til fiskebankene (neste milepæl). *(Valgt av Claude i v0.58.)*
35. **M34 – Båter og havfiske:** Dalen arver havet utenfor: den beste fiskebanken og det beste skreifeltet fra kontinentets fiskeplasser, med kvaliteten som faller jevnt til null 80 kontinentruter fra bankens kant (40 for skreifelt), bare når dalen har hav. Omtrent tre av fire kystdaler får en bank. Nytt bygg **naust** (3×2, ved sjøen, 2 fiskere): fiskerne ror ut og fisker i kystvannet som fra ei fiskebu. Banken er ukjent til båtene har vært ute 4 turer; da kommer meldingen «fant en fiskebank» og hver tur gir 1 + 3 × bankens kvalitet fisk. I skreisesongen (dag 300–364, februar–april) gir skreifeltet i tillegg 4 × kvaliteten per tur, med melding når skreien kommer. Sjøen fryser ikke. Båten tegnes ved naustet, og ute på sjøen mens noen fisker. *(Valgt av Claude i v0.59.)*
36. **M35 – Flere husdyr, slakt og skinn:** Hver dyrebygning har en dyreart. Nye bygg: **geitefjøs** (geiter eter 40 % av en kus høy, gir halvparten så mye ost, kje om våren), **grisehus** (griser eter 30 % høy, 3 smågriser per to griser om våren) og **stall** (hester eter som en ku, et føll per fjerde hest; hver hest gjør såing og skurd 10 % raskere, høyst 50 %). Geiter, griser og hester kjøpes for korn (15, 25 og 80) og blir aldri løse. **Slakt** på dag 195: grisehusene slaktes ned til to griser, og er det ikke høy nok til vinteren, slaktes også griser, geiter, sauer og kyr (i den rekkefølgen, aldri under to per fjøs og aldri hester). Kjøtt (ku 4, gris 3, sau og geit 2) går rett til nærmeste lager. Ny vare **skinn**: ett per slaktet dyr (ikke gris) og ett per tredje kjøtt fra jakt. Vevstua syr 3 skinn til 1 klær når den mangler lin og ull. *(Valgt av Claude i v0.60.)*
37. **M36 – Stormflo, jordskred og steinskred:** Tre nye farelag i dalen, regnet uten tilfeldighet som flom- og rasfaren. *Stormflo:* lav mark (inntil 3 m over havet) innen 10 ruter fra havet. Om høsten og vinteren kan en regnstorm (minst to regndager på rad) gi stormflo som flommen: skader bygg, tar avlingen og skyller bort tømmer. *Jordskred:* bratte skråninger med løsmasser (morene, leire, tynt jordlag) og lite skog løsner etter lange regnperioder (minst fire regndager på rad, ikke om vinteren); skredet går nedover som et snøskred og kan ta bygg og folk. *Steinskred:* bratt berg slipper stein i teleløsningen om våren (dager med plussgrader etter frost); steinene ruller et kort stykke ned. Flomvollen verner mot stormflo, skredvollen mot jord- og steinskred. Nye overlegg og nye dødsårsaker. *(Valgt av Claude i v0.61.)*
38. **M37 – Utforsking i nabodalene:** Når utforskeren har vært overalt i dalen han kan nå, drar han på **langtur** til en av nabodalene (nord, øst, sør og vest – de samme som kantknappene åpner). Han går til den kanten av dalen som vender dit, er borte i 30 dager (lever av det han finner, så han verken sulter eller fryser) og kommer tilbake. Da er nabodalen **utforsket**: åpner man den fra kanten, viser ressursoverleggene hele dalen og forekomstene som ikke er skjulte. Bygdeoversikten viser hvor mange nabodaler som er utforsket. Dette forbereder bosetting i flere daler. *(Valgt av Claude i v0.62.)*
39. **M38 – Datterbygder og skipsfart:** Når bygda har minst 16 innbyggere, kan den grunnlegge en **datterbygd**: over land i en nabodal utforskeren har vært i, eller sjøveien i en dal ved havet når bygda har et naust (da også i en annen region). Hele husstander (nyeste først, minst 6 personer) flytter, og minst 10 blir igjen. De tar med seg inntil 30 tømmer, 40 ved og 300 korn fra lagrene; kyr følger ikke med. **Alle bygdene lever samtidig:** den du ser på, går med valgt fart, de andre går i takt i bakgrunnen; mens kontinentkartet vises, står alle stille. Man bytter bygd med kantknappene, «Tilbake til bygda» og bygdemarkørene på kartet. **Skipsfart:** hver tiende dag seiler et skip mellom hvert par bygder som begge har naust. Det jevner ut lagrene – mat først, så ved, tømmer, bord, stein, jern og klær – med inntil 60 varer hver vei. En lagring tar med alle bygdene. *(Valgt av Claude i v0.63.)*
40. **M39 – Handel med nabolandet:** Nytt bygg **handelsbu** ved sjøen. Fra dag 90 til dag 300 kommer en kjøpmann fra nabolandet hver 20. dag. Spilleren setter hver vare til *av*, *selg* (alt over et nivå) eller *kjøp* (opp til et nivå). Kjøpmannen tar høyst 120 varer hver vei per besøk. Det han kjøper, gir penger tilgode hos ham; det han selger, betales med dem. Hver vare har en verdi (jern og klær er dyre, ved og stein billige). Kjøpmannen kjøper for 40 % av verdien og selger for 160 % når **forholdet** til nabolandet er 0; forholdet vokser med verdien av handelen (opp til 100), og da får man 70 % og betaler 110 %. Diplomati er bare dette handelsforholdet – det blir ingen krig. Vinduet «Handel» viser varene, prisene, forholdet og når kjøpmannen kommer. *(Valgt av Claude i v0.64.)*
41. **M40 – Klasser, kirke og bygdelov (lett utgave):** *Klasser:* en husstand med eget hus er **bønder**, en som bor som innerst eller ikke har hus, er **husmenn**. *Kirke:* nytt bygg (5×4, tømmer og stein). Folk som bor innen 60 ruter fra en ferdig kirke, får +8 i humør. *Bygdelov:* spilleren kan innføre én lov om gangen: **Dugnad** (bygging, reparasjon og rydding går 15 % raskere, men alle får −4), **Fattigkasse** (husmenn +8, bønder −3) eller **Kirkeplikt** (kirken gir +12 i stedet for +8, men de som bor for langt unna kirken, får −4). *Tinget* holdes dag 170 hvert år: hver husstand stemmer for loven om den tjener på den eller er fornøyd (humør minst 70). Får loven mindre enn halvparten av stemmene, oppheves den. Vinduet «Tinget» viser loven, klassene og hvor mange som ville stemt for nå. *(Valgt av Claude i v0.65.)*
42. **M41 – Lyd:** Alle lydene lages av et skript (`tools/sound/build_sounds.py`, numpy) – ingen nedlastede filer. Bakgrunnen følger årstid og vær: vind vår og høst, svak vind og fugler om sommeren, kald vind om vinteren, og regn når det regner; den glir over i den nye. Når kameraet er nær folk som hogger eller bygger, høres øks og hammer. Hendelser har lyd: kirkeklokke ved dødsfall, gravferd og ting, rumling ved skred, varsel ved flom, stormflo og sammenfall, og skipshorn når skipet eller kjøpmannen kommer. Tasten M slår lyden av og på. *(Valgt av Claude i v0.66.)*
43. **M42 – Bord til finere bygg, glass, ovn og penger** (ønske fra Trygve etter spilletest):
    - **Bord i finere bygg.** Laftede bygg (tømmerhus, fjøs, buer) bygges av tømmer som før. Finere og større bygg trenger også bord fra sagbruket: kirka (30 bord), handelsbua (8 bord) og den nye byggtypen **våningshus** – et større, bordkledd hus med flere senger (4×4 til 7×6, to etasjer mulig). Våningshuset gir +4 i humør («fint hus»), og bordkledningen gjør det tettere (mindre ved) og varigere, som bordkledde tømmerhus.
    - **Glass og vedovn kan ikke lages i bygda**; de kjøpes av kjøpmannen (varene `glass` og `ovn`, satt til «kjøp» i handelsvinduet). Ligger de på lager, bærer folk dem til husene og setter dem inn (fellesarbeidet «Bygging»). Et hus trenger én glassrute per tre ruter gulv (per etasje) og én ovn.
    - **Uten glass** har huset glugger: mørkt og trekkfullt. Med glass i alle vinduene brenner huset 15 % mindre ved, og de som bor der får +3 i humør («lyse vinduer»).
    - **Uten ovn** fyrer og koker de på åpen grue: røyk inne gir −4 i humør («røyk i stua») og helsen bygger seg bare opp med 60 % fart så lenge det fyres. Med vedovn brenner huset 30 % mindre ved og røyken er borte.
    - **Penger:** salg til kjøpmannen gir penger i kassa (daler), som kan spares. For pengene kan man kjøpe varer, også **slåmaskin**, og bestille **hester**: kjøpmannen har med seg de bestilte hestene neste gang han kommer, så langt pengene rekker og det er plass i stallen.
    - **Slåmaskin** trekkes av hest: hver slåmaskin på lager med en hest å spenne for gjør slåtten på enga dobbelt så rask (høyst to maskiner).
    - Vannkraft er fortsatt to egne bygg: kvernhuset maler korn, sagbruket sager tømmer til bord. *(Valgt av Claude i v0.67.)*
44. **M43 – Tomt med vegger:** Tomta merkes som i Songs of Syx: man drar opp én vegg om gangen langs rutekantene, og når veggene lukker et område, blir det tomta og planvinduet åpnes. *(Ønske fra Trygve, v0.68.)*
    - **Åker, slåtteng og linåker** kan få hvilken som helst sammenhengende form, så man kan ta med all god jord der det er lite av den. Avling, arbeid og gjødsel regnes etter rutene som er med.
    - **Hus og andre bygg med tak** og valgfri størrelse (tømmerhus, våningshus, fjøs, sauefjøs, kornlåve, stabbur, vedskjul, seter) kan være rektangel, L eller T: én hoveddel og én fløy som ligger inntil og innenfor siden av hoveddelen, minst 2×2 ruter. U, Z og andre former avvises fordi taket ikke går. Kostnad, senger og plass regnes etter arealet.
    - Andre bygg (lager, bro, voller, hesjer og bygg med fast størrelse) merkes som før.
    - Shift + dra merker et rektangel som før, og et klikk legger en tomt i valgt størrelse. Høyreklikk eller Backspace angrer siste vegg.
    - Hele formen må ligge innenfor typens største størrelse (for åker 24×24 fra v1.14.2, før 12×12). *(Valgt av Claude i v0.68.)*
45. **M44 – Påbygg:** En ny tomt av samme type som ligger inntil et ferdig bygg (hus, fjøs, åker, eng …), blir et påbygg når bygget og tomta sammen har en lov form: rektangel, L eller T for bygg med tak, hvilken som helst sammenhengende form for åker og eng, innenfor typens største størrelse. Slik kan man bygge ut huset når familien vokser, eller når det er tømmer og tid. *(Ønske fra Trygve, v0.69.)*
    - Påbygget bygges som en vanlig byggetomt, med samme valg som bygget (grunnmur, etasjer, steinvegger, bordkledning), og koster etter sitt eget areal. Bygget er i bruk hele tiden; når påbygget er ferdig, blir det en del av bygget, og senger, plass og kapasitet vokser med arealet.
    - Påbygget trenger ikke typens minste størrelse alene (en fløy på 2×2 er nok), men bygget og påbygget sammen må holde formreglene. Gir de ikke en lov form, blir tomta et eget bygg.
    - Veggene kan lukkes mot siden av et bygg: tre vegger fra husveggen er nok. Åker og eng uten kostnad slås sammen straks.
    - Rives bygget før påbygget er ferdig, blir påbygget et eget bygg. *(Valgt av Claude i v0.69.)*
    - **Sammenbygd gård:** et hus og et fjøs (eller stall, sauefjøs, geitefjøs, grisehus) som deler vegg, er sammenbygd, slik det er vanlig med bolig og løe. De er fortsatt to bygg, men tegnes med felles takdal, og står det dyr i fjøset, holder varmen fra dyra huset lunt: huset bruker 15 % mindre ved. Fjøstomta kan lukkes mot husveggen med vegger. *(Ønske fra Trygve, v0.70; varmen er valgt av Claude.)*

46. **M45 – Flere byggevalg og nye bygg** (ønske fra Trygve, v0.71: alle forslagene fra idérunden). Valgene velges i planvinduet før byggestart, koster ekstra og gir en klar fordel. *(Tallene er valgt av Claude.)*
    - **Bolig:** *jordkjeller* (stein og arbeid: et lite matlager i huset der kornet råtner halvparten så fort, og familien spiser hjemme), *svalgang* (bord: +2 i humør), *peis* (stein: halv røykstraff uten vedovn), *kove* (tømmer: to senger til), *utedo* (litt tømmer: +1 i humør).
    - **Tak** for tømmerbygg: man kan velge det andre taket enn typens vanlige. *Torvtak* er lunt (10 % mindre ved) men varer kortere (× 0,8) og koster torvskjæring (arbeid); *spontak* varer lenger (× 1,25) men er kaldere (10 % mer ved) og koster litt tømmer.
    - **Åker, slåtteng og linåker:** *steingjerde* (stein etter omkretsen: 10 % mer avling, og kyrne beiter ikke enga), *grøfting* (arbeid: myr og leire får bedre jord, og regnflom tar ikke avlingen), *steinrydding* (arbeid: steinen havner på lager, 5 % mer avling), *kornhesje* (åker med korn: kornet i stakken råtner bare 30 % så fort).
    - **Fjøs og dyrebygg:** *høyloft* (gras fra slåtten kan bæres rett inn og blir høy, 80 % av det som henger på en hesje), *låvebro* (fjøs og kornlåve: med hest i bygda bærer folk dobbelt så mye inn), *kalvingsbinge* (30 % flere kalver og lam, halvparten så mange dør av sult), *gjødselkum* (med møkkakjeller: dobbelt så mye møkk).
    - **Kornlåve:** *treskelåve* (om vinteren treskes kornet inne: 0,2 % mer korn per dag), *tørkeloft* (korn kan skjæres når det er 90 % modent, så færre ruter blir tatt av frosten).
    - **Én oppgradering per bygg** (valget «oppgradering», med eget navn): fjøs og geitefjøs *ysteri* (30 % mer ost), stabbur *loftsbod* (50 % mer plass), lager *tak over* (kornet råtner 40 % saktere), vedskjul *sagkrakk* (én ved mer per tømmer), vevstue *vevstol nr. 2* (dobbel fart), kvernhus *dobbel kvern* (60 % raskere), sagbruk *oppgangssag* (dobbelt så mange bord), naust *to båter* (dobbelt så mange arbeidsplasser), kirke *tårn og klokke* (kirka når 50 % lenger, +1 i humør). Kirke i stein finnes allerede (steinvegger).
    - **For alle bygg:** *rask byggemåte* (halv arbeidstid, men halv levetid) og *pynt og rosemaling* (bord og arbeid: +1 i humør for husstander innen 12 ruter, høyst +3).
    - **Nye bygg:** *potetåker* (ny vare poteter, mat som modner fort og tåler uår bedre), *smie* (jernverktøyet slites halvparten så fort), *skolestue* (barn som bor innen rekkevidde i minst et halvt år, får egenskapen nevenyttig når de blir voksne, om de ikke har den), *tingstue* (lovene får 15 prosentpoeng mer oppslutning på tinget).
    - **Gjenbruk:** et bygg med grunnmur gir tre firedeler av materialene tilbake når det rives (ellers halvparten).

47. **M46–M57 – Nye spillelementer (planlagt, v0.73).** Fra gjennomgangen 16. desember 2026. Full spesifikasjon med regler, tall, data, lagring, grensesnitt og tester i `docs/SPEK-M46-M57.md`. Anbefalt rekkefølge M46–M50 først.
    - **M46 Mål og scenarier (ferdig, v0.76):** frivillige mål fra `goals.json` (ti vintre, hundre sjeler, kirke, tre generasjoner …) og fem startscenarier fra `scenarios.json`. Scenariet velges på siden «New map» i hovedmenyen. Et scenario med region, hav eller kjennetegn velger startdalen selv ut fra kontinentkartet (vannføring for Flomdalen, helning for Brattlendt fjordgard) og åpner den straks; spilleren velger bare stedet i dalen. Brattlendt fjordgard har ekstramålet «seter» i stedet for steingjerder (steingjerde er et byggevalg, ikke et bygg).
    - **M47 Husbrann (ferdig, v0.77):** fyrte tømmerhus kan ta fyr om vinteren og i sein høst, brannen sprer seg til trebygg innen 3 ruter, folk slukker med vann (eller granbar uten vann innen 40 ruter); ny brønn (1×1, stein). Steinvegger brenner ikke. Slukking er ikke et eget prioritetsslag: voksne innen 60 ruter går til brannen før alt annet arbeid, men den som fryser eller sulter hardt, varmer seg og spiser først. En brann tar ca. 1250 tick å brenne et hus ned (så folk rekker å gå til vannet), og spredningen trekkes hvert 30. tick.
    - **M48 Tørrfisk (ferdig, v0.78):** ny hjell (4×2, kan være 2×1–6×3, 6 tømmer, 5 fisk per rute) på åpen mark (minst 70 % av rutene innen 6 ruter uten skog og bygg). Fisk fra lager og fiskebu henges fra dag 301 til dag 21 under «Varer til lager», men bare når resten av maten rekker 120 dager. Fisken tørker i 70 dager (en regndag teller 0,3), tas så ned som tørrfisk (2 fisk blir 1) og bæres til lager. Fisk som ikke er 80 % tørr på dag 150, råtner. Tørrfisk råtner aldri, spises sist og er verdt 8 korn i handelen.
    - **M49 Kolmile og tjære (ferdig, v0.79):** nye varer kull og tjære. Kolmila (3×3, ingen tømmer, 1 arbeidsplass) brenner 6 tømmer til 4 kull på to dager; kølbrenneren går fra mila når hen må spise eller varme seg, og står mila uten tilsyn i en halv dag, blir halve batchen til aske. Blesterovnen trenger nå 2 kull per batch (2 myrmalm + 2 kull → 1 jern). Tjærebrenneriet (3×3, 4 stein) gjør 5 tømmer til 1 tjære på tre dager og krever minst 40 % barskog innen 15 ruter. Byggevalget «tjærebredd tak» for trebygg med tak: 1 tjære per 10 ruter tak smøres på når bygget er ferdig, og levetiden blir 1,4 ganger så lang. Hvert naust tar 1 tjære fra lageret på dag 1; tjærebredde båter fanger 20 % mer.
    - **M50 Bygdebok (ferdig, v0.80):** simuleringen fører en varig krønike (grunnleggelse, fødsler, giftermål, dødsfall, alle hus og det første bygget av hver type, naturfarer, uår og gode år, tinget, kjøpmannens første og hvert tiende besøk, mål, brann, datterbygder; tak 20 000, dødsfall, grunnleggelse og mål kuttes aldri). Hvert hus får et gårdsnavn etter terrenget (ved vann Vik/Strand/Nes, i li Li/Bakken/Brekke, høyt Haugen/Rud/Lia, flatt Moen/Vollen/Jordet, ellers Tun/Gard/Bøen); er navnene brukt, får huset forledd Øvre/Nedre/Søndre/Nordre/Vestre/Østre etter beliggenheten. Bygdeboka (knappen «Village book» i bygdeoversikten) har seks kapitler – grunnleggelsen, gardene, slektene, år for år, ulykker og de gravlagte – med setninger i variasjon fra `book.json`, og kan eksporteres som HTML og tekst. Gårdsnavn som etternavn er ikke laget (valgfritt i spesifikasjonen).
    - **M51 Sykdom og farsott (ferdig, v0.81):** hver frisk person kan smittes én gang per dag (egen generator): grunnsjanse 0,15 % om vinteren og 0,03 % ellers, ganget opp av trangboddhet (over én person per seng: 1 + 2 × (forhold − 1); husløs × 3), kulde (× 2), alder (under 5 og over 60 år × 1,5) og egenskaper (frisk × 0,5, sykelig × 2), og med tillegg for syke i husstanden (+2 prosentpoeng hver) og ubegravde lik innen 40 ruter (+0,2 hver). Sykdommene er forkjølelse, lungebetennelse, blodgang (bare om sommeren, og bare for hus uten brønn innen 40 ruter) og farsott. Forløpet varer 5–15 dager; den syke arbeider ikke og kommer seg ikke, og helsen synker med alvoret (de fleste tilfellene er milde; lungebetennelse × 2, blodgang × 1,5, farsott × 2,5). Den som blir frisk, smittes ikke av samme slag på 60 dager. Farsott kan komme med kjøpmannen eller et skip (10 % per besøk) når bygda har minst 30 innbyggere, høyst hvert 8. år, og gir fem ganger så mye smitte i 40 dager. Urtebua (2×2, 6 tømmer) gjør sykdommen 30 % mildere og 30 % kortere for dem som bor innen 60 ruter; den har ingen arbeidsplass (avvik fra spesifikasjonen, som Songs of Syx-bygg som virker av seg selv). Syke i husstanden gir −5 i humør. I en voksende bygd over ti år døde 2 av 38 av sykdom.
    - **M52 Rovdyr (ferdig, v0.82):** hver dal har et ulvetrykk og et bjørnetrykk (0–1), regnet fra dalen uten tilfeldighet: skog og vilt gir ulv (mest i Flatbygdene, nær riksgrensen), skog og fjell gir bjørn (mest på Nordkysten). Om sommeren (buføring til heimføring) kan ulv ta 1–3 sauer eller geiter og bjørn 1 ku eller 1–2 småfe fra hver seter og hvert fjøs med dyr, med sjanse trykk × 2 % per dag × (1 − vern); om vinteren kan ulv ta dyr fra fjøs uten folk innen 30 ruter (trykk × 0,3 %). Vern: budeie på setra 30 %, folk i nærheten av fjøset 30 %, gjeterhund (ny vare `hund`, kjøpes av kjøpmannen; én hund per seter eller fjøs) 40 %, ulvegrav (nytt bygg nr. 43, 2×2, 3 stein) innen 80 ruter 30 %, til sammen høyst 90 %. Hver jegerdag senker trykket med 0,001, jegerne kan felle en bjørn (3 skinn og 4 kjøtt) eller en ulv (1 skinn), og trykket vokser tilbake mot dalens verdi med 0,0005 per dag. I fjorddalen fra seed 42 er trykket 0,22 for ulv og 0,27 for bjørn. Ulvehyl er ikke laget; et angrep gir varsellyden.
    - **M54 Odel og kår (ferdig, v0.84):** hvert hus har en eier (eldste voksne i husstanden) og en arving: eldste levende barn i bygda, eller etter gammel skikk eldste sønn (valget står i vinduet «Tinget»; finnes ingen sønn, arver eldste datter). Når eieren eller ektefellen er minst 55 leveår og arvingen er gift og bor hjemme sammen med ektefellen, tar arvingen over: det unge paret blir en ny husstand som eier huset, og foreldrene blir kårfolk. De flytter til en ledig kårstue (nytt bygg nr. 44, 2×3, 10 tømmer, 2 senger) innen 20 ruter, ellers blir de innerster i huset. Kårfolk tar bare arbeid ved fjøs og dyr; med egen kårstue og mat for minst 20 dager gir det +6 i humør, ellers −6. Kårstua tar ikke inn husløse og får ikke gårdsnavn. Dør alle i husstanden, arver arvingens husstand huset om den bor i bygda. Søsken som ikke arver, trenger eget hus og er husmenn til da. Hendelse 61 «FarmTaken» kommer i krøniken og bygdeboka; byggvinduet viser «The farm of X. Heir: Y (14 years)».
    - **M53 Ferdigheter som øves (ferdig, v0.83):** hver person har seks ferdigheter (0–100): hogst, jordbruk, bygging, håndverk, fangst og stell. Hver fullførte arbeidsøkt (og hvert 60. byggetick) gir ett poeng øving i jobbens ferdighet, og nivået stiger når poengene når 10 + nivået. Arbeidet går raskere med nivået, opp til en tredjedel ekstra ved nivå 100 (spesifikasjonen sa 40 %; tempoet gis som ekstra tick, og 100/40 rundes til hvert tredje). Når ungdommen blir voksen, får den en firedel av den flinkeste forelderens nivå i hver ferdighet, og 10 til i håndverk og bygging etter skolestua; grunnleggere og innflyttere får nivåer etter alderen (fra en hash, uten tilfeldighet). Når et bygg trenger arbeidere, velges den ledige som er flinkest i byggets ferdighet (ved likt nivå den nærmeste). Livshistorien får «Became a skilled …» ved nivå 50 og «master» ved 80. En tømmerhogger på nivå 100 felte 8 % mer enn en på nivå 0 (gangen tar mesteparten av tida).
    - **M48 Tørrfisk:** hjell; fisk henges i skreisesongen og tørker i 70 dager; 2 fisk → 1 tørrfisk, mat som aldri råtner og dyr handelsvare.
    - **M49 Kolmile og tjære:** blesterovnen trenger kull fra kolmila; tjærebrenneri i furuskog gir tjære til eksport, tjærebredde tak og båter.
    - **M50 Bygdebok:** varig krønike i simuleringen, gårdsnavn etter terrenget, og en bok (HTML/tekst) om gardene, slektene og årene.
    - **M51 Sykdom og farsott:** smitte etter trangboddhet, kulde, lik og gener; farsott med skip og kjøpmann; urtebu.
    - **M52 Rovdyr:** ulv og bjørn tar dyr på setra; vern med budeie, gjeterhund og ulvegrav; jakt senker trykket.
    - **M53 Ferdigheter:** seks ferdigheter som øves opp og gir arbeidstempo; barn arver en del fra foreldrene.
    - **M54 Odel og kår:** eldste barn arver garden ved giftermål; foreldrene får kår, gjerne i kårstue.
    - **M55 Høytider:** jul (juleøl, sju fridager), sankthans og slåttegilde; fattig jul gir minus; kan slås av på tinget.
    - **M56 Fløting:** tømmer slippes i elva i vårflommen og samles ved en lense.
    - **M57 Vintervei:** islagte vann og frossen myr blir vei; usikker is; slede med hest dobler bæringen.

48. **M58 – Ansikter fra gener (ferdig i v0.91; ønske fra Trygve).** Portretter som viser hvordan hver person ser ut ut fra genene, slik Trygve fikk det til i Rumours (MakeHuman-hode med formnøkler), men raffinert: 26 kontinuerlige utseendegener med regionale trekk, spedbarn og barn som egne aldersspor, hår og klær fra MakeHuman, skjegg av stråskall, øyne med blikk, ingen malefilter (Trygve: bildene var bedre uten), Forward+ med lys gjennom huden, og spor av livet (vær, sult, sorg, arr, kopparr, brannskader). Klærne følger bygdas varer og klasse. Kan kodes før M46–M57, men før M50 Bygdebok. Full spesifikasjon i `docs/SPEK-ANSIKTER.md`.

49. **M59 – Slutten og katastrofen (v1.00; ønske fra Trygve).** Spillet er en sandkasse som Songs of Syx, men spilleren velger i startmenyen hvordan det slutter, og hvert spill får en verdig avslutning.
    - **Slutt (velges under «New game»):** «Endless» (standard: spill så lenge du vil; slutt bare når ingen er igjen), «Until the goals are reached» (alle målene i scenariet), «The founders' line» (ingen av grunnleggernes blod lever i dalen; innflyttere teller ikke) og «Fifty years». Valget står i lagringen.
    - **Når bygda er borte:** døde alle, er det «The valley lies empty»; flyttet de siste ut, er det «The valley was abandoned».
    - **Ettermælet:** en egen side når slutten kommer (og fra pausemenyen, «End here»). Den viser hvordan det endte, år, flest folk på én gang, fødte og døde i dalen, slektsledd, gårder med navn, mål, katastrofen (om den kom, og om bygda klarte seg), ettermæle-poeng og de viktigste hendelsene, med portretter av de første grunnleggerne og av de siste. Knappene er «Keep playing» (når noen lever; siden kommer ikke igjen for samme slutt), «Read the village book» og «Close the book» (tilbake til kontinentet).
    - **Poeng:** år × 10 + flest folk × 5 + slektsledd × 50 + fødte × 2 + mål × 100 + 250 for å ha kommet gjennom katastrofen.
    - **Scenariet «Dark Times Ahead»:** vanlig start, men en stor katastrofe kommer en gang mellom år 3 og 12. Spilleren får ikke vite hva eller når. Katastrofene er mye større enn de vanlige naturfarene (Trygve: «Flom og ras/snøskred må være mye større»):
      - *Den store farsotten* (spanskesyken): farsott i 90 dager som smitter dobbelt så lett og er 1,6 × alvorligere. Den tok rundt en firedel av testbygda.
      - *Storflommen:* vannet stiger 9 m over store elver og innsjøer (6 m ved havet) og fyller all dalbunn som henger sammen med dem, også langt utenfor flomfarelaget. Hus der vannet går, faller (grunnmur tar 40 % av skaden), åkrene er tapt, stokker skylles bort, og tre av ti som står i vannet drukner. Flomvoll senker vannet 3 m bak seg. I balansebotens bygder etter ti år tok den halvparten av byggene og en tredel av folket der den nådde.
      - *Det store raset:* alle ruter med skredfare og alle bratte lier (helning ≥ 0,55) innen 900 m av bygda løsner, og raset løper 135 m nedover. Hvert bygg tas med sjanse opptil 85 % (minker utover), folk rekker ofte unna (45 % av det). Skredvoll verner som før. I botens bygder tok det 2–8 av ti bygg og 2–4 av ti personer.
      - *Årene uten sommer:* to uår på rad med halv avling i tillegg.
      - *Storbrannen:* tre hus tar fyr på én tørr sommerdag.
      - Flom og ras trekkes bare når dalen har vann eller bratte lier nær bygda. Ville flommen eller raset ikke truffet et eneste bygg når dagen kommer, kommer det andre av dem, ellers farsotten; mangler husene for brannen, kommer farsotten. Målene er «Ten winters» og «Through the dark times» (bygda lever ett år etter katastrofen). Katastrofen trekkes ved start fra en egen generator, så annen tilfeldighet endres ikke. De vanlige naturfarene er uendret.

50. **M60 – Stier (ønske fra Trygve).** Der folk går mye, blir det først *tråkk* og så en *sti*. En sti er billigere å gå på, så veisøket velger den, og da slites den enda mer: folk følger stien når den først er der.
    - Hvert steg på vei til eller fra en jobb sliter ruta (+10); slitasjen gror bort med 2 % per dag. Kostnaden synker jevnt med slitasjen, fra × 1 til × 0,7 når ruta er blitt en sti; tråkk er det synlige trinnet på veien dit. Tråkk og sti har hver sin grense for å komme og en lavere grense for å forsvinne.
    - Ikke på vann, åker eller under bygg. Skogen vokser ikke igjen på en sti.
51. **M61 – Veier, kløv og vogn (ønske fra Trygve).** Spilleren trekker opp en vei fra punkt til punkt; spillet finner traseen rundt bratter, vann og hus. Arbeidsfolk bygger den rute for rute («Bygging» i prioriteringene): rydder trær og legger grus de graver på stedet. Vei gir dobbel gangfart (kostnad 0,5). Over større vann trengs en bro først. Veier står til de fjernes, og det kan ikke bygges på dem.
    - **Kløvsal** (Pack saddle) og hest: bæreren tar dobbelt så mye, overalt. **Vogn** (Cart) og hest: fem ganger så mye, men bare når både henting og levering ligger ved (innen 5 ruter fra) samme veinett. Én hest per bærer; hest, sal og vogn må være ledige.
    - **Vognmaker** (6 bord + 1 jern → vogn) og **salmaker** (3 skinn → kløvsal), eller kjøp dem. De stopper når bygda har én per hest. Utstyret slites sakte når det brukes.
52. **M62 – Handelssteder på kontinentet (ønske fra Trygve).** Kartgeneratoren legger ut navngitte tettsteder etter at terrenget er ferdig, med egen generator, så terreng og startsteder er uendret:
    - *Havnebyer* langs kysten, *markedsbygder* i innlandet og ett *administrasjonssted* per region. Hvert startsted får minst ett innen rekkevidde når terrenget tillater det.
    - **Landeveier** binder stedene i innlandet sammen og til nærmeste havn, og går gjennom dalene de krysser (med bruer). **Dampskipsleder** binder havnene sammen.
    - Hvert sted trenger noen varer (betaler 35 % mer) og har overflod av andre (25 % billigere), etter region og slag.
    - **Sjøveien:** handelsbua ved sjøen får besøk av dampskipet fra havnebyen spilleren har valgt (som kjøpmannen i M39).
    - **Landeveien:** en handelsbu ved en vei sender egne turer til stedet spilleren har valgt. En voksen laster ved bua, går eller kjører til dalkanten, er borte noen dager og kommer hjem med det som ble kjøpt. Uten hest tar han 10 varer; hver kløvhest gir 25, hver vogn 80 (høyst 3 hester). Vogn krever vei hele veien fra bua til dalkanten; beina og kløvhesten klarer seg uten. Derfor lønner det seg å bygge vei dit. Et skilt på dalkanten («Road to …») viser hvor veien skal gå ut.
    - **Tjenester:** distriktslege (sykdom tar 15 % mindre), postkontor (+3 humør), sorenskriver (forholdet vokser 50 % raskere) og bank (5 % bedre pris ved salg). De virker når bygda har handlet med stedet de siste 90 dagene.
    - Et tettsted er ikke en dal man kan bosette seg i; et klikk viser hva stedet handler med.
53. **M63 – Andre bygder, styrt av PC-en (ønske fra Trygve).** Spilleren er ikke alene i landet: 0, 4, 8 (standard), 12 eller 16 bygder til velges under «Advanced map settings».
    - De er ekte bygder med samme simulering, regler, vær, uår, sykdom og farer som spillerens, og de kan vokse, forfalle og dø ut. Folk, bygg og kart tegnes bare i dalen spilleren ser på; de andre regnes ut i egne tråder. Målt: omtrent 150 MB per bygd og 0,5 ms per steg for 16 bygder til sammen, så minnet setter grensen (spillet med 16 bygder: 3,2 GB på det meste).
    - **Bygdestyreren** (headman) ligger i kjernen og styrer hver bygd: ser over bygda hver fjerde dag, velger hva som bygges og hvor, bemanner etter årstid og lager, setter prioriteringer, handler, og legger vei mot tettstedet. Hver bygd har et særpreg etter dalen: korn, fiske, skog eller husdyr.
    - Spilleren kan slå på den samme bygdestyreren i sine egne bygder (tinget), for eksempel i en datterbygd. Egne ordre virker fortsatt.
    - På kartet vises navn, folketall og særpreg. Et besøk viser bygda i dalvisningen, men uten å kunne bygge eller gi ordre der.
    - **Handel:** bygdene er handelssteder på linje med tettstedene, men med ekte varer: de selger bare det de har til overs, og kjøper bare det de mangler. Det som handles, flyttes mellom lagrene.
    - Bygdene er grunnlagt null til tre år før spillerens. Dalen deres kan ikke bosettes av andre.
54. **M64 – Innføring for nye spillere (ønske fra Trygve).** Et lite vindu, «First steps», gir ett råd om gangen mens man spiller. Ingenting er låst, og spillet stopper ikke.
    - **De første stegene** følger det en bygd trenger for å overleve første vinter, i den rekkefølgen det haster: velg sted, tømmer, åker før såtida er over, ved, hus til alle, høy og fjøs, ved nok til vinteren, mat nok til neste høst, stein og grunnmur, plass på lager. Hvert steg sier hva man gjør, hvorfor, og hvor langt man er kommet.
    - Et steg er ferdig når bygda faktisk har det, uansett hvordan spilleren kom dit. Den som bygger i en annen rekkefølge, blir ikke holdt igjen.
    - **«Show me»** åpner riktig fane i byggelinja og velger bygget, så det bare er å merke tomta. «Skip» hopper over ett steg.
    - **Råd når noe skjer første gang:** stokker på bakken fordi lagrene er fulle, folk uten hus når høsten kommer, bygg som forfaller, første snø, første død, og nabobygder å besøke. Hvert råd vises én gang.
    - **Av og på:** avkrysning i «New game», knappen «Turn off tips» i vinduet, og avkrysning i pausemenyen. Valget huskes til neste spill. Fra fjerde år, og i datterbygder, vises det ikke.

55. **M65 – Kjøpmannens varer og smia (ønske fra Trygve).** Det finnes ting bygda ikke kan lage selv, og ting en smed kan.
    - **Hos kjøpmannen** i tettstedene: glass, vedovn, slåmaskin, gjeterhund, og tre nye redskaper: **hesterive** (graset bæres til hesjene i dobbelt så store lass, fire bærere per rive), **stålplog** (såingen går dobbelt så fort, høyst to ploger) og **treskeverk** (15 % mer korn av åkeren, ett er nok). Slåmaskin, rive, plog og treskeverk trenger hver sin hest å spenne for. De er dyre, og koster minst i administrasjonsstedene.
    - De må **hentes**: med handelsturen over land eller dampskipet til handelsbua. PC-styrte bygder selger dem ikke; de er ikke kjøpmenn.
    - Handelsvinduet får en egen del, «At the merchant's store», med virkning, pris og hvor mange man vil ha.
    - **Smia blir et verksted** med én smed: 1 jern og 1 kull blir 2 **håndverktøy** (alt arbeid 33 % raskere i stedet for 25 % med bare jern på lager; ett verktøy varer like lenge som ett jern) eller 2 sett **hestesko** (skodde hester gir halvannen gang så mye fart i åkeren). Smeden velger selv: verktøy til bygda har nok, så sko til hestene, og mer bare når varen er satt til «Sell». Verktøyet slites fortsatt halvparten så fort når smia står der, også uten smed.

56. **v1.05 – Bygdene handler med hverandre, og folketallet holder over lang tid (ønske fra Trygve).** Målt over 35 år: ingen varer gikk mellom bygdene, og to av åtte bygder frøs i hjel på noen dager etter 17 og 33 år.
    - **En umulig jobb stopper ikke lenger bygda.** Rekker ikke varmen eller maten en jobb selv for den som er varm og mett, velger hun noe annet. Før valgte alle den samme jobben om og om igjen: ett lik langt ute om vinteren gjorde at ingen bar ved, og husene gikk tomme samtidig.
    - **Savnet (ønske fra Trygve):** den som dør langt fra gården (over 40 ruter fra nærmeste bygg) uten at noen er i nærheten, blir savnet. Familien sørger, men ingen vet hvor de skal lete, så liket blir liggende uten å plage bygda. Kommer noen tilfeldig forbi og er frisk nok til å bære, tar de restene med hjem, og de blir begravet.
    - **Omveier regnes med.** Når veien er funnet og er mye lengre enn luftlinja (elv, fjell), prøves turen på nytt mot den virkelige lengden. Omveien huskes til hun er hjemme, så hun snur tidsnok for å spise og varme seg.
    - **Handelsbua er et tømmerhus og trenger ikke bord** (14 tømmer). Ellers kan en dal uten bekk aldri handle, og bord er nettopp det den trenger å kjøpe.
    - **Bygdestyreren velger handelssted:** en annen bygd når den har eller trenger noe som passer, men aldri to turer på rad; ellers tettstedet. Han kjøper det bygda mangler, og setter opp handelsbua tidligere.
    - **Ledige hus:** styreren holder to hus ledige så lenge mat og ved rekker, så unge par og innflyttere får et sted å bo, opp til rundt 90 folk. Utforskeren blir hjemme om vinteren.

57. **M66 – Oppdrag fra tettstedene (v1.06).** Handelen får noe å planlegge mot. Når bygda er blitt en grend og har handelsbu, ber et tettsted
    nå og da om en vare bygda lager selv («Storvik asks for 40 stockfish»). Omtrent hver 45. dag, høyst tre om gangen; tilbudet står i 40 dager.
    Spilleren sier ja eller nei i handelsvinduet. Etter et ja er fristen 150–225 dager, og bygda handler med det tettstedet. Varene i et
    oppdrag lastes først og betales 1,7 ganger vanlig verdi, uansett hva varen ellers er satt til. Fullført oppdrag bedrer forholdet (+6);
    går fristen ut, svekkes det (−5), men det som er levert, er betalt. Å si nei koster ingenting. Er det ingen havneby i nærheten, er det kjøpmannen selv som spør. PC-styrte bygder får ikke oppdrag.
58. **M67 – Bygda vokser i trinn (v1.06).** Fem trinn: ny bosetting, grend, bygd, kirkested og markedsbygd. Hvert trinn har noen få krav
    (folk og bygg) som vises med framdrift i målvinduet, og gir noe nytt. Et trinn mistes aldri. Ingen bygg som fantes før, blir låst.
    - *Hamlet* (6 hus, én vinter): oppdrag fra tettstedene, og flere familier vil flytte inn.
    - *Village* (60 folk, handelsbu, urtebu): bygda kan bygge **gjestgiveri** (nytt bygg nr. 48).
    - *Parish* (70 folk, 80 før v1.07, kirke, skolestue): folk kommer til kirke fra lenger unna (1,5 ×).
    - *Market village* (85 folk, 100 før v1.07, gjestgiveri, smie, forhold 40): **høstmarked** hvert år, der overskuddet av det som er satt til salgs,
      går for 1,4 ganger prisen.
    Gjestgiveriet: reisende tar inn i sommerhalvåret, spiser av maten i bygda, betaler for seg og har nytt å fortelle (litt bedre humør).
59. **M68 – Mer liv på kartet (v1.06).** Bare visning: gnister og glød fra essa når smeden arbeider, hesten foran plogen, slåmaskinen og riva,
    dampskipet ved handelsbua når det er ventet, og boder ved handelsbua under høstmarkedet.
60. **M69 – Ryddigere ressurslinje (v1.06).** Ikoner med tall i stedet for tekst; forklaring når man peker. Maten og veden blir røde når de
    ikke rekker en måned. En knapp på linja lar spilleren velge hva som vises, og valget huskes.
61. **M70 – Kai (v1.07, ønske fra Trygve).** Ved havet kan bygda legge en kai av tømmer og stein som dampskipet legger til. Kaia går fra
    stranda og ut: 2–4 ruter bred og 5–14 lang, og den kan snus. Minst 60 % av den står i havet, den ytre enden må ha åpent hav til
    skipet på tvers, og den indre må nå land i bygda. Folk kan gå på den. Handelen krever fortsatt handelsbu ved sjøen, og uten kai
    går alt som før. Med ferdig kai kommer skipet hver 10. dag i stedet for hver 20. og tar 300 varer hver vei i stedet for 120, og
    bygda regnes som havn for skipene til datterbygdene. Bygdestyreren bygger kai når bygda har handelsbu ved sjøen.
62. **M71 – Ånden (v1.08, ønske fra Trygve).** Bare visning. Når noen dør, stiger en blek ånd opp fra den døde i svart røyk (6 sekunder),
    og kameraet glir dit så den døde ligger midt på skjermen. Dør flere tett på hverandre, får alle sin ånd, men kameraet flyttes høyst hvert
    6. sekund. Det flyttes ikke mens spilleren bygger, tegner vei, drar i kartet eller er i pausemenyen, og spilleren kan alltid ta over.
    Kan slås av i pausemenyen. Savnede får ingen ånd: folket vet ikke hvor de ligger.
    I samme runde: styreren bygger kolmile, smie og gjestgiveri og kjøper jern til smia, veien hans kan starte på alle sider av
    sentrum (Granbygd lå ved ei elv og fikk aldri vei eller handel), og kjøpmannen går i land og bort til handelsbua.
    Kravet til folketall i de to siste trinnene er senket: gjennomspilling i 25 år viste at bygdene flater ut på rundt 80 folk.

### Planlagt (v1.09–v1.14, 24. desember 2026)

Kodes i denne rekkefølgen: M73, M72, M74, M75, M76, M77. Spesifikasjoner: `docs/SPEK-M72.md` og `docs/SPEK-M73-M77.md`.

63. **M72 – Slekt og nabohjelp mellom bygdene (ferdig, v1.10, ønske fra Trygve).** Folk flytter mellom bygdene på kontinentet og gifter seg på
    tvers, med gener, ferdigheter og slekt i behold. En bygd som mangler mat eller ved, ber naboene om hjelp, og folk som har mistet
    hjemmet, kan be om å få komme. Spilleren svarer ja eller nei, og naboene husker det når spilleren selv trenger hjelp. Fremmede
    kommer fortsatt, men sjeldnere. Folk og varer er på reise, med fraktreglene fra M73. Grunnen: de andre bygdene er fullt
    simulert, men var bare handelssteder. De som drar, går selv til dalkanten og venter på hverandre, og de som bærer hjelp, er borte til de har
    gått begge veier. Sier naboen nei når spilleren ber, får spilleren beskjed. Lagringsformat 70.
64. **M73 – Frakt på ordentlig (ferdig, v1.09, ønske fra Trygve).** Ingen vare dukker opp på gården av seg selv. Det som kjøpes,
    ligger ved handelsbua eller kaia til noen har båret eller kjørt det til et lager, og det som selges, må fraktes dit først. Store
    ting (slåmaskin, hesterive, treskeverk, vedovn) krever hest, vogn og sammenhengende kjerrevei hele veien, og kai når de kommer
    med skip. Stålplogen kan også tas med kløv. Mangler et ledd, blir varen ikke kjøpt, og handelsvinduet viser hva som mangler.
    Bygda kan bygge landeveien videre ut av dalen. Dyr drives til bygda i stedet for å stå i fjøset med en gang. Grunnen: Trygve
    vil ha realisme, og veiene, vogna og kaia får en virkelig oppgave. Målt på seks kart har bare 6 av 48 startsteder landevei
    helt fram til et tettsted i dag, og det mangler 5 km i median. Derfor hører veien ut av dalen med.
    - **Last ved bua og kaia:** 160 plasser ved handelsbua og naustet, 400 på kaia. *(Ferdig, fase A.)*
    - **Snødybde (ønske fra Trygve):** snøen regnes av millimeter nedbør på kuldegrader (1 mm gir 1–2 cm etter kulden), smelter etter
      temperaturen, og regn på snø tar dybde i tillegg. *(Ferdig, fase 0.)*
    - **Slede (ønske fra Trygve):** fra 20 cm snø erstatter slede både vogn og kjerrevei. Hesten holder full fart til 1 m snø, så synker
      farten jevnt til 0 ved 2 m.
65. **M74 – Jord som slites (ferdig, v1.11).** Åkeren blir sliten av samme vekst år etter år, og hviler seg med brakk, vekstskifte
    og gjødsel. Spilleren velger vekst per åker, eller lar bygda skifte selv. Grunnen: den beste åkeren var den beste for alltid, og
    gjødselen gjaldt bare ett år (pilar 1 og 2). «Rotate» legger høyst en tredel av åkrene brakk om gangen og gir høyst halvparten av dem
    samme matvekst, ellers ville alle åkrene hvilt samme år. Lagringsformat 71.
66. **M75 – Vennskap og uvennskap (ferdig, v1.12).** Folk blir venner av å arbeide og bo sammen, og uvenner av ting som har
    hendt: arvestrid, brann, krangel. Det påvirker humør og hvem som gifter seg, og kan forsones. Hver voksen husker høyst seks
    forhold, og de er alltid gjensidige. Arbeid og naboskap leger ikke et nag: det gjør bare tida, jula og en felles gravferd. Der det
    alt er nag, krangler naboene lettere igjen, og en krangel gir nag med en gang når de to ikke er venner, ellers ble nesten ingen uvenner. Venner av den døde følger til graven.
    Samtidig rettes en feil fra M40: kirke, lov, vinduer, røyk, pynt, høytider, brann, sykdom og kår sto som humørgrunner i
    personvinduet, men flyttet aldri humøret. Nå gjelder alle grunnene som vises.
67. **M76 – Saker på tinget (ferdig, v1.13).** Høyst én sak i året, og bare når det er grunn til det: arvestrid, beite på enga, farsott i landet,
    skogen, veien ut, fattigfolk, skolen og kornlån til en nabobygd. Hver husstand mener det den tjener på, og spilleren velger fram til tinget. Velger
    spilleren ikke, avgjør flertallet; går spilleren mot flertallet, blir taperne misfornøyde i 60 dager. Samme sak kommer tidligst hvert fjerde år, ellers
    gikk de tre vanligste på rundgang. Uenighet gjør kjente fra hver sin side litt dårligere venner. To lover kan gjelde samtidig når bygda har tingstue.
    Skogsaken reises når en tømmerhogst har under 400 trær innen rekkevidde (ikke 200 trær innen 100 ruter: det skjer aldri, for skogen vokser igjen).
68. **M77 – Slektens vei videre (v1.14).** Når et spill slutter, kan slekta fortsette et annet sted. Ettermælet har knappen «Carry the family on»
    når noen av grunnleggernes slekt lever, og etter ti år kan det også velges fra pausemenyen. Tre valg, bare de mulige vises: en datterbygd
    spilleren har, en nabobygd der slekta bor (spilleren tar over fra styreren), eller en ny dal (en husstand på minst seks bryter opp). Den gamle
    bygda går videre med en bygdestyrer og kan besøkes og handles med. Kontinentet, veiene og naboforholdene er som før. Hver bygd er ett kapittel
    med egen startdag, egne mål og egne poeng; slektsboka samler dem. Er hele slekta borte, er ettermælet det siste.
69. **Små bygder over tid (v1.14.1).** Målt på 15 daler: seks folk som bryter opp over land, døde ut i tre av dem. Tre regler retter det.
    De som bryter opp (også til en datterbygd), er minst seks folk *og* minst fire arbeidsføre når bygda har så mange å avse. Bygdestyreren
    setter alltid noen i åkeren når det står modent korn, også i en liten bygd: før sto det til frosten tok det. Og når et hus brenner, reddes
    halvparten av veden i huset og følger familien til det nye. Spilleren får varsel når modent korn står uten folk til å høste.
    Hvor lenge veden rekker, regnes nå til det første bebodde huset går tomt når veden i skjulene deles best mulig. Før ble ved i andre hus regnet
    med, enda ingen flytter den: i en mild dal sto det «nok for flere år» mens nye familier frøs i hjel hver vinter.
70. **Seks rapporter fra spilleren (v1.14.2, desember 2026).** Det spilleren bestemmer, skal virke straks, også på pause: ordrene ventet før på
    neste tick. Mens stedet velges, viser en ramme nøyaktig hvor startlageret blir liggende. Åker og eng kan være inntil 24×24, så de kan
    utvides; en vegg fester seg til en løs veggende eller et bygg i nærheten, tomta går utenom ruter som ikke kan dyrkes, og en lukket tomt som
    ikke er lov, blir rød med grunnen. Tegner spilleren inntil en åker av samme slag, foreslås en utvidelse; et klikk gir en egen åker. Valget
    står i planvinduet. En åker over standardbredden + 4 slås bare sammen når spilleren ber om det, så bygdestyreren bygger som før.
    Tinget sier hva saken gjelder og hva vedtaket fører til. Lagrene har bordgolv og skurtak over den nordre halvdelen; oppgraderingen
    (nå «Full roof») dekker nesten alt.
71. **M78 Meldinger som forklarer seg, og råd (ønske fra Trygve, v1.15).** En melding om kyrne og tinget ble ikke forstått, og vinduet «Assembly» sa heller ikke hva den gjaldt.
    - **Meldingene øverst på skjermen** er egne linjer som kan klikkes. Et klikk åpner «Events» med forklaringen.
    - **«Events» (H) er meldingshistorikken.** Den lagres med bygda (de siste 500), kan filtreres etter tema, og hver melding kan klikkes: *What it means*, *What you can do*, og knapper som viser stedet, velger bygget eller åpner vinduet det gjelder. I eldre lagringer fylles den fra krøniken.
    - **«Assembly»** viser siste avgjørelse: hva saken gjaldt, hva som ble bestemt og av hvem, hva det fører til, og om det fortsatt gjelder. Eldre saker står under.
    - **«Advice» (N)** er rådgiveren: det viktigste bygda bør gjøre nå, i tre grupper (now, soon, ideas), hver med hvorfor, hva og en knapp. Rådene regnes ut fra bygdas tilstand hver gang, i hele spillet, og er uavhengige av innføringen for nye spillere. Bare visning; simuleringen er uendret.

## Regel for endringer

Endringer i grunnpilarene eller MVP-listen skrives inn i dette dokumentet **før** de kodes, sammen med en kort begrunnelse. Nye ideer går til listen over parkerte ting, ikke rett inn i koden.

### Endringslogg
- **M73 fase E (ønske fra Trygve):** handelsvinduet viser for hver stor ting hva som er klart og hva som mangler, med «Show me» og «Build the
  road to …». Veiverktøyet viser hvilke lagre og hus som ligger nær nok veien. Varene ligger synlig ved bua og kaia, innføringen gir ett råd,
  og bygdestyreren bestiller store ting først når de kan hentes hjem, og legger vei mellom bu, kai og lager først. M73 er ferdig (v1.09).
- **M73 fase D (ønske fra Trygve):** heller ikke dyr, hester og varer mellom egne bygder dukker opp av seg selv. En driftekar kommer med
  dyra som er kjøpt for korn og får betalt når han er framme. Skipet mellom bygdene tar det folk har båret til naustet eller kaia. Hester
  leies hjem eller settes i land ved en kai. En datterbygd over land får bare med det folk, hester og vogner kan bære. Lagringsformat 69.
- **M73 fase C (ønske fra Trygve):** bygda kan bygge landeveien videre fra dalkanten til et tettsted. Kontinentkartet viser traseen med
  lengde, dagsverk og tømmer; 2–6 personer drar ut i sommerhalvåret og spiser av bygdas lager. Hver ferdig km teller for alle.
  Veiarbeidere langt inne i dalen legger nå rute etter rute i stedet for å gå hjem mellom hver. Lagringsformat 68.
- **M73 fase B (ønske fra Trygve):** store ting (ovn, slåmaskin, rive, treskeverk, plog, vogn) krever hest og vogn på sammenhengende
  vei, eller slede på 20–175 cm snø, både på reisen og fram til lageret. Skipet setter dem bare i land ved en kai. Over 1 m går hesten
  saktere, og ved 2 m settes lasset igjen. Plassen på en reise måles i `load`. Lagringsformat 67.
- **M73 fase A (ønske fra Trygve):** det som kjøpes og selges, ligger ved handelsbua eller kaia og må bæres til og fra lagrene, og handelen
  gjøres i tettstedet med det den reisende har med. Lagringsformat 66.
- **M73 fase 0 (ønske fra Trygve):** snødybden regnes av millimeter nedbør, med snøens vann som eget tall. Lagringsformat 65.
- **Plan 24. desember 2026:** M72–M77 lagt inn som planlagt (punkt 63–68). M73 frakt er et ønske fra Trygve og kodes først.
- **v1.05 (ønske fra Trygve):** handelen mellom bygdene kommer i gang, og folketallet er målt og rettet over 35 år (punkt 56). Lagringsformat 62.
- **v1.04 (M65, ønske fra Trygve):** kjøpmannen i tettstedet selger redskap bygda ikke kan lage (hesterive, stålplog, treskeverk ved siden av slåmaskin, glass og ovn), og smia lager håndverktøy og hestesko. Grunnen: penger, hester og veier trengte noe å brukes til, og smia var bare en passiv bonus.
- **v1.03 (M64, ønske fra Trygve):** innføring med råd i starten som kan slås av. Grunnen: spillet har blitt stort, og den første vinteren dreper bygda til den som ikke vet hva som haster. Bare visning; lagringsformatet er uendret.
- **v1.02 (M63, ønske fra Trygve):** PC-styrte bygder med ekte simulering, bygdestyrer i kjernen, besøk og handel med dem. Folk tar ikke lenger lange omveier etter én stokk, og de spiser og tar med niste før lange turer (veiarbeidere inntil fem måltider): de sultet i hjel på veiarbeid langt ute. Grunnen: landet blir levende, og veiene og skipene får naboer å gå til. Lagringsformat 60.
- **v1.01 (M60–M62, ønske fra Trygve):** stier der folk går, veier spilleren bygger, kløvsal og vogn til hesten, tettsteder med landeveier og dampskipsleder på kontinentet, og handel over land. Grunnen: veiene får et mål, innlandet får handel (før bare ved sjøen), og hesten får en rolle utenom åkeren. Lagringsformat 59.
- **v0.2:** Kamera og tidsskala som i Songs of Syx. Navn, egenskaper, familie og gensystem lagt inn (ny pilar 4). Kontinent med tre regioner og skipstrafikk beskrevet.
- **v0.3:** Kartgenerator fra starten i stedet for håndlaget dal – den er grunnmuren alt annet bygger på. Nytt kapittel om kartgenerering. Milepælene starter med kontinent- og dalgenerator uten folk. Ingen kode eller systemer hentes fra Rumours.
- **v0.4:** Hav bare i vest og nord, riksgrense i øst og sør med nabolandet utenfor. Flatbygdene er innland uten kyst og havfiske. Regionene følger vannskillet. Eget fiskeressurskart med tilfeldige fiskebanker (med kvalitet), gyteplasser for skrei i nord, fjordfiske og lakseelver.
- **v0.5:** Seks grunnformer for kystlinjen gir mer variasjon mellom seeds. Øykjede av Lofoten-typen med skjermet fjordhav innenfor, der skreien gyter.
- **v0.6:** Tydeligere grunnformer (kraftigere kontrollpunkter, mindre vridning). Nye spesialformasjoner: skjærgård, store innsjøer og høyfjellsvidde, hver med egen sannsynlighet.
- **v0.7:** Fjellplatå er standard for hovedfjellet (avslepne topper, daler og småvann); alpine tinder bare i nord, fordi alpint landskap hører til Nordland og ikke Vestlandet. Øygruppen lages nå ved erosjon av en stor fjellrygg (sund og fjorder med ulik avstand og bredde) i stedet for like enkeltøyer på rad.
- **v0.8:** Asymmetrisk terrengprofil: bratt fra vest, slak og gradvis senkning østover ned til Flatbygdene (ingen stup). Fjellbeltet flyttet litt vestover og riksgrensen litt østover, slik at Flatbygdene beholder mest dyrkbar jord. Myke kanter på høyfjellsvidden.
- **v0.9:** Dalkartet (M2) beskrevet: 3×3 km, 1000×1000 ruter à 3 m, bosetting på hvilken som helst landrute, arv fra kontinentet og lokal forming. Laget rett i C++.
- **v0.10:** M3 får trær og steinblokker som enkeltobjekter i dalkartet, fordi hogst og steinbrudd i M4 trenger dem, og veifinningen må testes i ekte terreng. Dyr i dalen venter (husdyr og jakt er parkert). Design: `docs/superpowers/specs/2026-12-08-m3-nybyggere-design.md`.
- **v0.11:** M7 deles: lagring, grensesnitt og balanse blir M7; stein, steinbrudd, kornlåve og stabbur blir ny milepæl M8. Design: `docs/superpowers/specs/2026-12-10-m7-lagring-grensesnitt-balanse-design.md`.
- **v0.12:** M8 ferdig: stein, steinbrudd, kornlåve og stabbur, med kornsvinn som gjør lagerbyggene verdt å bygge. MVP-lista er komplett. Design: `docs/superpowers/specs/2026-12-11-m8-stein-og-lagerbygg-design.md`.
- **v0.13:** Etter MVP: M9 Husdyr og høy (kyr, fjøs, slåtteng, høy, ost) og M10 Seter og stølsdrift. Setra forutsetter dyr, så husdyr kommer først. Seter tas ut av parkert-lista; husdyr utover kyr blir stående der. Design: `docs/superpowers/specs/2026-12-12-m9-husdyr-og-hoy-design.md`.
- **v0.14:** M9 ferdig: kyr i fjøs, slåtteng og høy, ost som mat; uten høy dør kyrne om vinteren. Kornlåven tar også høy. Neste: M10 Seter og stølsdrift.
- **v0.15:** Etter ønske fra Trygve: nytt kapittel «Vær, høyonn og byggeskikk». Høy må tørke på hesjer i noen uker og tas inn etter tørre dager (krever vær) – ny M10. Spilleren skal kunne velge størrelse og utførelse på bygg, og trebygg uten steingrunnmur råtner etter få år – ny M11. Seter flyttes til M12.
- **v0.16:** M10 ferdig: dagsvær med varsel, gras på hesjer som tørker i et par uker og tas inn etter tre tørre dager, råte i lange regnperioder og tap ved vinter. Neste: M11 Byggevalg, grunnmur og forfall. Design: `docs/superpowers/specs/2026-12-13-m10-vaer-og-hoyonn-design.md`.
- **v0.17:** M11 ferdig: bredde og dybde per bygg innenfor typens grenser (kostnad og kapasitet følger arealet), steingrunnmur for tømmerbygg, forfall (4 år uten grunnmur, 50 med), vedlikehold med tømmer og sammenfall. Neste: M12 Seter og stølsdrift. Design: `docs/superpowers/specs/2026-12-14-m11-byggevalg-grunnmur-forfall-design.md`.
- **v0.18:** M12 ferdig: kyr hjemme beiter ned slåttenga fra sommeren av, setra må stå minst 60 ruter fra bygda, buføring i seterperioden (dag 60–149) og heimføring dag 150, 1,5 ganger melk på setra. Neste milepæl er ikke satt. Design: `docs/superpowers/specs/2026-12-15-m12-seter-og-stolsdrift-design.md`.
- **v0.19:** Etter ønske fra Trygve: ny M13 Bro – tømmerbro over vann som ikke kan vades, slik at bygda når land på andre siden. Design: `docs/superpowers/specs/2026-12-16-m13-bro-design.md`.
- **v0.20:** M13 ferdig: tømmerbro (1–2 × 2–16 ruter) over elv og innsjø, ferdig bro slår sammen bygdas område med landet på andre siden; riving og sammenfall deler det igjen, og folk på feil side flyttes hjem. Neste milepæl er ikke satt.
- **v0.21:** Ny M14 Fiske (fra parkert-lista «Fiske og båter»; båter, fiskebanker og skreifiske er fortsatt parkert). Design: `docs/superpowers/specs/2026-12-17-m14-fiske-design.md`.
- **v0.22:** M14 ferdig: fisk som mat, fiskebu ved hav, innsjø og lakseelv, ferskvann islagt om vinteren. Neste milepæl er ikke satt.
- **v0.23:** Ny M15 Humør og sorg (fra kapittelet «Nybyggere»: dødsfall i nær familie påvirker humøret). Flytting ut av bygda ved dårlig humør er parkert. Design: `docs/superpowers/specs/2026-12-18-m15-humor-og-sorg-design.md`.
- **v0.24:** M15 ferdig: humør som følger hus, mat, varme og variert kost, sorg når nær familie dør, og humøret endrer arbeidstempoet (±20–25 %). Neste milepæl er ikke satt.
- **v0.25:** Ny M16 Innflytting og utflytting (fra parkert-lista «Utflytting»): husholdninger med trist snitthumør i 30 dager flytter; ledige hus trekker nye familier når humøret og maten er god. Design: `docs/superpowers/specs/2026-12-19-m16-innflytting-og-utflytting-design.md`.
- **v0.26:** M16 ferdig: utflytting etter 30 dager med trist snitthumør i husstanden, innflytting til ledige hus når humøret (≥ 65 %) og maten (20 dager) holder, utenom vinteren. Neste milepæl er ikke satt.
- **v0.27:** Ny M17 Naturfarer: flom og snøskred (fra parkert-lista; uår blir stående). Design: `docs/superpowers/specs/2026-12-20-m17-naturfarer-design.md`.
- **v0.28:** M17 ferdig: flom- og rasfare som dallag og overlegg, vårflom og regnflom som skader bygg (halvt med grunnmur), åkre, hesjer og stokker, snøskred som tar bygg og folk om vinteren. Faren vises før man bygger. Neste milepæl er ikke satt.
- **v0.29:** Ny M18 Uår: godt år, vanlig år eller uår, med virkning på vår, frost og avling. Design: `docs/superpowers/specs/2026-12-21-m18-uar-design.md`.
- **v0.30:** M18 ferdig: godt år (20 %, frost 10 dager senere, avling 120 %), vanlig år og uår (20 %, våren 10 dager sein, frost 15 dager tidlig, avling 70 %); det første året er vanlig, og året varsles om våren. Neste milepæl er ikke satt.
- **v0.31:** Etter prøvespilling (Trygve): nabodaler og utforsker lagt på parkert-lista. Å finne tilbake til bygda på kontinentkartet står i arbeidslista (`docs/PORTING.md`).
- **v0.32:** Ny M19 Vern mot farer: flomvoll og skredvoll. Design: `docs/superpowers/specs/2026-12-22-m19-vern-mot-farer-design.md`.
- **v0.33:** M19 ferdig: flomvoll (rekkevidde 6) og skredvoll (rekkevidde 8) av stein senker faren til en firedel rundt seg. Neste milepæl er ikke satt.
- **v0.34:** Ny M20 Nabodaler (fra parkert-lista, ønske fra Trygve). Design: `docs/superpowers/specs/2026-12-23-m20-nabodaler-design.md`.
- **v0.35:** M20 ferdig: kantknapper til nabodalene (3 kontinentruter bort), bygda venter, «Tilbake til bygda (retning)», og ny bygd i en nabodal spør først. Neste milepæl er ikke satt.
- **v0.36:** Ny M21 Innerster og kjøp av ku (fra prøvespilling). Design: `docs/superpowers/specs/2026-12-24-m21-innerster-og-kjop-av-ku-design.md`.
- **v0.37:** M21 ferdig: innerster i hus med ledige senger, varsel om folk uten hus fra dag 150, kjøp av ku for 60 korn (ikke om vinteren). Neste milepæl er ikke satt.
- **v0.38:** Ny M22 Utforsker (ønske fra Trygve): ressursene skjules til de er utforsket. Design: `docs/superpowers/specs/2026-12-25-m22-utforsker-design.md`.
- **v0.39:** M22 ferdig: kjent-kart i celler på 10×10 ruter, utforskerbu (8 tømmer, 2 utforskere), funn i hendelsene, ressursoverleggene skyggelegger ukjent land, kontinentkartet uten ressurser. Tetthet av forekomster justeres senere (seed 42-dalen har bare én, 555 ruter fra startstedet). Neste milepæl er ikke satt.
- **v0.40:** Grafikk, første runde (ønske fra Trygve): folk og vindusrammer fra Blender. Design: `docs/superpowers/specs/2026-12-26-grafikk-1-folk-og-rammer-design.md`.
- **v0.41:** Grafikk, andre runde (ønske fra Trygve): bakketeksturer i dalen. Design: `docs/superpowers/specs/2026-12-27-grafikk-2-bakke-design.md`.
- **v0.42:** Ny M23 Lik, begravelse og gravplass (ønske fra Trygve). Design: `docs/superpowers/specs/2026-12-28-m23-begravelse-design.md`.
- **v0.43:** M23 ferdig: lik der man døde, gravplass (5×5) legges ut av bygda, bærer og graver, følget (nær familie og husstand) legger ned arbeidet og får sorgen halvert, råtnende lik senker humøret, jord etter 40 dager. Fra prøvespilling: en tomt som venter på stein får den fra steinbruddet før rydding og annet arbeid, og steinbryterne bærer selv når stakken er full. Neste milepæl er ikke satt.
- **v0.44:** Ny M24 Arbeidsprioriteter (ønske fra Trygve). Design: `docs/superpowers/specs/2026-12-29-m24-arbeidsprioriteter-design.md`.
- **v0.45:** Vinduer som står stille (ønske fra Trygve, etter SoS): faste vindusstørrelser, tittellinje med lukkeknapp, knapper samlet nederst og «Riv» med spørsmål, byggemeny som verktøylinje med kategorier, vinduer langs kanten. Design: `docs/superpowers/specs/2026-12-30-vinduer-design.md`. ✅ Ferdig.
- **v0.46:** Ny M25 Byggeplan med valg (ønske fra Trygve). Design: `docs/superpowers/specs/2026-12-31-m25-byggeplan-design.md`. ✅ Ferdig.
- **v0.47:** Grafikk, tredje runde: trær, steinblokker og tak. Design: `docs/superpowers/specs/2027-01-02-grafikk-3-trær-og-tak-design.md`.
- **v0.48:** Grafikk, fjerde runde: åker, eng, varer og kyr. Design: `docs/superpowers/specs/2027-01-03-grafikk-4-jorder-varer-og-kyr-design.md`.
- **v0.49:** Grafikk, femte runde: hesjer, bro, voller og gravplass. Design: `docs/superpowers/specs/2027-01-04-grafikk-5-hesjer-bro-voller-graver-design.md`.
- **v0.50:** M26 vannkraft: kvernhus og mel. Design: `docs/superpowers/specs/2027-01-05-m26-kvernhus-design.md`.
- **v0.51:** M27 sagbruk og bordkledning. Design: `docs/superpowers/specs/2027-01-06-m27-sagbruk-og-bord-design.md`.
- **v0.52:** M28 myrmalm, blesterovn og jernverktøy. Design: `docs/superpowers/specs/2027-01-07-m28-myrmalm-og-jern-design.md`.
- **v0.53:** M29 jakt: jegerbu, kjøtt og utjakting. Design: `docs/superpowers/specs/2027-01-08-m29-jakt-design.md`.
- **v0.54:** M30 lin og klær: linåker, vevstue og klær mot kulda. Design: `docs/superpowers/specs/2027-01-09-m30-lin-og-klaer-design.md`.
- **v0.55:** M31 sau og ull: sauefjøs, kjøp av sau, lamming, klipping, ull i vevstua. Design: `docs/superpowers/specs/2027-01-10-m31-sau-og-ull-design.md`.
- **v0.56:** Fra spilletest: daglig temperatur, snø når det er kuldegrader, snødekke som ligger til det smelter på plussgrader, og ingen såing i snø.
- **v0.57:** Trygve ba om at hele parkert-lista tas. Krig tas ikke med (visjonen: naturen er motstanderen, ikke fiender); diplomati bare som forholdet til nabolandet i handelen. M32 fullt gensystem.
- **v0.58:** M33 prospektering: skjulte forekomster, spor fra utforskeren, skjerp som finner dem.
- **v0.59:** M34 båter og havfiske: naust, fiskebank som båtene finner, skreisesong om vinteren.
- **v0.60:** M35 flere husdyr: geit, gris og hest, slakt om høsten, skinn fra slakt og jakt, klær av skinn.
- **v0.61:** M36 naturfarer: stormflo, jordskred og steinskred med farelag, vern og overlegg.
- **v0.62:** M37 utforsking i nabodalene: utforskerens langtur gjør nabodalens ressurser kjent.
- **v0.63:** M38 datterbygder og skipsfart: flere bygder samtidig, nybyggere fra morbygda, skip mellom naustene.
- **v0.64:** M39 handel med nabolandet: handelsbu, kjøpmann om sommeren, selg/kjøp per vare, forhold og priser.
- **v0.65:** M40 klasser, kirke og bygdelov: bønder og husmenn, kirke med humør, tre lover og et årlig ting.
- **v0.66:** M41 lyd: syntetiserte lyder for bakgrunn, arbeid og hendelser; M slår av og på.
- **v0.67:** M42 bord til finere bygg (kirke, handelsbu, våningshus), glass og vedovn kjøpt av kjøpmannen, penger, hester og slåmaskin.
- **v0.77:** M47 husbrann og brønn: flammer og røyk på kartet, brannfare i planvinduet, sorg over huset (−20 i 40 dager), dødsårsaken brann, lagringsformat 39.
- **v0.78:** M48 tørrfisk og hjell: fisk som henger på kartet (brunere jo tørrere), linjene i byggvinduet, varen tørrfisk med eget ikon, hendelsen «fisken råtnet», lagringsformat 40.
- **v0.79:** M49 kolmile og tjære: mila og tjærebrenneriet på kartet (røyk når de brenner, rødt glimt når mila står uten tilsyn), ikoner for kull og tjære, kullet i blesterovnens byggvindu, hendelsen «mila brant til aske», lagringsformat 41.
- **v0.86:** Fra spilletest: ombygging – byggevalg kan legges til et ferdig bygg (tak over lageret, steingjerde rundt åkeren, ysteri i fjøset …). Bygget er i bruk mens folk bærer materialene og arbeider; kan avlyses, og det som er levert, går til lager igjen. Lagringsformat 47.
- **v1.14:** M77 slektens vei videre: et nytt kapittel i en datterbygd, en nabobygd eller en ny dal, den gamle bygda med styrer, og slektsboka. Lagringsformat 74.
- **v1.15:** M78 meldinger som forklarer seg: meldingene kan klikkes og lagres med bygda, «Assembly» viser siste avgjørelse, og vinduet «Advice» (N) sier hva bygda bør gjøre nå (ønske fra Trygve).
- **v1.14.2:** seks rapporter fra spilleren: ordrer på pause, ramme for startlageret, større åkrer og lettere tegning, tydeligere tekst fra tinget, tak over lagrene.
- **v1.14.1:** små bygder klarer seg bedre: nok arbeidsføre i følget, modent korn blir høstet, og ved reddes ut av et hus som brenner.
- **v1.13:** M76 saker på tinget: åtte saker med to valg hver, stemmer fra husstandene, og to lover samtidig med tingstue. Lagringsformat 73.
- **v1.12:** M75 vennskap og uvennskap, med virkning på humør, giftermål og gravferd. Alle humørgrunnene som vises, flytter nå humøret. Versjonen står tydelig på startsiden. Lagringsformat 72.
- **v1.11:** M74 jord som slites: åkerjorda blir trøtt av samme vekst, og hviler seg med brakk, vekstskifte og gjødsel. Vekst velges per åker, eller «Rotate».
- **v1.10:** M72 slekt og nabohjelp: folk flytter og gifter seg mellom bygdene, og bygder i nød ber naboene om mat, ved eller tak over hodet.
- **v1.09.1:** Rapportvinduet (ønske fra Trygve): Ctrl+B åpner et vindu overalt i spillet, der spilleren skriver ned en feil eller en idé mens spillet står stille.
  Rapporten blir en mappe på maskinen (`user://reports/`) med teksten, fakta om spillet, et bilde av skjermen og en kopi av bygda. Ingenting sendes over nettet.
- **v1.09:** M73 frakt på ordentlig: varene bæres fra bua og kaia, store ting trenger vei eller slede, bygda kan bygge landeveien ut av dalen, og kjøpte dyr kommer med driftekaren.
- **v1.08:** M71 ånden: svart røyk og en ånd over den som dør, og kameraet glir dit (ønske fra Trygve).
- **v1.07:** M70 kai for dampskipet (ønske fra Trygve), smie, gjestgiveri og bedre veier i de PC-styrte bygdene, kjøpmannen på kartet.
- **v1.06:** M66 oppdrag fra tettstedene, M67 bygda i trinn med gjestgiveri og høstmarked, M68 mer liv på kartet, M69 ressurslinja med ikoner. Lagringsformat 63.
- **v0.97:** Statistikkvinduet (T) er et eget stort vindu med åtte faner: oversikt (tallene nå og endringen siste år, folk, dager lagrene rekker, humør og helse), folk (alder, alderspyramide, fødte/innflyttede/utflyttede per år, hjem, kjønn, ulykkelige husstander), dødsfall (per år etter årsak, alle etter årsak, alder ved død), mat (hver matvare), materialer (ved, byggevarer, malm/jern/kull/tjære, lin/ull/skinn/klær), dyr (hvert slag og høyet), arbeid (hvem arbeider hvor, ferdighetene, arbeidere, bygg og forfall, penger og utforsket dal) og vær (temperatur og snø). Tidsrommet kan velges (alle år, 20, 5 eller 1 år); et klikk på et navn skjuler eller viser kurven. Historikken lagrer rundt seksti tall hver tiende dag. Lagringsformat 56.
- **v0.98:** Vedskjulet henter stokker som ligger på bakken innen 60 ruter når ingen lager har tømmer (fulle lagre gjør at hoggerne legger stokkene fra seg; før ble de liggende mens veden tok slutt). Varsellinja sier fra når minst 20 stokker ligger på bakken og lagrene ikke har plass («… logs lie on the ground – the stores are full: build a stockpile»), og et klikk viser den største haugen. Statistikkens akser får runde trinn, og en graf uten tall sier «Nothing yet». Isgang: bygdas område etter at isen går, er der de ferdige husene og lagrene står (før var det den største biten av det islagte området – i seed 7 ble hele bygda flyttet til den andre bredden og sultet i hjel). Om vinteren sier planvinduet fra når tomta bare nås over isen («Only reachable over the ice – after the thaw no one can get there. Build a bridge first»); det er lov, men ingen kommer dit når isen går. Lagringsformatet er uendret (56).
- **v0.99:** Statistikkvinduet får to faner til. «Production» viser hva bygda selv har laget hvert år: avlingene (korn, poteter, lin, høy), annen mat (ost, fisk, kjøtt), byggevarer (tømmer, ved, stein, bord) og håndverk (jern, klær, ull). Det som er kjøpt eller kommet med skip, regnes ikke med. «Trade» viser solgt og kjøpt per år, penger tjent og brukt per år, pengene over tid og solgt/kjøpt per vare siden grunnleggelsen. Knappen «Export CSV» skriver hele historikken til en fil (`user://statistikk/<bygd>_year<N>.csv`, én kolonne per tall) som kan åpnes i et regneark. Når historikken tynnes, beholdes årsskiftene, så tallene per år holder. Lagringsformat 57; i eldre lagringer er produksjonen og handelen før lasting ukjent (vises ikke).
- **v1.00:** M59 Slutten og katastrofen: valg av slutt i startmenyen (endeløs, målene, grunnleggernes slekt, femti år), ettermælet som egen side med poeng og portretter, «The valley was abandoned» når de siste flytter, scenariet «Dark Times Ahead» med en skjult katastrofe. Startsiden: scenario og kart først, kartvalgene under «Advanced map settings», et nytt tilfeldig kart hver gang.
- **v0.96:** Balansesjekk og lesbarhet. Balansebot-en kan kjøre flere seeds (`--seeds=42,7,2026 --check=1`) og sier selv BESTÅTT eller IKKE BESTÅTT: ingen bygd dør ut før år 5, minst 75 % lever ved slutten, og høyst 1,5 døde av sult og kulde per bygd og år. Startlageret legges helst der ingen naturfare når det (et jordskred tok en gang all maten første vår). For spilleren: ressurslinja er delt i grupper (folk, mat, brensel, byggevarer, håndverk, dyr; håndverksvarer vises først når bygda har noen); vintervarsel når veden ikke rekker resten av vinteren (fra dag 120) og når maten ikke rekker til skurden; et klikk på varsellinja flytter kameraet til neste person som sulter eller fryser, eller til en uthogd hogst; vinduet «Statistics» (T) viser grafer over folketall, mat- og veddager, humør, fødte, døde og dyr, ett punkt hver tiende dag fra grunnleggelsen (lagres med bygda, inntil 3000 punkter, så tynnes de ut). Lagringsformat 55.
- **v0.95:** Skogen vokser igjen (fra balansebot; som i Songs of Syx). Et tre som felles, blir en stubbe; et halvt til tre kvart år senere spirer et lite tre av samme slag, og det vokser ett trinn hver 60. dag til full størrelse (bjørk er mindre). Ingen ungskog der det står et bygg, en åker eller en tomt. Tømmerhoggerne feller bare trær som er store nok (størrelse 6 av 15, omtrent halvannet år etter hogsten), så ungskogen får stå; rydding av en tomt tar alt. Byggvinduet viser trær å felle og ungskog i rekkevidde. Tømmerhoggerne kan varme seg i koia på sin egen hogst (fyres med kvist, bruker ingen ved fra bygda), så hogsten går også om vinteren. I balansebot-en klarer nå alle åtte bygdene seg i ti år (før døde fem ut når skogen rundt bygda var hogd). Eldre lagringer: der dalen hadde skog som nå er borte, begynner skogen å vokse til. Ingen tilfeldighet (fast hash av ruta), så kart og forløp ellers er uendret. Lagringsformat 54.
- **v0.94:** Fra balansebot: kulde langt hjemmefra. Hun går hjem for å varme seg i tide etter avstanden (om høsten regnes full vinterkulde), tar bare en jobb når varmen rekker hele turen (ellers varmer hun seg først, eller blir hjemme), og kan varme seg i nærmeste fyrte hus, også naboens (man må fortsatt ha et fyrt hjem selv). Gravfølget går fra graven for å spise eller varme seg; før frøs de i hjel mens de ventet. Tømmerhogsten viser trær i rekkevidde, og et varsel sier fra når en hogst er hogd ut. Kuldedødsfallene i balansebot-en falt fra 262 til 14 på seks år. Lagringsformatet er uendret.
- **v0.93:** Fra balansebot: niste. Den som spiser ved et lager, tar med seg mat til ett måltid til (utforskeren til to) når det er minst ett måltid per innbygger på lager, og spiser nista der hun er når hun blir sulten. Før sultet utforskere i hjel langt hjemmefra med fullt lager. Nista vises i personvinduet. Balansebot (`tests/balance_bot.gd`) spiller bygda i flere år på alle startstedene og skriver en tabell. Lagringsformat 53.
- **v0.92:** Portrettene: kvinner og jenter har to fletter, kronflette eller oppsatt flettet knute, hatten er en rund filthatt, og klærne er uten striper. Skallede menn har en ren krans av kortklipt hår, og hår under hatt og lue har ikke lenger hull. Bare utseende; lagringsformatet er uendret.
- **v0.91:** M58 fase 2: livet setter spor. Utearbeid gjør huden værbitt, og den som overlever et skred, en husbrann, en farsott eller å nesten fryse i hjel, kan få et merke for livet (arr, brannsår, kopparr, frostskadd nese). Merkene nevnes i beskrivelsen og livshistorien; de er rent utseende og påvirker ikke spillet ellers. Portrettet i personvinduet lever (blunker, puster, skifter uttrykk). Kartfigurene har hår- og hudfarge fra portrettet. Portretter i hendelsesloggen, under varslene, på gravplassen og i bygdeboka (også i HTML-fila). Lagringsformat 52.
- **v0.90:** M58 fase 1: portrettene vises i spillet – i personvinduet med en kort beskrivelse («A tall woman with red hair and blue eyes. She has her father's nose.»), som stort portrett med nær slekt ved klikk, og i slektstreet. Malefilteret er droppet. Egne kropper for baby, barn, voksen og gammel av begge kjønn, hudteksturer etter alder, frisyrer, skjegg, skallethet, skaut, lue og hatt. Uttrykket følger humør, sorg, sykdom, sult og kulde; klærne følger årstid, klasse (husmenn har lapper) og om bygda har ull eller skinn.
- **v0.87:** M58 fase 0: utseendegener (`game/data/looks.json`) med arv, mutasjon og regionale snitt i kjernen, portrettstudio i Godot med detaljmaske og malefilter, prøveark i `docs/portrettark_*.jpg`. Portrettene vises ikke i spillet ennå. Lagringsformat 51.
- **v0.87 (M55 høytider):** jul (dag 262–268, juleøl av 2 korn per voksen dag 255, mat for 30 dager), sankthans (dag 78, bål ved vannet) og slåttegilde (første tørre dag etter at slåtten er i hus, 1 ost eller kjøtt per husstand). Fridager med bare mat, ved, dyrestell og gravferd; humør +15/+6/+8, fattig jul −8 i 20 dager. Hver høytid kan slås av i tinget. Lagringsformat 48.
- **v0.88 (M56 fløting):** en tømmerhogst innen 20 ruter fra en elv eller bekk med vannføring ≥ 4 kan «fløte tømmeret»: i vårflommen (dag 15–50 når det er mildt) og etter tre regndager på rad om sommeren bærer hoggerne stokkene til elva, og de driver nedover 2 ruter per tick (2 % setter seg fast per 100 ruter). Nytt bygg **lense** (nr. 45) på elvebredden fanger stokkene; lensearbeideren bærer dem til lager. Stokker forbi alle lenser eller ut av dalen er tapt. Lagringsformat 49.
- **v0.89 (M57 vintervei):** etter 10 dager på rad med −2 °C eller kaldere legger isen seg på innsjøer og elver med vannføring ≤ 40, og myra fryser; isen går etter 5 dager over +2 °C. Trygg is er en rask vei (0,8 × vanlig mark), og områdene på hver side blir ett. Den første uka og når isgangen nærmer seg, er isen usikker: veisøket unngår den (3 × kostnad), og den som står på den, kan gå gjennom (0,4 % per dag, dødsårsak «drowning»). Varsel 3 dager før isgang; ved isgang reddes folk på isen hjem. Med minst 20 cm snø og hest i stallen kjører folk med slede og bærer dobbelt så mye tømmer, ved og stein (én hest per fire bærere). Fiske i ferskvann stopper når isen ligger, ikke lenger fra første vinterdag. Lagringsformat 50.
- **v0.85:** Fra spilletest: vintertemperatur med havvarme etter avstand til kysten og 1 °C per 100 m; kodelagene uten havtoning; overleggene i dalen skaleres etter dalen, med melding når laget ikke varierer og forklaring for ressurslagene; omriss av tomtene over overlegget; ressurslinja og oversikten (B) viser all mat samlet, oversikten i kategorier.
- **v0.84:** M54 odel og kår: eier og arving per hus, generasjonsskifte ved giftermål og alder, kårfolk og kårstue (bygg nr. 44), arveregel i tinget, lagringsformat 46.
- **v0.83:** M53 ferdigheter: seks ferdigheter per person, øving, raskere arbeid, arv, den flinkeste får arbeidsplassen, lagringsformat 45.
- **v0.82:** M52 rovdyr: ulve- og bjørnetrykk per dal, angrep på beitedyr, vern fra budeie, folk, hund og ulvegrav (bygg nr. 43), jakt på rovdyr, varen hund, lagringsformat 44.
- **v0.81:** M51 sykdom og farsott: forkjølelse, lungebetennelse, blodgang og farsott, urtebua (bygg nr. 42), brønnen gir reint vann, blek figur og «N sick» i varsellinja, lagringsformat 43.
- **v0.80:** M50 bygdebok: krønike i lagringen, gårdsnavn i byggvinduet, bokvinduet med kapittelfaner og eksport til `user://bygdebok/`, lagringsformat 42.
- **v0.76:** M46 mål og scenarier: vinduet «Goals» (O), lyd når et mål nås, fem scenarier i hovedmenyen, tapsvinduet viser år og mål. Startstedet for scenarier velges fra kontinentlagene (raskt), ikke ved å lage daler. Matdagene i oversikten tar nå med poteter.
- **v0.75:** All spilltekst på engelsk (Trygve): nytt kapittel *Språk* og `docs/ORDLISTE.md`. Fem norske ord beholdes (seter, stabbur, hesje, skrei, dugnad). Regionene heter Fjordland, Lowlands og North Coast i spillet.
- **v0.74:** M58 ansikter fra gener planlagt (fra Rumours, raffinert), spesifisert i `docs/SPEK-ANSIKTER.md`. Ny hovedmeny med malt tittelbilde fra Blender (`tools/blender/build_title.py`): høstmorgen i en vestlandsdal med gard, fjord og bjørk, skyer, tåke, røyk og fallende løv.
- **v0.73:** Gjennomgang 16. desember 2026 (`docs/INNSPILL.md`): tolv nye spillelementer planlagt som M46–M57, spesifisert i `docs/SPEK-M46-M57.md`.
- **v0.72:** Fra Trygve: bygg og byggevalg som krever materialer bygda ikke kan skaffe ennå (stein uten steinbrudd, bord uten sagbruk), vises ikke i byggemenyen og planvinduet før materialet finnes.
- **v0.71:** M45 flere byggevalg (bolig, tak, åker, fjøs, kornlåve, oppgradering per bygg, rask byggemåte, pynt), nye bygg (potetåker, smie, skolestue, tingstue) og gjenbruk.
- **v0.70:** Sammenbygd gård: hus og fjøs som deler vegg, felles takdal, varme fra dyra sparer ved.
- **v0.69:** M44 påbygg (ønske fra Trygve): en ny tomt inntil et bygg av samme type blir en del av det når den er ferdig.
- **v0.68:** M43 tomt med vegger (ønske fra Trygve): åker og eng i fri form, hus som rektangel, L eller T.

## Åpne spørsmål

- Navn på kontinentet, regionene og nabolandet (arbeidsnavnene over kan endres).
- Skal nabolandet ha noen rolle (handel, innvandring, konflikt) senere?
- Skal Flatbygdene ha ferskvannsfiske i innsjøer?
- Eksakte tall for årslengde og livsløp – avgjøres ved testing.
- Størrelse på kontinentkartet (antall ruter).
