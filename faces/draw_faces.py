"""Mock-ups of Willy's OLED expressions at the real 128x64 resolution, animated.

Each face is a function face(d, t) that draws one frame at time t (seconds) into a
128x64 1-bit image, using only shapes U8g2 can also draw (rounded boxes, triangles,
circles/ellipses, lines). The firmware will do the same: work out t from millis()
and redraw about 20 times per second.

Output (in this folder):
  expressions_anim.gif   all faces animating together
Run: python draw_faces.py
"""
import math
import random
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont, ImageChops

W, H = 128, 64
HERE = Path(__file__).parent
FONT = "C:/Windows/Fonts/arialbd.ttf"
FPS, LOOP = 20, 4.0                      # 20 frames/s, every face loops in 4 s

EW, EH, R = 30, 34, 8                    # eye size and corner radius
LX, RX, CY = 40, 88, 28                  # eye centres
MY = 55                                  # mouth centre line


# ---- helpers -----------------------------------------------------------------

def ease(x):                              # smooth 0..1
    x = max(0.0, min(1.0, x))
    return x * x * (3 - 2 * x)


def blink(t, at, dur=0.18):
    """Eye height factor: 1 = open, dips to ~0.08 around time `at`."""
    x = abs(t - at) / (dur / 2)
    return 1.0 if x >= 1 else 0.08 + 0.92 * x


def font(size):
    return ImageFont.truetype(FONT, size)


def eye(d, cx, cy, w=EW, h=EH, r=R):
    h = max(2, int(h))
    r = min(r, h // 2)
    d.rounded_rectangle([cx - w // 2, cy - h // 2, cx + w // 2, cy + h // 2], r, fill=1)


def eyes(d, dx=0, dy=0, w=EW, h=EH, r=R):
    for cx in (LX, RX):
        eye(d, cx + dx, CY + dy, w, h, r)


def lid_flat(d, y):
    d.rectangle([0, 0, W, y], fill=0)


def lid_slant(d, top, inner, outer, dx=0):
    """Black wedges over the eye tops. inner > outer = angry, outer > inner = sad."""
    l0, l1 = LX - EW // 2 - 2 + dx, LX + EW // 2 + 2 + dx
    r0, r1 = RX - EW // 2 - 2 + dx, RX + EW // 2 + 2 + dx
    d.polygon([(l0, top), (l1, top), (l1, top + inner), (l0, top + outer)], fill=0)
    d.polygon([(r0, top), (r1, top), (r1, top + outer), (r0, top + inner)], fill=0)
    d.rectangle([0, 0, W, top], fill=0)


def smile(d, cx, cy, w, depth, width=2):
    d.arc([cx - w // 2, cy - depth, cx + w // 2, cy + depth], 20, 160, fill=1, width=width)


def frown(d, cx, cy, w, depth, width=2):
    d.arc([cx - w // 2, cy - depth, cx + w // 2, cy + depth], 200, 340, fill=1, width=width)


# ---- expressions (d = canvas, t = seconds into the 4 s loop) -----------------

def waking(d, t):
    # 0-1.5 s eyes open slowly with a yawn; 1.5-2.2 s two quick blinks; then awake, small smile
    open_f = ease(t / 1.5)
    h = 3 + (EH - 3) * open_f
    h *= min(blink(t, 1.8), blink(t, 2.1))
    eyes(d, h=h)
    if t < 1.5:                                       # yawn: "O" mouth grows then closes
        y = math.sin(math.pi * t / 1.5)
        mh = 2 + 10 * y
        d.ellipse([64 - 5 - 3 * y, MY - mh / 2, 64 + 5 + 3 * y, MY + mh / 2], outline=1, width=2)
    else:
        smile(d, 64, MY - 3, 16, 4)
    dots = int(t * 3) % 4 if t < 1.5 else 0
    d.text((100, 2), "." * dots, fill=1, font=font(12))


def sleeping(d, t):
    br = math.sin(2 * math.pi * t / LOOP * 2)        # slow breathing, 2 breaths per loop
    dy = round(br * 1.5)
    for cx in (LX, RX):                               # closed eyes: thick arcs
        d.arc([cx - 15, CY - 10 + dy, cx + 15, CY + 10 + dy], 20, 160, fill=1, width=3)
    mh = 3 + 2 * (br + 1)                             # small "o" mouth breathing in/out
    d.ellipse([64 - 3, MY - mh / 2 + dy, 64 + 3, MY + mh / 2 + dy], outline=1, width=1)
    for k in range(3):                                # Z's float up and grow, one after another
        p = ((t / LOOP) * 2 + k / 3) % 1.0
        if p < 0.9:
            d.text((96 + 22 * p, 24 - 30 * p), "Z", fill=1, font=font(round(7 + 7 * p)))


def watching(d, t):
    # gaze: centre -> left -> centre -> right, smooth; blink at 1.0 s and 3.3 s
    keys = [(0, 0), (0.4, 0), (0.8, -8), (1.6, -8), (2.0, 0), (2.4, 8), (3.2, 8), (3.6, 0), (4.0, 0)]
    for (t0, g0), (t1, g1) in zip(keys, keys[1:]):
        if t0 <= t <= t1:
            gx = g0 + (g1 - g0) * ease((t - t0) / (t1 - t0))
            break
    gx = round(gx)
    hf = min(blink(t, 1.0), blink(t, 3.3))
    eyes(d, dx=gx, h=EH * hf)
    smile(d, 64 + gx // 2, MY - 2, 12, 3)             # small calm smile follows the gaze


def annoyed(d, t):
    # side-eye: slides slowly right, holds, slides back; lids drop a little lower then lift
    gx = round(6 * math.sin(2 * math.pi * t / LOOP))
    lid = CY - EH // 2 + 13 + round(2 * (1 - math.cos(2 * math.pi * t / LOOP)) / 2)
    eyes(d, dx=gx)
    lid_flat(d, lid)
    d.line([57 + gx // 2, MY, 71 + gx // 2, MY], fill=1, width=2)
    if 2.8 < t < 3.4:                                 # "huff" puff
        p = (t - 2.8) / 0.6
        d.ellipse([84 + 10 * p, MY - 3, 88 + 10 * p, MY + 1], outline=1)


def angry(d, t):
    # eyes bob with a fast pulse, lids twitch lower now and then
    bob = round(1.5 * math.sin(2 * math.pi * t * 2))
    tw = 4 if (int(t * FPS) % 30) < 3 else 0
    eyes(d, dy=bob)
    lid_slant(d, CY - EH // 2 - 1 + bob, 19 + tw, 4)
    d.line([56, MY + 2, 64, MY - 2, 72, MY + 2], fill=1, width=2)


def furious(d, t):
    rnd = random.Random(int(t * FPS))                 # whole face shakes each frame
    sx, sy = rnd.randint(-2, 2), rnd.randint(-1, 1)
    eyes(d, dx=sx, dy=sy + 2, h=26, r=6)
    lid_slant(d, CY - 13 + 1 + sy, 22, 2, dx=sx)
    d.line([LX - 18 + sx, 6 + sy, LX + 16 + sx, 14 + sy], fill=1, width=3)
    d.line([RX - 16 + sx, 14 + sy, RX + 18 + sx, 6 + sy], fill=1, width=3)
    ph = 3 if int(t * 8) % 2 else -3                  # zigzag mouth flips phase
    pts = []
    for i in range(6):
        pts += [52 + 5 * i + sx, MY + 1 + sy + (ph if i % 2 else -ph)]
    d.line(pts, fill=1, width=2)
    if int(t * 6) % 2:                                # shake marks flicker
        for x, y in ((4, 6), (118, 6), (6, 50), (116, 48)):
            d.line([x, y, x + 5, y + 5], fill=1)


def happy(d, t):
    hop = -round(4 * abs(math.sin(2 * math.pi * t / 1.0)))   # bouncy hop, 1 per second
    for cx in (LX, RX):
        d.ellipse([cx - 15, CY - 14 + hop, cx + 15, CY + 16 + hop], fill=1)
        d.ellipse([cx - 17, CY - 4 + hop, cx + 17, CY + 26 + hop], fill=0)
    smile(d, 64, MY - 4 + hop, 22, 6)


def scared(d, t):
    # 0-0.3 s eyes pop from normal to huge; then pupils dart around; mouth trembles
    pop = ease(t / 0.3)
    rr = 12 + 6 * pop
    rnd = random.Random(int(t * 5))
    px, py = rnd.randint(-4, 4), rnd.randint(-3, 3)
    for cx in (LX, RX):
        d.ellipse([cx - rr, CY - rr, cx + rr, CY + rr], outline=1, width=3)
        d.ellipse([cx - 4 + px * pop, CY - 4 + py * pop, cx + 4 + px * pop, CY + 4 + py * pop], fill=1)
    tr = 1 if int(t * FPS) % 2 else 0
    d.ellipse([60 + tr, MY - 4, 68 + tr, MY + 6], outline=1, width=2)


def confused(d, t):
    # squint swaps sides halfway; "?" bobs; wavy mouth slides
    left_sq = t >= LOOP / 2
    if left_sq:
        eye(d, LX, CY + 6, EW, 14, 5)
        eye(d, RX, CY, EW, EH, R)
    else:
        eye(d, LX, CY, EW, EH, R)
        eye(d, RX, CY + 6, EW, 14, 5)
    qx = 2 if left_sq else 104
    qy = -2 + round(2 * math.sin(2 * math.pi * t * 1.5))
    d.text((qx, qy), "?", fill=1, font=font(22))
    ph = 2 * math.pi * t
    pts = []
    for i in range(9):
        x = 54 + 2.5 * i
        pts += [x, MY + 2.5 * math.sin(ph + i * 1.1)]
    d.line(pts, fill=1, width=2)


def sad(d, t):
    droop = round(3 * ease(t / 1.0))                  # eyes sink a little
    eyes(d, dy=droop - 2)
    lid_slant(d, CY - 2 + droop - EH // 2 - 1, 4, 18)
    frown(d, 64, MY + 2, 20, 5)
    if t > 1.0:                                       # a tear falls from the right eye
        p = ((t - 1.0) / 1.6) % 1.0
        ty = CY + 12 + droop + 22 * p
        if ty < H - 2:
            d.ellipse([RX + 10, ty, RX + 14, ty + 5], fill=1)
    d.rectangle([104, 3, 122, 11], outline=1)        # battery icon, blinks
    d.rectangle([122, 5, 124, 9], fill=1)
    if int(t * 2) % 2 == 0:
        d.rectangle([106, 5, 108, 9], fill=1)


FACES = [  # (label, file name, function, time used for the still sheet)
    ("Waking up (power on)", "waking", waking, 3.0),
    ("Sleeping (Focus off)", "sleeping", sleeping, 0.5),
    ("Watching (Focus on, app closed)", "watching", watching, 1.2),
    ("Annoyed (app open 0-10 s)", "annoyed", annoyed, 0.0),
    ("Angry (app open 10-20 s)", "angry", angry, 0.0),
    ("Furious (app open > 20 s)", "furious", furious, 0.05),
    ("Happy (app just closed, 3 s)", "happy", happy, 0.0),
    ("Scared (edge seen)", "scared", scared, 1.0),
    ("Confused (Wi-Fi lost)", "confused", confused, 0.5),
    ("Sad (low battery)", "sad", sad, 1.5),
]

# ---- rendering ---------------------------------------------------------------
ON, OFF, BG, BEZEL = (235, 245, 255), (8, 8, 10), (40, 40, 44), (0, 0, 0)


def frame(fn, t):
    img = Image.new("1", (W, H), 0)
    fn(ImageDraw.Draw(img), t)
    return img


def oled(img, s):
    """Scale a 1-bit frame by s with a thin pixel grid, like a real OLED."""
    big = img.convert("L").resize((W * s, H * s), Image.NEAREST)
    grid = Image.new("L", big.size, 255)
    gd = ImageDraw.Draw(grid)
    for x in range(s - 1, W * s, s):
        gd.line([x, 0, x, H * s], fill=0)
    for y in range(s - 1, H * s, s):
        gd.line([0, y, W * s, y], fill=0)
    mask = ImageChops.multiply(big, grid)
    return Image.composite(Image.new("RGB", big.size, ON), Image.new("RGB", big.size, OFF), mask)


def sheet(images, s, pad, cols=2, label_h=30, label_size=18):
    cw, ch = W * s + 2 * pad, H * s + 2 * pad + label_h
    rows = (len(FACES) + cols - 1) // cols
    out = Image.new("RGB", (cw * cols, ch * rows), BG)
    d = ImageDraw.Draw(out)
    f = font(label_size)
    for i, ((label, *_), img) in enumerate(zip(FACES, images)):
        x0, y0 = (i % cols) * cw + pad, (i // cols) * ch + pad
        d.rectangle([x0 - 5, y0 - 5, x0 + W * s + 4, y0 + H * s + 4], fill=BEZEL)
        out.paste(oled(img, s), (x0, y0))
        d.text((x0, y0 + H * s + 9), label, fill=(220, 220, 220), font=f)
    return out


def to_p(img):
    return img.convert("P", palette=Image.ADAPTIVE, colors=16)


if __name__ == "__main__":
    n = int(FPS * LOOP)
    frames = [to_p(sheet([frame(fn, i / FPS) for *_, fn, _ in FACES], 3, 16, label_size=15))
              for i in range(n)]
    frames[0].save(HERE / "expressions_anim.gif", save_all=True, append_images=frames[1:],
                   duration=int(1000 / FPS), loop=0, optimize=True)
    print("done")
