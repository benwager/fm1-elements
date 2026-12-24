// SPDX-License-Identifier: GPL-3.0-only
// What the four HOME knobs do. Each flavour picks its own four from the
// layer's moves and a few shared ones, and its own last effect, so the
// flavours of one layer play differently and not only sound different.
enum {
  M_TUNE,
  M_DECAY,
  M_CRACK,
  M_ROLL,
  M_SPLASH,
  M_POUR,
  M_ORBIT,
  M_SPEED,
  M_PULL,
  M_STARS,
  M_DEPTH,
  M_WUB,
  M_SLIDE,
  M_GRIT,
  M_HEAT,
  M_SPREAD,
  M_ROAR,
  M_WARM,
  M_HAZE,
  M_GLOW,
  M_DUST,
  M_LIFT,
  M_WIDTH,
  M_DRIFT,
  M_SHIMMER,
  M_BOW,
  M_SWELL,
  M_TIDE,
  M_GLIDE,
  M_GUST,
  M_BREATH,
  M_BEND,
  M_GLINT,
  M_RING,
  M_FROST,
  M_PHASE,
  M_FOG,
  M_LIGHT,
  M_SHAPE,
  M_NOISE,
  M_CRUSH,
  M_GLITCH,
  // shared by any layer that sounds a note
  M_RATE,
  M_GROWL,
  M_PLUCK,
  M_FOLD,
  M_SUB,
  M_VIBRATO,
  M_TREMOLO,
  M_SCOOP,
  M_STUTTER,
  M_SWEEP,
  MOVES
};
static const char *const moveNames[MOVES] = {
    "TUNE",  "DECAY", "CRACK",   "ROLL",    "SPLASH", "POUR",    "ORBIT",   "SPEED", "PULL",
    "STARS", "DEPTH", "WUB",     "SLIDE",   "GRIT",   "HEAT",    "SPREAD",  "ROAR",  "WARM",
    "HAZE",  "GLOW",  "DUST",    "LIFT",    "WIDTH",  "DRIFT",   "SHIMMER", "BOW",   "SWELL",
    "TIDE",  "GLIDE", "GUST",    "BREATH",  "BEND",   "GLINT",   "RING",    "FROST", "PHASE",
    "FOG",   "LIGHT", "SHAPE",   "NOISE",   "CRUSH",  "GLITCH",  "RATE",    "GROWL", "PLUCK",
    "FOLD",  "SUB",   "VIBRATO", "TREMOLO", "SCOOP",  "STUTTER", "SWEEP"};
// Where a knob starts when a flavour brings a move, and what the sound
// assumes when the flavour has no such knob.
static const uint8_t moveStart[MOVES] = {
    64, 64, 40, 0,  50, 30, 1,  3,  0,  24, 50, 40, 30, 12, 64, 60, 24, 64, 50, 40, 20, 64, 84, 30, 16, 64,
    30, 40, 50, 30, 30, 30, 50, 64, 30, 40, 30, 30, 40, 10, 16, 20, 1,  50, 60, 40, 50, 40, 60, 50, 60, 50};
static const uint8_t moveRest[MOVES] = {64, 64, 0, 0,  0,  0, 1, 3,  0, 0, 0, 0, 0, 0, 64, 0,  0, 64,
                                        0,  0,  0, 64, 84, 0, 0, 64, 0, 0, 0, 0, 0, 0, 50, 64, 0, 0,
                                        0,  0,  0, 0,  0,  0, 1, 0,  0, 0, 0, 0, 0, 0, 0,  0};
enum { RATES = 6, AIR_CLEAN = 96 };
static const uint8_t rateCycles[RATES] = {4, 8, 12, 16, 24, 32};  // a bar
#define SAME(a, b, c, d)                                                                                \
  {                                                                                                     \
    {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, { \
      a, b, c, d                                                                                        \
    }                                                                                                   \
  }
#define FIRST(a, b, c, d) \
  {a, b, c, d}, {a, b, c, d}, {a, b, c, d}, { a, b, c, d }
static const uint8_t moveSets[KINDS][8][4] = {[THUNDER] = SAME(M_TUNE, M_DECAY, M_CRACK, M_ROLL),
                                              [RAIN] = SAME(M_TUNE, M_DECAY, M_SPLASH, M_POUR),
                                              [SPACE] = SAME(M_ORBIT, M_SPEED, M_PULL, M_STARS),
                                              [EARTH] = {FIRST(M_DEPTH, M_WUB, M_SLIDE, M_GRIT),
                                                         {M_DEPTH, M_WUB, M_RATE, M_SLIDE},
                                                         {M_DEPTH, M_PLUCK, M_SLIDE, M_GRIT},
                                                         {M_DEPTH, M_GROWL, M_RATE, M_SLIDE},
                                                         {M_DEPTH, M_FOLD, M_SCOOP, M_SLIDE}},
                                              [FIRE] = {FIRST(M_HEAT, M_WUB, M_SPREAD, M_ROAR),
                                                        {M_HEAT, M_GROWL, M_RATE, M_ROAR},
                                                        {M_HEAT, M_STUTTER, M_RATE, M_SPREAD},
                                                        {M_HEAT, M_WUB, M_RATE, M_SPREAD},
                                                        {M_HEAT, M_FOLD, M_SCOOP, M_ROAR}},
                                              [SUN] = {FIRST(M_WARM, M_HAZE, M_GLOW, M_DUST),
                                                       {M_WARM, M_PLUCK, M_TREMOLO, M_DUST},
                                                       {M_WARM, M_HAZE, M_VIBRATO, M_GLOW},
                                                       {M_WARM, M_TREMOLO, M_RATE, M_HAZE},
                                                       {M_WARM, M_PLUCK, M_SHIMMER, M_DUST}},
                                              [AIR] = {FIRST(M_LIFT, M_WIDTH, M_DRIFT, M_SHIMMER),
                                                       {M_LIFT, M_SWEEP, M_RATE, M_SHIMMER},
                                                       {M_LIFT, M_GROWL, M_RATE, M_DRIFT},
                                                       {M_LIFT, M_STUTTER, M_RATE, M_WIDTH},
                                                       {M_LIFT, M_SUB, M_DRIFT, M_SHIMMER}},
                                              [SEA] = {FIRST(M_BOW, M_SWELL, M_DEPTH, M_TIDE),
                                                       {M_BOW, M_PLUCK, M_DEPTH, M_VIBRATO},
                                                       {M_BOW, M_SWELL, M_SHIMMER, M_VIBRATO},
                                                       {M_BOW, M_TREMOLO, M_RATE, M_TIDE},
                                                       {M_BOW, M_PLUCK, M_SCOOP, M_TIDE}},
                                              [WIND] = {FIRST(M_GLIDE, M_GUST, M_BREATH, M_BEND),
                                                        {M_GLIDE, M_VIBRATO, M_BREATH, M_SUB},
                                                        {M_GLIDE, M_GROWL, M_RATE, M_BEND},
                                                        {M_GLIDE, M_PLUCK, M_FOLD, M_BEND},
                                                        {M_GLIDE, M_SWEEP, M_RATE, M_BREATH}},
                                              [ICE] = {FIRST(M_GLINT, M_RING, M_CRACK, M_FROST),
                                                       {M_GLINT, M_RING, M_TREMOLO, M_RATE},
                                                       {M_GLINT, M_RING, M_VIBRATO, M_FROST},
                                                       {M_GLINT, M_RING, M_STUTTER, M_RATE},
                                                       {M_GLINT, M_RING, M_SCOOP, M_DRIFT}},
                                              [MOON] = {FIRST(M_PHASE, M_FOG, M_DRIFT, M_LIGHT),
                                                        {M_PHASE, M_SWEEP, M_RATE, M_FOG},
                                                        {M_PHASE, M_GROWL, M_RATE, M_LIGHT},
                                                        {M_PHASE, M_TREMOLO, M_RATE, M_DRIFT},
                                                        {M_PHASE, M_SUB, M_FOLD, M_LIGHT}},
                                              [SIGNAL] = {FIRST(M_SHAPE, M_NOISE, M_CRUSH, M_GLITCH),
                                                          {M_SHAPE, M_STUTTER, M_RATE, M_CRUSH},
                                                          {M_SHAPE, M_SCOOP, M_NOISE, M_GLITCH},
                                                          {M_SHAPE, M_SWEEP, M_RATE, M_GLITCH},
                                                          {M_SHAPE, M_FOLD, M_CRUSH, M_GLITCH}}};
#undef SAME
#undef FIRST
// The last FX knob, by flavour.
static const uint8_t flairs[KINDS][8] = {
    [THUNDER] = {DIRT, DIRT, DIRT, DIRT, DIRT, DIRT, DIRT, DIRT},
    [RAIN] = {ROOM, ROOM, ROOM, ROOM, ROOM, ROOM, ROOM, ROOM},
    [SPACE] = {ROOM, ROOM, ROOM, ROOM, ROOM, ROOM, ROOM, ROOM},
    [EARTH] = {DIRT, DIRT, DIRT, DIRT, DIRT, PHASER, DIRT, FLANGE},
    [FIRE] = {DIRT, DIRT, DIRT, DIRT, DIRT, FLANGE, PHASER, DIRT},
    [SUN] = {PHASER, PHASER, PHASER, PHASER, CHORUS, ROOM, PHASER, FLANGE},
    [AIR] = {CHORUS, CHORUS, CHORUS, CHORUS, PHASER, CHORUS, FLANGE, ROOM},
    [SEA] = {ROOM, ROOM, ROOM, ROOM, ROOM, CHORUS, PHASER, ROOM},
    [WIND] = {FLANGE, FLANGE, FLANGE, FLANGE, CHORUS, DIRT, PHASER, FLANGE},
    [ICE] = {ROOM, ROOM, ROOM, ROOM, PHASER, CHORUS, FLANGE, ROOM},
    [MOON] = {PHASER, PHASER, PHASER, PHASER, FLANGE, CHORUS, ROOM, PHASER},
    [SIGNAL] = {DIRT, DIRT, DIRT, DIRT, FLANGE, PHASER, ROOM, DIRT}};
static int flairOf(const Patch *p) { return flairs[p->v[P_KIND]][p->v[P_FLAV] & 7]; }
static DSP_INLINE const uint8_t *movesOf(const Patch *p) {
  static const uint8_t fire[][4] = {{M_HEAT, M_WUB, M_RATE, M_ROAR},
                                    {M_HEAT, M_GROWL, M_RATE, M_SPREAD},
                                    {M_HEAT, M_PLUCK, M_FOLD, M_ROAR}};
  if (p->v[P_KIND] == FIRE && p->v[P_FLAV] >= 8)
    return fire[p->v[P_FLAV] - 8];
  return moveSets[p->v[P_KIND]][p->v[P_FLAV] & 7];
}
// The knob a flavour gives a move, or -1.
static int knobFor(const Patch *p, int move) {
  const uint8_t *m = movesOf(p);
  for (int i = 0; i < 4; i++)
    if (m[i] == move)
      return i;
  return -1;
}
// A flavour whose sound beats in time: its steps can set the beat's speed.
static int pulses(const Patch *p) {
  const uint8_t *m = movesOf(p);
  for (int i = 0; i < 4; i++)
    if (m[i] == M_WUB || m[i] == M_GROWL || m[i] == M_SWEEP || m[i] == M_TREMOLO || m[i] == M_STUTTER)
      return m[i];
  return -1;
}
