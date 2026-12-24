# Huispaneel

Een klein touchscreen voor in huis dat lokaal met Homey praat. Het draait op een ESP32-bord met een scherm van 2,4 inch.

![Ontwerp van de schermen](.github/voorbeeld.png)

> **In ontwikkeling.** Er is nu een testprogramma voor het bord en een klikbaar ontwerp. De koppeling met Homey is nog niet gebouwd.

## Het idee

- **De schermrand is de ring.** Een lichtlijn toont de helderheid, de temperatuur of het volume.
- **Het hele scherm is de knop.** Veeg omhoog of omlaag om in te stellen, en opzij voor de volgende pagina.
- **Lokaal.** Het paneel praat rechtstreeks met Homey via een API-sleutel met beperkte rechten.

Bekijk het ontwerp door [`voorbeeld/index.html`](voorbeeld/index.html) in een browser te openen. De standen daarin zijn verzonnen.

Alles volgt de stijl van Homey. De vaste kleuren, maten en regels staan in [UITERLIJK.md](UITERLIJK.md).

## Hardware

ESP32-2432S024C: ESP32, 4 MB flash, scherm van 240×320 en capacitieve touch. De schermchip gedraagt zich als een ILI9342, niet als de ILI9341 uit de bordbeschrijving.

| Onderdeel | Pinnen |
|---|---|
| Scherm | MOSI 13, MISO 12, CLK 14, CS 15, DC 2, licht 27 |
| Touch | SDA 33, SCL 32, RST 25, INT 21 |
| Lichtsensor | 34 |

De pinnen komen uit [platformio-espressif32-sunton](https://github.com/rzeldent/platformio-espressif32-sunton) en zijn voor het scherm op een echt bord bevestigd.

## Behuizing

Een tafelmodel om zelf te printen, met de kabel weggewerkt in de voet. Bestanden en uitleg staan in [`behuizing/`](behuizing/README.md). Nog niet geprint.

## Installeren

Open de [flashpagina](https://qballjos.github.io/huispaneel/) in Chrome of Edge op een computer, sluit het bord aan met USB en klik op **Installeren**.

Wifi en Homey vul je daarna in op het bord zelf, nooit op een openbare website:

1. Scan de QR-code op het scherm, of verbind met het netwerk `Huispaneel-XXXX` en het wachtwoord dat eronder staat.
2. De instelpagina opent vanzelf. Zo niet, ga naar `http://192.168.4.1`.
3. Vul je wifi, het IP-adres van Homey en de API-sleutel in.

Zodra het paneel met je wifi verbonden is, gaan het netwerk en de pagina dicht. Valt je wifi langer dan 90 seconden weg, dan komen ze terug. Houd BOOT vijf seconden vast en laat los om alles te wissen.

## Zelf bouwen

Nodig: Python 3.12 en [uv](https://docs.astral.sh/uv/).

```bash
uv venv --python 3.12 && uv pip install -r requirements.txt
.venv/bin/esphome run test-bord.yaml
bash tests/run.sh   # rekenregels en flashpagina, zonder bord
```

## Beveiliging

Het programma bevat geen wifigegevens of sleutels. Die staan alleen op je eigen bord, onversleuteld in het flashgeheugen. Wis het bord voordat je het weggeeft. Zie [SECURITY.md](SECURITY.md).

## Licentie

[MIT](LICENSE). Dit is een hobbyproject en geen product van Homey of Athom.
