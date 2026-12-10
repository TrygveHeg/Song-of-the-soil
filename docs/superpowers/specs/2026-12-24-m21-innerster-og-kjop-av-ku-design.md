# M21 – Innerster og kjøp av ku (design)

*24. desember 2026 · fra Trygves prøvespilling, design og valg av Claude*

## Hvorfor
Prøvespillingen (autolagringen etter to år) viste to ting:
- 41 av 50 frøs i hjel. Alle tilhørte de 11 husstandene som aldri fikk hus: 4 hus sto ferdige med 8 senger
  hver, men ett hus tar bare én husstand. Vinteren varer i 155 dager (dag 210–364), og uten hus dør man etter
  ca. 45 av dem, også i en mild dal. Spilleren så «ved nok i 359 dager» og hus, og kunne ikke forstå hvorfor
  folk frøs.
- Alle kyrne døde av sult, og det finnes ingen måte å få nye kyr på. Fjøs og seter blir da verdiløse resten av
  spillet.

## Mål
- Senger i hus brukes: husstander uten hus flytter inn som **innerster** der det er ledige senger.
- Det skal være tydelig når folk står uten hus før og under vinteren.
- Bygda kan **kjøpe en ku** for korn når den har et fjøs med plass, slik at husdyrholdet kan bygges opp igjen.

## Ikke-mål
- Full handel (markedsplass, priser, flere varer). Kjøp av ku er en enkel byttehandel med nabobygdene.
- Humørstraff for trangboddhet (kan komme senere).

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Innerster: flere husstander i samme hus så langt sengene rekker** *(valgt)* | Bruker sengetallet som allerede finnes (M11 skalerer det med arealet); historisk riktig (innerster på gården). |
| Én husstand per hus, men flere startede hus / billigere hus | Endrer balansen uten å løse at sengene står tomme. |
| Husstander slås sammen | Ødelegger slekt og arv per husstand. |

| Tilnærming for kyr | Vurdering |
|---|---|
| **Kjøp ku for korn i fjøspanelet** *(valgt)* | Spilleren styrer det, kostnaden er en vare bygda har; lite kode. |
| Nykommere tar med kyr | Tilfeldig og utenfor spillerens kontroll; kan komme i tillegg senere. |
| Ville kyr / kalv fra ingenting | Urealistisk. |

## Regler
**Innerster**
- Hvert hus har en hovedhusstand (`household`, som før) og kan ha innerster (`lodgers`, husstander).
- En husstand uten hus flytter inn i et hus der ledige senger (sengene minus levende beboere) er minst like mange
  som husstandens levende medlemmer. Et tomt hus tas først (den husstanden blir hovedhusstand); ellers det huset
  med flest ledige senger (lik: lavest id). Dette prøves når et hus blir ferdig, når et hus blir revet og én gang
  hver dag (i id-rekkefølge for husstandene).
- Innerster deler husets varme og ved. Veden i huset brennes som før (per hus, etter arealet), så flere i samme
  hus sparer ved.
- Dør hovedhusstanden ut, blir den første innersten hovedhusstand. Rives huset, blir alle husløse og prøver
  andre hus straks.
- Innflyttere (M16) krever fortsatt et helt tomt hus. Nygifte flytter fortsatt til et tomt hus om det finnes.
- Varsellinja viser «N uten hus» fra høsten (dag 150) og gjennom vinteren; «Bygda» viser det alltid.

**Kjøp av ku**
- I fjøspanelet: «Kjøp ku (60 korn)». Krever et ferdig fjøs (ikke seter) med plass, minst 60 korn på lager
  (ikke reservert), og at det ikke er vinter. Kornet tas fra lagrene straks (ført som brukt), og kua står i
  fjøset neste tick. Hendelse «Kjøpte en ku til Fjøs 1 for 60 korn».
- Kommando (`command_buy_cow`), utføres ved neste tick som andre kommandoer.

## Teknisk
- `Building::lodgers` (husstander). `house_of`, oppvarming, vedlevering, humør («har hus») og oversiktens husløse
  tar med innerster. `house_homeless()` kjøres i `new_day`.
- Lagringsformat versjon 13 (bygg har `lodgers`); versjon 12 kan fortsatt lastes (uten innerster), så pågående
  spill kan fortsette.
- `SettlementParams::cow_price = 60`; `CommandKind::BuyCow`; `buy_cow_problem(b)` (0 lov, 1 ikke fjøs/seter,
  2 fullt, 3 for lite korn, 4 vinter). Hendelse 20 `CowBought` (a = fjøs, b = pris).
- Extension: bygg har `households` (alle), `buy_cow(id)`, `get_buy_cow_reason(id)`; oversikten har `cow_price`.
