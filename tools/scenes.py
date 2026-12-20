# SPDX-License-Identifier: GPL-3.0-only
"""Draw the still parts of each layer's scene. Run from the repository root with python3 tools/scenes.py.

Each scene has a 240 by 150 centre and 90 extra rows for HOME in eight inks. The firmware paints the back plate,
then whatever moves with the music, then the front plate over it.
Colour 0 is see-through in the front plate."""

import math
from pathlib import Path
import random
from PIL import Image, ImageDraw

# Sky, paper, warm light, accent, distance, midground, shade, ink.
palettes = {
  "THUNDER": "95b7c1 fff8d8 ffe07b dc7960 6788a0 374f70 1b304a 0a1626",
  "EARTH": "f3b765 fff3cf ffdc86 e2552f b5713f 85492f 4d2f2b 1d1a1e",
  "AIR": "7ccac8 fff9de ffb83b ed4529 68a9a0 337781 18465a 102937",
  "SPACE": "f68c70 fff5cf f8bb55 f05c36 bd574a 7b4140 343846 151f2c",
  "RAIN": "7cc5cf fdf5d6 ffd779 f2684a 5aa5b5 33788c 1f5166 122a38",
  "FIRE": "f0603a fff0c4 ffc145 ffe07a b93a35 7d2a35 471f30 1b1420",
  "SUN": "ffa94d fff4ca ffd766 ef5a2c d98545 a3552f 4d4434 1c2226",
  "SEA": "f9c795 fff6dc ffe29a ee6345 4ea7b0 2a7c90 1c5470 112b40",
  "WIND": "73ded0 fff8dd ffd14e fa7341 44b2a1 257e7d 20535d 132d38",
  "ICE": "17324a f7fcf2 ffd98a 6fe0b4 a7dbe4 62abc4 2f6c8c 0d2031",
  "MOON": "15354b fff7ce f7d084 ec7d6c 6babb2 306278 143147 071626",
  "SIGNAL": "ffa052 fff2b8 ffd366 f65231 ca653d 843d39 443536 19252b",
}
W, H = 240, 150


def box(x, y, w, h, c):
  pen.rectangle((x, y, x + w - 1, y + h - 1), fill=c)


def oval(x, y, w, h, c):
  pen.ellipse((x - w, y - h, x + w, y + h), fill=c)


def line(pts, c, w=1):
  pen.line(pts, fill=c, width=w)


def poly(pts, c):
  pen.polygon(pts, fill=c)


def ridge(y, amp, c):
  for x in range(W):
    h = int(amp * (math.sin(x * 0.042 + c) + 0.29 * math.sin(x * 0.132) + 0.13 * math.cos(x * 0.256 + c)))
    box(x, y + h, 1, H - y + amp * 2, c)


def shine(x, y, r, c=1):
  line((x - r, y, x + r, y), c)
  line((x, y - r, x, y + r), c)
  if r >= 4:
    box(x - 1, y - 1, 3, 3, c)


def mast(x, y, h):
  line((x - 9, y, x, y - h, x + 9, y), 7, 3)
  for n in range(1, 8):
    dy = n * h // 8
    w = 1 + n
    line((x - w, y - h + dy, x + w, y - h + dy, x - w - 1, y - h + dy + h // 8), 7, 2)
  oval(x, y - h, 4, 4, 7)
  oval(x, y - h, 2, 2, 1)


def night(n):
  for i in range(n):
    x, y = rng.randrange(W), rng.randrange(120)
    if i % 9:
      box(x, y, 1, 1, 1)
    else:
      shine(x, y, rng.randint(2, 4))


# Cut-paper landscapes. All detail is baked into horizontal runs at build time.
def pine(x, y, h, c=7):
  box(x, y - h, 1, h, c)
  for i in range(3, h, 3):
    for side in (-1, 1):
      w = int(i * rng.uniform(0.13, 0.28)) + 1
      v = y - h + i
      poly([(x, v - 5), (x + side * w, v + 2), (x + side * w // 2, v + 1), (x + side * (w + 1), v + 4), (x, v + 2)], c)


def grove(a, b, y, h, c):
  for x in range(a, b, 5):
    pine(x, y, rng.randint(h // 3, h), c)


def peaks(y, h, c, s):
  x = -40
  while x < 240:
    w = rng.randint(25, 57)
    a = x + w
    v = y - rng.randint(h // 3, h)
    poly([(x, y), (a - 10, v + 6), (a - 6, v + 7), (a, v), (a + w, y)], c)
    poly([(a, v), (a - 6, v + 7), (a - 10, v + 6), (x, y), (a - 12, v + 12), (a - 16, v + 18), (a - 4, v + 7), (a - 4, v + 11)], s)
    x += w + 9
  box(0, y, W, H - y, c)


def vapor(x, y, w, h, c):
  for i in range(11):
    u = i * w // 10
    r = int(h * (1 - abs(i - 5) / 6) * rng.uniform(0.4, 1.2)) + 1
    oval(x + u, y - r // 2, r + 3, r, c)
  box(x - 6, y, w + 14, h, c)
  box(x - 15, y, w + 31, 2, c)
  for i in range(4):
    box(x + rng.randrange(w) - 12, y + h + i * 3, rng.randrange(9, 35), 1, c)


def cloud(x, y, w, h, c):
  vapor(x, y, w, h, c)
  box(x - 12, y + 2, w + 29, h + 2, 0)


def flock(x, y, c=7):
  for u, v, r in [(0, 0, 5), (13, -7, 4), (22, -4, 3), (8, 6, 2)]:
    line((x + u - r, y + v - 2, x + u - 2, y + v - 2, x + u, y + v, x + u + r, y + v - 3), c)


def lake(y, c, x):
  box(0, y, W, H - y, c)
  for i in range(110):
    u, v = rng.randrange(W), rng.randrange(y, H)
    box(u, v, rng.randrange(2, 18), 1, 1 if abs(u - x) < rng.randrange(6, 24) else rng.choice([c - 1, 6, 7]))


def headland(side, y, h, c):
  a = 0 if side == 1 else 239
  poly([(a, y - h), (a + side * 22, y - h + 5), (a + side * 32, y - 15), (a + side * 55, y - 7), (a + side * 86, y), (a, y)], c)
  for i in range(0, 51, 4):
    pine(a + side * i, y - int(h * (1 - i / 52) ** 2), rng.randint(7, 25), c)


def back(name):
  if name == "THUNDER":
    box(0, 70, W, 80, 3)
    for x in range(-10, 260, 17):
      oval(x, 38, rng.randint(19, 38), rng.randint(14, 32), 4)
    for i in range(18):
      box(rng.randrange(W), rng.randint(59, 76), rng.randint(7, 48), 1, 4)
    peaks(120, 46, 5, 0)
  if name == "EARTH":
    oval(121, 46, 36, 36, 2)
    oval(121, 46, 29, 29, 1)
    for x, y, w in [(-5, 25, 103), (143, 36, 111), (54, 42, 45), (160, 19, 84)]:
      box(x, y, w, 2, 2)
      box(x + 15, y + 5, w // 2, 1, 1)
    peaks(84, 45, 4, 2)
    peaks(98, 41, 5, 3)
    # Basalt arch silhouetted against the setting sun.
    poly([(99, 72), (105, 61), (107, 46), (114, 40), (130, 42), (134, 49), (137, 67), (126, 67), (127, 53), (121, 49), (115, 52), (113, 70)], 7)
    poly([(107, 46), (114, 40), (130, 42), (112, 46), (108, 59)], 3)
    flock(69, 24, 6)
  if name == "AIR":
    oval(165, 32, 23, 23, 1)
    for x, y, w, h in [(-12, 38, 78, 22), (182, 56, 70, 23), (42, 71, 65, 9), (129, 94, 105, 14)]:
      cloud(x, y, w, h, 1)
    peaks(125, 40, 4, 1)
    peaks(142, 32, 5, 4)
    flock(65, 19, 6)
  if name == "SPACE":
    box(0, 0, W, H, 7)
    for i in range(220):
      x = rng.randrange(W)
      y = int(105 - x * 0.47 + rng.gauss(0, 13))
      box(x, y, rng.choice([1, 1, 2]), 1, rng.choice([6, 5, 4]))
    night(90)
    for r, c in [(45, 1), (43, 2), (40, 0)]:
      oval(120, 66, r, r, c)
    for y in range(-40, 41):
      w = int(math.sqrt(1600 - y * y))
      for u in range(-w, w + 1):
        t = int(y + 0.15 * u - 0.003 * u * u)
        c = 5 if u > w * 0.7 - y * 0.35 + 6 else 4 if t > 17 else 3 if t > -8 else 0
        if t % 17 in (1, 3, 4):
          c = 2 if c != 5 else 4
        box(120 + u, 66 + y, 1, 1, c)
    for x in range(36, 205):
      y = int(66 - 0.42 * (x - 120) + 15 * math.sqrt(1 - ((x - 120) / 84) ** 2))
      for d, c in enumerate([7, 3, 2, 2, 1, 7, 0, 1, 7]):
        box(x, y + d, 1, 1, c)
    oval(206, 22, 10, 10, 0)
    oval(209, 24, 8, 8, 5)
    oval(36, 34, 5, 5, 2)
    peaks(144, 36, 5, 3)
    peaks(149, 26, 6, 4)
  if name == "RAIN":
    oval(153, 45, 30, 30, 1)
    for x, y, w in [(-8, 37, 96), (91, 51, 75), (172, 29, 92)]:
      cloud(x, y, w, 8, 4)
    peaks(91, 34, 4, 0)
    peaks(100, 27, 5, 4)
    lake(100, 5, 148)
    headland(1, 105, 30, 6)
    headland(-1, 103, 23, 6)
  if name == "FIRE":
    oval(120, 66, 61, 61, 2)
    oval(120, 66, 53, 53, 3)
    for x, y, w in [(0, 21, 79), (177, 34, 80), (38, 41, 57), (150, 47, 63)]:
      box(x, y, w, 2, 4)
      box(x + 10, y + 5, w // 2, 1, 4)
  if name == "SEA":
    oval(158, 45, 34, 34, 2)
    oval(158, 45, 29, 29, 1)
    for x, y, w in [(1, 29, 66), (175, 21, 65), (36, 58, 61)]:
      cloud(x, y, w, 9, 1)
    flock(77, 24)
    peaks(82, 30, 4, 2)
    lake(82, 4, 158)
    headland(-1, 88, 23, 6)
    poly([(30, 78), (34, 42), (40, 42), (45, 78)], 1)
    box(32, 51, 10, 6, 3)
    box(31, 40, 12, 4, 7)
    box(33, 34, 8, 6, 7)
    box(35, 35, 4, 4, 2)
    poly([(29, 34), (37, 28), (45, 34)], 3)
    poly([(0, 62), (28, 67), (32, 64), (48, 65), (55, 76), (78, 88), (0, 92)], 6)
  if name == "WIND":
    for x, y, w, h in [(-12, 30, 99, 16), (151, 40, 109, 23), (33, 68, 76, 11), (90, 86, 99, 7)]:
      cloud(x, y, w, h, 1)
    flock(152, 17, 6)
    peaks(116, 28, 4, 1)
    for y, c in [(116, 5), (122, 2), (130, 4), (138, 6)]:
      for x in range(W):
        v = int(y + 9 * math.sin(x * 0.027 + y * 0.21))
        box(x, v, 1, 160 - v, c)
    for x, y, q in [(196, 80, 24), (42, 86, 20), (228, 96, 13), (120, 54, 44)]:
      poly([(x - 2, y), (x + 2, y), (x + q // 6, y + 2 * q + 10), (x - q // 6, y + 2 * q + 10)], 6)
      poly([(x - 1, y), (x, y), (x, y + 2 * q + 10), (x - q // 7, y + 2 * q + 10)], 1)
  if name == "MOON":
    night(110)
  if name == "SIGNAL":
    oval(120, 68, 57, 57, 2)
    oval(120, 68, 48, 48, 1)
    for i in range(9):
      box(44, 55 + i * 6, 152, 1 + i // 3, 0)
    peaks(108, 43, 4, 2)
    for x in range(0, 240, 10):
      h = rng.randint(5, 24)
      box(x, 123 - h, 6, h, 5)
      if x % 4:
        box(x + 2, 119 - h, 1, 5, 5)
      for y in range(125 - h, 121, 4):
        box(x + 1, y, 3, 1, rng.choice([6, 2, 4]))
    lake(123, 6, 120)


def front(name):
  if name == "THUNDER":
    for x in range(-10, 260, 20):
      oval(x, 16, 30, rng.randint(21, 37), 5)
    for i in range(2):
      for x in range(-10, 260, 19):
        r = rng.randint(14, 32)
        oval(x, 16 - i * 14, r, r * 2 // 3, 6 if i == 0 else 7)
    poly([(0, 141), (63, 113), (79, 117), (118, 81), (132, 100), (142, 96), (207, 136), (240, 128), (240, 150), (0, 150)], 6)
    poly([(118, 81), (79, 117), (102, 104), (97, 114), (115, 96), (110, 108), (120, 91), (126, 96)], 1)
    poly([(118, 81), (128, 111), (122, 102), (134, 124), (129, 104), (142, 96), (132, 100)], 5)
    poly([(142, 96), (161, 109), (147, 105), (155, 118)], 4)
    headland(1, 144, 31, 7)
    headland(-1, 146, 34, 7)
    ridge(145, 6, 7)
  if name == "RAIN":
    poly([(85, 109), (100, 114), (145, 114), (155, 108), (143, 121), (99, 121)], 7)
    box(99, 116, 43, 1, 3)
    oval(121, 101, 4, 5, 7)
    oval(121, 110, 6, 7, 7)
    line((123, 108, 147, 129), 7, 2)
    line((142, 124, 151, 131), 7, 4)
    line((114, 110, 120, 75), 7, 2)
    pen.pieslice((94, 76, 144, 118), 180, 360, fill=3)
    for x in (94, 104, 114, 124, 134):
      poly([(x, 97), (x + 10, 97), (x + 5, 94)], 5)
      line((119, 77, (119 + x) // 2, 81, x, 96), 2)
    for x in (0, 239):
      for i in range(31):
        u = x + rng.randint(-40, 40)
        line((u, 151, u + rng.randint(-14, 14), rng.randrange(115, 150)), 7, 2)
    for x, y in [(46, 132), (66, 141), (185, 128), (171, 144), (29, 146), (206, 141)]:
      oval(x, y, 13, 3, 6)
      box(x - 8, y - 2, 11, 1, 4)
      if x % 2:
        oval(x, y - 4, 4, 2, 1)
  if name == "FIRE":
    peaks(120, 51, 4, 3)
    peaks(143, 44, 6, 5)
    poly([(0, 150), (55, 105), (84, 83), (102, 56), (139, 56), (164, 91), (240, 150)], 7)
    for i in range(24):
      x = rng.randint(101, 138)
      u = 120 + (x - 120) * 4
      poly([(x, 58), (u, rng.randint(119, 153)), ((x + u) // 2, 96)], rng.choice([4, 5, 6]))
    oval(120, 57, 20, 4, 3)
    for x, d in [(106, -1), (119, 0), (134, 1)]:
      y = 58
      for i in range(9):
        u = x + d * rng.randint(1, 9) + rng.randint(-5, 5)
        line((x, y, u, y + 10), 4, 7)
        line((x, y, u, y + 10), 3, 3 if not d else 1)
        x, y = u, y + 10
    ridge(145, 7, 7)
  if name == "SUN":
    peaks(122, 46, 4, 2)
    peaks(132, 38, 5, 3)
    grove(0, 83, 141, 56, 6)
    grove(152, 240, 141, 66, 6)
    ridge(137, 6, 7)
    box(81, 100, 66, 32, 6)
    for y in range(104, 131, 4):
      box(82, y, 35, 2, 5)
    poly([(68, 105), (98, 73), (132, 73), (157, 105)], 7)
    poly([(98, 76), (131, 76), (152, 101), (122, 101)], 3)
    for i in range(5):
      line((102 + i * 6, 77, 122 + i * 6, 99), 5)
    poly([(78, 104), (97, 82), (115, 104)], 5)
    oval(97, 96, 5, 5, 7)
    oval(97, 96, 3, 3, 2)
    box(86, 68, 8, 17, 7)
    box(84, 67, 12, 3, 7)
    box(77, 130, 74, 3, 7)
    poly([(118, 133), (134, 133), (116, 139), (151, 148), (128, 150), (103, 140)], 2)
    for x, h in [(6, 117), (27, 86), (46, 61), (62, 46), (181, 50), (196, 87), (221, 112), (239, 85)]:
      pine(x, 145, h)
  if name == "AIR":
    for x in range(0, 240, 9):
      y = int(128 + 10 * math.sin(x * 0.044))
      box(x, y, 9, 24, 6)
      poly([(x - 2, y), (x + 4, y - 5), (x + 10, y)], 3)
      box(x + 3, y + 3, 2, 3, 2)
    ridge(142, 6, 7)
    grove(0, 56, 150, 51, 7)
    grove(187, 240, 150, 44, 7)
  if name == "WIND":
    ridge(145, 6, 7)
    for i in range(100):
      x = rng.randrange(W)
      y = rng.randrange(131, 151)
      line((x, 150, x + 6, y), 7)
      oval(x + 6, y, 2, 1, rng.choice([2, 3, 1]))
  if name == "ICE":
    night(58)
    oval(178, 24, 12, 12, 1)
    oval(183, 20, 11, 11, 0)
    lake(104, 6, 112)
    # Irregular crests. The high points coincide with the bell glints.
    for crest in [
      [(-12, 96), (12, 76), (22, 80), (28, 66), (48, 74), (57, 90), (82, 105)],
      [(140, 106), (176, 84), (187, 85), (210, 62), (219, 68), (227, 91), (243, 87)],
      [(58, 105), (76, 78), (88, 76), (96, 60), (103, 53), (112, 32), (130, 50), (140, 51), (148, 74), (161, 82), (185, 106)],
    ]:
      for (a, v), (b, t) in zip(crest, crest[1:]):
        u = a + (a - 112) // 9
        z = b + (b - 112) // 9
        poly([(a, v), (b, t), (z, 106), (u, 106)], 4 if t < v else 6)
        poly([(a, v), (b, t), (u, 106)], 1 if t < v else 5)
        poly([(b, t), ((a + b) // 2, (v + t) // 2 + 5), (z, 106)], 4 if t < v else 6)
        poly([(u, 107), (z, 107), (a, 107 + (106 - v) // 3)], 5)
    for i in range(64):
      box(rng.randrange(W), rng.randint(107, 149), rng.randint(3, 23), 1, rng.choice([4, 6, 7]))
    for x, y, w in [(0, 132, 81), (154, 139, 92), (87, 124, 32)]:
      poly([(x, y), (x + w, y), (x + w - 7, y + 6), (x + 9, y + 6)], 5)
      poly([(x, y), (x + w // 2, y - 4), (x + w, y), (x + 11, y + 2)], 1)
  if name == "MOON":
    oval(120, 58, 47, 47, 2)
    oval(120, 58, 45, 45, 1)
    for i in range(47):
      x, y = rng.randint(85, 155), rng.randint(23, 93)
      if (x - 120) ** 2 + (y - 58) ** 2 < 1400:
        oval(x, y, rng.randint(1, 7), rng.randint(1, 4), 2)
    peaks(116, 34, 5, 4)
    lake(116, 6, 120)
    headland(1, 126, 33, 7)
    headland(-1, 132, 29, 7)
    for x, h in [(4, 140), (26, 111), (44, 81), (197, 72), (215, 110), (236, 143)]:
      pine(x, 143, h)
    ridge(149, 6, 7)
  if name == "SIGNAL":
    for x, y in [(70, 56), (170, 74)]:
      for u in (-1, 1):
        line((x, y + 13, x + u * 41, 140), 6)
        line((x, y + 31, x + u * 22, 140), 6)
      mast(x, 138, 138 - y)
    headland(1, 146, 16, 7)
    headland(-1, 146, 16, 7)
    ridge(146, 6, 7)


# Extra rows above and below the normal view, stored consecutively.
# Match the HOME header so hiding the controls reveals the margins in place.
HOME_TOP = 20


def square(name):
  t = HOME_TOP
  sky = {"SPACE": 7, "THUNDER": 7}.get(name, 0)
  ground = {"RAIN": 5, "ICE": 6, "EARTH": 5, "SPACE": 6}.get(name, 7)
  box(0, 0, W, t, sky)
  box(0, t, W, 90 - t, ground)
  if name in ("MOON", "SPACE", "ICE"):
    for i in range(27):
      x, y = rng.randrange(W), rng.randrange(2, t - 2)
      if i % 15:
        box(x, y, 1, 1, rng.choice([1, 4, 5]))
      else:
        shine(x, y, 2, 1)
    if name == "SPACE":
      for i in range(3):
        x, y = 54 + i * 27, 8 + i * 4
        line((x, y, x + 29, y - 12), 5)
        line((x, y, x + 9, y - 4), 2)
        shine(x, y, 2)
      for x in range(0, 240, 10):
        u = x - 120
        line((x, t, 120 + u * 3, 90), 5)
      for y in (t + 2, t + 6, t + 13, t + 25, t + 43, t + 65):
        box(0, y, W, 1, 4)
    if name == "MOON":
      for i in range(55):
        y = rng.randrange(t + 2, 90)
        box(rng.randint(80, 141), y, rng.randint(2, 20), 1, rng.choice([6, 5, 4]))
      for a in (0, 239):
        for i in range(15):
          x = a + rng.randint(-48, 48)
          line((x, 89, x + 9, rng.randint(t + 6, 88)), 6, 2)
    if name == "ICE":
      for i in range(65):
        box(rng.randrange(W), rng.randrange(t, 90), rng.randrange(2, 21), 1, rng.choice([4, 5, 7]))
      for x, y, w in [(140, 33, 66), (64, 48, 38), (156, 62, 86), (-8, 77, 124), (127, 88, 68)]:
        poly([(x, y), (x + w, y), (x + w - 8, y + 7), (x + 18, y + 7)], 5)
        poly([(x, y), (x + w // 2, y - 5), (x + w, y), (x + 14, y + 3)], 1)
  if name in ("AIR", "WIND", "SEA", "RAIN"):
    for x, y, w in [(-18, 10, 54), (160, 10, 92), (93, 8, 48)]:
      cloud(x, y, w, 6, 4 if name == "RAIN" else 1)
  if name == "RAIN":
    for i in range(84):
      box(rng.randrange(W), rng.randrange(t, 90), rng.randrange(3, 25), 1, rng.choice([4, 6, 7]))
    for x, y, w in [(18, 44, 31), (58, 57, 20), (191, 44, 18), (228, 63, 38), (142, 78, 35), (22, 83, 42)]:
      oval(x, y, w, w // 4, 6)
      poly([(x, y), (x + w, y - 2), (x + w, y + 2)], 5)
      if w > 30:
        for dx in (-6, 6, 0):
          oval(x + dx, y - 5, 5, 3, 1 if dx else 2)
    for x in (0, 239):
      box(max(0, x - 34), t, 35, 3, 7)
      for i in range(10):
        u = x + rng.randint(-28, 28)
        box(u, t + rng.randrange(4, 11), rng.randint(2, 12), 1, 6)
  if name == "FIRE":
    for i in range(24):
      x, y = rng.randrange(W), rng.randrange(t - 2)
      box(x, y, 1, rng.randint(1, 3), rng.choice([1, 2, 4]))
    for i in range(10):
      y = t + 4 + i * 6
      x = 95 + i * 5
      poly([(20 - i * 6, y + 4), (x, y), (x + 34, y + 1), (240, y + 4), (x + 34, y + 3), (x, y + 2)], 4 if i % 2 else 3)
  if name == "SUN":
    poly([(128, t), (151, t), (110, t + 11), (175, 90), (102, 90), (86, t + 12)], 2)
    poly([(114, t + 17), (157, 90), (135, 90)], 4)
    for i in range(48):
      x = rng.choice([rng.randrange(72), rng.randrange(180, 240)])
      box(x, rng.randrange(t + 2, 90), rng.randint(2, 8), 1, 5)
  if name == "WIND":
    for i in range(98):
      x, y = rng.randrange(W), rng.randrange(t + 1, 90)
      line((x - 5, min(89, y + 12), x, y), 6)
      oval(x, y, 2, 1, rng.choice([1, 2, 3]))
  if name in ("AIR", "THUNDER", "SIGNAL"):
    if name == "SIGNAL":
      for i in range(3):
        box(0, 3 + i * 6, 240, 1, 2)
    for i in range(3):
      y = t + 9 + i * 15
      poly([(0, y - 6), (75, y + 2), (165, y - 7), (240, y), (240, 90), (0, 90)], 6 if i == 0 else 7)
    for x in range(1, 240, 8):
      pine(x, 90, rng.randint(10, 88 - t), 7)
    if name == "THUNDER":
      for x in range(0, 260, 32):
        oval(x, 0, 30, rng.randint(7, 17), 6)
    for i in range(32):
      box(rng.randrange(W), rng.randint(t + 4, 87), 2, 1, 2 if name != "THUNDER" else 4)
  if name == "SEA":
    for i in range(80):
      box(rng.randrange(W), rng.randint(t, 89), rng.randint(2, 19), 1, rng.choice([5, 6]))
    for x, y, w in [(110, 32, 28), (213, 40, 18), (12, 54, 18), (190, 70, 25), (91, 81, 12)]:
      pen.arc((x - w, y - 5, x + w, y + 5), 185, 345, fill=4, width=2)
      box(x - 6, y - 5, 12, 1, 1)


out = ["// SPDX-License-Identifier: GPL-3.0-only", "// Generated with tools/scenes.py. Runs of 32 or more pixels have a second length byte."]
offsets = [0]
data = []
for plateset in ((back, front), (square,)):
  for i, name in enumerate(palettes):
    for plate in plateset:
      height = 90 if plate == square else H
      rng = random.Random(i + 45)
      im = Image.new("L", (W, height))
      pen = ImageDraw.Draw(im)
      plate(name)
      if im.getextrema() != (0, 0):
        for y in range(height):
          x = 0
          while x < W:
            c = im.getpixel((x, y))
            n = 1
            while x + n < W and im.getpixel((x + n, y)) == c:
              n += 1
            data.append(32 * c + min(31, n - 1))
            if n >= 32:
              data.append(n)
            x += n
      offsets.append(len(data))
out.append(f"enum {{ HOME_TOP={HOME_TOP} }};")
out.append("static const unsigned plateAt[]={" + ",".join(map(str, offsets)) + "};")
out.append("static const uint16_t inks[][8]={")
for p in palettes.values():
  out.append("{" + ",".join("RGB(%d,%d,%d)" % tuple(bytes.fromhex(c)) for c in p.split()) + "},")
out.append("};\nstatic const uint8_t plates[]={")
for i in range(0, len(data), 32):
  out.append(",".join(map(str, data[i : i + 32])) + ",")
out.append("};")
Path("src/plates.h").write_text("\n".join(out) + "\n")
print(len(data), "bytes of artwork")
