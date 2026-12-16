"""
Projet GAIA - Kit modulaire de creatures (genere procéduralement, aucun logiciel 3D requis).

Chaque piece respecte l'encombrement de la forme du moteur qu'elle remplace (sphere / cylindre / cone /
cube de 100 cm, pivot au centre) : les offsets et echelles du rig commun (GaiaDefaults.cpp) restent valides
et le projet fonctionne aussi sans le kit (repli sur /Engine/BasicShapes).

Sortie : SourceArt/Creatures/SM_Gaia_<Piece>.obj, importes par Tools/unreal_setup_assets.py.
Coordonnees construites en repere Unreal (X avant, Y droite, Z haut, cm) puis ecrites (X, -Y, Z) :
l'importeur OBJ d'Unreal (Interchange) inverse seulement Y (changement de main). Meme regle que
AGaiaFloraManager::ExportSpeciesMeshes, verifiee sur les boites englobantes apres import.

Les couleurs par sommet portent une occlusion ambiante simplifiee (ventre et creux plus sombres) :
le materiau M_GaiaCreature multiplie la couleur d'espece / de mutation par ce masque.

Usage : python Tools/gen_creature_kit.py
"""
import math
import os
import random

OUT_DIR = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "SourceArt", "Creatures")


# --------------------------------------------------------------------------------------------
# Petite algebre vectorielle
# --------------------------------------------------------------------------------------------
def add(a, b): return (a[0] + b[0], a[1] + b[1], a[2] + b[2])
def sub(a, b): return (a[0] - b[0], a[1] - b[1], a[2] - b[2])
def mul(a, s): return (a[0] * s, a[1] * s, a[2] * s)
def dot(a, b): return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
def cross(a, b): return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])
def length(a): return math.sqrt(dot(a, a))
def norm(a):
    l = length(a)
    return (a[0] / l, a[1] / l, a[2] / l) if l > 1e-9 else (0.0, 0.0, 1.0)
def lerp(a, b, t): return a + (b - a) * t
def smooth(t): t = max(0.0, min(1.0, t)); return t * t * (3 - 2 * t)


class Mesh:
    """Geometrie indexee ; AddTriangle oriente chaque face vers l'exterieur (meme regle que FGaiaMeshData)."""

    def __init__(self):
        self.v, self.c, self.uv, self.t = [], [], [], []

    def vert(self, p, shade=1.0, uv=(0.0, 0.0)):
        self.v.append(p)
        self.c.append(shade)
        self.uv.append(uv)
        return len(self.v) - 1

    def tri(self, a, b, c, outward):
        A, B, C = self.v[a], self.v[b], self.v[c]
        n = cross(sub(C, A), sub(B, A))  # normale visible en convention Unreal (cf. GaiaLSystem.cpp)
        if dot(n, outward) < 0:
            b, c = c, b
        self.t.append((a, b, c))

    def quad(self, a, b, c, d, outward):
        self.tri(a, b, c, outward)
        self.tri(a, c, d, outward)

    def normals(self):
        acc = [(0.0, 0.0, 0.0)] * len(self.v)
        for a, b, c in self.t:
            A, B, C = self.v[a], self.v[b], self.v[c]
            n = cross(sub(C, A), sub(B, A))
            for i in (a, b, c):
                acc[i] = add(acc[i], n)
        return [norm(n) for n in acc]

    def write_obj(self, path, comment):
        ns = self.normals()
        lines = [f"# Projet GAIA - {comment}", f"# {len(self.v)} sommets, {len(self.t)} triangles"]
        for (x, y, z), s in zip(self.v, self.c):
            lines.append(f"v {x:.3f} {-y:.3f} {z:.3f} {s:.4f} {s:.4f} {s:.4f}")
        for u, w in self.uv:
            lines.append(f"vt {u:.4f} {w:.4f}")
        for x, y, z in ns:
            lines.append(f"vn {x:.4f} {-y:.4f} {z:.4f}")
        for a, b, c in self.t:
            a, b, c = a + 1, b + 1, c + 1
            lines.append(f"f {a}/{a}/{a} {c}/{c}/{c} {b}/{b}/{b}")
        with open(path, "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")


# --------------------------------------------------------------------------------------------
# Primitives generatrices
# --------------------------------------------------------------------------------------------
def radial(radius_fn, rings=18, segments=28, shade_fn=None, center=(0.0, 0.0, 0.0)):
    """Surface etoilee : rayon r(direction) sur une sphere lat-long (corps, tetes, glandes...)."""
    m = Mesh()
    grid = []
    for i in range(rings + 1):
        theta = math.pi * i / rings  # 0 = haut
        row = []
        for j in range(segments + (0 if i in (0, rings) else 0)):
            phi = 2 * math.pi * j / segments
            d = (math.sin(theta) * math.cos(phi), math.sin(theta) * math.sin(phi), math.cos(theta))
            r = radius_fn(d)
            p = add(center, mul(d, r))
            s = shade_fn(d, p) if shade_fn else 0.55 + 0.45 * smooth(d[2] * 0.5 + 0.6)
            row.append(m.vert(p, s, (j / segments, i / rings)))
        grid.append(row)
    for i in range(rings):
        for j in range(segments):
            j2 = (j + 1) % segments
            a, b, c, d_ = grid[i][j], grid[i][j2], grid[i + 1][j2], grid[i + 1][j]
            mid = mul(add(add(m.v[a], m.v[b]), add(m.v[c], m.v[d_])), 0.25)
            out = sub(mid, center)
            if i == 0:
                m.tri(a, c, d_, out)
            elif i == rings - 1:
                m.tri(a, b, c, out)
            else:
                m.quad(a, b, c, d_, out)
    return m


def lathe(spine_fn, radius_fn, steps=16, sides=10, cap_bottom=True, cap_top=False, shade_fn=None):
    """Tube le long d'une colonne vertebrale courbe (pattes, cornes, queue). t in [0,1]."""
    m = Mesh()
    rings = []
    for i in range(steps + 1):
        t = i / steps
        c = spine_fn(t)
        c2 = spine_fn(min(1.0, t + 0.01)) if t < 1 else c
        c1 = spine_fn(max(0.0, t - 0.01)) if t > 0 else c
        tangent = norm(sub(c2, c1))
        ref = (1.0, 0.0, 0.0) if abs(tangent[0]) < 0.9 else (0.0, 1.0, 0.0)
        u = norm(cross(tangent, ref))
        w = cross(tangent, u)
        r = radius_fn(t)
        ring = []
        for k in range(sides):
            a = 2 * math.pi * k / sides
            d = add(mul(u, math.cos(a)), mul(w, math.sin(a)))
            p = add(c, mul(d, r))
            s = shade_fn(t, d) if shade_fn else 0.6 + 0.4 * t
            ring.append(m.vert(p, s, (k / sides, t)))
        rings.append((ring, c))
    for i in range(steps):
        (r0, c0), (r1, c1) = rings[i], rings[i + 1]
        for k in range(sides):
            k2 = (k + 1) % sides
            mid = mul(add(m.v[r0[k]], m.v[r1[k2]]), 0.5)
            m.quad(r0[k], r0[k2], r1[k2], r1[k], sub(mid, mul(add(c0, c1), 0.5)))
    for flag, idx, sign in ((cap_bottom, 0, -1), (cap_top, steps, 1)):
        if flag:
            ring, c = rings[idx]
            tip = spine_fn(idx / steps)
            ci = m.vert(tip, 0.5)
            axis = norm(sub(spine_fn(1.0), spine_fn(0.0)))
            for k in range(len(ring)):
                m.tri(ci, ring[k], ring[(k + 1) % len(ring)], mul(axis, sign))
    return m


def slab(outline, thickness, plane="xy", shade_mid=0.95, shade_edge=0.6, bulge=0.0):
    """Extrusion d'un contour 2D (ailes, nageoires, mandibules, lichen). bulge bombe le centre."""
    m = Mesh()
    n = len(outline)
    cx = sum(p[0] for p in outline) / n
    cy = sum(p[1] for p in outline) / n

    def place(a, b, h):
        return {"xy": (a, b, h), "xz": (a, h, b), "yz": (h, a, b)}[plane]

    up = place(0, 0, 1)
    top, bot = [], []
    for (a, b) in outline:
        top.append(m.vert(place(a, b, thickness / 2), shade_edge, (a / 100 + 0.5, b / 100 + 0.5)))
        bot.append(m.vert(place(a, b, -thickness / 2), shade_edge * 0.8, (a / 100 + 0.5, b / 100 + 0.5)))
    ct = m.vert(place(cx, cy, thickness / 2 + bulge), shade_mid, (0.5, 0.5))
    cb = m.vert(place(cx, cy, -thickness / 2 - bulge * 0.5), shade_mid * 0.8, (0.5, 0.5))
    for i in range(n):
        j = (i + 1) % n
        m.tri(ct, top[i], top[j], up)
        m.tri(cb, bot[i], bot[j], mul(up, -1))
        a, b = outline[i], outline[j]
        edge_out = place(b[1] - a[1], -(b[0] - a[0]), 0)
        # orientation exterieure de l'arete : on verifie avec le centre du contour
        mid = ((a[0] + b[0]) / 2 - cx, (a[1] + b[1]) / 2 - cy)
        if (b[1] - a[1]) * mid[0] + (-(b[0] - a[0])) * mid[1] < 0:
            edge_out = mul(edge_out, -1)
        m.quad(top[i], top[j], bot[j], bot[i], edge_out)
    return m


def merge(*meshes):
    out = Mesh()
    for m in meshes:
        base = len(out.v)
        out.v += m.v
        out.c += m.c
        out.uv += m.uv
        out.t += [(a + base, b + base, c + base) for a, b, c in m.t]
    return out


def clamp_radius(p, rmax=50.0):
    l = length(p)
    return mul(p, rmax / l) if l > rmax else p


# --------------------------------------------------------------------------------------------
# Pieces du kit
# --------------------------------------------------------------------------------------------
def body():
    """Tronc : poitrail large, croupe, crete dorsale et ventre aplati (remplace la sphere du corps)."""
    def r(d):
        x, y, z = d
        base = 44.0
        base += 4.0 * smooth(x * 0.8 + 0.3)                 # poitrail
        base += 6.0 * math.exp(-(y * y) / 0.012) * max(0.0, z) ** 1.5   # crete dorsale
        base -= 7.0 * max(0.0, -z) ** 2                      # ventre plat
        base += 2.0 * math.sin(6 * math.atan2(y, x)) * max(0.0, z)      # cotes
        return min(base, 50.0)

    def shade(d, p):
        x, y, z = d
        ao = 0.45 + 0.55 * smooth(z * 0.6 + 0.55)
        stripes = 0.9 + 0.1 * math.cos(9 * math.atan2(y, x)) if z > 0.2 else 1.0
        return ao * stripes
    return radial(r, rings=22, segments=36, shade_fn=shade)


def head():
    """Tete avec museau vers +X et machoire ; les yeux du rig restent en (40, +-20, 20)."""
    def r(d):
        x, y, z = d
        base = 42.0
        snout = smooth((x - 0.2) / 0.8) * (1.0 - smooth((z - 0.1) / 0.5))
        base += 10.0 * snout
        base += 3.0 * math.exp(-((z - 0.75) ** 2) / 0.03) * math.exp(-(y * y) / 0.05)  # front
        base -= 4.0 * max(0.0, -z) ** 2 * (1 - snout)
        return min(base, 50.0)

    def shade(d, p):
        x, y, z = d
        mouth = 1.0 - 0.45 * math.exp(-((z + 0.05) ** 2) / 0.004) * smooth(x * 2)
        return (0.5 + 0.5 * smooth(z * 0.6 + 0.6)) * mouth
    return radial(r, rings=20, segments=32, shade_fn=shade)


def eye():
    def shade(d, p):
        return 1.0 if d[0] > 0.75 else 0.35  # reflet clair devant
    return radial(lambda d: 50.0 - 4.0 * max(0.0, -d[0]), rings=10, segments=16, shade_fn=shade)


def leg():
    """Patte : cuisse, genou, canon fin et sabot (cylindre z in [-50, 50])."""
    def spine(t):
        return (6.0 * math.sin(t * math.pi) - 3.0, 0.0, 50.0 - 100.0 * t)

    def rad(t):
        thigh = lerp(48.0, 30.0, smooth(t / 0.45))
        knee = 6.0 * math.exp(-((t - 0.5) ** 2) / 0.003)
        hoof = 16.0 * smooth((t - 0.86) / 0.12)
        return thigh + knee + hoof if t < 0.98 else 40.0
    return lathe(spine, rad, steps=20, sides=12, cap_bottom=True, cap_top=True,
                 shade_fn=lambda t, d: (0.85 - 0.35 * t) * (0.6 if t > 0.88 else 1.0))


def horn():
    """Corne annelee et recourbee (cone : base z=-50, pointe z=+50)."""
    def spine(t):
        return (-14.0 * t * t, 0.0, -50.0 + 100.0 * t)

    def rad(t):
        return 48.0 * (1 - t) ** 1.1 * (1.0 + 0.06 * math.sin(t * 40)) + 0.5
    return lathe(spine, rad, steps=24, sides=10, cap_bottom=True,
                 shade_fn=lambda t, d: 0.55 + 0.45 * t)


def spike():
    rng = random.Random(7)
    def spine(t):
        return (3.0 * math.sin(t * 2.5), 0.0, -50.0 + 100.0 * t)

    def rad(t):
        return 50.0 * (1 - t) ** 1.4 + 0.3
    m = lathe(spine, rad, steps=10, sides=5, cap_bottom=True, shade_fn=lambda t, d: 0.5 + 0.5 * t)
    m.v = [clamp_radius((x + rng.uniform(-1.5, 1.5), y + rng.uniform(-1.5, 1.5), z), 70) for x, y, z in m.v]
    return m


def mandible():
    """Mandibule en faux, allongee en X (cube etire 0.3 x 0.06 x 0.06)."""
    outline = []
    for i in range(14):
        t = i / 13
        outline.append((-50 + 100 * t, -20 + 35 * math.sin(t * math.pi * 0.9) * (1 - t * 0.3)))
    for i in range(13, -1, -1):
        t = i / 13
        outline.append((-50 + 100 * t, -50 + 30 * math.sin(t * math.pi * 0.9) + 40 * t * t))
    return slab(outline, 70, plane="xy", shade_mid=0.95, shade_edge=0.55)


def wing():
    """Aile membraneuse en eventail (plan XY, epaisseur en Z), festonnee au bord de fuite."""
    outline = []
    n = 24
    for i in range(n):
        a = 2 * math.pi * i / n
        r = 48.0 * (0.75 + 0.25 * math.cos(a))
        if math.sin(a) < 0:
            r *= 0.85 + 0.15 * abs(math.sin(a * 5))  # festons
        outline.append((r * math.cos(a), max(-50, min(50, r * math.sin(a) * 1.05))))
    return slab(outline, 60, plane="xy", shade_mid=1.0, shade_edge=0.7, bulge=15)


def fin_flat():
    outline = [(50, 0), (20, 35), (-30, 50), (-50, 30), (-38, 0), (-50, -30), (-30, -50), (20, -35)]
    return slab(outline, 60, plane="xy", shade_mid=1.0, shade_edge=0.65, bulge=10)


def fin_dorsal():
    """Nageoire dorsale (plan XZ) : bord d'attaque droit, rayons epineux."""
    outline = [(50, -50), (30, 0), (5, 40), (-15, 50), (-30, 30), (-38, 10), (-50, -50)]
    return slab(outline, 60, plane="xz", shade_mid=1.0, shade_edge=0.6, bulge=10)


def gland():
    rng = random.Random(3)
    bumps = [norm((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1))) for _ in range(7)]
    def r(d):
        b = sum(math.exp(-(1 - dot(d, k)) * 25) for k in bumps)
        return min(50.0, 40.0 + 10.0 * b)
    return radial(r, rings=14, segments=22, shade_fn=lambda d, p: 0.6 + 0.4 * smooth((length(p) - 40) / 10))


def club():
    bumps = []
    golden = math.pi * (3 - math.sqrt(5))
    for i in range(10):
        z = 1 - 2 * (i + 0.5) / 10
        rr = math.sqrt(1 - z * z)
        bumps.append((rr * math.cos(golden * i), rr * math.sin(golden * i), z))
    def r(d):
        best = max(dot(d, k) for k in bumps)
        return 34.0 + 16.0 * max(0.0, (best - 0.85) / 0.15) ** 2
    return radial(r, rings=20, segments=32, shade_fn=lambda d, p: 0.45 + 0.55 * smooth((length(p) - 34) / 16))


def tail_segment():
    def spine(t):
        return (0.0, 0.0, 50.0 - 100.0 * t)

    def rad(t):
        return lerp(48.0, 26.0, t) * (0.9 + 0.1 * math.cos(t * math.pi * 10))
    return lathe(spine, rad, steps=30, sides=12, cap_bottom=True, cap_top=True,
                 shade_fn=lambda t, d: 0.65 + 0.3 * math.cos(t * math.pi * 10) * 0.5 + 0.2 * d[2])


def shell():
    """Carapace a plaques hexagonales (sphere aplatie par l'echelle du rig)."""
    def plate(d):
        x, y, z = d
        theta = math.acos(max(-1, min(1, z)))
        phi = math.atan2(y, x)
        row = theta * 5 / math.pi
        off = 0.5 if int(row) % 2 else 0.0
        col = phi * 7 / math.pi + off
        fx, fy = row - math.floor(row), col - math.floor(col)
        edge = min(fx, 1 - fx, fy, 1 - fy)
        return smooth(edge / 0.18)

    def r(d):
        return 44.0 + 6.0 * plate(d) * (0.4 + 0.6 * max(0.0, d[2]))

    def shade(d, p):
        return (0.35 + 0.65 * plate(d)) * (0.55 + 0.45 * smooth(d[2] + 0.3))
    return radial(r, rings=32, segments=48, shade_fn=shade)


def moss():
    rng = random.Random(11)
    blobs = [(norm((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-0.2, 1))), rng.uniform(4, 9)) for _ in range(18)]
    def r(d):
        v = 38.0 + sum(h * math.exp(-(1 - dot(d, k)) * 14) for k, h in blobs)
        return min(50.0, v)
    return radial(r, rings=18, segments=30, shade_fn=lambda d, p: 0.5 + 0.5 * smooth((length(p) - 38) / 12))


def lichen():
    rng = random.Random(5)
    outline = []
    n = 20
    for i in range(n):
        a = 2 * math.pi * i / n
        rr = 42 + rng.uniform(-10, 8)
        outline.append((max(-50, min(50, rr * math.cos(a))), max(-50, min(50, rr * math.sin(a)))))
    return slab(outline, 50, plane="xy", shade_mid=1.0, shade_edge=0.55, bulge=20)


PIECES = {
    "Body": (body, "tronc du rig commun (remplace Sphere)"),
    "Head": (head, "tete du rig commun (remplace Sphere)"),
    "Eye": (eye, "oeil (remplace Sphere)"),
    "Leg": (leg, "patte du rig commun et mutation Longues pattes (remplace Cylinder)"),
    "Horn": (horn, "mutation Cornes (remplace Cone)"),
    "Spike": (spike, "mutation Epines dorsales (remplace Cone)"),
    "Mandible": (mandible, "mutation Mandibules (remplace Cube)"),
    "Wing": (wing, "mutation Ailes vestigiales (remplace Cube)"),
    "Fin": (fin_flat, "mutation Nageoires, pectorales (remplace Cube)"),
    "FinDorsal": (fin_dorsal, "mutation Nageoires, dorsale (remplace Cube)"),
    "Gland": (gland, "mutation Glandes a venin (remplace Sphere)"),
    "Club": (club, "mutation Queue massue, massue (remplace Sphere)"),
    "TailSegment": (tail_segment, "mutation Queue massue, queue (remplace Cylinder)"),
    "Shell": (shell, "mutation Carapace (remplace Sphere)"),
    "Moss": (moss, "mutation Mousse symbiotique (remplace Sphere)"),
    "Lichen": (lichen, "mutation Camouflage lichen (remplace Cube)"),
}


def main():
    os.makedirs(OUT_DIR, exist_ok=True)
    for name, (fn, desc) in PIECES.items():
        m = fn()
        path = os.path.join(OUT_DIR, f"SM_Gaia_{name}.obj")
        m.write_obj(path, f"kit creature : {name} - {desc}")
        xs = [p[0] for p in m.v]; ys = [p[1] for p in m.v]; zs = [p[2] for p in m.v]
        print(f"{name:12s} {len(m.v):5d} v {len(m.t):5d} t  X[{min(xs):6.1f},{max(xs):6.1f}] "
              f"Y[{min(ys):6.1f},{max(ys):6.1f}] Z[{min(zs):6.1f},{max(zs):6.1f}]")


if __name__ == "__main__":
    main()
