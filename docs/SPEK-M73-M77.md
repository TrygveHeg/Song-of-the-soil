# Spesifikasjon M73–M77: Frakt, jord, folk imellom, tinget og slektens vei videre

*24. desember 2026. Skrevet mot `main` på commit `a5752ff` (v1.08, lagringsformat 63). Legges i repoet som
`docs/SPEK-M73-M77.md`, ved siden av `docs/SPEK-M72.md`. Tallene er startverdier som balanseres etter spilletest, og
skal ligge i `SettlementParams` eller JSON.*

## Rekkefølge og numre

**M73 kodes først**, også før M72, fordi nabohjelpen i M72 skal fraktes med det M73 lager. Én milepæl er én
commit-serie med eget lagringsformat og egne tester.

| Rekkefølge | Milepæl | Versjon | Format | `EventKind` | `MoodReason` | `LifeKind` |
|---|---|---|---|---|---|---|
| 1 | M73 Frakt på ordentlig | v1.09 | 65 og ett per fase | 77–80 | – | – |
| 2 | M72 Slekt og nabohjelp (egen fil) | v1.10 | 70 | 81–89 | – | 15–16 |
| 3 | M74 Jord som slites | v1.11 | neste ledige | 90 | – | – |
| 4 | M75 Vennskap og uvennskap | v1.12 | neste ledige | 91–92 | 20–21 | 17–18 |
| 5 | M76 Saker på tinget | v1.13 | neste ledige | 93–94 | 22 | – |
| 6 | M77 Slektens vei videre | v1.14 | neste ledige | 95 | – | – |

Fase 0 i `SPEK-M72.md` (tre feil) kan tas før alt annet.

**Endret 24. desember 2026:** hver fase av M73 får sitt eget lagringsformat (fase 0: 65, fase A: 66), så formatnumrene for M72 og
M74–M77 er det neste ledige når de kodes.

---

# M73 – Frakt på ordentlig

**Ønske fra Trygve:** Varer skal fraktes. Store ting krever vogn, og vogna krever kjerrevei. En slåmaskin skal ikke
plutselig stå på gården. (Pilar 1, 3 og 5)

## Slik er det i dag

- `buy_wanted` legger alt rett på nærmeste lager med `store_direct`, uansett om lageret ligger ved handelsbua.
- `sell_surplus` tar varene rett fra lagrene, uten at noen bærer dem til bua eller kaia.
- `market_capacity` teller **stykker**. En mann til fots tar ti varer, og ti slåmaskiner teller som ti korn.
- `market_capacity` sjekker bare veien inne i dalen (`market_road`). `TownLink::road` brukes ikke, så vogna kjører
  over veiløst fjell.
- Skip mellom egne bygder, bestilte hester og dyr kjøpt for korn dukker opp i lager og fjøs med en gang.

**Målt 24. desember 2026** på seks kart (seed 42, 7, 2026, 1234, 99 og 5), 48 startsteder:
- **6 av 48** har landevei helt fram til et tettsted. To har havneby innen rekkevidde i lenkene sine.
- Strekningen uten vei, utenfor dalen, er i median **5 km**. Tre av fire har høyst 8 km, den lengste er 18 km.

Et krav om kjerrevei alene ville altså stengt de fleste bygder ute fra slåmaskiner for alltid. Derfor hører fase C med:
bygda kan bygge veien videre ut av dalen.

## Prinsippet

> En vare finnes alltid ett sted: på et lager, i lasten ved bua eller kaia, hos en som bærer den, eller på reise.
> Den skifter sted bare når noen flytter den.

## Fase 0 – Snødybde etter nedbør

**Ønske fra Trygve:** Snødybden følger hvor mange millimeter som faller når det er under null grader. Regn på snø tar dybde i
tillegg til smeltingen, som følger temperaturen.

I dag (`weather_day`) gir hver snødag 2,5 cm uansett nedbør, og regn tar alltid 3 cm. Ny utregning i to tall: `swe_` (snøens vann i
mm) og `snow_cm_` (dybden). Vannet bestemmer hvor mye som skal smelte, og dybden synker også når snøen setter seg.

### Nedbør i millimeter
Kartet har nedbør fra 0 til 1 (`wetness_`). Årsnedbøren i mm er `300 + 300·w + 2900·w²`. Om det er en våt dag, trekkes som før.
Mengden på en våt dag er:

```
snitt = årsnedbør / 365 / P(våt dag)          // P = rain_base + rain_per_precip × w
mm    = snitt × min(4, −ln(1 − u))             // u = hash01(sted, dag): mange små og noen store dager
```
`u` er en fast hash som i `temperature()`, så ingen tilfeldig trekning legges til. Tvunget vær i tester gir `mm = snitt`.

### Hver dag, i denne rekkefølgen
T er døgntemperaturen, S er `swe_` og D er `snow_cm_`.

```
1. Snøfall  (mm > 0 og T ≤ 0):   S += mm
                                 D += mm × k(T)            k = clamp(1 − 0,05·T, 1, 2) cm per mm
2. Regn     (mm > 0 og T > 0):   D −= 0,2 × mm             snøen klapper sammen
3. Smelting (T > 0):             M  = min(S, 4,5·T + 0,0125·mm·T)
                                 D ×= (S − M) / S ;  S −= M
4. Snøen setter seg:             Dmin = 0,25 × S           tettpakket snø, 400 kg/m³
                                 hvis D > Dmin: D −= 0,05 × (D − Dmin)
                                 D = max(D, 0,9 × Dmin)
5. S < 0,5:                      S = D = 0
```

- **1 mm nedbør gir 1 cm snø** ved 0 °C, 1,5 cm ved −10 °C og 2 cm ved −20 °C og kaldere.
- **Smelting:** 4,5 mm vann per plussgrad og dag. 30 mm regn ved 5 °C tar 6 cm dybde fra regnet og smelter 24 mm vann i tillegg.
- `snow_temp` settes fra 0,5 til 0. `snow_per_day`, `melt_per_degree` og `rain_melt` fjernes.
- `swe_` lagres og hashes. Eldre lagringer: `swe_ = 2,5 × snow_cm_`.
- Værfeltet viser «Snow, 12 mm (+14 cm). Snow depth 86 cm.»

### Prøvd på alle 48 startstedene, elleve vintre
Regnet i en egen prøve med spillets temperaturer. Tallene er 10 % / median / 90 %. Region 1 er Fjordland, 2 Lowlands og 3 North Coast.

| | Region 1 | Region 2 | Region 3 |
|---|---|---|---|
| Årsnedbør, mm | 766 / 1274 / 1510 | 588 / 607 / 645 | 569 / 598 / 644 |
| Største dybde i dag, cm | 5 / 12 / 120 | 55 / 82 / 119 | 48 / 76 / 111 |
| Største dybde ny, cm | 12 / 61 / 251 | 83 / 129 / 180 | 75 / 118 / 174 |
| Dager over 1 m | 0 / 0 / 105 | 0 / 16 / 85 | 0 / 8 / 76 |
| Dager på 2 m eller mer | 0 / 0 / 11 | 0 / 0 / 0 | 0 / 0 / 0 |
| Siste snødag i dag | 0 / 0 / 9 | 0 / 12 / 31 | 0 / 21 / 32 |
| Siste snødag ny | 0 / 0 / 22 | 1 / 17 / 36 | 0 / 26 / 37 |

Kysten har lite snø, og de høye, våte dalene i vest får svært mye (over 2 m, som i Røldal). **Se opp for våren:** snøen går 5 dager
seinere i median i Lowlands og North Coast, og åkrene kan ikke sås før den er borte (`sow_allowed`). Blir det for hardt, juster
smeltetallet 4,5 opp.

## Fase A – Last ved bua og kaia

**Ferdig (24. desember 2026).** Slik ble den, der den avviker fra teksten under:
- `CargoIn`/`CargoOut` prøves under `WorkKind::Supply` når en tur eller et skip er nær (`cargo_due`), ellers under `Haul`. Bare under
  `Haul` ble det nesten aldri båret noe, og de reisende dro tomhendt.
- Ved bua ligger det et utvalg av alt som er til salgs, høyst én full tur av hver vare. Hva stedet vil ha, avgjøres når den reisende laster.
- Den reisende laster det mest verdifulle først.
- Styreren velger en annen bygd bare når det er nok å selge der, eller nok bygda har råd til å kjøpe.
- Er bua borte når den reisende kommer hjem, blir lasset liggende på bakken (`Dropped`) til noen henter det.

### Data
Hvert ferdig bygg med `trade`, `quay` eller `boat` får to beholdninger, holdt utenfor `stock`:

```cpp
Goods cargo_in{}, cargo_out{};                    // kommet, men ikke båret bort / skal ut
Goods cargo_in_reserved{}, cargo_out_reserved{};
```

- `stock_in_stores` og `take_from_stores` skal **ikke** se lasten. En slåmaskin på kaia slår ikke gras.
- `goods_in_world` skal telle den, ellers går `books_ok()` i stykker.
- Plass (`cargo_room`): handelsbu og naust 160, kai 400, målt i `load` (fase B). Skipet laster ikke av mer enn det er
  plass til, og man betaler ikke for det som ikke kom i land.
- Kai og bu innen 40 ruter fra hverandre er samme handelssted. Skipet bruker kaia når den finnes, ellers bua.
- Riving nektes mens det ligger last der. Faller bygget sammen, flyttes lasten til nærmeste lager med plass som kan
  nås. Resten føres som tapt.

### Arbeid
Nye jobber under `WorkKind::Haul`, med samme `haul_for` som ellers (bæring, slede, kløv, vogn):
- `JobKind::CargoIn`: fra lasten til nærmeste lager som tar varen.
- `JobKind::CargoOut`: fra lager til bua eller kaia. Gjelder varer satt til «Sell» over nivået, og godtatte oppdrag.
- Slås en vare av, bæres `cargo_out` tilbake. Rekker maten under 30 dager, bæres matvarer tilbake uansett.
- Mat inn går foran annen frakt når maten rekker under 30 dager.

`sell_surplus` og `deliver_orders` tar fra `cargo_out`. `buy_wanted` legger i `cargo_in`.

### Oppgjøret skjer der handelen skjer
I dag betales og velges varene når mannen er hjemme igjen. Flytt oppgjøret til slutten av `stage` 2, mens han er i
tettstedet: han selger det han har med, og kjøper det han har penger til **og kan få hjem**. Varene ligger på reisen til
han er ved bua:

```cpp
struct Trip { int32_t id; uint8_t kind; int32_t town; Goods load{}; int32_t carts, packs; float money; };
```
`goods_in_world` teller også `Trip::load`. Får han ikke solgt alt i en nabobygd, tar han resten med hjem.

## Fase B – Store ting krever hest og vogn på vei, eller slede på snø

**Ferdig (24. desember 2026, lagringsformat 67).** Slik ble den, der den avviker fra teksten under:
- Sleden brukes til all transport i dalen når det er føre, ikke bare til store ting. Vogna står da stille.
- En ledig hest går med på turen for å trekke ei ny vogn hjem, når bygda har bestilt en og har råd.
- Hendelse 78 `HeavyWaiting` kommer én gang per vare, og på nytt først når varen har vært borte fra ventelista.
- Handelsvinduet viser i fase B bare hva som mangler. Sjekklista med knapper kommer i fase E.

### Fraktslag i `goods.json`

| `freight` | Varer | Krever på reise | Krever i dalen |
|---|---|---|---|
| `hand` (standard) | alt annet | ingenting | ingenting |
| `pack` | stålplog | kløvhest eller vogn | kløvhest eller vogn |
| `cart` | slåmaskin, hesterive, treskeverk, vedovn | hest, vogn og kjerrevei hele veien | hest, vogn og kjerrevei |
| `roll` | vogn | hest og kjerrevei hele veien | hest og kjerrevei |

Gjeterhunden går selv.

Nytt felt `load`: hvor mye varen fyller på en reise. Standard er `weight`, som ikke endres (lagerplassen er den samme).

| Vare | `load` | | Reisemåte | Plass |
|---|---|---|---|---|
| Vedovn | 20 | | Til fots | 10 |
| Stålplog | 20 | | Kløvhest | 25 |
| Hesterive | 30 | | Vogn | 80 |
| Slåmaskin | 40 | | | |
| Treskeverk | 80 | | | |

Sleden tar 80, som vogna. Tallene for plass er som i dag, men gjelder nå `load` og ikke stykker. En mann til fots bærer dermed ti korn eller to
stokker. Tømmer blir en vare for vogn og skip, slik det bør være.

### Kjerreveien må henge sammen
Vogn på en reise krever **alle** disse:
1. vei fra bua til dalkanten (`market_road`, finnes)
2. landevei videre til stedet (`TownLink::road`, finnes, men brukes ikke)
3. ledig hest og vogn

For varer av slaget `cart` kommer i tillegg:

4. vei fra bua eller kaia til et lager med plass

Mangler ett ledd, og det ikke er sledeføre, blir varen **ikke kjøpt**. Pengene blir i kassa.

### Vinterføre: slede i stedet for vogn
**Ønske fra Trygve:** Sleden kommer fram der kjerra får problemer, men blir snøen for dyp, sliter hesten.

| Snødybde | Vogn | Slede | Hestens fart |
|---|---|---|---|
| under 20 cm | ja, på kjerrevei | nei | full |
| 20 cm til 1 m | nei | ja, uten vei | full |
| 1 til 2 m | nei | ja, uten vei | synker jevnt |
| 2 m og mer | nei | nei | 0 |

```
hestefart(D) = clamp((200 − D) / 100, 0, 1)      // D i cm: 1,0 ved 1 m, 0,5 ved 1,5 m, 0 ved 2 m
```

- **Sleden tar det samme som vogna:** 80 `load` på reise og `cart_carry` i dalen, også varer av slaget `cart` og `roll`. Den krever
  hest, men verken vogn, kjerrevei, landevei eller kravet om 15 ruter fra veien. En slåmaskin kan altså hentes på vinterføre av en
  bygd uten vei. Dette erstatter doblingen i `carry_of` (M57). Én hest per slede.
- Bygda lager sleder selv. De er ingen egen vare.
- **Farten gjelder all hestetransport:** slede og kløv, i dalen og på reise. I `move()` ganges `remaining` med hestefarten når
  `a.job.vehicle` ikke er `kVehicleNone`. Reisetida deles på den. Dybden ved bygda (`snow_cm_`) gjelder for hele turen.
- **Nye turer med hest starter ikke over 175 cm.** Når snøen 200 cm mens noen er på vei i dalen, settes lasset igjen der det står, og folk
  og hest går hjem. Lasset (`Dropped {rute, varer}`) telles i `goods_in_world`, vises på kartet og hentes når føret tillater det.
  Den som er på reise utenfor dalen, blir der til dybden er under 175 cm.
- **Is:** sleden følger isreglene i M57, men tunge lass går aldri på usikker is.
- **Tiner det under 20 cm mens varen er i tettstedet,** gjelder kravene til vogn igjen. Kan den ikke fraktes hjem, blir den ikke kjøpt.
- Mennesker til fots bremses ikke av dyp snø i denne runden.
- **Sjekklista** i handelsvinduet får linja «or snow for a sled (now 12 cm, needs 20)». Er snøen over 1 m, står det
  «Deep snow slows the horse: 60 % speed».

### Det siste stykket
Store ting kan bæres for hånd de siste `heavy_reach` 15 rutene (45 m) fra veien, med 0,4 × fart. Lageret eller huset må
altså ligge innenfor det fra kjerreveien. Det gjelder også når en vedovn skal fra lageret og inn i et hus (`job_install`):
hus uten vei i nærheten får ikke ovn før det er sledeføre. Glass kan bæres overalt.

### Sjøveien
Skipet kan bare sette store ting i land ved en **kai**. Uten kai ros små varer i land i båt, som før. Fra kaia gjelder
samme krav om vogn og vei, eller slede på snø, til lageret.

### Redskap som alt står i bygda
Eldre lagringer beholder det de har. Reglene gjelder nye kjøp. Redskapen trekkes av hest ute på jordet uten vei, som før.

## Fase C – Vei ut av dalen

Bygda kan bygge landeveien videre, fra dalkanten til nærmeste landevei eller helt fram til stedet.

- **Traseen** er den billigste over land (`spread` og `trace` i `towns.cpp`), og vises stiplet på kontinentkartet med
  lengde, arbeid og tømmer før spilleren sier ja. Nytt kall: `road_gap(world, cx, cy, town)` gir rutene uten vei.
- **Arbeid:** `road_out_days` 40 dagsverk per km × rutas landkostnad (mellom 1 og 3). Elv: 10 tømmer til bru.
- **Laget:** spilleren velger 2–6 personer. De drar i sommerhalvåret (dag 60–209) og kommer hjem til vinteren. De har med
  niste som tas fra lageret. Gravide, syke og de med små barn alene drar ikke. Uten nok mat på lager drar ingen.
- **Framdrift:** km for km. Ferdige km teller med en gang, og kan brukes av alle. Arbeidet kan stanses og tas opp igjen.
- **Regnet:** median 5 km er 200 dagsverk i lett terreng. Fire personer bruker 50 dager. Den lengste strekningen på 18 km
  tar fire personer to somre i lett terreng, og flere i fjellet.

### Teknisk
- `World::road` endres mens spillet går. Ny `add_road(World&, cells)`, og `built_roads` (liste over ruter) i lagringsfila,
  på samme nivå som bygdene. Ved lasting legges de på etter `generate`.
- `TownLink` ligger i dag i `Valley`, som er delt og uendret. Flytt lenkene til `Settlement::links_` med `set_links()`, og
  regn dem om for alle bygder når en km er ferdig. Dalens fingeravtrykk er uendret.
- Dalkanten: går en ny vei ut et sted, legges `lay_valley_road` ikke om. Spillerens egen vei må nå kanten der skiltet står.
- PC-styrte bygder gjør det samme: `steward_road` fortsetter med veien ut når veien i dalen er ferdig, med to personer.
  To bygder som bygger mot hverandre, deler veien.

### Ferdig, fase C (24. desember 2026)
Laget slik det står over, med disse avvikene:
- **Maten** tas fra lageret for hvert dagsverk, ikke som niste ved avreise. Er det for lite mat eller tømmer, kommer laget hjem og venter.
- **Avreisen** er tidsberegnet: de går hjemmefra så de er framme dag 60. Turen til dalkanten tar opptil 40 dager.
- **Styreren** bygger veien ut også i spillerens egen dal når han er slått på, men aldri veier på over 30 km (`road_out_steward_km`).
- **Veien inne i dalen** stanset 200–300 ruter fra bygda, fordi hver rute var en egen tur hjemmefra. Da kom heller ikke veien ut i gang.
  Den som er langt ute (`road_far` 80), tar nå neste rute med en gang, og høyst `road_far_crew` 4 går så langt samtidig.

## Fase D – Det som ellers dukker opp av seg selv

- **Skip mellom egne bygder** (`ship_between`): åtte dager før avgang lages planen, og folk bærer varene til naustet eller
  kaia (`cargo_out`). Skipet tar det som ligger der, og setter det i `cargo_in` på den andre siden.
- **Bestilte hester** leies hjem av den som er på handelstur, eller settes i land ved kaia. Uten kai kommer ikke hester sjøveien.
- **Kjøp av dyr for korn** (`buy_cow`): i dag står dyret i fjøset i samme øyeblikk. Nå kommer en **driftekar** til
  dalkanten etter 12 dager med det som er bestilt, og driver dyra til fjøset. Kornet betales når han er framme. Er fjøset
  fullt da, tar han dyret med igjen. Dette må virke uten handelsbu, for en ny bygd kan trenge ei ku.
- **Datterbygd over land:** hver voksen tar 25 `load`, hver hest med kløv 25 og hver vogn 80 (vei kreves). Mat først, så ved,
  så tømmer. Sjøveien er mengden som i dag. *Dette kan gjøre starten hardere, se balansen.*

**Uendret:** høstslakt og jakt legger kjøtt på nærmeste lager, og innflyttere kommer til bygda som før. Den andre siden av en
handel med en PC-styrt bygd er også uendret (`village_trade`): der er det vår egen mann som har fraktet varene fram.

### Ferdig, fase D (24. desember 2026)
Laget slik det står over, med disse avvikene:
- **Datterbygd over land:** hver voksen tar 40 `load`, ikke 25. Maten er høyst 14 måltider per person, og de tar 12 tømmer før veden.
  Med tallene over døde 5 av 10 bygder ut det første året: uten tømmer blir det ingen tømmerhogst, og de fryser i hjel.
- **Styreren** var laget for 40 folk og bygde alt på en gang. Under 16 folk (`steward_small`) rydder han nå åkeren først, bygger ett hus om
  gangen og setter én mann i hogsten, én i åkeren og én ved veden. På 16 seeds lever alle nybygder etter ett år, både sjøveien
  (106 → 235 folk) og over land (106 → 174). Før døde 3 og 6 av 16 ut.
- **Driftekaren** er i fjøset etter 12 dager, senere når dalen er lang. Han kommer inn ved nærmeste kant når handelsveien er mer enn
  150 ruter lenger unna; ellers brukte han over 40 dager gjennom dalen.

## Fase E – Grensesnitt og styrer

**Handelsvinduet, «At the merchant's store»** viser en sjekkliste for hver stor ting, så spilleren ser hva som mangler:

> Mower – 80 coins. Needs a cart and a cart road.
> ✓ Horse and cart ✓ Road to the valley edge ✗ Road to Storvik: 5 km missing ✓ Road to a store

- «Show me» flytter kameraet til bruddet i veien, eller åpner kontinentkartet på strekningen.
- «Build the road to Storvik» åpner valget fra fase C med pris og antall folk.
- Man kan bestille før veien er klar. Varen kjøpes på første tur der alt er på plass.

**Varsler:** «The mower is at the quay, but no cart road leads to a store.» **Byggvinduet** for bu, kai og naust viser last inn og
ut, og hva den venter på. **Overlegg:** lagre og hus som ligger innenfor 15 ruter fra veinettet, får grønt omriss når
veiverktøyet er i bruk. **Kartet:** kasser, stokker og redskap ligger synlig ved bua, og vogna har lass.

**Innføringen (M64)** får ett råd første gang bygda har penger til en stor ting uten vei.

**Styreren** kjøper store ting bare når sjekklista er oppfylt, og legger vei mellom bu, kai og lager først.

### Ferdig, fase E (24. desember 2026)
Laget slik det står over, med disse avvikene:
- **Sjekklista** er skrevet som «missing: …» og «Ready: …» og ikke med haker, fordi skrifta mangler tegnene. Den vises så lenge varen ikke
  kan hentes, for hver vei bygda handler. Linja «Or wait for snow» sier hvor mye snø som ligger, og at sleden trenger 20 cm.
- **«Show me»** lukker handelsvinduet, flytter kameraet til enden av veien (eller lageret veien mangler til) og setter i gang veiverktøyet.
  Mangler bare kaia, er kaia klar til å legges ut. «Build the road to …» åpner stedet på kontinentkartet.
- **Styreren** legger vei mellom bu, kai og lager når bygda har hest.
- **Lagringen** er uendret (69). En lagring fra v1.08 (format 63) med hest, slåmaskin og vogn er lastet og kjørt et år videre.

### Nye hendelser

| Nr. | Navn | Innhold |
|---|---|---|
| 77 | `CargoLanded` | a = bygg, b = antall varer |
| 78 | `HeavyWaiting` | a = vare, b = hva som mangler |
| 79 | `RoadOutDone` | a = tettsted, b = km |
| 80 | `AnimalsCame` | a = dyreslag, b = antall |

79 skal i krøniken. «The road to Storvik was finished» er en stor dag i bygda.

## Tester M73

1. En kjøpt vare ligger i `cargo_in` og ikke på lager før noen har båret den. `books_ok()` holder i hvert steg.
2. Slåmaskin på bar mark til fots, med kløv, uten landevei, eller uten vei til lager: ikke kjøpt, og pengene er urørt.
3. Alt på plass: kjøpt, kjørt og på lager, og først da går slåtten raskere.
4. Slåmaskin med skip uten kai: ikke kjøpt. Med kai og vei: kommer fram.
5. Rives veien mens varen ligger på kaia, blir den liggende med varsel. Ny vei, og den hentes.
6. Lager 16 ruter fra veien tar ikke imot. 15 ruter gjør det.
7. Til fots tar han ti korn, men bare to stokker.
8. `road_gap` er 0 når `TownLink::road` er sann. Etter siste km er lenka sann også for nabobygda.
9. `built_roads` overlever lagring, og gir samme lenker.
10. Skip mellom egne bygder tar bare det som ligger ved kaia.
11. Kjøpt ku kommer etter 12 dager, og kornet trekkes da.
12. Format 63 lastes, og redskap i bygda virker som før.
13. Snø: 10 mm ved 0 °C gir 10 cm og ved −10 °C 15 cm (før setning). Ingen snø ved plussgrader. Regn på snø tar mer enn samme
    temperatur uten regn. `swe_` og dybden blir aldri negative, og snøen forsvinner helt om våren.
14. Hestefart: 1 ved 100 cm, 0,5 ved 150, 0 ved 200. En sledetur ved 150 cm tar dobbelt så lang tid.
15. Slåmaskin uten vei: ikke kjøpt ved 19 cm snø, kjøpt og kjørt hjem ved 20 cm, ikke påbegynt over 175 cm.
16. Når snøen 200 cm midt på en tur i dalen, står lasset igjen, folk kommer hjem, `books_ok()` holder, og lasset hentes siden.

`test_snow_cover` og værtesten bruker `snow_per_day` og `snow_temp`, og må skrives om til de nye reglene.

**Balanse, mot tall målt på `main` først** (`village_check.gd -- --seeds=42,7,2026 --count=8 --years=35 --stats=1`):
- ikke flere utdødde bygder enn før, også målt etter fase 0 alene (seinere vår)
- minst like mange bygder handler innen år 5
- frakt tar høyst 10 % av arbeidstida
- minst halvparten av bygdene har vei til et tettsted innen år 15
- alle datterbygder i en egen test over ti seeds overlever første vinter. Gjør de ikke det, økes 25 `load` per voksen.

---

# M74 – Jord som slites

> **Ferdig 24. desember 2026 (v1.11, lagringsformat 71).** Avvik: Rotate legger høyst en tredel av åkrene brakk om gangen og gir høyst halvparten samme matvekst,
> ellers skifter alle i takt. Det som ikke ble høstet, regnes som hvile. En åker som er urørt i år, bytter vekst straks. En åker får ikke ny vekst i stakken før
> fjorårets er båret bort. Linåkre med Rotate skifter mellom lin og korn. Eldre lagringer starter med uthvilt jord.

**Hvorfor:** Fruktbarheten er fast i dag, og gjødselen gjelder ett år. Den beste åkeren er den beste for alltid. (Pilar 1, 2)

### Regler
- Hver åker har `soil` 0,4–1,0. Ny jord er 1,0. Avlingen ganges med `0,4 + 0,6 × soil`.
- Oppgjør på dag 0, etter andelen av rutene som ble høstet:

| Året før | Endring |
|---|---|
| Korn | −0,10 |
| Lin | −0,12 |
| Poteter | −0,06 |
| Brakk | +0,12 |
| Samme vekst som året før | −0,02 i tillegg |
| Full gjødsling | +0,07 |
| Naturen selv, hvert år | +0,02 |

- **Regnet ut:** korn hvert år uten gjødsel går fra full avling til 64 % på sju år. Korn og potet annethvert år med full
  gjødsling holder seg. Det gjør også korn, potet og brakk uten gjødsel.
- Gjødselens +30 % samme år beholdes. Slåttenga er med i denne runden bare gjennom gjødselen: ingen slitasje.

### Vekst per åker
I dag er veksten låst til byggtypen (`aker`, `potetaker`, `linaker`). Ny `Building::crop` og kommando `SetCrop`, med valgene
**Grain, Potatoes, Flax, Fallow** og **Rotate**. Bytte gjelder fra neste såtid.
- Ny `crop_type_of(b)` erstatter `types_[b.type]` der koden spør om vekst: `crop_good`, `yield_per_tile`, `crop_days_of`,
  høsting, såing, stakk og tegning.
- De tre byggtypene blir stående, og bestemmer bare hva åkeren starter med. Eldre lagringer beholder veksten sin.
- **Rotate** velger selv: brakk når `soil` er under 0,6, ellers en annen vekst enn i fjor. Mangler bygda mat til 200 dager,
  velges aldri brakk. Styreren bruker Rotate.

### Grensesnitt, tester
Åkervinduet: «Soil: tired (62 %). Grain three years in a row.» og valg av vekst. Overlegg «Soil». Hendelse **90 `SoilTired`**
(a = åkeren) første gang den går under 0,6. Tester: tallene over, bytte midt i sesongen gjelder neste vår, påbygg blander jord
etter areal, og 35 år i balansesjekken uten flere sultedødsfall enn før.

---

# M75 – Vennskap og uvennskap

> **Ferdig 24. desember 2026 (v1.12, lagringsformat 72).** Avvik: krangel trekkes per par av nabohusstander, ikke per par av personer (ellers ble det mange i uka).
> Gammelt nag gjør en ny krangel åtte ganger så sannsynlig, og en krangel mellom to som ikke er venner, gir nag på −30 uansett hvor godt de kjente hverandre.
> Arbeid og naboskap leger ikke nag. Familie og husstand regnes ikke som venner. En arbeidskamerat går foran en nabo når de seks plassene er fulle. Søsken med egen gard får ikke nag
> til arvingen. Venner av den døde blir bedt med i gravfølget. Forsoning gjelder nag på −20 og nedover.

**Hvorfor:** `pair_day` velger partner bare etter alder, og ingen har et forhold til andre enn familien. (Pilar 4, 5)

### Regler
- `struct Bond { int32_t other; int8_t value; uint8_t cause; }`, høyst seks per person, −100 til 100, gjensidig. De svakeste
  glemmes først.
- **Vokser:** samme arbeidsplass (+1 per ti dager), naboer innen 15 ruter (+1 per 30 dager), slukket brannen i huset ditt (+20),
  fulgte en av dine til graven (+5).
- **Synker, bare av noe som har hendt:** søsken som ikke arvet garden (−25), hus som brant og smittet nabohuset (−20),
  uenighet på tinget (−5, M76), tilfeldig krangel mellom naboer (1 % per naboforhold og år, dobbelt med en trassig, −30).
- Alt går 2 per år mot 0, men nag under −50 går bare 1. Trassige glemmer halvparten så fort.
- **Venner** (40 og oppover) og **uvenner** (−40 og nedover) får hendelse i livshistorien.
- **Giftermål:** av menn innenfor `pair_age_gap` velges den med best forhold, og så den nærmest i alder. Uvenner gifter seg
  aldri.
- **Humør:** minst én venn +3 (**20 `Friends`**), uvenn på samme arbeidsplass eller innen 15 ruter −4 (**21 `Feud`**).
- **Forsoning:** jul, eller at begge følger samme båre, gir 10 % sjanse for at naget settes til 0.
- Egen `bond_rng_`. Regnes hver tiende dag og bare for naboer og arbeidskamerater, så kostnaden ikke vokser med kvadratet av folketallet.

### Grensesnitt, tester
Personvinduet: «Friends» og «At odds with», med grunnen. Hendelser **91 `Quarrel`** og **92 `Reconciled`** (a og b = personene),
begge i krøniken og bygdeboka. `LifeKind` 17 `Friend`, 18 `Foe`. Spilleren griper aldri inn direkte, men kan flytte noen til en
annen arbeidsplass gjennom antallet arbeidere eller bygge hus et annet sted.
Tester: gjensidighet, tak på seks, uvenner gifter seg ikke, bånd følger med i datterbygd bare når begge drar, 300 folk
fortsatt under 2 ms i snitt per tick.

---

# M76 – Saker på tinget

> **Ferdig 24. desember 2026 (v1.13, lagringsformat 73).** Avvik: `cases.json` har bare tekstene; vilkår og virkninger er faste slag i C++
> (`settlement_cases.cpp`). Samme sak hviler i tre år (`case_rest_years`), ikke bare ett. Skogsaken reises når en tømmerhogst har under 400 trær innen
> rekkevidde, og «halv hogst» er hogst annenhver dag. Farsott reises også på rykter (25 % per år) når bygda har handelsbu. Kornlån: nabobygda har mat til
> under et år. Naget på −5 gjelder dem som alt kjenner hverandre.

**Hvorfor:** Det finnes tre lover, og en gang innført er det lite å ta stilling til. (Pilar 3, 4, 5)

### Regler
- Ti dager før tinget (dag 160) kan **én sak** reises, når vilkårene for den finnes i bygda. Den velges med `case_rng_` blant de
  mulige, aldri samme sak to år på rad. PC-styrte bygder får ingen saker.
- Spilleren velger i vinduet «Tinget» fram til dag 170. Uten valg avgjør flertallet.
- Hver husstand mener noe, etter hva den tjener på. Vinduet viser hvor mange som er for hvert valg. Går spilleren mot flertallet,
  får de som tapte, −6 i 60 dager (**22 `Case`**).
- **To lover samtidig** blir lov når bygda har tingstue.

| Sak | Reises når | Valg A | Valg B |
|---|---|---|---|
| Arvestrid | to søsken over 18 uten eget hus | Eldste får garden. Søsknene −25 mot hverandre | Bygda gir 20 tømmer til hus. Ingen strid |
| Beiterett | kyr hjemme og færre dager høy enn vinteren | Kyrne holdes fra enga: 15 % mindre ost, full slått | Som før |
| Farsott i landet | en nabobygd eller havn har farsott | Steng handelen i 60 dager. Ingen smitte utenfra | Handle som før |
| Uttak av skog | under 200 store trær innen 100 ruter | Halv hogst i ett år. Ungskogen vokser 50 % raskere | Som før |
| Veien ut | mangler landevei (M73) | Hver husstand gir fem dagsverk til veien | Bare laget spilleren velger |
| Fattigfolk | tre husløse eller mer om høsten | Bøndene tar inn innerster. Bønder −3 til våren | De må klare seg selv |
| Skolen | skolestue og barn over 10 år | Barna får full skole og hjelper ikke til | Barna arbeider om sommeren |
| Kornlån | nabobygd i nød (M72) | Send korn nå, betalt tilbake med en tredel ekstra neste høst | Hold på kornet |

- Data i `game/data/cases.json`: tekst, vilkår (`when`) og virkning (`effect`) som navn på faste slag i C++, som målene i M46.
- Virkningene varer til neste ting hvis ikke annet står, og ligger i `case_effect_` med sluttdag.

### Grensesnitt, tester
Varsel med lyd når saken reises (**93 `CaseRaised`**), og resultatet i loggen og bygdeboka (**94 `CaseDecided`**, a = sak, b = valg).
Tester: hver sak kan reises og avgjøres begge veier, ingen reises uten vilkårene, virkningen slutter når den skal, og uten valg
følges flertallet.

---

# M77 – Slektens vei videre

**Ferdig (24. desember 2026, v1.14, lagringsformat 74).** Slik ble den, der den avviker fra teksten under:
- Slekta er alle med `line_place` = stedet der den første bygda lå, og barna deres (gjennom mor eller far). Den følger med gjennom alle
  kapitlene. En datterbygd eller nabobygd kan bare velges når noen av slekta lever der.
- Til en ny dal kan de gå høyst 40 km over land, også til en dal utforskeren ikke har vært i, eller seile. De trenger ikke være 16 i bygda, og
  ingen må bli igjen. Blir det bare barn igjen, blir alle med.
- Mål som bygda alt har nådd når spilleren tar over, regnes som nådd uten å gi poeng. Folketallet og slektsleddene fra før gir heller ikke poeng.
- Slektsboka er første fane i bygdeboka til hovedbygda, og følger med i eksporten.
- Spørsmål som ventet på spilleren (forespørsler, oppdrag, saken på tinget), faller bort uten følger når bygda overlates.

**Hvorfor:** Når et spill slutter, kan slekta fortsette et annet sted. Bygger på M72. (Pilar 4)

### Regler
Ettermælet (M59) får knappen **«Carry the family on»** når noen av grunnleggernes linje lever, her eller i en annen bygd på
kontinentet (`line_place`). Valgene er bare de som er mulige:
1. **En datterbygd** spilleren alt har. Den blir hovedbygda.
2. **En nabobygd der slekta bor.** Spilleren tar over bygda fra styreren, slik den er.
3. **Ny dal:** en husstand på minst seks bryter opp, med `send_settlers` og fraktreglene i M73.

Kan også velges fra pausemenyen etter ti år, uten at spillet er slutt.

- **Den gamle bygda** lever videre med bygdestyreren, eller blir stående tom. Den kan besøkes og handles med som de andre.
- **Årene går videre.** Kontinentet, veiene, bygdene og naboforholdene er som de var.
- **Slektsboka** følger spillet: hver bygd er ett kapittel, med år, folk på det meste, hvem som brøt opp og hvorfor. Den ligger
  i lagringsfila og kan eksporteres som bygdeboka.
- **Poeng** legges sammen per kapittel. Et nytt kapittel begynner på null år.
- Er hele linja borte, er slekta ute, og ettermælet er det siste.

### Teknisk
- De PC-styrte bygdene finnes i dag gjennom tettstedsnummeret (`town`). Spillerens gamle bygd har ikke noe. Legg den til sist i
  `World::towns` som `kTownSettlement`, og lagre tillegget i lagringsfila (`extra_towns`), så numrene ikke flytter seg.
- Overtakelse: `set_steward(kStewardOff)`, og flytt oppføringen fra `OtherVillages.villages` til spillerens bygder. Overlevering er
  det motsatte. Bygdas klokke røres ikke.
- `founder_count_` og målene nullstilles ikke. Et kapittel har sin egen startdag og sine egne mål.
- Hendelse **95 `HandedOver`** (a = sted) i krøniken til begge bygdene.

### Tester
Alle tre valgene, lagring og lasting etterpå, den gamle bygda går videre i samme takt, slekta kjennes igjen på `uid`, og en
bygd som er tatt over, kan gis ordre mens den gamle ikke kan.

---

# Teknisk opprydding

**Ferdig 25. desember 2026 (v1.14.1), alle tre punktene.** Se `docs/STATUS.md`.

Tas mellom milepælene, ikke i samme commit som nytt spillinnhold.

1. **CI for Godot-delen.** `core.yml` bygger og tester bare kjernen. Lag en jobb som bygger extension på Linux og kjører testene i
   `game/tests` headless ved push til `main`, og balansesjekken om natta. `tools/test_all.sh` har stien til Windows-utgaven av Godot
   som standard, men leser `$GODOT`.
2. **Del `extension/src/sots_settlement.cpp`** (2897 linjer) etter tema: bygg, folk, handel, hendelsestekster, statistikk. Først når
   testene kjører av seg selv.
3. **Sjekk av varelister:** en test som går gjennom alle varer og krever at de er tatt stilling til i skipslista, fraktslagene og
   bygdehandelen. Den ville fanget at tørrfisk og poteter manglet på skipet.
