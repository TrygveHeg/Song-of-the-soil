# Arbeidsliste (teknisk)

Det som gjenstår av tekniske oppgaver og småideer fra milepælene. Spilldesign og milepæler står i
`designdokument.md` (fasiten); funn fra spilling i `TODO.md` og `BUGS.md`. Ryddet 15. desember 2026:
alt som er gjort, er tatt ut (milepælene M0–M42 er ferdige, se CLAUDE.md under «Status»).

Referanse for kartformlene: `prototype/mapgen.py`.

## Gjenstår

### Kart og dal
1. [x] **Generering i bakgrunnen med ventevindu.** *(Gjort: `scripts/bg_task.gd` kjører arbeidet i en tråd og viser
       «Lager dalkart … 1,2 s»; forhåndsvisningen i hovedmenyen, klikk på kartet, kantknappene og lasting fra
       pausemenyen bruker den. Bygda går videre mens en nabodal lages.)* Gjenstår: lasting fra hovedmenyen og lagringer
       fra et annet kart lager fortsatt kart og dal i hovedtråden; ekte prosent ville kreve fremdrift fra core.
2. [x] **Grunnformer og spesialformer fra JSON.** *(Gjort: `game/data/shapes.json` leses av extension første gang et kart
   lages; feil i fila gir en advarsel og de innebygde formene. Spesialformene har virkning etter navnet, så der kan bare
   sannsynligheten justeres.)*
3. [x] **Fargeskalaer på overleggene.** *(Gjort: `shaders/overlay.gdshader` slår gråtonen opp i en fargeskala
   (mengde, høyde, temperatur, vann, grønn, fare, helning, ja/nei) eller én farge per kode; ressurslagene skyggelegger
   ukjent land i samme shader. Fargene står i `scripts/overlay_style.gd`.)*
4. [x] **Tegnforklaring.** *(Gjort: under overleggsvalget vises en fargestripe med lav/høy verdi, eller fargeruter med
   navn for biomer, regioner og bergarter på kartet og grunntyper og vegetasjon i dalen – alle fem er nye eller
   fargelagte overlegg.)*
5. [x] **Spillbarhetskontroll for dalen.** *(Gjort: `check_valley(v)` teller dyrkbar jord, skog og stein innen 600 m og
   vann innen 1,2 km fra midten. Testen lager dalene for alle startstedene til seed 42, 7 og 1234: før var 7 av 24 uten
   vann; nå krever startstedene vann høyst to kontinentruter unna, og alle 24 består. Dalens infopanel viser
   «Rundt midten: jord, skog og vann» eller hva som mangler, før bosetting.)*
6. [x] **Striper i liene og strandsonen.** *(Gjort: grunntype, jorddybde og fruktbarhet bruker helningen jevnet over
   5 × 5 ruter, så smale bekkefar ikke lenger gir tynne striper av bart berg; de to nærmeste rutene mot havet er strand
   (slakt) eller svaberg (bratt). Dalene endres, så eldre bygder legges om ved lasting (`rebase_valley`).)*
7. [x] **Utzoomet trelag.** *(Gjort: `objects.gdshader` tar snittet av opptil 5 × 5 ruter under hver skjermpiksel når
   `detail` = 0, så skogen får en jevn tone og flimrer ikke ved panorering.)*

### Folk og veier
8. [x] **Glattere bevegelse på 1×.** *(Gjort: `valley_view.smooth_positions` tegner folk og det de bærer mellom forrige
   og siste tick etter `_acc`; bare når klokka gikk ett tick, og ikke over hopp på mer enn 2 ruter.)*
9. [x] **Rundere stier.** *(Gjort i tegningen: `valley_view.round_corners` lar figuren gli etter posisjonen med fast
   etterslep (≈ 0,4 rute), så knekkene i 8-retningsstiene rundes av. Simuleringen er uendret; ekte stiglatting i
   kjernen kan komme om det trengs.)*
10. [x] **Ytelse med mange folk.** *(Målt: `test_crowd_performance` med 300 nybyggere, fire hogster og seks hus gir
    0,075 ms snitt og 0,7 ms verst per tick – langt under 4 ms. HPA* trengs ikke nå; testen krever under 2 ms i snitt.)*

### Bygg
11. [x] **Flytte bygg.** *(Avgjort: ikke egen flytting, som i Songs of Syx – riv (halve materialene tilbake) og bygg på nytt.)*
12. [x] **Steinbrudd tømmes ikke.** *(Avgjort: beholdes slik, som i Songs of Syx der brudd og gruver ikke går tomme.)*

### Folk og familier
13. [x] **Innavlsrisiko.** *(Gjort: søskenbarn kan gifte seg og innavlen følger av genene (M32); nærmere slekt, nå også
    onkel/tante og nevø/niese, gifter seg ikke – `sots::close_kin` i people.cpp.)*
14. [x] **Like fornavn i en husstand.** *(Gjort: `unique_names` gir den siste av to like neste navn i lista, uten nye
    trekk, for grunnleggere og nykommere.)*

### Lagring
15. [x] **Lagringer med navn.** *(Gjort: navnefelt i pausemenyen (tomt = dato og tid, samme navn skriver over) og «Slett»
    i lasteslista. Testskript lagrer alltid i `user://test_saves/` (`SaveGame.dir()`/`real_path`).)*
15b. [x] **Kontinentkartets visning huskes.** *(Gjort: kamera, zoom og overlegg per kart i `user://kartvisning.cfg`.)*

### Balanse (etter mer spilling)
16. [ ] Flere daler og regioner (Vestlandet, Østlandet, Nord-Norge) bør spilles gjennom.
17. [x] **Ost som matkilde.** *(Gjort: `cheese_per_cow_day` 0,25 → 0,12. 50 folk spiser ≈ 2 mat om dagen; før ga de fire
    startkyrne halvparten av maten og seks kyr tre firedeler, nå ≈ en firedel og en tredjedel. En åker på 8 × 8 gir
    ≈ 500 korn i året og er igjen hovedkilden.)*
18. [ ] Priser og verdier i handelen (glass, ovn, slåmaskin, hester) og røykstraffen uten ovn (M42).
    *Regnet over (des. 2026): korn selges for 0,4–0,7 daler; et 4 × 4-hus trenger 6 glass (≈ 38 daler) og en ovn
    (≈ 64 daler i starten, 44 ved best forhold), altså ≈ 250 solgte korn per hus – omtrent en halv åkers årsavling.
    Seks hus blir et mål over flere år, mens røyken gir −4 i humør hver vinter. Beholdes til det er spilt.*
19. [x] **Beite over flere år.** *(Avgjort: avbeitingen nullstilles hvert år, som før – ingen langsiktig slitasje, som i Songs of Syx.)*

## Kjente forskjeller fra prototypen
- RNG: PCG32 i stedet for numpy. Kartene får samme karakter, men ikke samme utseende for samme seed.
- `ocean_mask` bruker 4-naboskap (som `scipy.ndimage.label` sin standard).
- `percentile` bruker lineær interpolasjon som numpy.

## Merk
- Endres dalgeneratoren, passer ikke lagrede trær og veier lenger med dalen. Lasting oppdager det og legger
  dem på nytt (`rebase_valley`); felte trær kommer da tilbake.
