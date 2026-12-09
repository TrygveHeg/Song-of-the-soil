# M11 – Byggevalg, grunnmur og forfall (design)

*14. desember 2026. Bygger på M10 og `docs/designdokument.md` (v0.16, kapittelet «Vær, høyonn og byggeskikk»,
avsnittet «Byggevalg og forfall»). Trygve ba om dette: «Jeg ønsker og at man i større grad kan velge størrelse og
utførelse av bygningene. En trebygning uten stein grunnmur vil rotne og forfalle etter få år.» Uklare valg tar
Claude selv med Songs of Syx (SoS) som rettesnor; de er merket *(Claudes valg)*.*

## Hensikt
Alle bygg har i dag fast størrelse og står evig. I SoS tegner spilleren rommene i den størrelsen hun vil, og alt
slites og må holdes ved like. M11 lar spilleren velge **størrelse** (innenfor grenser per byggtype) og
**utførelse** (steingrunnmur eller ikke), og gir bygg en **tilstand** som synker: trebygg rett på bakken råtner på
noen få år, med grunnmur holder de i tiår. Vedlikehold koster tømmer og arbeid; et bygg som når null, faller
sammen. Det gir stein en ny, viktig bruk (pilar 3: knapphet og valg) og gjør tidlige, raske bygg til et lån mot
framtida.

## Mål
1. **Størrelse**: hver byggtype har grenser for bredde og dybde; bygget kan også snus (bredde og dybde byttes).
   Kostnad (tømmer, stein), arbeid, arbeidsplasser og kapasitet følger arealet.
2. **Grunnmur**: trebygg kan bygges med steingrunnmur (koster stein og litt arbeid). Steinbygg (kornlåve, stabbur)
   har alltid grunnmur.
3. **Forfall**: ferdige bygg med tømmer i seg har en tilstand 0–100 %. Uten grunnmur synker den til null på
   **4 år**; med grunnmur på **50 år**.
4. **Vedlikehold**: når tilstanden er under 70 %, henter arbeidsfolk tømmer fra lager og reparerer til bygget er
   helt igjen. Full reparasjon koster halvparten av tømmeret bygget kostet.
5. **Sammenfall**: ved 0 % faller bygget sammen; det som var i det, er tapt. Varsel når tilstanden går under 25 %.
6. Godot: størrelse og grunnmur velges mens bygget plasseres (taster), kostnaden vises; byggpanelet viser
   tilstand og grunnmur; tegning av grunnmur og slitte bygg; hendelser.

## Ikke-mål
- Andre utførelser enn grunnmur (torvtak/spontak, panel, materialvalg) – senere.
- Fri form (L-formede bygg), innredning av rom som i SoS.
- Endre størrelse eller legge grunnmur under et bygg som står (flytte/oppgradere står på parkert-lista).
- Forfall påvirket av vær eller fuktighet i grunnen (kan komme senere; været fra M10 finnes).
- Brann, ras, flom.

## Anti-mål
- **Balansen ryker**: M7-balansetesten (frø 42, 50 nybyggere) skal holde. Forfall i løpet av ett år er lite
  (uten grunnmur 25 %), så den er uendret.
- **Regnskapet ryker**: `books_ok()` med vedlikehold (tømmer brukt) og sammenfall (varer tapt).
- **Ulik simulering etter lasting**: størrelse, grunnmur, tilstand og vedlikeholdsjobber lagres og hashes;
  versjon 5.
- **Standardvalg endrer spillet**: et bygg plassert uten valg får standardstørrelsen (som før) og **ingen**
  grunnmur (billigst, som før). Eksisterende tester som plasserer bygg, får samme kostnad og kapasitet.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan størrelse velges | **Bredde og dybde innenfor grenser per type**, standard = dagens størrelse; bygget kan snus. Taster mens bygget plasseres. *(Claudes valg, som SoS sine rom)* | Små/middels/store-varianter som egne typer: mange typer, lite valg. Dra-for-å-tegne med musa: mer UI-arbeid, kan komme senere. |
| Hva følger arealet | **Alt som er «per bygg»** skaleres med arealfaktoren `f = (b·d)/(B·D)` (B×D = standardstørrelsen): tømmer, stein, arbeid, arbeidsplasser, senger, vedplass, tømmerplass, kyr, høyplass, stakkplass. Det som allerede er per rute (lagerplass, åkerens avling), følger av rutene. *(Claudes valg)* | Bare kapasitet: store bygg ville være gratis. |
| Grunnmur | **Et valg per bygg** (`foundation`): stein = ⌈areal / 2⌉, arbeid + 5 per rute. Steinbygg har alltid grunnmur uten tillegg. *(Claudes valg)* | Grunnmur som egen byggtype under huset: to plasseringer for ett bygg. |
| Forfall | **Lineært per dag**: tilstand −1/(levetid × 365) hver dag; levetid 4 år uten og 50 år med grunnmur. *(Claudes valg; designdokumentet sier «få år»)* | Forfall bare om vinteren eller i regn: vanskeligere å forstå. |
| Vedlikehold | **Arbeidsfolk-jobb `Repair`**: hent 1 tømmer fra lager → arbeid 60 tick ved bygget → tilstand + 2/tømmerkostnad (full reparasjon = halve tømmeret). Starter under 70 %, fortsetter til 100 %. *(Claudes valg, som SoS sitt vedlikehold)* | Automatisk trekk av tømmer fra lageret uten bæring: usynlig for spilleren. |
| Sammenfall | **Som riving uten tilbakebetaling**: varer, ved og høy i bygget er tapt, kyr blir løse, husholdningen husløs, ingen tømmer eller stein tilbake. *(Claudes valg)* | Bygget blir stående ubrukelig: et dødt bygg spilleren må rive. |

## Detaljer

### Størrelse
- `BuildingType`: `min_w, max_w, min_h, max_h` (standard = `w`, `h`, dvs. fast). Verdier *(Claudes valg)*:

  | Type | Standard | Bredde | Dybde |
  |---|---|---|---|
  | lager | 6×6 | 4–10 | 4–10 |
  | tommerhogst | 2×2 | fast | fast |
  | tommerhus | 3×3 | 3–6 | 3–5 |
  | aker | 8×8 | 4–12 | 4–12 |
  | vedskjul | 2×2 | 2–3 | 2–3 |
  | steinbrudd | 3×3 | fast | fast |
  | kornlave | 5×4 | 4–8 | 3–6 |
  | stabbur | 2×2 | 2–3 | 2–3 |
  | slatteng | 8×8 | 4–12 | 4–12 |
  | fjos | 4×3 | 3–6 | 3–5 |
  | hesje | 1×4 | 1 | 2–8 |

- Snudd bygg: (w, h) er lov om `w ∈ [min_w, max_w] og h ∈ [min_h, max_h]`, **eller** `h ∈ [min_w, max_w] og
  w ∈ [min_h, max_h]`.
- `Building`: `w`, `h` (fotavtrykket, satt ved plassering). **All kode som bruker fotavtrykket til et bygg, bruker
  `b.w`/`b.h`**, ikke typens.
- Skalering: `f = (w × h) / (type.w × type.h)`. `scaled(base) = base > 0 ? max(1, round(base × f)) : 0`. Gjelder
  `cost_timber`, `cost_stone`, `work`, `slots`, `beds`, `firewood_capacity`, `timber_capacity`, `cows_capacity`,
  `hay_capacity` (fjøs og hesje), `stack_capacity` (åker, slåtteng, fjøs; ikke steinbrudd, som er fast). Lager:
  `capacity_per_tile × w × h` (som før).
- `Settlement`-API: `command_place(type, x, y, w = -1, h = -1, foundation = false)` (−1 = standard),
  `can_place(type, x, y, w = -1, h = -1)`, `size_ok(type, w, h)`, `BuildCost build_cost(type, w, h, foundation)`
  (`{timber, stone, work}`), og per bygg `cost_timber(b)`, `cost_stone(b)`, `work_of(b)`, `capacity(b, base)`
  (eller tilsvarende hjelpere).

### Grunnmur
- `Building::foundation` (bool). Kan velges for typer med `cost_timber > 0`, `cost_stone == 0`, ikke hesje.
  Steinbygg (`cost_stone > 0` i typen) har alltid `foundation = true` uten tillegg. Andre (lager uten tømmer,
  åker, slåtteng, hesje) har ingen grunnmur.
- Tillegg: stein `⌈w × h / 2⌉`, arbeid `+ 5 × w × h`. Steinen bæres til tomta som annen stein (M8).

### Forfall
- `Building::condition` (float 0–1), 1 når bygget blir ferdig. Forfaller: ferdige bygg med `cost_timber(b) > 0`.
- Én gang per dag (`decay_day()` i `new_day`): `condition −= 1 / (life_years × 365)`, `life_years` =
  `p_.life_bare_years` (4) uten og `p_.life_founded_years` (50) med grunnmur.
- Når tilstanden går under `p_.decay_warn` (0,25): hendelse `BuildingDecaying` (én gang, til den er over igjen).
- Ved ≤ 0: `collapse(b)` og hendelse `BuildingCollapsed`.

### Vedlikehold
- `Building::repairing` (bool): settes når `condition < p_.repair_at` (0,7), nullstilles når `condition ≥ 1`.
  `Building::repair_reserved` (antall på vei/i arbeid).
- `restore(b) = 2 / cost_timber(b)` per tømmer.
- Arbeidsfolk-jobb (`job_repair`, etter «bygge» og før «rydde tomt» i lista): nærmeste bygg med `repairing` og
  `condition + repair_reserved × restore < 1`, og et lager med tømmer. `JobKind::Repair`: steg 0 hent 1 tømmer
  (reservert i lageret), steg 1 gå til bygget, arbeid `p_.repair_ticks` (60), så `condition = min(1, condition +
  restore)`, tømmeret er brukt (`consumed`).
- Releases som andre jobber: avbrutt i steg 1 → hun bærer tømmeret og leverer det til lager senere.

### Sammenfall
- Som `demolish` uten sjekk av hindringer: jobber mot bygget slippes, arbeidere mister plassen, husholdningen
  blir husløs og får neste ledige hus, kyr blir løse, alt i bygget (lager, ved, tømmer inn, høy, gras, ost, korn i
  stakk, stein i stakk) er tapt. Ingen tømmer eller stein tilbake.

### Lagring og hash
- `kSaveVersion = 5`. Nye byggfelt (`w`, `h`, `foundation`, `condition`, `repairing`, `repair_reserved`,
  `decay_warned`) og kommandoens nye felt lagres og hashes.

### Godot
- Extension: `place_building(type, x, y, w = -1, h = -1, foundation = false)`, `can_place(type, x, y, w = -1,
  h = -1)`, `get_place_reason(type, x, y, w = -1, h = -1)`, `get_build_cost(type, w, h, foundation)` →
  `{timber, stone, work}`; byggtyper får `min_w, max_w, min_h, max_h, foundation_ok`; bygg får `foundation`,
  `condition`, `repairing`, og `w`/`h` er byggets egne. Hendelser «Tømmerhus 3 forfaller» og «Tømmerhus 3 har
  falt sammen». Oppgavetekst «reparerer Tømmerhus 3».
- Plassering: **Q/E** smalere/bredere, **Z/C** grunnere/dypere, **R** snu, **F** grunnmur av/på. Statuslinja:
  «Tømmerhus 4×3: 27 tømmer, 6 stein, grunnmur – Q/E bredde, Z/C dybde, R snu, F grunnmur». Forhåndsvisningen
  viser valgt størrelse.
- Byggpanel: «Tilstand: 85 % (grunnmur)» eller «Tilstand: 85 % (uten grunnmur – råtner)», «Repareres» når det
  pågår.
- Tegning: grå kant rundt bygg med grunnmur; slitte bygg (under 50 %) mørkere og med brune flekker.
- «Bygda»: «Slitte bygg: N (under 50 %)».

## Testing
- Kjerne: grenser og snuing; kostnad og kapasitet følger arealet (lager, hus, åker, fjøs, hesje); standard =
  som før; et 4×4-hus har flere senger; en 12×12-åker har 144 ruter og flere arbeidsplasser; grunnmur koster stein
  og arbeid og venter på stein; forfall per dag med og uten grunnmur (4 og 50 år); varsel; vedlikehold bruker
  tømmer og fører tilstanden til 100 %; reparasjon avbrutt gir ingen lekkasje; sammenfall med varer, kyr og
  husholdning; lagring rundt; versjon 4 avvises; M7-balansen holder.
- Godot: røyktest (nye felt), flyttest (taster endrer størrelse og grunnmur, kostnaden i statuslinja, panelet
  viser tilstand).

## Avklaringer etter byggersjekk
1. **Balansen over to vintre** (`test_balance_two_winters`) skal holde uendret. Om vinteren går ved til husene
   foran vedlikehold (som før står vedjobben først i arbeidsfolkets liste). Holder den ikke, justeres
   prioriteten eller `repair_at` (ikke testen), og det føres som en avgjørelse. *(Claudes valg)*
2. **Riving** gir tilbake etter byggets egne kostnader: tømmer `⌊cost_timber(b) / 2 × condition⌋` (et råttent
   bygg gir lite), stein `min(stone_delivered, cost_stone(b) / 2)` (stein råtner ikke). `cost_stone(b)` er typens
   stein skalert **pluss** grunnmursteinen; det er den som bæres til tomta. Tomt: alt levert, som før.
   *(Claudes valg)*
3. **Ved**: et hus brenner `burn_per_cold × f` (f = arealfaktoren), så store hus koster mer ved. Én husholdning
   per hus som før. *(Claudes valg, som SoS der større rom trenger mer)*
4. **Grunnmur** er avledet, ikke i JSON: `foundation_ok = cost_timber > 0 && cost_stone == 0 && !hay_rack &&
   !field`. Det omfatter også tømmerhogst, vedskjul og steinbrudd (de forfaller også). F gjør ingenting for typer
   uten valget; statuslinja sier «(ingen grunnmur)». *(Claudes valg)*
5. **Sammenfall**: først slippes alle jobber mot bygget (som ved riving; den som bærer noe, beholder det), så er
   alt som er igjen i bygget tapt, ført på riktig vare: lager per vare, åker-/slåttengstakk som `crop_good()`
   (gras for slåtteng), ved, tømmer inn, stein i stakk, ost, høy i fjøs (høy) og på hesje (gras). Kyr blir løse.
6. **Arbeidsplasser** skaleres ved plassering og endres aldri etterpå; `command_set_workers` og Godot-panelet
   bruker byggets egne plasser (`slots_of(b)`).
7. **Hesja kan snus** (1×4 eller 4×1). All M10-kode bruker byggets `w`/`h`; en test henger gras på en snudd hesje.
8. **Avrunding**: `round` = `std::lround` (halve opp); `⌈w·h/2⌉` = `(w·h + 1) / 2` i heltall. Eksempel: fjøs 3×3
   gir `lround(6 × 9/12)` = 5 kyr.
