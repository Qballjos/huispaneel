# Huispaneel

Een klein touchscreen voor in huis dat lokaal met Homey praat. Het draait op een ESP32-bord met een scherm van 2,4 inch.

![Ontwerp van de schermen](.github/voorbeeld.png)

> **In ontwikkeling.** Er is nu een testprogramma dat scherm, touch, lichtsensor en wifi laat zien, en een klikbaar ontwerp. De koppeling met Homey is nog niet gebouwd.

## Het idee

- **De schermrand is de ring.** Een lichtlijn toont de helderheid, de temperatuur of het volume.
- **Het hele scherm is de knop.** Veeg omhoog of omlaag om in te stellen, en opzij voor de volgende pagina. Het scherm werkt op druk, dus met je nagel of een pennetje gaat het het nauwkeurigst.
- **Lokaal.** Het paneel praat rechtstreeks met Homey via een API-sleutel met beperkte rechten.

Bekijk het ontwerp door [`voorbeeld/index.html`](voorbeeld/index.html) in een browser te openen. De standen daarin zijn verzonnen.

Alles volgt de stijl van Homey. De vaste kleuren, maten en regels staan in [UITERLIJK.md](UITERLIJK.md).

## Hardware

ESP32-2432S024 met drukgevoelig scherm (verkocht door TZT, op de print staat `ESP-32-024`): ESP32, 4 MB flash en 240×320 beeldpunten. De schermchip gedraagt zich als een ILI9342, niet als de ILI9341 uit de bordbeschrijving.

| Onderdeel | Pinnen |
|---|---|
| Scherm | MOSI 13, MISO 12, CLK 14, CS 15, DC 2, licht 27 |
| Touch (XPT2046) | dezelfde MOSI, MISO en CLK als het scherm, CS 33 |
| Lichtsensor | 34 |

De pinnen van scherm en lichtsensor zijn op een echt bord bevestigd. Die van touch komen uit de voorbeeldcode van de fabrikant. De uitvoering met capacitieve touch (S024C) werkt niet met dit programma.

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
