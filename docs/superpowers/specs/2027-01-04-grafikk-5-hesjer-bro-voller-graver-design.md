# Grafikk, femte runde – hesjer, bro, voller og gravplass (design)

*4. januar 2027 · de siste plassholderne i dalen*

## Hvorfor
Etter fjerde runde er bakke, trær, tak, åker, varer og kyr fra Blender. Hesjer, broer, flom- og skredvoller og
gravplassen er fortsatt streker og firkanter, og de stikker seg ut mellom alt det andre.

## Lange bygg som sømløse striper (`tools/blender/build_structures.py`)
- Hesje, bro og voller er lange og smale (1–2 ruter brede, opptil 16 lange). De rendres som striper som gjentar seg
  sømløst langs lengden: 4 ruter (256 px) per bilde, geometrien kopiert ±4 ruter så skygger og kanter går rundt.
- Lys fra nordvest som alt annet, så hver stripe rendres for seg i to retninger: `_ns` (bildet er bredde + 1 rute
  bredt, stripa til venstre, skyggen faller i ruta til høyre) og `_ew` (bredde + 1 rute høyt, stripa øverst).
- Bildene i `game/assets/structures/`:
  - **hesje** (alltid 1 rute bred): `tom` (staur ved hver rutemidte og fem streng), `vat` (grønt gras over strengene)
    og `torr` (gult høy). I spillet tegnes den tomme hesja, så grasbildet over så stor del av lengden som hesja er
    full, og høybildet oppå med dekkevne lik tørrheten. Hesja tegnes fra første til siste rutemidte.
  - **bro_1/bro_2**: plankedekke på tvers, stokkrekkverk langs sidene, stolper hver rute.
  - **flomvoll_1/2**: gressgrodd jordvoll med stein langs foten. **skredvoll_1/2**: rygg av store steinblokker.
  - **steingard**: lav, smal steingard (til gravplassen), 1 rute bred med muren midt i, tegnes sentrert på kanten.
- Atlas `game/assets/graves.png` (64 px per celle, 4 celler): fersk jordhaug med trekors, grodd haug med trekors,
  grodd haug med bautastein, grodd haug med jernkors. En grav fra i år er fersk; ellers velges en av de tre andre
  fast etter personens id.

## Tegning i `buildings_layer.gd`
- `_draw_strip(tex_ns, tex_ew, r, w, from, len)` tegner en stripe langs byggets lengste side med `texture_repeat`.
- Gravplassen: steingarden på tre sider og to stykker i sør med grind (åpning) i midten; gravene fra atlaset.
- Endene av stripene kuttes rett av (en voll slutter brått). Endestykker kan komme senere.

## Ikke nå
Lik, tomter og fremdriftsstolper, stabbur og fiskehjell beholder dagens tegning.
