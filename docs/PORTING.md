# Arbeidsliste: M0 og M1

Referanse for alle formler: `prototype/mapgen.py`. Funksjons- og trinnavn under viser til den.

## M0 – Oppsett ✅
- [x] Repo-struktur: `core/`, `extension/`, `game/`, `prototype/`, `docs/`
- [x] godot-cpp som submodul (gren 4.5)
- [x] `core` som eget C++17-bibliotek med CMake, tester og kommandolinjeverktøy
- [x] GDExtension `SotsWorld` og SConstruct som bygger til `game/bin/`
- [x] Godot-prosjekt med kartvisning (panorering, zoom, seed, grunnform, øygruppe, overlegg)
- [ ] **Første kjøring på Trygves maskin:** bygg extension for Windows/Linux og åpne prosjektet
      i Godot. Sjekk at kartet vises. (Sti i `sots.gdextension` må matche filnavnet scons lager.)

## M1 – Kontinentgenerator i C++

### Portert (core/src/world.cpp)
- [x] Støy (Perlin, fBm, ridged), PCG32
- [x] Trinn 1: grunnformer (PCHIP-kurver, kapsler), kontinentmaske, fjellplatå/alpint,
      øygruppe (`lofoten_chain`), skjærgård, normalisering, riksgrense
- [x] Trinn 2: klima (`climate`)
- [x] Trinn 3: erosjon (istid + elver), fjordtrinn, platåvann, høyfjellsvidde, store innsjøer
- [x] Trinn 4: hav, priority-flood, innsjøer (åpning + minstestørrelse), D8, vannføring, elver,
      helning, havdybde
- [x] Trinn 5: sesong (`season_stats`), snø

### Gjenstår å portere (i denne rekkefølgen)
1. [ ] **Jordsmonn** (trinn 6 i mapgen.py): `flat`, `river_str`, `alluvium`, marin grense/leire,
       `soil_depth`, myr (`bog`), `fertility`, `bare_rock`
2. [ ] **Vegetasjon** (trinn 7): biomkoder 0–10 (`BIOME_COL`/`BIOME_NAMES`), `forest_density`.
       Oppdater `render_terrain` til å bruke biomene i stedet for den forenklede soneinndelingen.
3. [ ] **Geologi** (trinn 8): bergartsprovinser (Voronoi med vridning), malm/stein-lag
       (`ore`-ordboka), `blobs()`-hjelperen, kalkbonus på fruktbarhet
4. [ ] **Fiske, vilt, vannkraft** (trinn 9): `make_fish` (kystfiske, fjordfiske, fiskebanker og
       skrei som lister med posisjon/radius/kvalitet/sesong, laks), rein, elg, `hydro`, torv
5. [ ] **Regioner og startsteder** (trinn 10): `drains_west` → regioner, Nordkyst-grense,
       medianfilter (9×9), kystfiks for Flatbygdene, nabolandet (4), øygruppen til Nordkysten,
       `farmable`, startstedsscore og utvalg (2 per region + 2 beste)
6. [ ] **Statistikk** som i `stats_seed*.json` (`get_stats()` i SotsWorld som Dictionary)
7. [ ] Eksponer nye lag i `SotsWorld` (`float_layer`/`bool_layer` + `kFloatLayers`), og legg
       dem til `OVERLAYS` i `map_view.gd`. Fiskebanker/skrei/startsteder som markører i kartet.
8. [ ] Generering i bakgrunnstråd med fremdriftsvisning (designkrav)
9. [ ] Grunnformer og spesialformasjoner fra JSON (`game/data/shapes.json`), sendt inn via
       `generate(..., {"shapes": ...})` eller lest av extension
10. [ ] Tester: deterministisk regionfordeling, Flatbygdene har 0 kystruter, minst to
        startsteder per region, alle startsteder innenfor riksgrensen

### Kjente forskjeller fra prototypen
- RNG: PCG32 i stedet for numpy. Kartene får samme karakter, men ikke samme utseende for samme seed.
- `ocean_mask` bruker 4-naboskap (som `scipy.ndimage.label` sin standard).
- `percentile` bruker lineær interpolasjon som numpy.

## Etter M1
M2 – dalkart: detaljert kart for én kontinentrute (se designdokumentet). Lag gjerne en
Python-skisse først hvis formen er usikker, eller eksperimenter direkte i C++ med `sots_mapgen`.
