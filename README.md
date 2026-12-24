# Huispaneel

Een klein touchscreen voor in huis dat lokaal met Homey praat. Het draait op een ESP32-bord met een scherm van 2,4 inch.

![De schermen van het paneel, met verzonnen standen](.github/voorbeeld.png)

> **In ontwikkeling.** Lampen, Zonwering, Klimaat, Moods, Flows, Muziek, Weer en Timer zijn gebouwd, met een melding bij open deuren en rook. Nog niet alles is op een echt bord bewezen. De timer heeft nog geen geluid: daarvoor is een losse luidspreker nodig.

## Het idee

- **De schermrand is de ring.** Een lichtlijn toont de helderheid, de temperatuur of het volume.
- **Het hele scherm is de knop.** Veeg omhoog of omlaag om in te stellen, en opzij voor de volgende pagina. Het scherm werkt op druk, dus met je nagel of een pennetje gaat het het nauwkeurigst.
- **Het vult zichzelf.** Je kiest de ruimte waar het paneel staat; lampen, thermostaat, speaker, moods en flows van die ruimte komen vanzelf uit Homey.
- **Lokaal.** Het paneel praat rechtstreeks met Homey via een API-sleutel met beperkte rechten.
- **Meteen bij.** Homey stuurt wijzigingen zelf door: gaat er een deur open, dan staat dat direct op het scherm. Valt die verbinding weg, dan vraagt het paneel alles weer zelf op.

Opzij vegen geeft meer: bij Lampen kleur, wit en elke lamp apart, bij Klimaat de stand, bij Muziek de albumhoes en bij Weer de komende uren en dagen. Heeft de ruimte rolgordijnen, dan komt er een achtste rondje bij: vegen zet ze op elke stand, met knoppen voor open en dicht. Flows start met een tik een flow van de ruimte waar het paneel staat. Na 15 seconden toont het paneel alleen de klok, behalve bij Muziek en Timer. Homey voorspelt vier uur vooruit; meer uren kan het paneel dus niet tonen.

Bekijk het eerste, klikbare ontwerp door [`voorbeeld/index.html`](voorbeeld/index.html) in een browser te openen. De standen daarin zijn verzonnen.

Alles volgt de stijl van Homey. De vaste kleuren, maten en regels staan in [UITERLIJK.md](UITERLIJK.md).

## Wat er op het paneel komt

Na het instellen vraagt het paneel in welke ruimte het staat. Daarna kun je alles aan- of uitvinken. Dat kan later ook: tik op de balk onderaan het startscherm.

| Onderdeel | Wat het paneel kiest |
|---|---|
| Lampen | Alles wat in Homey een lamp is, in deze ruimte en de ruimtes eronder (hoogstens 16). Een stopcontact telt mee als je in Homey instelt dat er een lamp op zit |
| Zonwering | Rolgordijnen, gordijnen en screens in de ruimte (hoogstens 12). Een zonnescherm pas nadat je het aanvinkt, een garagedeur nooit |
| Klimaat | De thermostaat in de ruimte. Is die er niet, dan toont de balk de temperatuur van een sensor |
| Moods | Die van de ruimte, en anders die van het gebied erboven |
| Muziek | De speaker met de naam van de ruimte, en anders de eerste |
| Flows | Flows die je met een knop start én in een map met de naam van de ruimte staan, of een apparaat uit de ruimte gebruiken. Flows voor vasthouden en loslaten staan standaard uit |
| Deuren en ramen | Alle contactsensoren in huis (hoogstens 32; zijn er meer, dan staat er nooit "Alles dicht"). Staat er een open, dan kleurt de balk oranje |
| Rook | Alle rookmelders in huis (hoogstens 16). Die kun je niet uitzetten. Is er een onbereikbaar of bijna leeg (20% of minder), dan staat dat in de balk |
| Welterusten | Een flow met "Welterusten", "Good night" of iets dergelijks in de naam |

Van een naam als `Beneden | Lampen aan -> Alles aan` toont het paneel alleen `Lampen aan`. Een andere naam op het paneel? Verander hem in Homey. Een grijs rondje betekent dat de ruimte daar niets voor heeft.

De teksten op het scherm zijn voorlopig alleen Nederlands. De doeltemperatuur volgt het bereik dat de thermostaat aan Homey meldt, en anders 10 tot 25 °C. Je ziet alleen standen die hij heeft: verwarmen, koelen, auto, eco of uit. "Verwarmt" en "Koelt" verschijnen alleen bij Nest, want Homey heeft daar geen vaste melding voor.

### Helderheid

Kies bij Paneel → Helderheid tussen Automatisch, Helder en Zacht. Automatisch volgt de lichtsensor; een alarm is altijd op volle sterkte. De donkere kant is op een echt bord gemeten, de lichte kant is nog een schatting. Reageert jouw paneel verkeerd om, kies dan Helder of Zacht en meld de waarde die onderaan dat scherm staat.

## Hardware

ESP32-2432S024 met drukgevoelig scherm (verkocht door TZT, op de print staat `ESP-32-024`): ESP32, 4 MB flash en 240×320 beeldpunten. De schermchip gedraagt zich als een ILI9342, niet als de ILI9341 uit de bordbeschrijving.

| Onderdeel | Pinnen |
|---|---|
| Scherm | MOSI 13, MISO 12, CLK 14, CS 15, DC 2, licht 27 |
| Touch (XPT2046) | dezelfde MOSI, MISO en CLK als het scherm, CS 33 |
| Lichtsensor | 34 |

De pinnen zijn op een echt bord bevestigd. De uitvoering met capacitieve touch (S024C) werkt niet met dit programma.

## Behuizing

Een tafelmodel om zelf te printen, met de kabel weggewerkt in de voet. Bestanden en uitleg staan in [`behuizing/`](behuizing/README.md). Nog niet geprint.

## Installeren

Je hebt een Homey Pro nodig met lokale API-sleutels (te vinden op [my.homey.app](https://my.homey.app) onder Instellingen → API-sleutels). Geef de sleutel alleen deze rechten:

| Recht | Waarvoor |
|---|---|
| `homey.zone.readonly` | Je ruimtes |
| `homey.device.readonly`, `homey.device.control` | Standen lezen en bedienen |
| `homey.mood.readonly`, `homey.mood.set` | Moods |
| `homey.flow.readonly`, `homey.flow.start` | Flows |
| `homey.geolocation.readonly` | Het weer |


Open de [flashpagina](https://qballjos.github.io/huispaneel/) in Chrome of Edge op een computer, sluit het bord aan met USB en klik op **Installeren**.

Wifi en Homey vul je daarna in op het bord zelf, nooit op een openbare website:

1. Scan de QR-code op het scherm, of verbind met het netwerk `Huispaneel-XXXX` en het wachtwoord dat eronder staat.
2. De instelpagina opent vanzelf. Zo niet, ga naar `http://192.168.4.1`.
3. Vul je wifi, het IP-adres van Homey en de API-sleutel in.
4. Tik op het scherm van het bord op de vier hoeken die het aanwijst. Zo is de aanraking geijkt.
5. Kies op het scherm de ruimte waar het paneel staat.

De klok volgt de tijdzone van de telefoon of computer waarmee je dit invult.

Zodra het paneel met je wifi verbonden is, gaan het netwerk en de pagina dicht. Valt je wifi langer dan 90 seconden weg, dan komen ze terug.

Andere wifi of een andere sleutel? Tik op de balk onderaan het startscherm en kies **Opnieuw instellen**.

| BOOT-knop | Gevolg |
|---|---|
| Kort drukken | Aanraking opnieuw ijken |
| Vijf seconden vasthouden en loslaten | Wifi, Homey, ruimte, vinkjes en ijking wissen |

## Bijwerken

Het paneel kijkt elke zes uur of er een nieuwe versie is. Dan staat er een rode stip op de balk onderaan het startscherm, en om en om met de status "Nieuwe versie · tik hier". Tik op de balk, kies **Bijwerken** en bevestig; vanzelf installeren doet het nooit. Je instellingen blijven staan. Start een nieuwe versie niet goed, dan hoort het bord terug te gaan naar de vorige. Dat is nog niet op een bord getest.

Voor wie aan de code werkt: verhoog `versie` in `huispaneel.yaml`, anders ziet het paneel niets nieuws.

Van 0.2 naar 0.3: je sleutel heeft er een recht bij nodig, `homey.zone.readonly`. Zonder dat recht kan het paneel geen ruimte kiezen en zijn er geen lampen of flows. Maak een nieuwe sleutel en vul hem in met **Opnieuw instellen**.

## Zelf bouwen

Nodig: Python 3.12 en [uv](https://docs.astral.sh/uv/).

```bash
uv venv --python 3.12 && uv pip install -r requirements.txt
.venv/bin/esphome run huispaneel.yaml
bash tests/run.sh   # rekenregels, Homey-verbinding en flashpagina, zonder bord
PATH=$PWD/.venv/bin:$PATH bash tools/schermen.sh   # tekent alle schermen als plaatje, vraagt ook SDL2
```

In het programma staan geen namen van ruimtes, apparaten of flows. Houd dat zo: het moet in elk huis met een Homey werken. Hoe het paneel zoekt staat in [`zoeker.h`](components/homey/zoeker.h), met een verzonnen huis in [de test](tests/test_zoeker.cpp).

Het rookalarm op het paneel is een extra weergave en vervangt geen rookmelder.

## Beveiliging

Het programma bevat geen wifigegevens of sleutels. Die staan alleen op je eigen bord, onversleuteld in het flashgeheugen. Wis het bord voordat je het weggeeft. Zie [SECURITY.md](SECURITY.md).

## Licentie

[MIT](LICENSE). Dit is een hobbyproject en geen product van Homey of Athom.
