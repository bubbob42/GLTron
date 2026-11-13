#!/usr/bin/env python3
"""make_icons.py -- GLTron for AmigaOS's generated icons.

  icons/text.info          a plain-text document (COPYING): the stock
                           document icon + Mason's readme GlowIcon

The program and drawer icons (icons/GLTron.info, icons/GLTronDrawer.info)
are Martin "Mason" Merz's, drawn for GLTron (delivered 2026-11-13), cut to
their artwork by tools/icon_crop.py; this script does not touch them.

  --cycle OUTDIR           also renders the light-cycle icons that 0.5 had
                           before Mason's, from the game's light cycle
                           (data/lightcycle-high.obj, GLTron 0.70's model),
                           into OUTDIR (GLTron.info, GLTronDrawer.info)

Each light-cycle icon is a dual icon: a classic image in the four stock Workbench pens (0 grey
as nothing, 1 black, 2 white, 3 blue; pixels twice as tall as wide, as on a
640 x 256 screen) and a GlowIcon appended at the classic structure's exact
end (tools/merge_glowicon.py's rule: no pad byte), both cut to their artwork
(tools/icon_crop.py). The GlowIcon: up to 31 colours plus the transparent
one, a selected image brighter and with a halo, sharing the first image's
palette (as 3.2's def_amigaguide.info does), the halo in 3.2's yellow.

The scene: GLTron's own materials (data/lightcycle.mtl; the hull in the blue
player's colour from scripts/artpack.lua, a little brighter so it carries at
icon size), one light from the upper left, orthographic, 4 x 4 samples per
pixel. Pure standard library; previews go to build/icons/*.png.

    python3 -I tools/make_icons.py [--cycle OUTDIR]
"""
import math
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import amiga_icon  # noqa: E402
import icon_crop  # noqa: E402

OBJ = os.path.join(ROOT, "data", "lightcycle-high.obj")
SS = 4                                   # samples per pixel and axis

# GLTron's materials, the hull in the blue player's colour (artpack.lua:
# model_diffuse_2 0.12 0.52 0.60), lifted for a small icon
MATS = {
    "Hull":    {"kd": (0.18, 0.66, 0.86), "ks": 0.85, "ns": 24, "ka": 0.10},
    "Chassis": {"kd": (0.52, 0.54, 0.58), "ks": 0.35, "ns": 6, "ka": 0.10},
    "Window":  {"kd": (0.03, 0.05, 0.08), "ks": 1.00, "ns": 30, "ka": 0.02},
    "Rim":     {"kd": (0.05, 0.06, 0.08), "ks": 0.45, "ns": 12, "ka": 0.03},
    "Spoke":   {"kd": (0.05, 0.06, 0.08), "ks": 0.30, "ns": 12, "ka": 0.03},
}
WALL = (0.25, 0.85, 1.00)                # the light wall (trail_diffuse_2, brighter)
GRID = (0.20, 0.70, 0.95)


def norm(v):
    l = math.sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]) or 1.0
    return (v[0] / l, v[1] / l, v[2] / l)


def load_obj(path):
    vs, ns, tris, mat = [], [], [], "Hull"
    for line in open(path):
        p = line.split()
        if not p:
            continue
        if p[0] == "v":
            vs.append(tuple(map(float, p[1:4])))
        elif p[0] == "vn":
            ns.append(tuple(map(float, p[1:4])))
        elif p[0] == "usemtl":
            mat = p[1].strip()
        elif p[0] == "f":
            idx = []
            for t in p[1:]:
                a = t.split("/")
                idx.append((int(a[0]) - 1, int(a[2]) - 1 if len(a) > 2 and a[2] else -1))
            for k in range(1, len(idx) - 1):
                tris.append((mat, idx[0], idx[k], idx[k + 1]))
    return vs, ns, tris


class View(object):
    """orthographic: turn about z by az, tilt by el; screen x right, y down"""

    def __init__(self, az, el):
        self.ca, self.sa = math.cos(math.radians(az)), math.sin(math.radians(az))
        self.ce, self.se = math.cos(math.radians(el)), math.sin(math.radians(el))

    def rot(self, p):
        x, y, z = p
        x, y = x * self.ca - y * self.sa, x * self.sa + y * self.ca
        y, z = y * self.ce - z * self.se, y * self.se + z * self.ce
        return (x, y, z)            # x right, y into the screen (depth), z up


def raster(scene, view, width, height, light):
    """scene: [(kind, (p0, p1, p2), (n0, n1, n2) or colours, mat)] in world
    space -> rows of (r, g, b, a) at SS x SS supersampling, fitted to
    width x height (aspect kept, centred)"""
    pts = []
    for _, tri, _, _ in scene:
        for p in tri:
            pts.append(view.rot(p))
    x0, x1 = min(p[0] for p in pts), max(p[0] for p in pts)
    z0, z1 = min(p[2] for p in pts), max(p[2] for p in pts)
    W, H = width * SS, height * SS
    s = min((W - 2) / (x1 - x0), (H - 2) / (z1 - z0))
    ox = (W - (x1 - x0) * s) / 2 - x0 * s
    oz = (H - (z1 - z0) * s) / 2 + z1 * s
    zbuf = [[1e30] * W for _ in range(H)]
    col = [[None] * W for _ in range(H)]
    L = norm(view.rot(light))
    V = (0.0, -1.0, 0.0)                     # towards the viewer
    Hh = norm((L[0] + V[0], L[1] + V[1], L[2] + V[2]))

    def shade(kind, n, data, mat, u):
        if kind == "emit":
            c, k = data
            return (c[0] * k, c[1] * k, c[2] * k)
        m = MATS.get(mat, MATS["Chassis"])
        n = norm(n)
        if n[1] > 0:                         # facing away: light its back
            n = (-n[0], -n[1], -n[2])
        d = max(0.0, n[0] * L[0] + n[1] * L[1] + n[2] * L[2])
        sp = max(0.0, n[0] * Hh[0] + n[1] * Hh[1] + n[2] * Hh[2]) ** m["ns"] * m["ks"]
        return tuple(min(1.0, m["ka"] + m["kd"][i] * (0.25 + 0.85 * d) + sp) for i in range(3))

    for kind, tri, extra, mat in scene:
        p = [view.rot(q) for q in tri]
        sx = [q[0] * s + ox for q in p]
        sy = [oz - q[2] * s for q in p]
        dz = [q[1] for q in p]
        area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0])
        if abs(area) < 1e-9:
            continue
        ns_ = [view.rot(nn) for nn in extra] if kind == "mesh" else None
        bx0, bx1 = max(0, int(min(sx))), min(W - 1, int(max(sx)) + 1)
        by0, by1 = max(0, int(min(sy))), min(H - 1, int(max(sy)) + 1)
        for y in range(by0, by1 + 1):
            py = y + 0.5
            for x in range(bx0, bx1 + 1):
                px = x + 0.5
                w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area
                w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area
                w2 = 1.0 - w0 - w1
                if w0 < 0 or w1 < 0 or w2 < 0:
                    continue
                z = w0 * dz[0] + w1 * dz[1] + w2 * dz[2]
                if z >= zbuf[y][x]:
                    continue
                zbuf[y][x] = z
                if kind == "mesh":
                    n = tuple(w0 * ns_[0][i] + w1 * ns_[1][i] + w2 * ns_[2][i] for i in range(3))
                    col[y][x] = shade(kind, n, None, mat, None)
                else:                        # emit: extra = per-vertex brightness
                    k = w0 * extra[0] + w1 * extra[1] + w2 * extra[2]
                    col[y][x] = shade("emit", None, (mat, k), None, None)
    out = []
    for y in range(height):
        row = []
        for x in range(width):
            r = g = b = 0.0
            n = 0
            for yy in range(y * SS, y * SS + SS):
                for xx in range(x * SS, x * SS + SS):
                    c = col[yy][xx]
                    if c is not None:
                        r += c[0]; g += c[1]; b += c[2]; n += 1
            if n:
                row.append((r / n, g / n, b / n, n / float(SS * SS)))
            else:
                row.append((0.0, 0.0, 0.0, 0.0))
        out.append(row)
    return out


def cycle_scene(floor, wall_len=8.0):
    vs, ns, tris = load_obj(OBJ)
    scene = []
    for mat, a, b, c in tris:
        p = (vs[a[0]], vs[b[0]], vs[c[0]])
        if min(a[1], b[1], c[1]) < 0:
            e1 = [p[1][i] - p[0][i] for i in range(3)]
            e2 = [p[2][i] - p[0][i] for i in range(3)]
            fn = norm((e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2],
                       e1[0] * e2[1] - e1[1] * e2[0]))
            n = (fn, fn, fn)
        else:
            n = (ns[a[1]], ns[b[1]], ns[c[1]])
        scene.append(("mesh", p, n, mat))
    # the light wall: from the cycle's tail (the model's nose is at -y, its
    # cockpit there) straight back, a little lower than the cycle, brightest
    # along its top edge and near the cycle
    z0, z1 = -2.05, 0.55
    y0, y1 = 4.3, 4.3 + wall_len
    steps = 12
    for k in range(steps):
        ya = y0 + (y1 - y0) * k / steps
        yb = y0 + (y1 - y0) * (k + 1) / steps
        fa = 1.0 - 0.75 * k / steps
        fb = 1.0 - 0.75 * (k + 1) / steps
        quad = [((0, ya, z0), 0.45 * fa), ((0, yb, z0), 0.45 * fb),
                ((0, yb, z1), 1.0 * fb), ((0, ya, z1), 1.0 * fa)]
        for tri in ((0, 1, 2), (0, 2, 3)):
            scene.append(("emit", tuple(quad[i][0] for i in tri),
                          tuple(quad[i][1] for i in tri), WALL))
    if floor:
        # a piece of the arena just around the cycle and its wall: a dark
        # floor with the grid's lines every 3 units
        x0, x1, y0f, y1f, gz = -4.5, 4.5, -6.5, 4.3 + wall_len + 0.5, -2.06
        lw = 0.18
        dark = (0.10, 0.10, 0.10)
        scene.append(("emit", ((x0, y0f, gz), (x1, y0f, gz), (x1, y1f, gz)), dark, (0.25, 0.25, 0.35)))
        scene.append(("emit", ((x0, y0f, gz), (x1, y1f, gz), (x0, y1f, gz)), dark, (0.25, 0.25, 0.35)))
        lines = []
        t = -3.0
        while t <= 3.01:
            lines.append(((t - lw, y0f), (t + lw, y0f), (t + lw, y1f), (t - lw, y1f)))
            t += 3.0
        t = -6.0
        while t <= y1f - 0.5:
            lines.append(((x0, t - lw), (x1, t - lw), (x1, t + lw), (x0, t + lw)))
            t += 3.0
        for line in lines:
            q = [(a, b, gz + 0.01) for a, b in line]
            scene.append(("emit", (q[0], q[1], q[2]), (0.8, 0.8, 0.8), GRID))
            scene.append(("emit", (q[0], q[2], q[3]), (0.8, 0.8, 0.8), GRID))
    return scene


# ------------------------------------------------------------ the GlowIcon

def median_cut(colours, n):
    boxes = [colours]
    while len(boxes) < n:
        boxes.sort(key=lambda b: -len(b))
        b = boxes[0]
        if len(b) < 2:
            break
        ranges = [max(c[i] for c in b) - min(c[i] for c in b) for i in range(3)]
        ch = ranges.index(max(ranges))
        b.sort(key=lambda c: c[ch])
        mid = len(b) // 2
        boxes[0:1] = [b[:mid], b[mid:]]
    pal = []
    for b in boxes:
        pal.append(tuple(int(round(sum(c[i] for c in b) / len(b))) for i in range(3)))
    return pal


def quantise(img, ncol=31):
    """img rows of (r, g, b, a) 0..1 -> (palette incl. transparent 0, rows of
    indices); alpha below one half is transparent"""
    cols = [tuple(int(min(255, max(0, c * 255))) for c in px[:3])
            for row in img for px in row if px[3] >= 0.5]
    pal = [(0, 0, 0)] + median_cut(list(cols), ncol)
    rows = []
    for row in img:
        out = []
        for px in row:
            if px[3] < 0.5:
                out.append(0)
                continue
            c = tuple(int(min(255, max(0, v * 255))) for v in px[:3])
            best, bd = 1, 1 << 30
            for i in range(1, len(pal)):
                p = pal[i]
                d = (p[0] - c[0]) ** 2 + (p[1] - c[1]) ** 2 + (p[2] - c[2]) ** 2
                if d < bd:
                    best, bd = i, d
            out.append(best)
        rows.append(out)
    return pal, rows


def selected(img):
    """brighter, with a one-pixel halo around the artwork in AmigaOS 3.2's
    yellow (its own GlowIcons' selected look)"""
    h, w = len(img), len(img[0])
    out = [[(min(1.0, p[0] * 1.25 + 0.06), min(1.0, p[1] * 1.25 + 0.06),
             min(1.0, p[2] * 1.25 + 0.06), p[3]) for p in row] for row in img]
    for y in range(h):
        for x in range(w):
            if img[y][x][3] >= 0.5:
                continue
            near = any(0 <= y + dy < h and 0 <= x + dx < w and img[y + dy][x + dx][3] >= 0.5
                       for dy in (-1, 0, 1) for dx in (-1, 0, 1))
            if near:
                out[y][x] = (1.0, 0.84, 0.18, 1.0)
    return out


def glow_form(img):
    sel = selected(img)
    h, w = len(img), len(img[0])
    # one palette for both images: quantise them together
    both = img + sel
    pal, rows = quantise(both)
    rows_n, rows_s = rows[:h], rows[h:]
    depth = max(1, (len(pal) - 1).bit_length())
    palbytes = b"".join(bytes(p) for p in pal)
    face = bytes((w - 1, h - 1, 0, 0)) + struct.pack(">H", len(palbytes) - 1)
    body = b"ICON" + icon_crop.chunk(b"FACE", face)
    for k, rows_ in enumerate((rows_n, rows_s)):
        px = [v for row in rows_ for v in row]
        data = icon_crop.rle(px, depth)
        if k == 0:
            head = bytes((0, len(pal) - 1, 3, 1, 0, depth)) + struct.pack(">HH", len(data) - 1, len(palbytes) - 1)
            body += icon_crop.chunk(b"IMAG", head + data + palbytes)
        else:
            head = bytes((0, 0, 1, 1, 0, depth)) + struct.pack(">HH", len(data) - 1, 0)
            body += icon_crop.chunk(b"IMAG", head + data)
    return b"FORM" + struct.pack(">I", len(body)) + body, pal, rows_n, rows_s


# ------------------------------------------------------------ the classic

def classic_canvas(img, w, h):
    """img (square pixels) -> a Canvas of w x h in the four pens, h about half
    the picture's height (hires pixels), ordered-dithered"""
    bayer = [[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]]
    ih, iw = len(img), len(img[0])
    c = amiga_icon.Canvas(w, h, bg=amiga_icon.GREY)
    for y in range(h):
        for x in range(w):
            # the source area of this (tall) pixel
            ys0, ys1 = y * ih / float(h), (y + 1) * ih / float(h)
            xs0, xs1 = x * iw / float(w), (x + 1) * iw / float(w)
            r = g = b = a = 0.0
            n = 0
            yy = int(ys0)
            while yy < ys1 and yy < ih:
                xx = int(xs0)
                while xx < xs1 and xx < iw:
                    p = img[yy][xx]
                    r += p[0] * p[3]; g += p[1] * p[3]; b += p[2] * p[3]; a += p[3]; n += 1
                    xx += 1
                yy += 1
            if not n or a / n < 0.45:
                continue
            r, g, b = r / a, g / a, b / a
            lum = 0.3 * r + 0.55 * g + 0.15 * b
            blueish = b > r + 0.15 and b > 0.35
            t = (bayer[y & 3][x & 3] + 0.5) / 16.0
            if blueish:
                pen = amiga_icon.WHITE if lum > 0.62 + 0.25 * (t - 0.5) else amiga_icon.BLUE
                if lum < 0.16:
                    pen = amiga_icon.BLACK
            else:
                pen = amiga_icon.WHITE if lum > 0.55 + 0.3 * (t - 0.5) else amiga_icon.BLACK
            c.set(x, y, pen)
    return c


def write_dual(path, img, classic_w, classic_h, do_type, preview, **kw):
    form, pal, rows_n, rows_s = glow_form(img)
    canvas = classic_canvas(img, classic_w, classic_h)
    tmp = path + ".classic"
    amiga_icon.write_info(tmp, canvas, do_type=do_type, **kw)
    classic = open(tmp, "rb").read()
    os.remove(tmp)
    data = classic + form                     # exactly at its end: no pad
    data, _ = icon_crop.crop(data)
    open(path, "wb").write(data)
    # previews: the GlowIcon (normal | selected) and the classic, 6x
    rgb = []
    for y in range(len(rows_n)):
        rgb.append([pal[v] if v else (170, 170, 170) for v in rows_n[y]] + [(170, 170, 170)] * 2 +
                   [pal[v] if v else (170, 170, 170) for v in rows_s[y]])
    sc = 6
    big = [bytes(v for c in row for _ in range(sc) for v in c) for row in rgb for _ in range(sc)]
    amiga_icon._write_png(preview + "-glow.png", big, len(rgb[0]) * sc, len(big))
    canvas.to_png(preview + "-classic.png", scale=6)
    return len(data)


def text_icon(path):
    """icons/text.info: a plain-text document (COPYING). The classic image is
    the stock document icon (icons/readme/readme-classic.info, RadeonGL's),
    the GlowIcon Mason's readme icon from his complementary AmigaOS 3.2 pack
    (icons/readme/Readme-glow.info, the user's standard for readmes); default
    tool MultiView. tools/merge_glowicon.py's recipe."""
    import merge_glowicon
    src = os.path.join(ROOT, "icons", "readme")
    canvas = amiga_icon.read_icon_image(os.path.join(src, "readme-classic.info"))
    tmp = path + ".classic"
    amiga_icon.write_info(tmp, canvas, do_type=amiga_icon.WBPROJECT,
                          default_tool="SYS:Utilities/MultiView", stack=4096)
    sys.argv = ["merge_glowicon.py", tmp, os.path.join(src, "Readme-glow.info"), path]
    merge_glowicon.main()
    os.remove(tmp)


def cycle_icons(dest):
    """The light-cycle icons (0.5 before Mason's) into dest -- never icons/."""
    out = os.path.join(ROOT, "build", "icons")
    os.makedirs(out, exist_ok=True)
    os.makedirs(dest, exist_ok=True)
    light = (-0.55, -0.45, 0.75)
    view = View(az=120, el=16)               # driving to the right, the wall behind
    img = raster(cycle_scene(False, 5.5), view, 54, 30, light)
    n = write_dual(os.path.join(dest, "GLTron.info"), img, 54, 16, amiga_icon.WBTOOL,
                   os.path.join(out, "GLTron"), stack=32768)
    print(os.path.join(dest, "GLTron.info"), n, "bytes")
    view = View(az=125, el=26)
    img = raster(cycle_scene(True, 6.0), view, 50, 40, light)
    n = write_dual(os.path.join(dest, "GLTronDrawer.info"), img, 50, 21, amiga_icon.WBDRAWER,
                   os.path.join(out, "GLTronDrawer"))
    print(os.path.join(dest, "GLTronDrawer.info"), n, "bytes")


def main():
    args = sys.argv[1:]
    if args[:1] == ["--cycle"] and len(args) == 2:
        dest = os.path.abspath(args[1])
        if dest == os.path.join(ROOT, "icons"):
            sys.exit("make_icons: --cycle must not write into icons/ (Mason's icons live there)")
        cycle_icons(dest)
    elif args:
        sys.exit("usage: make_icons.py [--cycle OUTDIR]")
    os.makedirs(os.path.join(ROOT, "icons"), exist_ok=True)
    text_icon(os.path.join(ROOT, "icons", "text.info"))


if __name__ == "__main__":
    main()
