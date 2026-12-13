# Vinduer som står stille (design)

*30. desember 2026 · ønske fra Trygve etter prøvespilling*

## Hvorfor
Byggpanelet vokser og krymper med teksten: Trygve trykket på «−»/«+» for arbeidere, teksten over ble kortere, knappene
hoppet opp, og klikket traff «Riv». Byggemenyen flytter seg når infoteksten over den endrer lengde. Vinduene åpnes midt på
skjermen og dekker bygda, og tekst og knapper flyter sammen.

## Forbilde (Songs of Syx)
SoS har byggemenyen som en fast verktøylinje med kategorier, infovinduer langs skjermkanten med tittellinje og lukkeknapp,
innhold i mørke felt, og handlingsknapper samlet nederst i vinduet.

## Slik blir det
- **Faste mål.** Bygg- og personvinduet har fast størrelse langs høyre kant. Innholdet ruller i et mørkt felt; knappene står
  i en egen del nederst som aldri flytter seg. «Riv» står for seg selv nederst, med avstand til arbeiderknappene, og spør
  før bygget rives. Tallet mellom «−» og «+» har fast bredde.
- **Tittellinje.** Hvert vindu har tittel (byggets eller personens navn) og en lukkeknapp (✕) øverst.
- **Byggemenyen** er en egen linje nederst til venstre med fire kategorier (Bolig og lager, Mat og dyr, Råvarer, Ferdsel
  og vern). Knappene har fast størrelse med navn og kostnad på to linjer; størrelse og hva bygget gjør står i verktøytipset.
- **Hovedpanelet** (oppe til venstre) har faste høyder for infotekst og status, og knappene «Bygda», «Hendelser» og
  «Prioriteter» på én rad.
- **Kanten, ikke midten.** «Bygda», «Hendelser», «Prioriteter» og slektstreet åpnes inntil hovedpanelet til venstre; bare
  ett av dem er åpent om gangen. Bygg og person åpnes til høyre. Alle kan fortsatt dras.
- **Skille mellom tekst og knapper:** tekst står i mørke innfelte felt med kant, titler i gull og større skrift, og
  skillelinjer mellom innhold og knapper (temaet: `InsetPanel`, `TitleLabel`, `SectionLabel`, `DangerButton`).
