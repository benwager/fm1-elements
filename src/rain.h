// SPDX-License-Identifier: GPL-3.0-only
// RAIN: small wet things. Drops rise in pitch as a bubble closes, blocks are
// two wooden modes, and everything else is shaped noise.
typedef struct {
  uint8_t pitch, rise, ring, metal, wet;
} Weather;
static const Weather weather[8] = {{80, 18, 60, 90, 40},    // TIN ROOF
                                   {46, 90, 70, 0, 60},     // PUDDLE
                                   {34, 60, 90, 50, 70},    // GUTTER
                                   {60, 0, 50, 20, 20},     // BAMBOO
                                   {50, 70, 118, 10, 50},   // CAVE
                                   {110, 10, 96, 120, 10},  // GLASS
                                   {96, 50, 30, 0, 30},     // DRIZZLE
                                   {26, 40, 80, 30, 120}};  // MONSOON
enum { DROP, PLINK, TICK, SPLAT, WASH, BLOCK, TOK, SHAKE };
// Tuning and decay only change at control boundaries.
typedef struct {
  unsigned base, second;
  int rate;
} DropPitch;
static DSP_INLINE DropPitch tuneDrop(const Drum *v, int tone, int tail) {
  static const uint16_t hertz[] = {430, 1180, 4300, 210, 3100, 870, 520, 5200};
  static const uint8_t fall[] = {30, 26, 130, 44, 7, 64, 52, 46};
  const Weather *w = &weather[v->kit];
  int row = v->row, human = (int)(v->phase[4] >> 25) - 64;
  unsigned base = hertz[row] * 97391u / 64 * (unsigned)(34 + w->pitch / 2 + (tone - 64) / 3 + human / 16);
  int rate = 2 + fall[row] * (150 - w->ring * 3 / 4 - tail / 2 + (tail < 64 ? 64 - tail : 0)) / 64;
  return (DropPitch){base, base / 16 * (unsigned)(25 + w->metal / 9), rate};
}
static DSP_INLINE int rain(Drum *v, DropPitch pitch, int splash, int noise) {
  const Weather *w = &weather[v->kit];
  unsigned *p = v->phase;
  int row = v->row, age = v->age;
  v->smooth += (noise - v->smooth) >> (row == SPLAT ? 4 : 2);
  int air = noise - v->smooth;
  // Fixed-point reciprocals: PI32 divides even by a constant.
  if (row == SHAKE)
    return air * ((age < 700    ? age
                   : age < 1500 ? 1500 - age
                   : age < 2300 ? age - 1500
                                : 600) *
                      1165 >>
                  10) >>
           10;
  p[1] += pitch.second;
  int ring = osc(p[1]);
  if (row == WASH)
    return (air + (ring * w->metal >> 8)) * (clamp(age + 60, 0, 900) * 699 >> 10) >> 10;
  if (row == TICK)
    return truncShift(air * 3, 2) + (ring * w->metal >> 8);
  unsigned base = pitch.base;
  int up = 32767 - v->bright;  // how far the bubble has closed
  p[0] += base + (base >> 15) * (unsigned)(up * w->rise >> 7) * 2;
  int body = osc(p[0]),
      wet = age >= 2400 ? 0 : (air * ((2400 - age) * 437 >> 10) >> 10) * (w->wet / 2 + splash * 3 / 2) >> 8;
  if (row == DROP || row == PLINK)
    return truncShift(body * 3, 2) + (ring * w->metal >> 8) + wet;
  if (row == BLOCK || row == TOK)
    return truncShift(body * 2 + ring, 2) + (air * clamp(160 - age, 0, 160) >> 8) + truncShift(wet, 1);
  return v->smooth + third(body) + wet;  // SPLAT
}
