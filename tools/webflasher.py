#!/usr/bin/env python3
"""Maakt de flashpagina: webflasher.py <versie> <firmware.factory.bin> <uitvoermap>"""
import base64, hashlib, io, json, pathlib, re, sys, tarfile, urllib.request

EWT = "https://registry.npmjs.org/esp-web-tools/-/esp-web-tools-10.5.2.tgz"
EWT_SHA512 = "i5qsHv1bnrb/9gmKEN7qIaDTMOMy6OctrgFVXStrU2s79erY2Z7IKydveNk0eDhQTarfwyR4eXspOUIF6kYawg=="


def controleer(data: bytes, sha512: str) -> bytes:
    if base64.b64encode(hashlib.sha512(data).digest()).decode() != sha512:
        raise SystemExit("ESP Web Tools: controlesom klopt niet")
    return data


def manifest(versie: str) -> dict:
    if not re.fullmatch(r"[0-9A-Za-z.\-]+", versie):
        raise SystemExit("Ongeldige versie")
    return {"name": "Huispaneel", "version": versie, "new_install_prompt_erase": True,
            "new_install_improv_wait_time": 0,  # wifi vul je op het bord in, nooit op deze openbare pagina
            "builds": [{"chipFamily": "ESP32", "parts": [{"path": "huispaneel.factory.bin", "offset": 0}]}]}


def main(versie: str, firmware: str, uit: str) -> None:
    m, bin_ = manifest(versie), pathlib.Path(firmware).read_bytes()
    if len(bin_) < 100_000 or bin_[0x1000] != 0xE9:  # bootloader van een ESP32 staat op 0x1000
        raise SystemExit("Dit is geen volledige ESP32-firmware")
    doel = pathlib.Path(uit)
    (doel / "esp-web-tools").mkdir(parents=True, exist_ok=True)
    data = controleer(urllib.request.urlopen(EWT, timeout=60).read(), EWT_SHA512)
    with tarfile.open(fileobj=io.BytesIO(data)) as t:
        for lid in t.getmembers():
            p = pathlib.PurePosixPath(lid.name)
            if lid.isfile() and (p.parts[:3] == ("package", "dist", "web") or lid.name == "package/LICENSE"):
                (doel / "esp-web-tools" / p.name).write_bytes(t.extractfile(lid).read())
    pagina = (pathlib.Path(__file__).parent.parent / "web/index.html").read_text()
    (doel / "index.html").write_text(pagina.replace("@VERSIE@", versie))
    (doel / "manifest.json").write_text(json.dumps(m, indent=2))
    (doel / "huispaneel.factory.bin").write_bytes(bin_)


if __name__ == "__main__":
    main(*sys.argv[1:])
