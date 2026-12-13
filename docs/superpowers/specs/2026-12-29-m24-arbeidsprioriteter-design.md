# M24 – Arbeidsprioriteter (design)

*29. desember 2026 · ønske fra Trygve etter prøvespilling*

## Hvorfor
Folk uten fast arbeid (og arbeidere som ikke har noe å gjøre der de jobber) tar fellesarbeid i en fast rekkefølge.
Trygve så at de bar korn, som det var rikelig av, mens høyet ble liggende på hesjene og kyrne gikk mot sult. Steinen ble
også liggende i fulle steinbrudd. Spilleren må kunne si hva som haster.

## Slik virker det
Fellesarbeidet deles i ni slag, med en prioritet hver: **av**, **lav**, **vanlig** eller **høy**.

| Slag | Hva | Standard |
|---|---|---|
| Begravelse | bære de døde til gravplassen (M23) | høy |
| Ved til husene | om høsten og vinteren | vanlig |
| Korn fra åkrene | stakken på åkeren til lager | vanlig |
| Høy fra hesjene | tørt høy til fjøs og lager | vanlig |
| Byggevarer | tømmer og stein til tomter (også stein rett fra steinbruddet når en tomt venter) | vanlig |
| Bygging | arbeid på tomter som har fått alt | vanlig |
| Vedlikehold | tømmer til bygg som forfaller | vanlig |
| Rydding | felle trær på tomter | vanlig |
| Varer til lager | ved fra vedskjul, stein, fisk, ost og stokker på bakken | vanlig |

- Arbeidsfolk prøver høy før vanlig før lav; like prioriteter tas i rekkefølgen i tabellen. **Av** tas aldri.
- **Høy** betyr at alle arbeidsføre hjelper til, også de med fast arbeidsplass: de tar slike jobber før arbeidsplassen
  (slik begravelse alltid har gjort). Lav og vanlig gjøres bare av ledige.
- Prioritetene er en kommando (deterministisk), lagres med bygda og er med i hashen.

## Grensesnitt
Knappen «Prioriteter (P)» under «Hendelser» åpner et flyttbart vindu med én rad per slag og fire knapper
(Av, Lav, Vanlig, Høy); den valgte er trykket inn.

## Endringer i oppførsel
- Høstved kommer nå rett etter begravelse når den har samme prioritet (før kom den etter vedlikehold).

## Tester
- Høy fra hesjene på høy: arbeidere med arbeidsplass henter høyet; på av: ingen henter det.
- Prioritetene lagres og gir samme hash; ugyldige kommandoer avvises.
