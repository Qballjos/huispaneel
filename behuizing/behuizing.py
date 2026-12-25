# /// script
# requires-python = ">=3.11,<3.13"
# dependencies = ["cadquery==2.5.2"]
# ///
"""Behuizing voor het Huispaneel. Maken: uv run behuizing/behuizing.py

Maten in mm. x = rechts (van voren gezien), y = naar achteren, z = omhoog.
Langs het schuine front: s = afstand vanaf de onderrand, d = diepte achter het front.
"""
from math import cos, radians, sin
from pathlib import Path

import cadquery as cq

# --- Gemeten aan het bord
GLAS_HOOG = 4.0        # voorkant printplaat tot bovenkant glas
PCB_DIK = 1.5
TOTAAL_DIK = 11.0      # glas tot hoogste onderdeel achterop
STEKKER = (11.0, 22.0, 6.0)   # breed, lang, dik
KABEL = 3.5
# --- Tekening van de fabrikant
PCB_B, PCB_L = 42.9, 74.4
GAT_B, GAT_L = 36.5, 68.0
BEELD_B, BEELD_L = 36.72, 48.96
BEELD_ONDER = 14.8     # USB-rand tot beeld; midden tussen fabriekstekening en foto's
USB_X = -2.65          # midden USB ten opzichte van het midden
SENSOR_X, SENSOR_BOVEN = 12.55, 3.1
LED_X, LED_BOVEN = -12.55, 3.1   # RGB-led van 5 x 5 mm, 1,6 mm hoog
# --- Geschat van de foto, ruim genomen
GLAS_ONDER, GLAS_BOVEN = 5.6, 5.8   # vrije rand tussen glas en printplaatrand

# --- Keuzes
HOEK = 25.0           # steiler oogt slanker, maar kantelt sneller bij het vegen
B, H, D = 54.0, 115.0, 68.0
WAND, BODEM, FRONT = 2.4, 3.0, 2.6
PCB_S = 45.0           # onderrand printplaat langs het front; ruimte voor stekker en bocht
LUCHT = 0.3            # tussen front en glas, zodat niets op het scherm drukt
SPELING = 0.2
SENSOR_GAT = 4.0
SCHROEF_KERN = 2.8     # M3 snijdt zelf draad; 2,5 bleek geprint net te nauw
LED_GAT, LED_STEEK = 1.2, 2.0      # rozet van zeven gaatjes: wel licht, geen open gat
LED_VEL = 1.0          # dikte van het front ter plekke, zodat je de led ook schuin ziet

S, C = sin(radians(HOEK)), cos(radians(HOEK))
VLAK = cq.Plane(origin=(0, 0, 0), xDir=(1, 0, 0), normal=(0, -C, S))
PCB_D = FRONT + LUCHT + GLAS_HOOG
UIT = Path(__file__).parent


def blok(x0, x1, y0, y1, z0, z1):
    return cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False).translate((x0, y0, z0))


def schuin(vorm):
    """Zet een vorm, gemaakt in (x, s, -d), op het schuine front."""
    return cq.Workplane(obj=vorm.val().located(VLAK.location))


def sblok(x0, x1, s0, s1, d0, d1):
    return schuin(blok(x0, x1, s0, s1, -d1, -d0))


def scil(x, s, r, d0, d1, r1=None):
    w = cq.Workplane("XY").workplane(offset=-d0).center(x, s).circle(r)
    if r1 is None:
        return schuin(w.extrude(-(d1 - d0)))
    return schuin(w.workplane(offset=-(d1 - d0)).circle(r1).loft(combine=True))


def koker(marge, y0, y1, bodem=None):
    """Doorsnede van het blok, naar binnen verkleind met marge."""
    b = marge if bodem is None else bodem
    v = blok(-B / 2 + marge, B / 2 - marge, y0, y1, b, H - marge)
    v = v.edges("|Y and >Z").fillet(10 - marge)
    return v.edges("|Y and <Z").fillet(max(4 - marge, 1))


def laag(d0, d1):
    return sblok(-100, 100, -100, 300, d0, d1)


def buitenvorm():
    v = koker(0, -20, D).faces(">Y").edges().chamfer(1.2)
    v = v.intersect(laag(0, 200))
    return v.faces(cq.selectors.DirectionMinMaxSelector(cq.Vector(0, -C, S))).edges().chamfer(1.0)


def gaten():
    m = PCB_S + PCB_L / 2
    return [(x * GAT_B / 2, m + s * GAT_L / 2) for x in (-1, 1) for s in (-1, 1)]


def led_gaatjes():
    s = PCB_S + PCB_L - LED_BOVEN
    return [(LED_X, s)] + [(LED_X + LED_STEEK * cos(radians(h)), s + LED_STEEK * sin(radians(h)))
                           for h in range(0, 360, 60)]


SCHROEF_X, SCHROEF_Y = 15.0, 10.5


def maak_front():
    v = buitenvorm().intersect(laag(0, FRONT))
    # Paslijst binnen de achterkant
    lijst = koker(WAND + SPELING, -20, D, BODEM + SPELING).cut(
        koker(WAND + SPELING + 1.2, -30, D + 5, BODEM + SPELING + 1.2))
    v = v.union(lijst.intersect(laag(FRONT - 0.2, FRONT + 2.5)))
    # Haak boven
    zt = H - WAND - SPELING
    yb = (FRONT + H * S) / C
    haak = blok(-12, 12, 0, yb + 7, zt - 1.8, zt).union(blok(-11, 11, yb + 5, yb + 7, zt - 1, zt + 0.9))
    v = v.union(haak.intersect(laag(FRONT - 0.2, 60)))
    # Schroefblokken onder
    for x in (-SCHROEF_X, SCHROEF_X):
        nok = blok(x - 4.5, x + 4.5, 0, SCHROEF_Y + 4.5, BODEM + 0.1, BODEM + 8)
        v = v.union(nok.intersect(laag(FRONT - 0.2, 60)))
        v = v.cut(cq.Workplane("XY").center(x, SCHROEF_Y).circle(SCHROEF_KERN / 2).extrude(BODEM + 6.8))
    # Hoekblokken voor de printplaat, vast aan de paslijst (losse bussen braken af), en lichtkoker, vrij van het glas
    toe = None
    for x, s in gaten():
        k = 1 if x > 0 else -1
        x0, x1 = sorted((x - k * 3.1, k * (B / 2 - WAND - SPELING - 0.6)))
        onder = s < PCB_S + PCB_L / 2
        b = sblok(x0, x1, s - (6.2 if onder else 3.1), s + (3.1 if onder else 6.2), FRONT - 0.2, PCB_D)
        toe = b if toe is None else toe.union(b)
    toe = toe.intersect(koker(WAND + SPELING, -20, D, BODEM + SPELING))
    ss = PCB_S + PCB_L - SENSOR_BOVEN
    toe = toe.union(scil(SENSOR_X, ss, SENSOR_GAT / 2 + 1.0, FRONT - 0.2, PCB_D - 1.4))
    toe = toe.cut(sblok(-30, 30, PCB_S + GLAS_ONDER, PCB_S + PCB_L - GLAS_BOVEN, FRONT, 40))
    # Blokken niet op de led of de lichtsensor laten rusten
    ls = PCB_S + PCB_L - LED_BOVEN
    toe = toe.cut(sblok(LED_X - 3, LED_X + 3, ls - 3.5, ls + 3.5, PCB_D - 2.2, 40))
    toe = toe.cut(sblok(SENSOR_X - 3.1, SENSOR_X + 3.1, ss - 2, ss + 2, PCB_D - 1.4, 40))
    v = v.union(toe)
    for x, s in gaten():
        v = v.cut(scil(x, s, SCHROEF_KERN / 2, 1.3, 20))
        v = v.cut(scil(x, s, SCHROEF_KERN / 2, PCB_D - 0.5, PCB_D, 1.8))   # schuine rand om de schroef te starten
    v = v.cut(scil(SENSOR_X, ss, SENSOR_GAT / 2, -1, PCB_D))
    v = v.cut(scil(SENSOR_X, ss, SENSOR_GAT / 2 + 0.8, 0, 0.8, SENSOR_GAT / 2))
    v = v.cut(scil(LED_X, ls, 2.9, LED_VEL, FRONT))
    for x, s in led_gaatjes():
        v = v.cut(scil(x, s, LED_GAT / 2, -1, FRONT))
    # Venster met schuine rand
    rand = 1.2         # vangt de onzekerheid in BEELD_ONDER op
    ms = PCB_S + BEELD_ONDER + BEELD_L / 2
    b, l = BEELD_B + 2 * rand, BEELD_L + 2 * rand
    v = v.cut(schuin(cq.Workplane("XY").workplane(offset=-10).center(0, ms).rect(b, l).extrude(12)
                     .edges("|Z").fillet(1)))
    k = FRONT - 0.8
    tap = (cq.Workplane("XY").workplane(offset=-k).center(0, ms).rect(b, l)
           .workplane(offset=k).rect(b + 2 * k, l + 2 * k).loft(combine=True))
    return v.cut(schuin(tap))


def maak_achter():
    v = buitenvorm().intersect(laag(FRONT, 200)).cut(koker(WAND, -30, D - WAND, BODEM))
    yb = (FRONT + H * S) / C
    v = v.cut(blok(-11.5, 11.5, yb + 4.6, yb + 7.4, H - WAND - 1, H - WAND + 1.15))
    # Kabel: van voren in de sleuf leggen, laag achter eruit
    k = KABEL / 2 + 0.45
    v = v.cut(blok(-k, k, -20, D + 1, -1, BODEM + 0.5))
    v = v.cut(blok(-k, k, D - WAND - 1, D + 1, -1, 7).edges("|Y and >Z").fillet(k - 0.05))
    for x in (-SCHROEF_X, SCHROEF_X):
        w = cq.Workplane("XY").center(x, SCHROEF_Y)
        v = v.cut(w.circle(1.7).extrude(BODEM + 1))
        v = v.cut(w.circle(3.2).workplane(offset=1.7).circle(1.7).loft(combine=True))
    for i in range(-3, 4):
        v = v.cut(blok(i * 5 - 0.9, i * 5 + 0.9, D - WAND - 1, D + 1, 62, 96).edges("|Y").fillet(0.85))
    return v


def maak_pasraam(front):
    return front.intersect(sblok(-24.4, 24.4, PCB_S - 3.2, PCB_S + PCB_L + 3.2, FRONT - 1.2, PCB_D))


def nagebootst_bord():
    e = PCB_S + PCB_L
    pcb = sblok(-PCB_B / 2, PCB_B / 2, PCB_S, e, PCB_D, PCB_D + PCB_DIK)
    glas = sblok(-22, 22, PCB_S + 6, e - 6.2, PCB_D - GLAS_HOOG, PCB_D)
    # Stekkers steken opzij ongeveer 1,3 mm uit
    achter = sblok(-PCB_B / 2 - 1, PCB_B / 2 + 1.3, PCB_S + 6.5, e - 6.5,
                   PCB_D + PCB_DIK, PCB_D + TOTAAL_DIK - GLAS_HOOG)
    md = PCB_D + PCB_DIK + 1.6
    b, l, h = STEKKER
    stekker = sblok(USB_X - b / 2, USB_X + b / 2, PCB_S - l - 0.5, PCB_S - 0.5, md - h / 2, md + h / 2)
    ls, ss = e - LED_BOVEN, e - SENSOR_BOVEN
    led = sblok(LED_X - 2.7, LED_X + 2.7, ls - 2.7, ls + 2.7, PCB_D - 1.8, PCB_D)
    sensor = sblok(SENSOR_X - 2.8, SENSOR_X + 2.8, ss - 1.6, ss + 1.6, PCB_D - 1.2, PCB_D)
    return {"led": led, "lichtsensor": sensor, "printplaat": pcb, "glas": glas, "onderdelen": achter, "stekker": stekker}


def printstand(v, front):
    v = v.rotate((0, 0, 0), (1, 0, 0), 90 + HOEK) if front else v.rotate((0, 0, 0), (1, 0, 0), -90)
    bb = v.val().BoundingBox()
    return v.translate((-bb.center.x, -bb.center.y, -bb.zmin))


def alles():
    front = maak_front()
    return {"front": front, "achterkant": maak_achter(), "pasraam": maak_pasraam(front)}


if __name__ == "__main__":
    for naam, vorm in alles().items():
        p = printstand(vorm, naam != "achterkant")
        for soort in ("stl", "step"):
            cq.exporters.export(p, str(UIT / f"{naam}.{soort}"), tolerance=0.03, angularTolerance=0.15)
        bb = p.val().BoundingBox()
        print(f"{naam}: {bb.xlen:.1f} x {bb.ylen:.1f} x {bb.zlen:.1f} mm, {p.val().Volume()/1000:.1f} cm3, delen: {p.solids().size()}")
