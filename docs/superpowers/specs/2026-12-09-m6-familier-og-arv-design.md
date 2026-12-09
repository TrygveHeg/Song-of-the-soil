# M6 – Familier og arv (design)

*9. desember 2026. Bygger på M5 (`docs/superpowers/specs/2026-12-09-m5-behov-og-arstider-design.md`) og
`docs/designdokument.md` v0.10 (milepæl M6: «Partnere, fødsler, aldring, død og enkel genarv. Slektstre i
grensesnittet»). Trygve har bedt Claude ta uklare valg selv med Songs of Syx (SoS) som rettesnor; alle slike
valg er merket *(Claudes valg)*.*

## Hensikt
Pilar 4: «Nybyggerne har navn, egenskaper og familier. Egenskapene går i arv gjennom et gensystem, slik at
samfunnet endrer seg over generasjoner.» Etter M5 kan bygda overleve et år, men ingen blir født, ingen blir
gamle, og egenskapene betyr ingenting. M6 lar folk finne en partner, få barn som arver foreldrenes gener,
eldes og dø av alderdom. Spilleren skal kunne følge en slekt i et slektstre og se at et anlegg (for eksempel
«kortlivet») går i arv.

## Spillflyt
1. Voksne uten partner finner etter hvert en partner. Paret flytter inn i et ledig hus om det finnes et, ellers
   inn i den ene sin husholdning.
2. Gifte kvinner i fruktbar alder blir gravide når husholdningen har hus med ledig seng og mor er mett og frisk.
   Etter en svangerskapstid fødes et barn med navn etter skikken (fornavn + farens patronym).
3. Barnet arver ett allel per gen fra hver forelder. Genene avgjør egenskaper; sult i oppveksten kan hindre at
   gode anlegg kommer til uttrykk.
4. Barn vokser opp og begynner å arbeide ved 15. Gamle slutter ved 60 og dør etter hvert av alderdom.
5. Personpanelet viser gener, graviditet og familie; et slektstre viser tre generasjoner opp og ned, også døde.

## Mål
1. **Tidsskala for liv:** ett spillår = 4 leveår *(Claudes valg)*. Alder vises i leveår. En generasjon (≈ 25 år)
   tar ≈ 6 spillår ≈ 2 timer ved 1×, ≈ 12 min ved 10× – i tråd med «en generasjon på noen timers spill».
2. **Partnere** med regler mot nært slektskap.
3. **Graviditet og fødsel**, begrenset av senger i huset, mat og helse.
4. **Genarv** (dominant/recessiv, 5 gener fra `genes.json`) og **egenskaper fra gener**.
5. **Alderdom og død av alderdom.**
6. **Virkning av egenskaper:** kortlivet, nøysom, frisk, sterk, flink med hendene.
7. **Godot:** alder i leveår, gener, graviditet, søsken, slektstre-panel, hendelser for bryllup, fødsel og
   død av alderdom.

## Ikke-mål
- Humør, sorg ved dødsfall i familien, sykdom og barnedødelighet (M7 eller senere).
- Mutasjoner, innavlsrisiko, regionale trekk, mer enn to alleler per gen (designdokumentet: «senere»).
- Skilsmisse, utroskap, adopsjon. Enker og enkemenn kan gifte seg igjen.
- Gårdsnavn som etternavn.
- Arv av eiendom eller hus. Lagring (M7).
- Egen grafikk for barn utover mindre figur.

## Anti-mål
- **Arv som ingen ser.** Gener og egenskaper skal stå i personpanelet; slektstreet skal vise døde.
- **Befolkningseksplosjon som knekker ytelsen.** Fødsler begrenses av senger; ytelsestesten kjøres med
  ≥ 150 personer.
- **Ikke-determinisme.** Alle trekk med bosettingens `Pcg32`, på faste tidspunkt (ny dag), i id-rekkefølge.
- **Logikk i GDScript.** Som før ligger alt i `core/`.

## Begrensninger
- Alt fra M3–M5 gjelder (C++17 i `core/`, én tråd, Godot driver klokka, `state_hash`, < 4 ms per tick).
- Data i JSON: `genes.json` får `trait` (egenskaps-id) per gen; `buildings.json` får `beds` for hus.
- Personer legges til underveis: alle parallelle vektorer per person (`agents_`, `needs_`, `workplace_`)
  vokser sammen. Person-id er indeks og endres aldri; døde blir liggende.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Tidsskala | **Leveår ≠ spillår:** `kTicksPerLifeYear = 6000` (4 leveår per spillår). Kalenderen (årstider, sult i dager) er uendret. *(Claudes valg; SoS komprimerer livsløpet på samme måte.)* | 1 leveår = 1 spillår: en generasjon tar ≈ 8 timer ved 1× – arven blir usynlig. |
| Partnervalg | **Daglig trekk per ugift kvinne** (id-rekkefølge): sannsynlighet per leveår, velger den ugifte mannen nærmest i alder (likt → lavest id). | Spillerstyrte ekteskap (mer grensesnitt, ikke SoS). |
| Hvor paret bor | **Ledig hus → ny husholdning der; ellers inn hos den som har hus** (mannens husholdning hvis begge eller ingen har). Barn under 15 følger mor. *(Claudes valg)* | Alltid ny husholdning (gir hjemløse par om vinteren). |
| Fødsler | **Daglig trekk** for gift fruktbar kvinne med levende partner i samme husholdning, når huset har ledig seng (`beds`) og mor er mett og frisk. Svangerskap 0,75 leveår. *(Claudes valg; SoS lar boligplass styre fruktbarhet.)* | Fast fødselsrate uavhengig av hus (eksplosjon). |
| Gener → egenskaper | **Hvert gen er knyttet til én egenskap, uttrykt ved `aa` (recessiv homozygot).** Egenskaper uten gen (utholdende, nøysom) trekkes ved fødsel. | Kvantitative gener (mer enn MVP trenger). |

## Detaljer

### Tid og alder
- `kTicksPerLifeYear = 6000` i `people.hpp`. Alle aldre (grunnleggere, arbeidsalder, fruktbarhet, alderdom,
  Godot) regnes i leveår. `kTicksPerYear = 24000` gjelder fortsatt kalenderen.
- Grunnleggerne får samme aldersfordeling i leveår som i dag; `birth_tick` regnes med `kTicksPerLifeYear`.

### Partnere
- Hver ny dag: for hver levende ugift kvinne ≥ 18 (id-rekkefølge) trekkes med sannsynlighet
  `pair_per_year` = 0,5 per leveår, omregnet til per dag. Ugift = `partner < 0` eller partner død.
- Kandidater: levende ugifte menn ≥ 18 med aldersforskjell ≤ 12 år som ikke er nært i slekt:
  ikke forelder/barn, ikke besteforelder/barnebarn, ikke søsken eller halvsøsken (felles forelder).
  Søskenbarn er lov. Velg minste aldersforskjell, deretter lavest id.
- Flytting: finnes et ferdig hus uten husholdning (lavest id), får paret en ny husholdning der. Ellers flytter
  kvinnen til mannens husholdning hvis han har hus eller hun ikke har; ellers flytter mannen til hennes.
  Kvinnens barn under 15 følger med. En husholdning som blir tom, slipper huset (`vacate_if_empty`).
- Hendelse `Marriage (a = kvinne, b = mann)`.

### Graviditet og fødsel
- Hver ny dag: gift kvinne 18–42 år, ikke gravid, levende partner i samme husholdning, husholdningen bor i et
  hus der antall levende medlemmer (pluss pågående graviditeter) < `beds` (tømmerhus: 8), mors sult <
  `eat_at` og helse ≥ 0,5. Sannsynlighet `fertility_per_year` = 0,35 per leveår, omregnet til per dag.
- Svangerskap: `pregnancy_life_years` = 0,75 (4500 tick). Fødselen skjer i `step()` når tiden er ute.
  Dør mor før, dør barnet ikke-født (ingen person lages).
- Barnet: kjønn 50/50; fornavn trekkes fra navnelistene, ikke likt et levende søsken; patronym fra far;
  husholdning = mors; posisjon = mors; behov fulle (sult 0, varme 1, helse 1).
- Hendelse `Birth (a = mor, b = barn)`.

### Gener og egenskaper
- `genes.json`: hvert gen får `"trait"` (id fra `traits.json`): styrke → sterk, helse → frisk,
  levealder → kortlivet, handlag → flink_med_hendene, gemytt → trassig.
- Arv: barnet får ett tilfeldig allel fra mor og ett fra far for hvert gen.
- Uttrykk: genets egenskap er uttrykt når begge alleler er recessive (indeks > 0, «a»). Grunnleggerne får
  egenskaper fra sitt tilfeldige genom på samme måte (erstatter dagens tilfeldige 2–3 egenskaper).
- Egenskaper uten gen (utholdende, nøysom) trekkes med 20 % sjanse hver ved fødsel og for grunnleggere.
- Oppvekst: et barn som til sammen er sultent (sult ≥ 0,9) i `childhood_hunger_days` = 20 dager før 15 år,
  mister uttrykket av **sterk** og **frisk** for resten av livet (anlegget beholdes og går i arv). *(Claudes valg,
  designdokumentet: «Uttrykket påvirkes av oppvekst, for eksempel mat i barndommen.»)*

### Virkning av egenskaper (M6)
- **Kortlivet:** alderdomsdødeligheten regnes som om personen var 10 år eldre.
- **Nøysom:** sulten øker 20 % saktere (ganges med barnefaktoren for barn).
- **Frisk:** helsen faller 25 % saktere ved sult og kulde.
- **Sterk:** felling og vedhogging går 25 % raskere.
- **Flink med hendene:** bygging går 25 % raskere.
- Utholdende og trassig har ingen virkning ennå (humør i M7).

### Alder og død
- Barn (< `work_age_min` = 15) arbeider ikke; gamle (> `work_age_max` = 60) arbeider ikke – som før.
- Alderdom: hver ny dag fra 50 år trekkes død med sannsynlighet per leveår `0,01 · e^((alder − 50) / 7)`
  (≈ 0,17 ved 70, ≈ 0,73 ved 80), omregnet til per dag. Ny `DeathCause::OldAge`, hendelse `Death`.
- Død går gjennom samme `kill()` som i M5 (jobber og reservasjoner frigis, last håndteres).

### Godot
- Personpanel: alder i leveår; «Gravid» for gravide; linje «Gener: Styrke Aa, Helse AA …» med egenskapen
  markert når uttrykt; søsken i familieknappene; døde viser «Død av alderdom» osv.
- Knapp «Slektstre» åpner et panel med rader: besteforeldre, foreldre, personen + partner + søsken, barn,
  barnebarn. Døde merkes med †. Klikk på en levende person velger henne på kartet; klikk på en død viser
  henne i panelet.
- Barn tegnes mindre (skala etter alder).
- Hendelser: «Ragnhild og Olav har giftet seg», «Ragnhild fikk en datter: Tora», «Olav døde av alderdom».

### Grensesnitt (extension)
- `get_person`: `age` i leveår, `pregnant`, `genes` (Array av `{name, alleles: "Aa", expressed}`),
  `siblings`, `alive`.
- `get_family_tree(id)` → Dictionary med `grandparents`, `parents`, `self`, `partner`, `siblings`,
  `children`, `grandchildren` (hver en Array av `{id, name, dead}`).
- `get_ages()` i leveår (for tegning av barn).
- `take_events()` får tekst for de nye hendelsene.

## Tester (kjernen)
- Tidsskala: grunnleggernes alder i leveår er som før; arbeidsalder følger leveår.
- Partnere: to ugifte voksne i ulike husholdninger gifter seg; søsken og forelder/barn gjør det aldri;
  flytting til ledig hus / mannens husholdning; barn under 15 følger mor.
- Fødsel: gift par med hus og mat får barn innen rimelig tid; uten ledig seng eller uten hus ingen fødsel;
  barnets genom har ett allel fra hver forelder; patronym fra far.
- Egenskaper: `aa` gir egenskapen; sultent barn mister sterk/frisk; kortlivet dør tidligere i snitt.
- Alderdom: av 200 personer på 80 år dør de fleste i løpet av to leveår; ingen under 50 dør av alderdom.
- Regnskap (`books_ok`) og reservasjoner holder gjennom fødsler, flytting og dødsfall.
- Determinisme (`state_hash` med nye felt) og ytelse over 10 spillår med vekst (≥ 150 personer, < 4 ms maks).

## Avklaringer etter byggersjekk *(Claudes valg)*
1. **Voksne barn** blir i foreldrenes husholdning (og tar seng) til de gifter seg; da gjelder flyttereglene
   over. Fulle hus stopper fødsler – spilleren må bygge flere hus. Det er den viktigste vekstbremsen.
2. **Barn spiser og fryser** som voksne, men sulten øker med halv fart under 15 år (`child_hunger_factor` = 0,5).
   Balansen justeres med konstanter; ytelsestesten bruker rikelig mat (store startlagre) for å teste vekst.
3. **Grunnleggernes genom** trekkes som i dag: to alleler per gen, like sannsynlige. Hver egenskap med gen
   uttrykkes hos ≈ 25 %. Ingen frekvenser i `genes.json`.
4. **Sult i oppveksten** telles samlet (ikke sammenhengende) i tick med sult ≥ 0,9 før 15 år, nullstilles
   aldri; grensen er 20 dager i tick. Feltet `childhood_hunger_ticks` er med i `state_hash`.
5. **Grunnleggerne** er som i dag: familier med partnere og barn (`generate_founders`). Paringsregelen gjelder
   for alle som er eller blir ugifte voksne.
6. **Lagring** finnes ikke ennå (M7). Nye felt legges bare i `state_hash`.
7. **Rekkefølge** i `step()`: fødsler hvis svangerskapet er over (id-rekkefølge, hvert tick); ved ny dag:
   alderdom (død) → partnere → graviditet, hver i id-rekkefølge, alle trekk fra bosettingens `Pcg32`.
8. **Navn:** fornavn trekkes til det ikke er likt et levende søsken (høyst 20 forsøk, deretter godtas likhet).
   Grunnleggere har tilfeldig patronym som i dag. Gifte kvinner beholder sitt patronym.

## Overlatt til byggeren
- Nøyaktig plassering av slektstre-panelet og knappenes stil.
- Om sannsynlighetene omregnes per dag med `1 − (1 − p)^(1/dager per leveår)` eller lineært (p / dager).
