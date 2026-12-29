# Půda

Zaprášený, houpavý house pro kapesní syntezátor M-VAVE FM-1. Hraje sám, pomalu si zapomíná a dá se do něj sahat.

**Stav: 0.6, zatím jen v emulátoru. Verze 0.1 běží na skutečném FM-1 (od 26. prosince 2026).**

## Mapa

Podržený HOME ukáže na displeji celý přístroj a co teď který ovladač dělá. Čeho se přitom dotkneš, to vysvětlí a nic nezmění.

## Hlavní obrazovka

SELECT, ALGO, PRESET: tempo, tónina, skladba (24 hotových a až 6 vlastních). KNOB 1 až 4: Prach, Houpání, Mlha, Paměť. Bílé klávesy hrají melodii v tónině, černé právě znějící akord.

## Otevřená vrstva (FX až GLO)

Tlačítko vrstvu otevře, další stisk ji ztlumí, HOME se vrátí. Bílé klávesy jsou šestnáct kroků taktu, černé zahrají zvuk a vyberou, co se do kroků klade. OCT− a OCT+: psát do všech taktů, nebo jen do jednoho. ALGO: typ zvuku, patnáct hotových v každé vrstvě (u melodie osmnáct), za nimi Vlastní a samply. PRESET: víc a míň not. SELECT listuje stránkami koleček:

| Stránka | KNOB 1 | KNOB 2 | KNOB 3 | KNOB 4 |
| --- | --- | --- | --- | --- |
| Zvuk | podle vrstvy | podle vrstvy | podle vrstvy | Síla |
| Oscilátor | Vlna (sinus, trojúhelník, pila, čtverec) | FM | Poměr | Šum |
| Obálka | Náběh | Dozněv | Skok výšky | Čas skoku |
| Filtr | Filtr (vlevo tlumí výšky, vpravo basy) | Rezonance | Zkreslení | Strana |
| Pohyb (LFO) | Rychlost | Hloubka | Cíl | Tvar |
| Prostor | Echo | Sál | Pumpa | Šance kroků |
| Vzor | Posun | Výška nebo Důraz | Počet not | Smyčka (délka v krocích) |
| Kostka | Zvuk (vymyslí nový) | Divokost | Vzor (hodí jiný) | Zpět a vpřed mezi hody |

U samplu má Oscilátor jiná kolečka: Začátek, Délka, Ladění, Směr. Prach hraje pořád, stránky Obálka a Vzor proto nemá.

Co upraví ruka, to stroj sám nemění, dokud mu to stránka Kostka nevrátí.

## Celek (HOME)

Stránky Autopilot (zapnout, paměť, kostka, houpání), Echo, Sál, Celek (pumpování, filtr, zkreslení), Akordy, Scény a Samply. U akordů bílé klávesy 1 až 8 vybírají, kolečka mění tón, typ, obrat a délku, ALGO počet a PRESET stupnici melodie. U scén bílé klávesy 1 až 8 přepínají od dalšího taktu, tlačítka vrstev tlumí a KNOB 4 zapíná řetěz.

## Samply

Osm slotů, v každém až 1,5 s (22 kHz) nebo 3 s (11 kHz) mono.

- **Z Půdy:** HOME, stránka Samply. Bílé klávesy 1 až 8 vyberou slot a pustí ho, KNOB 1 určí zdroj (všechno, nebo jedna vrstva), KNOB 2 délku, KNOB 3 nahraje od dalšího taktu, KNOB 4 dvojím otočením smaže.
- **Z počítače:** stáhni si [`web/puda.html`](web/puda.html), otevři ho v Chromu nebo Edgi, načti do slotů zvukové soubory a dej Poslat do FM-1. Přístroj musí být připojený kabelem a nesmí hrát.

## Kdykoli

| Ovladač | Co dělá |
| --- | --- |
| SEQ | drž: zmizí kopák a basa, s otevřenou vrstvou sólo. |
| ARP | drž: otevřená vrstva (jinak akord) jde do echa |
| REC | nahrává klávesy, dlouhý stisk vrstvu smaže |
| HOME | ťuknutí: Celek nebo zpět, drž: mapa |
| SAVE | uloží jako Moje 1 až 6; na vlastní skladbě ji přepíše |

MIDI zatím nepřijímá ani neposílá.

## Části

- `app/core/sound.c` zvuk, sekvencer a proměny vzorů; `app/core/panel.c` ovládání a displej. Bez hardwaru.
- `app/app.c` napojení na FM-1 přes [fm1-base](https://github.com/charlesvestal/fm1-base) (`base/`)
- `web/` tentýž kód přeložený do prohlížeče (`sh web/build.sh`); `web/puda.html` je celá stránka v jednom souboru
- `tests/prototype/engine.js` prototyp z prohlížeče, se kterým testy zvuk firmwaru porovnávají
- `.github/workflows/firmware.yml` sestaví `puda.fwsc` a vyzkouší ho v emulátoru FM-1 s oběma typy flash čipu

## Licence

MPL-2.0. Písmo displeje je rastr z Barlow Semi Condensed (The Barlow Project Authors, SIL OFL 1.1).
