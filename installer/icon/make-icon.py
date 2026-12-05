#!/usr/bin/env python3
"""Render the CDXXXVI installer icon: black squircle, outlined studio monitor whose
drivers are skulls, plus the CDXXXVI wordmark."""
import os
from PIL import Image, ImageDraw, ImageFont

OUT_DIR = os.path.dirname(os.path.abspath(__file__))
S = 2048          # supersampled canvas
K = S / 1024.0    # coordinate scale

WHITE = (242, 242, 242, 255)
DIM = (170, 170, 170, 255)
BLACK = (5, 5, 5, 255)


def sc(*v):
    return [x * K for x in v]


def load_font(size):
    for path, index in (
        ("/System/Library/Fonts/Supplemental/Avenir Next.ttc", 8),   # Heavy
        ("/System/Library/Fonts/Supplemental/Avenir Next.ttc", 2),   # Demi Bold
        ("/System/Library/Fonts/HelveticaNeue.ttc", 1),
        ("/System/Library/Fonts/Helvetica.ttc", 1),
    ):
        try:
            return ImageFont.truetype(path, int(size * K), index=index)
        except Exception:
            continue
    return ImageFont.load_default()


def skull(d, cx, cy, r, stroke):
    """Contour skull: smooth silhouette via distance-transform ring, sockets, nose, teeth."""
    import math
    import numpy as np
    import cv2

    s = int(stroke * K)
    cx, cy, r = cx * K, cy * K, r * K
    tcy = cy - 0.15 * r          # cranium centre
    jy = cy + 0.63 * r           # where the jaw meets the cranium
    jx = 0.62 * r

    # silhouette: cranium arc (bottom left open) + tapered jaw
    pts = []
    a0 = math.radians(128.5)
    a1 = math.radians(411.5)
    steps = 360
    for i in range(steps + 1):
        a = a0 + (a1 - a0) * i / steps
        pts.append((cx + r * math.cos(a), tcy + r * math.sin(a)))
    pts += [(cx + jx, jy),
            (cx + 0.45 * r, cy + 1.15 * r),
            (cx - 0.45 * r, cy + 1.15 * r),
            (cx - jx, jy)]

    mask_img = Image.new("L", (S, S), 0)
    ImageDraw.Draw(mask_img).polygon(pts, fill=255)
    mask = np.array(mask_img)
    dist = cv2.distanceTransform(mask, cv2.DIST_L2, cv2.DIST_MASK_PRECISE)
    ring = (dist > 0.5) & (dist <= s)
    layer = np.zeros((S, S, 4), np.uint8)
    layer[ring] = WHITE
    img.alpha_composite(Image.fromarray(layer, "RGBA"))

    # eye sockets
    er = 0.26 * r
    for ex in (cx - 0.40 * r, cx + 0.40 * r):
        d.ellipse((ex - er, tcy - er, ex + er, tcy + er),
                  outline=WHITE, width=max(1, int(s * 0.8)))

    # nose
    d.polygon([(cx, cy + 0.16 * r),
               (cx - 0.13 * r, cy + 0.48 * r),
               (cx + 0.13 * r, cy + 0.48 * r)],
              outline=WHITE, width=max(1, int(s * 0.8)))

    # mouth line + teeth
    d.line((cx - 0.48 * r, cy + 0.72 * r, cx + 0.48 * r, cy + 0.72 * r),
           fill=WHITE, width=max(1, int(s * 0.55)))
    for tx in (-0.24, 0.0, 0.24):
        d.line((cx + tx * r, cy + 0.72 * r, cx + tx * r, cy + 1.05 * r),
               fill=WHITE, width=max(1, int(s * 0.5)))


img = Image.new("RGBA", (S, S), (0, 0, 0, 0))
d = ImageDraw.Draw(img)

# --- squircle background -------------------------------------------------
d.rounded_rectangle(sc(62, 62, 962, 962), radius=210 * K, fill=BLACK)
d.rounded_rectangle(sc(63, 63, 961, 961), radius=209 * K,
                    outline=(46, 46, 46, 255), width=max(1, int(2 * K)))

# --- monitor cabinet -----------------------------------------------------
cab = sc(342, 182, 682, 742)
d.rounded_rectangle(cab, radius=26 * K, outline=WHITE, width=int(11 * K))

# screws
for sx, sy in ((364, 204), (660, 204), (364, 720), (660, 720)):
    d.ellipse(sc(sx - 4, sy - 4, sx + 4, sy + 4), fill=DIM)

# --- drivers as skulls ---------------------------------------------------
skull(d, 512, 300, 62, 9)     # tweeter
skull(d, 512, 566, 106, 11)   # woofer

# --- wordmark ------------------------------------------------------------
text = "CDXXXVI"
size = 94
spacing = 10
font = load_font(size)
widths = [d.textlength(ch, font=font) for ch in text]
total = sum(widths) + spacing * K * (len(text) - 1)
x = (S - total) / 2
y = 858 * K
for ch, w in zip(text, widths):
    d.text((x, y), ch, font=font, fill=WHITE, anchor="ls")
    x += w + spacing * K

img = img.resize((1024, 1024), Image.LANCZOS)
img.save(os.path.join(OUT_DIR, "CDXXXVI-icon.png"))
print("wrote", os.path.join(OUT_DIR, "CDXXXVI-icon.png"))
