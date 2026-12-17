#!/bin/sh
# Rendrer all Blender-grafikk på nytt (grafikk 1): folk og vindusrammer/knapper.
# Bruk: sh tools/blender/render_all.sh [folk|ui|bakke|trær|tak|varer|åker|bygg|tittel|portrett]
# «tittel» (hovedmenyens bilde) tar ca. 15 min på CPU og kjøres bare når den nevnes.
BLENDER="${BLENDER:-E:/Program Files/Blender Foundation/Blender 5.2/blender.exe}"
cd "$(dirname "$0")/../.." || exit 1
what="${1:-alt}"
if [ "$what" = "alt" ] || [ "$what" = "folk" ]; then
  "$BLENDER" --background --python tools/blender/build_people.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "ui" ]; then
  "$BLENDER" --background --python tools/blender/build_ui.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "bakke" ]; then
  "$BLENDER" --background --python tools/blender/build_ground.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "trær" ]; then
  "$BLENDER" --background --python tools/blender/build_trees.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "tak" ]; then
  "$BLENDER" --background --python tools/blender/build_roofs.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "varer" ]; then
  "$BLENDER" --background --python tools/blender/build_items.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "åker" ]; then
  "$BLENDER" --background --python tools/blender/build_fields.py || exit 1
fi
if [ "$what" = "alt" ] || [ "$what" = "bygg" ]; then
  "$BLENDER" --background --python tools/blender/build_structures.py || exit 1
fi
echo "Ferdig. Kjør godot --headless --path game --import om bildene er nye."
if [ "$what" = "tittel" ]; then
  "$BLENDER" --background --python tools/blender/build_title.py || exit 1
fi
# «portrett» (M58): hodet med formnøkler, og hår, skjegg og klær, fra MakeHumans CC0-filer i art/portrait/
if [ "$what" = "portrett" ]; then
  "$BLENDER" --background --factory-startup --python-exit-code 1 --python tools/blender/portrait_head.py -- \
    --out game/portrait/models/head.glb || exit 1
  "$BLENDER" --background --factory-startup --python-exit-code 1 --python tools/blender/portrait_wear.py -- \
    --out game/portrait/models/wear || exit 1
fi
