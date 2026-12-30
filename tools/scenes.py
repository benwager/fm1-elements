# SPDX-License-Identifier: GPL-3.0-only
"""Draw the still parts of each layer's scene. Run from the repository root with python3 tools/scenes.py.

Every scene has two plates, 240 by 240: one behind whatever moves with the music and one in front of it.
Rows count from -20, so the 150 rows that show between HOME's controls are 0 to 149. A plate is drawn in
seven inks and 0 leaves what is under it. Ink 1 of the plate behind is the sky. An ink can run from one tone to another over a range of rows,
and src/light.h does that shading. Water, weather, light and anything else that moves is in src/scenes.h."""

import math
import random
from pathlib import Path

from PIL import Image, ImageDraw

# Seven inks for each plate: TONE, or TOP>LOW@FROM:TO for one that changes down the picture.
INKS = {
  "THUNDER": (
    "1b1c44>f0885c@8:124 9da0cc>e0a08c@84:126 5a5c94>b0767e@84:126 7480b8>7a6a96@92:130 2f3a70>574a78@92:130 0 0",
    "f6f7ff>c3cdea@78:118 5d74ac>39487c@84:132 26336a>1a2350@84:132 8ea2d4>5f74ac@84:124 141b3c>0c1128@110:150 0a0e22 05070f",
  ),
  "EARTH": (
    "e8825a>ffd98e@-20:84 fff6d8 ffe6a4>ffc070@10:82 f7b070>f6bc80@38:92 bd6a4c>e8a070@38:92 a34a32>7c3428@60:112 2b1c26",
    "0 0 0 0 0 0 0",
  ),
  "AIR": (
    "3aa0bc>ffe9c4@-20:112 fffdf0 b4dbe0>f3dcc4@70:118 6fb0bc>dccbb8@70:118 4f97ac>c4c4b4@84:132 2a6f8a>9fb6b0@84:132 1c4a68",
    "2f7f8c>1b566c@100:150 1c5566>123c50@100:150 0f3246>0b2436@90:219 0 0 0 0",
  ),
  "SPACE": (
    "0a1024>5a2c5c@-20:132 0 0 0 0 0 0",
    "ffb878>f4705a@102:140 b04a62>7a3462@104:142 6a3058>40204c@104:142 2a1636>1a1230@118:150 0 0 0",
  ),
  "RAIN": (
    "2f6f8c>b9dcd6@-20:100 fffbe6 6ba6b0>a4cfcc@62:102 4c8c9c>86b9ba@62:102 2f7284>5f9da2@74:104 1d5468>2c6e7c@70:106 0",
    "0c2836 ff7450>c43c40@74:98 ffb48c d8604c 164052 fff6d4 ffc25a",
  ),
  "FIRE": (
    "2b1238>ff7a3c@-20:122 ffe9a6>ff9a48@8:120 ffc062>ff7e3e@8:120 7a2444>f0623c@-10:100 a63a40>e0583c@78:128 6c2440>9c3438@78:128 ffb060>d8583a@78:128",
    "8c3a40>3a1a2c@56:128 5c2434>241222@56:132 35172a>170d1a@56:132 ffa04a>8a2c30@56:112 1a0d1a 0d0710 c85038>54202e@56:122",
  ),
  "SUN": (
    "f2704a>ffc766@-20:130 c8643e>f0a058@84:134 98452f>c87442@84:134 e88a50>f8b460@80:134 0 0 0",
    "8a3c22>5c2a1c@72:132 f0683a>c44428@72:102 32181a>1e1216@20:150 b4562c 1c0f14 ffe49a ff9a4c",
  ),
  "SEA": (
    "e8707a>ffe0a8@-20:84 fff8dc 94a6b4>e0b8a0@48:84 6c8ca4>c49c98@48:84 fffaee 2f5a78>3c7088@50:92 183a58>1f4a68@50:92",
    "e84c40 14283e fff2d0 c8d4d8 ffd36a 0 0",
  ),
  "WIND": (
    "2ab4c4>e6f6dc@-20:122 fffdf0 b8e2d8>e0efd4@84:122 8accc4>c4e4c8@84:122 6cbca0>a8d89c@96:128 43a08c>70bc84@96:132 2b7c78",
    "f6fbf2>cfe4da@40:150 9cc0be>7aa6a8@40:150 123a48 0 0 0 0",
  ),
  "ICE": (
    "050d28>1c4a70@-20:108 fffbe8 0 0 0 0 0",
    "f4ffff>c4ecf4@30:108 a8dcec>78bcd8@30:108 5c9cc4>4480b0@30:108 34689c>2a5888@40:108 1f4674 e4fbff 143258",
  ),
  "MOON": (
    "060a22>2c4a78@-20:118 fffbe2>ffeebc@12:106 ecd8a8>dcbc88@12:106 c8b088>b09670@12:106 0 0 0",
    "4a6c96>5c80a4@80:118 263e68>3c5e88@80:118 14264a>1e3860@90:120 0a1630 060d1e 0 0",
  ),
  "SIGNAL": (
    "3c1a52>ff8a58@-20:122 fff0a8>ff8c5c@10:122 ffcf78>ff7a58@10:122 a04468>e8705c@76:126 74305c>b4505c@76:126 58264e>8c3c54@84:132 ffd98a",
    "1a0e22 120a18 ff5a48 3a1c34 ffcf70 5c2c48 0",
  ),
}
W, H, TOP = 240, 240, 20


def box(x, y, w, h, c):
  if w > 0 and h > 0:
    pen.rectangle((x, y + TOP, x + w - 1, y + TOP + h - 1), fill=c)


def oval(x, y, w, h, c):
  pen.ellipse((x - w, y + TOP - h, x + w, y + TOP + h), fill=c)


def line(pts, c, w=1):
  pen.line([(int(x), int(y) + TOP) for x, y in zip(pts[::2], pts[1::2])], fill=c, width=w)


def poly(pts, c):
  pen.polygon([(int(x), int(y) + TOP) for x, y in pts], fill=c)


class Noise:
  """Smooth one-dimensional noise, one fixed curve for each seed."""

  def __init__(self, seed):
    r = random.Random(seed)
    self.v = [r.uniform(-1, 1) for _ in range(512)]

  def __call__(self, x):
    i = math.floor(x)
    f = x - i
    f = f * f * (3 - 2 * f)
    return self.v[i % 512] * (1 - f) + self.v[(i + 1) % 512] * f


def mountains(summits, base, lit, dark, seed=1, snow=None, rough=1.0):
  """Faceted peaks. summits: (x, y, half width on the left, on the right). Light comes from the left."""
  jag, crest = Noise(seed), Noise(seed + 1)
  owner = {}
  for x in range(W):
    best = None
    for n, (sx, sy, l, r) in enumerate(summits):
      u = (x - sx) / (r if x > sx else l)
      if abs(u) >= 1:
        continue
      y = sy + (base - sy) * (abs(u) ** 0.86) + rough * (jag(x / 5 + n * 31) * 3 + jag(x / 2 + n * 77)) * min(1, abs(u) * 5)
      if best is None or y < best[0]:
        best = (y, n)
    if best:
      owner[x] = best
  for x, (t, n) in owner.items():
    sx, sy, l, r = summits[n]
    for y in range(max(int(t), -TOP), base):
      k = (y - sy) / max(1, base - sy)
      # The spine wanders down from the summit. Spurs break off it on both sides.
      spine = sx + crest(y / 7 + n * 13) * 9 * min(1, k * 3) + k * 10
      spur = crest(y / 5 + n * 57 + (x - sx) / 11) > 0.22 + abs(x - spine) / 90
      c = lit if (x < spine) != (spur and k > 0.12) else dark
      if snow:
        cap = sy + (base - sy) * (0.34 + 0.13 * jag(x / 4 + n * 9) + 0.05 * jag(x / 1.7))
        if y < cap:
          c = snow[0] if c == lit else snow[1]
      px[x, y + TOP] = c


def hills(y, amp, c, seed, scale=46, to=None):
  n = Noise(seed)
  for x in range(W):
    t = int(y - amp * (n(x / scale) + 0.4 * n(x / scale * 2.3 + 9)))
    box(x, t, 1, (to or H - TOP) - t, c)


def pine(x, y, h, c):
  box(x, y - h, 1, h, c)
  for i in range(3, h, 3):
    for side in (-1, 1):
      w = int(i * rng.uniform(0.13, 0.28)) + 1
      v = y - h + i
      poly([(x, v - 5), (x + side * w, v + 2), (x + side * w // 2, v + 1), (x + side * (w + 1), v + 4), (x, v + 2)], c)


def headland(side, y, h, c, reach=86):
  a = 0 if side == 1 else 239
  poly(
    [
      (a, y - h),
      (a + side * reach // 4, y - h + 5),
      (a + side * reach * 2 // 5, y - h // 2),
      (a + side * reach * 2 // 3, y - h // 5),
      (a + side * reach, y),
      (a, y),
    ],
    c,
  )
  for i in range(0, reach * 3 // 5, 5):
    pine(a + side * i, y - int(h * (1 - i / (reach * 0.62)) ** 2), rng.randint(9, 27), c)


def flock(x, y, c):
  for u, v, r in [(0, 0, 5), (13, -7, 4), (22, -4, 3), (8, 6, 2)]:
    line((x + u - r, y + v - 2, x + u - 2, y + v - 2, x + u, y + v, x + u + r, y + v - 3), c)


def reeds(xs, y, h, c, lean=6):
  for x in xs:
    t = rng.randint(h // 2, h)
    line((x, y, x + rng.randint(-lean, lean), y - t), c, 2 if t > h * 2 // 3 else 1)


def back(name):
  if name == "THUNDER":
    mountains([(20, 88, 60, 50), (92, 94, 44, 40), (176, 84, 52, 60), (236, 92, 40, 40)], 128, 2, 3, 3)
    mountains([(-6, 98, 40, 58), (62, 104, 34, 36), (208, 98, 56, 60)], 134, 4, 5, 8)
  if name == "EARTH":
    oval(121, 46, 34, 34, 3)
    oval(121, 46, 29, 29, 2)
    mountains([(24, 52, 60, 52), (92, 62, 40, 34), (186, 46, 56, 60), (240, 60, 40, 30)], 100, 4, 5, 5)
    # Basalt arch silhouetted against the setting sun.
    poly([(99, 72), (105, 61), (107, 46), (114, 40), (130, 42), (134, 49), (137, 67), (126, 67), (127, 53), (121, 49), (115, 52), (113, 70)], 7)
    poly([(107, 46), (114, 40), (130, 42), (112, 46), (108, 59)], 6)
    flock(69, 24, 7)
  if name == "AIR":
    oval(176, 34, 22, 22, 2)
    mountains([(30, 76, 50, 46), (104, 92, 40, 34), (206, 72, 56, 50)], 128, 3, 4, 14)
    mountains([(-4, 96, 40, 40), (72, 98, 36, 44), (150, 104, 36, 40), (238, 90, 44, 40)], 136, 5, 6, 21)
    flock(58, 22, 7)
  if name == "RAIN":
    mountains([(34, 66, 60, 50), (112, 74, 44, 40), (204, 62, 60, 60)], 101, 3, 4, 31)
    hills(94, 5, 5, 12, 30, 101)
    headland(1, 101, 25, 6, 92)
    headland(-1, 101, 21, 6, 84)
  if name == "FIRE":
    oval(120, 62, 64, 64, 3)
    oval(120, 62, 55, 55, 2)
    for x, y, w in [(-8, 12, 74), (182, 24, 70), (22, 34, 48), (176, 44, 40), (0, 52, 52), (200, 60, 50)]:
      box(x, y, w, 2, 4)
      box(x + 9, y + 3, w * 2 // 3, 1, 4)
      box(x - 6, y - 2, w // 2, 1, 4)
    mountains([(14, 84, 50, 50), (66, 102, 30, 34), (176, 104, 32, 30), (228, 80, 54, 40)], 128, 7, 6, 17)
    hills(118, 5, 6, 4, 26, 130)
  if name == "SUN":
    mountains([(16, 90, 50, 60), (90, 100, 50, 44), (170, 92, 60, 50), (240, 86, 46, 40)], 136, 4, 2, 41)
    hills(124, 6, 3, 9, 40, 140)
  if name == "SEA":
    mountains([(96, 66, 40, 34), (126, 72, 30, 26), (204, 60, 46, 50)], 84, 3, 4, 51)
    poly([(0, 60), (26, 64), (32, 61), (48, 62), (56, 70), (66, 74), (78, 84), (0, 84)], 7)
    poly([(0, 60), (26, 64), (32, 61), (48, 62), (52, 66), (22, 70), (0, 76)], 6)
    headland(-1, 84, 21, 7, 66)
    flock(84, 24, 7)
  if name == "WIND":
    mountains([(30, 92, 60, 60), (120, 98, 50, 46), (206, 88, 60, 60)], 128, 3, 4, 61)
    hills(114, 7, 5, 15, 52, 136)
    hills(122, 6, 6, 27, 44, 140)
    flock(150, 20, 7)
  if name == "ICE":
    oval(186, 20, 11, 11, 2)
    oval(191, 17, 10, 10, 0)
  if name == "MOON":
    oval(120, 58, 46, 46, 2)
    for x, y, w, h in [
      (104, 42, 15, 11),
      (128, 36, 9, 6),
      (98, 62, 9, 7),
      (116, 58, 6, 4),
      (134, 54, 12, 8),
      (142, 72, 9, 8),
      (112, 82, 13, 7),
      (128, 88, 7, 4),
      (92, 48, 4, 5),
      (147, 48, 4, 5),
    ]:
      oval(x, y, w, h, 3)
    for x, y, r in [(100, 40, 5), (109, 46, 4), (136, 54, 5), (143, 74, 4), (108, 83, 4), (118, 84, 3), (97, 63, 3), (130, 36, 3), (121, 70, 3), (134, 86, 2)]:
      oval(x, y, r, r - 1, 4)
      oval(x + 1, y + 1, r - 1, max(1, r - 2), 3)
    # Keep the marks inside the disc.
    for y in range(-TOP, 220):
      for x in range(W):
        if (x - 120) ** 2 + (y - 58) ** 2 > 46.4**2:
          px[x, y + TOP] = 0
  if name == "SIGNAL":
    oval(120, 66, 54, 54, 2)
    mountains([(30, 82, 50, 50), (206, 78, 60, 50)], 126, 4, 5, 71)
    x = -2
    while x < W:
      w, h = rng.choice([7, 9, 11, 13]), int(rng.randint(8, 24) + 16 * math.exp(-(((x - 122) / 46) ** 2)))
      box(x, 138 - h, w, h, 6)
      if h > 20:
        box(x + w // 2, 131 - h, 1, 8, 6)
      if h > 26:
        box(x + 2, 135 - h, w - 4, 3, 6)
      for v in range(141 - h, 136, 3):
        for u in range(x + 1, x + w - 1, 2):
          if rng.random() < 0.3:
            box(u, v, 1, 1, 7)
      x += w + rng.choice([0, 1, 1, 3])


def front(name):
  if name == "THUNDER":
    mountains([(122, 78, 74, 62), (66, 110, 36, 30), (176, 104, 34, 44)], 138, 2, 3, 88, (1, 4))
    headland(1, 139, 26, 5)
    headland(-1, 139, 30, 5)
    box(0, 137, W, 2, 5)
    n = Noise(5)
    for x in range(W):  # the near shore, dark, with the tallest trees
      t = int(214 - 26 * abs((x - 120) / 120) ** 2.2 - 3 * n(x / 9))
      box(x, t, 1, 220 - t, 7)
    for x, h in [(3, 74), (16, 52), (29, 60), (44, 34), (60, 25), (184, 26), (199, 40), (212, 66), (225, 48), (237, 82)]:
      pine(x, 212 - int(26 * abs((x - 120) / 120) ** 2.2) + 4, h, 7)
  if name == "AIR":
    # Crags stand out of the cloud. The cloud in front of them is drawn live.
    for side in (0, 1):
      n = Noise(33 + side)
      for x in range(82):
        t = int(112 + 26 * side * 0 + (x / 9) ** 2 * 1.1 + 5 * n(x / 6) + 3 * n(x / 2.5))
        u = 239 - x if side else x
        if t < 200:
          box(u, t, 1, 200 - t, 1 if n(x / 5 + 40) > 0.1 else 2)
      for x, h in [(2, 40), (11, 30), (19, 38), (28, 24), (37, 28), (46, 17), (56, 14)]:
        pine(239 - x if side else x, int(118 + (x / 9) ** 2 * 1.1), h, 3)
  if name == "SPACE":
    mountains([(24, 108, 60, 44), (84, 122, 30, 30), (160, 116, 40, 44), (222, 100, 50, 40)], 142, 1, 2, 23)
    mountains([(-8, 122, 40, 44), (56, 128, 24, 30), (120, 132, 34, 34), (192, 124, 34, 40), (246, 122, 40, 30)], 146, 2, 3, 37)
    box(0, 143, W, 3, 4)
  if name == "RAIN":
    poly([(82, 110), (99, 115), (146, 115), (158, 108), (146, 123), (98, 123)], 1)
    line((86, 112, 99, 117, 146, 117, 155, 111), 4)
    oval(120, 101, 4, 5, 1)
    oval(120, 110, 6, 7, 1)
    line((122, 108, 147, 129), 1, 2)
    line((142, 124, 151, 131), 1, 4)
    line((113, 110, 119, 74), 1, 2)
    pen.pieslice((92, 74 + TOP, 146, 118 + TOP), 180, 360, fill=2)
    pen.pieslice((104, 74 + TOP, 126, 118 + TOP), 180, 360, fill=3)
    pen.pieslice((109, 74 + TOP, 121, 118 + TOP), 180, 360, fill=2)
    for x in range(92, 146, 9):
      poly([(x, 97), (x + 9, 97), (x + 4, 93)], 0)
      line((119, 75, (119 + x) // 2, 80, x, 95), 4)
    # Lily pads and lotus, larger as they come closer.
    for x, y, r in [(28, 140, 13), (201, 134, 11), (178, 151, 17), (58, 163, 20), (222, 172, 26), (126, 186, 24), (22, 196, 32), (190, 209, 38)]:
      oval(x, y, r, r // 4 + 1, 5)
      poly([(x, y), (x + r + 2, y - 2), (x + r + 2, y + 3)], 0)
      if r in (13, 20, 26, 32):
        q = r / 5 + 1
        for u, tall in [(-2, 2.0), (2, 2.0), (-1, 3.1), (1, 3.1), (0, 3.7)]:
          tip = (x + u * q * 1.35, y - 2 - q * tall)
          poly(
            [
              (x + u * q * 0.4 - 1, y - 1),
              (x + u * q * 1.2 - q * 0.75, y - 2 - q * tall * 0.55),
              tip,
              (x + u * q * 1.2 + q * 0.75, y - 2 - q * tall * 0.55),
              (x + u * q * 0.4 + 1, y - 1),
            ],
            6 if u % 2 == 0 else 3,
          )
          line((x + u * q * 0.4, y - 2, *tip), 3 if u % 2 == 0 else 4)
        oval(x, y - 2, int(q * 0.8), 1, 7)
    reeds([*range(-4, 40, 6), *range(203, 246, 6)], 150, 48, 1)
    reeds([*range(-4, 30, 5), *range(214, 246, 5)], 222, 74, 1, 9)
  if name == "FIRE":
    # The cone: long ribs of rock run down from the rim.
    n, m = Noise(3), Noise(4)
    for y in range(56, 134):
      k = (y - 56) / 78
      half = 19 + 12 * k + 92 * k**1.75
      l, r = 120 - half + 3 * n(y / 5), 120 + half + 3 * m(y / 5)
      for x in range(int(l), int(r) + 1):
        if not 0 <= x < W or y > 125 + 5 * n(x / 6) + 3 * m(x / 2.5):  # a ragged foot in the lava
          continue
        u = (x - 120) / half
        v = n(u * 9 + 50 + 0.25 * m(y / 9)) + 0.55 * m(u * 23 + 90 + 0.5 * n(y / 6))
        c = 2 if v > 0.05 else 3
        if u < -0.15 and v > 0.42:
          c = 1
        if v > 0.8 or (y < 72 and v > 0.5):
          c = 7
        if x - l < 2 and k < 0.8:
          c = 4
        px[x, y + TOP] = c
    oval(120, 57, 19, 3, 4)
    for side in (0, 1):  # rock on both sides of the lava field
      e = Noise(60 + side)
      for y in range(118, 220):
        k = max(0, y - 126) / 94
        w = int(46 - 44 * k + 26 * k * k + 9 * e(y / 8) + 4 * e(y / 3))
        box(240 - w if side else 0, y, w, 1, 5)
        if k > 0.45:
          w = int(w * (k - 0.45) * 1.7)
          box(240 - w if side else 0, y, w, 1, 6)
    for side, x, y, h in [
      (1, 8, 146, 34),
      (1, 27, 139, 20),
      (-1, 6, 142, 30),
      (-1, 31, 138, 17),
      (1, 7, 220, 62),
      (-1, 5, 220, 74),
      (-1, 23, 220, 40),
      (1, 26, 220, 30),
    ]:
      u = x if side == 1 else 239 - x
      w = h // 4
      poly([(u - w, y), (u - w // 2, y - h * 2 // 3), (u, y - h), (u + w // 3, y - h * 3 // 5), (u + w, y)], 5 if y < 200 else 6)
  if name == "SUN":
    for x in range(W):
      t = int(136 - 3 * math.sin(x * 0.026))
      top = min(t, 132 + max(0, abs(x - 114) - 40) // 5)  # a low rise carries the cabin
      box(x, top, 1, t + 5 - top, 3)
    box(81, 100, 66, 32, 5)
    for y in range(102, 131, 4):
      box(82, y, 34, 3, 1)
      box(117, y, 29, 3, 3)
    poly([(68, 105), (98, 73), (132, 73), (157, 105)], 5)
    poly([(98, 76), (131, 76), (152, 101), (122, 101)], 2)
    for i in range(5):
      line((102 + i * 6, 77, 122 + i * 6, 99), 1)
    line((98, 74, 132, 74), 7)
    line((98, 74, 70, 104), 7)
    poly([(78, 104), (97, 82), (115, 104)], 1)
    oval(97, 96, 5, 5, 5)
    oval(97, 96, 3, 3, 6)
    box(86, 66, 8, 19, 5)
    box(84, 65, 12, 3, 5)
    box(77, 130, 74, 4, 5)
    for x, h in [(6, 117), (27, 86), (46, 61), (62, 46), (181, 50), (196, 87), (221, 112), (239, 85)]:
      pine(x, 141, h, 3)
  if name == "SEA":
    # The lighthouse on its headland.
    poly([(30, 63), (34, 32), (40, 32), (45, 63)], 3)
    poly([(39, 32), (40, 32), (45, 63), (41, 63)], 4)
    for y in (38, 50):
      poly([(33 - (y - 38) // 9, y), (41 + (y - 38) // 9, y), (42 + (y - 38) // 9, y + 6), (32 - (y - 38) // 9, y + 6)], 1)
    box(31, 30, 12, 3, 2)
    box(33, 23, 8, 7, 2)
    box(34, 24, 6, 5, 5)
    poly([(30, 23), (37, 16), (44, 23)], 1)
  if name == "WIND":
    for x, y, q in [(196, 80, 24), (42, 86, 20), (228, 96, 13), (120, 54, 44)]:
      poly([(x - q // 11, y), (x + q // 11, y), (x + q // 6, y + 2 * q + 10), (x - q // 6, y + 2 * q + 10)], 2)
      poly([(x - q // 11, y), (x, y), (x, y + 2 * q + 10), (x - q // 6, y + 2 * q + 10)], 1)
  if name == "ICE":
    # Irregular crests. The high points coincide with the bell glints.
    for crest in [
      [(-12, 96), (12, 76), (22, 80), (28, 66), (48, 74), (57, 90), (82, 105)],
      [(140, 106), (176, 84), (187, 85), (210, 62), (219, 68), (227, 91), (243, 87), (262, 106)],
      [(58, 105), (76, 78), (88, 76), (96, 60), (103, 53), (112, 32), (130, 50), (140, 51), (148, 74), (161, 82), (185, 106)],
    ]:
      for (a, v), (b, t) in zip(crest, crest[1:]):
        u = a + (a - 112) // 9
        z = b + (b - 112) // 9
        poly([(a, v), (b, t), (z, 106), (u, 106)], 2 if t < v else 3)
        poly([(a, v), (b, t), (u, 106)], 1 if t < v else 4)
        poly([(b, t), ((a + b) // 2, (v + t) // 2 + 5), (z, 106)], 2 if t < v else 5)
        m = (a + b) // 2
        poly([(m, (v + t) // 2 + 6), (m + 7, (v + t) // 2 + 18), (m + 2, 106), (m - 3, 106)], 4 if t < v else 3)
    # Floes, with a lit deck, a wet edge and the ice you can see under the water.
    for x, y, w in [(8, 121, 44), (176, 126, 52), (96, 137, 40), (-20, 150, 92), (152, 158, 78), (58, 178, 66), (168, 194, 100), (-24, 206, 104)]:
      h = 2 + w // 20
      poly([(x + 6, y + h), (x + w - 5, y + h), (x + w * 3 // 4, y + h * 2 + 2), (x + w // 3, y + h * 2 + 1)], 7)
      poly([(x, y), (x + w, y - 1), (x + w - 3, y + h), (x + 4, y + h + 1)], 4)
      deck = [
        (x, y),
        (x + w // 6, y - h),
        (x + w * 2 // 5, y - h - 1),
        (x + w * 3 // 5, y - h - 2),
        (x + w * 5 // 6, y - h),
        (x + w, y - 1),
        (x + w * 4 // 5, y + h // 2),
        (x + w // 3, y + 1),
      ]
      poly(deck, 6)
      poly([deck[4], deck[5], deck[6], deck[7], (x + w * 3 // 5, y - 1)], 2)
  if name == "MOON":
    mountains([(36, 88, 60, 50), (110, 102, 40, 36), (206, 86, 60, 60)], 118, 1, 2, 92)
    hills(112, 4, 3, 19, 24, 118)
    headland(1, 122, 26, 4, 78)
    headland(-1, 124, 24, 4, 74)
    n = Noise(8)
    for x in range(W):
      t = int(216 - 34 * abs((x - 120) / 120) ** 2.5 - 3 * n(x / 8))
      box(x, t, 1, 220 - t, 5)
    for x, h in [(5, 148), (24, 108), (41, 74), (56, 44), (188, 50), (202, 82), (218, 118), (236, 152)]:
      pine(x, 216 - int(34 * abs((x - 120) / 120) ** 2.5) + 5, h, 5)
    reeds([*range(62, 90, 5), *range(156, 186, 5)], 220, 34, 5, 4)
  if name == "SIGNAL":
    for x, y in [(70, 56), (170, 74)]:
      for u in (-1, 1):
        line((x, y + 13, x + u * 41, 140), 4)
        line((x, y + 31, x + u * 22, 140), 4)
      h = 138 - y
      line((x - 9, 138, x, y, x + 9, 138), 1, 3)
      for n in range(1, 8):
        dy, w = n * h // 8, 1 + n
        line((x - w, y + dy, x + w, y + dy, x - w - 1, y + dy + h // 8), 1, 2)
      oval(x, y, 4, 4, 1)
    box(0, 137, W, 4, 1)
    for x in range(4, W, 14):
      box(x, 133, 1, 4, 1)
      box(x - 1, 132, 3, 1, 5)
    # Rooftops this side of the river.
    x = -4
    while x < W:
      w = rng.choice([17, 23, 29, 34])
      e = abs(x + w / 2 - 120) / 120
      t = int(210 - 34 * e**1.6 - rng.randint(0, 12))
      box(x, t, w, 220 - t, 2)
      box(x - 1, t, w + 2, 2, 4)
      if w > 20:
        box(x + 4, t - 7, 7, 7, 2)
        poly([(x + 3, t - 7), (x + 7, t - 11), (x + 11, t - 7)], 2)
      else:
        box(x + 8, t - 16, 1, 16, 2)
        box(x + 4, t - 13, 9, 1, 2)
        box(x + 6, t - 9, 5, 1, 2)
      for v in range(t + 6, 218, 8):
        for u in range(x + 4, x + w - 4, 7):
          if rng.random() < 0.42:
            box(u, v, 3, 4, 5)
            box(u, v + 3, 3, 1, 3 if rng.random() < 0.2 else 6)
      x += w + 1


def ink(spec):
  tones, _, rows = spec.partition("@")
  top, _, low = tones.partition(">")
  a, b = (int(n) + TOP for n in (rows or f"{-TOP}:{H - TOP}").split(":"))
  rgb = ["RGB(%d,%d,%d)" % tuple(bytes.fromhex(t.rjust(6, "0"))) for t in (top, low or top)]
  return "{%s,%s,%d,%d}" % (*rgb, a, b)


out = ["// SPDX-License-Identifier: GPL-3.0-only", "// Generated with tools/scenes.py. Runs of 32 or more pixels have a second length byte."]
offsets, data = [0], []
for i, name in enumerate(INKS):
  for plate in (back, front):
    rng = random.Random(i + 45)
    im = Image.new("L", (W, H))
    pen, px = ImageDraw.Draw(im), im.load()
    plate(name)
    flat, n = im.tobytes(), 0
    while n < W * H:
      c, e = flat[n], n
      if not n % W and not any(flat[n : n + W]):  # blank rows: lengths over 240 count them
        k = 1
        while k < 15 and n + k * W < W * H and not any(flat[n + k * W : n + k * W + W]):
          k += 1
        data += [31, 240 + k]
        n += k * W
        continue
      while e < W * H and flat[e] == c and (e % W or e == n):
        e += 1
      while e - n:
        k = min(255, e - n)
        data.append(32 * c + min(31, k - 1))
        if k >= 32:
          data.append(k)
        n += k
    offsets.append(len(data))
    print(f"{name:8} {plate.__name__:6} {offsets[-1] - offsets[-2]:5} bytes")
out.append("static const uint16_t plateAt[]={" + ",".join(map(str, offsets)) + "};")
out.append("static const Ink inks[][8]={")
for pair in INKS.values():
  for specs in pair:
    seven = specs.split()
    assert len(seven) == 7
    row = [ink(s) for s in ["0"] + seven]
    out.append("{" + ",".join(row) + "},")
out.append("};\nstatic const uint8_t plates[]={")
for i in range(0, len(data), 32):
  out.append(",".join(map(str, data[i : i + 32])) + ",")
out.append("};")
Path("src/plates.h").write_text("\n".join(out) + "\n")
print(len(data), "bytes of artwork")
