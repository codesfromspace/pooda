# Půda

Zaprášený, houpavý house pro kapesní syntezátor M-VAVE FM-1. Hraje sám, pomalu si zapomíná a dá se do něj sahat.

**Stav: 0.2. Verze 0.1 běží na skutečném FM-1 (od 26. prosince 2026), 0.2 zatím jen v emulátoru.**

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

MIDI zatím nepřijímá ani neposílá.

## Části

- `app/core/sound.c` zvuk, sekvencer a proměny vzorů; `app/core/panel.c` ovládání a displej. Bez hardwaru.
- `app/app.c` napojení na FM-1 přes [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`)
- `tests/prototype/engine.js` prototyp z prohlížeče, se kterým testy zvuk firmwaru porovnávají
- `.github/workflows/firmware.yml` sestaví `puda.fwsc` a vyzkouší ho v emulátoru FM-1 s oběma typy flash čipu

## Licence

MPL-2.0. Písmo displeje je rastr z Barlow Semi Condensed (The Barlow Project Authors, SIL OFL 1.1).
