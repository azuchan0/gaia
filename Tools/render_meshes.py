"""
Projet GAIA - Planches d'illustration des meshs (dossier artistique), sans moteur 3D.

Lit les .obj de SourceArt (kit de creatures + vegetation L-system), les projette en vue 3/4 et les
rasterise avec un ombrage plat (algorithme du peintre). Sortie : Docs/img/kit_creatures.png et
Docs/img/vegetation.png.

Usage : python Tools/render_meshes.py
"""
import glob
import math
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = os.path.join(ROOT, "Docs", "img")
LIGHT = (0.45, -0.35, 0.82)


def load_obj(path):
    """Retourne sommets (repere Unreal), couleurs et triangles. Convention d'ecriture : (X, -Y, Z)."""
    verts, cols, tris = [], [], []
    with open(path, encoding="utf-8") as f:
        for line in f:
            p = line.split()
            if not p:
                continue
            if p[0] == "v":
                x, y, z = float(p[1]), -float(p[2]), float(p[3])
                verts.append((x, y, z))
                cols.append(tuple(float(c) for c in p[4:7]) if len(p) >= 7 else (1.0, 1.0, 1.0))
            elif p[0] == "f":
                tris.append(tuple(int(t.split("/")[0]) - 1 for t in p[1:4]))
    return verts, cols, tris


def render(path, size, tint=None, yaw=35.0, pitch=22.0, bg=(244, 241, 232), stretch=(1.0, 1.0, 1.0)):
    verts, cols, tris = load_obj(path)
    verts = [(x * stretch[0], y * stretch[1], z * stretch[2]) for x, y, z in verts]
    cy, sy = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    cp, sp = math.cos(math.radians(pitch)), math.sin(math.radians(pitch))

    def view(v):
        x, y, z = v
        # rotation autour de Z puis inclinaison : ecran (u vers la droite, w vers le haut, d profondeur)
        x1, y1 = x * cy - y * sy, x * sy + y * cy
        d = x1 * cp + z * sp
        w = -x1 * sp + z * cp
        return (y1, w, d)

    pv = [view(v) for v in verts]
    us = [p[0] for p in pv]; ws = [p[1] for p in pv]
    span = max(max(us) - min(us), max(ws) - min(ws)) or 1.0
    scale = size * 0.82 / span
    cu, cw = (max(us) + min(us)) / 2, (max(ws) + min(ws)) / 2

    def screen(p):
        return (size / 2 + (p[0] - cu) * scale, size / 2 - (p[1] - cw) * scale)

    img = Image.new("RGB", (size, size), bg)
    draw = ImageDraw.Draw(img)
    faces = []
    for a, b, c in tris:
        A, B, C = verts[a], verts[b], verts[c]
        n = ((C[1] - A[1]) * (B[2] - A[2]) - (C[2] - A[2]) * (B[1] - A[1]),
             (C[2] - A[2]) * (B[0] - A[0]) - (C[0] - A[0]) * (B[2] - A[2]),
             (C[0] - A[0]) * (B[1] - A[1]) - (C[1] - A[1]) * (B[0] - A[0]))
        ln = math.sqrt(sum(k * k for k in n)) or 1.0
        n = tuple(k / ln for k in n)
        lam = 0.35 + 0.65 * abs(sum(n[i] * LIGHT[i] for i in range(3)))
        col = [(cols[a][i] + cols[b][i] + cols[c][i]) / 3 for i in range(3)]
        if tint:
            col = [tint[i] * (0.45 + 0.55 * col[i]) for i in range(3)]
        rgb = tuple(int(max(0, min(1, k * lam)) ** (1 / 1.25) * 255) for k in col)
        depth = (pv[a][2] + pv[b][2] + pv[c][2]) / 3
        faces.append((depth, [screen(pv[a]), screen(pv[b]), screen(pv[c])], rgb))
    for _, poly, rgb in sorted(faces, key=lambda f: -f[0]):
        draw.polygon(poly, fill=rgb, outline=rgb)
    return img


def sheet(files, cols, cell, title_font, tint_fn, out_name, label_fn, stretch_fn=lambda f: (1.0, 1.0, 1.0)):
    rows = math.ceil(len(files) / cols)
    sheet_img = Image.new("RGB", (cols * cell, rows * (cell + 34)), (244, 241, 232))
    d = ImageDraw.Draw(sheet_img)
    for i, f in enumerate(files):
        img = render(f, cell, tint=tint_fn(f), stretch=stretch_fn(f))
        x, y = (i % cols) * cell, (i // cols) * (cell + 34)
        sheet_img.paste(img, (x, y))
        d.text((x + cell / 2, y + cell + 8), label_fn(f), fill=(40, 52, 44), font=title_font, anchor="mt")
    sheet_img.save(os.path.join(OUT, out_name))
    print("ecrit", out_name)


def main():
    os.makedirs(OUT, exist_ok=True)
    try:
        font = ImageFont.truetype("arial.ttf", 18)
    except OSError:
        font = ImageFont.load_default()
    tints = {"Body": (0.55, 0.72, 0.45), "Head": (0.55, 0.72, 0.45), "Eye": (0.2, 0.2, 0.2),
             "Leg": (0.55, 0.72, 0.45), "Horn": (0.85, 0.8, 0.65), "Spike": (0.75, 0.55, 0.35),
             "Mandible": (0.6, 0.25, 0.2), "Wing": (0.6, 0.75, 0.9), "Fin": (0.3, 0.6, 0.85),
             "FinDorsal": (0.3, 0.6, 0.85), "Gland": (0.55, 0.85, 0.2), "Club": (0.5, 0.4, 0.35),
             "TailSegment": (0.55, 0.72, 0.45), "Shell": (0.55, 0.45, 0.3), "Moss": (0.3, 0.6, 0.2),
             "Lichen": (0.6, 0.65, 0.4)}
    kit = sorted(glob.glob(os.path.join(ROOT, "SourceArt", "Creatures", "*.obj")))
    piece = lambda f: os.path.basename(f)[len("SM_Gaia_"):-4]
    # Proportions dans le rig (echelles de GaiaDefaults.cpp, normalisees) : les pieces plates le redeviennent.
    stretch = {"Body": (1.1, 0.8, 0.7), "Leg": (0.4, 0.4, 1), "Horn": (0.34, 0.34, 1), "Spike": (0.4, 0.4, 1),
               "Mandible": (1, 0.2, 0.2), "Wing": (0.8, 1, 0.06), "Fin": (1, 0.85, 0.08),
               "FinDorsal": (1, 0.1, 0.9), "TailSegment": (0.2, 0.2, 1), "Shell": (0.95, 0.8, 0.35),
               "Moss": (1, 0.8, 0.36), "Lichen": (1, 0.8, 0.32)}
    sheet(kit, 4, 260, font, lambda f: tints.get(piece(f), (0.7, 0.7, 0.7)), "kit_creatures.png", piece,
          lambda f: stretch.get(piece(f), (1.0, 1.0, 1.0)))
    veg = sorted(glob.glob(os.path.join(ROOT, "SourceArt", "Vegetation", "*.obj")))
    plant = lambda f: os.path.basename(f)[len("SM_Gaia_Plant_"):-4]
    sheet(veg, 4, 360, font, lambda f: None, "vegetation.png", plant)


if __name__ == "__main__":
    main()
