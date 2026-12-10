# Grafikk 1 – folk og vindusrammer (design)

*26. desember 2026 · ønske fra Trygve, design og valg av Claude*

## Hvorfor
Trygve: «Kan du begynne på Blender-grafikken. Det jeg vil ha i første omgang er rammer for vinduer og knapper,
samt at mennesker kan få grafikk i stedet for fargede firkanter.» Folk er i dag fargede ruter, og alle vinduer og
knapper har Godots standardutseende, som bryter med den nordiske stemningen.

## Mål
- **Folk:** små figurer sett rett ovenfra, rendret i Blender med fast lys (designdokumentet: «Enkle modeller i
  Blender, rendret rett ovenfra til sprites med fast lys»). Man, kvinne, gutt, jente, gammel mann og gammel kone
  kjennes igjen på klær og hodeplagg (topplue, skaut, lyst hår, grått hår). Figurene snur seg i gåretningen
  (8 retninger), har gange (4 bilder), står stille når de venter, og har en arbeidsstilling.
- **Vinduer og knapper:** en felles stil – mørk treramme med smijernsbeslag i hjørnene rundt en mørk, litt
  gjennomsiktig flate; knapper som treplanker med fasede kanter (vanlig, mus over, trykket, av). Gjelder hele
  spillet (hovedmeny, kart, dal) gjennom et felles Godot-tema.

## Ikke-mål
- Bygg, trær, terreng og dyr (senere runder). Lyd.
- Animert arbeid per jobb (øks, ljå): én felles arbeidsstilling i første omgang.

## Tilnærminger
| Tilnærming | Vurdering |
|---|---|
| **Prosedyriske lavpolymodeller i Blender-skript, Cycles rett ovenfra, atlas + 9-delte rammer** *(valgt)* | Kan bygges om med ett skript, lik stil og lys, lett å legge til varianter. |
| MPFB-mennesker (som i RatSix) | Altfor detaljert for 30 piksler rett ovenfra; tungt å rendre. |
| Tegnede piksler for hånd / Kenney-assets | Bryter med arbeidsflyten i designdokumentet; Kenney har ikke nordisk bondestil. |

## Valg
- **Folkeatlas** `game/assets/people_atlas.png`: celler på 32×32 piksler. Kolonne = retning × 6 + bilde
  (bilde 0 står, 1–4 gange, 5 arbeid), 48 kolonner. Rad = type (0 mann, 1 kvinne, 2 gutt, 3 jente, 4 gammel mann,
  5 gammel kone). Retning 0 = øst, så med klokka på skjermen i steg på 45°. Lys fra nordvest, skygge mot sørøst.
- Barn er under 15 år, gamle over 60 år (som `work_age_min`/`work_age_max`). Barn skaleres i tillegg som før.
- Godot: `shaders/people.gdshader` velger celle fra `INSTANCE_CUSTOM` (MultiMesh med egendata). Retning fra
  forflytningen siden forrige bilde; gangbildet fra tilbakelagt strekning; arbeid veksler mellom bilde 5 og 0.
  Valgt person tegnes med gul glød.
- **UI-tema** `game/assets/ui/theme.tres` (satt som `gui/theme/custom`): `StyleBoxTexture` fra
  `game/assets/ui/panel.png` og `button_*.png` (9-delt). Teksten er lys pergamentfarge.
- Skript: `tools/blender/build_people.py`, `tools/blender/build_ui.py`, samlet i `tools/blender/render_all.sh`.
