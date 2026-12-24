# Spesifikasjon M72: Slekt og nabohjelp mellom bygdene

*24. desember 2026. Skrevet mot `main` på commit `a5752ff` (v1.08, lagringsformat 63). Legges i repoet som
`docs/SPEK-M72.md`. Alle tall er startverdier som balanseres etter spilletest, og de skal ligge i `SettlementParams`.*

## Mål

Bygdene på kontinentet er ekte simuleringer, men folk går aldri mellom dem. Innflyttere lages av
`generate_newcomers` uten opphav, og utflyttere forsvinner. Etter M72:

1. **Slekt:** familier flytter mellom bygdene, og ungdom gifter seg på tvers. Gener, ferdigheter og slekt følger med.
2. **Nabohjelp:** en bygd i nød ber om mat eller ved, eller om tak over hodet. Naboene husker hvordan de ble møtt.

Pilar 4 (slekt og arv) og pilar 2 (året er en syklus). Pilar 3 gjelder: spilleren svarer på vegne av bygda og
bestemmer aldri hvem som gifter seg eller flytter.

**Bygger på M73 (frakt), som kodes først.** Se `docs/SPEK-M73-M77.md`. Varer og folk er på reise mellom bygdene, og
kommer ikke fram i samme øyeblikk.

**Ikke med:** krig og tyveri, valg av ektefelle og besøk mellom slektninger.

**Rekkefølge:** fase 0 (feil), 1 (slektslinje), 2 (flytting), 3 (giftermål), 4 (nabohjelp), 5 (grensesnitt).
Hver fase kan committes for seg med grønne tester. Lagringsformatet økes én gang, i fase 1.

> **Ferdig 24. desember 2026 (v1.10, lagringsformat 70).** Avvik fra teksten under:
> - `kin_marry` er 0,02 i stedet for 0,06, som ga 10–15 giftermål på tvers per bygd og tiår. Nå er det 5–8.
> - De som drar, går selv til dalkanten (`JobKind::Depart`) og har seks dager på seg.
> - Uten vei eller sjø mellom bygdene koster reisen 1,6 × (`kin_own_cost`).
> - Hendelse 89 `HelpRefused` er ny, så numrene i M74–M77 er flyttet ett opp.
> - PC-styrte bygder kom aldri i nød på 35 år, så hjelp mellom dem er bare sett i testene.

---

## Fase 0 – Tre feil som rettes først

> **Ferdig 24. desember 2026 (lagringsformat 64).** Feil 0.1 trengte slektslinja, så hoveddelen av fase 1 er kodet her: `uid`, `kin`,
> `came_from`, `moved_to`, `line_place`, `place_`, `lineage()` og ny `close_kin`. `came_from`, `moved_to` og `line_place` er lagret, men
> brukes ikke ennå. Fase 1 er dermed ferdig, og alle seinere formater er flyttet ett hakk.

De to første er gjenskapt mot den kompilerte kjernen 24. desember 2026. Den tredje er funnet ved søk i koden.

### 0.1 Søsken kan gifte seg i en datterbygd
`send_settlers` (`settlement_daughter.cpp`) setter `mother` og `father` til −1 når forelderen ikke er med på flyttingen.
Er foreldrene døde, mister søsknene slektskapet, og `close_kin` svarer usant. Prøvd med foreldreløse søsken i tre
seeds: nær slekt før flytting, ikke etter.

**Retting:** slektslinja i fase 1. Skriv testen først, og se at den feiler.

### 0.2 Skipet tar ikke tørrfisk og poteter
`kShipGoods` i `settlement_daughter.cpp` mangler `Good::Stockfish` og `Good::Potato`. Med 50 fisk, 50 poteter og 50
tørrfisk i den ene bygda planla `ship_plan` bare fisk. `docs/SPEK-M46-M57.md` (M48) sier at tørrfisk skal med.

**Retting:** legg begge til etter `Good::Cheese`. Test at alt i `kFoodGoods` finnes i lista, så neste matvare ikke glemmes.

### 0.3 «Stubborn» gjør ingenting
`trassig` finnes i `traits.json` og `genes.json`, men ingen kode leser den. Teksten lover: «Follows priorities less
well, but never gives up.»

**Retting:** ny `t_stubborn_ = trait_index(data_, "trassig")`, både i `start` og i `load`.
- *Follows priorities less well:* i `job_labourer` gir `only_high` usant når `(day_number() + id) % 3 == 0`.
- *Never gives up:* dårlig humør gjør ikke arbeidet tregere for hen (`sad_skip` i `settlement.cpp`). Godt humør virker som før.

Ingen tilfeldige trekk. Forløpet i eksisterende spill endres litt, og det er ventet.

---

## Fase 1 – Slektslinje på tvers av bygder

### Sted
Hver bosetting får et fast stedsnummer: `place = y * verdensbredde + x` for kontinentruta i midten av dalen. Det
gjelder både spillerens bygder og de PC-styrte. Tettstedsnummeret (`Town`) duger ikke, for spillerens bygder har ikke noe.

`Settlement::set_place(int)` kalles av kartvisningen etter `start` og etter lasting. `place_` lagres.

### Slekts-id
```cpp
struct Lineage { uint64_t self = 0, parent[2] = {}, grand[4] = {}; };   // 0 = ukjent
```
- Den som aldri har flyttet: `kin_id = (uint64_t(place_) << 32) | uint32_t(id + 1)`. Den regnes ut og lagres ikke.
- Den som har flyttet, har med seg verdiene fra første bygd i nye felt på `Person`:

```cpp
uint64_t uid = 0;                  // 0 = født eller grunnlagt her
std::array<uint64_t, 6> kin{};     // mor, far, mormor, morfar, farmor, farfar (kin_id), 0 = ukjent
int32_t came_from = -1;            // stedet hen sist flyttet fra
int32_t moved_to = -1;             // stedet hen flyttet til (når death_cause = MovedAway)
int32_t line_place = -1;           // stedet der hen er av grunnleggernes slekt (M59)
```

`Settlement::lineage(id)` finner forelderen gjennom `mother`/`father` når indeksen er ≥ 0, ellers fra `kin`.
Besteforeldre finnes på samme måte gjennom forelderens egen slektslinje.

### `close_kin`
Ny utgave `close_kin(const Lineage&, const Lineage&)` med samme regler som i dag. Ukjente (0) teller aldri. Nær slekt er:
- samme person
- den ene er forelder eller besteforelder til den andre
- de har en felles forelder
- den enes forelder er den andres besteforelder (onkel, tante, nevø, niese)

Søskenbarn kan fortsatt gifte seg. `Settlement::close_kin(a, b)` bruker den nye utgaven. Den gamle blir stående så
testene kan sammenligne: de to skal gi samme svar for alle par i en bygd ingen har flyttet til eller fra.

### Lagring
Format **neste ledige** (fase 0 tok 64 for slektslinja, M73 tar 65 og ett per fase). `put_person`/`get_person`: de fem feltene, sist. Bygda: `place_`, og feltene fra fase 2–4. Eldre
lagringer får standardverdiene. `uid`, `kin`, `line_place`, naboforholdene og den nye generatoren skal med i `state_hash`.

---

## Fase 2 – Folk flytter mellom bygdene

### Flyttepakken
```cpp
struct MovingGroup {
    std::vector<Person> people;      // id, mother, father, partner, children = indekser i gruppen, −1 utenfor
    std::vector<PersonLog> logs;
    std::vector<Needs> needs;
    int from = -1;                   // place
    int64_t tick = 0;                // klokka i bygda de forlot
};
MovingGroup take_out(const std::vector<int>& ids, int to);
std::vector<int> take_in(MovingGroup g, int house);   // house −1 = uten hus; gir de nye id-ene
```

### På reise
```cpp
struct Convoy { int32_t from, to; int64_t arrive; Goods goods{}; MovingGroup people; uint8_t why; };
```
- De som flytter, går til dalkanten først (`market_exit_tile`, eller kaia når veien går over sjøen). `take_out` kalles når de er
  der. Så ligger de i `Convoy` hos bygda de forlot, til klokka der når `arrive`.
- **Reisetid:** som en handelstur dit, `market_days_base + market_days_per_km × kostnad`, delt på `market_ride` med hest.
  Mellom spillerens egne bygder uten lenke regnes kostnaden med `spread` i `towns.cpp`.
- `mingle` leverer de som er framme. De møter opp ved dalkanten der veien kommer inn, eller ved opphavet når det er for langt å gå.
- **Mens de er på reise** eldes de, men de sulter og fryser ikke (som `away`). De teller i ingen av bygdene, men lagres og hashes.
- Dør bygda de skulle til, snur de. Er begge borte, slår de seg ned i den nærmeste levende bygda.
- Ingen legger ut på reise om vinteren (dag 210–364), bortsett fra flyktninger og nødhjelp.

**`take_out`:** fyll `uid`, `kin` og `line_place` fra `lineage` *før* noen fjernes. Så `leave(id)` og `moved_to = to`.

**`take_in`:**
- **Klokka er ulik i bygdene.** De PC-styrte er grunnlagt 0–3 år før spillerens. Flytt `birth_tick` og
  `pregnant_until` med forskjellen mellom de to klokkene (`tick_` her − `tick_` i den forrige bygda *nå*). Da er reisetida med,
  og alderen blir riktig.
- Bruk `add_person`, så `agents_`, `needs_`, `sick_`, `logs_` og `workplace_` holder samme lengde. Plasser dem der de
  kommer inn i dalen.
- Behold gener, utseende, egenskaper, ferdigheter, merker, skoledager og `came_of_age`. Nullstill `kaar`.
- **Livshistorien:** tellerne følger med. Hendelser som peker på en person, beholdes bare når personen er med i
  gruppen (og får ny id). `Workplace`, `TookFarm` og `Retired` peker på bygg i den gamle bygda og tas bort.

**Hvem kan ikke dra:** gravide når barnefaren ikke er med (samme regel som i `send_settlers`), syke, folk på handelsreise
eller langtur (`on_market_trip`, `away`), og den som har siste omsorg for et barn som ikke er med.

`send_settlers` skal fylle de samme slektsfeltene. Da er feil 0.1 rettet.

### `mingle` – møtet mellom bygdene
Alt som skjer mellom bygder, ligger i én fri funksjon i ny fil `core/src/settlement_kin.cpp`:

```cpp
struct MingleParty { Settlement* s; int place; std::string name; bool player; std::vector<int> neighbours; };
void mingle(std::vector<MingleParty>& parties);
```

- Kjøres på hovedtråden hver tiende dag, sortert etter `place` først. Rekkefølgen må ikke avhenge av hvem som vises.
- **Naboer:** to bygder er naboer når minst én av dem har den andre blant sine `town_links` (som bare holder de to
  nærmeste bygdene hver vei). Spillerens egne bygder er alltid naboer med hverandre.
- **Tilfeldighet:** ny `kin_rng_` per bygd, med egen sekvens som `order_rng_`. Den lagres og hashes. Den som *tar imot*, trekker.
- **Rekkefølge inni:** svar på forespørsler, hjelp, flyktninger, flytting, giftermål, naboforhold.

**Kobling i `other_villages.gd`:** `exchange()` kalles også ved lasting og grunnlegging, så `mingle` må ikke ligge der.
Del `exchange` i to, og la `tick()` kjøre: før over handelen → `mingle` → del ut markedene på nytt. Da ser handelen
varene slik de er etter hjelpen.

### Hvem flytter
1. **Misfornøyde:** når `unhappy_days` når `leave_days` og bygda har naboer, merkes husstanden (`Household::leaving`,
   lagres) i stedet for å dra med en gang. Ved neste `mingle` flytter den til naboen med ledig hus og best humør. Tar
   ingen imot, drar den ut av spillet som i dag. Uten naboer er alt som før.
2. **Trangbodde i PC-styrte bygder:** innerster og husløse husstander kan dra til en bygd der `arrival_allowed()` er
   sann. Sjanse `kin_move` 0,25 per mottaker og møte, høyst én husstand. Avsenderen skal ha minst `kin_keep` 25 igjen.
3. **Spillerens bygd mister aldri fornøyde husstander.** Bare punkt 1 gjelder der.

**Fremmede innflyttere** kommer fortsatt, ellers kan ikke folketallet ta seg opp etter en farsott. Når bygda har minst
én levende nabo, ganges `arrive_per_day` med `kin_strangers` 0,6. Antall trekk fra `migrate_rng_` er uendret.

### Følger som må håndteres
- **Smitte:** har avsenderen farsott, kalles `maybe_epidemic()` hos mottakeren, som når skipet kommer.
- **«The founders' line» (M59):** den som kommer tilbake til `line_place`, regnes med i linja.
- **Ettermælet:** «fødte i dalen» teller i dag alle med kjent mor. Hopp over dem med `came_from >= 0`.
- **Slektsledd:** innflyttede teller som ledd 1, som i dag.

---

## Fase 3 – Giftermål på tvers

I `mingle`, etter flytting:

1. Hver bygd lister ugifte fra `pair_age_min` som kan dra eller ta imot, med kjønn, alder og `Lineage`.
2. For hver ugift kvinne, i rekkefølgen sted og så id: sjanse `kin_marry` 0,06 per møte, bare utenom vinteren.
3. Søk blant ugifte menn i nabobygdene, innenfor `pair_age_gap` og ikke `close_kin`. Velg nærmest i alder, så lavest
   sted, så lavest id.
4. **Hvem flytter:** den som *ikke* har eget hus. Har begge eller ingen, flytter kvinnen til mannens bygd, som i `marry`.
   Kan den ene ikke dra, flytter den andre. Barn under arbeidsalder følger med.
5. De to blir **lovet bort** (`promised_to`, `uid`, lagres), og ingen av dem velger andre. Den som flytter, reiser. Ved
   framkomst kalles `take_in(g, -1)` og så den vanlige `marry`, som ordner hus og husstand. Dør en av dem underveis, løses løftet,
   og den som reiste, blir boende der hen kom.

`pair_day` innad i bygda er uendret. Hver person kan gifte seg høyst én gang per møte.

Bygda som mister noen, får hendelsen `MarriedOut`. Den som tar imot, får `MarriedIn` i tillegg til `Marriage`.

---

## Fase 4 – Nabohjelp

### Naboforholdet
```cpp
struct Neighbour { std::string name; float goodwill = 0; int asked_day = -100000; bool alive = true; };
std::map<int, Neighbour> neighbours_;   // place → forholdet slik denne bygda ser det
```
`goodwill` går fra −100 til 100 og er noe annet enn forholdet til kjøpmannen (`trade_relation_`). Den lagres per bygd.

| Hendelse | Endring |
|---|---|
| Fikk hjelp | + verdien av varene / 5, høyst +25 |
| Tok imot flyktningene deres | +15 |
| Sa nei, eller svarte ikke i tide | −3 |
| Giftermål mellom bygdene | +5 hos begge |
| Handel mellom bygdene | +1 per møte med handel |
| Tida går | 2 per år mot 0 |

**Virkning:** fra −20 og oppover hjelper en bygd når den har nok. Fra 40 gir den 10 % bedre pris begge veier i handelen.

### En bygd i nød
En bygd er i nød når maten rekker under 30 dager, eller veden under 30 dager fra dag 150 og ut vinteren. Den spør høyst
hver `help_every` 90. dag, og bare én nabo om gangen: først den med mest å avse, så den med best forhold.

```cpp
int help_surplus(Good g) const;   // det bygda har utover 150 dagers eget forbruk
```
`market_state()` kan ikke brukes her. Den regner overskudd først etter 250 dager, og har ikke med ved.

- **Mengde:** nok til 40 dager for den som spør, høyst halvparten av naboens `help_surplus`.
- **PC-styrte bygder** svarer selv, i samme møte.
- **Spilleren** får en forespørsel og 20 dager på å svare.

### Forespørsler til spilleren
```cpp
enum class AskKind : uint8_t { Goods = 0, Refugees = 1 };
struct NeighbourAsk { int32_t id, place; AskKind kind; Good good; int32_t amount, until; bool accepted; };
```
Svaret er en kommando, `AnswerAsk` (a = id, b = ja). `mingle` utfører det ved neste møte. Er lageret mindre da, sendes
det som finnes. Så går varene med frakt, se *Varene*. Er naboen borte, faller forespørselen bort uten følger.

### Spilleren ber om hjelp
Kommando `AskHelp` (a = place). Lov når spillerens bygd er i nød, høyst hver 180. dag per nabo. Naboen gir
`min(help_surplus / 2, behov for 40 dager) × clamp((goodwill + 20) / 60, 0, 1)`. Blir det under 5, er svaret nei.

### Flyktninger
Når et hus brenner og bygda ikke har senger til dem, eller når høyst fem er igjen i en bygd, ber de om å få komme.
PC-styrte bygder sier ja når de har senger. Spilleren kan si ja uten ledige senger, og da blir de husløse eller
innerster til det finnes plass. Sier alle nei, blir de der de er.

### Varene
Hjelpen fraktes av den som gir, etter reglene i M73:
- 1–4 voksne tar lasset til fots, med kløv, vogn eller slede. Vogn krever kjerrevei hele veien, slede krever 20 cm snø. Plassen er
  10, 25, 80 og 80 `load`. Dyp snø bremser hesten (M73).
- Uten vei og hest rekker altså fire personer 40 korn per tur. Er det lovet mer, går de flere turer til alt er levert.
  Slik blir vei til naboen verdt noe når det kniper.
- Går veien over sjøen, kreves naust eller kai i begge bygder.
- Forespørselen viser reisetida: «They can be there in 9 days.»

`gift_out(Good, n)` tar varene fra lageret til en `Convoy`, og `gift_in(Good, n)` legger dem i lasten ved mottakerens handelsbu,
eller på nærmeste lager når det ikke finnes bu. **Ikke bruk `village_trade`.** Den flytter penger og teller varene som kjøpt og
solgt. Mottakeren får nøyaktig det `gift_out` ga.
Gaver inn føres i `shipped_in_`, så `made()` ikke regner dem som laget i bygda, og `books_ok()` skal holde i begge bygder.

---

## Fase 5 – Grensesnitt

All tekst er på engelsk. Bruk ordene i `docs/ORDLISTE.md`, og legg til: *nabohjelp* – help from neighbours,
*flyktninger* – refugees, *naboforhold* – goodwill.

- **Handelsvinduet:** ny del «Neighbours» med forespørslene, «Accept» og «Decline» (samme mønster som
  `_refresh_orders`). Den må vises også uten handelsbu.
  - «Granbygd is short of food and asks for 80 grain. You have 640, enough for 210 days.»
  - «Five people from Granbygd lost their home in a fire and ask to live here. You have 2 free beds.»
- **Kartpanelet** (`OtherVillages.text`): «They think well of you.» og «3 people from your settlement live here.»
  Knappen «Ask for help» vises når den er lov, ellers grå med grunnen i verktøytipset.
- **Personvinduet:** «Moved here from Granbygd in year 6». Den som har dratt: «Moved to Granbygd».
- **Slektstreet:** utflyttede vises med stedet de dro til, ikke bare «moved».
- **Bygdeboka:** giftermål, flytting og hjelp på tvers er med i årskapitlet og på slektssidene.

### Nye numre

| Hva | Nr. | Innhold |
|---|---|---|
| `EventKind` | 81 `MarriedIn` | a = den som kom, b = sted |
| | 82 `MarriedOut` | a = den som dro, b = sted |
| | 83 `NeighboursCame` | a = eldste, b = sted (i stedet for `Immigrated`) |
| | 84 `LeftForNeighbour` | a = eldste, b = sted (i stedet for `Emigrated`) |
| | 85 `HelpAsked` | a = sted, b = vare |
| | 86 `HelpGiven` | a = sted, b = antall |
| | 87 `HelpCame` | a = sted, b = antall |
| | 88 `RefugeesAsk` | a = sted, b = antall personer |
| `LifeKind` | 15 `MovedFrom`, 16 `MovedTo` | a = sted |
| `CommandKind` | `AnswerAsk`, `AskHelp` | sist i lista |

81–84 og 86–87 skal med i `chronicle_kind`. Personene i 81–84 skal med i portrettlista for hendelser.

---

## Tester

**Kjernen (`test_sim.cpp`):**
1. Foreldreløse søsken i en datterbygd er fortsatt nær slekt (0.1).
2. Alt i `kFoodGoods` finnes i `kShipGoods` (0.2). Trassige følger «høy» sjeldnere, og sakkes ikke av dårlig humør (0.3).
3. Gammel og ny `close_kin` er enige om alle par i en bygd uten flytting. Onkel og niese i hver sin bygd er nær slekt.
   Søskenbarn er det ikke.
4. `take_out` og `take_in` mellom bygder med ulik klokke: samme alder, gener, ferdigheter og merker. Summen av levende, medregnet de på
   reise, er uendret, også når det lagres mens de er underveis.
5. En som flytter to ganger og kommer hjem, beholder `uid`, og teller i grunnleggernes linje.
6. Gravide uten barnefaren, syke og reisende flytter ikke.
7. Giftermål på tvers: riktig person flytter, barna følger, og begge bygder får sin hendelse.
8. Hjelp: `books_ok()` i begge bygder, og summen av varen, medregnet det som er på reise, er uendret. Hjelpen er
   ikke framme før reisetida er gått, og vogn uten vei og slede uten snø er ikke mulig. Nei gir −3. Under −20 kommer ingen hjelp.
9. Spillerens bygd mister ingen fornøyde husstander på ti år.
10. `mingle` gir samme `state_hash` uansett rekkefølgen på `parties`, og når det lagres og lastes halvveis.
11. Lagringer i format 63 og 64 lastes og går videre.

**Godot, ny `kin_test.gd`:** forespørsel vises uten handelsbu, svaret virker, «Ask for help» følger reglene, og
personvinduet viser hvor folk kom fra.

**Balanse:** kjør `village_check.gd -- --seeds=42,7,2026 --count=8 --years=35 --stats=1` på `main` først og noter
tallene. Etter M72:
- ikke flere utdødde bygder enn før
- samlet folketall innenfor ± 15 % av før
- hver bygd har i snitt minst ett giftermål på tvers per ti år
- spillerens bygd får høyst to forespørsler i året

Bommer det, juster `kin_move`, `kin_marry`, `kin_strangers` og `help_every` før reglene endres.

---

## Til designdokumentet (legges inn før koding)

> 63. **M72 – Slekt og nabohjelp mellom bygdene (v1.10, ønske fra Trygve).** Folk flytter mellom bygdene på
>     kontinentet og gifter seg på tvers, med gener, ferdigheter og slekt i behold. En bygd som mangler mat eller ved, ber
>     naboene om hjelp, og folk som har mistet hjemmet, kan be om å få komme. Spilleren svarer ja eller nei, og naboene
>     husker det når spilleren selv trenger hjelp. Fremmede kommer fortsatt, men sjeldnere. Grunnen: de andre bygdene er
>     fullt simulert, men var bare handelssteder. Folk og varer er på reise, med
>     fraktreglene fra M73. Lagringsformat 66. Spesifikasjon: `docs/SPEK-M72.md`.

Oppdater også CLAUDE.md (ny fil, ny test, status) og `docs/STATUS.md` når milepælen er ferdig.
