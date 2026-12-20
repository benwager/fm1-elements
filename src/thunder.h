// SPDX-License-Identifier: GPL-3.0-only
// THUNDER: printed attacks over tuned drumheads. A quieter second strike
// gives ensemble hits their width while the low drum stays in the centre.
typedef struct {
  uint8_t kick, drop, ring, snare, tom, skin, spread, air;
  uint16_t flam;
} ImpactKit;
enum { PRINTED = 6 };
static const ImpactKit impacts[PRINTED] = {
    // Hz, bend, decay, snare Hz, tom Hz, skin set, width, metal, flam frames
    {62, 45, 11, 190, 103, 8, 58, 35, 521},   // SIEGE
    {39, 98, 5, 142, 67, 0, 62, 29, 1320},    // TITAN
    {43, 69, 9, 164, 92, 0, 46, 22, 702},     // QUAKE
    {54, 87, 19, 205, 111, 0, 24, 16, 354},   // SLAM
    {51, 32, 7, 153, 75, 8, 55, 9, 1045},     // TAIKO
    {58, 108, 24, 231, 139, 0, 34, 41, 203},  // RAZOR
};
static DSP_INLINE int stroke(int id, int age, int step) {
  if (age < 0)
    return 0;
  unsigned pos = age * step, n = pos >> 12;
  if (n >= skinLength[id])
    return 0;
  const int16_t *x = skins[id] + n;
  return x[0] + (((x[1] - x[0]) * (int)(pos & 4095)) >> 12);
}
static DSP_INLINE int headDrive(int x) {
  int a = x < 0 ? -x : x;
  if (a < 16384)
    return x;
  int y = 32767 - 268435456 / a;
  return x < 0 ? -y : y;
}
// Only the centre of a tuned kick repeats exactly. Keep the attack noise,
// dynamics, choke, ducking and all effects outside this one shared print.
enum { PRINT_START = 1100, PRINT_LEN = 1536 };
static int16_t kickPrint[PRINT_LEN] POOL;
static int printKey = -1, printCount;
// All tuning, decay and sample increments are fixed for a control block.
// Avoid integer division and flash reads in the drum sample loop.
typedef struct {
  int pitch, damp, id, delay, ensemble, step, second, rate;
  unsigned base, mode, rim;
} Strike;
static DSP_INLINE Strike tuneStrike(const Drum *v, int tone, int tail) {
  int row = v->row, human = row == KICK ? 0 : (int)(v->phase[4] >> 26) - 32;
  int pitch = 4096 + 11 * (tone - 64) + human * 2, damp = 127 - tail;
  Strike t;
  t.pitch = pitch;
  t.damp = damp;
  if (v->kit >= PRINTED) {
    t.id = (v->kit - PRINTED) * ROWS + row;
    t.rate = damp * damp >> 8;
    return t;
  }
  const ImpactKit *k = &impacts[v->kit];
  t.id = k->skin + row;
  t.delay = k->flam + human * 2;
  t.ensemble = k->skin > 0 || v->kit == 1;
  t.step = pitch * (k->snare + 205) >> 9;
  t.second = pitch * (k->snare + 256) >> 9;
  if (row == KICK || row == TOM) {
    t.base = (row == KICK ? k->kick : k->tom) * pitch * 24u;
    t.mode = t.base * 159 / 100;
    t.rim = t.base * 217 / 100;
    t.rate = row == KICK ? k->ring + damp / (t.ensemble ? 12 : 7) : 3 + k->ring / 2 + damp / 12;
  } else if (row == SNARE || row == RIM) {
    t.base = k->snare * pitch * (row == RIM ? 61u : 24u);
    t.mode = t.base / 100 * 174;
    t.rate =
        row == RIM ? (t.ensemble ? 39 + damp / 2 : 75 + damp) : 6 + k->ring + damp / (t.ensemble ? 6 : 4);
  } else
    t.rate = row == OPEN_HAT ? 3 + k->ring / 3 + damp / 13 : row == SHAKER ? 32 + damp : 79 + damp;
  return t;
}
// Read a whole run without testing the sample boundaries at every frame.
// Only the two blocks crossing the beginning or end need individual checks.
static DSP_INLINE void strokeRun(int *dst, int id, int age, int step, int n) {
  unsigned pos = (unsigned)age * step;
  unsigned end = skinLength[id] << 12;
  if (age >= 0 && pos + (n - 1) * step < end) {
    const int16_t *src = skins[id];
    for (int i = 0; i < n; i++, pos += step) {
      const int16_t *x = src + (pos >> 12);
      dst[i] = x[0] + (((x[1] - x[0]) * (int)(pos & 4095)) >> 12);
    }
  } else if (age + n <= 0 || (age >= 0 && pos >= end)) {
    for (int i = 0; i < n; i++) dst[i] = 0;
  } else {
    for (int i = 0; i < n; i++) dst[i] = stroke(id, age + i, step);
  }
}

// Exact signed division by three on [-32768,32767]. PI32 otherwise
// emits a divide inside the drum loops. The sign term rounds towards zero.
static DSP_INLINE int third(int x) { return ((x * 43691) >> 17) - (x >> 31); }

// Generate the dry strike in one pass per drum type. Gain, choke and the
// retrigger crossfade are applied separately and remain sample accurate.
static DSP_INLINE void strikeBlock(Drum *v, const Strike *t, int tone, int n, const int *noise, int *dry,
                                   int *side) {
  unsigned *p = v->phase;
  int row = v->row, age = v->age, id = t->id;
  if (v->kit >= PRINTED) {
    strokeRun(dry, id, age, t->pitch, n);
    for (int i = 0; i < n; i++) side[i] = 0;
    return;
  }
  const ImpactKit *k = &impacts[v->kit];
  if (row == KICK || row == TOM) {
    int kick = row == KICK;
    int key = v->kit * 128 + tone;
    int cache = kick && v->originalTone == tone && v->bus < LAYERS && v->bus != slot;
    int bright = v->bright;
    for (int i = 0; i < n; i++) {
      int a = age + i;
      unsigned bend = kick ? bright * (unsigned)k->drop * 8u
                           : (unsigned)clamp(3300 - a, 0, 3300) * (t->ensemble ? 570u : 1410u);
      p[0] += t->base + bend;
      p[1] += t->mode + (bend >> 1);
      p[2] += t->rim + (bend >> 2);
      int at = a - PRINT_START, write = 0;
      if (kick) {
        bright -= (bright * 200 + 65535) >> 16;
        side[i] = 0;
        if (cache && (unsigned)at < PRINT_LEN) {
          if (!at && printKey != key) {
            printKey = key;
            printCount = 0;
          }
          if (key == printKey) {
            if (at < printCount) {
              dry[i] = kickPrint[at];
              continue;
            }
            write = at == printCount;
          }
        }
      }
      int body = osc(p[0]), shell = (osc(p[1]) * 3 + osc(p[2]) * 2) >> 3;
      int attack = a < 1100 ? (((noise[i] >> 2) + ((noise[i] - noise[i - 1]) >> 3)) * (1100 - a)) >> 11 : 0;
      if (kick) {
        int hit = a < 2900 ? stroke(id, a, t->step) * (2900 - a) >> 12 : 0;
        dry[i] = headDrive(body + third(body) + (t->ensemble ? shell : third(shell)) + hit + attack);
        if (write)
          kickPrint[printCount++] = dry[i];
      } else {
        int second = stroke(id ^ 8, a - t->delay, t->second);
        side[i] = second * k->spread >> 7;
        dry[i] = headDrive(body + shell + truncShift(stroke(id, a, t->step), 1) + third(second) +
                           truncShift(attack, 1));
      }
    }
    v->bright = bright;
    return;
  }
  // The stereo flam is delayed, with a second skin and a different pitch.
  strokeRun(dry, id, age, t->step, n);
  strokeRun(side, id ^ 8, age - t->delay, t->second, n);
  if (row == SNARE || row == RIM) {
    int bright = v->bright;
    for (int i = 0; i < n; i++) {
      int a = age + i, second = side[i];
      side[i] = second * k->spread >> 7;
      int skin = osc(p[0] += t->base + bright * 167u), overtone = osc(p[1] += t->mode);
      bright -= (bright * (row == SNARE ? 100 : 12) + 65535) >> 16;
      if (row == RIM) {
        dry[i] = headDrive((skin + overtone) / 3 + dry[i] + third(second));
      } else {
        int snap = (truncShift(noise[i] - noise[i - 1], 2) + third(noise[i])) * (k->air + 21) >> 6;
        int crowd = stroke(k->skin + CLAP, a - t->delay * 2, t->pitch);
        side[i] -= crowd * k->spread >> 7;
        int ring = (((skin * 3 + overtone) >> 2) * clamp(7300 - a, 0, 7300)) >> 13;
        dry[i] = headDrive(dry[i] + ring + snap + truncShift(second * 3, 2) + truncShift(crowd, 1));
      }
    }
    v->bright = bright;
  } else if (row == CLAP || row == SHAKER) {
    for (int i = 0; i < n; i++) {
      int second = side[i];
      side[i] = second * k->spread >> 7;
      if (row == CLAP) {
        int crowd = stroke(id, age + i - t->delay * 2, t->pitch * 3 >> 2);
        side[i] -= crowd * k->spread >> 7;
        dry[i] = headDrive(dry[i] + truncShift(second * 3, 2) + truncShift(crowd * 39322, 16));
      } else {
        dry[i] = headDrive(dry[i] + truncShift(second, 1) +
                           (((noise[i] - noise[i - 1]) * clamp(800 - age - i, 0, 800)) >> 12));
      }
    }
  } else {
    unsigned da = t->pitch * 99331u, db = t->pitch * 152351u;
    for (int i = 0; i < n; i++) {
      int second = side[i];
      side[i] = second * k->spread >> 7;
      int edge = osc(p[0] += da) + osc(p[1] += db);
      int metal = (edge * k->air) >> 9, wash = truncShift(noise[i] - noise[i - 1], 3) + metal;
      if (row == OPEN_HAT) {
        side[i] += truncShift(metal, 1);
        wash = third(second) + truncShift(wash * 5, 2);
      }
      dry[i] = headDrive(dry[i] + wash);
    }
  }
}
#include "rain.h"
static void hitDrum(int bus, int kind, int row, int gain, int off) {
  Drum *v = 0;
  int best = -1, active = 0, quietest = -1;
  Drum *reuse = 0;
  for (int i = 0; i < DRUMS; i++) {
    Drum *d = &drums[i];
    if (d->on) {
      active++;
      // Keep THUNDER kick/snare attacks above old percussion tails.
      int priority =
          (d->kind == THUNDER && d->row <= SNARE ? 0 : 65536) + (d->choke ? 131072 : 0) + 32767 - d->env;
      if (priority > quietest) {
        quietest = priority;
        reuse = d;
      }
    }
    if (row == HAT && drums[i].on && drums[i].bus == bus && drums[i].row == OPEN_HAT)
      drums[i].choke = 1;
    // Like a drum machine, a drum struck again takes over its own voice with
    // a short crossfade once the last hit has halved, and a closed hat or
    // shaker always does. Rolls and rain no longer stack whole decays.
    int same = drums[i].on && drums[i].bus == bus && drums[i].row == row;
    int again = same && (lightMix == 2 || drums[i].env < 16384 || row == HAT || row == SHAKER);
    int score = again ? 1 << 30 : !drums[i].on ? 1 << 29 : same ? 1 << 28 : drums[i].age;
    if (score > best) {
      best = score;
      v = &drums[i];
    }
  }
  if (lightMix == 2 && active >= 5 && best != (1 << 30) && reuse)
    v = reuse;
  const Patch *p = patchOf(bus, kind);
  int attack = p->v[P_ENV], tail = v->on ? v->last + v->tail : 0;
  *v = (Drum){.on = 1,
              .bus = bus,
              .kind = kind,
              .kit = p->v[P_FLAV],
              .row = row,
              .off = off,
              .gain = gain,
              .env = 32767,
              .bright = 32767,
              .tail = tail};
  v->ramp = 1 + 32767 / (4 + attack * attack / 12);
  v->phase[4] = dice() << 16;
}
static DSP_RAM void renderDrum(Drum *restrict v, int (*restrict out)[2], int n) {
  const Patch *p = patchOf(v->bus, v->kind);
  const int *k = busK[v->bus];
  static int old;
  if (!v->age)
    v->originalTone = k[0];
  else if (v->originalTone != k[0])
    v->originalTone = 255;  // Phase history no longer matches.
  int random[CHUNK + 1], dry[CHUNK], side[CHUNK];
  int *noise = random + 1;
  random[0] = old;
  // Advance exactly 32 LCG steps when no sample uses noise. Preserve
  // the last value too: the next drum differentiates across the boundary.
  if (n == 32 && v->age >= 1400 && v->kind == THUNDER &&
      (v->kit >= PRINTED || (v->row != SNARE && v->row != HAT && v->row != OPEN_HAT && v->row != SHAKER))) {
    seed = seed * 666245249u + 95141024u;
    old = (int)(seed >> 16) - 32768;
  } else {
    for (int i = 0; i < n; i++) noise[i] = (int)dice() - 32768;
    old = noise[n - 1];
  }
  int body = 127 - p->v[P_ENV + 2], choke = p->v[P_ENV + 3], crack = k[2];
  if (choke < 127 && v->age > 300 + choke * choke * 3)
    v->choke = 1;
  if (lightMix == 2 && v->env < 1200 && v->age > 2205)
    v->choke = 1;
  int age = v->age, rate, change = n, next = 0;
  if (v->kind == RAIN) {
    DropPitch drop = tuneDrop(v, k[0], k[1]);
    rate = drop.rate;
    int fall = v->row == KICK ? 200 : v->row == SNARE ? 100 : 12;
    for (int i = 0; i < n; i++) {
      dry[i] = rain(v, drop, k[2], noise[i]);
      v->age++;
      v->bright -= (v->bright * fall + 65535) >> 16;
    }
  } else {
    Strike t = tuneStrike(v, k[0], k[1]);
    strikeBlock(v, &t, k[0], n, noise, dry, side);
    rate = t.rate;
    if (v->kit >= PRINTED) {
      // The envelope switches to a short fade when the print ends.
      if (((age + n - 1) * (unsigned)t.pitch >> 12) >= skinLength[t.id]) {
        change = clamp((int)(((skinLength[t.id] << 12) + t.pitch - 1) / t.pitch) - age, 0, n);
        next = 1400;
      }
    } else if (v->row == CLAP) {
      rate = 3;
      change = clamp(2 * t.delay - age, 0, n);
      next = 12 + (t.damp >> 2);
    }
    if (crack)
      for (int i = 0; i < n && age + i < 1400; i++) {  // 749/2^20 is 1/1400: PI32 divides are slow
        dry[i] += (truncShift(dry[i], 1) + truncShift(third(noise[i]), 1)) *
                      (crack * (1400 - age - i) * 749 >> 20) >>
                  7;
      }
  }
  if (v->choke) {
    rate = 1400;
    change = n;
  }
  int kick = v->kind == THUNDER && v->row == KICK;
  int env = v->env, amp = v->amp, tail = v->tail, x = 0;
  int scatter = ((int)(v->phase[4] >> 24) - 128) * 205;  // RAIN's place in the stereo field, /160 in Q15
  // Once the ramp catches the falling envelope and BODY settles, neither
  // has to be clamped again. Leave attack blocks and moving crossfades alone.
  if (v->kind == THUNDER && !tail && amp == env && age >= 2648 && change == n) {
    int scale = 128 - body;
    for (int i = 0; i < n; i++) {
      env -= (env * rate + 65535) >> 16;
      int g = (env >> 3) * v->gain >> 8;
      x = (dry[i] * scale >> 7) * g >> 13;
      int width = truncShift(clamp(side[i], -32767, 32767) * g >> 13, 1);
      if (kick && duckEnv <= env)
        duckEnv = env * (clamp(4999 - age - i, 0, 5000) * 839 >> 12) >> 10;
      out[i][0] += x + width;
      out[i][1] += x - width;
    }
    amp = env;
  } else
    for (int i = 0; i < n; i++) {
      if (i == change)
        rate = next;
      env -= (env * rate + 65535) >> 16;
      amp = clamp(amp + v->ramp, 0, env);
      int g = (amp >> 3) * v->gain >> 8;
      x = dry[i] * (128 - (body * clamp(age + i - 600, 0, 2048) >> 11)) >> 7;
      x = clamp(x, -40000, 40000) * g >> 13;
      int pan = v->kind == RAIN ? truncShift(x * scatter, 15) : side[i];
      int width = truncShift(clamp(pan, -32767, 32767) * g >> 13, 1);
      if (tail)
        tail -= truncShift(tail * 2731, 16) + (tail > 0) - (tail < 0);  // tail/24
      if (kick && duckEnv <= amp)
        duckEnv = amp * (clamp(4999 - age - i, 0, 5000) * 839 >> 12) >> 10;
      out[i][0] += x + tail + width;
      out[i][1] += x + tail - width;
    }
  v->last = x;
  v->tail = tail;
  v->amp = amp;
  v->env = env;
  v->age = clamp(age + n, 0, 1 << 20);
  if (env < 40 && !tail)
    v->on = 0;
}
