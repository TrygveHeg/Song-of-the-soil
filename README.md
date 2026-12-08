# Song Of The Soil

En lett bybygger inspirert av *Songs of Syx*, i et oppdiktet nordisk landskap med fjorder,
fjellplatå, flatbygder og en værhard nordkyst. Hovedmotstanderen er naturen.

- **Motor:** Godot 4.5+ med C++ (GDExtension)
- **Design:** [`docs/designdokument.md`](docs/designdokument.md)
- **Arbeidsliste:** [`docs/PORTING.md`](docs/PORTING.md)
- **Kontekst for Claude Code:** [`CLAUDE.md`](CLAUDE.md)

## Kom i gang
```bash
git clone --recurse-submodules https://github.com/TrygveHeg/song-of-the-soil.git
cd song-of-the-soil

# Kjernen (C++17, CMake) – tester og kartgenerator på kommandolinjen
cmake -S core -B core/build -DCMAKE_BUILD_TYPE=Release
cmake --build core/build -j
./core/build/sots_tests
./core/build/sots_mapgen --seed 42 --out ut

# GDExtension (krever Python + SCons: pip install scons)
cd extension
scons platform=windows target=template_debug     # linux / macos tilsvarende
```
Åpne deretter `game/project.godot` i Godot og trykk F5. Kartet genereres ved oppstart; høyre
museknapp eller WASD panorerer, musehjulet zoomer.

## Struktur
| Mappe | Innhold |
|---|---|
| `core/` | All simulering og kartgenerering i ren C++, uten Godot |
| `extension/` | GDExtension (`SotsWorld`) og godot-cpp som submodul |
| `game/` | Godot-prosjektet |
| `prototype/` | Python-prototypen av kartgeneratoren (referanse) |
| `docs/` | Designdokument og arbeidsliste |
