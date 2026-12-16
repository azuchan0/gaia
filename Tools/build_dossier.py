"""
Projet GAIA - Generation du dossier artistique (PDF A4, ~14 pages) a partir des donnees du projet.

Entrees : Saved/Gaia/Captures (Tools/capture_session.ps1), Docs/data (CSV d'evolution, exports du monde),
          Docs/img (planches de Tools/render_meshes.py).
Sortie  : Docs/Dossier_artistique_GAIA.pdf (+ captures compressees dans Docs/img/captures).

Usage : python Tools/build_dossier.py
"""
import csv
import glob
import os
from collections import defaultdict

from PIL import Image
from reportlab.graphics.charts.lineplots import LinePlot
from reportlab.graphics.shapes import Drawing, Line, Rect, String
from reportlab.graphics.widgets.markers import makeMarker
from reportlab.lib import colors
from reportlab.lib.enums import TA_CENTER, TA_JUSTIFY
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.units import cm
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont
from reportlab.platypus import (BaseDocTemplate, Frame, Image as RLImage, KeepTogether, NextPageTemplate,
                                PageBreak, PageTemplate, Paragraph, Spacer, Table, TableStyle)

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
DOCS = os.path.join(ROOT, "Docs")
IMG = os.path.join(DOCS, "img")
CAP_OUT = os.path.join(IMG, "captures")
DATA = os.path.join(DOCS, "data")
CAPTURES = os.path.join(ROOT, "Saved", "Gaia", "Captures")
OUT_PDF = os.path.join(DOCS, "Dossier_artistique_GAIA.pdf")

# ---------------------------------------------------------------- Identite visuelle
FONTS = "C:/Windows/Fonts"
pdfmetrics.registerFont(TTFont("Body", os.path.join(FONTS, "segoeui.ttf")))
pdfmetrics.registerFont(TTFont("Body-Bold", os.path.join(FONTS, "segoeuib.ttf")))
pdfmetrics.registerFont(TTFont("Body-Italic", os.path.join(FONTS, "segoeuii.ttf")))
pdfmetrics.registerFont(TTFont("Serif", os.path.join(FONTS, "georgia.ttf")))
pdfmetrics.registerFont(TTFont("Serif-Bold", os.path.join(FONTS, "georgiab.ttf")))
pdfmetrics.registerFont(TTFont("Serif-Italic", os.path.join(FONTS, "georgiai.ttf")))
pdfmetrics.registerFont(TTFont("Mono", os.path.join(FONTS, "consola.ttf")))
pdfmetrics.registerFontFamily("Body", normal="Body", bold="Body-Bold", italic="Body-Italic", boldItalic="Body-Bold")
pdfmetrics.registerFontFamily("Serif", normal="Serif", bold="Serif-Bold", italic="Serif-Italic", boldItalic="Serif-Bold")

INK = colors.HexColor("#1f2a24")
MUTED = colors.HexColor("#5b6660")
MOSS = colors.HexColor("#2f5d3a")
PAPER = colors.HexColor("#f4f1e8")
RULE = colors.HexColor("#c9c4b4")
TINT = colors.HexColor("#e6ecdf")
# Palette categorielle validee (dataviz, slots 1-3, fond clair)
SERIES = {"Paturon": colors.HexColor("#257de0"), "Croc": colors.HexColor("#f47230"), "Colosse": colors.HexColor("#00b894")}
SPECIES_LABEL = {"Paturon": "Pâturon", "Croc": "Croc", "Colosse": "Colosse"}

S = {
    "h1": ParagraphStyle("h1", fontName="Serif-Bold", fontSize=22, leading=27, textColor=MOSS, spaceAfter=4),
    "kicker": ParagraphStyle("kicker", fontName="Body-Bold", fontSize=8.5, leading=11, textColor=MUTED, spaceAfter=2),
    "h2": ParagraphStyle("h2", fontName="Serif-Bold", fontSize=13, leading=17, textColor=INK, spaceBefore=8, spaceAfter=4),
    "body": ParagraphStyle("body", fontName="Body", fontSize=9.6, leading=14, textColor=INK, alignment=TA_JUSTIFY, spaceAfter=6),
    "small": ParagraphStyle("small", fontName="Body", fontSize=8.2, leading=11, textColor=MUTED),
    "caption": ParagraphStyle("caption", fontName="Body-Italic", fontSize=8, leading=10.5, textColor=MUTED, spaceBefore=3, spaceAfter=8),
    "quote": ParagraphStyle("quote", fontName="Serif-Italic", fontSize=12, leading=17, textColor=MOSS, alignment=TA_CENTER),
    "cell": ParagraphStyle("cell", fontName="Body", fontSize=8.2, leading=10.5, textColor=INK),
    "cellb": ParagraphStyle("cellb", fontName="Body-Bold", fontSize=8.2, leading=10.5, textColor=colors.white),
    "mono": ParagraphStyle("mono", fontName="Mono", fontSize=8, leading=10.5, textColor=INK),
}
PAGE_W, PAGE_H = A4
MARGIN = 1.8 * cm
CONTENT_W = PAGE_W - 2 * MARGIN


def P(text, style="body"):
    return Paragraph(text, S[style])


def table(rows, widths, header=True):
    data = [[Paragraph(str(c), S["cellb" if header and r == 0 else "cell"]) for c in row] for r, row in enumerate(rows)]
    t = Table(data, colWidths=widths, repeatRows=1 if header else 0)
    style = [("VALIGN", (0, 0), (-1, -1), "TOP"),
             ("LINEBELOW", (0, 0), (-1, -1), 0.4, RULE),
             ("TOPPADDING", (0, 0), (-1, -1), 3), ("BOTTOMPADDING", (0, 0), (-1, -1), 3)]
    if header:
        style += [("BACKGROUND", (0, 0), (-1, 0), MOSS)]
    t.setStyle(TableStyle(style))
    return t


def picture(path, width, max_h=None):
    with Image.open(path) as im:
        w, h = im.size
    height = width * h / w
    if max_h and height > max_h:
        width, height = width * max_h / height, max_h
    return RLImage(path, width=width, height=height)


def figure(path, width, caption, max_h=None):
    return KeepTogether([picture(path, width, max_h), P(caption, "caption")])


def grid(paths, cols, width, gap=4):
    cell_w = (width - gap * (cols - 1)) / cols
    cells = [picture(p, cell_w) for p in paths]
    rows = [cells[i:i + cols] for i in range(0, len(cells), cols)]
    t = Table(rows, colWidths=[cell_w + gap] * cols)
    t.setStyle(TableStyle([("LEFTPADDING", (0, 0), (-1, -1), 0), ("RIGHTPADDING", (0, 0), (-1, -1), gap),
                           ("TOPPADDING", (0, 0), (-1, -1), 0), ("BOTTOMPADDING", (0, 0), (-1, -1), gap)]))
    return t


# ---------------------------------------------------------------- Donnees
def collect_captures():
    """Copie les captures en JPEG compresse (le depot reste leger) et les classe par preset/type."""
    os.makedirs(CAP_OUT, exist_ok=True)
    found = defaultdict(lambda: defaultdict(list))
    for png in sorted(glob.glob(os.path.join(CAPTURES, "*", "*.png"))):
        preset = os.path.basename(os.path.dirname(png))
        kind = "exposition" if "exposition" in png else "joueur"
        jpg = os.path.join(CAP_OUT, f"{preset}_{os.path.basename(png)[:-4]}.jpg")
        if not os.path.exists(jpg):
            Image.open(png).convert("RGB").save(jpg, quality=86)
        found[preset][kind].append(jpg)
    # captures deja presentes (relance sans Saved/)
    for jpg in sorted(glob.glob(os.path.join(CAP_OUT, "*.jpg"))):
        preset = os.path.basename(jpg).split("_")[0]
        kind = "exposition" if "exposition" in jpg else "joueur"
        if jpg not in found[preset][kind]:
            found[preset][kind].append(jpg)
    return found


def load_fitness():
    path = os.path.join(DATA, "fitness_curve.csv")
    series = defaultdict(list)
    if os.path.exists(path):
        with open(path, encoding="utf-8") as f:
            for row in csv.DictReader(f):
                series[row["species"]].append({k: (float(v) if k != "species" else v) for k, v in row.items()})
    for rows in series.values():
        rows.sort(key=lambda r: r["generation"])
    return series


def load_deaths():
    path = os.path.join(DATA, "evolution_log.csv")
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as f:
        return list(csv.DictReader(f))


def world_dirs():
    return sorted(d for d in glob.glob(os.path.join(DATA, "World_*")) if os.path.isdir(d))


def upscale(src, dst, size=512):
    """Agrandit une carte 128 px sans lissage (lecture des cellules) pour l'impression."""
    if not os.path.exists(dst):
        Image.open(src).convert("RGB").resize((size, size), Image.NEAREST).save(dst)
    return dst


# ---------------------------------------------------------------- Graphiques
def fitness_chart(series, width, height=7.2 * cm, metric="avg_fitness", label="Fitness moyenne"):
    d = Drawing(width, height)
    lp = LinePlot()
    lp.x, lp.y = 34, 30
    lp.width, lp.height = width - 120, height - 48
    names = [n for n in ("Paturon", "Croc", "Colosse") if len(series.get(n, [])) > 0]
    lp.data = [[(r["generation"], r[metric]) for r in series[n] if r["deaths"] >= 2] or
               [(r["generation"], r[metric]) for r in series[n]] for n in names]
    max_gen = max((p[0] for line in lp.data for p in line), default=1)
    max_val = max((p[1] for line in lp.data for p in line), default=1)
    lp.xValueAxis.valueMin, lp.xValueAxis.valueMax = 0, max(1, max_gen)
    lp.xValueAxis.valueStep = 1 if max_gen <= 12 else 2
    lp.yValueAxis.valueMin, lp.yValueAxis.valueMax = 0, max_val * 1.15 or 1
    for axis in (lp.xValueAxis, lp.yValueAxis):
        axis.labels.fontName, axis.labels.fontSize, axis.labels.fillColor = "Body", 7, MUTED
        axis.strokeColor = RULE
    lp.yValueAxis.visibleGrid, lp.yValueAxis.gridStrokeColor, lp.yValueAxis.gridStrokeWidth = 1, colors.HexColor("#e4e0d4"), 0.5
    lp.xValueAxis.labelTextFormat = "%d"
    lp.yValueAxis.labelTextFormat = "%.0f"
    for i, n in enumerate(names):
        lp.lines[i].strokeColor = SERIES[n]
        lp.lines[i].strokeWidth = 2
        lp.lines[i].symbol = makeMarker("FilledCircle", size=4.5, fillColor=SERIES[n], strokeColor=colors.white, strokeWidth=0.8)
    d.add(lp)
    d.add(String(lp.x, height - 10, label, fontName="Body-Bold", fontSize=8, fillColor=INK))
    d.add(String(lp.x + lp.width / 2, 6, "génération", fontName="Body", fontSize=7.5, fillColor=MUTED, textAnchor="middle"))
    # legende + etiquette directe en fin de courbe
    for i, n in enumerate(names):
        y = height - 32 - i * 15
        d.add(Rect(width - 80, y, 10, 3, fillColor=SERIES[n], strokeColor=None))
        d.add(String(width - 66, y - 2, SPECIES_LABEL[n], fontName="Body", fontSize=8, fillColor=INK))
    return d


def loop_diagram(width, height=6.2 * cm):
    """Boucle Gaia : monde -> flore -> faune -> sol (fertilisation) -> flore."""
    d = Drawing(width, height)
    boxes = [("MONDE", "fBm + WFC\naltitude, humidité, biomes", 0.02), ("FLORE", "L-systems + automates\nbiomasse", 0.36),
             ("FAUNE", "boids + perceptron + AG\nherbivores, prédateurs", 0.70)]
    bw, bh = width * 0.28, 2.0 * cm
    y = height - bh - 10
    for title, sub, fx in boxes:
        x = width * fx
        d.add(Rect(x, y, bw, bh, rx=6, ry=6, fillColor=TINT, strokeColor=MOSS, strokeWidth=1))
        d.add(String(x + bw / 2, y + bh - 16, title, fontName="Serif-Bold", fontSize=11, fillColor=MOSS, textAnchor="middle"))
        for k, line in enumerate(sub.split("\n")):
            d.add(String(x + bw / 2, y + bh - 31 - k * 11, line, fontName="Body", fontSize=7.5, fillColor=INK, textAnchor="middle"))
    for fx in (0.30, 0.64):
        x0, x1, yy = width * fx, width * (fx + 0.06), y + bh / 2
        d.add(Line(x0, yy, x1, yy, strokeColor=MOSS, strokeWidth=1.6))
        d.add(Line(x1 - 5, yy + 4, x1, yy, strokeColor=MOSS, strokeWidth=1.6))
        d.add(Line(x1 - 5, yy - 4, x1, yy, strokeColor=MOSS, strokeWidth=1.6))
    # retour : carcasses et dejections fertilisent le sol
    xr, xl, yb = width * 0.84, width * 0.50, 24
    d.add(Line(xr, y, xr, yb, strokeColor=colors.HexColor("#8a6d3b"), strokeWidth=1.4, strokeDashArray=[3, 2]))
    d.add(Line(xr, yb, xl, yb, strokeColor=colors.HexColor("#8a6d3b"), strokeWidth=1.4, strokeDashArray=[3, 2]))
    d.add(Line(xl, yb, xl, y, strokeColor=colors.HexColor("#8a6d3b"), strokeWidth=1.4, strokeDashArray=[3, 2]))
    d.add(Line(xl - 4, y - 6, xl, y, strokeColor=colors.HexColor("#8a6d3b"), strokeWidth=1.4))
    d.add(Line(xl + 4, y - 6, xl, y, strokeColor=colors.HexColor("#8a6d3b"), strokeWidth=1.4))
    d.add(String((xl + xr) / 2, yb - 13, "carcasses et déjections fertilisent le sol : la mousse repousse (rétroaction)",
                 fontName="Body-Italic", fontSize=7.5, fillColor=colors.HexColor("#6b5430"), textAnchor="middle"))
    return d


def brain_diagram(width, height=5.6 * cm):
    d = Drawing(width, height)
    ins = ["énergie", "santé", "biomasse locale", "plante proche", "menace proche", "puissance menace",
           "proie proche", "puissance proie", "congénères", "biais"]
    outs = ["manger", "fuir", "chasser", "errer / troupeau"]
    xi, xh, xo = width * 0.22, width * 0.5, width * 0.74
    top = height - 10

    def ys(n):
        step = (height - 22) / max(1, n - 1)
        return [top - i * step for i in range(n)]
    yi, yh, yo = ys(len(ins)), [top - 8 - i * (height - 38) / 5 for i in range(6)], ys(len(outs))
    for a in yi:
        for b in yh:
            d.add(Line(xi, a, xh, b, strokeColor=colors.HexColor("#d6dccf"), strokeWidth=0.4))
    for a in yh:
        for b in yo:
            d.add(Line(xh, a, xo, b, strokeColor=colors.HexColor("#d6dccf"), strokeWidth=0.4))
    for label, y in zip(ins, yi):
        d.add(Rect(xi - 4, y - 4, 8, 8, fillColor=MOSS, strokeColor=None, rx=4, ry=4))
        d.add(String(xi - 9, y - 3, label, fontName="Body", fontSize=7, fillColor=INK, textAnchor="end"))
    for y in yh:
        d.add(Rect(xh - 4, y - 4, 8, 8, fillColor=colors.HexColor("#8a6d3b"), strokeColor=None, rx=4, ry=4))
    for label, y in zip(outs, yo):
        d.add(Rect(xo - 4, y - 4, 8, 8, fillColor=SERIES["Croc"], strokeColor=None, rx=4, ry=4))
        d.add(String(xo + 9, y - 3, label, fontName="Body", fontSize=7.5, fillColor=INK))
    d.add(String(xh, 2, "10 entrées  ·  6 neurones cachés (tanh)  ·  4 sorties (sigmoïde)  ·  88 poids dans le génome",
                 fontName="Body-Italic", fontSize=7.2, fillColor=MUTED, textAnchor="middle"))
    return d


# ---------------------------------------------------------------- Mise en page
def on_page(canvas, doc):
    canvas.saveState()
    canvas.setFillColor(PAPER)
    canvas.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)
    canvas.setStrokeColor(RULE)
    canvas.setLineWidth(0.5)
    canvas.line(MARGIN, PAGE_H - 1.15 * cm, PAGE_W - MARGIN, PAGE_H - 1.15 * cm)
    canvas.setFont("Body", 7.5)
    canvas.setFillColor(MUTED)
    canvas.drawString(MARGIN, PAGE_H - 0.95 * cm, "PROJET GAIA  ·  Dossier artistique")
    canvas.drawRightString(PAGE_W - MARGIN, PAGE_H - 0.95 * cm, "ESGI Master 1  ·  Unreal Engine 5")
    canvas.drawCentredString(PAGE_W / 2, 0.9 * cm, str(doc.page))
    canvas.restoreState()


def on_cover(canvas, doc):
    canvas.saveState()
    canvas.setFillColor(colors.HexColor("#14231a"))
    canvas.rect(0, 0, PAGE_W, PAGE_H, stroke=0, fill=1)
    hero = doc.hero
    if hero:
        with Image.open(hero) as im:
            w, h = im.size
        ih = PAGE_W * h / w
        canvas.drawImage(hero, 0, PAGE_H - ih - 6.2 * cm, width=PAGE_W, height=ih)
    canvas.setFillColor(colors.HexColor("#e9f0e4"))
    canvas.setFont("Serif-Bold", 46)
    canvas.drawString(MARGIN, PAGE_H - 3.4 * cm, "GAIA")
    canvas.setFont("Serif-Italic", 15)
    canvas.drawString(MARGIN, PAGE_H - 4.4 * cm, "Un écosystème qui se régule lui-même")
    canvas.setFont("Body", 9.5)
    canvas.setFillColor(colors.HexColor("#b9c8b4"))
    canvas.drawString(MARGIN, PAGE_H - 5.2 * cm, "Dossier artistique  ·  Écosystèmes virtuels procéduraux  ·  d'après James Lovelock & Lynn Margulis")
    canvas.setFont("Body", 9)
    y = 4.2 * cm
    for line in ("ESGI  ·  Master 1  ·  Projet d'équipe (binôme)", "Membres : [Nom Prénom]  ·  [Nom Prénom]",
                 "Unreal Engine 5.9  ·  C++  ·  Décembre 2026"):
        canvas.drawString(MARGIN, y, line)
        y -= 0.55 * cm
    canvas.setFont("Serif-Italic", 10.5)
    canvas.setFillColor(colors.HexColor("#e9f0e4"))
    canvas.drawRightString(PAGE_W - MARGIN, 2.0 * cm, "« La vie n'a pas conquis la planète par le combat,")
    canvas.drawRightString(PAGE_W - MARGIN, 1.5 * cm, "mais en tissant des réseaux de coopération. »  — d'après L. Margulis")
    canvas.restoreState()


def build():
    caps = collect_captures()
    series = load_fitness()
    deaths = load_deaths()
    worlds = world_dirs()

    def first(preset, kind, idx=0):
        lst = caps.get(preset, {}).get(kind, [])
        return lst[min(idx, len(lst) - 1)] if lst else None

    hero = first("Pangaea", "exposition", 0) or first("Archipelago", "exposition")
    doc = BaseDocTemplate(OUT_PDF, pagesize=A4, leftMargin=MARGIN, rightMargin=MARGIN, topMargin=1.7 * cm,
                          bottomMargin=1.6 * cm, title="GAIA - Dossier artistique", author="Projet GAIA (ESGI M1)")
    doc.hero = hero
    frame = Frame(MARGIN, 1.6 * cm, CONTENT_W, PAGE_H - 3.3 * cm, id="f", leftPadding=0, rightPadding=0, topPadding=0, bottomPadding=0)
    doc.addPageTemplates([PageTemplate(id="cover", frames=[frame], onPage=on_cover),
                          PageTemplate(id="page", frames=[frame], onPage=on_page)])
    st = [NextPageTemplate("page"), PageBreak()]

    # ---------------- 2. Sommaire & intention
    st += [P("INTENTION", "kicker"), P("Une planète-organisme", "h1"),
           P("GAIA est un monde de 512 m sur 512 m entièrement généré à chaque partie. Le relief et les biomes sortent "
             "d'un bruit fractal et d'une Wave Function Collapse ; la végétation pousse par réécriture de L-systems et se "
             "propage par automates cellulaires ; trois espèces animales s'y déplacent en troupeaux, décident avec un petit "
             "réseau de neurones et évoluent par algorithme génétique. Le joueur incarne une créature de plus : il mange, "
             "combat, fuit, gagne de l'expérience et greffe des mutations visibles sur son corps."),
           P("L'ambition artistique est de rendre perceptible l'idée centrale de Lovelock et Margulis : <b>le vivant ne "
             "subit pas son environnement, il le fabrique</b>. Chaque système de GAIA lit la sortie du précédent et lui "
             "renvoie une trace : la faune broute la biomasse, ses carcasses fertilisent le sol, la mousse repousse plus "
             "vite là où la vie est passée. L'écosystème tient debout parce que ses boucles se compensent."),
           Spacer(1, 6), loop_diagram(CONTENT_W),
           P("Figure 1 - La boucle écosystémique de GAIA : chaque partie consomme les données de la précédente, et la faune "
             "referme la boucle en fertilisant le sol (rétroaction gaïenne).", "caption"),
           P("Sommaire", "h2"),
           table([["", "Chapitre", "Page"],
                  ["1", "Références : Lovelock, Margulis et la simulation d'écosystèmes", "3"],
                  ["2", "Concept : espèces, mythologie et boucles de GAIA", "4"],
                  ["3", "Partie 1 - Générer un monde : fractales et Wave Function Collapse", "5"],
                  ["4", "Partie 2 - Faire pousser : L-systems et automates cellulaires", "7"],
                  ["5", "Partie 3 - Faire vivre et évoluer : boids, perceptron, génétique", "8"],
                  ["6", "Unreal Engine : architecture, contrôles, mutations, lisibilité", "10"],
                  ["7", "Galerie du mode exposition", "13"],
                  ["8", "Réflexion critique et bibliographie", "14"]],
                 [1 * cm, CONTENT_W - 3 * cm, 2 * cm]),
           PageBreak()]

    # ---------------- 3. References
    st += [P("CHAPITRE 1", "kicker"), P("Références", "h1"),
           P("James Lovelock : la Terre comme système auto-régulé", "h2"),
           P("Dans <i>Gaia: A New Look at Life on Earth</i> (1979), le chimiste James Lovelock propose de considérer la "
             "biosphère, l'atmosphère, les océans et les sols comme un seul système qui maintient des conditions favorables "
             "à la vie. Son modèle jouet <b>Daisyworld</b> (Watson &amp; Lovelock, 1983) le montre sans aucune intention : "
             "des marguerites claires et sombres, en se disputant la lumière, stabilisent la température de leur planète. "
             "C'est ce que GAIA cherche à reproduire : une régulation qui <i>émerge</i> de règles locales, sans chef d'orchestre."),
           P("Lynn Margulis : l'évolution par coopération", "h2"),
           P("La biologiste Lynn Margulis a défendu, contre l'avis dominant des années 1960, la théorie de l'endosymbiose : "
             "mitochondries et chloroplastes sont d'anciennes bactéries devenues partenaires permanents d'une autre cellule. "
             "Dans <i>Symbiotic Planet</i> (1998), elle généralise l'idée : la <b>symbiogenèse</b>, la fusion d'organismes, "
             "est un moteur d'innovation au même titre que la compétition. Co-autrice de l'hypothèse Gaïa, elle lui apporte "
             "le point de vue du micro-organisme."),
           P("Traduction dans le jeu", "h2"),
           table([["Idée", "Mécanique de GAIA"],
                  ["Auto-régulation (Lovelock)", "Les herbivores broutent la biomasse ; trop nombreux, ils l'épuisent et meurent ; "
                   "leurs carcasses fertilisent le sol et la mousse repousse. Les prédateurs limitent les herbivores ; une capacité "
                   "de charge par espèce borne les populations."],
                  ["Daisyworld", "L'humidité du terrain modifie la règle de Lenia : la même mousse prospère au marais et "
                   "s'éteint au désert, sans qu'aucun script ne place les zones vertes."],
                  ["Symbiogenèse (Margulis)", "La mutation <b>Mousse symbiotique</b> greffe un tapis végétal sur la créature : "
                   "au repos sur la biomasse, elle produit de l'énergie (photosynthèse) et régénère sa santé. "
                   "Le <b>Camouflage lichen</b> associe de même un champignon et une algue."],
                  ["Coopération vs combat", "Le troupeau (boids) protège : un prédateur hésite devant un groupe. "
                   "Fuir ou se regrouper est souvent plus rentable que combattre."]],
                 [4.2 * cm, CONTENT_W - 4.2 * cm]),
           P("Références de game design", "h2"),
           P("<b>SimEarth</b> et <b>SimLife</b> (Will Wright, Maxis, 1990-1992) ont montré qu'un jeu pouvait mettre en "
             "scène l'hypothèse Gaïa elle-même. <b>Spore</b> (2008) inspire le kit modulaire de créatures et l'idée d'un "
             "corps qui raconte son histoire. Côté technique, nous suivons Prusinkiewicz &amp; Lindenmayer pour les L-systems, "
             "Bert Chan pour Lenia, Maxim Gumin pour la WFC, Craig Reynolds pour les boids et Karl Sims pour les créatures "
             "évoluées (bibliographie complète en fin de dossier)."),
           Spacer(1, 4),
           P("« La vie n'a pas conquis la planète par le combat, mais en tissant des réseaux de coopération. »", "quote"),
           PageBreak()]

    # ---------------- 4. Concept
    st += [P("CHAPITRE 2", "kicker"), P("Concept de l'écosystème", "h1"),
           P("Le joueur arrive sur une planète jeune où trois lignées animales cohabitent avec quatre formes végétales. "
             "Aucun scénario n'est écrit : l'histoire est celle des générations qui se succèdent et des cicatrices que "
             "la vie laisse sur la carte. La palette visuelle est volontairement lisible : l'eau en bleus profonds, les "
             "zones fertiles en verts, les zones hostiles en ocres et gris ; chaque automate teinte le sol de sa couleur "
             "(vert de la mousse, violet du mycélium, corail rose sur les récifs)."),
           P("Bestiaire", "h2"),
           table([["Espèce", "Régime", "Rôle dans la boucle", "Départ"],
                  ["<b>Pâturon</b>", "herbivore", "Brouteur grégaire. Convertit la biomasse en énergie, se déplace en troupeau, "
                   "fuit les prédateurs. Proie principale.", "28 individus, niveau 1"],
                  ["<b>Croc</b>", "carnivore", "Chasseur. Piste ses proies à l'odeur quand il a faim, les charge, puis se repose. "
                   "Régule les herbivores.", "7 individus, niveaux 1 à 3"],
                  ["<b>Colosse</b>", "omnivore", "Rare et puissant. Mange plantes et créatures. Le danger que le joueur doit "
                   "apprendre à contourner.", "3 individus, niveaux 3 à 5"],
                  ["<b>Joueur</b>", "omnivore", "Une créature parmi les autres, plus apte à apprendre (XP x1,6). Meurt et "
                   "renaît en nouvelle lignée.", "niveau 1"]],
                 [2.4 * cm, 2 * cm, CONTENT_W - 7.6 * cm, 3.2 * cm]),
           P("Flore", "h2"),
           table([["Espèce", "Technique", "Biomes", "Signature"],
                  ["Arbre-Gaïa", "L-system stochastique 3D", "forêt, prairie", "Tronc droit, couronne en verticilles de feuilles"],
                  ["Corail-Algue", "L-system + automate stochastique", "récif, plage", "Ramures roses, colonies qui gagnent le récif"],
                  ["Mycélium", "L-system + Jeu de la Vie", "marais, forêt", "Chapeaux violets, réseau souterrain qui clignote"],
                  ["Cactus-Épine", "L-system", "désert, montagne", "Colonnes et bras courbés, pousse lente"],
                  ["Mousse", "Lenia (automate continu)", "partout où il fait humide", "Nappes vertes mouvantes, ressource des brouteurs"]],
                 [2.6 * cm, 4.4 * cm, 3.6 * cm, CONTENT_W - 10.6 * cm]),
           Spacer(1, 6),
           figure(os.path.join(IMG, "vegetation.png"), CONTENT_W,
                  "Figure 2 - Les quatre espèces L-system exportées en meshs de végétation (SM_Gaia_Plant_*), "
                  "rendu sans moteur à partir des .obj générés par le jeu."),
           PageBreak()]

    # ---------------- 5-6. Partie 1
    previews = []
    for d in worlds:
        prev = os.path.join(d, "biome_preview.png")
        if os.path.exists(prev):
            previews.append(upscale(prev, os.path.join(IMG, os.path.basename(d) + "_biomes.png")))
    world_names = [os.path.basename(d).replace("World_", "").rsplit("_", 1) for d in worlds]
    st += [P("CHAPITRE 3  ·  PARTIE 1", "kicker"), P("Générer un monde", "h1"),
           P("Relief : bruit fractal", "h2"),
           P("L'altitude est une somme fractale (fBm) de bruit de Perlin : 6 octaves, lacunarité 2, l'amplitude de chaque "
             "octave étant multipliée par la <b>rugosité</b>. Un bruit <i>ridged</i> (1 - |n|) dessine les crêtes, un "
             "<i>domain warp</i> tord les coordonnées pour casser l'aspect quadrillé, et une atténuation radiale "
             "(<i>island falloff</i>) fait plonger les bords sous la mer. Une courbe d'altitude rend les sommets rares. "
             "L'humidité est un second fBm, décalé par la graine et pondéré par la proximité de l'eau."),
           P("Biomes : Wave Function Collapse", "h2"),
           P("Sur une grille de 48 x 48 tuiles, chaque cellule démarre avec les 9 biomes possibles (océan, récif, plage, "
             "désert, prairie, forêt, marais, montagne, neige), pondérés par ce que suggèrent l'altitude et l'humidité locales. "
             "L'algorithme choisit la cellule d'<b>entropie de Shannon minimale</b>, l'effondre sur un biome tiré au hasard "
             "selon les poids, puis propage les contraintes de voisinage (pas de désert contre l'océan, pas de neige contre la "
             "plage, le récif borde l'eau profonde...). En cas de contradiction, il recommence avec une autre graine ; après "
             "plusieurs échecs, une classification directe garantit un monde jouable. Les plages et marais "
             "abaissent ensuite le relief, avec un masque flouté pour éviter les fosses carrées."),
           P("Paramètres exposés (tous commentés dans l'éditeur)", "h2"),
           table([["Paramètre", "Effet", "Archipel", "Pangée", "Hautes terres"],
                  ["Seed", "graine : même graine, même monde", "4242", "2024", "777"],
                  ["NoiseScale", "taille des continents", "3,6", "1,8", "2,4"],
                  ["Roughness", "rugosité (persistance du fBm)", "0,52", "0,48", "0,60"],
                  ["Octaves / Lacunarity", "niveaux de détail du relief", "6 / 2", "6 / 2", "6 / 2"],
                  ["DomainWarp", "torsion des côtes", "0,5", "0,3", "0,6"],
                  ["SeaLevel", "part du monde sous l'eau", "0,48", "0,30", "0,20"],
                  ["IslandFalloff", "force de l'effet île", "0,85", "0,55", "0,30"],
                  ["Humidity", "taux d'humidité global", "0,68", "0,50", "0,22"],
                  ["AltitudeScale", "hauteur max (cm)", "5000", "6500", "9500"],
                  ["BiomeGridResolution", "finesse de la grille WFC", "48", "48", "48"]],
                 [3.6 * cm, CONTENT_W - 10.2 * cm, 2.2 * cm, 2.2 * cm, 2.2 * cm]),
           P("Le 4e preset, Marécages primordiaux, pousse l'humidité à 0,92 et aplatit le relief (2800). "
             "Un tiers régénère une variante sans lire le code : il choisit un preset et une graine dans le panneau Details "
             "du générateur posé dans le niveau (aperçu immédiat dans l'éditeur), avec la touche G en jeu, ou en ligne de "
             "commande (-GaiaPreset=Wetlands -GaiaSeed=42).", "small"),
           PageBreak()]

    st += [P("PARTIE 1  ·  CONFIGURATIONS ET EXPORTS", "kicker"), P("Quatre mondes, un seul générateur", "h1")]
    expo = [p for p in (first("Archipelago", "exposition"), first("Pangaea", "exposition", 1),
                        first("AridHighlands", "exposition"), first("Wetlands", "exposition")) if p]
    if expo:
        st += [grid(expo, 2, CONTENT_W),
               P("Figure 3 - Les quatre presets vus par la caméra d'exposition : Archipel humide, Pangée tempérée, "
                 "Hautes terres arides, Marécages primordiaux. Même code, paramètres différents.", "caption")]
    if previews:
        st += [grid(previews[:4], 4, CONTENT_W),
               P("Figure 4 - Grilles de biomes exportées (biome_preview.png, 128 x 128) : " +
                 ", ".join(f"{n[0].replace('_', ' ')} (seed {n[1]})" for n in world_names[:4]) + ".", "caption")]
    st += [P("Exports réutilisables", "h2"),
           table([["Fichier", "Contenu", "Usage"],
                  ["heightmap_16bit.png", "altitude 16 bits niveaux de gris", "import Landscape (échelles dans params.txt)"],
                  ["biome_mask_rgb.png", "R sable/désert, G végétation, B roche/neige", "masque du Landscape Material M_GaiaLandscape"],
                  ["moisture.png", "humidité 8 bits", "règle de Lenia, répartition des plantes"],
                  ["biomes_wfc_grid.csv", "grille WFC (indices de biomes)", "partie 2 : distribution des espèces"],
                  ["params.txt", "tous les paramètres + seed", "reproductibilité"]],
                 [4 * cm, 5.6 * cm, CONTENT_W - 9.6 * cm]),
           PageBreak()]

    # ---------------- 7-8. Partie 2
    st += [P("CHAPITRE 4  ·  PARTIE 2", "kicker"), P("Faire pousser", "h1"),
           P("L-systems paramétriques", "h2"),
           P("Chaque plante est une chaîne de symboles réécrite plusieurs fois, puis interprétée par une tortue 3D : "
             "<font face='Mono'>F</font> avance et trace un cylindre, <font face='Mono'>+ - &amp; ^ \\ /</font> tournent "
             "autour des trois axes, <font face='Mono'>[ ]</font> empilent et dépilent l'état (une branche), "
             "<font face='Mono'>L</font> pose une feuille. Les règles sont <b>stochastiques</b> (plusieurs successeurs "
             "pondérés) et <b>paramétriques</b> : longueur et rayon décroissent avec la profondeur, l'angle est bruité et un "
             "tropisme courbe les tiges. Chaque individu a sa graine : même espèce, formes différentes."),
           table([["Espèce", "Axiome", "Règles (probabilité)", "Itér.", "Angle"],
                  ["Arbre-Gaïa", "FFX", "X → F[&amp;+XL]////[&amp;+XL]////[&amp;+XL] (0,6) | F[&amp;+XL]////[&amp;XL]FX (0,4)", "4", "28°"],
                  ["Corail-Algue", "F", "F → F[+F]F[-F][&amp;FL] (0,7) | F[^F][-FL]F (0,3)", "3", "32°"],
                  ["Mycélium", "X", "X → F[&amp;&amp;Y]///[&amp;&amp;Y]///[&amp;&amp;Y]///[&amp;&amp;Y] ; Y → F^F^FL | F^FFL | F[&amp;Y]^FL", "4", "22°"],
                  ["Cactus-Épine", "FFA", "A → F[&amp;&amp;&amp;&amp;F^^^^FL]//////[&amp;&amp;&amp;&amp;F^^^^FFL]A (0,6) | FFL (0,4)", "2", "22°"]],
                 [2.4 * cm, 1.3 * cm, CONTENT_W - 6.4 * cm, 1.2 * cm, 1.5 * cm]),
           P("Les plantes naissent dans les biomes préférés de leur espèce, d'autant plus que le sol est humide ; "
             "les adultes dispersent des graines autour d'elles. Une plante broutée perd sa croissance et repousse : "
             "elle implémente l'interface <font face='Mono'>IGaiaEdible</font>, la même que pour toute nourriture.", "body"),
           P("Automates cellulaires", "h2"),
           P("Trois automates partagent une grille de 128 x 128 cellules alignée sur le terrain et sont recalculés en "
             "parallèle (ParallelFor) :"),
           table([["Automate", "Règle", "Couplage au monde"],
                  ["<b>Mousse - Lenia</b> (continu)", "Convolution par un noyau annulaire lisse K(r) = exp(4 - 1/(r(1-r))) de rayon 5 ; "
                   "croissance gaussienne G(u) = 2·exp(-(u-μ)²/2σ²) - 1 avec μ = 0,2, σ = 0,045 ; A ← clamp(A + dt·G(K*A)), dt = 0,15.",
                   "l'humidité décale μ (sec : il faut plus de voisins pour croître) ; les nutriments accélèrent la repousse ; "
                   "le broutage retire de la masse"],
                  ["<b>Mycélium - Jeu de la Vie</b>", "Variante B3/S2-4 : naissance avec 3 voisins, survie avec 2 à 4.",
                   "naissance seulement sur sol assez humide ; en mourant, le mycélium se décompose en nutriments qui nourrissent la mousse ; réensemencé dans les zones humides s'il s'éteint"],
                  ["<b>Corail</b> (stochastique)", "Une cellule de récif s'allume avec une probabilité proportionnelle à ses voisins vivants.",
                   "limité aux cellules de récif de la WFC"]],
                 [3.6 * cm, 7.6 * cm, CONTENT_W - 11.2 * cm]),
           P("La <b>biomasse</b> = mousse + 0,6 x mycélium + 0,8 x corail : c'est la carte de ressources que lit la partie 3 "
             "(nourriture sous les pattes, gradient vers la zone la plus riche). Elle est exportée en PNG avec l'état "
             "de chaque automate.")]
    biomass = sorted(glob.glob(os.path.join(DATA, "*biomass*.png")) + glob.glob(os.path.join(DATA, "*automat*.png")))
    if biomass:
        ups = [upscale(b, os.path.join(IMG, "flora_" + os.path.basename(b)), 380) for b in biomass[:3]]
        st += [grid(ups, len(ups), CONTENT_W * (0.66 if len(ups) == 2 else 1)),
               P("Figure 5 - Exports de la partie 2 : biomasse et couches des automates (R mycélium, G mousse, B corail).", "caption")]
    st += [PageBreak()]

    # ---------------- 9-10. Partie 3
    st += [P("CHAPITRE 5  ·  PARTIE 3", "kicker"), P("Faire vivre et évoluer", "h1"),
           P("Boids", "h2"),
           P("Chaque créature applique les trois règles de Reynolds à ses congénères visibles : <b>séparation</b> "
             "(ne pas se marcher dessus), <b>alignement</b> (suivre le cap moyen), <b>cohésion</b> (rejoindre le centre du "
             "groupe). Le gène de sociabilité pondère alignement et cohésion : les Pâturons forment des troupeaux, les Crocs "
             "chassent seuls. Un évitement d'obstacles écarte l'eau (sauf pour les nageurs) et les bords du monde."),
           P("Cerveau : perceptron multicouche", "h2"),
           brain_diagram(CONTENT_W),
           P("Figure 6 - Le contrôleur neuronal. Les sorties sont des « envies » comparées entre elles ; des règles de survie "
             "les encadrent (fuir sous 30 % de PV face à plus fort, manger en cas de faim critique), puis l'action "
             "contextuelle est lancée : attaquer quand la cible est à portée, brouter, suivre le troupeau.", "caption"),
           P("Génome et algorithme génétique", "h2"),
           P("Le génome contient les 88 poids du réseau et cinq traits morphologiques : taille (PV et dégâts contre vitesse "
             "et appétit), vitesse (contre dépense d'énergie), agressivité, sociabilité et perception. L'évolution est "
             "<b>continue</b> (steady-state) : quand une créature bien nourrie se reproduit, son partenaire est tiré par "
             "<b>tournoi</b> (taille 3) dans une archive élitiste des 16 meilleurs génomes de l'espèce ; l'enfant reçoit un "
             "<b>croisement uniforme</b> puis une <b>mutation gaussienne</b> (taux 12 %, amplitude 0,4). Sa génération vaut "
             "celle de son parent + 1. Si une espèce s'éteint, elle est réensemencée depuis l'archive."),
           P("Fitness = 0,1 x temps de vie + 0,05 x nourriture + 8 x proies tuées + 15 x descendants + 3 x (niveau - 1)",
             "mono"),
           P("La fitness récompense la survie et surtout la reproduction : un individu qui vit longtemps sans descendance "
             "pèse moins qu'un parent. Chaque mort est journalisée (evolution_log.csv) et agrégée par génération "
             "(fitness_curve.csv), affichée en direct dans le HUD.", "body"),
           PageBreak()]

    st += [P("PARTIE 3  ·  MESURE DE L'ÉVOLUTION", "kicker"), P("Plusieurs générations observées", "h1")]
    if series:
        total_deaths = len(deaths)
        max_gen = {n: int(max(r["generation"] for r in rows)) for n, rows in series.items()}
        st += [P(f"Session automatique de référence : Pangée tempérée, graine 2024, 10 minutes simulées (temps x3), "
                 f"{total_deaths} morts journalisées. Générations observées : " +
                 ", ".join(f"{SPECIES_LABEL.get(n, n)} {g + 1} (0 à {g})" for n, g in sorted(max_gen.items())) +
                 ". Les 3 Colosses, longévifs, n'ont pas eu de mort sur cette durée."),
               fitness_chart(series, CONTENT_W),
               P("Figure 7 - Fitness moyenne des individus morts, par génération (générations comptant au moins deux morts).",
                 "caption")]
        rows = [["Espèce", "Gén.", "Morts", "Fitness moy.", "Vie moy. (s)", "Taille", "Vitesse", "Agressivité", "Sociabilité"]]
        for n in ("Paturon", "Croc", "Colosse"):
            data = [r for r in series.get(n, []) if r["deaths"] >= 1]
            if len(data) >= 1:
                for r in (data[0], data[-1]) if len(data) > 1 else (data[0],):
                    rows.append([SPECIES_LABEL[n], int(r["generation"]), int(r["deaths"]), f"{r['avg_fitness']:.1f}",
                                 f"{r['avg_lifetime']:.0f}", f"{r['avg_size']:.2f}", f"{r['avg_speed']:.2f}",
                                 f"{r['avg_aggression']:.2f}", f"{r['avg_sociability']:.2f}"])
        st += [P("Avant / après : première et dernière génération observées", "h2"),
               table(rows, [2.1 * cm, 1.1 * cm, 1.3 * cm, 2 * cm, 2 * cm, 1.6 * cm, 1.6 * cm, 2 * cm, CONTENT_W - 13.7 * cm]),
               P("Lecture : la fitness n'est connue qu'à la mort d'un individu. Les dernières générations ne comptent donc que "
                 "leurs morts précoces (prédation, accidents) : leur moyenne est biaisée vers le bas tant que la session "
                 "n'est pas plus longue. La comparaison des traits (taille, vitesse, sociabilité) entre générations est plus "
                 "robuste et montre vers où la sélection pousse chaque espèce.", "small"),
               P("Interprétation", "h2"),
               P("Chez les <b>Pâturons</b>, la fitness moyenne est multipliée par près de cinq en trois générations et la durée "
                 "de vie moyenne double : les lignées qui broutent en troupeau (sociabilité de 0,33 à 0,43) et fuient tôt "
                 "survivent assez longtemps pour se reproduire. Chez les <b>Crocs</b>, la fitness baisse : la prédation "
                 "efficace des générations précédentes a raréfié les proies, et les chasseurs plus agressifs (0,52 à 0,59) "
                 "s'épuisent en poursuites. C'est la boucle proie-prédateur de Lotka-Volterra, et le signe qu'aucune espèce "
                 "ne « gagne » durablement : l'écosystème se régule.")]
    else:
        st += [P("Aucune donnée d'évolution trouvée : lancer Tools/capture_session.ps1.")]
    st += [PageBreak()]

    # ---------------- 11-12. Unreal
    st += [P("CHAPITRE 6  ·  UNREAL ENGINE", "kicker"), P("Du prototype au jeu", "h1"),
           P("Architecture (C++, extensible en Blueprint)", "h2"),
           table([["Classe", "Parent", "Rôle"],
                  ["AGaiaCreature", "ACharacter", "Rig commun, stats, combat, nourriture, XP, mutations ; événements "
                   "BlueprintNativeEvent (HandleLevelUp) et délégués (OnCreatureDied, OnLevelUp, OnMutationApplied, OnHealthChanged)"],
                  ["AGaiaPlayerCreature", "AGaiaCreature", "Caméra top-down, choix des mutations"],
                  ["AGaiaCreatureAIController", "AAIController", "Perception, boids, perceptron, aggro / fuite, actions contextuelles"],
                  ["AGaiaPlayerController", "APlayerController", "Point &amp; clic (Enhanced Input), exposition, export"],
                  ["AGaiaPlant", "AActor + IGaiaEdible", "L-system en ProceduralMesh, consommable"],
                  ["UGaiaEcosystemSubsystem", "UWorldSubsystem", "Registre central : les acteurs se trouvent sans référence en dur"],
                  ["AGaiaWorldGenerator / FloraManager / EvolutionManager", "AActor", "Les trois parties, posables et réglables dans le niveau"],
                  ["AGaiaGameMode / AGaiaHUD", "AGameModeBase / AHUD", "Orchestration monde, flore, faune ; interface et graphe de fitness"]],
                 [4.6 * cm, 3.4 * cm, CONTENT_W - 8 * cm]),
           P("Les dégâts passent par le pipeline natif <font face='Mono'>ApplyDamage / TakeDamage</font> avec des "
             "<i>DamageType</i> dédiés (épines, venin) ; toute nourriture passe par l'interface <font face='Mono'>IGaiaEdible</font>. "
             "Tous les réglages (espèces, mutations, paramètres des automates et de l'AG) sont des UPROPERTY éditables dans un "
             "Blueprint enfant. Le projet tourne dans un niveau vide : environnement, systèmes et lumière sont créés si absents. "
             "Contenu rangé sous <font face='Mono'>Content/Gaia/{Maps, Materials, Meshes/Creatures, Meshes/Vegetation, Textures}</font> "
             "avec les préfixes M_, SM_, T_, L_."),
           P("Contrôles point &amp; clic", "h2"),
           P("Clic gauche : se déplacer, attaquer une créature ou manger une plante selon la cible (maintenu : suivre le curseur). "
             "Molette : zoom. S : stop. 1 / 2 / 3 : choisir une mutation. Tab : mode exposition. G : monde suivant. "
             "P : exporter les cartes. H : aide."),
           P("Expérience et mutations modulaires", "h2"),
           P("Manger et vaincre rapportent de l'XP. À chaque niveau, trois mutations sont tirées de façon semi-aléatoire : la "
             "pondération favorise le style déjà adopté (offensif, défensif, mobilité, symbiose) sans exclure les autres. "
             "Douze mutations se greffent sur cinq emplacements du rig commun (tête, dos, queue, pattes, corps) ; une nouvelle "
             "mutation remplace l'ancienne sur le même emplacement. Chaque mutation est un ensemble de morceaux de meshs du kit "
             "(exportés en FBX), colorés par mutation : les capacités se lisent d'un coup d'œil."),
           figure(os.path.join(IMG, "kit_creatures.png"), CONTENT_W * 0.78,
                  "Figure 8 - Le kit modulaire (16 pièces, SM_Gaia_*), aux proportions du rig. Chaque pièce occupe le volume de la "
                  "forme qu'elle remplace : sans le kit, le jeu retombe sur les formes du moteur.", max_h=10.5 * cm),
           PageBreak()]

    player_shots = [p for p in caps.get("Pangaea", {}).get("joueur", [])]
    st += [P("UNREAL  ·  JOUABILITÉ ET LISIBILITÉ", "kicker"), P("Fuir est parfois la meilleure option", "h1")]
    if len(player_shots) >= 2:
        st += [grid([player_shots[min(6, len(player_shots) - 1)], player_shots[-1]], 2, CONTENT_W),
               P("Figure 9 - Vue joueur : HUD de la créature (PV, énergie, XP), cartes de mutation au passage de niveau, "
                 "panneau de l'écosystème et graphe de fitness en direct.", "caption")]
    st += [table([["Mécanique", "Effet sur l'équilibrage"],
                  ["Prédateurs plus forts au départ", "Crocs niveaux 1 à 3, Colosses 3 à 5 : affronter un Colosse au niveau 1 est mortel."],
                  ["Étiquette DANGER", "Rouge quand la puissance d'une créature dépasse 1,5 fois celle du joueur."],
                  ["Aggro / fuite des PNJ", "Un prédateur affamé engage dans un rayon d'aggro et piste à l'odeur ; une proie "
                   "blessée ou dominée fuit ; une créature attaquée riposte."],
                  ["Coût de la course", "Charger ou sprinter consomme 60 % d'énergie en plus : poursuivre trop longtemps affame."],
                  ["Progression accessible", "XP x1,6 pour le joueur, régénération, mutations défensives (carapace, épines) qui "
                   "renvoient une partie des dégâts."],
                  ["Lisibilité", "Anneau de régime sous chaque créature, liseré Fresnel, couleur par espèce et par mutation, "
                   "étiquettes (niveau, génération, état : CHASSE, FUITE, troupeau)."]],
                 [4.6 * cm, CONTENT_W - 4.6 * cm]),
           PageBreak()]

    # ---------------- 13. Galerie
    st += [P("CHAPITRE 7", "kicker"), P("Mode exposition", "h1"),
           P("Touche Tab : la caméra alterne travelling orbital au-dessus du monde et suivi d'un individu, avec ses "
             "statistiques et la courbe de fitness. Le mode est pensé pour tourner seul pendant la soutenance ou une exposition.")]
    pexpo = caps.get("Pangaea", {}).get("exposition", [])
    gallery = [pexpo[i] for i in (3, 4, 9, 1) if i < len(pexpo)]
    for preset in ("Wetlands", "Archipelago"):
        gallery += caps.get(preset, {}).get("exposition", [])[:1]
    if gallery:
        st += [grid(gallery[:6], 2, CONTENT_W),
               P("Figure 10 - Captures du mode exposition (sans HUD), générées par Tools/capture_session.ps1.", "caption")]
    st += [PageBreak()]

    # ---------------- 14. Reflexion critique + biblio
    st += [P("CHAPITRE 8", "kicker"), P("Réflexion critique", "h1"),
           P("Ce qui fonctionne", "h2"),
           P("La boucle complète tourne sans intervention : le monde nourrit la flore, la flore nourrit la faune, la faune "
             "fertilise le sol, et les populations oscillent sans s'effondrer sur les sessions testées (plusieurs générations "
             "en dix minutes). Le projet reste jouable sans aucun asset, ce qui a permis d'itérer vite, puis d'ajouter le kit "
             "modulaire et les matériaux sans toucher au code de gameplay."),
           P("Limites et choix assumés", "h2"),
           table([["Limite", "Cause / piste"],
                  ["Fitness mesurée à la mort", "Les générations récentes sont sous-représentées ; il faudrait des sessions longues ou une "
                   "fitness évaluée sur fenêtre glissante."],
                  ["Rôle partiel du réseau", "Les règles de survie priment dans les cas critiques : le comportement est lisible, mais "
                   "l'évolution agit surtout sur l'arbitrage manger / errer / chasser. NEAT ou un réseau plus profond élargiraient l'espace."],
                  ["Biomes en tuiles", "La WFC travaille sur 48 x 48 tuiles : frontières anguleuses, atténuées par un masque flouté. "
                   "Une WFC à motifs (overlapping model) donnerait des côtes plus organiques."],
                  ["Lenia basse résolution", "128 x 128 cellules et paramètres sensibles : la mousse forme des nappes plutôt que les "
                   "« créatures » de Bert Chan. Un noyau multi-anneaux permettrait des motifs mobiles."],
                  ["Créatures sans squelette", "Le rig commun est un assemblage de composants statiques ; une vraie armature permettrait "
                   "des animations de marche procédurales."],
                  ["Terrain en ProceduralMesh", "Le terrain de jeu est un mesh procédural ; le Landscape (heightmap + masque RGB) est "
                   "un export pour l'éditeur. Navigation par steering sur hauteur plutôt que NavMesh."],
                  ["Pistes bonus", "Journal de bord narratif généré par LLM à partir d'evolution_log.csv ; textures générées par diffusion."]],
                 [3.8 * cm, CONTENT_W - 3.8 * cm]),
           P("Bibliographie", "h2"),
           P("Lovelock, J. <i>Gaia: A New Look at Life on Earth</i>, Oxford University Press, 1979.<br/>"
             "Watson, A. &amp; Lovelock, J. « Biological homeostasis of the global environment: the parable of Daisyworld », <i>Tellus B</i>, 1983.<br/>"
             "Margulis, L. <i>Symbiotic Planet: A New Look at Evolution</i>, Basic Books, 1998.<br/>"
             "Prusinkiewicz, P. &amp; Lindenmayer, A. <i>The Algorithmic Beauty of Plants</i>, Springer, 1990.<br/>"
             "Musgrave, F. K. &amp; Mandelbrot, B. in <i>The Science of Fractal Images</i>, Springer, 1988.<br/>"
             "Chan, B. W.-C. « Lenia: Biology of Artificial Life », <i>Complex Systems</i> 28(3), 2019.<br/>"
             "Gumin, M. <i>WaveFunctionCollapse</i>, github.com/mxgmn/WaveFunctionCollapse, 2016.<br/>"
             "Reynolds, C. « Flocks, Herds, and Schools: A Distributed Behavioral Model », SIGGRAPH 1987.<br/>"
             "Sims, K. « Evolving Virtual Creatures », SIGGRAPH 1994.<br/>"
             "Stanley, K. &amp; Miikkulainen, R. « Evolving Neural Networks through Augmenting Topologies », 2002.<br/>"
             "Shiffman, D. <i>The Nature of Code</i>, 2024 (accès libre).<br/>"
             "Wright, W. <i>SimEarth</i> (Maxis, 1990) ; Maxis, <i>Spore</i> (2008).", "small")]
    doc.build(st)
    print("PDF :", OUT_PDF)


if __name__ == "__main__":
    build()
