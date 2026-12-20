// SPDX-License-Identifier: GPL-3.0-only
// The pictures play along. Every scene reads its layer's hits, held notes,
// level and knobs, and redraws its moving parts between the two plates.
#include "plates.h"
static struct { int x, y, left, right, half, full, slant; } view;
static void put(int x, int y, int w, int c) {
  int end = x + w;
  if (view.full ? (unsigned)(view.y + y) >= 240 : (unsigned)y >= 150)
    return;
  if (x < 0)
    x = 0;
  if (end > 240)
    end = 240;
  if (view.half) {
    if (y & 1)
      return;
    y >>= 1;
    x = (x + 1) >> 1;
    end = (end + 1) >> 1;
  }
  x += view.x;
  end += view.x;
  int offset = view.slant ? (75 - y) * 3 / 10 : 0;
  if (x < view.left + offset)
    x = view.left + offset;
  if (end > view.right + offset)
    end = view.right + offset;
  if (end > x)
    rect(x, view.y + y, end - x, 1, c);
}
static __attribute__((noinline)) int root(int n) {
  int r = 0;
  for (int bit = 256; bit; bit >>= 1)
    if ((r + bit) * (r + bit) <= n)
      r += bit;
  return r;
}
static int starKeep = 256;  // SPACE: of the stars painted in the sky, how many show (of 256)
static void plate(int id, const uint16_t *ink, int clear) {
  // The last bank stores sky followed by foreground, skipping the centre.
  int extra = id >= 2 * KINDS, before = 7;
  int x = 0, y = extra ? -view.y : 0;
  for (unsigned i = plateAt[id]; i < plateAt[id + 1]; i++) {
    int b = plates[i], n = (b & 31) + 1, c = b >> 5;
    if (n == 32)
      n = plates[++i];
    // A speck of light alone on the night sky is a star: STARS may put it out.
    // (Clear of the planet, its ring and the far moon; a cross of light goes out whole.)
    if (starKeep < 256 && n <= 9 && before == 7 && c != 7 && c && c != 2 && c != 3 && (n <= 2 || c == 1)) {
      int u = x - 120, w = y - 66,
          ring = 66 - u * 27 / 64 + (magnitude(u) < 84 ? root(84 * 84 - u * u) * 15 / 84 : 0);
      unsigned cell = (unsigned)((x + 4) / 11 * 97 + (y + 4) / 11 * 57) * 2654435761u;
      if (u * u + w * w > 50 * 50 && (x - 205) * (x - 205) + (y - 44) * (y - 44) > 15 * 15 &&
          (magnitude(u) > 90 || magnitude(y - ring) > 8) && cell >> 24 >= (unsigned)starKeep)
        c = 7;
    }
    before = b >> 5;
    if (!clear || c)
      put(x, y, n, ink[c]);
    x += n;
    if (x == 240) {
      x = 0;
      y++;
      if (extra && !y)
        y = 150;
    }
  }
}
static __attribute__((noinline)) int wavy(unsigned speed, unsigned phase, int size) {
  return sine(timeNow * speed + phase) * size >> 15;
}
static void oval(int x, int y, int w, int h, int c) {
  for (int v = -h; v <= h; v++) {
    int u = h ? root(h * h - v * v) * w / h : w;
    put(x - u, y + v, 2 * u + 1, c);
  }
}
// A four-sided shard with flat top and bottom: sails, bolts, baskets.
static void shard(int a, int b, int top, int c, int d, int bottom, int color) {
  for (int y = top; y <= bottom; y++) {
    int n = y - top, h = bottom - top + (bottom == top);
    int l = a + (c - a) * n / h, r = b + (d - b) * n / h;
    put(l, y, r - l + 1, color);
  }
}
static void firAt(int x, int base, int h, int c) {
  for (int i = 0; i < h; i++) {
    int w = (i * 3 / 5 + i % (h / 3 + 1)) / 3;
    put(x - w, base - h + i, 2 * w + 1, c);
  }
}
// How a layer looks right now: 256 at the moment of a hit, then falling away.
static struct { int seen, at, hit, note, level; } looks[BUSES + 1];
static __attribute__((noinline)) int lookAt(int bus) {
  if (looks[bus].seen != hits[bus]) {
    looks[bus].seen = hits[bus];
    looks[bus].at = timeNow;
    looks[bus].note = lastHit[bus];
  }
  int age = (int)(timeNow - looks[bus].at);
  looks[bus].hit = looks[bus].seen ? clamp(256 - age * 3 / 4, 0, 256) : 0;
  return looks[bus].hit;
}
static void bolt(int x, int y, int s, int c) {
  // Taper from the cloud to the ridge, with a thin side discharge.
  static const int8_t path[] = {0, -8, -4, -16, -7, -19, -16, -27};
  for (int i = 0; i < 7; i++) {
    int a = x + path[i] * s / 64, b = x + path[i + 1] * s / 64, w = 5 - i / 2;
    shard(a, a + w, y + i * s / 8, b, b + w - 1, y + (i + 1) * s / 8, c);
    if (i == 2)
      shard(a, a + 1, y + i * s / 8, a + 13, a + 13, y + 5 * s / 8, c);
  }
}
static void thunderScene(int bus, const int *k) {
  uint16_t ink[8];
  int hit = lookAt(bus), row = looks[bus].note & 7;
  for (int i = 0; i < 8; i++) ink[i] = inks[THUNDER][i];
  if (hit > 190 && row != HAT && row != SHAKER) {
    ink[0] = RGB(80 + k[0] / 2, 96 + k[0] / 3, 176 - k[0] / 4);
    ink[5] = RGB(82, 98, 142);
  }
  plate(0, ink, 0);
  if (hit > 130 - k[1]) {  // DECAY holds the flash, CRACK forks it
    for (int i = 0; i < k[2] / 30; i++)
      bolt(18 + (i * 67 + row * 41) % 204, 34 + i * 4, 28 + k[2] / 5, ink[2]);
    // The kick strikes the peak. Everything else forks to the sides.
    int size = 56 + k[1] / 4;
    if (row == KICK) {
      bolt(149, 29, size + 6, ink[2]);
      bolt(147, 29, size, ink[1]);
    } else if (row == SNARE || row == CLAP) {
      bolt(77, 32, size, ink[1]);
      bolt(198, 35, size, ink[1]);
    } else
      bolt(30 + (row * 53) % 190, 30, size * 3 / 4, ink[1]);
  }
  int drops = 24 + k[3] / 2;
  for (int i = 0; i < drops; i++) {
    int y = 50 + (i * 37 + timeNow / 7) % 76, x = (i * 89 + 31) % 250 - y / 3 + 20;
    for (int n = 0; n < 7; n++) put(x - n / 2, y + n, 1, ink[4]);
  }
  plate(1, ink, 1);
}
static void earthScene(int bus, const int *k) {
  const uint16_t *ink = inks[EARTH];
  static const uint8_t radius[] = {142, 138, 118, 116, 98, 94, 72, 70, 50, 34, 19};
  static const uint8_t color[] = {7, 5, 7, 4, 3, 6, 7, 5, 3, 2, 1};
  int hit = lookAt(bus), reach[11];
  plate(2, ink, 0);
  for (int i = 0; i < 13; i++) {
    unsigned a = (unsigned)(i * 17 - 102) * 6835652u;  // hundredths of a radian
    int x = 120 + (sine(a) * 152 >> 15), y = 207 - (sine(a + 0x40000000u) * 140 >> 15);
    if (i != 6)
      firAt(x, y + 3, 14 + (i * 29) % 21, ink[7]);
  }
  // The swell starts at the core and fades towards the surface. WUB rocks it.
  int wub = (sine(lfoPhase * 8) * k[1] >> 15) * (hit > 0 || level[bus] > 200) / 24;
  for (int i = 0; i < 11; i++)
    reach[i] = radius[i] + (i < 2 ? 0 : (hit * (3 + k[0] / 12) / 256 + wub) * (150 - radius[i]) / 100);
  int bottom = view.full ? 240 - view.y : 150;
  for (int y = 58; y < bottom; y++) {
    int dy = magnitude(204 - y), prior = 0;
    for (int i = 10; i >= 0; i--) {
      int r = reach[i];
      if (dy > r)
        continue;
      int w = root(r * r - dy * dy) * (r + 12) / r;
      if (!prior)
        put(120 - w, y, 2 * w + 1, ink[color[i]]);
      else {
        put(120 - w, y, w - prior, ink[color[i]]);
        put(121 + prior, y, w - prior, ink[color[i]]);
      }
      prior = w;
    }
  }
  // Fractures reveal the hot centre as the bass moves.
  int grit = k[3] / 40, shake = hit * k[3] >> 13;
  for (int i = 0; i < 9; i++) {
    int x = 120 + (i - 4) * 25;
    for (int j = 0; j < 5; j++) {
      int y = 99 + (i - 4) * (i - 4) * 2 + j * 11 - hit / 30;
      int next = x + (4 - i) * 2 + ((i * 37 + j * 17) % 13) - 6 + ((i + j) & 1 ? shake : -shake);
      shard(x, x + 1 + grit, y, next, next + 1 + grit, y + 11, ink[j > 2 ? 2 : 6]);
      x = next;
    }
  }
  for (int i = 0; i < 54; i++) {  // pebbles ride on their own stratum
    static const uint8_t at[] = {127, 106, 83};
    unsigned a =
        (unsigned)((i * 71) % 220 - 110 + wavy(500000u + (unsigned)(i % 3) * 90000u, 0, k[2] / 3)) * 6835652u;
    int d = at[i % 3] + (i % 3) * (hit * (3 + k[0] / 12) / 256 + wub) / 4;
    put(120 + (sine(a) * (d + 12) >> 15), 204 - (sine(a + 0x40000000u) * d >> 15), 2 + i % 5,
        ink[i % 4 == 1 ? 7
            : i % 4    ? 2
                       : 4]);
  }
}
static void balloon(int x, int y, int r, const uint16_t *ink) {
  static const uint8_t wide[] = {64, 60, 46, 31, 16}, color[] = {7, 3, 1, 2, 3};
  for (int i = 0; i < 5; i++) {
    int w = r * wide[i] / 64;
    oval(x, y, w, r, ink[color[i]]);
    shard(x - w, x + w, y, x - w / 5, x + w / 5, y + r * 5 / 4, ink[color[i]]);
  }
  if (r > 20) {
    // Diamond braid follows the envelope as the canopy expands.
    for (int i = -3; i <= 3; i++) {
      int u = x + i * r / 4, v = y + r / 5 - i * i / 2;
      shard(u, u, v - 5, u - 4, u + 4, v, ink[7]);
      shard(u - 4, u + 4, v, u, u, v + 5, ink[7]);
      oval(u, v, 2, 2, ink[1]);
    }
    for (int i = -1; i <= 1; i++) put(x - r / 5, y + r * 5 / 4 + i, 2 * r / 5, ink[7]);
  }
  for (int n = 0; n <= r / 4; n++) {
    put(x - r / 5 + n / 4, y + r * 5 / 4 + n, 1, ink[7]);
    put(x + r / 5 - n / 4, y + r * 5 / 4 + n, 1, ink[7]);
  }
  for (int n = 0; n <= r / 4; n++)
    put(x - r / 7, y + r * 3 / 2 + n, r / 3 + 1, ink[r > 20 && n == 3 ? 2 : 7]);
}
static void airScene(int bus, const int *k) {
  const uint16_t *ink = inks[AIR];
  static int height[5] = {48 * 16, 62 * 16, 46 * 16, 70 * 16, 74 * 16};
  static const uint8_t size[] = {34, 14, 12, 9, 10}, at[] = {0, 58, 56, 94, 96};
  int hit = lookAt(bus), n = players[bus].n, loud = clamp(level[bus] / 24, 0, 40);
  plate(4, ink, 0);
  for (int i = 4; i >= 0; i--) {
    // Each balloon follows one held note. With none it settles lower down.
    int note = looks[bus].note, goal = 84 + i * 3;
    if (i < n)
      note = players[bus].h[i].note;
    if (note >= CHROMA)
      note = (note - CHROMA) * 7 / 12;
    if (n || loud > 3)
      goal = 78 - clamp(note - 10, 0, 40) - (k[0] - 64) / 8 - (i ? i * 5 : 0);
    if (!i)
      goal = clamp(goal, 38, 62);
    else
      goal = clamp(goal, 14, 96);
    goal += (sine(timeNow * (900000u + i * 170000u)) * (2 + k[2] / 24) >> 15);
    height[i] += (goal * 16 - height[i]) / 7;
    int side = i & 1 ? 1 : -1, x = 120 + (i ? side * at[i] * (70 + k[1]) / 160 : 0) +
                                   (sine(timeNow * (400000u + i * 90000u)) * k[2] >> 15) / 12;
    balloon(x, height[i] / 16, size[i] + (i ? 0 : hit / 90), ink);
  }
  for (int i = 0; i < k[3] / 8; i++) {  // SHIMMER catches the light
    int x = (i * 83 + 29) % 240, y = (i * 47 + 13) % 100, on = (int)((timeNow / 90 + i * 5) % 16);
    if (on < 3) {
      put(x - on, y, 2 * on + 1, ink[1]);
      put(x, y - on, 1, ink[1]);
      put(x, y + on, 1, ink[1]);
    }
  }
  plate(5, ink, 1);
}
static void spaceScene(int bus, const int *k) {
  const uint16_t *ink = inks[SPACE];
  int hit = lookAt(bus), step = arpAt[bus] & 7;
  const uint8_t *arp = patchOf(bus, SPACE)->v + P_ARP;
  int speed = 1 + arp[1];
  plate(6, ink, 0);
  {  // SPEED: a comet, faster as the notes run faster
    int cx = (int)((timeNow * (unsigned)speed / 9) % 340) - 50, cy = 18 + cx / 9;
    for (int t = 0; t < 8 + speed * 3; t++) put(cx - t * 2, cy - t / 4, t < 3 ? 2 : 1, ink[t < 4 ? 1 : 4]);
  }
  for (int i = 0; i < 8; i++) {
    int u = i * 21 - 74, x = 120 + u, y = 66 - u * 27 / 64 + root(84 * 84 - u * u) * 15 / 84 + 4;
    int on = i == step && hit ? 1 + hit / 48 : 0;
    oval(x, y, 3 + on, 3 + on, ink[7]);
    oval(x, y, 2 + on, 2 + on, ink[on ? 1 : 2]);
  }
  {  // ORBIT: a moon circles the planet on a path of its own
    unsigned a = timeNow * (unsigned)speed * 600000u + (unsigned)arp[0] * 500000000u;
    int wide = 58 + arp[0] * 4, high = 6 + arp[0] * 3, mx = 120 + (sine(a) * wide >> 15),
        my = 66 + (sine(a + 0x40000000u) * high >> 15) - (sine(a) * arp[0] >> 13);
    if (sine(a + 0x40000000u) > 0 || magnitude(mx - 120) > 48) {
      oval(mx, my, 3, 3, ink[7]);
      oval(mx, my, 2, 2, ink[1]);
    }
  }
  // Above 24, STARS adds more of them, clear of the planet and its ring.
  for (int i = 0; i < (k[3] - 24) * 2; i++) {
    int x = (i * 113 + 17) % 240, y = (i * 71 + 5) % 104, u = x - 120, v = y - 66;
    int ring = 66 - u * 27 / 64 + (magnitude(u) < 84 ? root(84 * 84 - u * u) * 15 / 84 : 0);
    if (u * u + v * v < 52 * 52 || (magnitude(u) < 90 && magnitude(y - ring) < 9))
      continue;
    put(x, y, 1 + (i % 11 == 0), ink[i % 5 ? 1 : 4]);
  }
  // PULL draws the little moon down, and STARS fills the sky.
  int fall = (int)((timeNow / 24) % 256), pull = k[2];
  if (pull > 6)
    for (int n = 0; n < 5; n++)
      oval(36 + (fall * pull >> 9) - n * 3, 34 + (fall * pull >> 8) - n * 6, n ? 1 : 3, n ? 1 : 3,
           ink[n ? 4 : 2]);
  for (int i = 0; i < k[3] / 5; i++) {
    int x = (i * 97 + 41) % 240, y = (i * 61 + 7) % 112, r = (int)((timeNow / 70 + i * 7) % 24);
    if (magnitude(x - 120) < 46 && magnitude(y - 66) < 46)
      continue;
    if (r < 5) {
      put(x - r, y, 2 * r + 1, ink[1]);
      for (int v = -r; v <= r; v++) put(x, y + v, 1, ink[1]);
    }
  }
}
// Upright bars and triangles, in scene coordinates.
static void post_(int x, int y, int w, int h, int c) {
  if (view.slant) {
    for (int i = 0; i < h; i++) put(x, y + i, w, c);
    return;
  }
  if (view.half) {
    x >>= 1;
    y >>= 1;
    w = (w + 1) >> 1;
    h = (h + 1) >> 1;
  }
  x += view.x;
  int end = x + w;
  if (x < view.left)
    x = view.left;
  if (end > view.right)
    end = view.right;
  if (end > x && h > 0)
    rect(x, view.y + y, end - x, h, c);
}
static void triangle(int ax, int ay, int bx, int by, int cx, int cy, int color) {
  int t;
  if (ay > by) {
    t = ax;
    ax = bx;
    bx = t;
    t = ay;
    ay = by;
    by = t;
  }
  if (by > cy) {
    t = bx;
    bx = cx;
    cx = t;
    t = by;
    by = cy;
    cy = t;
  }
  if (ay > by) {
    t = ax;
    ax = bx;
    bx = t;
    t = ay;
    ay = by;
    by = t;
  }
  int top = view.full ? -view.y : 0;
  for (int y = ay < top ? top : ay; y <= cy && y < 150; y++) {
    int l = ax + (cx - ax) * (y - ay) / (cy - ay + (cy == ay)), r;
    if (y < by)
      r = ax + (bx - ax) * (y - ay) / (by - ay);
    else
      r = bx + (cx - bx) * (y - by) / (cy - by + (cy == by));
    if (l > r) {
      t = l;
      l = r;
      r = t;
    }
    put(l, y, r - l + 1, color);
  }
}
static void ring(int x, int y, int w, int h, int c) {
  for (int v = -h; v <= h; v++) {
    int u = h ? root(h * h - v * v) * w / h : w,
        n = v == -h || v == h ? u
                              : u -
                                    root(h * h - (magnitude(v) + 1) * (magnitude(v) + 1) > 0
                                             ? h * h - (magnitude(v) + 1) * (magnitude(v) + 1)
                                             : 0) *
                                        w / h +
                                    1;
    put(x - u, y + v, n, c);
    put(x + u - n + 1, y + v, n, c);
  }
}
// A moving phase whose speed may change without a jump.
static __attribute__((noinline)) unsigned turning(unsigned rate) {
  static unsigned angle, before;
  unsigned dt = timeNow - before;
  before = timeNow;
  return angle += (dt < 200 ? dt : 200) * rate;
}
static void puffAt(int x, int y, int w, int c) {
  static const uint8_t lift[] = {5, 14, 16, 14, 5};
  for (int i = 0; i < 5; i++)
    oval(x + (i - 2) * w * 19 / 100, y - lift[i] * w / 100, w * 17 / 100, w * 13 / 100, c);
  for (int v = -3; v < 3; v++) put(x - w / 2, y + v, w, c);
}
static void rainScene(int bus, const int *k) {
  const uint16_t *ink = inks[RAIN];
  static struct {
    unsigned at;
    int x, y, r;
  } rings[6];
  static int next, seen, owner = -1;
  static const uint8_t where[8][3] = {{60, 136, 26},  {150, 130, 18}, {184, 140, 22}, {92, 143, 30},
                                      {120, 134, 40}, {36, 129, 16},  {206, 131, 20}, {170, 146, 14}};
  lookAt(bus);
  if (owner != bus) {
    owner = bus;
    seen = hits[bus];
  }
  if (seen != hits[bus]) {
    const uint8_t *w = where[lastHit[bus] & 7];
    rings[next].at = timeNow | 1;
    rings[next].x = w[0] + (next * 13) % 17 - 8;
    rings[next].y = w[1];
    rings[next].r = w[2];
    next = (next + 1) % 6;
    seen = hits[bus];
  }
  plate(2 * RAIN, ink, 0);
  int drops = 20 + k[3] * 3 / 4;
  for (int i = 0; i < drops; i++) {
    int y = 62 + (i * 37 + timeNow * (16 + k[0] / 4) / 160) % 84, x = (i * 89 + 31) % 250;
    for (int n = 0; n < 5 + k[0] / 16; n += 1) put(x - n * 4 / 9, y + n, 1, ink[i % 3 ? 1 : 4]);
  }
  for (int i = 0; i < 6; i++)
    if (rings[i].at) {
      int age = (int)(timeNow - rings[i].at), life = 500 + k[1] * 8;
      if (age > life) {
        rings[i].at = 0;
        continue;
      }
      int r = 3 + rings[i].r * age / life * (64 + k[2] / 2) / 64;
      ring(rings[i].x, rings[i].y, r, r * 28 / 100 + 1, ink[age < life * 2 / 3 ? 1 : 4]);
      if (age > 90)
        ring(rings[i].x, rings[i].y, r * 6 / 10, r * 17 / 100 + 1, ink[age < life / 2 ? 1 : 4]);
      if (age < 140)
        for (int n = 0; n < 4; n++)
          put(rings[i].x - 4 + n * 3, rings[i].y - age / 14 - (n & 1) * 3, 1, ink[1]);
    }
  plate(2 * RAIN + 1, ink, 1);
}
static void fireScene(int bus, const int *k) {
  uint16_t ink[8];
  for (int i = 0; i < 8; i++) ink[i] = inks[FIRE][i];
  int hit = lookAt(bus), loud = clamp(level[bus] / 40, 0, 256);
  if (hit < 40 && loud < 30) {
    ink[3] = RGB(190, 70, 50);
  }  // the lava cools between notes
  plate(2 * FIRE, inks[FIRE], 0);
  for (int i = 0; i < 7; i++)
    puffAt(120 + wavy(600000u, i * 750000000u, 10 + k[2] / 8) + i * 5, 44 - i * 8 - hit * 6 / 256,
           30 + i * 9 + hit / 26 + k[1] / 10, ink[i & 1 ? 5 : 4]);
  plate(2 * FIRE + 1, ink, 1);
  if (view.full || view.slant)
    for (int i = 0; i < 18; i++) {
      int rise = (timeNow / 34 + i * 29) % 82;
      put(38 + (i * 47) % 165 + wavy(1800000u, i * 710000000u, 6), 25 - rise, 1 + hit / 180, ink[1 + i % 3]);
    }
  if (hit > 20)
    for (int i = 0; i < 18 + k[3] / 4; i++) {
      unsigned a = (unsigned)((i * 73) % 240 - 120) * 6835652u;
      int far = (10 + (i * 29) % 52) * (330 - hit) / 256 * (90 + k[0] / 2) / 128,
          drop = (256 - hit) * (256 - hit) / 2200, w = hit > 160 ? 3 : 2;
      int x = 120 + (sine(a) * far >> 15), y = 54 - (sine(a + 0x40000000u) * far >> 15) + drop;
      put(x, y, w, ink[1 + i % 3]);
      put(x, y + 1, w, ink[1 + i % 3]);
    }
}
static void sunScene(int bus, const int *k) {
  const uint16_t *ink = inks[SUN];
  int hit = lookAt(bus), n = players[bus].n;
  for (int y = 0; y < 150; y++) put(0, y, 240, ink[0]);
  unsigned spin = turning(90000u + (unsigned)(level[bus] > 300) * 250000u);
  for (int i = 0; i < 14; i++) {
    unsigned a = spin + i * 306783378u;
    triangle(120, 70, 120 + (sine(a) * 190 >> 15), 70 + (sine(a + 0x40000000u) * 190 >> 15),
             120 + (sine(a + 80000000u) * 190 >> 15), 70 + (sine(a + 80000000u + 0x40000000u) * 190 >> 15),
             ink[2]);
  }
  int swell = hit / 40 + (k[2] * (wavy(1400000u, 0, 64) + 64) >> 11);
  oval(120, 66, 50 + swell, 50 + swell, ink[3]);
  oval(120, 66, 46 + swell, 46 + swell, ink[2]);
  oval(120, 66, 33 + k[0] / 24, 33 + k[0] / 24, ink[1]);
  for (int i = 0; i < k[1] / 12; i++) {  // HAZE lies across the sun
    int y = 38 + i * 6, w = 50 + (i * 37) % 40;
    put(120 - w / 2 + wavy(300000u, i * 900000000u, 16), y, w, ink[0]);
  }
  plate(2 * SUN + 1, ink, 1);
  // One window for each key you hold, and smoke from the chimney.
  for (int i = 0; i < 3; i++) {
    static const int8_t at[] = {-23, -7, 15};
    int x = 112 + at[i], lit = n > i || (hit > 120 && looks[bus].note % 3 == i);
    post_(x, 110, 11, 14, ink[7]);
    post_(x + 2, 112, 7, 10, ink[lit ? 1 : n || hit ? 2 : 6]);
    post_(x + 5, 112, 1, 10, ink[7]);
  }
  for (int i = 0; i < 5; i++) {
    int rise = (int)((timeNow / 60 + i * 8) % 40);
    oval(90 + wavy(900000u, i * 800000000u, rise / 8), 68 - rise, 2 + rise / 12, 2 + rise / 14, ink[1]);
  }
  for (int i = 0; i < k[3] / 4; i++)
    put((i * 97 + timeNow / 80) % 240, (i * 61 + timeNow / 130) % 120, 1, ink[1]);
}
static void seaScene(int bus, const int *k) {
  const uint16_t *ink = inks[SEA];
  int hit = lookAt(bus), loud = clamp(level[bus] / 60, 0, 60);
  int size = clamp(2 + k[1] / 30 + loud / 15, 2, 8), y0 = wavy(1100000u, 0, size),
      lean = wavy(900000u, 1000000000u, size);
  plate(2 * SEA, ink, 0);
  // The boat rides the swell and leans with it.
  for (int y = 38; y <= 108; y++) {
    int x = (96 - y) * lean / 24;
    if (y >= 96) {
      put(84 + (y - 96) * 11 / 12 + x, y + y0, 62 - (y - 96) * 21 / 12, ink[y == 98 ? 3 : 7]);
      continue;
    }
    if (y < 45)
      put(115 + x, y + y0, 15 - (y - 38) * 2, ink[3]);
    if (y >= 88)
      put(104 + x, y + y0, 22, ink[7]);
    if (y >= 90 && y < 94)
      put(107 + x, y + y0, 5, ink[2]);
    put(113 + x, y + y0, 3, ink[7]);
    if (y >= 46 && y < 88) {
      int width = (y - 46) * (26 + k[0] / 8) / 42 + 1;
      put(117 + x, y + y0, width, ink[1]);
      put(117 + x + width * 3 / 4, y + y0, width / 4, ink[2]);
    }
    if (y >= 46 && y < 91)
      put(111 - (y - 46) * 23 / 45 + x, y + y0, (y - 46) * 23 / 45 + 1, ink[3]);
  }
  static const uint8_t ys[] = {100, 114, 130}, color[] = {5, 6, 7}, wide[] = {30, 36, 42};
  unsigned drift = turning(5u + (unsigned)k[3] / 4);
  for (int r = 0; r < 3; r++) {
    if (r == 1 && k[2] > 16) {  // DEPTH: something large rolls up out of the deep
      int w = k[2] / 8, wx = 50 + wavy(150000u, 0, 24), wy = 112 - w / 2 + wavy(700000u, 300000000u, 3);
      oval(wx, wy, w * 2, w / 2 + 1, ink[7]);
      triangle(wx + w * 2 - 2, wy, wx + w * 3, wy - w, wx + w * 2 + w / 2, wy - w / 3, ink[7]);
      triangle(wx + w * 2 - 2, wy, wx + w * 3 + 2, wy - w / 3, wx + w * 2 + w / 2, wy + 1, ink[7]);
      if (hit > 100)
        for (int n = 0; n < 5; n++)
          put(wx - w - 2 + n * (n & 1 ? -1 : 1), wy - w / 2 - n * 2 - hit / 40, 1 + n / 2, ink[1]);
    }
    int s = wide[r], y = ys[r] + wavy(1000000u, r * 1200000000u, size), o = (int)((drift >> 7) % (unsigned)s);
    if (r == 1)
      o = s - o;
    for (int x = o - s; x < 240; x += s) {
      for (int v = 0; v < 9; v++) {
        int u = root(81 - (9 - v) * (9 - v)) * s / 18, edge = root(81 - (8 - v) * (8 - v)) * s / 18 - u + 1;
        put(x + s / 2 - u, y - 5 + v, 2 * u, ink[color[r]]);
        if (v < 6) {
          put(x + s / 2 - u + 1, y - 5 + v, edge, ink[1]);
          if (v < 3)
            put(x + s / 2 + u - edge, y - 5 + v, edge, ink[1]);
        }
      }
    }
    for (int v = y + 4; v < 150; v++) put(0, v, 240, ink[color[r]]);
    for (int i = 0; i < 8 + k[0] * 22 / 64; i++) {
      int u = (i * 79 + o + 13 * r) % 240;
      put(u, y + 4 + (i * 53 % 11), 3 + i % 11, ink[i % 5 ? color[r] - 1 : 1]);
    }
  }
  if (view.full || view.slant)
    for (int i = 0; i < 13; i++) {
      int x = (i * 89) % 240 + wavy(1100000u, i * 700000000u, 8 + size);
      int y = 154 + i * 4 + wavy(900000u, i * 300000000u, size / 2);
      put(x, y, 6 + size + i % 8, ink[i % 3 ? 6 : 4]);
    }
  if (hit > 60)
    for (int i = 0; i < 7; i++) put(86 + i * 9, 100 + y0 - hit / 24 - (i % 3) * 3, 2, ink[1]);  // spray
}
static void windScene(int bus, const int *k) {
  const uint16_t *ink = inks[WIND];
  static const uint8_t mill[4][3] = {{196, 80, 24}, {42, 86, 20}, {228, 96, 13}, {120, 54, 44}};
  int hit = lookAt(bus);
  plate(2 * WIND, ink, 0);
  int loud = clamp(level[bus] / 30, 0, 256), gust = (osc(lfoPhase * 3) >> 9) + 64;
  unsigned spin =
      turning(150000u + (unsigned)loud * 7000u + (unsigned)hit * 4000u + (unsigned)(gust * k[1]) * 110u);
  for (int i = 0; i < 4; i++) {
    int x = mill[i][0], y = mill[i][1], r = mill[i][2];
    for (int b = 0; b < 3; b++) {
      unsigned a = (i == 3 ? spin : spin / 2 * 3 + i * 500000000u) + b * 1431655765u;
      int c = sine(a + 0x40000000u), s = sine(a);
#define BX(l, w) x + ((c * (l)-s * (w)) / 100 * r >> 15)
#define BY(l, w) y + ((s * (l) + c * (w)) / 100 * r >> 15)
      triangle(x, y, BX(100, 0), BY(100, 0), BX(32, 15), BY(32, 15), ink[7]);
      triangle(x, y, BX(97, 0), BY(97, 0), BX(30, -9), BY(30, -9), ink[1]);
      if (r > 20)
        oval(BX(82, 0), BY(82, 0), 1, 1, ink[3]);
#undef BX
#undef BY
    }
    oval(x, y, 1 + r / 9, 1 + r / 9, ink[7]);
    oval(x, y, 1 + r / 16, 1 + r / 16, ink[2]);
  }
  for (int i = 0; i < k[2] / 7; i++) {  // BREATH shows as streaks, longer as GLIDE grows
    int w = 12 + (i * 31) % 30 + k[0] / 4, x = (int)((timeNow / (5 + i % 4) + i * 71) % 300) - 40;
    put(x, 20 + (i * 43) % 100, w, ink[1]);
  }
  static int kite = 60 * 16;
  int n = players[bus].n, note = n ? players[bus].h[n - 1].note : looks[bus].note;
  if (note >= CHROMA)
    note = (note - CHROMA) * 7 / 12;
  int goal = n || loud > 20 ? clamp(96 - note * 3, 14, 96) : 90;
  kite += (goal * 16 - kite) / (2 + k[0] / 6);
  int kx = 82 + wavy(700000u, 0, 6 + gust * k[1] / 1600), ky = kite / 16 + wavy(1100000u, 500000000u, 3);
  for (int t = 1; t < 24; t++) put(kx + (30 - kx) * t / 24, ky + 6 + (150 - ky - 6) * t * t / 576, 1, ink[7]);
  for (int t = 0; t < 9; t++) {  // BEND curls the tail
    int tx =
        kx - 2 - t * 3 +
        wavy(2600000u, (unsigned)t * (300000000u + (unsigned)k[3] * 9000000u), 1 + k[3] / 12 + t * k[3] / 64);
    put(tx, ky + 7 + t * 3, 2, ink[t & 1 ? 3 : 1]);
  }
  triangle(kx, ky - 9, kx - 6, ky, kx + 6, ky, ink[3]);
  triangle(kx - 6, ky, kx + 6, ky, kx, ky + 7, ink[2]);
  put(kx, ky - 9, 1, ink[7]);
  plate(2 * WIND + 1, ink, 1);
}
static void iceScene(int bus, const int *k) {
  const uint16_t *ink = inks[ICE];
  int hit = lookAt(bus), loud = clamp(level[bus] / 40, 0, 120);
  for (int y = 0; y < 106; y++) put(0, y, 240, ink[0]);
  static const uint8_t band[] = {6, 5, 3};
  for (int x = 0; x < 240; x += 4) {
    unsigned slow = timeNow * 350000u;
    int y = 54 + (sine(x * 26000000u + slow) * 13 >> 15) + (sine(x * 53000000u - slow) * 8 >> 15);
    int h = 34 + (x * 37 % 11) + loud / 8 + k[1] / 12;
    for (int b = 0; b < 3; b++) {
      int tall = h * (b == 0 ? 100 : b == 1 ? 64 : 28) / 100, top = y - tall;
      if (top < 0 && !view.full) {
        tall += top;
        top = 0;
      }
      post_(x, top, 4, tall, ink[band[b]]);
    }
  }
  plate(2 * ICE + 1, ink, 1);
  if (hit > 10) {  // a glint on the berg for every bell
    static const uint8_t at[6][2] = {{112, 32}, {28, 66}, {130, 50}, {210, 62}, {96, 60}, {48, 74}};
    const uint8_t *g = at[(unsigned)looks[bus].note % 6];
    int r = 3 + hit * (40 + k[0]) / 1600;
    for (int v = -r; v <= r; v++) {
      int w = (r - magnitude(v)) / 4;
      put(g[0] - w, g[1] + v, 2 * w + 1, ink[1]);
    }
    put(g[0] - r, g[1], 2 * r + 1, ink[1]);
    oval(g[0], g[1], 1 + hit / 120, 1 + hit / 120, ink[2]);
    for (int j = 0; j < k[2] / 18; j++) {  // CRACK runs splits out from it
      int x = g[0], y = g[1], dx = (j & 1 ? 1 : -1) * (2 + j % 3), len = hit * (4 + k[2] / 16) / 256;
      for (int t = 0; t < len; t++) {
        x += dx;
        y += 1 + ((t + j) % 3 == 0);
        if (t % 4 == 1)
          dx = -dx / 2 + (j & 1 ? 2 : -2);
        put(x, y, 1, ink[2]);
      }
    }
  }
  for (int i = 0; i < k[3] / 5; i++) {  // FROST hangs in the air
    int x = (int)((i * 83 + timeNow / 60) % 240), y = (int)((i * 47 + timeNow / 90) % 104);
    put(x, y, 1 + (i & 1), ink[1]);
  }
}
static void moonScene(int bus, const int *k) {
  const uint16_t *ink = inks[MOON];
  int hit = lookAt(bus), loud = clamp(level[bus] / 50, 0, 120);
  plate(2 * MOON, ink, 0);
  int halo = 50 + k[3] / 9 + loud / 10 + hit / 60 + wavy(500000u, 0, 3);
  oval(120, 58, halo, halo, ink[5]);
  // Split each lunar run at the terminator. Paper and ochre become
  // two close earthshine tones, preserving the original crater outlines.
  int id = 2 * MOON + 1, x0 = 0, y0 = 0, edge = 0;
  for (unsigned i = plateAt[id]; i < plateAt[id + 1]; i++) {
    int b = plates[i], c = b >> 5, n = (b & 31) + 1;
    if (n == 32)
      n = plates[++i];
    if ((c == 1 || c == 2) && y0 >= 11 && y0 <= 105) {
      if (!edge) {
        int dy = y0 - 58;
        int radius = root(47 * 47 - dy * dy) + 1;
        edge = 120 + radius - 2 * radius * k[0] / 127;
      }
      int lit = clamp(edge - x0, 0, n);
      if (lit)
        put(x0, y0, lit, ink[c]);
      if (lit < n)
        put(x0 + lit, y0, n - lit, c == 1 ? RGB(35, 72, 93) : RGB(26, 57, 78));
    } else if (c)
      put(x0, y0, n, ink[c]);
    x0 += n;
    if (x0 == 240) {
      x0 = edge = 0;
      y0++;
    }
  }
  for (int i = 0; i < 16; i++) {
    int w = 12 + (i * 17) % 28 + loud / 8;
    put(120 - w / 2 + wavy(1300000u, i * 700000000u, 4), 118 + i * 2, w, ink[i < 9 ? 1 : 2]);
  }
  if (view.full || view.slant)
    for (int i = 0; i < 15; i++) {
      int w = 3 + (i * 13) % 21 + loud / 12;
      put(120 - w / 2 + wavy(1200000u, i * 840000000u, 11), 151 + i * 3, w, ink[i < 5 ? 2 : 4]);
    }
  for (int i = 0; i < 3 + k[1] / 10; i++) {  // FOG
    int y = 92 + (i * 23) % 54 - (i > 6 ? 30 : 0), w = 90 + (i * 47) % 110;
    int x = 120 - w / 2 + wavy(120000u + k[2] * 2500u, i * 1300000000u, 20 + k[2] / 4);
    for (int v = 0; v < 3; v++) put(x + v * 2, y + v, w - v * 4, ink[4]);
  }
}
static void signalScene(int bus, const int *k) {
  const uint16_t *ink = inks[SIGNAL];
  int hit = lookAt(bus);
  plate(2 * SIGNAL, ink, 0);
  for (int i = 0; i < k[1] / 5; i++)
    put((i * 97 + timeNow * 7) % 240, (int)(i * 61 + timeNow / 3) % 108, 2 + i % 5, ink[i & 1 ? 1 : 4]);
  plate(2 * SIGNAL + 1, ink, 1);
  static const uint8_t mastAt[2][2] = {{70, 56}, {170, 74}};
  for (int m = 0; m < 2; m++) {
    int x = mastAt[m][0], y = mastAt[m][1], on = (int)(timeNow / 400 + m) & 1;
    if (hit > 8)
      for (int r = 0; r < 3; r++) {
        int size = 8 + (256 - hit) / 9 + r * 7;
        if ((256 - hit) / 64 < r)
          continue;
        // Open to the left and right, like the aerial on the poster.
        // CRUSH builds them from bigger and bigger blocks.
        int q = 1 + k[2] / 24;
        for (int v = -size * 3 / 4; v <= size * 3 / 4; v++) {
          int u = (root(size * size - (v / q * q) * (v / q * q)) * (127 - k[0]) + size * k[0] * 3 / 4) / 127 /
                  q * q;
          put(x - u, y + v, q + 1, ink[1]);
          put(x + u - q, y + v, q + 1, ink[1]);
        }
      }
    oval(x, y, hit > 100 ? 4 : 3, hit > 100 ? 4 : 3, ink[hit > 60 ? 1 : on ? 3 : 7]);
  }
  if (k[3] && hit > 150)
    for (int i = 0; i < k[3] / 24; i++) {  // GLITCH tears the picture
      int y = (int)(i * 53 + looks[bus].at / 7) % 130;
      for (int v = 0; v < 3; v++)
        put((i * 67 + looks[bus].at / 5) % 160, y + v, 40 + (i * 29) % 50, ink[1 + i % 3]);
    }
}
static void scene(int k, int bus) {
  static void (*const scenes[KINDS])(int, const int *) = {thunderScene, earthScene, airScene,  spaceScene,
                                                          rainScene,    fireScene,  sunScene,  seaScene,
                                                          windScene,    iceScene,   moonScene, signalScene};
  if (k == SPACE)
    starKeep = clamp(40 + busK[bus][3] * 9, 0, 256);  // STARS: all of them from 24 up
  if (view.full)
    plate(2 * KINDS + k, inks[k], 0);
  scenes[k](bus, busK[bus]);
  starKeep = 256;
}
