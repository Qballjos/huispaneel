# Uiterlijk

Alles in dit project volgt de stijl van Homey: het paneel zelf, de instelpagina op het bord en de flashpagina. Nieuwe schermen en pagina's gebruiken deze waarden. Ze komen uit de stylesheet van homey.app (Homey Portal, donker thema), bekeken op 24 december 2026.

| Onderdeel | Waarde |
|---|---|
| Achtergrond | `#000000` |
| Vlak, donker | `#111218` |
| Vlak, balk en kaart | `#1f2029` |
| Lijn | `#3b3d4a`, rond invoervelden `#80818e` |
| Tekst | `#ffffff` |
| Tekst, rustig | `#999aa3` |
| Portal-verloop | 30 graden: `#b801d4` → `#ff0046` → `#ff7f00` |
| Hoeken | 10 px klein, 20 px kaart, 30 px groot |
| Knop | Pilvorm, 56 px hoog, vet |
| Lettertype | Roboto 400, 500 en 700 |

- Titels zijn groot, vet en gecentreerd, met daaronder een korte rustige zin.
- Op het start- en rustscherm van het paneel draait het Portal-verloop langzaam langs de schermrand: een slag in twaalf seconden.
- Per scherm is er één opvallende knop, met het Portal-verloop.
- Een zachte gloed in dezelfde kleuren mag; verder blijft de achtergrond zwart.
- De kleuren van Lampen, Klimaat, Muziek en Weer staan in [`voorbeeld/index.html`](voorbeeld/index.html).
- Geen logo's, foto's of iconen van Homey gebruiken, en altijd vermelden dat dit geen product van Homey of Athom is.

In CSS is het verloop overal gelijk: `linear-gradient(30deg,#b801d4,#ff0046 60%,#ff7f00 115%)`. Zo blijft witte tekst op de knop leesbaar.
