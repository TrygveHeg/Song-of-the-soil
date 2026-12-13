# M25 – Byggeplan med valg (design)

*31. desember 2026 · ønske fra Trygve, etter Songs of Syx*

## Hvorfor
I dag blir tomta en byggeplass i det øyeblikket man klikker, og det eneste valget er grunnmur (tasten F). Trygve vil ha
det som i SoS: først merkes tomta, så velges hvordan bygget skal være, og først når alt er som man vil, trykker man
«Bygg». Valgene endrer materialbehov og byggetid, og gir fordeler. Det kommer flere valg etter hvert, så de skal være
lette å legge til.

## Slik virker det
1. **Merk tomta.** Velg bygg i byggelinja. For bygg med variabel størrelse drar man et rektangel med musa (innenfor
   typens grenser, begge retninger); bygg med fast størrelse plasseres med et klikk (R snur). Tomta blir en **plan**:
   gull stiplet ramme, ingen arbeid ennå.
2. **Velg.** Planvinduet åpnes til høyre: størrelse, valgene som passer for bygget, og en levende oppsummering av
   tømmer, stein, arbeid og hva bygget gir (senger, lagerplass, høyplass, holdbarhet).
3. **Bygg.** «Bygg» gjør planen til en byggeplass med valgene. «Forkast» fjerner planen. Esc eller høyreklikk forkaster.
   Planen finnes bare i grensesnittet til man trykker «Bygg» (simuleringen får én kommando med valgene).

## Valgene (første runde)
| Valg | For | Koster | Gir |
|---|---|---|---|
| Grunnmur | bygg av tømmer | ½ stein per rute, mer arbeid | holder dobbelt så lenge, halv flomskade (som før) |
| Steinvegger | hus, lager, vedskjul, kornlåve, stabbur, fjøs, fiskebu, utforskerbu | tømmeret blir ¼; ¾ av tømmeret som stein; 1,5 × arbeid; grunnmur følger med | holder tre ganger så lenge som med grunnmur, halv flomskade |
| To etasjer | tømmerhus, lager, kornlåve, stabbur, fjøs | 1,7 × materialer, 1,8 × arbeid | dobbelt så mange senger, dobbel lagerplass, dobbelt høyloft; huset bruker 1,5 × ved |
| Møkkakjeller | fjøs | ½ stein per rute og mer arbeid | kyrne i fjøset gir møkk om vinteren (¼ per ku per dag, høyst 200); om våren bærer åkerfolk møkka ut på åker og slåtteng: full gjødsling (1 møkk per 4 ruter) gir 30 % mer avling |

Valgene er data: typene i `buildings.json` har `"options": ["grunnmur", "stein", "etasjer", "mokkakjeller"]`.
Mangler lista, får tømmerbygg grunnmur som før.

## Møkk
- Fjøs med møkkakjeller samler `manure` (ikke en vare på lager, den blir i kjelleren).
- Om våren og forsommeren (fra såstart til dag 120) henter arbeiderne på en åker eller slåtteng møkk fra nærmeste fjøs
  med møkk (bører på 5) og sprer den på sitt eget jordstykke, til det har nok. Gjødslingen brukes opp ved innhøsting.

## Lagring og tester
Lagringsformat 16 (bygg har steinvegger, etasjer, møkkakjeller, møkk og reservert møkk). Tester: kostnad og arbeid for
valgene, kapasitet med to etasjer, valg typen ikke har, ses bort fra, møkk fra fjøs til åker gir større avling, lagring.
