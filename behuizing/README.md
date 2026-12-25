# Behuizing

Een tafelmodel van 54 × 115 × 68 mm (breed × hoog × diep) dat 25 graden achterover leunt. De USB-C-kabel zit in de voet en komt laag achter naar buiten.

![Voor- en achterkant](voorbeeld.png)

> Nog niet geprint. In het 3D-model past alles; begin met het pasraam.

[Alle aanzichten en de doorsnede](aanzichten.png)

## Nodig

- 4 schroeven M3 × 6 mm met platte onderkant, voor de printplaat; niet langer, want de gaten zijn 5,6 mm diep
- 2 schroeven M3 × 8 mm met verzonken kop, voor de onderkant
- ongeveer 180 gram plakgewicht, bijvoorbeeld voor autovelgen (19 mm breed)
- 4 dunne antislipdopjes

## Printen

De bestanden liggen al goed: front met het gezicht op de plaat, achterkant op zijn rug.

| Instelling | Waarde |
|---|---|
| Materiaal | Mat zwart PLA of PETG |
| Laaghoogte | 0,2 mm |
| Wanden | 4, voor stevige schroefblokken |
| Vulling | 15% |
| Steun | Uit |
| Plaat | Met structuur, voor een mat front |
| Eerste laag | Olifantenpootcompensatie aan, zodat de gaatjes van de led open blijven |

Print eerst `pasraam.stl`. Controleer daarmee of:

1. de vier schroefgaten recht boven de blokken liggen en de schroeven er met lichte weerstand in gaan;
2. het glas vrij ligt en nergens tegen de blokken drukt;
3. het hele beeld zichtbaar is;
4. de lichtsensor midden achter het gat rechtsboven zit;
5. de led midden achter het gat linksboven zit. In het front zelf zijn dat zeven kleine gaatjes.

Klopt iets niet, pas dan de maten bovenaan `behuizing.py` aan. Print daarna `front.stl` en `achterkant.stl`.

## In elkaar zetten

1. Haal de beschermfolie van het scherm.
2. Zet het programma op het bord en ijk het scherm door op de vier hoeken te tikken. Opnieuw ijken of alles wissen gaat met BOOT, en die is straks niet meer bereikbaar.
3. Schroef het bord handvast op het front. Draai niet door zodra de schroefkop de printplaat raakt; het bord zit met USB naar beneden.
4. Plak de gewichten achter in de voet, links en rechts van de sleuf. Het scherm is drukgevoelig, dus zonder gewicht kantelt het paneel als je veegt.
5. Steek de kabel in het bord en leg hem van voren in de sleuf in de bodem.
6. Haak het front boven in de achterkant en draai het onder dicht.
7. Schroef de onderkant vast en plak de dopjes eronder.

## Aanpassen

```bash
uv run behuizing/behuizing.py   # maakt de STL- en STEP-bestanden
uv run behuizing/controle.py    # controleert of alles past
```
