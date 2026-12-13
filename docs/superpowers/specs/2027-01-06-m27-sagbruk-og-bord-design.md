# M27 – Vannkraft: sagbruk og bord (design)

*6. januar 2027 · andre del av vannkraften fra parkert-lista*

## Hvorfor
Kvernhuset (M26) viste at bekker med fall er verdt noe. Et sagbruk (oppgangssag) gjør tømmer til bord, og bordene
gir et nytt valg i byggeplanen: bordkledde tømmerhus er tettere og varigere. Det henger sammen med det spilleren
merket mest under prøvespillingen: folk som fryser, og ved som ikke strekker til.

## Sagbruk
- Sagbruket er et kvernhus med andre varer. Byggtypen sier hva som går inn og ut (`mill_in`, `mill_out`): kvernhuset
  tar korn og gir mel, sagbruket tar tømmer og gir bord. Felles regler: må stå inntil en elverute med vannkraft ≥ 0,15,
  farten følger kraften (ned til 25 %), står om vinteren, arbeiderne henter varen fra nærmeste lager og spiser en
  matbit der om de er sultne, stakken bæres til lager.
- **Sagbruk** (3×2, 10 tømmer, 200 arbeid, 2 sagmestere): 1 stokk blir 4 bord på 90 tick ved full kraft; inntil 6
  stokker inne, inntil 40 bord i stakken.
- **Bord** er en ny vare (vekt 1, 6 per bør), lagres i vanlige lagre.

## Bordkledning (valg i byggeplanen)
- Nytt valg for tømmerhus: **Bordkledning** (bit 16, JSON `"bord"`). Kan ikke kombineres med steinvegger (steinhus
  har ingen tømmervegger å kle).
- Koster bord = bredde × dybde × etasjer (et hus på 4×4 = 16 bord, altså 4 stokker gjennom saga) og 2 arbeid per rute.
- Gir: huset bruker 0,7 × ved og holder 1,5 × så lenge.
- Tomta venter på bordene som på stein: «Venter på: bord – bygg et sagbruk ved en bekk med fall» eller «… ingen på
  lager». Bord bæres til tomta av byggevarer-arbeidet (M24) som tømmer og stein.
- Rives en tomt, går levert bord tilbake til lager; rives et ferdig hus, er bordene tapt.

## Visning
Sagbruk tegnes som kvernhuset med vasshjul, og bordstabler fra varer-atlaset. Byggpanelet viser kraft, stokker inne
og bord i stakken. Ressurslinja og «Bygda» viser bord. Planvinduet viser bord i kostnaden.

## Lagring
Lagringsformat 18 (ny vare, nye felt). Versjon 12–17 lastes fortsatt (8 eller 9 varer).
