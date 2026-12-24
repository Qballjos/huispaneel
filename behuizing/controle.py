# /// script
# requires-python = ">=3.11,<3.13"
# dependencies = ["cadquery==2.5.2", "trimesh==4.5.3"]
# ///
"""Controleert of bord en delen passen. Uitvoeren: uv run behuizing/controle.py"""
import sys

import cadquery as cq
import trimesh

import behuizing as b

fout = 0


def meld(goed, tekst):
    global fout
    fout += not goed
    print("goed " if goed else "FOUT ", tekst)


def overlap(p, q):
    return sum((s.Volume() for s in p.intersect(q).solids().vals()), 0.0)


d = b.alles()
front, achter = d["front"], d["achterkant"]
for naam, vorm in d.items():
    meld(vorm.solids().size() == 1 and vorm.val().isValid(), f"{naam} is één geldig deel")
    m = trimesh.load(b.UIT / f"{naam}.stl")
    meld(m.is_watertight, f"{naam}.stl is dicht")
for naam, vorm in b.nagebootst_bord().items():
    for deel in ("front", "achterkant"):
        o = overlap(vorm, d[deel])
        meld(o < 0.01, f"{naam} raakt {deel} niet ({o:.2f} mm3)")
for i, (x, s) in enumerate(b.led_gaatjes(), 1):
    o = overlap(b.scil(x, s, 0.5, -1, b.PCB_D - 1.8), front)
    meld(o < 0.001, f"led schijnt vrij door gaatje {i}")
o = overlap(b.scil(b.SENSOR_X, b.PCB_S + b.PCB_L - b.SENSOR_BOVEN, 1.9, -1, b.PCB_D - 1.2), front)
meld(o < 0.001, "lichtsensor kijkt vrij naar buiten")
o = overlap(front, achter)
meld(o < 0.01, f"front en achterkant overlappen niet ({o:.2f} mm3)")

# Het front haakt boven in en draait onder dicht, met het bord erop
y, z = (b.FRONT + b.H * b.S) / b.C, b.H   # raakpunt: achterste bovenrand van het front
bord = b.nagebootst_bord()
for hoek in (0.5, 1, 2, 3, 5, 8, 12, 16):
    draai = lambda v: v.rotate((0, y, z), (1, y, z), -hoek)
    o = overlap(draai(front), achter)
    p = sum(overlap(draai(bord[n]), achter) for n in ("printplaat", "glas", "onderdelen"))
    meld(o < 0.5 and p < 0.01, f"indraaien bij {hoek} graden: front {o:.2f}, bord {p:.2f} mm3")
sys.exit(bool(fout))
