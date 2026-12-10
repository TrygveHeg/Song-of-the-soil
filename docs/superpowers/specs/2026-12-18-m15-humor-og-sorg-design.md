# M15 – Humør og sorg (design)

*18. desember 2026. Valgt av Claude etter M14 på oppfordring fra Trygve om å fortsette. Kapittelet «Nybyggere» i
`docs/designdokument.md` (v0.23) sier at egenskapene påvirker humør, og at dødsfall i nær familie påvirker humøret;
ingen av delene finnes i dag. Milepæl 16. Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de er
merket *(Claudes valg)*.*

## Hensikt
Nybyggerne har navn, familie og egenskaper, men det merkes ikke på hverdagen at noen mister et barn, fryser hver
vinter eller bare spiser korn. I SoS er lykke det som binder behovene sammen: den bestemmer om folk arbeider godt.
M15 gir hver person et humør som følger hvordan de har det, og sorg når nær familie dør. Godt humør gir raskere
arbeid, dårlig humør tregere, og spilleren kan lese hvorfor i personpanelet («lesbart kaos»).

## Mål
1. **Humør** (0–1) per levende person, start 0,6. Én gang per dag beveger det seg mot et **mål** med
   `mood_rate` (0,1 per dag).
2. **Målet** = 0,6 + bidrag:
   - **Hus**: husholdningen har et ferdig hus: +0,1; ellers −0,1.
   - **Sult**: sult ≥ 0,8: −0,2 (avklaring 7).
   - **Kulde**: varme < `warm_up_at` (0,5): −0,2.
   - **Variert kost** (som i SoS): antall matvarer (korn, ost, fisk) som finnes i bygda (`goods_in_world > 0`):
     to: +0,05, tre: +0,1.
   - **Sorg**: −sorg.
   - Klemt til 0–1.
3. **Sorg** (0–1): når en person dør, får levende nær familie sorg: partner +0,5, foreldre (barnet døde) +0,5,
   barn (en forelder døde) +0,3, søsken (felles mor eller far) +0,2; sorgen klemmes til 1 og avtar med
   `grief_decay` (0,01) per dag. Personen husker hvem sorgen sist gjaldt (`grief_for`).
4. **Arbeid**: humør ≥ `mood_happy` (0,8): hver 5. tick i arbeid teller dobbelt (+20 %); humør < `mood_sad` (0,3):
   hver 4. tick i arbeid teller ikke (−25 %). Gjelder alt arbeid med tidsur og bygging, ikke å varme seg.
   Fast mønster `(tick + id) % n` som «flink med hendene», så det er deterministisk.
5. Godot: personpanelet viser «Humør: 72 % (godt)» og grunnene («i sorg etter Olav», «uten hus», «sulten»,
   «fryser», «variert kost»); «Bygda» viser snitt og antall i sorg.

## Ikke-mål
- Utflytting ved dårlig humør (parkert i designdokumentet).
- Sykdom, alkohol, fester, religion, egne humørbygg.
- Egenskaper som endrer humøret (trassig osv.) – kan komme senere.

## Anti-mål
- **Gamle daler endres mye**: humøret endrer bare arbeidstempoet; uten sorg og med hus og én matvare er målet 0,7
  (nøytralt), så de fleste eksisterende tester endrer seg ikke.
- **Ulik simulering etter lasting**: humør, sorg og `grief_for` lagres og hashes; lagringsformat versjon 9.
- **Ingen ny tilfeldighet**.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hva humøret gjør | **Arbeidstempo** (±20–25 %) med fast tick-mønster. *(Claudes valg)* | Utflytting: krever at personer forlater simuleringen (regnskap, hus, slekt); parkert. Fødsler: for indirekte. |
| Hvordan humøret endres | **Mål + glidende tilnærming** (0,1 per dag): lett å forklare og lese. *(Claudes valg)* | Hendelsesbaserte poeng (SoS-lignende liste): mer UI og balanse for lite. |
| Hvor feltene ligger | **I `Needs`** (`mood`, `grief`, `grief_for`), som lagres per person allerede. *(Claudes valg)* | Eget array: mer lagringskode for samme sak. |

## Detaljer
- `Needs { hunger, warmth, health, mood = 0.6, grief = 0, grief_for = -1 }`.
- `mood_day()` i `new_day` (etter `old_age_day`): sorg avtar, så humøret beveger seg mot målet. Barn har humør
  (de sørger også), men det påvirker bare arbeid for dem som arbeider.
- `kill(id)`: etter at personen er død, gis sorg til levende nær familie som over.
- `mood_target(id)` og `mood_reasons(id)` (liste med kodeord) er offentlige for Godot og tester.
- Arbeid: i `step` for `Working` (ikke `WarmUp`): trist og `(tick + id) % 4 == 0` → hopp over denne ticken; glad og
  `(tick + id) % 5 == 0` → ett ekstra steg (bygging: ett ekstra `build_tick` om jobben fortsatt er bygging;
  ellers ett ekstra nedtelling).
- `Overview::mood_avg` (snitt for levende), `Overview::grieving` (sorg > 0,05).

## Lagring
- `kSaveVersion = 9`; `Needs` får tre felt.

## Godot
- Extension: `get_person` har `mood`, `grief`, `grief_for` (navn); `get_mood_reasons(id)` gir grunnene (tekster på
  norsk) og kalles bare for personpanelet (avklaring 9, rettet etter sluttgjennomgangen);
  `get_overview()` har `mood_avg`, `grieving`.
- Personpanel: «Humør: 72 % (godt)» – godt ≥ 80 %, trist < 30 %, ellers «nøytralt» – og en linje med grunnene.
- «Bygda»: «Humør: 68 % i snitt, 2 i sorg».

## Testing
- Kjerne: humøret går mot 0,7 med hus og mat; uten hus mot 0,5; variert kost gir mer; sorg ved partnerens død
  (0,5) og avtar; søsken og foreldre får sorg; døde får ikke; trist arbeider bruker 4/3 av tiden og glad 5/6
  (målt på et tidsur-arbeid); lagring rundt (versjon 8 avvises).
- Godot: røyktest (felt i person og oversikt), flyttest (personpanelet viser humør, «Bygda» viser humør).

## Avklaringer etter byggersjekk
1. **Lineært steg**: `mood += clamp(mål − mood, −mood_rate, mood_rate)`, så humøret når målet.
2. **Hundredeler**: målet regnes i hele hundredeler, og humøret rundes til hundredeler etter hvert steg. Glad:
   humør ≥ 0,80; trist: humør < 0,30 (0,30 er nøytralt), sammenlignet med en margin på 0,005.
3. **Spising og varme** får ikke humørtempo: kroken gjelder `Build` og tidsur-jobber unntatt `Eat` og `WarmUp`.
4. **Egne mønstre**: trist hopper over når `(tick + id + 2) % 4 == 0`, glad tar et ekstra steg når
   `(tick + id + 1) % 5 == 0`, så «flink med hendene» (`(tick + id) % 4`) ikke kanselleres.
5. **Aldri dobbelt avslutning**: tidsur-jobb trekker 2 fra `ticks_left` og kaller `finish_work` én gang; bygging
   kaller `build_tick` en gang til bare om personen fortsatt arbeider med `Build`.
6. **Nær familie**: foreldre-id må være ≥ 0 (grunnleggerne har ingen kjente foreldre og er ikke søsken); døde
   får ikke sorg; har en slektning flere roller, gjelder den største andelen (ikke summen). `grief_for` = siste
   dødsfall. Barn født etter dødsfallet får ingen sorg.
7. **Gamle tester kan flytte seg**: grunnleggerne er husløse (mål 0,5), og husløse fryser om vinteren (mål 0,3 →
   nøytralt, med sult trist). Sult teller først fra 0,8 (ikke `eat_at`), så en vanlig tur for å spise ikke trekker.
   Planen kjører alle tester og løsner bare tall der humøret er årsaken (føres som avgjørelser).
8. Matvarene telles én gang per dag (`goods_in_world` for korn, ost, fisk – også stakker og det som bæres).
9. **Ytelse**: `mood_day` lager en tabell husholdning → har hus én gang per dag. Godot bygger grunntekstene bare
   for personpanelet.
10. **Tester** setter humøret med `debug_set_needs` og `mood_rate = 0`, så det holder seg.
11. Hash dekker `Needs` med `sizeof` (nye felt kommer med); lagring versjon 9 med feltene i `put_list`/`get_list`.
