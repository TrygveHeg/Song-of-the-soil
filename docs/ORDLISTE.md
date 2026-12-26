# Ordliste: engelsk spilltekst

*v0.75, 16. desember 2026. All tekst spilleren ser, er på engelsk: enkel og nøytral, uten bestemt tidsepoke
(ikke «medieval», ikke gammelmodig). Bruk ordene her, så samme ting heter likt overalt. Nøklene til venstre
er id-ene i koden og JSON; de er norske og vises aldri.*

## Norske ord som beholdes

Disse er norske også i den engelske teksten. Første gang spilleren møter dem (byggehjelpen, hendelsen),
forklares de kort.

| Ord | Forklaring i spillet |
|---|---|
| seter | a summer farm in the outfields |
| stabbur | a storehouse raised on posts |
| hesje | a hay rack where the grass dries into hay |
| skrei | spawning cod that come to the coast in winter |
| dugnad | shared unpaid work for the settlement |

Personnavn og patronymer (Olavsson, Olavsdotter) er norske.

## Steder og regioner

| Norsk | Engelsk |
|---|---|
| bygd | settlement |
| datterbygd / morbygd | daughter settlement / mother settlement |
| dal, nabodal | valley, neighbouring valley |
| nabohjelp (M72) | help from neighbours |
| flyktninger (M72) | refugees (vises som «people from …») |
| naboforhold (M72) | goodwill (vises i ord: «They think well of you.») |
| hjembygd / datterbygd som nabo (M72) | your home settlement / your daughter settlement |
| kontinentkart / dalkart | continent map / valley map |
| Fjordlandet / Flatbygdene / Nordkysten | Fjordland / Lowlands / North Coast |
| nabolandet | the neighbouring land |
| tomt, byggetomt | plot, building site |
| rute | tile |
| utmark | outfields |

## Merker i ansiktet (M58)

| Norsk | Engelsk |
|---|---|
| arr på kinnet | a scar on the cheek |
| brannsår ved tinningen | a burn scar on the temple |
| kopparr | pockmarks |
| frostskadd nese | a frostbitten nose |
| værbitt | weathered |

## Bygg (`buildings.json`, id → navn)

| id | Engelsk | id | Engelsk |
|---|---|---|---|
| lager | Stockpile | jegerbu | Hunter's hut |
| tommerhogst | Woodcutter's camp | linaker | Flax field |
| tommerhus | Log house | vevstue | Weaving house |
| aker | Field | sauefjos | Sheep shed |
| vedskjul | Woodshed | skjerp | Test pit |
| steinbrudd | Quarry | naust | Boathouse |
| kornlave | Granary | geitefjos | Goat shed |
| stabbur | Stabbur | grisehus | Pigsty |
| slatteng | Hay meadow | stall | Stable |
| fjos | Cowshed | handelsbu | Trading post |
| hesje | Hesje | kirke | Church |
| seter | Seter | vaningshus | Farmhouse |
| bro | Bridge | potetaker | Potato field |
| fiskebu | Fishing hut | smie | Smithy |
| flomvoll | Flood bank | skolestue | Schoolhouse |
| skredvoll | Slide wall | tingstue | Assembly hall |
| utforskerbu | Explorer's hut | gravplass | Graveyard |
| oppdrag | Order | trinn (bygda) | Stage |
| grend | Hamlet | bygd (trinn 2) | Village |
| kirkested | Parish | markedsbygd | Market village |
| gjestgiveri | Inn | høstmarked | Autumn fair |
| kai | Quay | dampskip | Steamship |
| savnet | Missing | levninger, rester | Remains |
| kvernhus | Watermill | sagbruk | Sawmill |
| malmgrop | Ore pit | blesterovn | Bloomery |
| lense | Log boom | kårstue | Retirement cottage |

Oppgraderinger: Full roof, Sawhorse, Loft room, Dairy, Double millstones, Frame saw, Second loom, Two boats,
Tower and bell. Byggevalg: Foundation, Stone walls, Two storeys, Plank cladding, Manure cellar, Manure pit,
Root cellar, Gallery, Fireplace, Loft room, Privy, Change roof (Turf roof / Shingle roof), Stone fence,
Drainage, Stone clearing, Grain racks, Hayloft, Barn bridge, Calving pen, Threshing barn, Drying loft,
Upgrade, Decoration and rose painting, Quick building.

## Varer (`goods.json`, id → navn)

tommer Timber · ved Firewood · korn Grain · stein Stone · hoy Hay · ost Cheese · gras Grass · fisk Fish ·
mel Flour · bord Planks · myrmalm Bog ore · jern Iron · kjott Meat · lin Flax · klaer Clothes · ull Wool ·
skinn Hides · glass Glass · ovn Stove · slamaskin Mower · poteter Potatoes ·
hesterive Horse rake · stalplog Steel plough · treskeverk Threshing machine · redskap Hand tools · hestesko Horseshoes.
Kjøpmannens butikk: the merchant's store; smeden: the smith. Penger: coins.

## Dyr

ku cow/cows · sau sheep · geit goat/goats · gris pig/pigs · hest horse/horses · kalv calf · lam lamb ·
kje kid · smågris piglet · føll foal. Buføring/heimføring: «Up to the seter» / «Home from the seter».

## Folk og samfunn

| Norsk | Engelsk |
|---|---|
| nybygger | settler |
| husstand / husholdning | household |
| innerst | lodger |
| bonde / husmann | farmer / cottar |
| tinget, bygdelov | the assembly, settlement law |
| fattigkasse / kirkeplikt | poor relief / church duty |
| kjøpmannen | the merchant |
| utforsker | explorer |
| budeie | dairymaid |
| humør, sorg | mood, grieving |
| egenskaper / gener | traits / genes |

Egenskaper: Strong, Enduring, Handy, Frugal, Hardy, Short-lived, Stubborn, Sickly.
Gener: Strength, Health, Lifespan, Handiness, Temper, Endurance, Frugality, Inherited weakness, Hair colour,
Eye colour (dark/fair/red hair, brown/blue eyes).

## Tid, vær og natur

| Norsk | Engelsk |
|---|---|
| vår / sommer / høst / vinter | spring / summer / autumn / winter |
| godt år / vanlig år / uår | good year / normal year / bad year |
| tørt / regn / snø | dry / rain / snow |
| varsel | forecast |
| vårflom / regnflom / stormflo | spring flood / flood after the rain / storm surge |
| snøskred / jordskred / steinskred | avalanche / landslide / rockfall |
| flomfare / rasfare | flood risk / avalanche risk |
| vekstsesong | growing season |
| frostfri | frost-free |
| brakk / sådd / moden | fallow / sown / ripe |
| fiskebank / gyteplass | fishing bank / spawning ground |
| fløting / fløte tømmeret | log driving / float the logs |
| is / trygg is / usikker is / isgang / slede | ice / safe ice / unsafe ice / ice breaking up / sled |
| jul / sankthans / slåttegilde / juleøl | Yule / Midsummer bonfire / Haymaking feast / Yule ale |
| tråkk / sti / vei / landevei | trodden ground / path / road / road |
| kløvsal / kløvhest / vogn | pack saddle / pack horse / cart |
| salmaker / vognmaker | saddler / cartwright |
| slede (redskapen) / dyp snø | sled / deep snow |
| store ting (ovn, slåmaskin …) | (beskrives: «cannot be brought home») |
| driftekar | drover |
| veien ut av dalen / laget | the road to <town> / the road crew |
| last ved bua (kommet / skal ut) | goods waiting to be carried to a store / ready to be shipped |
| havneby / markedsbygd / administrasjonssted | harbour town / market village / administrative centre |
| dampskip / dampskipsled | steamship / sea route |
| jord (åkerens tilstand) | soil: rested, good, tired, worn out |
| venner / uvenner | friends / at odds with |
| sak (på tinget) / flertallet | matter / the majority |
| lån av korn | a loan of grain |
| krangel / forsoning | quarrel / make peace |
| brakk / vekstskifte | fallow / rotate (the settlement changes the crop itself) |
| bygdestyrer | headman |
| slekta går videre (M77) | carry the family on, the family moves on |
| kapittel i slektsboka | chapter |
| ta over en bygd | take charge of |
| innføring, råd | first steps, tips |
| rådgiveren (vinduet) | Advice |
| meldinger, historikken | Events, message |
| sak på tinget / vedtak | matter / decision |
| andre bygder (PC-styrte) | other settlements |
| besøke | visit |
| distriktslege / postkontor / sorenskriver / bank | doctor / post office / court / bank |

Dødsårsaker: hunger, cold, hunger and cold, old age, moved away, avalanche, landslide, rockfall, fire, sickness, drowning.
Retninger: north, northeast, east, southeast, south, southwest, west, northwest.

## Stavemåte

Britisk der det er forskjell: colour, neighbour, favour, storey. Tall med punktum som desimaltegn (1.5).
