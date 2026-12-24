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
