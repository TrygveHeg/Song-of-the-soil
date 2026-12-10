# M20 – Nabodaler (design)

*23. desember 2026 · ønske fra Trygve etter prøvespilling, design og valg av Claude*

## Hensikt
Dalkartet viser 3×3 kontinentruter. Når spilleren kommer til kanten, skal det gå an å gå videre til dalen ved
siden av, slik at verden henger sammen og man kan se etter gode steder utenfor egen dal. Dette er også grunnlaget
for den senere utforskeren (parkert), som skal lete i nabodalene.

## Mål
- Fra kanten av en dal kan man åpne nabodalen i nord, sør, øst eller vest med ett klikk.
- Bygda venter (står stille) mens man ser på nabodaler, som når man er på kontinentkartet.
- Det er alltid lett å komme hjem: knappen «Tilbake til bygda» viser retningen bygda ligger i.
- Man kan gå videre fra nabodal til nabodal, og tilbake inn i bygdas dal.

## Ikke-mål
- Bygda bruker ikke nabodalene ennå (ingen seter, folk eller bygg der). Det krever simulering over flere daler
  og hører til utforskeren eller en senere milepæl.
- Sømløs overgang i detaljene. Dalene arver landskapet fra kontinentet, så store former, elver og hav henger
  sammen, men småknauser og bekker kan bryte ved kanten. Å endre dalgeneratoren ville endret terrenget under alle
  lagrede bygder.

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Knapper ved kanten som åpner nabodalen som egen visning, bygda venter** *(valgt)* | Bygger på «Tilbake til bygda» fra kartet; ingen endring i kjernen eller lagringen. |
| Større dalkart (flere daler i ett, sømløst) | Fem ganger større rutenett, tyngre veisøk og simulering, ny lagring; for mye for nytten nå. |
| Bare kontinentkartet (klikk på naboruta) | Finnes allerede; brukeren ba om å kunne gå videre fra kanten. |

## Slik virker det
- **Kantpiler.** Når den synlige delen av kartet når en kant (innen 25 ruter), vises en knapp midt på den
  skjermkanten: «▲ Nabodalen i nord», «▼ … i sør», «◀ … i vest», «▶ … i øst». Knappen vises ikke der nabodalen
  ville ligge utenfor kontinentet eller bare er hav.
- **Nabodalen** er dalen med midtrute 3 kontinentruter i den retningen, så dalene ligger kant i kant uten overlapp.
  Kameraet fortsetter der man var: går man ut i øst, ser man vestkanten av nabodalen i samme høyde og zoom.
- **Bygda venter.** Har dalen en levende bygd, parkeres den slik som ved «Kontinent» (skjult og stoppet). En dal
  uten bygd (et besøk) lukkes når man går videre. Går man inn i bygdas dal igjen, er det bygda som vises.
- **Hjem.** I en dal uten bygd mens bygda venter, vises knappen «Tilbake til bygda (vest)» (retningen fra der man
  står; «nord-øst» osv. når begge avvik finnes). «Tilbake» går til kontinentkartet som før.
- **Ny bygd i en nabodal.** Velger man «Bosett» og klikker i en nabodal mens bygda venter, spørres man først
  (samme spørsmål som på kartet): bygda lagres med autolagring og lukkes, og så grunnlegges den nye.

## Teknisk
- Bare Godot-laget endres (`valley_view.gd`, `map_view.gd`); kjernen, extension og lagringsformatet er uendret.
- `valley_view`: signalene `to_neighbour(dir: Vector2i, cam: Vector2)`, `home_requested`, `settle_requested(tile)`;
  feltene `neighbours` (retninger som finnes), `home_dir` (tekst, tom når ingen bygd venter), `start_camera`.
- `map_view`: `open_neighbour(dir, cam)`, `neighbour_ok(cell)` (innenfor kartet og minst én landrute i 3×3),
  `dir_text(from, to)`; spørsmålet om å forlate bygda tar en ventende handling.
- Test: `game/tests/neighbour_test.gd` (headless).
