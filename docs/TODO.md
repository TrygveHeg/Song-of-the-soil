# Gjøremål fra spilletest

Punkter Trygve noterte under spilletesting (desember 2026). Tas før neste milepæl.

- [x] **Prioritering av arbeid virker ikke godt nok.** Folket bærer inn korn som det er rikelig av,
      mens hesjene blir nedprioritert. Det er lite høy inne, så kyrne kommer til å sulte i hjel.
      *Gjort:* når «Høy fra hesjene» og «Korn fra åkrene» har samme prioritet og det tørre høyet rekker færre
      dager enn maten, tar folk høyet først, og i åkerarbeidet slår de enga før de bærer korn.
      Prioriteringene kan fortsatt styres selv med knappen «Prioriteter» (tasten P).
- [x] **Folk går gjennom husene.** De må gå rundt bygg (veisøket må regne bygg som hindringer).
      *Gjort:* kornlåve og stabbur var satt opp som gåbare (som den åpne lagerplassen), selv om de tegnes
      som hus. Nå går folk rundt dem og leverer og henter ved veggen. Eldre lagringer rettes ved lasting.
      Andre hus var allerede stengt (sjekket med autolagringen: ingen inne i hus på 3000 tick).
- [x] **Kornlåven blir ikke fylt.** Folk må flytte korn fra lagerplassene over til kornlåven.
      *Gjort:* under «Varer til lager» flytter folk korn fra lager der det råtner mer til kornlåven eller
      stabburet (minst svinn først, så nærmeste) når det er plass. Kornet bæres fortsatt først til nærmeste lager.
- [x] **Snø skal bli liggende på bakken.** Snøen smelter ikke før det er plussgrader, og hvor fort den
      smelter avhenger av hvor mye det har snødd (snødybde).
      *Gjort (designdokument v0.56):* daglig temperatur fra dalens klima, nedbør er snø på kuldegrader og
      regn ellers. Snødekket vokser på snødager og smelter bare på plussgrader (mer når det er varmt eller
      regner), så mye snø ligger lenger. Snøen vises på kartet (mer i høyden), værlinja viser °C og snødybde,
      og åkrene sås ikke før snøen er borte. I ekte daler: rundt 1 m snø på det meste, bar mark midt i april.
- [x] **Dyrene må bevege seg.** Nå står de bare ved lageret.
      *Gjort:* kyr og sauer rusler sakte rundt på tunet ved fjøset, på setervollen eller rundt lageret (kyr uten
      fjøs), og går ikke gjennom hus eller ut i vann. Bare visning (`game/scripts/animals_layer.gd`); de står
      stille når spillet er på pause.

- [x] **Livshistorie for hver person.** Klikk på en person og få en utvidet liste over alt hen har gjort:
      praktisk arbeid (hvor mange trær hen har hogget, hvor mange tonn stein hen har båret osv.) og andre
      hendelser, som familierelasjoner. Mest mulig. Det må også gå an å klikke på en død person på
      kirkegården og se det samme.
      *Gjort:* knappen «Livshistorie» i personvinduet viser arbeid (trær felt, ruter sådd og høstet, ved kløyvd,
      stein brutt, fangst, graver gravd, begravelser fulgt …), byggetimer, kilometer gått, alt hen har båret
      (antall og omtrent hvor mange tonn) og hendelser med dato: ankomst, fødsel, giftermål, barn, arbeidsplasser,
      dødsfall i familien, egen død og gravferd, flytting. Gravplassen har knappen «De gravlagte …» som åpner
      livshistorien til hver gravlagt. Historien lagres (lagringsformat 25); eldre lagringer starter med tom historie.

- [x] **Oppgradere eksisterende bygg.** For eksisterende bygg/tomter må det la seg gjøre å oppgradere dem der hvor det er
      relevant. Som eksempel kan en eksisterende lagringsplass få tak over etter at den er kommet i drift. Tilsvarende
      for en åker at man kan bygge steinmur rundt etter at den er i bruk.
      *Gjort (v0.86):* knappen «Improve …» i byggvinduet viser valgene som kan legges til et ferdig bygg, med kostnaden.
      Alt unntatt det som hører til selve reisingen (grunnmur, steinvegger, to etasjer, rask byggemåte) kan legges til.
      Bygget er i bruk mens folk bærer materialene (som glass og ovn, under «Bygging» i prioritetene) og arbeider; vinduet
      viser «Being improved: Stone fence – stone 10/16, work 40 %». Knappen blir «Cancel improvement»; da går det som er
      levert, tilbake til lager. Arbeidet er det valget legger til, men minst en tidel av byggets eget.

