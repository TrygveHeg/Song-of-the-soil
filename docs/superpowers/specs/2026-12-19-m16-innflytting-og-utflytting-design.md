# M16 – Innflytting og utflytting (design)

*19. desember 2026. Valgt av Claude etter M15 på oppfordring fra Trygve om å fortsette. «Utflytting» sto på
parkert-lista (v0.23) og venter på humøret fra M15; MVP-ens tapsvilkår sier allerede «alle nybyggerne dør eller
flytter». Uklare valg tar Claude selv med Songs of Syx (SoS) som rettesnor; de er merket *(Claudes valg)*.*

## Hensikt
I dag vokser bygda bare ved fødsler, og humøret fra M15 endrer bare arbeidstempoet. I SoS er lykken det som
avgjør om folk kommer til eller drar: en god by trekker innvandrere, en dårlig by blir forlatt. M16 gir humøret
en virkning på folketallet: misfornøyde husholdninger flytter, og en bygd med ledige hus, mat og godt humør får
nye folk. Spilleren ser hvorfor i personpanelet og i «Bygda» (lesbart kaos).

## Mål
1. **Utflytting.** Én gang per dag regnes snitthumøret (hundredeler) for de levende i hver husholdning. Er det
   under `leave_mood` (30), øker husholdningens `unhappy_days` med én; ellers nullstilles den. Når
   `unhappy_days` når `leave_days` (30), flytter hele husholdningen fra bygda.
2. **Den som flytter**, forsvinner fra simuleringen som ved død (jobb, last og arbeidsplass slippes, det som bæres
   og ikke er tømmer, tas med = tapt), men med årsak `MovedAway`: ingen sorg, teller ikke som dødsfall, og står i
   slektstreet som «flyttet». Huset blir ledig og går til en husløs husholdning som før.
3. **Innflytting.** Én gang per dag, utenom vinteren (dag < 210), når bygda har folk, et ledig ferdig hus
   (bolig uten husholdning), snitthumør ≥ `arrive_mood` (0,65) og mat (korn + ost + fisk) til minst
   `arrive_food_days` (20) dager: med sjanse `arrive_per_day` (0,05) kommer en ny husholdning og flytter inn i det
   ledige huset med lavest id. Høyst én per dag.
4. **Nykommerne**: et par (65 %) med 0–3 barn, ellers en enslig voksen 18–35 år. Kvinnen er 18–40, mannen
   kvinnens alder −3…+8 (18–50); barna 0–min(14, mor − 18) år, med foreldrene som mor og far. Tilfeldige navn,
   patronym og genom som grunnleggerne. Sult tilfeldig opp til `start_hunger_max`, humør 0,6. De dukker opp ved
   opphavet (som grunnleggerne) og går hjem selv.
5. **Hendelser**: `Emigrated` (a = eldste voksne, b = antall) – «Olav Hansson og husstanden (4) flyttet fra
   bygda»; `Immigrated` (a = eldste voksne, b = antall) – «Kari Olsdotter og husstanden (3) flyttet til bygda».
6. **Oversikt**: `moved_in_year`, `moved_out_year` (personer, nullstilles dag 0) og `unhappy_households`
   (husholdninger med `unhappy_days` > 0).

## Ikke-mål
- Enkeltpersoner som flytter (ungdom som drar), utvandring til Amerika, handel med nabobygder.
- Innflyttere uten hus (de kommer bare til et ledig hus).
- Kyr, varer eller verktøy som følger med innflytterne.

## Anti-mål
- **Ulik simulering etter lasting**: `unhappy_days`, flyttegeneratoren og årstellerne lagres og hashes;
  lagringsformat versjon 10.
- **Flytting endrer annen tilfeldighet**: flyttingen har egen generator (`migrate_rng_`, egen sekvens), og den
  trekkes bare når vilkårene for innflytting holder. Utflytting trekker ingenting.
- **Gamle daler blir annerledes uten grunn**: trist (under 30 %) krever to ting som går galt samtidig (for
  eksempel husløs og sulten), så vanlige tester treffes ikke. Tester som får ledige hus og godt humør, kan få
  innflyttere; de løsnes bare der flyttingen er årsaken.

## Tilnærminger (avgjort)

| Spørsmål | Valgt | Vurdert og valgt bort |
|---|---|---|
| Hvordan en utflytter forsvinner | **Som død med årsak `MovedAway`** (`dead = true` betyr «ikke lenger i bygda»): all eksisterende kode som hopper over døde, gjelder da også utflyttere. *(Claudes valg)* | Eget flagg `gone`: må inn i hundre steder som sjekker `dead`. Gå ut av kartet: veisøk mot kanten kan mislykkes og gir mye ny tilstand for lite. |
| Hvem som flytter | **Hele husholdningen** etter en periode med trist snitt. *(Claudes valg; SoS lar enkeltpersoner dra, men her er familien enheten for hus og slekt)* | Enkeltpersoner: deler familier, og barn kan bli igjen alene. |
| Hva som trekker folk | **Ledig hus + godt humør + mat**, med sjanse per dag. *(Claudes valg, som SoS: plass, lykke og mat)* | Fast årlig innflytting: lite lesbart, ingen kobling til hvordan bygda har det. |

## Detaljer
- `Household::unhappy_days` (int, start 0).
- `Settlement::migrate_day()` i `new_day` etter `mood_day`: først utflytting i husholdnings-id-rekkefølge, så
  innflytting.
- `leave(id)` deler kode med `kill` (`remove_person`): slipper jobb, last, arbeidsplass og agent; `kill` legger
  til hendelse, dødstall og sorg.
- `generate_newcomers(data, now, rng)` i `people.cpp` gir personene med indekser innenfor gruppa (mor, far,
  partner, barn); `Settlement::immigrate(house)` flytter dem til ekte id-er og lager husholdningen.
- `DeathCause::MovedAway = 5`.
- Parametre: `leave_mood = 0.3`, `leave_days = 30`, `arrive_mood = 0.65`, `arrive_food_days = 20`,
  `arrive_per_day = 0.05`, `arrive_last_day = 209`.

## Godot
- Extension: personen har `moved` (bool) og `unhappy_days` (husholdningens); årsaken «flyttet»; slektstreet har
  `moved`; oversikten har `moved_in_year`, `moved_out_year`, `unhappy_households`; hendelsestekster.
- Personpanel: utflyttede vises som «Flyttet fra bygda» (ikke «Død av …»); levende i en misfornøyd husholdning får
  «Husstanden er misfornøyd: flytter om N dager».
- Slektstre: «(flyttet)» i stedet for «†».
- «Bygda»: «I år: x fødsler, y dødsfall, z innflyttet, w utflyttet» og «Misfornøyde husstander: n».

## Testing
- Kjerne: en husholdning med humør 0,2 (låst, `mood_rate = 0`) flytter etter 30 dager og ikke før; humør 0,5
  nullstiller tellingen; utflyttere er `dead` med `MovedAway`, ingen sorg, ikke i `deaths_year`, huset blir ledig;
  innflytting skjer med ledig hus og godt humør, ikke uten ledig hus, ikke om vinteren og ikke uten mat;
  nykommerne har riktig slekt og bor i huset; regnskapet (`books_ok`) holder; lagring rundt (versjon 9 avvises).
- Godot: røyktest (felt i oversikten), flyttest (panelet viser flyttefeltene).
