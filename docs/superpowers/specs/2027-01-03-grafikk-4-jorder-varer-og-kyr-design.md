# Grafikk, fjerde runde – åker, eng, varer og kyr (design)

*3. januar 2027 · siste plassholdere i dalen*

## Hvorfor
Etter tredje runde er bakke, trær og tak fra Blender, men åkrene er fargede ruter, varene på lagrene er prikker og
streker, og kyrne er brune prikker. Det er det man ser mest av i en bygd som vokser.

## Åker og eng (`tools/blender/build_fields.py`)
- Sømløse teksturer i `game/assets/fields/` med samme oppsett som bakken (256 px = 4×4 ruter, periodisk støy):
  **brakk** (pløyd jord i fårer), **sådd** (fårer med små spirer), **grønn** (unge kornrader), **moden** (gyllent korn),
  **eng_moden** (høyt, lyst gras med blomster) og **eng_slått** (stubb med rader av slått gras). Eng som vokser, bruker
  bakketeksturen eng.
- Hver rute tegnes med sin del av teksturen (rutas koordinater mod 4), så åkeren blir sammenhengende. En sådd rute
  går gradvis fra «sådd» til «grønn» etter veksten.

## Varer og kyr (`tools/blender/build_items.py`)
- Atlas `game/assets/items_atlas.png`: 64 px per celle = én rute. Kolonner: tømmerstabel, vedstabel, kornsekker,
  steinhaug, høystakk, ost, tørrfisk, ku. Rad = mengde (¼, ½, ¾, full); for kyrne fire fargevarianter (rødkolle,
  sidet, brun, grå) i stedet.
- Brukes på lagrene (en rute per stabel som før, nå også høy, ost og fisk), på tomter, ved steinbrudd, fjøs, fiskebu
  og vedskjul, og for kyrne (fjøs, seter, løse kyr). Lys fra nordvest og skygge mot sørøst som alt annet.

## Ikke nå
Hesjer, broer, voller og gravplassen beholder dagens tegning.
