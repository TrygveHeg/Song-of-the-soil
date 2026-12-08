#!/usr/bin/env python3
"""Lager plassholdergrafikk for objektene i dalkartet (M3): trær og steinblokker sett rett ovenfra.

Bruk: python tools/make_object_atlas.py game/assets/objects_atlas.png

Oppsett (brukes av game/shaders/objects.gdshader):
  4 kolonner: løvtre, bartre, bjørk, steinblokk (objekttype 1–4 → kolonne type−1)
  4 rader: størrelse 0–3, 4–7, 8–11, 12–15
  32×32 piksler per celle, gjennomsiktig bakgrunn. En celle dekker 3×3 ruter i dalen,
  slik at store kroner kan nå inn i naborutene.
Bare standardbiblioteket. Kan byttes mot Kenney-grafikk eller egne sprites i samme oppsett.
"""
import math
import struct
import sys
import zlib

CELL = 32
COLS, ROWS = 4, 4


def hash01(*v):
    h = 2166136261
    for x in v:
        h = ((h ^ (x & 0xFFFFFFFF)) * 16777619) & 0xFFFFFFFF
    h ^= h >> 13
    h = (h * 0x5BD1E995) & 0xFFFFFFFF
    return (h ^ (h >> 15)) / 0xFFFFFFFF


def shade(c, f):
    return tuple(max(0, min(255, int(round(ch * f)))) for ch in c)


def canopy(px, kind, row):
    """Tegner én celle i px (dict (x, y) → rgba)."""
    cx = cy = CELL / 2 - 0.5
    r = 5.0 + row * 3.3          # 5 … 14,9 piksler
    if kind == 2:                 # bjørk: mindre og glissen
        r *= 0.8
    base = {0: (92, 122, 62), 1: (46, 78, 52), 2: (138, 150, 78), 3: (128, 126, 120)}[kind]
    # Skygge mot sørøst (fast lys fra nordvest)
    for y in range(CELL):
        for x in range(CELL):
            d = math.hypot(x - cx - 1.5, y - cy - 1.5)
            if d < r * (0.95 if kind != 3 else 0.9):
                px[(x, y)] = (20, 24, 18, 90)
    for y in range(CELL):
        for x in range(CELL):
            dx, dy = x - cx, y - cy
            d = math.hypot(dx, dy)
            ang = math.atan2(dy, dx)
            if kind == 1:   # bartre: tagger i kanten
                edge = r * (0.82 + 0.18 * abs(math.cos(ang * 4.0)))
            elif kind == 3:  # stein: kantete
                edge = r * 0.75 * (0.85 + 0.15 * math.cos(ang * 3 + 1.0) + 0.06 * math.cos(ang * 7))
            else:            # løv og bjørk: klumpete
                edge = r * (0.88 + 0.12 * math.cos(ang * 5 + row))
            if d > edge:
                continue
            if kind == 2 and hash01(x, y, row, 7) < 0.18:
                continue     # glisne hull i bjørkekrona
            light = 1.0 + 0.35 * (-(dx + dy) / (r * 1.4))     # lysere mot nordvest
            if kind == 1:
                light *= 0.85 + 0.25 * ((d / max(edge, 1)) < 0.35)  # lys topp
            blot = 0.9 + 0.2 * hash01(x // 2, y // 2, kind, row)
            c = shade(base, light * blot)
            px[(x, y)] = c + (255,)


def write_png(path, w, h, rgba):
    raw = b"".join(b"\x00" + bytes(rgba[y * w * 4:(y + 1) * w * 4]) for y in range(h))
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 6, 0, 0, 0))
    png += chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(png)


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else "game/assets/objects_atlas.png"
    W, H = CELL * COLS, CELL * ROWS
    buf = bytearray(W * H * 4)
    for kind in range(COLS):
        for row in range(ROWS):
            px = {}
            canopy(px, kind, row)
            for (x, y), c in px.items():
                i = ((row * CELL + y) * W + kind * CELL + x) * 4
                buf[i:i + 4] = bytes(c)
    write_png(out, W, H, buf)
    print("skrev", out)


if __name__ == "__main__":
    main()
