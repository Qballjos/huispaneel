import pathlib, sys
sys.path.insert(0, str(pathlib.Path(__file__).parent.parent / "tools"))
import webflasher as w

def weigert(f):
    try: f()
    except SystemExit: return True
    return False

assert w.manifest("0.1.0")["builds"][0]["parts"][0] == {"path": "huispaneel.factory.bin", "offset": 0}
assert weigert(lambda: w.manifest("<script>"))
assert weigert(lambda: w.controleer(b"aangepast", w.EWT_SHA512))
print("webflasher: tests geslaagd")

# De openbare flashpagina mag nooit om wifi of een sleutel vragen, ook niet via Improv.
wortel = pathlib.Path(__file__).parent.parent
assert w.manifest("0.1.0")["new_install_improv_wait_time"] == 0
assert "<input" not in (wortel / "web/index.html").read_text()
assert not any("improv_serial:" in p.read_text() for p in wortel.glob("*.yaml") if p.name != "secrets.yaml")
print("flashpagina vraagt niets: tests geslaagd")
