# M19 – Vern mot farer: flomvoll og skredvoll (design)

*22. desember 2026. Valgt av Claude som neste steg etter M18 («fortsett i henhold til planen»; anbefalt i
oppsummeringen av M18). Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de er merket
*(Claudes valg)*.*

## Hensikt
M17 ga dalen flom- og rasfare, men spilleren kan bare unngå farene. Gode elvesletter og fjellfoten er ofte de beste
stedene å bygge. Folk har alltid bygd voller mot elva og ledevoller mot skred. M19 gir spilleren et dyrt, men synlig
svar: et vern som senker faren rundt seg.

## Mål
1. To nye byggtyper av stein (ingen tømmer, så de forfaller ikke):
   - **Flomvoll**: 1×4 (1–2 × 2–12), 4 stein og 120 arbeid (skalert med arealet), 2 arbeidsplasser. Verner mot
     flom innen 6 ruter.
   - **Skredvoll**: 1×4 (1–2 × 2–10), 6 stein og 200 arbeid, 2 arbeidsplasser. Verner mot skred innen 8 ruter.
2. **Plassering**: vanlige regler, og fotavtrykket må ha faren vollen verner mot (største fare > 0,05), ellers
   «ingen flomfare her» / «ingen rasfare her».
3. **Virkning**: en rute innen rekkevidden (Chebyshev-avstand fra fotavtrykket) til en ferdig voll av riktig slag
   har bare `guard_factor` (0,25) av faren. Det gjelder flommen (terskelen sammenlignes med den vernede faren, så en
   stor flom kan gå over vollen), skredet (bygg og folk), `hazard_at` (forhåndsvisning, byggpanel, «Bygda») og
   tellingen av bygg i fareområder.
4. Vollene tar ikke skade av faren de verner mot. Flomvoll har ikke tømmer og skades derfor ikke av flom; skredvoll
   tas ikke av skred.
5. Byggpanelet viser «Vernet av flomvoll/skredvoll» for bygg som står i vernet område.

## Ikke-mål
- Retning (en skredvoll verner i alle retninger, ikke bare nedover); vernskog; vollar som brister.
- Endring av overleggene «Flomfare»/«Rasfare» (de viser dalens naturlige fare).

## Anti-mål
- **Gamle daler og tester endres**: nye typer legges sist i lista; uten voller er alt som før.
- **Lagring**: vollene er vanlige bygg; ingen ny tilstand. Antall byggtyper endres, så gamle lagringer avvises som
  før («byggtypene er endret»).

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan vernet virker | **Faren ganges med 0,25 innen rekkevidden.** Det er lett å vise og lese, og en stor flom kan fortsatt gå over. *(Claudes valg)* | Faren til 0: for sterkt og uten spenning. Fysisk vannspredning med vollen som barriere: mye kode for lite. |
| Hva vollen koster | **Bare stein og arbeid.** Det gir steinbruddet en ny bruk, og vollen forfaller ikke. *(Claudes valg)* | Tømmer: råtner etter M11, og vern som råtner er forvirrende. |

## Detaljer
- `BuildingType::guard` (0 ingen, 1 flom, 2 ras) og `guard_reach`; JSON `"guard": "flom"/"ras"`, `"guard_reach"`.
- `Settlement::guarded(x, y, kind)`, `risk_at(x, y, kind)` (dalens fare × 0,25 om vernet), `guard_ok`;
  `SettlementParams::guard_factor = 0.25`.
- `can_place` krever `guard_ok`; `get_place_reason` forklarer.
- Extension: typene har `guard` og `guard_reach`; byggene har `guarded_flood` og `guarded_avalanche`.

## Godot
- Vollene tegnes som en grå steinrygg; forhåndsvisningen viser vernområdet som et rektangel.

## Testing
- Kjerne: typene og plassering (ikke uten fare); en ferdig flomvoll gjør at et hus ved siden av ikke skades av en
  middels flom, men skades av en flom med styrke 1 (0,9 · 0,25 = 0,225 ≥ 0); hus utenfor rekkevidden skades som før;
  skredvoll verner folk og bygg (med treffsjanse 1 dør de uten vern, med vern er sjansen 0,25); `hazard_at` viser
  den vernede faren; vollen tar ikke skade.
- Godot: røyktest (typene finnes), flyttest (teksten «Vernet av …»).
