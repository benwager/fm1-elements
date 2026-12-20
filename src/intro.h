// SPDX-License-Identifier: GPL-3.0-only
// One silent sunrise. Coordinates use the same drawing primitives as HOME.
static void sunrise(int ms) {
  const int night = RGB(9, 24, 36), lake = RGB(16, 54, 67), mint = RGB(97, 196, 177);
  const int flame = RGB(255, 97, 53), honey = RGB(255, 183, 66), light = RGB(255, 242, 196);
  view.x = view.y = view.left = view.half = 0;
  view.right = 240;
  view.full = 1;
  clear(night);
  int t = clamp(1250 - ms, 0, 1200), lift = t * t / 18000;
  int cy = 116 + lift;
  for (int i = 0; i < 64; i++) {
    int x = (i * 89 + 17) % 240, y = (i * i * 7 + i * 19) % 120;
    if (y > 14 && y < 70)
      continue;
    rect(x, y, 1, 1, (ms / 110 + i) % 8 ? mint : light);
  }
  // Horizon bands open out from the first glimmer.
  for (int i = 0; i < 8; i++) {
    int w = clamp((ms - 120 + i * 38) / 5, 0, 120);
    if (w)
      rect(120 - w, 83 + i * 9, 2 * w, 9, i < 3 ? lake : i < 6 ? RGB(35, 97, 109) : mint);
  }
  for (int i = 0; i < 12; i++) {
    unsigned a = (unsigned)i * 357913941u + (unsigned)t * 1600000u;
    int r = 54 + t / 14;
    int x = 120 + (sine(a) * r >> 15), y = cy + (sine(a + 0x40000000u) * r >> 15);
    int s = 1 + ((ms / 100 + i) % 6 == 0);
    rect(x - s, y, 2 * s + 1, 1, light);
    rect(x, y - s, 1, 2 * s + 1, light);
  }
  oval(120, cy, 45, 45, flame);
  oval(120, cy, 41, 41, honey);
  oval(120, cy, 36, 36, light);
  for (int j = 0; j < 7; j++) {
    int y = cy + 4 + j * 5;
    int u = root(36 * 36 - (y - cy) * (y - cy));
    put(120 - u, y, 2 * u + 1, j < 3 ? honey : flame);
  }
  // Two headlands, snow lines and their silhouettes on the lake.
  for (int x = 0; x < 240; x++) {
    int a = magnitude(x - 120);
    int h = 9 + a / 4 + (sine(x * 91000000u) >> 12) + (sine(x * 210000000u) >> 13);
    rect(x, 166 - h, 1, h, RGB(34, 75, 85));
    if (h > 21)
      rect(x, 166 - h, 1, (h - 18) / 3, honey);
  }
  rect(0, 166, 240, 74, lake);
  for (int i = 0; i < 36; i++) {
    int w = clamp(32 - i / 2 + (sine(i * 1310000000u + ms * 2600000u) >> 12) - lift, 0, 45);
    int d = sine(i * 420000000u + ms * 4000000u) >> 12;
    if (w)
      put(120 - w + d, 166 + i * 2, 2 * w, i % 4 == 0 ? flame : i % 3 ? honey : light);
    put((i * 71) % 240, 167 + i * 2, 9 + i % 13, mint);
  }
  for (int side = 0; side < 2; side++)
    for (int i = 0; i < 99; i++) {
      int x = side ? 239 - i : i;
      int h = (99 - i) * (99 - i) / 260 + (sine(i * 177000000u + side * 800000000u) >> 14);
      if (h > 0)
        rect(x, 169 - h, 1, h + h / 2 + 2, night);
      if (i % 7 == 0 && i < 84)
        firAt(x, 170 - h, 5 + (i * 19 + side * 17) % 28 * (92 - i) / 70, night);
      if (i < 65)
        rect(x, 207 + i / 2, 1, 33 - i / 2, night);
    }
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
          rect(19 + i * 26 + x * 4, 24 + y * 5 + drop * drop / 3000, 4, 5, age < 230 ? cover[i] : light);
  }
  view.full = 0;
}
