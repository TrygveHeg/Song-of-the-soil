# Feilliste

Før opp feil du finner under spilling. Skriv gjerne hva du gjorde og hva du så.
Claude retter dem og krysser av med en kort forklaring.

## Åpne

(ingen)

## Rettet

- [x] **Ting virker ikke på pause, og nye tomter vises ikke** (to rapporter, 26. desember 2026).
      *Rettet (v1.14.2):* alt spilleren ba om, ventet på neste tick, og på pause kom det ingen. Nå utføres ordrene straks.
- [x] **Åker som tegnes, blir ikke lukket, og en åker kan ikke utvides.**
      *Rettet:* åkeren kunne være høyst 12×12, og grunnen sto bare som «invalid size» i en liten linje. En vegg som bommet med én rute,
      lukket heller ikke. Nå er grensa 24×24, veggene fester seg, og tomta går utenom steiner og vann.
- [x] **«Settle» viser ikke hvor stort lageret blir.** *Rettet:* en ramme viser nøyaktig hvor det blir liggende.
- [x] **Uklar melding fra tinget om kyrne.** *Rettet:* meldingene sier hva saken gjelder og hva vedtaket fører til. Et råd forklarer tinget første gang.
- [x] **Lagrene har ikke tak.** Lageret i rapporten hadde alt oppgraderingen «Roof over», men den ble aldri tegnet. *Rettet:* bordgolv og skurtak over halve lageret, nesten hele med «Full roof».

- [x] **Havet vises som Fjordland i regionsoverlegget.** I oversiktskartet med «Regions» var havet Fjordland, bare
      noen flekker langs kysten var «Sea».
      *Rettet:* forhåndsvisningen av lagene ga havet en fast grå verdi, og i et kodelag ble den lest som kode 1
      (Fjordland). Kodelagene (biomer, regioner, bergart) vises nå med ren kode; bergart har gjennomsiktig hav.
- [x] **Vintertemperaturen er lavest ved kysten.** Golfstrømmen og høyden over havet må telle.
      *Rettet:* kystklimaet fulgte bare vestavinden og forsvant ved første fjell, så kystfjellene ble regnet som innland.
      Nå varmer havet kysten om vinteren etter avstanden til havet (også nord- og østkysten), og det blir 1 °C kaldere
      per 100 m. Vestlandskysten har nå 0 til +3 °C i januar (mest regn), Nordkysten rundt −2 til −4, innlandet
      −8 til −12 og fjellet kaldest. Snøen i bygda følger temperaturen, så kysten får mer regn og innlandet mer snø.
      Kartene endrer seg litt (vekstsesong og vegetasjon), men alle startdalene er fortsatt spillbare.
- [x] **Overlegg i dalen som bare mørklegger kartet.**
      *Rettet:* skalaen følger nå dalen, med runde trinn (høyde 200–600 m i stedet for 0–1500 m i dalen jeg prøvde), og
      tegnforklaringen sier «Scaled to this valley: 248 m to 517 m». Lag uten variasjon viser en melding i stedet
      («None in this valley» eller «The same everywhere in this valley: 152 days»). Ressurslagene sier at de bare
      vises der en utforsker har vært, og hvor mye som er utforsket.
- [x] **Tomtene synes ikke når et overlegg er valgt.**
      *Rettet:* omrisset av alle bygg og tomter tegnes over overlegget (hvitt = ferdig, gult = under bygging).
- [x] **Potetene vises ikke, og folket sulter.** Oversikten (B) skal sorteres i kategorier, og «Food» må ta med alt.
      *Rettet:* potetene var med i maten og ble spist, men oversikten viste bare korn som mat, og i ressurslinja øverst
      sto potetene helt bakerst. Nå viser ressurslinja all mat samlet først («Food: 1193 (… days) (grain 453,
      potatoes 724 …)»). Oversikten har fem kategorier (folk og hus, mat, brensel og materialer, dyr, land og farer);
      et klikk viser detaljene. Folk som sulter med poteter på lager, har jeg ikke klart å gjenskape – i testen ble
      potetene spist. Ser du det igjen, si gjerne hvor lageret og potetåkeren står.
- [x] **Skog i innsjøene.** Jeg åpnet en eksisterende bygd, og i detaljkartet var det skog også i innsjøene.
      Åpnet jeg et annet detaljkart, var det riktig uten trær i innsjøen.
      *Rettet:* lagringen har med seg trærne, men dalen lages på nytt ved lasting – og dalgeneratoren hadde endret seg
      siden bygda ble grunnlagt, så trærne fra den gamle dalen havnet i vannet i den nye. Nå oppdages det ved lasting
      (nye lagringer har et fingeravtrykk av dalen), og trær og veier legges på nytt etter dalen slik den er nå.
      Bygg og folk blir stående. Felte trær kommer da tilbake.
- [x] **Dyrene beveger seg sideveis.**
      *Rettet:* dyrene ble bare speilet mot venstre eller høyre. Nå snur de seg (gradvis) mot retningen de går.
- [x] **Folk ser ut til å fly over trærne.** De bør gå under trærne.
      *Rettet:* trærne tegnes nå over folk, dyr og det de bærer (men under overlegg og markører). Regn og snø
      tegnes øverst.
- [x] **Teksten nederst til høyre er avkuttet.** Feltinfoen (det som er under musepekeren) vises ikke
      fra starten – første del av teksten er borte.
      *Rettet:* feltet hadde fast bredde og klippet teksten. Nå er teksten på to linjer, og feltet vokser mot venstre.
