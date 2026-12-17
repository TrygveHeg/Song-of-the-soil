"""Fetch the MakeHuman targets the portrait's keys are made of (CC0; see
art/portrait/makehuman/SOURCES.md). Run once; the files are checked in.

    python tools/portrait/fetch_makehuman.py

Only numbers are read from them (tools/portrait/makehuman.py read_target).
"""
from __future__ import annotations

import os
import sys
import urllib.request

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.path.insert(0, ROOT)

from tools.portrait.makehuman import SOURCE, targets_needed   # noqa: E402

RAW = "https://raw.githubusercontent.com/makehumancommunity/makehuman/master/makehuman/data/targets/"


def remote_path(name: str) -> str:
    """Our file name -> its path under MakeHuman's data/targets."""
    if name.startswith("expression-"):
        return "expression/units/caucasian/" + name[len("expression-"):]
    if name.startswith("caucasian-"):
        return "macrodetails/" + name
    group = name.split("-")[1] if name.startswith(("l-", "r-")) else name.split("-")[0]
    group = {"eye": "eyes", "ear": "ears", "eyebrows": "eyebrows"}.get(group, group)
    return f"{group}/{name}"


def main() -> int:
    os.makedirs(os.path.join(SOURCE, "targets"), exist_ok=True)
    got = 0
    for name in sorted(targets_needed()):
        path = os.path.join(SOURCE, "targets", f"{name}.target")
        if os.path.exists(path):
            continue
        url = RAW + remote_path(name) + ".target"
        req = urllib.request.Request(url, headers={"User-Agent": "portrait-fetch"})
        with urllib.request.urlopen(req, timeout=60) as r:
            data = r.read()
        with open(path, "wb") as fh:
            fh.write(data)
        got += 1
        print("fetched", name)
    print(f"{got} fetched")
    return 0


if __name__ == "__main__":
    sys.exit(main())
