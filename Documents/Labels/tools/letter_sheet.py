#!/usr/bin/env python3
"""Every A2 and B2 panel label on as few US Letter (8.5 x 11 in) pages as they fit, at 1:1, each
in a 0.1 mm magenta cut outline, grouped by module with a small caption over each group.

    python3 letter_sheet.py [LABELS_DIR]   # default: the folder above this one

Reads the label SVGs in <panel>/<module>/vector/ (and the Stability Control colour/ and black/
sets), so run it after make_all.py. Writes LABELS_DIR/KCMk1_Panel_Labels_Letter.pdf (one page
per sheet; layers "artwork", "captions" and "cut") and an SVG of each page beside it
(KCMk1_Panel_Labels_Letter_pN.svg). The margin is 0.25 in, inside most printers' limit;
print at 100 % (actual size, no fit to page).
"""
import glob, os, subprocess, sys, tempfile
from PIL import Image
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vec

PAGE_W, PAGE_H = 215.9, 279.4           # US Letter, mm
MARGIN = 6.35                           # 0.25 in
GAP = vec.GAP                           # between labels, mm
CAP_H, CAP_EM = 3.2, 2.2                # caption band height and text size, mm
CAP_RGB = (90, 90, 90)
FONT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                     "..", "..", "Graphics", "tools", "fonts", "Jost-wght.ttf"))
PX = 600 / 25.4                         # caption raster scale (the vector copy is what prints)


def groups(root):
    """[(caption, [Scene])] in panel and module order."""
    out = []
    for panel in ("A2", "B2"):
        for mod in sorted(glob.glob(os.path.join(root, panel, "*"))):
            if not os.path.isdir(mod):
                continue
            name = os.path.basename(mod).replace("_", " ")
            subsets = [("", os.path.join(mod, "vector"))]
            if not os.path.isdir(subsets[0][1]):
                subsets = [(" (%s)" % s, os.path.join(mod, s, "vector")) for s in ("colour", "black")
                           if os.path.isdir(os.path.join(mod, s, "vector"))]
            for tag, vdir in subsets:
                files = sorted(f for f in glob.glob(os.path.join(vdir, "*.svg")) if not f.endswith("_sheet.svg"))
                if files:
                    out.append(("%s  %s%s" % (panel, name, tag), [vec.read_svg(f) for f in files]))
    return out


def caption(text):
    """The caption as filled outlines (Jost 600), a Scene CAP_H mm high."""
    w = PAGE_W - 2 * MARGIN
    im = Image.new("RGBA", (int(w * PX), int(CAP_H * PX)), (0, 0, 0, 0))
    d = vec.Draw(im, (w, CAP_H), text)
    d.text((0, int(CAP_H * PX * 0.82)), text.upper(), fill=CAP_RGB + (255,),
           font=vec.truetype(FONT, int(CAP_EM * PX), 600), anchor="ls")
    return d.scene


def block(cap, scenes):
    """One group as a block: its caption over its labels in rows up to the page width.
    Returns (width, height, [(scene, dx, dy, is_label)])."""
    full = PAGE_W - 2 * MARGIN
    items, x, y, row_h, w = [], 0.0, CAP_H + 0.6, 0.0, 0.0
    for sc in scenes:
        if x > 0 and x + sc.w > full:
            x, y, row_h = 0.0, y + row_h + GAP, 0.0
        items.append((sc, x, y, True))
        w = max(w, x + sc.w)
        x += sc.w + GAP
        row_h = max(row_h, sc.h)
    items.insert(0, (caption(cap), 0.0, 0.0, False))
    return w, y + row_h, items


def pages(gs):
    """Shelf-pack the group blocks in order: a block goes beside the previous one when it fits
    the row, else on a new row; a new page when the row does not fit. Groups never split.
    Returns [[(scene, x, y, is_label)]] per page."""
    full, bottom = PAGE_W - 2 * MARGIN, PAGE_H - MARGIN
    out, cur = [], []
    x, y, shelf = 0.0, MARGIN, 0.0
    for cap, scenes in gs:
        w, h, items = block(cap, scenes)
        if x > 0 and x + w > full:                      # next row
            x, y, shelf = 0.0, y + shelf + GAP + 1.0, 0.0
        if y + h > bottom and cur:                      # next page
            out.append(cur); cur = []
            x, y, shelf = 0.0, MARGIN, 0.0
        cur += [(sc, MARGIN + x + dx, y + dy, lab) for sc, dx, dy, lab in items]
        x += w + 3 * GAP
        shelf = max(shelf, h)
    if cur:
        out.append(cur)
    return out


def write(root, pgs):
    base = os.path.join(root, "KCMk1_Panel_Labels_Letter")
    tmp = tempfile.mkdtemp(); pdfs = []
    for i, pg in enumerate(pgs, 1):
        title = "KCMk1 panel labels A2 and B2, US Letter, page %d of %d" % (i, len(pgs))
        labels = [(sc, x, y) for sc, x, y, lab in pg if lab]
        caps = [(sc, x, y) for sc, x, y, lab in pg if not lab]
        lines = [vec._HEAD % (vec._n(PAGE_W), vec._n(PAGE_H), vec._n(PAGE_W), vec._n(PAGE_H), title),
                 '<g id="artwork" inkscape:groupmode="layer" inkscape:label="artwork">']
        for sc, x, y in labels:
            lines.append('  <g id="label_%s" transform="translate(%s %s)">' % (sc.name, vec._n(x), vec._n(y)))
            lines += vec._svg_paths(sc.items, "    ")
            lines.append("  </g>")
        lines += ["</g>", '<g id="captions" inkscape:groupmode="layer" inkscape:label="captions">']
        for sc, x, y in caps:
            lines.append('  <g transform="translate(%s %s)">' % (vec._n(x), vec._n(y)))
            lines += vec._svg_paths(sc.items, "    ")
            lines.append("  </g>")
        lines += ["</g>", '<g id="cut" inkscape:groupmode="layer" inkscape:label="cut" fill="none" '
                  'stroke="%s" stroke-width="%s">' % (vec._hex(vec.CUT_RGB), vec._n(vec.CUT_W))]
        lines += ['  <rect x="%s" y="%s" width="%s" height="%s"/>' % (vec._n(x), vec._n(y), vec._n(sc.w), vec._n(sc.h))
                  for sc, x, y in labels]
        lines += ["</g>", "</svg>", ""]
        with open("%s_p%d.svg" % (base, i), "w") as fh:
            fh.write("\n".join(lines))
        pdf = vec.pdf_bytes(PAGE_W, PAGE_H, [
            ("artwork", [(x, y, sc.items) for sc, x, y in labels], []),
            ("captions", [(x, y, sc.items) for sc, x, y in caps], []),
            ("cut", [], [(x, y, sc.w, sc.h) for sc, x, y in labels])], title)
        pdfs.append(os.path.join(tmp, "p%d.pdf" % i))
        with open(pdfs[-1], "wb") as fh:
            fh.write(pdf)
    for old in glob.glob(base + "_p*.svg"):
        if int(old[len(base) + 2:-4]) > len(pgs):
            os.remove(old)
    if len(pdfs) == 1:
        os.replace(pdfs[0], base + ".pdf")
    else:
        subprocess.run(["pdfunite"] + pdfs + [base + ".pdf"], check=True)
    return base


def main():
    root = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else
                           os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
    gs = groups(root)
    pgs = pages(gs)
    base = write(root, pgs)
    n = sum(len(s) for _, s in gs)
    print("%d labels in %d groups on %d Letter page(s): %s.pdf" % (n, len(gs), len(pgs), base))


if __name__ == "__main__":
    main()
