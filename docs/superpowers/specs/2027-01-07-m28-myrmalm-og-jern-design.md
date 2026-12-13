# M28 – Myrmalm og jern (design)

*7. januar 2027. Valgt av Claude: forekomstene som utforskeren finner (M22), har ennå ingen nytte. Myrmalm er den
forekomsten som passer bygda best, og jern gir et SoS-aktig verktøysystem: varer som gjør arbeidet raskere og slites.*

## Hensikt
- Gi utforskeren og forekomstene en nytte: en funnet myrmalmforekomst gir mye mer malm enn vanlig myr.
- Ny vareskjede: myr → myrmalm → blesterovn → jern → verktøy som gjør alt arbeid 25 % raskere.
- Ikke-mål: kobber, kleberstein, skifer og kalk (står på parkert-lista), smie og enkeltredskaper, trekull og ved i ovnen.

## Spillregler
- **Varer:** `myrmalm` (vekt 3, bør 2) og `jern` (vekt 2, bør 3). Lagres på lager.
- **Malmgrop** (2×2, 4 tømmer, arbeid 150, 3 arbeidsplasser): et brudd som graver myrmalm. Rikhet = snittet over tomta av
  - 0,25 på myrruter (myrmalm finnes i de fleste myrer), og
  - forekomstens rikhet der en *utforsket* myrmalmforekomst ligger (den høyeste av de to).
  Plasseres der snittet er minst 0,15. Én myrmalm tar 60 / rikhet arbeids-tick (som steinbruddet). Stakken tar 20.
- **Blesterovn** (2×2, 2 tømmer + 6 stein, arbeid 200, 2 arbeidsplasser): et vasshjulsbygg uten vasshjul – står hvor som
  helst, går om vinteren. Arbeiderne henter myrmalm fra lageret; 2 myrmalm blir 1 jern på 200 tick. Stakken tar 20 jern.
- **Verktøy:** Når det finnes jern på lager, har bygda jernverktøy: alt arbeid (bygging, hogst, bryting, åker, fiske,
  maling …, men ikke å spise eller varme seg) går 25 % raskere (hver 4. tick teller dobbelt, eget mønster ved siden av humøret).
  Verktøyet slites: hver voksen bruker 0,004 jern per dag (ca. 0,2 jern om dagen for 50 voksne); brøkdelene samles opp,
  og hele jern tas fra lageret. Hendelser når bygda får jernverktøy og når jernet tar slutt.

## Kode (core)
- `Good::Ore`, `Good::Iron` (`kGoodCount` 12).
- `BuildingType::quarry_good` (Stone; Ore for malmgropa) og `mill_water` (true; false for blesterovnen).
  Steinbruddslogikken bruker `quarry_good` overalt (stakken `stone_stack` holder varen). `quarry_stone` → rikhet etter
  typens vare (`ore_at(x, y)`); `quarry_ok` bruker `ore_min` for malm.
- `mill_stopped(b)` = vinter og vasshjul; ovnen får full kraft (`mill_power_ref`) og trenger ingen bekk.
- `tools_on_`, `tool_wear_acc_` (lagres, hashes), `tools_day` i `new_day`. Arbeidskroken i `step` får `tool_extra`.
- Lagringsformat 19 (18 lastes med 10 varer og uten verktøy).

## Grensesnitt
- Byggemenyen «Råvarer»: malmgrop og blesterovn. Panelene viser rikhet / malm inne og jern i stakken.
- Ressurslinja og «Bygda»: myrmalm, jern, «Jernverktøy: ja (25 % raskere arbeid), slites 0,2 jern om dagen» eller «nei».
- Grafikk: myrmalm (rustbrune klumper) og jern (barrer) i varebildet; malmgropa tegnes som steinbruddet i rustbrunt,
  blesterovnen som et lite hus med en rund ovn og røyk når den går.
