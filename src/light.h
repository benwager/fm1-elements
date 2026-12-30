// SPDX-License-Identifier: GPL-3.0-only
// Paint with light. Everything here works on the frame itself, so a glow can fall on
// what is already drawn and water can carry its reflection. Colours are RGB565, two
// neighbouring pixels to a word: a pair of close tones is how a gradient stays smooth.
typedef uint32_t __attribute__((may_alias)) Two;
// An ink runs from one tone to another between two rows, counted from the top of the picture.
typedef struct {
  uint16_t top, low;
  uint8_t from, to;
} Ink;
static struct { int x, y, left, right, half, full, slant; } view;
enum { HOME_TOP = 20 };  // rows of the picture under HOME's header
static uint16_t *canvas;
static int cutL, cutR;  // the visible part of the row last asked for, in scene coordinates
static int pan;         // how far this layer has slid sideways, nearer ones more
enum { WIDE = 0x07E0F81F };
static DSP_INLINE unsigned spread(unsigned c) { return (c | c << 16) & WIDE; }
static DSP_INLINE unsigned joined(unsigned c) { return (c | c >> 16) & 0xffff; }
static DSP_INLINE unsigned swapped(unsigned c) { return (c & 0x00ff00ff) << 8 | (c >> 8 & 0x00ff00ff); }
static __attribute__((noinline)) int root(int n) {
  int r = 0;
  for (int bit = 256; bit; bit >>= 1)
    if ((r + bit) * (r + bit) <= n)
      r += bit;
  return r;
}
// Scene row y in the frame, so that pixel x is at [x >> view.half]. Zero when it is out of sight.
static __attribute__((noinline)) uint16_t *row(int y) {
  if (y < (view.full ? -20 : 0) || y >= (view.full ? 220 : 150) || (view.half & y))
    return 0;
  int shift = (view.slant ? (75 - y) * 3 / 10 : 0) - view.x;
  cutL = clamp((clamp(view.left + shift + view.x, 0, 240) - view.x) << view.half, 0, 240);
  cutR = clamp((clamp(view.right + shift + view.x, 0, 240) - view.x) << view.half, 0, 240);
  return canvas + (view.y + (y >> view.half)) * 240 + view.x;
}
static __attribute__((noinline)) void put(int x, int y, int w, unsigned c) {
  x += pan;
  uint16_t *p = row(y);
  int end = x + w;
  if (x < cutL)
    x = cutL;
  if (end > cutR)
    end = cutR;
  if (!p || end <= x)
    return;
  uint16_t *stop = p + ((end + view.half) >> view.half);
  p += (x + view.half) >> view.half;
  if (c < 65536)
    c |= c << 16;
  c = swapped(c);
  if (p < stop && (uintptr_t)p & 2)
    *p++ = c >> 16;
  for (; p + 1 < stop; p += 2) *(Two *)p = c;
  if (p < stop)
    *p = c;
}
static __attribute__((noinline)) unsigned blend(unsigned a, unsigned b, int t) {  // t: 0..32
  return joined((spread(a) * (32 - t) + spread(b) * t) >> 5 & WIDE);
}
// Between two tones, t of 256, dithered over a square of four pixels.
static __attribute__((noinline)) unsigned grade(unsigned a, unsigned b, int t, int y) {
  t = clamp(t, 0, 256);
  int e = y >> view.half & 1;
  return blend(a, b, (t + (e ? 6 : 0)) >> 3) | blend(a, b, (t + (e ? 2 : 4)) >> 3) << 16;
}
static __attribute__((noinline)) unsigned dye(const Ink *i, int y) {
  return grade(i->top, i->low, (y + 20 - i->from) * 256 / (i->to - i->from), y);
}
static DSP_INLINE void tintAt(uint16_t *p, unsigned wide, int t) {
  unsigned c = *p;
  c = spread((c >> 8 | c << 8) & 0xffff);
  c = joined((c * (32 - t) + wide * t) >> 5 & WIDE);
  *p = c >> 8 | c << 8;
}
// See-through paint: fog, beams, shade.
static __attribute__((noinline)) void veil(int x, int y, int w, unsigned c, int t) {
  x += pan;
  uint16_t *p = row(y);
  int end = x + w, h = view.half;
  if (!p || t <= 0)
    return;
  if (x < cutL)
    x = cutL;
  if (end > cutR)
    end = cutR;
  c = spread(c);
  for (x >>= h, end >>= h; x < end; x++) tintAt(p + x, c, t > 32 ? 32 : t);
}
// Light falls off from a point. power is the share of the colour at its centre, of 32.
static __attribute__((noinline)) void glow(int x, int y, int r, unsigned c, int power) {
  x += pan;
  int h = view.half, k = (256 << 14) / (r * r), reach;
  c = spread(c);
  power = clamp(power, 0, 32);
  reach = r * r - r * r / 256 * root(4096 / (power + 1));  // beyond it nothing would show
  for (int v = -r; v <= r; v++) {
    int room = reach - v * v;
    uint16_t *p = room > 0 ? row(y + v) : 0;
    if (!p)
      continue;
    int w = root(room), a = clamp(x - w, cutL, cutR) >> h, b = clamp(x + w, cutL, cutR) >> h;
    int even = (y + v) >> h & 1 ? 6 : 0, odd = (y + v) >> h & 1 ? 2 : 4;
    for (int u = a & ~1; u < b; u += 2) {
      int dx = (u << h) + 1 - x, q = 256 - ((dx * dx + v * v) * k >> 14), t = (q * q >> 5) * power >> 8;
      if (t + even > 7 && u >= a)
        tintAt(p + u, c, (t + even) >> 3);
      if (t + odd > 7 && u + 1 < b)
        tintAt(p + u + 1, c, (t + odd) >> 3);
    }
  }
}
// Water from row y0 down to y1: the picture above it, upside down, broken up by ripples that
// widen towards us, and deeper in colour the closer it is. tall: rows of picture per row, of 16.
static __attribute__((noinline)) void mirror(int y0, int y1, int tall, unsigned deep, int murk, int wave) {
  deep = spread(deep);
  unsigned f = 0;
  for (int y = y0; y < y1; y++) {
    int d = y - y0;
    f += (3u << 30) / (unsigned)(3 + d / 10);  // ripples close up towards the far shore
    int lift = (sine(f + timeNow * 1700000u) * (d + 6) >> 15) * wave >> 6;
    int from = y0 - 1 - ((d + lift) * tall >> 4), t = clamp(murk + d / 8, 0, 30);
    if (from >= y0)
      from = y0 - 1;
    if (view.half)
      from &= ~1;
    uint16_t *q = row(from < (view.full ? -20 : 0) ? (view.full ? -20 : 0) : from);
    int l = cutL >> view.half, r = (cutR >> view.half) - 1;
    uint16_t *p = row(y);
    if (!p || !q)
      continue;
    int shift = sine(f * 2 + d * 900000000u - timeNow * 2300000u) * (d + 8) >> 15;
    shift = shift * wave >> 7 >> view.half;
    for (int x = cutL >> view.half; x < cutR >> view.half; x++) {
      unsigned c = q[clamp(x + shift, l, r)];
      c = spread((c >> 8 | c << 8) & 0xffff);
      c = joined((c * (32 - t) + deep * t) >> 5 & WIDE);
      p[x] = c >> 8 | c << 8;
    }
  }
}
// Broken light on water, in line with whatever shines above it.
static __attribute__((noinline)) void glitter(int x, int y0, int y1, int wide, unsigned c, int t) {
  for (int y = y0; y < y1; y++) {
    int d = y - y0, w = wide + d / 4;
    for (int i = 0; i < 3; i++) {
      unsigned h = (unsigned)(y * 7 + i * 3) * 2654435761u;
      int on = sine(h + timeNow * (900000u + (h >> 12))) >> 11;
      if (on > 0)
        veil(x - on * (2 + d / 24) / 2 + (((int)(h >> 24) - 128) * w >> 7), y, on * (2 + d / 24), c, t);
    }
  }
}
// A bank of cloud or swell with a moving outline, lit along its edge and shaded inwards.
enum { PUFFS, SWELLS, CEILING };
static __attribute__((noinline)) void bank(int shape, int y, int bottom, int amp, unsigned pitch, unsigned at,
                                           const uint16_t *tone, int deep) {
  int16_t top[240];
  unsigned shade[2][33];
  int first = 220;
  for (int i = 0; i < 66; i++) {
    int n = i >> 1;
    // The edge catches the light, and it sinks into the body over a few pixels.
    unsigned c = grade(tone[1], tone[2], n * 8, (i & 1) << view.half);
    if (n < 4)
      c = blend(c & 0xffff, tone[0], 24 - n * 6) * 65537u;
    shade[i & 1][n] = swapped(c);
  }
  for (int x = 0; x < 240; x++) {
    // Only whole multiples of the moving phase, so nothing jumps when it wraps.
    unsigned u = (unsigned)x * pitch, a = u + at, slow = (unsigned)x * (pitch / 3), b = u * 2 + slow + at * 2;
    int v = magnitude(sine(a)), w = magnitude(sine(b));
    if (shape == SWELLS)
      v = (8192 - (v >> 2)) * ((sine(slow - at) + 49152) >> 9) >> 5, w = sine(b + u) / 4;
    else
      w += magnitude(sine(u * 4 + slow * 4 + at * 3)) / 2;
    v = (v + w / 2) * amp >> 15;
    top[x] = shape == CEILING ? y + v : y - v;
    if (top[x] < first)
      first = top[x];
  }
  if (shape == CEILING)
    first = -20;
  unsigned rate = 33 * 256 / (unsigned)deep;
  for (int line = first; line < (shape == CEILING ? y + amp * 2 : bottom); line++) {
    uint16_t *p = row(line);
    if (!p)
      continue;
    const unsigned *c = shade[line >> view.half & 1];
    int left = shape == PUFFS ? bottom - line : 99;  // clouds dissolve along the bottom
    for (int x = cutL; x < cutR; x += 1 + view.half) {
      int d = shape == CEILING ? top[x] - line : line - top[x];
      if (d < 0 || (left < 9 && ((x * 5 + line * 3) & 7) >= left))
        continue;
      d = d * rate >> 8;
      unsigned v = c[d > 32 ? 32 : d];
      p[x >> view.half] = x >> view.half & 1 ? v >> 16 : v;
    }
  }
}
static __attribute__((noinline)) int wavy(unsigned speed, unsigned phase, int size) {
  return sine(timeNow * speed + phase) * size >> 15;
}
// The view sways, and each layer follows by its depth: 1 is the horizon, 9 is under our nose.
static __attribute__((noinline)) void depth(int n) { pan = wavy(290000u, 0, n * 3) / 2; }
