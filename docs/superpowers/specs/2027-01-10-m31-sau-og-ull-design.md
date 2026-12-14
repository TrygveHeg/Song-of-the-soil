# M31 – Sau og ull (design)

*10. januar 2027. Valgt av Claude etter at Trygve spurte etter sau, hest og høns («fortsett»).*

## Hvorfor
Kua er det eneste husdyret. Sauen er billig, tåler lite fôr og gir ull – et nytt råstoff til klær ved siden av lin
(M30), så bygder uten god åkerjord også kan kle seg mot kulda.

## Mål
- Byggtypen **sauefjøs** (nr. 26): et fjøs for sauer. Plass til 12 sauer (4×3, skalert med arealet), 40 høy.
- **Sauer kjøpes** for 20 korn (knappen «Kjøp sau» i panelet, samme regler som kua: plass, korn, ikke om vinteren).
- **Vinterfôr:** en sau eter en femdel av ei ku (0,1 høy per dag). Sulter de, dør de som kyr.
- **Lamming** første sommerdag: 4 lam per 5 mette søyer, så langt det er plass (sauene blir aldri løse).
- **Klipping** dag 70: 2 ull per mett sau i stakken (inntil stakkplassen). Ulla bæres til lager.
- **Vevstua** tar også ull: 3 ull blir 1 klær, som lin. Hun henter lin når det finnes, ellers ull
  (byggtypen har `mill_in2`; bygget husker hva det har inne i `mill_in_good`).
- Varen **ull** (`Good::Wool`, «ull»).

## Ikke-mål
- Ikke slakt og kjøtt fra sau, ikke beite på slåtteng eller seter (sauene går i utmarka). Ikke hest eller høns
  (egne milepæler).

## Tilnærminger
1. **Sauefjøset er et fjøs med `sheep`-flagg (valgt).** Gjenbruker høyhenting, sult, kjøp, hendelser og panelet;
   sauene holdes utenfor kyrnes innflytting, buføring, beite og melk.
2. Egne agenter for sauene – for dyrt og bryter med at kyr er tall per fjøs.
3. Egen dyrebygning med egen kode – mye dobbeltarbeid.

## Det jeg bestemte
- Tallene over er mine valg og justeres etter spilling.
- Hendelsene for kalv, ku død og kjøp av ku gjenbrukes; teksten sier «lam» og «sau» når bygget er et sauefjøs.
- Lagringsformat 22 (`mill_in_good` per bygg).
