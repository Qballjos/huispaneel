#!/usr/bin/env python3
"""geen_geheimen.py <firmware> [secrets.yaml]: geen enkele eigen waarde mag in het programma staan."""
import pathlib, re, sys

bin_ = pathlib.Path(sys.argv[1]).read_bytes()
geheim = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else "secrets.yaml")
waarden = re.findall(r"^(\w+):\s*[\"']?(.*?)[\"']?\s*$", geheim.read_text(), re.M)
fout = [naam for naam, w in waarden if len(w) >= 4 and w.encode() in bin_]
if not waarden or fout:
    raise SystemExit(f"Gevonden in het programma: {fout}" if fout else "Geen waarden om te zoeken")
print(f"geen geheimen: {len(waarden)} waarden gezocht, niets gevonden")
