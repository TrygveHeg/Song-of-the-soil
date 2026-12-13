# Grafikk, tredje runde – trær, steinblokker og tak (design)

*2. januar 2027 · neste steg i grafikklista (etter folk, rammer og bakke)*

## Hvorfor
Dalen er det man ser mest av, og der er trærne og steinblokkene fortsatt runde plassholdere fra et Python-skript, og
byggene er flate fargefelt med en strek for mønet. Nå som bakken har teksturer, skiller disse seg mest ut.

## Trær og steinblokker (`tools/blender/build_trees.py`)
- Fire slag som før (løvtre, gran, bjørk, steinblokk) i fire størrelser, nå med **fire varianter** av hver, så skogen
  ikke ser kopiert ut. Modellert i Blender: løvtre og bjørk som klaser av ujevne kuler (bjørka lysere, mindre og mer
  glissen), grana som lag av greiner rundt en stamme, steinblokken som en ujevn, flat stein med lav.
- Rendret rett ovenfra med lys fra nordvest og skygge mot sørøst på en skyggefanger, som folkene.
- Atlas `game/assets/objects_atlas.png`: celler på 96 px som dekker 3×3 ruter (32 px per rute, som bakken).
  Kolonne = slag × 4 + variant, rad = størrelse (0–3, 4–7, 8–11, 12–15). Varianten velges i `objects.gdshader` fra
  rutas koordinater (fast for hver rute). Atlaset filtreres lineært med mipmaps, så det blir rolig når man zoomer ut.
- `tools/make_object_atlas.py` (plassholderen) fjernes.

## Tak (`tools/blender/build_roofs.py`)
- Sømløse taktekstuer sett ovenfra i `game/assets/roofs/`: **torv** (gras og mose), **spon** (treflis i rader),
  **skifer** (grå heller i rader). Hver i to retninger: møne øst–vest og nord–sør, fordi lyset fra nordvest gir lys
  på nord- eller vestsiden. Et bilde dekker 4 ruter langs mønet og hele takdybden (strekkes til byggets dybde).
- `buildings_layer.gd` tegner byggene som et tak over en smal veggkant: tømmer (brun), stein (grå, med steinvegger),
  rødmalt fjøs. Mønet går langs den lengste siden; teksturen gjentas langs mønet (`texture_repeat`).
- Hvilket tak: tømmerhus, seter, utforskerbu og tømmerhogst får torv; vedskjul, kornlåve, stabbur, fjøs og fiskebu
  får spon; alle bygg med steinvegger får skifer.

## Ikke nå
Kyr, lager og stabler, åker og hesjer beholder dagens tegning. Kontinentkartet er uendret.
