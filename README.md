# Huispaneel

Een klein touchscreen voor in huis dat lokaal met Homey praat. Het draait op een ESP32-bord met een scherm van 2,4 inch.

![De schermen van het paneel, met verzonnen standen](.github/voorbeeld.png)

> **In ontwikkeling.** Start, Lampen, Klimaat, Moods en Welterusten zijn gebouwd, met een melding bij open deuren en rook. Op een echt bord is de bediening nog niet bewezen. Ook Muziek (een Sonos-speaker), Weer en Timer zitten erin. De timer heeft nog geen geluid: daarvoor is een losse luidspreker nodig.

## Het idee

- **De schermrand is de ring.** Een lichtlijn toont de helderheid, de temperatuur of het volume.
- **Het hele scherm is de knop.** Veeg omhoog of omlaag om in te stellen, en opzij voor de volgende pagina. Het scherm werkt op druk, dus met je nagel of een pennetje gaat het het nauwkeurigst.
- **Lokaal.** Het paneel praat rechtstreeks met Homey via een API-sleutel met beperkte rechten.

Opzij vegen geeft meer: bij Lampen kleur, wit en elke lamp apart, bij Klimaat de stand, bij Muziek de albumhoes en bij Weer de komende uren en dagen. Flows start met een tik een flow van de ruimte waar het paneel staat. Na 15 seconden toont het paneel alleen de klok, behalve bij Muziek en Timer. Homey voorspelt vier uur vooruit; meer uren kan het paneel dus niet tonen.

Bekijk het eerste, klikbare ontwerp door [`voorbeeld/index.html`](voorbeeld/index.html) in een browser te openen. De standen daarin zijn verzonnen.

Alles volgt de stijl van Homey. De vaste kleuren, maten en regels staan in [UITERLIJK.md](UITERLIJK.md).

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

Open de [flashpagina](https://qballjos.github.io/huispaneel/) in Chrome of Edge op een computer, sluit het bord aan met USB en klik op **Installeren**.

Wifi en Homey vul je daarna in op het bord zelf, nooit op een openbare website:

1. Scan de QR-code op het scherm, of verbind met het netwerk `Huispaneel-XXXX` en het wachtwoord dat eronder staat.
2. De instelpagina opent vanzelf. Zo niet, ga naar `http://192.168.4.1`.
3. Vul je wifi, het IP-adres van Homey en de API-sleutel in.
4. Tik op het scherm van het bord op de vier hoeken die het aanwijst. Zo is de aanraking geijkt.

Zodra het paneel met je wifi verbonden is, gaan het netwerk en de pagina dicht. Valt je wifi langer dan 90 seconden weg, dan komen ze terug.

| BOOT-knop | Gevolg |
|---|---|
| Kort drukken | Aanraking opnieuw ijken |
| Vijf seconden vasthouden en loslaten | Wifi, Homey en ijking wissen |

## Bijwerken

Het paneel kijkt elke zes uur of er een nieuwe versie is. Dan staat er een rode stip op de balk onderaan het startscherm, en om en om met de status "Nieuwe versie · tik hier". Tik op de balk en kies **Bijwerken**; vanzelf installeren doet het nooit. Je instellingen blijven staan. Start een nieuwe versie niet goed, dan hoort het bord terug te gaan naar de vorige. Dat is nog niet op een bord getest.

Voor wie aan de code werkt: verhoog `versie` in `huispaneel.yaml`, anders ziet het paneel niets nieuws.

## Zelf bouwen

Nodig: Python 3.12 en [uv](https://docs.astral.sh/uv/).

```bash
uv venv --python 3.12 && uv pip install -r requirements.txt
.venv/bin/esphome run huispaneel.yaml
bash tests/run.sh   # rekenregels, Homey-verbinding en flashpagina, zonder bord
PATH=$PWD/.venv/bin:$PATH bash tools/schermen.sh   # tekent alle schermen als plaatje, vraagt ook SDL2
```

Het paneel zoekt je apparaten op naam. Heten ze bij jou anders, pas de namen onder `homey:` in [`huispaneel.yaml`](huispaneel.yaml) dan aan. Ontbreekt een apparaat, dan toont het paneel het als onbereikbaar.

Het rookalarm op het paneel is een extra weergave en vervangt geen rookmelder.

## Beveiliging

Het programma bevat geen wifigegevens of sleutels. Die staan alleen op je eigen bord, onversleuteld in het flashgeheugen. Wis het bord voordat je het weggeeft. Zie [SECURITY.md](SECURITY.md).

## Licentie

[MIT](LICENSE). Dit is een hobbyproject en geen product van Homey of Athom.
