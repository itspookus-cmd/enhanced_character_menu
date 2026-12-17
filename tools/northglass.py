"""Builds the mod's copy of the Northglass icon pack.

Usage: python3 -I northglass.py <unzipped Northglass folder> <output icons folder> <size>

- New illustrations: the pack's transparent artwork (Transparent/), one file per distinct picture.
- Weapons from the earlier supplied pack: their flat tier-coloured background is taken out, so the mod's rarity
  colour can sit behind them as the frame design asks. Antialiased edges are un-mixed from the old background.
- Laid out to fill the frame (the owner's notes on the first in-game look: pictures too small, weapons hard to see):
  armour, clothing and jewellery are trimmed to their artwork and fitted with a small margin; weapons are turned onto the
  diagonal with the tip or head toward the top right and zoomed on their best part (FOCUS): a sword's or dagger's guard
  in the middle of the frame, an axe's blade or a mace's or staff's head whole in the top-right corner, a bow's grip in
  the middle. The rest runs off the corners. Arrows (quivers) are just trimmed.
- Every picture is <size> square, keeping its transparency (scaled premultiplied, so edges don't darken).
- index.csv lists every item name the pack names, its picture, and the pack's tier for it (the mod uses that tier
  only for items its rarity rules can't place by material, such as clothing and jewellery).
"""
import csv
import os
import sys

import numpy as np
from PIL import Image
from scipy import ndimage

SRC, OUT, SIZE = sys.argv[1], sys.argv[2], int(sys.argv[3])

BG_CORE = 6  # a pixel this close to the background colour (max channel difference) can be background
MIN_REGION = 40  # background-coloured regions smaller than this many pixels belong to the weapon
EDGE_BAND = 2  # pixels next to the background whose transparency is worked out from their colour


def unbake(path):
    """The weapon without its flat background, as RGBA."""
    rgb = np.asarray(Image.open(path).convert("RGB")).astype(np.float32)
    h, w, _ = rgb.shape
    corners = np.array([rgb[0, 0], rgb[0, w - 1], rgb[h - 1, 0], rgb[h - 1, w - 1]])
    bg = np.median(corners, axis=0)
    dist = np.abs(rgb - bg).max(axis=2)

    # background: background-coloured regions big enough not to be part of the weapon. this also clears the gap
    # between a bow and its string, which doesn't touch the border
    near = dist <= BG_CORE
    labels, n = ndimage.label(near)
    sizes = ndimage.sum(near, labels, index=np.arange(1, n + 1))
    keep = np.zeros(n + 1, dtype=bool)
    keep[1:] = sizes >= MIN_REGION
    background = keep[labels]

    alpha = np.where(background, 0.0, 1.0).astype(np.float32)

    # the weapon's edge: mixes of the weapon and the old background. how far a pixel's colour is from the background,
    # against the nearest solid weapon colour's distance, says how much of it is weapon
    band = ndimage.binary_dilation(background, iterations=EDGE_BAND) & ~background
    solid = ~background & ~band
    ref = ndimage.maximum_filter(np.where(solid, dist, 0.0), size=2 * EDGE_BAND + 3)
    ref = np.maximum(ref, 24.0)
    edge_alpha = np.clip((dist - BG_CORE * 0.5) / ref, 0.0, 1.0)
    alpha = np.where(band, edge_alpha, alpha)

    # un-mix the background out of the edge pixels: colour = bg + (pixel - bg) / alpha
    a = np.maximum(alpha, 1e-3)[..., None]
    fg = np.where(band[..., None], bg + (rgb - bg) / a, rgb)
    fg = np.clip(fg, 0, 255)

    out = np.dstack([fg, alpha * 255.0]).round().astype(np.uint8)
    return Image.fromarray(out, "RGBA")


MARGIN = 0.05  # of the square, kept clear round the artwork
MAX_ZOOM = 3.3  # a weapon's best part is shown at most this much bigger than its 300 px source (thin katanas hit this)

# each weapon kind's best part, the spotlight (the owner's notes: swords the guard, axes the blade, and so on), and how much
# of the weapon's length the frame shows round it
FOCUS = {
    "Sword": ("guard", 0.40),
    "Greatsword": ("guard", 0.36),
    "Dagger": ("guard", 0.60),
    "War Axe": ("head", 0.42),
    "Battleaxe": ("head", 0.38),
    "Mace": ("head", 0.40),
    "Warhammer": ("head", 0.38),
    "Staff": ("head", 0.32),
    "Bow": ("middle", 0.62),  # the riser and grip, the limbs running off both corners
}


def premul(img):
    return img.convert("RGBA").convert("RGBa")


def place(img, box, scale, offset):
    """img (premultiplied) cropped to box, scaled, pasted at offset on a transparent square."""
    crop = img.crop(box)
    w = max(1, round(crop.width * scale))
    h = max(1, round(crop.height * scale))
    crop = crop.resize((w, h), Image.LANCZOS)
    canvas = Image.new("RGBa", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.paste(crop, (round(offset[0]), round(offset[1])))
    return canvas.convert("RGBA")


def alpha_box(img, threshold=8):
    a = np.asarray(img)[..., 3]
    ys, xs = np.nonzero(a > threshold)
    return xs.min(), ys.min(), xs.max() + 1, ys.max() + 1


def fit(img):
    """Trimmed to its artwork and centred, as large as the margin allows."""
    img = premul(img)
    x0, y0, x1, y1 = alpha_box(img)
    room = SIZE * (1 - 2 * MARGIN)
    scale = room / max(x1 - x0, y1 - y0)
    w, h = (x1 - x0) * scale, (y1 - y0) * scale
    return place(img, (x0, y0, x1, y1), scale, ((SIZE - w) / 2, (SIZE - h) / 2))


def upright_to_diagonal(img):
    """The weapon turned so its tip or head points to the top right."""
    a = np.asarray(img)[..., 3].astype(np.float32)
    ys, xs = np.nonzero(a > 128)
    c = np.array([xs.mean(), ys.mean()])
    cov = np.cov(np.vstack([xs - c[0], ys - c[1]]))
    axis = np.linalg.eigh(cov)[1][:, 1]
    t = (xs - c[0]) * axis[0] + (ys - c[1]) * axis[1]
    ends = [c + t.min() * axis, c + t.max() * axis]
    # the tip or head is the upper end: the packs draw weapons head up (upright, or leaning to a top corner)
    head, tail = (ends[0], ends[1]) if ends[0][1] < ends[1][1] else (ends[1], ends[0])
    d = head - tail
    angle = np.degrees(np.arctan2(d[1], d[0]))  # image coordinates, y down
    return img.rotate(angle + 45.0, resample=Image.BICUBIC, expand=True)  # counter-clockwise on screen


def guard_at(along, across, lo, hi):
    """Where along the weapon the guard is: its widest point in the grip's half (the bottom left), else a quarter up."""
    bins = 80
    edges = np.linspace(lo, hi, bins + 1)
    widths = np.zeros(bins)
    for i in range(bins):
        sel = (along >= edges[i]) & (along < edges[i + 1])
        if sel.sum() > 3:
            q = across[sel]
            widths[i] = np.percentile(q, 98) - np.percentile(q, 2)
    widths = np.convolve(widths, np.ones(3) / 3, mode="same")
    grip_half = widths[: bins // 2]
    blade = np.median(widths[bins // 2:][widths[bins // 2:] > 0]) if (widths[bins // 2:] > 0).any() else 1.0
    i = int(np.argmax(grip_half))
    if grip_half[i] < 1.3 * blade:  # no clear guard: a quarter of the way up
        return lo + 0.25 * (hi - lo)
    return (edges[i] + edges[i + 1]) / 2


def diagonal(img, kind):
    """A weapon on the diagonal, tip or head to the top right, the frame on its best part."""
    img = premul(img)
    if (np.asarray(img)[..., 3] > 128).sum() < 20:
        return fit(img)
    turned = upright_to_diagonal(img)
    ta = np.asarray(turned)[..., 3]
    ys, xs = np.nonzero(ta > 8)
    u = np.array([1.0, -1.0]) / np.sqrt(2.0)  # along the weapon, toward the tip or head
    v = np.array([1.0, 1.0]) / np.sqrt(2.0)   # across it
    along = xs * u[0] + ys * u[1]
    across = xs * v[0] + ys * v[1]
    lo, hi = along.min(), along.max()
    length = hi - lo
    focus, share = FOCUS[kind]
    window = share * length
    room = SIZE * (1 - 2 * MARGIN)

    if focus == "head":
        # the head in the top-right corner, whole; the shaft runs off the bottom left
        keep = along >= hi - window
        x0, y0, x1, y1 = xs[keep].min(), ys[keep].min(), xs[keep].max() + 1, ys[keep].max() + 1
        scale = min(room / max(x1 - x0, y1 - y0), MAX_ZOOM * SIZE / 300.0)
        right, top = SIZE * (1 - MARGIN), SIZE * MARGIN
        w, h = (x1 - x0) * scale, (y1 - y0) * scale
        if w < room:
            right -= (room - w) / 2
        if h < room:
            top += (room - h) / 2
        ox, oy = right - x1 * scale, top - y0 * scale
    else:
        # the guard (or a bow's grip) in the middle of the frame, a little more blade than grip; both ends run off the
        # corners. the frame's diagonal holds the window along the weapon, and its width across must fit too
        centre = guard_at(along, across, lo, hi) if focus == "guard" else (lo + hi) / 2
        if focus == "guard":
            centre += 0.12 * window  # toward the blade
        sel = np.abs(along - centre) <= window / 2
        diag = SIZE * np.sqrt(2.0) * (1 - 2 * MARGIN)
        wide = np.percentile(across[sel], 99) - np.percentile(across[sel], 1) if sel.sum() > 10 else 1.0
        if focus == "guard" and wide < 0.12 * length:
            # a thin blade with a small guard (a katana): closer still, or it's a line across the frame
            window = 0.26 * length
            sel = np.abs(along - centre) <= window / 2
            wide = np.percentile(across[sel], 99) - np.percentile(across[sel], 1) if sel.sum() > 10 else 1.0
        scale = min(diag / window, 0.8 * diag / max(wide, 1.0), MAX_ZOOM * SIZE / 300.0)
        # the point on the weapon's middle line at the window's centre goes to the frame's centre
        mid = np.abs(along - centre) <= max(2.0, 0.04 * window)
        cy = across[mid].mean() if mid.sum() else across.mean()
        px = centre * u[0] + cy * v[0]
        py = centre * u[1] + cy * v[1]
        ox, oy = SIZE / 2 - px * scale, SIZE / 2 - py * scale

    full = turned.resize((max(1, round(turned.width * scale)), max(1, round(turned.height * scale))), Image.LANCZOS)
    canvas = Image.new("RGBa", (SIZE, SIZE), (0, 0, 0, 0))
    canvas.paste(full, (round(ox), round(oy)))
    return canvas.convert("RGBA")


def laid_out(img, row):
    if row["category"] == "Weapons" and row["type"] in FOCUS:
        return diagonal(img, row["type"])
    return fit(img)


def main():
    with open(os.path.join(SRC, "catalog.csv"), encoding="utf-8-sig", newline="") as f:
        rows = list(csv.DictReader(f))

    by_image = {}  # image_id -> output path, relative to OUT's parent (the mod's folder)
    index = []
    for row in rows:
        # one file per distinct picture: new illustrations by their transparent source (the same art can have tiles in
        # two tier colours), supplied weapons by their tile
        image = row["source_ref"] if row["source"] == "New illustration" else row["image_id"]
        if image not in by_image:
            if row["source"] == "New illustration":
                art = Image.open(os.path.join(SRC, row["source_ref"]))
                stem = os.path.splitext(os.path.basename(row["source_ref"]))[0]
            else:
                art = unbake(os.path.join(SRC, row["file"]))
                stem = os.path.splitext(os.path.basename(row["file"]))[0]
            folder = os.path.join(row["category"], row["type"])
            rel = os.path.join(folder, stem + ".png")
            # two pictures can't share a file name
            n = 2
            while any(v == rel for v in by_image.values()):
                rel = os.path.join(folder, f"{stem}_{n}.png")
                n += 1
            os.makedirs(os.path.join(OUT, folder), exist_ok=True)
            laid_out(art, row).save(os.path.join(OUT, rel), optimize=True)
            by_image[image] = rel
        index.append((row["name"], by_image[image].replace(os.sep, "/"), row["tier"], row["category"], row["type"]))

    with open(os.path.join(OUT, "index.csv"), "w", encoding="utf-8", newline="") as f:
        w = csv.writer(f)
        w.writerow(["name", "file", "tier", "category", "type"])
        for line in sorted(index, key=lambda r: r[0].lower()):
            w.writerow(line)
    print(f"{len(by_image)} pictures for {len(index)} names in {OUT}")


if __name__ == "__main__":
    main()
