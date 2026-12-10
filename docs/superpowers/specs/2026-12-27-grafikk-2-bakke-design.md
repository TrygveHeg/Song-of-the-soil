# Grafikk 2 – bakketeksturer i dalen (design)

*27. desember 2026 · ønske fra Trygve, design og valg av Claude*

## Hvorfor
Trygve: «Kan du lage assets for de ulike feltene i kartet, skogbunn, gress, fjell, vann osv. Så kartet blir mer
levende og ikke bare fargede firkanter.» Dalkartet er i dag én farge per rute (3 m) med skyggelegging.

## Mål
- Hver rute får en tekstur etter grunn og vegetasjon: eng, barskogbunn, løvskogbunn, berg, lynghei, myr, strand,
  grus/morene, bar jord, snø/is og vann.
- Overgangene mellom rutene er myke og ujevne (ikke rutenett), og terrengets skyggelegging beholdes.
- Vannet er mørkere jo dypere det er og beveger seg litt.

## Ikke-mål
- Trær, bygg og dyr (egne runder). Kontinentkartet (beholder fargene sine).
- Forekomster farges ikke lenger inn i terrenget (de er skjult til de er utforsket, M22).

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Sømløse teksturer fra Blender (4D-støy på en torus) + terrengshader som blander nabo-rutene** *(valgt)* | Lik stil og lys som folk og rammer; ingen ny C++; billig på GPU. |
| Bake ett stort bilde av hele dalen i C++ | 1000×1000 ruter × flere piksler per rute blir hundrevis av MB. |
| Fliser med kantvarianter (autotiles) | Mange bilder per overgang; 11 typer gir altfor mange kombinasjoner. |

## Valg
- `tools/blender/build_ground.py` lager 11 sømløse bilder på 256×256 piksler i `game/assets/ground/` (rekkefølgen
  er lagindeksen). Ett bilde dekker 4×4 ruter (12 m). Lys fra nordvest, som resten av grafikken.
- `game/shaders/terrain.gdshader` får dalens lag `ground`, `vegetation`, `tree_density` og `height_m` som teksturer.
  For hvert piksel blandes de fire nærmeste rutene med vekter som forskyves av støy (myke, ujevne kanter). Skog med
  lav tetthet blandes med eng. Skyggeleggingen regnes fra høyden i shaderen (samme lys som før). Store flater får
  litt lav-frekvent fargevariasjon så gjentakelsen ikke synes.
- Teksturene lastes som en `Texture2DArray` med mipmaps (glatt når man zoomer ut).
