# MakeHuman sources for the portrait (PORTRAIT.md 5.1, B2)

From github.com/makehumancommunity/makehuman (branch master), downloaded
2026-11-29. The assets (base mesh, targets) were explicitly released as
**CC0 1.0** in September 2020; see `LICENSE.ASSETS.md` and each file's header.
The MakeHuman program itself (AGPL) and the MPFB2 add-on (GPL) are not used:
these files are read by our own script (`tools/portrait/build_head.py`).

| File | From |
|---|---|
| `base.obj` | `makehuman/data/3dobjs/base.obj` (basemesh hm08) |
| `targets/caucasian-{male,female}-young.target`, `caucasian-male-{child,old}.target` | `makehuman/data/targets/macrodetails/` |
| `targets/head-scale-horiz-{incr,decr}.target`, `head-age-{incr,decr}.target` | `makehuman/data/targets/head/` |
| `targets/chin-width-{incr,decr}.target` | `makehuman/data/targets/chin/` |
| `targets/nose-scale-vert-{incr,decr}.target` | `makehuman/data/targets/nose/` |

**M58 fase 1 (2026-12-17):** `caucasian-{male,female}-baby`, `caucasian-female-{child,old}` from `macrodetails/`.

**Phase 1 (2026-11-29):** the targets every shape key of PORTRAIT.md 5.2 is
made of, fetched by `tools/portrait/fetch_makehuman.py` from the same place:
`head/`, `chin/`, `cheek/`, `nose/`, `mouth/`, `eyes/`, `eyebrows/`, `ears/`,
`neck/`, `torso/`, and the expression units of
`expression/units/caucasian/` (saved here with the prefix `expression-`).
Each file carries its own CC0 header; the list is `tools/portrait/makehuman.py`
`targets_needed()`.
