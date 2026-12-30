// SPDX-License-Identifier: GPL-3.0-only
// One silent sunrise. Coordinates use the same drawing primitives as HOME.
static void sunrise(int ms) {
  view.x = view.y = view.left = view.half = view.slant = 0;
  view.y = HOME_TOP;
  view.right = 240;
  view.full = 1;
  canvas = screen_pixels();
  int t = clamp(1500 - ms, 0, 1400), lift = t * t / 21000, day = clamp((ms - 200) / 40, 0, 32),
      cy = 84 + lift;
  const int light = RGB(255, 242, 196);
  // Night drains out of the sky from the horizon up.
  Ink ink[8];
  for (int i = 0; i < 8; i++) {
    ink[i] = inks[2 * MOON + 1][i];
    ink[i].top = blend(ink[i].top, RGB(120, 60, 100), i < 5 ? day / 2 : 0);
    ink[i].low = blend(ink[i].low, RGB(255, 150, 110), i < 4 ? day * 2 / 3 : 0);
  }
  ink[1] = (Ink){blend(RGB(6, 10, 34), RGB(40, 62, 120), day), blend(RGB(34, 40, 90), RGB(255, 150, 92), day),
                 0, 138};
  sky(ink, 123);
  stars(clamp(120 - day * 3, 0, 120), 60);
  ink[1] = inks[2 * MOON + 1][1];
  ink[1].top = ink[1].low = blend(RGB(74, 108, 150), RGB(236, 150, 120), day);
  unsigned spin = (unsigned)ms * 90000u;
  for (int i = 0; i < 12; i++) {
    unsigned a = spin + i * 357913941u, b = a + 90000000u;
    triangle(120, cy, 120 + (sine(a) * 230 >> 15), cy + (sine(a + 0x40000000u) * 230 >> 15),
             120 + (sine(b) * 230 >> 15), cy + (sine(b + 0x40000000u) * 230 >> 15), RGB(255, 220, 140),
             1 + day / 5);
  }
  glow(120, cy, 118, RGB(255, 206, 120), 6 + day * 3 / 4);
  for (int v = -44; v <= 44; v++) {
    int w = root(44 * 44 - v * v);
    put(120 - w, cy + v, 2 * w + 1, grade(RGB(255, 250, 216), RGB(255, 124, 62), (v + 44) * 3, v));
  }
  plate(2 * MOON + 1, ink, -20, 123);
  mirror(123, 220, 18, RGB(20, 34, 74), 4, 44);
  glitter(120, 125, 216, 18, light, day);
  plate(2 * MOON + 1, ink, 123, 220);
  view.y = 0;
  // Eight hand-set capitals rise in sequence, then settle to warm paper.
  static const uint8_t glyph[8][7] = {{31, 16, 16, 30, 16, 16, 31}, {16, 16, 16, 16, 16, 16, 31},
                                      {31, 16, 16, 30, 16, 16, 31}, {17, 27, 31, 21, 17, 17, 17},
                                      {31, 16, 16, 30, 16, 16, 31}, {17, 25, 25, 21, 19, 19, 17},
                                      {31, 4, 4, 4, 4, 4, 4},       {15, 16, 16, 14, 1, 1, 30}};
  for (int i = 0; i < 8; i++) {
    int age = ms - 440 - i * 82;
    if (age < 0)
      continue;
    int drop = clamp(300 - age, 0, 300);
    for (int y = 0; y < 7; y++)
      for (int x = 0; x < 5; x++)
        if (glyph[i][y] & (16 >> x) && age >= y * 20)
          rect(19 + i * 26 + x * 4, 24 + y * 5 + drop * drop / 3000, 4, 5,
               magnitude(ms - 1500 - i * 40 - x * 14 + y * 10) < 40 ? WHITE
               : age < 230                                          ? cover[i]
                                                                    : light);
  }
  view.full = 0;
}
