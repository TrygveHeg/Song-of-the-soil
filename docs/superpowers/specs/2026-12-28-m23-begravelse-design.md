# M23 – Lik, begravelse og gravplass (design)

*28. desember 2026 · ønske fra Trygve, design og valg av Claude (Songs of Syx som forbilde)*

## Hvorfor
Trygve: «Når noen dør vil jeg at folkene samles til en begravelse, hvertfall de som er i slekt og har et godt
forhold til personen. Lag en gravplass automatisk som holder oversikt over de som har dødd. Dersom det ikke er
tilstrekkelig med folk eller mange dør samtidig blir likene liggende lenger og begynner å råtne. Ligger de lenge nok
blir de til jord.» I dag forsvinner de døde bare.

## Mål
- Den døde blir liggende der hun døde, som et lik.
- **Gravplassen** lages automatisk ved første dødsfall (og en ny når den er full), nær bygda. Den holder oversikt over
  hvem som ligger der (navn, leveår, dødsårsak).
- **Gravferd:** en ledig arbeidsfør bærer liket til gravplassen og graver graven. Nær familie (partner, foreldre,
  barn, søsken) og husstanden følger: de går til gravplassen og er med når den døde senkes i jorda. De som var med,
  får sorgen lettet (halvert).
- **Mangel på folk:** er ingen ledige, eller dør mange samtidig, blir likene liggende. Etter 3 dager råtner de (om
  vinteren går det fire ganger saktere). Hvert lik som råtner i bygda trekker humøret til alle ned (−5, høyst −20).
  Etter 40 dager er liket blitt til jord og forsvinner; den døde blir da aldri gravlagt.
- Hendelser: «Gravferd for X – N fulgte», «Liket etter X råtner», «X ble aldri gravlagt – liket er blitt til jord»,
  «En gravplass er lagt ut».

## Ikke-mål
- Vennskap og uvennskap utenom familien (finnes ikke ennå): «godt forhold» er nær familie og husstand.
- Sykdom fra lik (sykdom finnes ikke ennå). Kirke, prest, likhus, frossen jord.
- At spilleren plasserer gravplassen selv (den lages automatisk og kan ikke rives).

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Lik som egne ting i simuleringen + jobbene «bær og grav» og «følg til graven»** *(valgt)* | Passer jobbsystemet; synlig i spillet; folk må faktisk ha tid. |
| Begravelse som ren hendelse uten bæring | Ingen konsekvens av folkemangel, som Trygve ba om. |
| Likhus/kirke som bygg spilleren setter arbeidere til | Mer styring enn ønsket; kan komme senere. |

## Regler
- `kill` (ikke utflytting) legger et lik der personen var. Likene har tilstand ligger / bæres / gravlagt / jord og
  `rot` (dager som har gått, en firedel om vinteren).
- **Gravplass** (`gravplass`): 5×5 ruter, 25 graver, gratis, ferdig straks, kan gås på, ikke i byggemenyen og kan ikke
  rives. Plasseres automatisk av `ensure_graveyard`: ring for ring fra opphavet (radius 8–60) første rute der den kan
  stå, helst utenfor flom- og rasfare (fare under 0,2).
- **Bær og grav** (`JobKind::Bury`): arbeidsfolk-jobb rett etter ved til husene om vinteren og korn fra åkeren.
  Nærmeste liggende lik i samme område med ledig grav. Bæreren går til liket, bærer det (steg 1) til gravplassen og
  graver i 30 tick. Så venter hun på følget (høyst 60 tick), og liket senkes i graven.
- **Følget**: når liket løftes, inviteres levende nær familie og husstand (ikke bæreren). En invitert som blir ledig,
  går til gravplassen (`JobKind::Mourn`) og blir der til gravferden er over (høyst ett døgn). De som er der når liket
  senkes, får sorgen halvert.
- Dør bæreren eller slutter jobben, legges liket der hun står.
- Lagringsformat 15.
