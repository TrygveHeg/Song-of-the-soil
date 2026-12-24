#!/usr/bin/env python3
"""Sammendrag av styrersjekken (village_check.gd ... --stats=1), én logg per seed eller samlet.
   python tools/balance_sum.py logg [logg …]"""
import re
import sys

tot = {}
for path in sys.argv[1:]:
    text = open(path, encoding="utf-8", errors="replace").read()
    parts = re.split(r"^(\d+) (\S+)\s+(\w+)\s+\[([^\]]*)\]", text, flags=re.M)
    seeds = {}
    for i in range(1, len(parts), 5):
        seed, _name, _profile, people, body = parts[i:i + 5]
        r = seeds.setdefault(seed, {"bygder": 0, "lever": 0, "folk": [], "f": [0] * 5, "inntekt": 0, "brukt": 0, "trinn4": 0})
        row = [int(x) for x in people.split(",")]
        r["bygder"] += 1
        r["lever"] += row[-1] > 0
        r["folk"].append(row)
        last = re.findall(r"født (\d+) inn (\d+).*?døde (\d+) \(sult (\d+) kulde (\d+)", body)
        if last:
            r["f"] = [a + int(b) for a, b in zip(r["f"], last[-1])]
        m = re.search(r"inntekt (\d+) brukt (\d+)", body)
        r["inntekt"] += int(m[1])
        r["brukt"] += int(m[2])
        ranks = re.search(r"trinn nådd i år \[([^\]]*)\]", body)
        r["trinn4"] += len(ranks[1].split(",")) >= 4
    for seed, r in seeds.items():
        years = len(r["folk"][0]) - 1
        at = sorted({y for y in (0, 5, 12, 20, years) if y <= years})
        folk = {y: sum(row[y] for row in r["folk"]) for y in at}
        print(f"seed {seed}: {r['lever']}/{r['bygder']} lever, folk {folk}, født {r['f'][0]}, inn {r['f'][1]}, døde {r['f'][2]} "
              f"(sult {r['f'][3]}, kulde {r['f'][4]}), inntekt {r['inntekt']}, brukt {r['brukt']}, markedsbygd {r['trinn4']}")
        for k, v in (("lever", r["lever"]), ("bygder", r["bygder"]), ("folk", folk[years]), ("snittfolk", sum(map(sum, r["folk"])) / (years + 1)),
                     ("sult", r["f"][3]), ("kulde", r["f"][4]), ("inntekt", r["inntekt"]), ("trinn4", r["trinn4"])):
            tot[k] = tot.get(k, 0) + v
print("samlet:", ", ".join(f"{k} {v:.0f}" for k, v in tot.items()))
