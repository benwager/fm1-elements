// SPDX-License-Identifier: GPL-3.0-only
// The pictures play along. Every scene reads its layer's hits, held notes, level and
// knobs, and paints its light, weather and water between the two plates.
#include "light.h"
#include "plates.h"
static void plate(int id, const Ink *ink, int from, int to) {
  int x = 0, y = -20, inked[8] = {99};
  unsigned tone[8];
  for (unsigned i = plateAt[id]; i < plateAt[id + 1] && y < to; i++) {
    int b = plates[i], n = (b & 31) + 1, c = b >> 5;
    if (n == 32) {
      n = plates[++i];
      if (n > 240) {
        y += n - 240;
        continue;
      }
    }
    if (c && y >= from) {
      if (inked[c] != y + 99)
        tone[c] = dye(ink + c, y);
      inked[c] = y + 99;
      put(x, y, n, tone[c]);
      // A layer that has slid shows its edge reflected, so a tree there stays a tree.
      if (x < pan)
        put(-x - n, y, n, tone[c]);
      if (x + n > 240 + pan)
        put(480 - x - n, y, n, tone[c]);
    }
    x += n;
    if (x == 240) {
      x = 0;
      y++;
    }
  }
}
static void sky(const Ink *ink, int to) {
  for (int y = -20; y < to; y++) put(0, y, 240, dye(ink + 1, y));
}
static __attribute__((noinline)) void oval(int x, int y, int w, int h, unsigned c) {
  for (int v = -h; v <= h; v++) {
    int u = h ? root(h * h - v * v) * w / h : w;
    put(x - u, y + v, 2 * u + 1, c);
  }
}
// A four-sided shard with flat top and bottom: sails, bolts, baskets.
static __attribute__((noinline)) void shard(int a, int b, int top, int c, int d, int bottom, unsigned color) {
  for (int y = top; y <= bottom; y++) {
    int n = y - top, h = bottom - top + (bottom == top);
    int l = a + (c - a) * n / h, r = b + (d - b) * n / h;
    put(l, y, r - l + 1, color);
  }
}
static void firAt(int x, int base, int h, unsigned c) {
  for (int i = 0; i < h; i++) {
    int w = (i * 3 / 5 + i % (h / 3 + 1)) / 3;
    put(x - w, base - h + i, 2 * w + 1, c);
  }
}
static __attribute__((noinline)) void triangle(int ax, int ay, int bx, int by, int cx, int cy, unsigned color,
                                               int t) {
  int p[3][2] = {{ax, ay}, {bx, by}, {cx, cy}};
  for (int i = 0; i < 3; i++) {
    int a = i == 1, b = a + 1;
    if (p[a][1] > p[b][1])
      for (int k = 0; k < 2; k++) {
        int swap = p[a][k];
        p[a][k] = p[b][k];
        p[b][k] = swap;
      }
  }
  int top = p[0][1], mid = p[1][1], end = p[2][1];
  for (int y = clamp(top, -20, 220); y <= end && y < 220; y++) {
    int l = p[0][0] + (p[2][0] - p[0][0]) * (y - top) / (end - top + (end == top));
    int r = y < mid ? p[0][0] + (p[1][0] - p[0][0]) * (y - top) / (mid - top)
                    : p[1][0] + (p[2][0] - p[1][0]) * (y - mid) / (end - mid + (end == mid));
    int x = l < r ? l : r;
    if (t)
      veil(x, y, magnitude(r - l) + 1, color, t);
    else
      put(x, y, magnitude(r - l) + 1, color);
  }
}
static __attribute__((noinline)) void ring(int x, int y, int w, int h, unsigned c, int t) {
  for (int v = -h; v <= h; v++) {
    int u = h ? root(h * h - v * v) * w / h : w, k = magnitude(v) + 1, in = h * h - k * k;
    int n = in > 0 ? u - root(in) * w / h + 1 : u + 1;
    veil(x - u, y + v, n, c, t);
    veil(x + u - n + 1, y + v, n, c, t);
  }
}
static __attribute__((noinline)) unsigned scatter(int n) {
  unsigned h = (unsigned)(n + 1) * 2654435761u;
  h ^= h >> 15;
  return h * 2246822519u >> 4;
}
static __attribute__((noinline)) void shine(int x, int y, int r, unsigned c) {
  put(x - r, y, 2 * r + 1, c);
  for (int v = -r; v <= r; v++) put(x, y + v, 1, c);
}
// Stars turn over slowly and catch the light one at a time.
static __attribute__((noinline)) void stars(int n, int to) {
  for (int i = 0; i < n; i++) {
    unsigned h = scatter(i);
    int x = h % 240, y = (int)((h >> 8) % (unsigned)(to + 20)) - 20;
    int on = (sine(h * 16 + timeNow * (500000u + (h & 0xfffff))) >> 12) + 9;
    veil(x, y, 1, i % 5 ? RGB(214, 232, 255) : RGB(255, 214, 170), 5 + on * (3 + (i & 7)) / 5);
    if (i % 13 == 0 && on > 12) {
      veil(x - 2, y, 5, WHITE, 12);
      for (int v = -2; v <= 2; v++) veil(x, y + v, 1, WHITE, 12);
    }
  }
}
// Sparks, pollen, snow and fireflies wander up or down the picture for ever.
static __attribute__((noinline)) void motes(int n, int rise, int top, int tall, unsigned c, int t) {
  for (int i = 0; i < n; i++) {
    unsigned h = scatter(i + 300);
    int life = (int)((timeNow * (unsigned)magnitude(rise) / 512 + h) % (unsigned)tall);
    int y = rise > 0 ? top + tall - life : top + life,
        x = (int)(h >> 9) % 240 + wavy(500000u + (h & 0x7ffff), h, 9);
    int blink = sine(h * 8 + timeNow * 2200000u) >> 12;
    veil(x, y, 1 + (i % 4 == 0), c, t + blink);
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
// A moving phase whose speed may change without a jump.
static __attribute__((noinline)) unsigned turning(unsigned rate) {
  static unsigned angle, before;
  unsigned dt = timeNow - before;
  before = timeNow;
  return angle += (dt < 200 ? dt : 200) * rate;
}
// Lightning finds a new way down for every hit, with forks that give up early.
static void bolt(int x, int y, int to, unsigned seed, int wide, unsigned c) {
  for (int n = 0; y < to && n < 24; n++) {
    unsigned h = scatter((int)(seed + n) & 0xffff);
    int step = 4 + h % 7, next = x + (int)(h >> 8) % 17 - 8;
    shard(x, x + wide, y, next, next + wide, y + step, c);
    if (wide && h >> 16 & 1 && n < 9) {
      int a = next, b = y + step;
      for (int k = 0; k < 4; k++) {
        int u = a + (h >> 17 & 1 ? 1 : -1) * (int)(3 + (h >> (18 + k) & 3));
        shard(a, a, b, u, u, b + 5, c);
        a = u;
        b += 5;
      }
    }
    x = next;
    y += step;
  }
}
static void thunderScene(int bus, const int *k) {
  Ink ink[8];
  int hit = lookAt(bus), row_ = looks[bus].note & 7, big = row_ != HAT && row_ != SHAKER;
  // Two flickers and a slow fade. DECAY holds the flash and CRACK forks it.
  int flash = hit > 130 - k[1] ? (hit > 236 || hit < 212 ? hit : hit / 3) * (big ? 4 : 2) / 4 : 0;
  int size = 60 + k[2] / 8, x = row_ == KICK                    ? 122
                                : row_ == SNARE || row_ == CLAP ? 66
                                                                : 28 + row_ * 53 % 190;
  for (int i = 0; i < 8; i++) {
    ink[i] = inks[2 * THUNDER][i];
    ink[i].top = blend(ink[i].top, RGB(150, 130, 230), flash >> 4);
    ink[i].low = blend(ink[i].low, RGB(255, 200, 190), flash >> 5);
  }
  sky(ink, 137);
  depth(2);
  plate(2 * THUNDER, ink, -20, 137);
  static const uint16_t cloud[3][3] = {{RGB(232, 138, 118), RGB(122, 92, 134), RGB(52, 50, 98)},
                                       {RGB(150, 104, 146), RGB(70, 64, 118), RGB(30, 32, 72)},
                                       {RGB(84, 76, 130), RGB(34, 36, 80), RGB(10, 14, 36)}};
  for (int i = 0; i < 3; i++) {
    uint16_t lit[3];
    for (int n = 0; n < 3; n++) lit[n] = blend(cloud[i][n], RGB(226, 214, 255), flash >> (4 + n));
    bank(CEILING, 34 - i * 18, 0, 15 - i, 21000000u + i * 7000000u, timeNow * (70000u + i * 110000u), lit,
         26);
    depth(4);
    if (!i && flash) {
      glow(x, 34, 50 + flash / 6, RGB(200, 180, 255), flash / 14);
      if (big)
        for (int n = 0; n < 1 + k[2] / 50; n++)
          bolt(clamp(x + n * 74 - (n & 2) * 70, 8, 232), 26, n ? 70 + size / 4 : 80,
               (unsigned)looks[bus].at + n * 40, n ? 0 : 2 + (hit > 200),
               hit > 90 ? WHITE : RGB(190, 170, 255));
    }
  }
  int drops = 26 + k[3] / 2;
  for (int i = 0; i < drops; i++) {
    int y = 30 + (i * 37 + timeNow / 4) % 106, u = (i * 89 + 31) % 280 - y / 3;
    for (int n = 0; n < 9; n++) veil(u - n / 3, y + n, 1, RGB(210, 220, 255), 5 + i % 3 * 3);
  }
  for (int i = 0; i < 8; i++) {
    ink[i] = inks[2 * THUNDER + 1][i];
    ink[i].top = blend(ink[i].top, RGB(230, 226, 255), i < 5 ? flash >> 4 : flash >> 6);
  }
  plate(2 * THUNDER + 1, ink, -20, 139);
  mirror(139, 220, 20, RGB(10, 16, 42), 9, 50);
  if (flash)
    glitter(x, 141, 214, 14, RGB(236, 226, 255), flash / 11);
  for (int i = 0; i < 18 + k[3] / 8; i++) {  // rain meets the lake
    unsigned h = scatter(i + (int)(timeNow / 380 + i * 7 % 13) * 31);
    int age = (int)((timeNow + (unsigned)(i * 7 % 13) * 380) % 380), y = 146 + h % 66;
    ring(h / 97 % 240, y, 1 + age * (y - 120) / 2600, age * (y - 120) / 11000, RGB(170, 184, 232),
         14 - age / 30);
  }
  plate(2 * THUNDER + 1, ink, 139, 220);
}
static void earthScene(int bus, const int *k) {
  const Ink *ink = inks[2 * EARTH];
  static const uint8_t radius[] = {142, 138, 119, 116, 98, 95};
  static const uint16_t tone[][2] = {
      {RGB(48, 30, 40), RGB(24, 14, 26)},    {RGB(170, 96, 60), RGB(92, 46, 44)},
      {RGB(66, 32, 36), RGB(34, 18, 28)},    {RGB(206, 120, 66), RGB(118, 58, 46)},
      {RGB(255, 150, 70), RGB(190, 60, 40)}, {RGB(104, 48, 44), RGB(52, 22, 34)}};
  int hit = lookAt(bus), reach[6];
  sky(ink, 150);
  glow(121, 46, 88, RGB(255, 246, 200), 13 + hit / 40);
  plate(2 * EARTH, ink, -20, 220);
  for (int i = 0; i < 13; i++) {
    unsigned a = (unsigned)(i * 17 - 102) * 6835652u;  // hundredths of a radian
    int x = 120 + (sine(a) * 152 >> 15), y = 207 - (sine(a + 0x40000000u) * 140 >> 15);
    if (i != 6)
      firAt(x, y + 3, 14 + (i * 29) % 21, tone[0][0]);
  }
  // The swell starts at the core and fades towards the surface. WUB rocks it.
  int wub = (sine(lfoPhase * 8) * k[1] >> 15) * (hit > 0 || level[bus] > 200) / 24;
  int swell = hit * (3 + k[0] / 12) / 256 + wub;
  for (int i = 0; i < 6; i++) reach[i] = radius[i] + (i < 2 ? 0 : swell * (150 - radius[i]) / 100);
  for (int y = 58; y < 220; y++) {
    int dy = magnitude(204 - y);
    for (int i = 0; i < 6; i++) {
      int r = reach[i];
      if (dy > r)
        break;
      int w = root(r * r - dy * dy) * (r + 12) / r;
      put(120 - w, y, 2 * w + 1, grade(tone[i][0], tone[i][1], (y - 204 + r) * 256 / (r + 10), y));
    }
  }
  for (int i = 0; i < 66; i++) {  // stones and crystals ride on their own stratum
    static const uint8_t at[] = {127, 107, 131};
    int turn = (i * 71) % 220 - 110 + wavy(500000u + (unsigned)(i % 3) * 90000u, 0, k[2] / 3);
    unsigned a = (unsigned)turn * 6835652u;
    int d = at[i % 3] + (i * 5 % 9) - 4 + (i % 3) * swell / 4;
    int x = 120 + (sine(a) * (d + 12) >> 15), y = 204 - (sine(a + 0x40000000u) * d >> 15);
    if (i % 9 == 0)
      for (int n = -3; n < 4; n++) {
        int w = (4 - magnitude(n)) / 2;
        put(x - w, y + n, w + 1, hit > 180 ? WHITE : RGB(150, 240, 216));
        put(x + 1, y + n, w, RGB(62, 142, 150));
      }
    else
      veil(x, y, 2 + i % 5, i % 4 ? RGB(255, 210, 140) : RGB(20, 10, 20), 14);
  }
  // Fractures carry the heat outwards as the bass moves.
  int grit = k[3] / 40, shake = hit * k[3] >> 13;
  for (int i = 0; i < 9; i++) {
    int x = 120 + (i - 4) * 25;
    for (int j = 0; j < 6; j++) {
      int y = 94 + (i - 4) * (i - 4) * 2 + j * 9;
      int next = x + (4 - i) * 2 + ((i * 37 + j * 17) % 13) - 6 + ((i + j) & 1 ? shake : -shake);
      int hot = j * 44 + hit / 2 + (sine(timeNow * 1500000u + i * 900000000u - j * 500000000u) >> 10);
      shard(x, x + 1 + grit, y, next, next + 1 + grit, y + 9,
            hot > 230   ? RGB(255, 236, 160)
            : hot > 160 ? RGB(255, 168, 70)
            : hot > 90  ? RGB(226, 82, 42)
                        : RGB(40, 16, 26));
      x = next;
    }
  }
  // The core boils: plates of heat slide over each other and break at the rim.
  static const uint16_t core[] = {RGB(96, 22, 36),   RGB(170, 38, 36),   RGB(232, 78, 38),  RGB(255, 134, 48),
                                  RGB(255, 190, 84), RGB(255, 232, 150), RGB(255, 252, 226)};
  unsigned heat[96];
  for (int i = 0; i < 96; i++)
    heat[i] = swapped(blend(core[i >> 4], core[clamp((i >> 4) + 1, 0, 6)], (i & 15) * 2));
  int size = 73 + swell * 80 / 100, fall = (200 << 10) / (size * size);
  unsigned t = timeNow * 260000u;
  for (int y = 204 - size; y < 220; y++) {
    uint16_t *p = row(y);
    if (!p)
      continue;
    int dy = y - 204, w = root(size * size - dy * dy) * (size + 12) / size;
    unsigned warp = (unsigned)sine(y * 90000000u + t * 3) * 14000u;
    for (int x = clamp(120 - w, cutL, cutR) & ~1; x < 120 + w && x < cutR; x += 2) {
      int dx = (x - 120) * size / (size + 12);
      unsigned a = (unsigned)x * 72000000u + warp,
               b = (unsigned)y * 98000000u + (unsigned)sine((unsigned)x * 61000000u - t * 2) * 14000u;
      int cell = magnitude(sine(a + t) + sine(b - t)) >> 8;  // dark where two swirls part
      int s = 292 - ((dx * dx + dy * dy) * fall >> 10) - (cell < 70 ? 70 - cell : 0) + (cell >> 2) + hit / 5;
      unsigned c = heat[clamp(s >> 2, 0, 95)];
      if (x >= cutL)
        p[x >> view.half] = c;
      if (x + 1 < cutR && !view.half)
        p[x + 1] = heat[clamp((s + 2) >> 2, 0, 95)];
    }
  }
  glow(120, 204, 122, RGB(255, 140, 60), 6 + hit / 22 + clamp(wub, 0, 6));
  motes(16 + hit / 16, 26, 90, 120, RGB(255, 220, 140), 16);
}
static void balloon(int x, int y, int r, int burn) {
  static const uint8_t wide[] = {66, 60, 46, 31, 13};
  static const uint16_t tone[][2] = {{RGB(70, 24, 40), RGB(50, 20, 44)},
                                     {RGB(250, 96, 62), RGB(176, 40, 58)},
                                     {RGB(255, 246, 222), RGB(214, 164, 142)},
                                     {RGB(255, 196, 80), RGB(214, 112, 60)},
                                     {RGB(250, 96, 62), RGB(176, 40, 58)}};
  int end = r * 5 / 4;
  for (int v = -r; v <= end; v++) {
    int w = v < r * 3 / 8 ? root(r * r - v * v)
                          : r * 59 / 64 - (v - r * 3 / 8) * (r * 59 / 64 - r / 5) / (end - r * 3 / 8);
    for (int i = 0; i < 5; i++) {
      int u = w * wide[i] / 64 + !i;
      // The envelope glows from the burner upwards.
      unsigned c = grade(tone[i][0], tone[i][1], (v + r) * 128 / r, y + v);
      put(x - u, y + v, 2 * u + 1,
          i && burn ? blend(c & 0xffff, RGB(255, 236, 150), burn * (v + r) / (r * 20)) : c);
    }
    veil(x + w / 3, y + v, w * 2 / 3, RGB(70, 20, 70), 7);
    veil(x - w * 3 / 4, y + v, w / 4, RGB(255, 255, 240), v < 0 ? 9 : 3);
  }
  if (r > 20)  // a braid follows the envelope as the canopy swells
    for (int i = -3; i <= 3; i++) {
      int u = x + i * r / 4, v = y + r / 5 - i * i / 2;
      shard(u, u, v - 5, u - 4, u + 4, v, tone[0][0]);
      shard(u - 4, u + 4, v, u, u, v + 5, tone[0][0]);
      oval(u, v, 2, 2, RGB(255, 246, 222));
    }
  for (int n = 0; n <= r / 3; n++) {
    put(x - r / 5 + n / 4, y + end + n, 1, tone[0][0]);
    put(x + r / 5 - n / 4, y + end + n, 1, tone[0][0]);
  }
  if (burn > 40 && r > 12) {
    shard(x, x, y + end - burn / 24, x - 1, x + 1, y + end + 4, RGB(255, 244, 190));
    glow(x, y + end, r / 2 + 4, RGB(255, 200, 90), burn / 14);
  }
  for (int n = 0; n <= r / 4; n++)
    put(x - r / 7, y + r * 25 / 16 + n, r / 3 + 1, r > 20 && n == 3 ? RGB(255, 196, 80) : RGB(84, 44, 48));
}
static void airScene(int bus, const int *k) {
  static int height[5] = {48 * 16, 62 * 16, 46 * 16, 70 * 16, 74 * 16};
  static const uint8_t size[] = {34, 14, 12, 9, 10}, at[] = {0, 58, 56, 94, 96};
  static const uint16_t cloud[6][3] = {{RGB(255, 250, 236), RGB(236, 232, 226), RGB(170, 208, 214)},
                                       {RGB(255, 244, 222), RGB(246, 226, 208), RGB(180, 204, 210)},
                                       {RGB(255, 246, 228), RGB(250, 222, 200), RGB(154, 190, 204)},
                                       {RGB(255, 250, 238), RGB(244, 212, 196), RGB(122, 170, 192)},
                                       {RGB(255, 252, 244), RGB(226, 200, 200), RGB(88, 144, 176)},
                                       {RGB(255, 255, 250), RGB(196, 190, 204), RGB(52, 104, 146)}};
  int hit = lookAt(bus), n = players[bus].n, loud = clamp(level[bus] / 24, 0, 40);
  unsigned drift = timeNow * 45000u;
  sky(inks[2 * AIR], 200);
  depth(1);
  glow(176, 34, 96, RGB(255, 244, 196), 17);
  plate(2 * AIR, inks[2 * AIR], -20, 220);
  bank(PUFFS, 128, 146, 11, 34000000u, drift, cloud[1], 24);
  for (int i = 4; i >= 0; i--) {
    depth(i ? 3 : 5);
    // Each balloon follows one held note. With none it settles lower down.
    int note = looks[bus].note, goal = 84 + i * 3;
    if (i < n)
      note = players[bus].h[i].note;
    if (note >= CHROMA)
      note = (note - CHROMA) * 7 / 12;
    if (n || loud > 3)
      goal = 78 - clamp(note - 10, 0, 40) - (k[0] - 64) / 8 - (i ? i * 5 : 0);
    goal = i ? clamp(goal, 14, 96) : clamp(goal, 38, 62);
    goal += (sine(timeNow * (900000u + i * 170000u)) * (2 + k[2] / 24) >> 15);
    height[i] += (goal * 16 - height[i]) / 7;
    int side = i & 1 ? 1 : -1, x = 120 + (i ? side * at[i] * (70 + k[1]) / 160 : 0) +
                                   (sine(timeNow * (400000u + i * 90000u)) * k[2] >> 15) / 12;
    balloon(x, height[i] / 16, size[i] + (i ? 0 : hit / 90), i < n || !i ? hit : 0);
  }
  bank(PUFFS, 142, 166, 12, 27000000u, drift * 2 + 900000000u, cloud[2], 26);
  depth(8);
  plate(2 * AIR + 1, inks[2 * AIR + 1], -20, 220);
  for (int i = 0; i < 3; i++)
    bank(PUFFS, 162 + i * 25, i == 2 ? 240 : 206 + i * 25, 15 + i * 4, 21000000u - i * 5000000u,
         drift * (3 + i * 2) + i * 1300000000u, cloud[3 + i], 30 + i * 6);
  for (int i = 0; i < k[3] / 8; i++) {  // SHIMMER catches the light
    int on = (int)((timeNow / 90 + i * 5) % 16);
    if (on < 3)
      shine((i * 83 + 29) % 240, (i * 47 + 13) % 100, on, WHITE);
  }
}
static void meadow(int y0, const uint16_t *tone, unsigned gust, int path);
static void spaceScene(int bus, const int *k) {
  int hit = lookAt(bus), step = arpAt[bus] & 7;
  const uint8_t *arp = patchOf(bus, SPACE)->v + P_ARP;
  int speed = 1 + arp[1];
  static const uint16_t band[] = {RGB(255, 206, 140), RGB(250, 150, 104), RGB(255, 226, 180),
                                  RGB(232, 100, 78),  RGB(255, 176, 110), RGB(196, 66, 74),
                                  RGB(250, 150, 104), RGB(255, 206, 140)};
  sky(inks[2 * SPACE], 146);
  glow(44 + wavy(60000u, 0, 20), 84, 70, RGB(200, 60, 140), 13);
  glow(200 + wavy(50000u, 900000000u, 20), 26, 66, RGB(50, 120, 200), 13);
  stars(clamp(20 + k[3] * 2, 0, 200), 126);  // STARS fills the sky
  {                                          // SPEED: a comet, faster as the notes run faster
    int cx = (int)((timeNow * (unsigned)speed / 9) % 400) - 50, cy = 4 + cx / 9;
    for (int t = 0; t < 16 + speed * 4; t++)
      veil(cx - t * 2, cy - t / 4, 2, t < 4 ? WHITE : RGB(255, 190, 150), 32 - t);
  }
  glow(36, 34, 13, RGB(255, 200, 130), 14);
  oval(36, 34, 5, 5, RGB(255, 214, 150));
  oval(38, 35, 3, 3, RGB(206, 130, 100));
  glow(120, 66, 72, RGB(255, 140, 96), 12 + hit / 30);
  for (int pass = 0; pass < 2; pass++) {
    // The far half of the ring, the planet, then the near half.
    for (int x = 30; x < 211; x += 2) {
      int u = x - 120, mid = 66 - u * 27 / 64, out = root(90 * 90 - u * u) * 17 / 90,
          in = magnitude(u) < 60 ? root(60 * 60 - u * u) * 17 / 90 : 0;
      for (int d = in; d <= out; d++) {
        int inner = in ? 60 : magnitude(u), far = inner + (90 - inner) * (d - in) / (out - in + 1);
        if (far > 73 && far < 77)
          continue;  // the gap
        unsigned c = far > 86   ? RGB(150, 84, 96)
                     : far > 77 ? RGB(255, 218, 160)
                     : far > 67 ? RGB(236, 154, 116)
                                : RGB(170, 92, 100);
        veil(x, pass ? mid + d : mid - d, 2, c, pass ? 28 : u > 20 && u < 70 ? 7 : 19);
      }
    }
    if (pass)
      break;
    unsigned spin = timeNow * 160000u;
    for (int v = -42; v <= 42; v++) {
      uint16_t *p = row(66 + v);
      int w = root(42 * 42 - v * v);
      if (!p)
        continue;
      for (int x = clamp(120 - w, cutL, cutR); x <= 120 + w && x < cutR; x += 1 + view.half) {
        int u = x - 120, bulge = w ? u * 64 / w : 0;
        // Weather: the bands lean with the axis, curve over the globe and swirl as it turns.
        int storm =
            sine((unsigned)(bulge * (90 + bulge * bulge / 60)) * 330000u + spin + (unsigned)v * 70000000u) *
                3 >>
            15;
        int lat = (v + u * 15 / 100 + 60) * 16 - u * u / 20 + storm * 12, n = lat >> 7 & 7;
        unsigned c = blend(band[n], band[(n + 1) & 7], clamp((lat & 127) - 80, 0, 32));
        int dark = (u * 5 + v * 4 + (u * u + v * v) / 14 - 34) / 7 + (x + v & 1) * 2;
        c = blend(c, RGB(44, 16, 56), clamp(dark, 0, 27));
        if (u * 5 + v * 4 < -190 && u * u + v * v > 1300)
          c = blend(c, WHITE, 14);
        p[x >> view.half] = c >> 8 | c << 8;
      }
    }
  }
  for (int i = 0; i < 8; i++) {
    int u = i * 21 - 74, x = 120 + u, y = 66 - u * 27 / 64 + root(84 * 84 - u * u) * 15 / 84 + 1;
    int on = i == step && hit ? 1 + hit / 48 : 0;
    oval(x, y, 2 + on, 2 + on, RGB(70, 26, 60));
    oval(x, y, 1 + on, 1 + on, on ? WHITE : RGB(255, 226, 160));
    if (on)
      glow(x, y, 10 + hit / 12, RGB(255, 236, 190), hit / 12);
  }
  {  // ORBIT: a moon circles the planet on a path of its own
    unsigned a = timeNow * (unsigned)speed * 600000u + (unsigned)arp[0] * 500000000u;
    int wide = 58 + arp[0] * 4, high = 6 + arp[0] * 3, mx = 120 + (sine(a) * wide >> 15),
        my = 66 + (sine(a + 0x40000000u) * high >> 15) - (sine(a) * arp[0] >> 13);
    if (sine(a + 0x40000000u) > 0 || magnitude(mx - 120) > 48) {
      glow(mx, my, 10, RGB(180, 220, 255), 12);
      oval(mx, my, 3, 3, RGB(96, 120, 170));
      oval(mx - 1, my - 1, 2, 2, RGB(236, 246, 255));
    }
  }
  // PULL draws shooting stars down out of the dark.
  int fall = (int)((timeNow / 12) % 512), pull = k[2];
  if (pull > 6 && fall < 256)
    for (int n = 0; n < 24; n++)
      veil(60 + (int)(scatter((int)(timeNow / 6144)) % 100) + (fall * pull >> 8) - n, (fall * pull >> 8) - n,
           2, WHITE, 30 - n);
  depth(3);
  plate(2 * SPACE + 1, inks[2 * SPACE + 1], -20, 146);
  // We glide low over a cratered moon, a little faster with the tempo and with every note.
  uint16_t dust[] = {RGB(58, 26, 68), RGB(98, 46, 86), RGB(158, 82, 108), RGB(232, 142, 128)};
  for (int i = 1; i < 4; i++) dust[i] = blend(dust[i], RGB(255, 190, 150), hit * i >> 7);
  unsigned angle = turning((unsigned)(bpm() * 7 + hit * 3)), roll = angle >> 14;
  meadow(146, dust, angle * 790u, 0);
  for (int i = 79; i >= 0; i--) {
    int z = i * 8 + 7 - (int)(roll & 7), d = 4400 / (z + 38), side = 34 / d + 1,
        dim = clamp(24 - d / 2, 0, 24);
    unsigned ground = RGB(132, 66, 98);
    for (int n = -side; n <= side; n++) {
      unsigned h = scatter((int)((roll >> 3) + i) * 32 + n);
      int r = (int)(12 + (h >> 10 & 31)) * d / 60, y = 143 + d,
          x = 120 + n * 4 * d + ((int)(h & 255) - 128) * d / 64;
      if ((h >> 16 & 7) > 1 || r < 4) {  // loose stones, each with its shadow
        veil(x, y, 1 + d / 30, RGB(255, 186, 160), 6 + d / 6);
        veil(x + 1 + d / 30, y, 1 + d / 20, RGB(20, 8, 36), 6 + d / 6);
        continue;
      }
      // Light from the left: a bright lip, shade under it, and the far wall catching the sun.
      int tall = r / 3 + 1, lip = r / 9 + 1;
      for (int v = -tall; v <= tall; v++) {
        int w = root((tall * tall - v * v) * 64 + 40) * r / (tall * 8),
            in = w - lip - (magnitude(v) == tall) * r;
        put(x - w, y + v, 2 * w + 1, blend(v < 0 ? RGB(206, 116, 120) : RGB(250, 170, 144), ground, dim));
        if (in <= 0)
          continue;
        put(x - in, y + v, 2 * in + 1, blend(RGB(40, 16, 56), ground, dim));
        put(x - in / 5 + v, y + v, in + in / 5 - v + 1, blend(RGB(86, 38, 80), ground, dim));
        put(x + in * 3 / 5, y + v, in - in * 3 / 5 + 1, blend(RGB(170, 88, 108), ground, dim));
      }
    }
  }
}
static void rainScene(int bus, const int *k) {
  static struct {
    unsigned at;
    int x, y, r;
  } rings[6];
  static int next, seen, owner = -1;
  static const uint8_t where[8][3] = {{60, 142, 30},  {150, 134, 22}, {184, 146, 26}, {92, 146, 34},
                                      {120, 138, 46}, {36, 133, 20},  {206, 135, 24}, {150, 152, 18}};
  static const uint16_t cloud[2][3] = {{RGB(226, 238, 232), RGB(150, 190, 196), RGB(120, 172, 184)},
                                       {RGB(170, 204, 208), RGB(86, 134, 154), RGB(52, 100, 126)}};
  int hit = lookAt(bus);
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
  sky(inks[2 * RAIN], 101);
  depth(2);
  glow(166, 40, 84, RGB(255, 250, 220), 17);
  bank(CEILING, 34, 0, 9, 23000000u, timeNow * 90000u, cloud[0], 10);
  bank(CEILING, 4, 0, 14, 17000000u, timeNow * 150000u, cloud[1], 26);
  oval(166, 40, 24, 24, RGB(255, 251, 230));
  bank(PUFFS, 60, 66, 7, 26000000u, timeNow * 110000u, cloud[0], 9);
  plate(2 * RAIN, inks[2 * RAIN], -20, 220);
  mirror(101, 123, 16, RGB(28, 96, 116), 6, 40);
  depth(5);
  plate(2 * RAIN + 1, inks[2 * RAIN + 1], -20, 123);
  int lamp = 15 + wavy(3100000u, 0, 2) + hit / 40;
  oval(97, 112, 2, 3, RGB(255, 226, 140));
  glow(97, 112, 34, RGB(255, 190, 90), lamp);
  mirror(123, 220, 18, RGB(12, 58, 80), 4, 46);
  glitter(97, 126, 176, 7, RGB(255, 206, 120), lamp + 4);
  depth(2);
  glitter(166, 128, 212, 16, RGB(255, 252, 230), 15);
  for (int i = 0; i < 6; i++)
    if (rings[i].at) {
      int age = (int)(timeNow - rings[i].at), life = 500 + k[1] * 8;
      if (age > life || age < -1) {
        rings[i].at = 0;
        continue;
      }
      int r = 3 + rings[i].r * age / life * (64 + k[2] / 2) / 64, x = rings[i].x, y = rings[i].y;
      for (int n = 0; n < 3; n++)
        if (r > n * 5)
          ring(x, y, r - n * 5, (r - n * 5) * 28 / 100 + 1, RGB(255, 253, 236), 30 - age * 28 / life - n * 5);
      if (age < 260)  // the crown
        for (int n = -3; n <= 3; n++)
          put(x + n * (3 + age / 40), y - (260 - age) * age / 1300 + n * n, 2, WHITE);
    }
  depth(5);
  plate(2 * RAIN + 1, inks[2 * RAIN + 1], 123, 220);
  int drops = 24 + k[3] * 3 / 4;
  for (int i = 0; i < drops; i++) {
    int near = i % 4, y = (int)((i * 37 + timeNow * (24 + k[0] / 4 + near * 8) / 90) % 250) - 24,
        x = (i * 89 + 31) % 300 - y / 3;
    for (int n = 0; n < 7 + near * 2 + k[0] / 16; n++)
      veil(x - n / 3, y + n, 1, RGB(240, 252, 250), 8 + near * 3);
  }
}
static void puffAt(int x, int y, int w, int heat) {
  // Ash, lit from the crater underneath and by the sun behind.
  int age = clamp(46 - y, 0, 80) * 32 / 80;
  unsigned top = blend(RGB(150, 62, 72), RGB(74, 34, 62), age), low = blend(heat, RGB(54, 22, 50), age);
  for (int i = 0; i < 3; i++) {
    static const int8_t dx[] = {-7, 7, 0}, dy[] = {2, 3, -4};
    int u = x + dx[i] * w / 16, v = y + dy[i] * w / 16, r = w * (i == 2 ? 11 : 9) / 16;
    for (int n = -r; n <= r; n++) {
      int s = root(r * r - n * n);
      put(u - s, v + n, 2 * s + 1, grade(top, low, (n + r) * 128 / r, v + n));
      veil(u - s, v + n, s / 3, RGB(255, 170, 110), n < 0 ? 11 : 4);
    }
  }
}
// Rock floats on fire. The crust splits along the lines where two slow swirls meet, and every
// split shows how hot it is underneath. heat widens them.
static void lava(int heat) {
  static const uint16_t hot[] = {RGB(24, 11, 24),    RGB(38, 15, 27),   RGB(70, 20, 30),   RGB(126, 30, 32),
                                 RGB(190, 46, 30),   RGB(236, 86, 34),  RGB(255, 138, 44), RGB(255, 190, 78),
                                 RGB(255, 232, 146), RGB(255, 252, 220)};
  unsigned flow = turning(26000u + (unsigned)heat * 260u), glowing[72];
  for (int i = 0; i < 72; i++)
    glowing[i] = swapped(blend(hot[i >> 3], hot[clamp((i >> 3) + 1, 0, 9)], (i & 7) * 4));
  for (int y = 118; y < 220; y += 2) {
    uint16_t *p[2];  // each cell is two pixels square
    int l[2], r[2];
    for (int i = 0; i < 2; i++) p[i] = row(y + i), l[i] = cutL, r[i] = cutR;
    if (!p[0])
      continue;
    int d = y - 96, z = 60000 / d, bend = sine((unsigned)y * 34000000u) * 14 >> 15;
    unsigned v = (unsigned)z * 1700000u + flow, across = (unsigned)z * 30000u;
    unsigned a = (unsigned)(-120 - bend - pan) * across;
    unsigned pull = (unsigned)sine(v * 2) * 26000u;
    for (int x = 0; x < 240; x += 2, a += across * 2) {
      if (x + 2 < l[0] || x > r[0])
        continue;
      int s = magnitude(sine(a * 2 + pull) + sine(v * 3 + (unsigned)sine(a + v) * 30000u)) >> 6;
      // The river runs down the middle and cools towards its banks.
      int mid = magnitude(x - 120 - bend - pan) * 256 / (34 + d);
      int t = (heat + 356 - mid / 3 - s) * 5 / 8 + (int)(scatter(x * 5 + y) & 7);
      unsigned c = glowing[clamp(t >> 2, 0, 71)];
      for (int i = 0; i < 4; i += 1 + view.half * 3)
        if (p[i >> 1] && x + (i & 1) >= l[i >> 1] && x + (i & 1) < r[i >> 1])
          p[i >> 1][(x + (i & 1)) >> view.half] = c;
    }
  }
}
static void fireScene(int bus, const int *k) {
  int hit = lookAt(bus), loud = clamp(level[bus] / 40, 0, 256), heat = clamp(hit / 2 + loud / 3, 0, 160);
  const Ink *ink = inks[2 * FIRE];
  sky(ink, 130);
  depth(1);
  glow(120, 62, 116, RGB(255, 170, 80), 13 + hit / 40);
  plate(2 * FIRE, ink, -20, 220);
  depth(4);
  for (int i = 11; i >= 0; i--) {  // the plume climbs, opens out and leans on the wind
    int rise = (int)((timeNow / 24 + i * 11) % 132), w = 10 + rise / 4 + k[1] / 12 + hit / 40;
    puffAt(120 + rise * rise / 260 + wavy(300000u, i * 750000000u, 3 + rise / 12 + k[2] / 16),
           50 - rise * 3 / 4, w, heat > 60 ? RGB(255, 150, 70) : RGB(220, 86, 60));
  }
  glow(120, 52, 46 + hit / 7, RGB(255, 206, 100), 13 + hit / 14);
  lava(heat);
  plate(2 * FIRE + 1, inks[2 * FIRE + 1], -20, 220);
  // Rivers of it come down the cone. Brighter surges run along them.
  static const int8_t lean[] = {-52, -13, 21, 60}, start[] = {-11, -3, 5, 12};
  for (int i = 0; i < 4; i++)
    for (int y = 57; y < 136; y++) {
      int d = y - 57,
          x = 120 + start[i] + lean[i] * d * (40 + d) / 9000 +
              (sine((unsigned)d * (90000000u + i * 29000000u) + i * 900000000u) * (2 + d / 22) >> 15) +
              (sine((unsigned)d * (37000000u + i * 11000000u) + i * 1500000000u) * 6 >> 15) * d / 79;
      int w = 2 + (i & 1) + d / 24,
          surge = sine((unsigned)d * 90000000u - timeNow * (1100000u + i * 130000u) + i * 800000000u) >> 8;
      surge += heat;
      veil(x - w - 1, y, 2 * w + 3, RGB(255, 84, 40), 9 + heat / 16);
      put(x - w / 2 - 1, y, w + 2, RGB(206, 50, 34));
      put(x - w / 2, y, w, surge > 40 ? RGB(255, 176, 70) : RGB(246, 100, 40));
      if (surge > 90)
        put(x - w / 4, y, 1 + w / 2, RGB(255, 246, 190));
    }
  glow(120, 134, 84, RGB(255, 110, 40), 9 + heat / 14);
  // Bombs arc out of the crater and trail behind themselves.
  for (int i = 0; i < 20 + k[3] / 4; i++) {
    unsigned h = scatter(i);
    int life = 900 + (h & 511), age = (int)((timeNow + h) % (unsigned)life),
        force = (hit > 20 ? 150 : 96) + k[0] / 3;
    if (hit > 20 && i & 1)
      age = (int)(timeNow - looks[bus].at) + (int)(h >> 12 & 63);
    for (int n = 0; n < 4; n++) {
      int t = (age - n * 22) / 8;
      if (t < 0)
        break;
      int x = 120 + ((int)(h >> 6 & 127) - 63) * t * force / 11000,
          y = 54 - (40 + (int)(h >> 14 & 63)) * t * force / 10000 + t * t / 74;
      if (y < 132)
        veil(x, y, n ? 1 : 2, n < 2 ? RGB(255, 246, 190) : RGB(255, 130, 50), 32 - n * 8);
    }
  }
  motes(26 + heat / 5, 34, -20, 236, RGB(255, 196, 96), 20);
}
// A field in perspective with the wind going over it in waves. SUN's stands in rows with a path between.
static void meadow(int y0, const uint16_t *tone, unsigned gust, int path) {
  unsigned shade[48];
  for (int i = 0; i < 48; i++) shade[i] = swapped(blend(tone[i >> 4], tone[(i >> 4) + 1], (i & 15) * 2));
  unsigned blade = 1;
  for (int y = y0; y < 220; y++) {
    uint16_t *p = row(y);
    if (!p)
      continue;
    int d = y - y0 + 7, z = 30000 / d, near = d > 32 ? 32 : d;
    unsigned v = (unsigned)z * 1900000u;
    int trail = 128 + pan - z / 40 + (sine((unsigned)z * 1200000u) * d >> 16), width = d / 3 + 2;
    int swirl = sine(v * 2 + gust * 2) >> 9, s = 0;
    for (int x = cutL & ~3; x < cutR; x += 1 + view.half) {
      if (!(x & 3)) {
        int u = (x - 120) * z >> 6;
        s = (path ? 116 : 104) + swirl + (sine(v + (unsigned)u * 1500000u + gust) >> 8);
        s += (sine((unsigned)u * (path ? 23000000u : 5000000u) + (path ? 0 : v * 3)) >> (path ? 9 : 10)) *
                 near / 20 -
             d / 2;
      }
      if (x < cutL)
        continue;
      blade = blade * 1664525u + 1013904223u;
      int off = path ? magnitude(x - trail) - (int)(blade >> 30) : width;
      if (off < width) {
        unsigned c = blend(tone[4], tone[5], clamp((x - trail + width) * 16 / width - 4, 0, 32));
        p[x >> view.half] = c >> 8 | c << 8;
      } else
        p[x >> view.half] = shade[clamp((s + (int)(blade >> 26) * near / 24) * 3 >> 4, 0, 47)];
    }
  }
}
static void sunScene(int bus, const int *k) {
  int hit = lookAt(bus), n = players[bus].n, swell = hit / 40 + (k[2] * (wavy(1400000u, 0, 64) + 64) >> 11);
  sky(inks[2 * SUN], 140);
  unsigned spin = turning(60000u + (unsigned)(level[bus] > 300) * 160000u);
  for (int i = 0; i < 14; i++) {
    unsigned a = spin + i * 306783378u, b = a + 80000000u + (i & 1) * 50000000u;
    triangle(120, 66, 120 + (sine(a) * 220 >> 15), 66 + (sine(a + 0x40000000u) * 220 >> 15),
             120 + (sine(b) * 220 >> 15), 66 + (sine(b + 0x40000000u) * 220 >> 15), RGB(255, 226, 140),
             7 + (i & 1) * 4 + hit / 50);
  }
  glow(120, 66, 118, RGB(255, 236, 160), 20 + hit / 30);
  for (int v = -50 - swell; v <= 50 + swell; v++) {
    int r = 50 + swell, w = root(r * r - v * v);
    put(120 - w, 66 + v, 2 * w + 1,
        grade(RGB(255, 250, 214), RGB(255, 142, 76), (v + r) * 128 / r - k[0] / 2 + 24, v));
  }
  for (int y = 40; y < 118; y++)  // HAZE gathers over the lower half of the sun
    veil(0, y, 240, RGB(255, 176, 100), (y - 40) * (24 + k[1]) / 560 + (y & 1));
  depth(2);
  plate(2 * SUN, inks[2 * SUN], -20, 220);
  static const uint16_t wheat[] = {RGB(92, 40, 34),    RGB(190, 92, 44),   RGB(248, 172, 76),
                                   RGB(255, 226, 140), RGB(255, 214, 140), RGB(206, 118, 70)};
  depth(5);
  meadow(136, wheat, timeNow * 700000u + hit * 1000000u, 1);
  plate(2 * SUN + 1, inks[2 * SUN + 1], -20, 220);
  // One window for each key you hold, and smoke from the chimney.
  for (int i = 0; i < 3; i++) {
    static const int8_t at[] = {-23, -7, 15};
    int x = 112 + at[i], lit = n > i || (hit > 120 && looks[bus].note % 3 == i);
    shard(x, x + 10, 109, x, x + 10, 123, RGB(40, 18, 24));
    shard(x + 2, x + 8, 111, x + 2, x + 8, 121, lit ? RGB(255, 246, 190) : RGB(226, 140, 70));
    shard(x + 5, x + 5, 111, x + 5, x + 5, 121, RGB(40, 18, 24));
    glow(x + 5, 116, lit ? 26 : 11, RGB(255, 206, 110), lit ? 20 : 9);
  }
  for (int i = 0; i < 9; i++) {
    int rise = (int)((timeNow / 40 + i * 8) % 72);
    for (int v = -2 - rise / 9; v <= 2 + rise / 9; v++)
      veil(90 + rise / 4 + wavy(900000u, i * 800000000u, rise / 9) - 3 - rise / 9 + magnitude(v) / 2,
           62 - rise + v, 6 + rise / 5 - magnitude(v), RGB(255, 240, 220), 15 - rise / 5);
  }
  motes(14 + k[3] / 3, 14, 20, 200, RGB(255, 250, 200), 20);
}
// A humpback breaches: it climbs out nose first, hangs, and rolls back in. The body is a length of 128 with
// how far the back and the throat stand off its spine at every eighth.
static void whale(int size, int hit) {
  static const uint8_t back[] = {1, 6, 9, 11, 13, 15, 16, 16, 16, 15, 18, 13, 9, 7, 5, 4, 3, 3},
                       throat[] = {2, 10, 15, 18, 20, 20, 18, 16, 13, 11, 9, 7, 6, 5, 4, 3, 3, 3};
  int at = (int)(timeNow * 620000u >> 16), up = sine((unsigned)at * 50000u);
  if (at < 42900) {
    unsigned angle = 0u - 820000000u + (unsigned)at * 37000u;
    int s = sine(angle), c = sine(angle + (1u << 30)), x0 = 14 + at / 900, y0 = 170 - (up * size >> 15);
    for (int y = -size; y <= size; y++)
      for (int x = -size; x <= size; x++) {
        int u = (x * c + y * s) / size >> 8, v = (y * c - x * s) / size >> 8;  // the nose points along u
        int a = 64 - u, b = v - (a - 50) * (a - 50) / 260, m = magnitude(b), f = b - 12;
        if (a < 0 || a > 143)
          continue;
        int i = a >> 3, n = a & 7, top = 0, low = 0, fin = a - 44 - f * (34 + (up >> 11)) / 40;
        if (a < 132) {
          top = (back[i] * (8 - n) + back[i + 1] * n) >> 3;
          low = (throat[i] * (8 - n) + throat[i + 1] * n) >> 3;
        }
        unsigned tone;
        if (f > 0 && f < 38 && magnitude(fin) * 6 < root(f * (38 - f) * 4))
          tone = fin < -2 ? RGB(250, 240, 224) : RGB(166, 186, 196);
        else if (a > 112 + m && a < 128 + m / 2)
          tone = a > 125 + m / 2 ? RGB(150, 190, 204) : RGB(34, 66, 100);
        else if (b < -top || b > low)
          continue;
        else if (b > 4 + a / 12 && a < 76)
          tone = b % 4 ? blend(RGB(255, 240, 220), RGB(150, 170, 186), b + a / 8) : RGB(120, 142, 164);
        else if (magnitude(a - 27) < 2 && magnitude(b - 2) < 2)
          tone = WHITE;
        else
          tone = b < 3 - top ? RGB(172, 208, 214) : blend(RGB(74, 118, 148), RGB(20, 44, 80), b + top);
        put(x0 + x, y0 + y, 1, tone);
      }
  }
  // Water thrown up as it breaks the surface, and again as it falls back.
  int out = at < 24000 ? at - 6000 : at - 29000, x = 14 + at / 900;
  if (out > 0 && out < 18000)
    for (int i = 0; i < 40; i++) {
      unsigned h = scatter(i);
      int t = out / 140, rise = (int)(30 + (h & 63)) * t / 64 - t * t / 150;
      veil(x + ((int)(h >> 8 & 63) - 32) * (40 + t) / 80, 130 - rise, 2 + (h >> 20 & 1), WHITE,
           28 - t / 5 + hit / 40);
    }
}

static void seaScene(int bus, const int *k) {
  int hit = lookAt(bus), loud = clamp(level[bus] / 60, 0, 60);
  int size = clamp(2 + k[1] / 30 + loud / 15, 2, 8), y0 = wavy(1100000u, 0, size) + 6,
      lean = wavy(900000u, 1000000000u, size);
  unsigned drift = turning(30000u + (unsigned)k[3] * 900u);
  static const uint16_t cloud[2][3] = {{RGB(255, 246, 226), RGB(250, 196, 170), RGB(236, 150, 142)},
                                       {RGB(255, 236, 206), RGB(255, 206, 160), RGB(250, 190, 150)}};
  static const uint16_t water[4][3] = {{RGB(150, 208, 204), RGB(70, 146, 164), RGB(36, 104, 134)},
                                       {RGB(140, 206, 208), RGB(44, 118, 146), RGB(20, 74, 108)},
                                       {RGB(120, 196, 206), RGB(26, 90, 124), RGB(12, 48, 82)},
                                       {RGB(96, 176, 196), RGB(16, 62, 98), RGB(6, 26, 54)}};
  sky(inks[2 * SEA], 84);
  depth(2);
  glow(158, 44, 104, RGB(255, 240, 190), 20 + hit / 50);
  bank(PUFFS, 20, 27, 10, 19000000u, timeNow * 60000u, cloud[0], 14);
  oval(158, 44, 28, 28, RGB(255, 248, 220));
  bank(PUFFS, 60, 66, 8, 28000000u, timeNow * 130000u, cloud[1], 12);
  plate(2 * SEA, inks[2 * SEA], -20, 220);
  plate(2 * SEA + 1, inks[2 * SEA + 1], -20, 220);
  {  // the lamp turns
    int s = sine(timeNow * 900000u), end = 37 + (s * 200 >> 15), wide = 3 + (magnitude(s) >> 11);
    for (int i = 1; i < 7; i++)  // it fades with distance
      triangle(37, 26, 37 + (end - 37) * i / 6, 26 - wide * i / 6, 37 + (end - 37) * i / 6,
               26 + (wide + 6) * i / 6, RGB(255, 250, 200), 2);
    glow(37, 26, 18, RGB(255, 236, 160), 14 + (magnitude(s) >> 12));
  }
  mirror(84, 122, 28, RGB(36, 110, 136), 9, 54);
  glitter(158, 85, 118, 12, RGB(255, 250, 214), 26);
  for (int r = 0; r < 4; r++) {
    depth(2 + r * 2);
    if (r == 1 && k[2] > 16)
      whale(58 + k[2] / 5, hit);  // DEPTH: something large rises out of the deep
    int y = 112 + r * r * 7 + r * 13 + wavy(1000000u, r * 1200000000u, size);
    bank(SWELLS, y, 220, 5 + r * 3 + size / 2, 52000000u - r * 10000000u,
         (r & 1 ? drift : 0u - drift) * (unsigned)(2 + r) + r * 700000000u, water[r], 26 + r * 8);
    // Flecks of sky on the faces of the waves. FORCE roughens them.
    for (int i = 0; i < 16 + k[0] / 5; i++) {
      unsigned h = scatter(i + r * 97);
      int u = (int)((h + (drift >> 21) * (unsigned)(r & 1 ? 1 : 239)) % 240),
          v = y + 5 + (h >> 9) % (unsigned)(14 + r * 14);
      int on = sine(h * 16 + timeNow * 1200000u) >> 13;
      veil(u, v, 4 + (h >> 20) % 9 + r * 2, i % 3 ? water[r][0] : cloud[0][1], 6 + on * 2);
    }
    glitter(158 - r * pan * 2 / (2 + r * 2), y + 2, y + 12 + r * 8, 14 + r * 5, RGB(255, 244, 200),
            24 - r * 3);
    if (r)
      continue;
    // The boat rides the swell and leans with it.
    for (int v = 38; v <= 108; v++) {
      int x = (96 - v) * lean / 24, line_ = v + y0;
      if (v >= 96) {
        put(84 + (v - 96) * 11 / 12 + x, line_, 62 - (v - 96) * 21 / 12,
            v == 98 ? RGB(255, 206, 110) : grade(RGB(126, 50, 50), RGB(50, 22, 44), (v - 96) * 21, v));
        continue;
      }
      if (v < 45)
        put(115 + x, line_, 15 - (v - 38) * 2 + wavy(4000000u, v * 400000000u, 1), RGB(236, 78, 66));
      if (v >= 88)
        put(104 + x, line_, 22, RGB(60, 26, 44));
      if (v >= 90 && v < 94)
        put(107 + x, line_, 5, RGB(255, 226, 150));
      put(113 + x, line_, 3, RGB(74, 36, 48));
      if (v >= 46 && v < 88) {
        int full = (v - 46) * (26 + k[0] / 8) / 42 + 1,
            belly = sine((unsigned)(v - 46) * 51130563u) * (2 + size) >> 15;
        put(117 + x, line_, full + belly, grade(RGB(255, 252, 236), RGB(250, 206, 166), (v - 46) * 6, v));
        veil(117 + x + (full + belly) * 2 / 3, line_, (full + belly) / 3 + 1, RGB(214, 120, 110), 10);
      }
      if (v >= 46 && v < 91)
        put(111 - (v - 46) * 23 / 45 + x, line_, (v - 46) * 23 / 45 + 1,
            grade(RGB(250, 104, 76), RGB(196, 50, 64), (v - 46) * 6, v));
    }
    if (hit > 60)
      for (int i = 0; i < 14; i++)
        veil(80 + i * 5, 106 + y0 - hit * (i * 7 % 5 + 2) / 100 - (i % 3) * 3, 2, WHITE, hit / 9);  // spray
  }
}
static void windScene(int bus, const int *k) {
  static const uint8_t mill[4][3] = {{196, 80, 24}, {42, 86, 20}, {228, 96, 13}, {120, 54, 44}};
  static const uint16_t cloud[2][3] = {{RGB(255, 255, 250), RGB(238, 248, 246), RGB(150, 214, 220)},
                                       {RGB(255, 255, 250), RGB(230, 246, 242), RGB(170, 224, 220)}};
  static const uint16_t grass[] = {RGB(16, 78, 82), RGB(42, 136, 104), RGB(136, 200, 104),
                                   RGB(236, 240, 150)};
  int hit = lookAt(bus), loud = clamp(level[bus] / 30, 0, 256), gust = (osc(lfoPhase * 3) >> 9) + 64;
  unsigned spin =
      turning(150000u + (unsigned)loud * 7000u + (unsigned)hit * 4000u + (unsigned)(gust * k[1]) * 110u);
  unsigned blow = timeNow * 900000u;
  sky(inks[2 * WIND], 130);
  glow(214, 4, 110, RGB(255, 255, 220), 15);
  bank(PUFFS, 40, 47, 19, 13000000u, timeNow * 100000u, cloud[0], 26);
  bank(PUFFS, 78, 84, 11, 23000000u, timeNow * 80000u, cloud[1], 16);
  depth(1);
  plate(2 * WIND, inks[2 * WIND], -20, 220);
  depth(4);
  meadow(130, grass, blow, 0);
  plate(2 * WIND + 1, inks[2 * WIND + 1], -20, 144);
  for (int i = 0; i < 4; i++) {
    int x = mill[i][0], y = mill[i][1], r = mill[i][2];
    for (int b = 0; b < 3; b++) {
      unsigned a = (i == 3 ? spin : spin / 2 * 3 + i * 500000000u) + b * 1431655765u;
      int c = sine(a + 0x40000000u), s = sine(a);
#define BX(l, w) x + ((c * (l)-s * (w)) / 100 * r >> 15)
#define BY(l, w) y + ((s * (l) + c * (w)) / 100 * r >> 15)
      triangle(x, y, BX(100, 0), BY(100, 0), BX(30, 14), BY(30, 14), RGB(104, 160, 172), 0);
      triangle(x, y, BX(100, 0), BY(100, 0), BX(28, -5), BY(28, -5), RGB(250, 254, 248), 0);
      if (r > 20)
        triangle(BX(76, 5), BY(76, 5), BX(86, 0), BY(86, 0), BX(76, -1), BY(76, -1), RGB(240, 92, 70), 0);
#undef BX
#undef BY
    }
    oval(x, y, 1 + r / 9, 1 + r / 9, RGB(40, 84, 100));
    oval(x, y, 1 + r / 16, 1 + r / 16, RGB(255, 214, 90));
  }
  for (int i = 0; i < 3 + k[2] / 7; i++) {  // BREATH shows as streaks, longer as GLIDE grows
    int w = 16 + (i * 31) % 30 + k[0] / 4, x = (int)((timeNow / (5 + i % 4) + i * 71) % 340) - 70,
        y = 14 + (i * 43) % 104;
    for (int n = 0; n < 4; n++)
      veil(x + n * w / 4, y + wavy(700000u, n * 500000000u + i, 2), w / 4, WHITE, 6 + n * 6);
  }
  static int kite = 60 * 16;
  int n = players[bus].n, note = n ? players[bus].h[n - 1].note : looks[bus].note;
  if (note >= CHROMA)
    note = (note - CHROMA) * 7 / 12;
  int goal = n || loud > 20 ? clamp(96 - note * 3, 14, 96) : 90;
  kite += (goal * 16 - kite) / (2 + k[0] / 6);
  int kx = 82 + wavy(700000u, 0, 6 + gust * k[1] / 1600), ky = kite / 16 + wavy(1100000u, 500000000u, 3);
  for (int t = 1; t < 48; t++)
    veil(kx + (30 - kx) * t / 48, ky + 6 + (150 - ky - 6) * t * t / 2304, 1, RGB(20, 70, 90), 20);
  for (int t = 0; t < 26; t++) {  // BEND curls the tail
    int tx = kx - 2 - t +
             wavy(2600000u, (unsigned)t * (100000000u + (unsigned)k[3] * 3000000u),
                  1 + k[3] / 12 + t * k[3] / 190);
    put(tx, ky + 7 + t, t % 6 < 3 ? 3 : 2, t % 6 < 3 ? RGB(240, 92, 70) : RGB(255, 246, 220));
  }
  triangle(kx, ky - 11, kx - 8, ky, kx, ky + 9, RGB(255, 118, 78), 0);
  triangle(kx, ky - 11, kx + 8, ky, kx, ky + 9, RGB(255, 210, 90), 0);
  depth(7);
  // Poppies and daisies bow as each gust reaches them, nearest last.
  for (int i = 0; i < 74; i++) {
    unsigned h = scatter(i);
    int y = 138 + i * i * 82 / (73 * 73), d = y - 128, x = (int)(h % 260) - 10, tall = d / 4 + 1, r = d / 17;
    int bow =
        (sine((unsigned)(30000 / (d + 6)) * 1900000u + blow + (h & 0xffffff) * 9) * (2 + k[1] / 32) >> 15) *
            tall / 6 +
        tall / 5;
    for (int v = 0; v < tall; v++) put(x + bow * v / tall, y - v, 1 + d / 60, RGB(20, 84, 78));
    x += bow;
    y -= tall;
    unsigned c = i % 3 == 0 ? RGB(255, 252, 240) : i % 3 == 1 ? RGB(246, 84, 66) : RGB(255, 190, 70);
    oval(x, y, r + 1, r * 3 / 4, c);
    veil(x - r, y + r / 2, 2 * r + 1, RGB(120, 20, 60), r > 1 ? 11 : 0);
    if (r > 1)
      oval(x, y - r / 4, r / 3, r / 4, i % 3 ? RGB(60, 24, 50) : RGB(255, 190, 60));
  }
}
static void iceScene(int bus, const int *k) {
  int hit = lookAt(bus), loud = clamp(level[bus] / 40, 0, 120);
  sky(inks[2 * ICE], 107);
  stars(80, 100);
  depth(1);
  plate(2 * ICE, inks[2 * ICE], -20, 220);
  glow(186, 20, 34, RGB(190, 224, 255), 13);
  // Two curtains of light. Each hangs from a folded edge and frays away upwards.
  static const uint16_t veils[2][2] = {{RGB(80, 255, 180), RGB(70, 120, 240)},
                                       {RGB(130, 255, 214), RGB(200, 70, 210)}};
  for (int b = 0; b < 2; b++) {
    uint8_t edge[120], tall[120], power[120];
    unsigned slow = timeNow * (150000u + b * 60000u), hue[16];
    for (int i = 0; i < 16; i++) hue[i] = spread(blend(veils[b][0], veils[b][1], clamp(i * 4 - 8, 0, 32)));
    for (int i = 0; i < 120; i++) {
      unsigned a = (unsigned)i * 2 * (21000000u + b * 9000000u) + b * 2000000000u;
      int fold = sine(a * 5 + (unsigned)sine(a + slow) * 40000u - slow * 3);
      edge[i] =
          100 - b * 26 + (sine(a + slow) * 15 >> 15) + (sine(a * 2 - slow * 2) * 8 >> 15) + (fold * 3 >> 15);
      tall[i] = 54 + loud / 5 + hit / 12 + k[1] / 8 + (fold * 12 >> 15);
      power[i] = clamp(
          16 + (fold * 7 >> 15) + loud / 14 + hit / 32 - b * 3 + (sine(a / 2 + slow * 2) * 4 >> 15), 2, 30);
    }
    for (int y = -20; y < 106; y++) {
      uint16_t *p = row(y);
      if (!p)
        continue;
      for (int i = cutL >> 1; i < (cutR + 1) >> 1; i++) {
        int up = edge[i] - 20 - y;
        if (up < -3 || up >= tall[i])
          continue;
        int f = up < 0 ? 0 : up * 256 / tall[i],
            t = (up < 0 ? (4 + up) * power[i] / 4 : power[i] * (256 - f) >> 8);
        unsigned c = hue[f >> 4];
        t += (i + y) & 1;
        if (view.half)
          tintAt(p + i, c, t);
        else {
          if (i * 2 >= cutL)
            tintAt(p + i * 2, c, t);
          if (i * 2 + 1 < cutR)
            tintAt(p + i * 2 + 1, c, t);
        }
      }
    }
  }
  depth(3);
  plate(2 * ICE + 1, inks[2 * ICE + 1], -20, 107);
  int gx = 0, gy = 0;
  if (hit > 10) {  // a glint on the berg for every bell
    static const uint8_t at[6][2] = {{112, 32}, {28, 66}, {130, 50}, {210, 62}, {96, 60}, {48, 74}};
    gx = at[(unsigned)looks[bus].note % 6][0];
    gy = at[(unsigned)looks[bus].note % 6][1];
    int r = 3 + hit * (40 + k[0]) / 1100;
    glow(gx, gy, 14 + hit / 5, RGB(210, 250, 255), hit / 9);
    for (int v = -r; v <= r; v++) {
      int w = (r - magnitude(v)) * (r - magnitude(v)) / (r * 3);
      put(gx - w, gy + v, 2 * w + 1, WHITE);
      veil(gx + v, gy, 1, WHITE, 32 - magnitude(v) * 24 / r);
    }
    for (int j = 0; j < k[2] / 18; j++) {  // CRACK runs splits out from it
      int x = gx, y = gy, dx = (j & 1 ? 1 : -1) * (2 + j % 3), len = hit * (4 + k[2] / 16) / 256;
      for (int t = 0; t < len; t++) {
        x += dx;
        y += 1 + ((t + j) % 3 == 0);
        if (t % 4 == 1)
          dx = -dx / 2 + (j & 1 ? 2 : -2);
        put(x, y, 1, WHITE);
      }
    }
  }
  mirror(107, 220, 19, RGB(8, 34, 66), 5, 40);
  if (gy)
    glitter(gx, 109, 190, 6, WHITE, hit / 9);
  depth(7);
  plate(2 * ICE + 1, inks[2 * ICE + 1], 107, 220);
  motes(12 + k[3] / 3, -16, -20, 240, WHITE, 20);  // FROST hangs in the air
}
static void moonScene(int bus, const int *k) {
  int hit = lookAt(bus), loud = clamp(level[bus] / 50, 0, 120);
  sky(inks[2 * MOON], 123);
  stars(110, 112);
  depth(1);
  int halo = 84 + k[3] / 5 + loud / 5 + hit / 20 + wavy(500000u, 0, 4);
  glow(120, 58, halo, RGB(150, 200, 236), 16 + loud / 16 + hit / 50);
  ring(120, 58, 62 + k[3] / 12, 62 + k[3] / 12, RGB(200, 226, 240), 5 + loud / 20);
  plate(2 * MOON, inks[2 * MOON], -20, 220);
  for (int v = -46; v <= 46; v++) {
    // The shadow comes in from the right with PHASE, soft where it meets the light.
    int w = root(46 * 46 - v * v), edge = 120 + w - 2 * w * k[0] / 127;
    for (int n = 0; n < 15; n++) veil(edge + n - 7, 58 + v, 1, RGB(18, 36, 70), n * 2 + (v & 1));
    veil(edge + 8, 58 + v, 120 + w - edge - 6, RGB(18, 36, 70), 28);
  }
  depth(5);
  plate(2 * MOON + 1, inks[2 * MOON + 1], -20, 123);
  mirror(123, 220, 20, RGB(6, 18, 46), 5, 44);
  depth(1);
  glitter(120, 125, 216, 16 + loud / 8, RGB(255, 246, 208), 24);
  depth(5);
  for (int i = 0; i < 3 + k[1] / 10; i++) {  // FOG
    int y = 96 + (i * 23) % 58, w = 110 + (i * 47) % 110;
    int x = 120 - w / 2 + wavy(120000u + k[2] * 2500u, i * 1300000000u, 26 + k[2] / 4);
    for (int v = -4; v <= 4; v++) veil(x + v * v, y + v, w - 2 * v * v, RGB(150, 196, 220), 7 - magnitude(v));
  }
  plate(2 * MOON + 1, inks[2 * MOON + 1], 123, 220);
  for (int i = 0; i < 9; i++) {  // fireflies along the bank
    int x = 20 + i * 25 + wavy(420000u + i * 30000u, i * 900000000u, 16),
        y = 172 + (i * 29) % 34 + wavy(530000u, i * 700000000u, 9);
    int on = (sine(timeNow * 900000u + i * 1100000000u) >> 11) + hit / 24;
    if (on > 0) {
      glow(x, y, 9, RGB(230, 255, 130), on);
      put(x, y, 1, RGB(250, 255, 200));
    }
  }
}
static void signalScene(int bus, const int *k) {
  int hit = lookAt(bus);
  static const uint8_t mastAt[2][2] = {{70, 56}, {170, 74}};
  sky(inks[2 * SIGNAL], 138);
  glow(120, 66, 112, RGB(255, 200, 120), 17 + hit / 40);
  depth(1);
  plate(2 * SIGNAL, inks[2 * SIGNAL], -20, 220);
  glow(120, 140, 80, RGB(255, 120, 110), 9);
  for (int i = 0; i < k[1] / 5; i++)
    veil((i * 97 + timeNow * 7) % 240, (int)(i * 61 + timeNow / 3) % 108, 2 + i % 9, WHITE, 14);
  for (int i = 0; i < 26; i++) {  // somebody is always coming home
    unsigned h = scatter(i + (int)(timeNow / 900 + i) / 7 * 5);
    put(h % 240, 118 + (h >> 10) % 18, 1, RGB(255, 236, 170));
  }
  depth(4);
  plate(2 * SIGNAL + 1, inks[2 * SIGNAL + 1], -20, 141);
  for (int m = 0; m < 2; m++) {
    int x = mastAt[m][0], y = mastAt[m][1], on = (int)(timeNow / 400 + m) & 1;
    // Waves leave the aerial. SHAPE squares them off and CRUSH builds them from blocks.
    int q = 1 + k[2] / 24;
    for (int r = 0; r < 4 && hit > 8; r++) {
      int size = 6 + (256 - hit) / 5 - r * 9;
      if (size < 6)
        continue;
      for (int v = -size * 3 / 4; v <= size * 3 / 4; v++) {
        int z = v / q * q, u = (root(size * size - z * z) * (127 - k[0]) + size * k[0] * 3 / 4) / 127 / q * q;
        int t = clamp(hit / 7 - r * 3, 0, 30);
        veil(x - u, y + v, q + 2, RGB(255, 252, 224), t);
        veil(x + u - q - 1, y + v, q + 2, RGB(255, 252, 224), t);
      }
    }
    glow(x, y, 16 + hit / 9, hit > 60 ? RGB(255, 244, 200) : RGB(255, 80, 70), (on ? 14 : 4) + hit / 14);
    oval(x, y, 2 + hit / 128, 2 + hit / 128, hit > 60 ? WHITE : on ? RGB(255, 120, 90) : RGB(90, 30, 50));
  }
  mirror(141, 220, 20, RGB(46, 20, 58), 6, 60);
  glitter(120, 143, 214, 20, RGB(255, 226, 150), 22);
  for (int i = 0; i < 17; i++) {  // the quay lamps draw long lines on the river
    int x = 4 + i * 14;
    for (int y = 142; y < 176; y++)
      veil(x + (sine(y * 700000000u + timeNow * 2000000u + i) * (y - 138) >> 19), y, 2,
           i % 3 ? RGB(255, 200, 100) : RGB(255, 90, 110), 15 - (y - 142) / 2);
  }
  depth(8);
  plate(2 * SIGNAL + 1, inks[2 * SIGNAL + 1], 141, 220);
  if (k[3] && hit > 150)
    for (int i = 0; i < 1 + k[3] / 16; i++) {  // GLITCH tears the river and the quay, never the sun
      int y = 118 + (int)(i * 53 + looks[bus].at / 7) % 97;
      for (int v = 0; v < 5; v++) {
        uint16_t *p = row(y + v);
        int shift = (8 + (i * 29) % 24) >> view.half;
        if (p)
          for (int x = cutL >> view.half; x + shift < cutR >> view.half; x++) p[x] = p[x + shift];
      }
    }
}
static void scene(int k, int bus) {
  static void (*const scenes[KINDS])(int, const int *) = {thunderScene, earthScene, airScene,  spaceScene,
                                                          rainScene,    fireScene,  sunScene,  seaScene,
                                                          windScene,    iceScene,   moonScene, signalScene};
  canvas = screen_pixels();
  pan = 0;
  scenes[k](bus, busK[bus]);
  pan = 0;
}
