"""M58: portrettets teksturer fra MakeHumans CC0-pakker (slik MPFB har dem) til game/portrait/textures.

    python tools/portrait/textures.py <mpfb/data>

Alt gjøres nøytralt, så Godot kan farge det: huden er delt på snittfargen i ansiktet, hår og klær er lyshet delt på snittet.
0,4 (lineært) i fila betyr «som snittet»; shaderne ganger med 2,5. Hårkortene til skjegget males her."""
from __future__ import annotations

import os
import sys

import numpy as np
from PIL import Image, ImageFilter

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "game", "portrait", "textures")
MID = 0.4
SKINS = {f"skin_{s}_{a}": f"skins/{n}_caucasian_{f}/{n}_lightskinned_{f}_diffuse.png"
         for s, f in (("male", "male"), ("female", "female"))
         for a, n in (("young", "young"), ("middle", "middleage"), ("old", "old"))}
HAIR = {n: f"hair/{n}/{n}_diffuse.png" for n in
        ("short01", "short02", "short04", "long01", "ponytail01")}
CLOTH = {"sweater": ("toigo_fisherman_sweater/shirt-knit.png", "toigo_fisherman_sweater/shirt-knit-NORM.png", 1.0),
         "shirt": ("male_casualsuit03/male_casualsuit03_diffuse.png", "male_casualsuit03/male_casualsuit03_normal.png", 0.25),
         "jacket": ("male_casualsuit05/male_casualsuit05_diffuse.png", "male_casualsuit05/male_casualsuit05_normal.png", 0.9),
         "blouse": ("female_elegantsuit01/female_elegantsuit01_diffuse.png", "female_elegantsuit01/female_elegantsuit01_normal.png", 0.25),
         "cap": ("joepal_xmas_cap/xmascap.png", None, 0.5)}
STRIPED = ("shirt", "jacket", "blouse")      # moderne skjortestriper tas bort


def lin(a):
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)


def srgb(a):
    a = np.clip(a, 0, 1)
    return np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055)


def load(path, size=None, mode="RGBA"):
    im = Image.open(path).convert(mode)
    if size and im.size != (size, size):
        im = im.resize((size, size), Image.LANCZOS)
    return np.asarray(im, np.float32) / 255


def blur(a, r):
    im = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255)).filter(ImageFilter.GaussianBlur(r))
    return np.asarray(im, np.float32) / 255


def save(a, name, **kw):
    im = Image.fromarray(np.uint8(np.clip(a, 0, 1) * 255 + 0.5))
    path = os.path.join(OUT, name)
    im.save(path, **kw)
    print(name, im.size, im.mode, os.path.getsize(path) // 1024, "kB")


def main():
    data = sys.argv[1]
    os.makedirs(OUT, exist_ok=True)
    for name, p in SKINS.items():
        a = lin(load(f"{data}/{p}", 2048, "RGB"))
        n = a.shape[0]
        face = a[int(n * .40):int(n * .62), int(n * .86):int(n * .95)].reshape(-1, 3)
        save(srgb(a / np.median(face, 0) * MID), name + ".jpg", quality=92)
    for name, p in HAIR.items():
        a = load(f"{data}/{p}", 1024)
        y = lin(a[..., :3]) @ np.array([.3, .5, .2], np.float32)
        al = a[..., 3]
        # Store fargeoverganger i teksturen tas bort; stråene og glansen blir igjen
        big = blur(np.sqrt(y) * al, 60) / np.maximum(blur(al, 60), 0.05)
        r = np.sqrt(y) / np.maximum(big, 0.04)
        r = 1 + (r - 1) * (0.75 / max(0.25, float(np.std(r[al > .5])) / 0.25) if np.std(r[al > .5]) > 0.25 else 0.9)
        g = srgb(np.clip(r, 0.25, 2.2) ** 1.5 * MID)
        save(np.stack([g, g, g, al], -1), f"hair_{name}.png")
    for k in ("001", "006", "008", "009", "010", "012"):
        a = load(f"{data}/eyebrows/eyebrow{k}/eyebrow{k}.png", 512)
        save(np.stack([np.full(a.shape[:2], float(srgb(np.float32(MID))), np.float32)] * 3 + [a[..., 3]], -1), f"brow{k}.png")
    a = load(f"{data}/eyelashes/eyelashes01/eyelashes01.png", 512)
    save(np.stack([np.full(a.shape[:2], float(srgb(np.float32(MID))), np.float32)] * 3 + [a[..., 3]], -1), "lashes.png")
    for name, (p, normal, keep) in CLOTH.items():
        path = f"{data}/clothes/{p}"
        if not os.path.exists(path):
            print("MANGLER", path, os.listdir(os.path.dirname(path)))
            continue
        y = lin(load(path, 1024, "RGB")) @ np.array([.3, .5, .2], np.float32)
        if name in STRIPED:                  # tynne lyse striper forsvinner når hver piksel får det mørkeste i nærheten
            im = Image.fromarray(np.uint8(np.clip(srgb(y), 0, 1) * 255))
            im = im.filter(ImageFilter.MinFilter(9)).filter(ImageFilter.MaxFilter(9)).filter(ImageFilter.GaussianBlur(3))
            y = lin(np.asarray(im, np.float32) / 255)
        med = float(np.median(y[y > 0.01]))
        save(srgb((1 + (y / med - 1) * keep) * MID), f"cloth_{name}.jpg", quality=90)
        if normal:
            save(load(f"{data}/clothes/{normal}", 1024, "RGB"), f"cloth_{name}_n.jpg", quality=92)


if __name__ == "__main__":
    main()
