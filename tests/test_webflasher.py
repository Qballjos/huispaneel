import pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "tools"))
import webflasher as w

def weigert(f):
    try: f()
    except SystemExit: return True
    return False

assert w.manifest("0.1.0")["builds"][0]["parts"][0] == {"path": "huispaneel.factory.bin", "offset": 0}
assert w.manifest("0.1.0", b"abc")["builds"][0]["ota"] == {"path": "huispaneel.ota.bin", "md5": "900150983cd24fb0d6963f7d28e17f72"}
assert weigert(lambda: w.manifest("<script>")) and weigert(lambda: w.manifest("v1")) and weigert(lambda: w.manifest(""))
w.manifest(w.lees_versie((pathlib.Path(__file__).parent.parent / "huispaneel.yaml").read_text()))
assert weigert(lambda: w.controleer(b"aangepast", w.EWT_SHA512))
print("webflasher: tests geslaagd")

# De openbare flashpagina mag nooit om wifi of een sleutel vragen, ook niet via Improv.
wortel = pathlib.Path(__file__).parent.parent
assert w.manifest("0.1.0")["new_install_improv_wait_time"] == 0
assert "<input" not in (wortel / "web/index.html").read_text()
assert not any("improv_serial:" in p.read_text() for p in wortel.glob("*.yaml") if p.name != "secrets.yaml")
print("flashpagina vraagt niets: tests geslaagd")

# Vaste stijl van het project: zie UITERLIJK.md.
for pagina in ("web/index.html", "components/captive_portal/pagina.html"):
    css = (wortel / pagina).read_text()
    for waarde in ("linear-gradient(30deg,#b801d4,#ff0046 60%,#ff7f00 115%)", "#1f2029", "#999aa3", "Roboto"):
        assert waarde in css, f"{pagina} mist {waarde}"
print("Homey-stijl: tests geslaagd")
