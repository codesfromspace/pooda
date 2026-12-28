# Půda

Zaprášený, houpavý house pro kapesní syntezátor M-VAVE FM-1. Hraje sám, pomalu si zapomíná a dá se do něj sahat.

**Stav: 0.3, zatím jen v emulátoru. Verze 0.1 běží na skutečném FM-1 (od 26. prosince 2026).**

| Ovladač | Co dělá |
| --- | --- |
| SELECT, ALGO, PRESET | tempo, tónina, skladba (24 hotových a až 6 vlastních) |
| KNOB 1 Prach | praskání, šum, zrno starého sampleru, kolísání výšky |
| KNOB 2 Houpání | swing a drobné opožďování |
| KNOB 3 Mlha | zavře filtry a přidá prostor |
| KNOB 4 Paměť | nízká pořád něco mění, na 100 vzor zamrzne |
| FX, SEL, ENV, LFO, EDIT, GLO | vypnout a zapnout: kopák, tikání, basa, akord, melodie, prach |
| HOME | jiný vzor, stejné akordy |
| SAVE | uloží skladbu jako Moje 1 až 6; na vlastní skladbě ji přepíše |
| ARP (držet) | akord se utrhne do páskového echa |
| SEQ (držet) | zmizí kopák a basa, puštěním se vrátí |
| PLAY, REC | start a stop; nahrávat melodii z kláves, dlouhý stisk ji smaže |
| OCT−, OCT+ | oktáva melodie |
| bílé klávesy | melodie, vždy v tónině |
| černé klávesy | právě znějící akord, vlevo tlumený, vpravo otevřený |

## Vrstva v ruce

Krátké ťuknutí na FX až GLO vrstvu ztlumí. Podržené tlačítko předá celý přístroj té vrstvě. Když ho po podržení pustíš a nic jsi přitom neudělal, vrstva zůstane otevřená. Ťuknutí na stejné tlačítko ji zavře, na jiné přepne.

| Ovladač | Co dělá s otevřenou vrstvou |
| --- | --- |
| bílé klávesy | šestnáct kroků taktu |
| černé klávesy | zahrají zvuk a vyberou, co se do kroků klade |
| KNOB 1 až 4 | zvuk vrstvy: kopák ladění, délka, náraz; tikání barva, délka, hustota; basa barva, délka, klouzání; akord filtr, délka, echo; melodie barva, délka, echo; prach praskání, šum, kolísání; čtvrté je vždy síla |
| SELECT, ALGO, PRESET | posunout vzor; výš a níž nebo silněji a slaběji; víc a míň not |
| OCT−, OCT+ | psát do všech taktů, nebo jen do jednoho |
| HOME | vrátí vrstvu stroji s novým vzorem |
| ARP, SEQ (držet) | echo jen pro tuhle vrstvu; sólo |
| REC | nahrává vrstvu z kláves, dlouhý stisk ji smaže |

Co upraví ruka, to stroj sám nemění, dokud mu to HOME nevrátí.

MIDI zatím nepřijímá ani neposílá.

## Části

- `app/core/sound.c` zvuk, sekvencer a proměny vzorů; `app/core/panel.c` ovládání a displej. Bez hardwaru.
- `app/app.c` napojení na FM-1 přes [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`)
- `web/` tentýž kód přeložený do prohlížeče (`sh web/build.sh`)
- `tests/prototype/engine.js` prototyp z prohlížeče, se kterým testy zvuk firmwaru porovnávají
- `.github/workflows/firmware.yml` sestaví `puda.fwsc` a vyzkouší ho v emulátoru FM-1 s oběma typy flash čipu

## Licence

MPL-2.0. Písmo displeje je rastr z Barlow Semi Condensed (The Barlow Project Authors, SIL OFL 1.1).
