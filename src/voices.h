// SPDX-License-Identifier: GPL-3.0-only
// Sixteen pitched voices and ten drum voices shared by the whole stack.
#include "wavetable.h"
enum { TONES = 16, DRUMS = 10 };
typedef struct {
  int value, decaying;
} Contour;
typedef struct {
  int band, low;
} Poles;
typedef struct {
  uint8_t on, bus, kind, flav, tag, live, gate, vel;
  int off, glide, delta, age, pan, ampNow, cut, scanA, scanB, drop;
  unsigned pa, pb, ps, pu, inc, target;
  unsigned partner, qa, qb, qs, qu;  // second pitch sharing this gate and filter
  Contour amp, filter;
  Poles left, right;
  int tailL, tailR, lastL, lastR;
  uint8_t extra, retire, lowRate;
  int keep, dust;
  union {
    int trick;           // SIGNAL glitch or AIR noise history
    unsigned notePhase;  // mono bass onset on the continuous clock
  };
} Tone;
typedef struct {
  uint8_t on, bus, kind, kit, row, choke, originalTone;
  int off, gain, age, env, amp, ramp, bright, smooth, side, last, tail;
  unsigned phase[5];
} Drum;
static Tone tones[TONES];
static Drum drums[DRUMS];
static int busK[BUSES][4], busPitch[BUSES], busTone[BUSES], stepPace[BUSES];
static int duckEnv;
static unsigned seed = 710;
static DSP_INLINE unsigned dice(void) { return (seed = seed * 1664525u + 1013904223u) >> 16; }

static DSP_INLINE const Patch *patchOf(int bus, int kind) {
  return bus < LAYERS  ? ((lockMask >> bus & 1) && stepPatch[bus].v[P_KIND] == kind ? &stepPatch[bus]
                                                                                    : &song.stack[bus])
         : bus == HAND ? &song.hand[kind]
                       : &friendHand[kind];
}
static DSP_INLINE int envMs(int v) { return 1 + (v * v * v >> 9); }
// A linear attack, then smooth decay and release. Runs once per chunk.
static DSP_INLINE int contour(Contour *e, const uint8_t *d, int gate) {
  if (gate && !e->decaying) {
    e->value += 1048576 / (1 + envMs(d[0]) * 44 / CHUNK);
    if (e->value >= 1048576) {
      e->value = 1048576;
      e->decaying = 1;
    }
  } else {
    int goal = gate ? d[2] * 8256 : 0, time = envMs(d[gate ? 1 : 3]);
    int delta = goal - e->value, step = (delta * 5) / (5 + time);
    e->value += step ? step : (delta > 0) - (delta < 0);
  }
  return e->value;
}
// tan(pi*f/44100), Q12, 32 Hz to 16 kHz, logarithmic spacing.
static const int cutoffTan[] = {
    9,    10,   10,   11,   11,   12,   13,   13,   14,   15,   15,   16,   17,   18,   19,   19,
    20,   21,   23,   24,   25,   26,   27,   29,   30,   32,   33,   35,   37,   39,   41,   43,
    45,   47,   49,   52,   54,   57,   60,   63,   66,   69,   73,   77,   80,   84,   89,   93,
    98,   103,  108,  113,  119,  125,  131,  138,  145,  152,  160,  168,  176,  185,  194,  204,
    214,  225,  236,  248,  261,  274,  287,  302,  317,  333,  350,  368,  386,  406,  426,  448,
    470,  494,  519,  545,  573,  602,  633,  665,  699,  735,  773,  812,  854,  898,  945,  994,
    1046, 1101, 1159, 1220, 1286, 1354, 1428, 1505, 1588, 1676, 1770, 1870, 1978, 2093, 2217, 2350,
    2495, 2652, 2822, 3009, 3214, 3441, 3694, 3976, 4296, 4661, 5082, 5575, 6163, 6876, 7765, 8908};
typedef struct {
  int k, a1, a2, a3, mode, drive, knee;
} Coefs;
static DSP_INLINE void coefs(Coefs *c, int cut8, int reso, int mode, int heat) {
  int n = clamp(cut8, 0, 1015), g = cutoffTan[n >> 3];
  g += (cutoffTan[(n >> 3) + 1] - g) * (n & 7) >> 3;
  c->k = 6144 - 42 * reso;
  c->a1 = (1 << 24) / (4096 + ((g * (g + c->k)) >> 12));
  c->a2 = (g * c->a1) >> 12;
  c->a3 = (g * c->a2) >> 12;
  c->mode = mode;
  c->drive = 64 + heat;
  c->knee = 32768 - (heat < 32 ? heat : 32) * 384;
}
static DSP_INLINE int filterStep(const Coefs *c, Poles *p, int x) {
  int u = x - p->low;
  int band = (c->a1 * p->band + c->a2 * u + 2048) >> 12;
  int low = p->low + ((c->a2 * p->band + c->a3 * u + 2048) >> 12);
  p->band = clamp(2 * band - p->band, -65535, 65535);
  p->low = clamp(2 * low - p->low, -65535, 65535);
  int y = low;
  if (c->mode) {
    int high = x - low - ((c->k * band) >> 12);
    y = c->mode == 1 ? high : c->mode == 2 ? band : low + high;
  }
  int z = clamp(y, -65535, 65535) * c->drive >> 6, mag = z < 0 ? -z : z;
  if (mag > c->knee) {
    int soft = c->knee + 12288 - 150994944 / (mag - c->knee + 12288);
    z = z < 0 ? -soft : soft;
  }
  return z;
}
static DSP_INLINE unsigned octaves(unsigned inc, int oct) {
  if (oct <= 2)
    return inc >> (2 - oct);
  unsigned shift = oct - 2;
  return inc > (520000000u >> shift) ? 520000000u : inc << shift;
}
#include "cast.h"
static void release(int bus, int tag, int live) {
  for (int i = 0; i < TONES; i++)
    if (tones[i].on && tones[i].bus == bus && tones[i].gate && tones[i].live == live &&
        (tag < 0 || tones[i].tag == tag))
      tones[i].gate = 0;
}
static void silence(int bus) {
  for (int i = 0; i < TONES; i++)
    if (tones[i].on && (bus < 0 || tones[i].bus == bus)) {
      tones[i].gate = 0;
      tones[i].amp.value >>= 3;
      tones[i].amp.decaying = 1;
    }
  for (int i = 0; i < DRUMS; i++)
    if (bus < 0 || drums[i].bus == bus)
      drums[i].choke = 1;
}
// A played root and the last note on each backing bus outrank chord
// extensions. Bass sustains are never candidates for reassignment.
static int toneLimit(void) { return lightMix ? 10 : TONES; }
static Tone *candidate(int minimum, int allocating) {
  uint8_t held[BUSES] = {0};
  int active = 0, pairs = 0, best = -1;
  Tone *empty = 0, *pick = 0;
  for (int i = 0; i < TONES; i++) {
    Tone *t = &tones[i];
    if (!t->on) {
      if (!empty)
        empty = t;
      continue;
    }
    if (t->retire) {
      if (allocating)
        return t;
      continue;
    }
    active++;
    pairs += t->partner != 0;
    if (t->gate)
      held[t->bus]++;
  }
  active += (pairs + 1) / 2;  // Two extra oscillator pairs cost about one standalone voice.
  if (active < toneLimit())
    return allocating ? empty : 0;
  if (!allocating && active == toneLimit())
    return 0;
  for (int i = 0; i < TONES; i++) {
    Tone *t = &tones[i];
    if (!t->on || t->retire)
      continue;
    if (t->gate && (t->kind == EARTH || t->kind == FIRE))
      continue;
    int rank;
    if (!t->gate)
      rank = 6;
    else if (t->extra && held[t->bus] > 1)
      rank = t->live ? 4 : 5;
    else if (t->live)
      rank = 1;
    else
      rank = held[t->bus] > 1 ? 3 : 2;
    if (rank < minimum)
      continue;
    int score = (rank << 27) + (t->age >> 4);
    if (score > best) {
      best = score;
      pick = t;
    }
  }
  return pick;
}
static void trimStack(void) {
  // Fade a surplus voice per chunk instead of hard-cutting a chord.
  Tone *v = candidate(3, 0);
  if (v)
    v->retire = 1;
}
static Tone *startTone(int bus, int kind, int midi, int tag, int live, int vel, int slide, int off,
                       int extra) {
  const Patch *p = patchOf(bus, kind);
  Tone *v = 0;
  unsigned inc = note_inc(midi);
  if (mono(kind)) {
    for (int i = 0; i < TONES; i++)
      if (tones[i].on && tones[i].bus == bus && tones[i].kind == kind)
        v = &tones[i];
    int at = knobFor(p, kind == EARTH ? M_SLIDE : M_GLIDE), k = at >= 0 ? busK[bus][at] : 24,
        time = k * k / 5 + (slide ? 100 : 0);
    if (v && v->gate && time) {
      // Overlapping notes slide without a new attack.
      if (bass(kind))
        v->notePhase = freePhase;
      v->target = inc;
      v->glide = time;
      v->delta = ((int)inc - (int)v->inc) / time;
      v->tag = tag;
      v->live = live;
      v->off = off;
      return v;
    }
  } else
    for (int i = 0; i < TONES; i++)
      if (tones[i].on && tones[i].bus == bus && tones[i].tag == tag && tones[i].live == live &&
          tones[i].target == inc)
        v = &tones[i];
  if (!v) {
    int priority = extra ? (live ? 4 : 5) : (live || kind == EARTH || kind == FIRE ? 1 : 2);
    v = candidate(priority, 1);
    if (!v)
      return 0;
  }
  // The old voice fades underneath the new one instead of clicking.
  int l = v->on ? v->lastL + v->tailL : 0, r = v->on ? v->lastR + v->tailR : 0;
  unsigned pa = v->pa;
  *v = (Tone){.on = 1,
              .bus = bus,
              .kind = kind,
              .flav = p->v[P_FLAV],
              .tag = tag,
              .live = live,
              .gate = 1,
              .vel = vel,
              .extra = extra,
              .off = off,
              .inc = inc,
              .target = inc,
              .tailL = l,
              .tailR = r,
              .pa = pa,
              .cut = -1,
              .drop = 32767};
  if (bass(kind))
    v->notePhase = freePhase;
  v->pan = mono(kind) ? 0 : (int)(dice() & 63) - 32;
  return v;
}
// Loudness of one voice, so that layers stack evenly.
static const uint8_t loudness[KINDS] = {0, 128, 46, 80, 0, 110, 0, 58, 128, 62, 56, 52};
// Render one chunk of one voice into its layer's bus.
static DSP_RAM void renderTone(Tone *restrict v, int (*restrict out)[2], int n) {
  if (v->retire) {
    int l = v->lastL + v->tailL, r = v->lastR + v->tailR;
    for (int i = 0; i < n; i++) {
      out[i][0] += l * (n - i) / n;
      out[i][1] += r * (n - i) / n;
    }
    v->on = 0;
    return;
  }
  const Patch *p = patchOf(v->bus, v->kind);
  const uint8_t *d = designOf(v->kind, v->flav)->d;
  int kind = v->kind;
  // Voices on a bus share a control layout. Refresh the four automated
  // knobs every chunk, resetting unused controls only on a layout change.
  typedef struct {
    const uint8_t *map;
    int kind;
    uint8_t value[MOVES];
  } Controls;
  static Controls controls[BUSES];
  Controls *ctl = &controls[v->bus];
  const uint8_t *map = movesOf(p);
  uint8_t *m = ctl->value;
  if (ctl->map != map || ctl->kind != kind) {
    ctl->map = map;
    ctl->kind = kind;
    for (int i = 0; i < MOVES; i++) m[i] = moveRest[i];
    m[M_RATE] = kind == FIRE ? 2 : 1;
  }
  for (int i = 0; i < 4; i++) m[map[i]] = busK[v->bus][i];
  uint8_t shape[4] = {p->v[P_ENV], p->v[P_ENV + 1], p->v[P_ENV + 2], p->v[P_ENV + 3]};
  if (kind == ICE) {  // RING
    shape[1] = clamp(shape[1] + (m[M_RING] - 64) / 2, 0, 120);
    shape[3] = clamp(shape[3] + (m[M_RING] - 64) / 2, 0, 120);
  }
  // Wubs, growls, sweeps and tremolos beat this many times a bar; a step can change it.
  static const uint8_t paced[4] = {2, 4, 3, 1};
  // Mono bass has no chord selector. Its seven bits hold phase and punch.
  int bassControl = bass(kind) ? p->v[P_CHORD] : 0;
  int phase = bassControl & 3, punch = bassControl >> 2;
  unsigned clock = phase == 2 ? freePhase - v->notePhase : phase == 3 ? freePhase : lfoPhase;
  unsigned beat = clock * (rateCycles[clamp(m[M_RATE], 0, RATES - 1)] * paced[stepPace[v->bus] & 3] / 2);
  unsigned wobble = phase == 1 || phase == 2 ? beat + 0x80000000u : beat;
  // ECO 1 trims quiet tails. ECO 2 also shortens louder releases.
  if (lightMix && !v->gate) {
    if (lightMix == 2 && shape[3] > 32)
      shape[3] = 32;
    else if (v->amp.value < 65536 && shape[3] > 45)
      shape[3] = 45;
  }
  int amp = contour(&v->amp, shape, v->gate) >> 5;
  int env = contour(&v->filter, d + FATT, v->gate) >> 13;
  int cut = d[CUTOFF] + (env * (d[AMT_F] - 64) >> 7) + busTone[v->bus], reso = d[RESO], heat = d[HEAT];
  int scan = env * (d[AMT_SCAN] - 64) >> 4, sub = d[SUB_OSC], width = d[WIDTH_OSC], fine = d[FINE] - 64,
      upper = 0;
  int blend = d[BALANCE], swing = osc(lfoPhase * 2 + v->tag * 300000000u) >> 8, pan = v->pan;
  int noise = 0, swell = 256, bend = 0, low = 0, high = 2, chirp = 0, deep = 0, stereo = 0, hold = 1, air = 0;
  switch (kind) {
    case EARTH: {
      // DEPTH trades the moving upper register for the sine underneath it.
      sub = 40 + m[M_DEPTH] * 5 / 8;
      cut += (48 - m[M_DEPTH]) / 3;
      int wub = (32767 - osc(wobble + 0x40000000u)) >> 9;  // open between beats
      cut -= (127 - wub) * m[M_WUB] >> 8;
      scan += (wub - 64) * m[M_WUB] >> 6;
      heat = clamp(heat + m[M_GRIT], 0, 127);
      reso = clamp(reso + m[M_GRIT] / 4, 0, 118);
      width = width * (128 - sub / 2) >> 7;
      break;
    }
    case FIRE: {
      // A faster, triplet wub. SPREAD opens only the part above the sub.
      int wub = (32767 - osc(wobble + 0x40000000u)) >> 9;
      sub = 84;
      stereo = 1;
      width = m[M_SPREAD];
      fine += fine < 0 ? -m[M_SPREAD] / 6 : m[M_SPREAD] / 6;
      cut += (m[M_HEAT] - 64) / 2 - ((127 - wub) * m[M_WUB] >> 8);
      scan += ((wub - 64) * m[M_WUB] >> 6) + (swing * m[M_ROAR] >> 5);
      heat = clamp(heat + (m[M_HEAT] - 64) / 3 + m[M_ROAR] / 2, 0, 127);
      reso = clamp(reso + m[M_ROAR] / 6, 0, 112);
      break;
    }
    case SUN:
      // WARM is a soft low end, HAZE a chorus, GLOW a halo that breathes.
      cut -= (m[M_WARM] - 64) / 3;
      sub = m[M_WARM] / 3;
      fine += m[M_HAZE] / 6;
      width = 30 + m[M_HAZE] * 3 / 4;
      upper = m[M_GLOW] * (150 + swing) >> 9;
      bend = (osc(v->age * 70000u) >> 8) * m[M_DUST] >> 8;  // DUST: a worn tape
      if (m[M_DUST] && (int)(dice() & 2047) < m[M_DUST] / 3)
        v->dust = ((int)dice() - 32768) / 6;
      break;
    case AIR: {
      // A pad never sits still: each note's tone wanders on its own slow wave,
      // opens over the first seconds. The top of LIFT adds optional breath.
      int wander = osc(v->age * 15000u + v->tag * 610000000u);
      cut += (m[M_LIFT] - 64) / 3 + (clamp(v->age >> 12, 0, 22) * (16 + m[M_LIFT]) >> 7);
      upper = m[M_SHIMMER];
      width = m[M_WIDTH];
      stereo = 1;
      fine += m[M_DRIFT] / 5;
      scan += (swing * m[M_DRIFT] >> 6) + (wander * (24 + m[M_DRIFT]) >> 13);
      air = clamp(m[M_LIFT] - AIR_CLEAN, 0, 31) * 3 / 4;
      break;
    }
    case SEA: {
      // Strings: the bow bites with rosin and a bright edge, then settles; the
      // vibrato comes in a moment later. TIDE rolls each note side to side and
      // widens the vibrato as SWELL lifts the section.
      int wave = osc(lfoPhase + v->tag * 200000000u), bite = clamp(256 - v->age / 20, 0, 256);
      cut += (m[M_BOW] - 64) / 3 + (wave * m[M_SWELL] >> 18) + (bite * (12 + m[M_BOW] / 3) >> 8);
      stereo = 1;
      noise = m[M_BOW] / 10 + (bite * (8 + m[M_BOW]) >> 9);
      swell = 256 - ((32767 - osc(lfoPhase * 2 - 0x40000000u)) * m[M_SWELL] >> 15);
      if (swell < 24)
        swell = 24;
      low = 1;
      sub = m[M_DEPTH] * 3 / 4;
      heat = clamp(heat + m[M_BOW] / 5, 0, 127);
      pan += wave * m[M_TIDE] >> 16;
      if (width < 90)
        width = 90;
      bend = (osc(v->age * (520000u + v->tag * 9000u)) >> 8) * (100 + m[M_TIDE]) >> 7;
      bend = bend * clamp((v->age - 9000) >> 7, 0, 256) >> 8;
      break;
    }
    case WIND: {
      // Two slow waves that never line up make the gusts. Each note starts
      // with a puff of breath, then a singer's vibrato grows under it.
      int gust = (osc(lfoPhase * 3) + osc(lfoPhase * 5 + v->tag * 90000000u)) >> 9,
          puff = clamp(96 - (v->age >> 5), 0, 96);
      cut += (gust - 40) * m[M_GUST] >> 8;
      swell = 256 + ((gust - 127) * m[M_GUST] >> 9);
      cut += puff * (16 + m[M_BREATH]) >> 8;
      noise = m[M_BREATH] / 2 + (puff * (40 + m[M_BREATH]) >> 7);
      if (m[M_BREATH] > 64)
        blend = clamp(blend, 0, 80);
      v->drop -= v->drop / 110 + 12;
      if (v->drop < 0 || !m[M_BEND])
        v->drop = 0;
      chirp = -m[M_BEND] / 4;
      if (v->flav == 9)
        bend = (osc(v->age * 300000u) >> 6) * clamp(12000 - v->age, 0, 12000) >> 10;
      stereo = 1;
      width = 56;
      fine += 8;
      sub = 26;
      heat = clamp(heat + 18, 0, 127);
      bend += (osc(v->age * (540000u + (unsigned)gust * 600u)) >> 8) *
                  clamp((v->age - 8000) >> 6, 0, 150 + m[M_GUST] / 2) >>
              7;
      break;
    }
    case ICE:
      deep = d[POSB] * (16 + m[M_GLINT] * 2) * (env + 6) >> 6;
      width = 90;
      noise = v->age < 1600 ? m[M_CRACK] * (1600 - v->age) / 500 : 0;
      high = 5;
      upper = m[M_FROST] * (140 + (osc(v->age * 900000u + v->tag * 77777777u) >> 8)) >> 9;
      break;
    case MOON:
      // PHASE turns the two waves against each other, FOG closes in over them.
      scan += (swing * (16 + m[M_PHASE]) >> 5) + m[M_PHASE] * 2;
      cut -= m[M_FOG] / 3;
      noise = m[M_FOG] / 3;
      fine += m[M_DRIFT] / 4;
      bend = (osc(lfoPhase / 2 + v->tag * 400000000u) >> 8) * m[M_DRIFT] >> 9;
      low = 1;
      sub = 56;
      high = 3;
      upper = m[M_LIGHT] / 2;
      width = 110;
      stereo = 1;
      break;
    case SIGNAL: {
      unsigned slot = lfoPhase >> 28;
      if ((int)slot != (v->trick >> 8)) {  // GLITCH rolls the dice every sixteenth
        int roll = (int)(dice() & 255);
        v->trick = (int)slot << 8 | (roll < m[M_GLITCH] ? 1 + roll % 5 : 0);
      }
      int trick = v->trick & 255;
      deep = d[BALANCE] * 90;
      chirp = (d[POSB] - 64) * 2;
      noise = m[M_NOISE] / 2;
      hold = 1 + m[M_CRUSH] / 6;
      v->drop -= v->drop / 60 + 12;
      if (v->drop < 0)
        v->drop = 0;
      if (d[WIDTH_OSC] && (lfoPhase * d[WIDTH_OSC]) >> 31)
        bend = 16384;
      if (trick == 1)
        bend += 16384;
      if (trick == 2)
        bend -= 8192;
      if (trick == 3 && (lfoPhase >> 26 & 1))
        swell = 0;
      if (trick == 4)
        hold += 24;
      if (trick == 5)
        noise += 90;
      break;
    }
    default:
      upper = 20;
      width = 60;
      scan += swing / 4;
      v->drop -= v->drop * m[M_PULL] / 4000 + 12;
      if (v->drop < 0 || !m[M_PULL])
        v->drop = 0;
      chirp = m[M_PULL];
  }
  bend += (song.g[G_TUNE] - 50) * 19 / 2;  // TUNE, in cents
  // The moves any flavour may borrow.
  if (m[M_SWEEP]) {
    int w = (32767 - osc(wobble + 0x40000000u)) >> 9;
    cut -= (127 - w) * m[M_SWEEP] >> 8;
  }
  if (m[M_GROWL]) {
    int g = osc(beat + (phase == 1 || phase == 2 ? 0x40000000u : 0));
    scan += g * m[M_GROWL] >> 11;
    cut += (g >> 10) * m[M_GROWL] >> 8;
    reso = clamp(reso + m[M_GROWL] / 4, 0, 112);
    heat = clamp(heat + m[M_GROWL] / 4, 0, 127);
  }
  if (m[M_PLUCK])
    cut += (clamp(256 - (v->age >> 6), 0, 256) * m[M_PLUCK] >> 9) - m[M_PLUCK] / 5;
  if (m[M_FOLD]) {
    heat = clamp(heat + m[M_FOLD] * 2 / 3, 0, 127);
    scan += m[M_FOLD] * 3;
  }
  if (m[M_SUB]) {
    sub = clamp(sub + m[M_SUB] * 3 / 4, 0, 127);
    low = 1;
  }
  if (m[M_VIBRATO])
    bend += (osc(v->age * 530000u) >> 8) * m[M_VIBRATO] * clamp((v->age - 6000) >> 6, 0, 256) >> 14;
  if (m[M_TREMOLO])
    swell = swell * (256 - ((32767 - osc(beat)) * m[M_TREMOLO] >> 15)) >> 8;
  if (m[M_STUTTER] && beat >> 31)
    swell = swell * (127 - m[M_STUTTER]) / 127;
  if (m[M_SCOOP])
    bend -= clamp(2048 - (v->age >> 3), 0, 2048) * m[M_SCOOP] >> 7;
  if (kind != AIR && m[M_SHIMMER] > upper)
    upper = m[M_SHIMMER];
  if (kind != AIR && kind != MOON && m[M_DRIFT])
    bend += (osc(lfoPhase / 2 + v->tag * 400000000u) >> 8) * m[M_DRIFT] >> 9;
  if (punch) {
    // Drive the filtered pair before the clean sine is added. Reuse
    // the upper oscillator for a short attack audible on small speakers.
    heat = clamp(heat + punch * 2, 0, 127);
    sub = clamp(sub + punch, 0, 127);
    high = 6;
    upper = punch * clamp(2048 - v->age, 0, 2048) >> 9;
    cut += upper >> 2;
  }
  // Narrow the oscillator difference as ECO fades the side channel.
  int widthGain = v->live ? liveGain : stereoGain;
  int spread = stereo ? width * widthGain >> 8 : 0;
  if (!widthGain)
    stereo = 0;
  cut = clamp(cut - (3 - v->vel) * 6, 0, 126) * 8;
  int a = clamp(d[POSA] * 8 + scan, 0, 1023), b = clamp(d[POSB] * 8 + scan, 0, 1023);
  if (v->cut < 0) {
    v->cut = cut;
    v->scanA = a;
    v->scanB = b;
    v->ampNow = 0;
    v->keep = 0;
  }
  v->cut += (cut - v->cut) / 3;
  v->scanA += clamp(a - v->scanA, -24, 24);
  v->scanB += clamp(b - v->scanB, -24, 24);

  if (v->glide) {
    v->inc += v->delta;
    if (!--v->glide)
      v->inc = v->target;
  }
  int tuning = clamp(busPitch[v->bus] + bend, -12000, 40000);
  unsigned inc = v->inc + (int)(v->inc >> 14) * tuning;
  unsigned other = v->partner + (int)(v->partner >> 14) * tuning;
  if (v->drop && chirp)
    inc += (int)(inc >> 15) * (v->drop * chirp >> 7);
  unsigned ia = octaves(inc, d[OCTAVE_A]), ib = octaves(inc, d[OCTAVE_B]);
  int made = kind == ICE || kind == SIGNAL;
  if (made) {
    ia = inc;
    ib = inc / 16 * d[POSA];
    if (ib > 1500000000u)
      ib = 1500000000u;
  } else
    ib += (int)(ib >> 16) * (38 * fine + ((fine * fine * 11) >> 10));
  unsigned ja = 0, jb = 0;
  if (other) {
    ja = octaves(other, d[OCTAVE_A]);
    jb = octaves(other, d[OCTAVE_B]);
    jb += (int)(jb >> 16) * (38 * fine + ((fine * fine * 11) >> 10));
  }
  // At HQ only backing pads, strings and SUN chords interpolate. ECO
  // extends that saving to live chord parts and other backing voices.
  // The live root of a single-note instrument keeps full rate until ECO2.
  int eco = lightMix;
  int section = kind == AIR || kind == SEA || (kind == SUN && (other || v->extra));
  int reduce = eco == 2 || (eco && !v->live) || (section && (eco || (balanced && !v->live)));
  int half = reduce && !made && !(n & 1) && ia < 304000000u && ib < 304000000u && ja < 304000000u &&
             jb < 304000000u && (!upper || other < 450000000u) &&
             (!upper || inc < (high == 3 ? 300000000u : 450000000u));
  // Quarter rate is reserved for low, dark backing voices in ECO2
  // or their quiet releases in ECO. Never quarter a live voice.
  int tail = !v->gate && v->amp.value < 262144;
  int quarter = half && !v->live && (eco == 2 || (eco && tail)) && v->age >= 2048 && !(n & 3) &&
                ja < 152000000u && jb < 152000000u && other < 152000000u && ia < 152000000u &&
                ib < 152000000u && inc < 152000000u && v->cut < (v->lowRate == 2 ? 780 : 716) && !air;
  int shift = half + quarter, stride = 1 << shift;
  int changed = v->age && v->lowRate != shift;
  v->lowRate = shift;
  Coefs c;
  coefs(&c, v->cut + 113 * shift, reso, d[MODE_F], heat);
  ia <<= shift;
  ib <<= shift;
  inc <<= shift;
  ja <<= shift;
  jb <<= shift;
  other <<= shift;
  // SUN's short attacks and softer sustained tones vary across the eight keys.
  // Match them after synthesis, keeping the patch level and velocity response.
  static const uint8_t keysGain[8] = {74, 62, 72, 100, 92, 64, 96, 80};
  int trim = kind == SUN ? keysGain[v->flav & 7] : loudness[kind];
  int gain = trim * (v->vel + 2) / 5 * swell >> 8;
  int from = v->ampNow, step = (amp - from) / (n >> shift);
  pan = clamp(pan, -64, 64);
  int gl = 128 - (pan > 0 ? pan : 0) * width / 127, gr = 128 + (pan < 0 ? pan : 0) * width / 127;
  WaveRead waves[4];
  if (other) {
    // Average before the nonlinear stage for headroom, restore level afterwards.
    gain *= 2;
    noise = noise * 181 >> 8;
    air = air * 181 >> 8;  // One noise source for two pitches.
  }
  if (!made) {
    unsigned rates[4] = {ia, ib, ja, jb};
    int backing = !v->live && v->bus < LAYERS && v->bus != slot;
    for (int j = 0; j < (other ? 4 : 2); j++) {
      int b = j & 1;
      waves[j] = prepareWave(d[b ? WB : WA], rates[j], b ? v->scanB : v->scanA);
      if (backing && j < 2)
        freezeCycle(&cycles[v->bus][j], &waves[j]);
    }
  }
  unsigned subStep = inc >> low, subPair = other >> low, upperStep = inc * (unsigned)high,
           upperPair = other * (unsigned)high;
  unsigned duty = 0x80000000u - (unsigned)m[M_SHAPE] * 14000000u;
  for (int i = 0; i < n; i += stride) {
    int mid, side = 0;
    if (made) {
      int fm = osc(v->pb += ib);
      unsigned ph = (v->pa += ia) + (unsigned)fm * (unsigned)deep;
      if (kind == ICE)
        mid = truncShift(osc(ph) * 3, 2) + (fm >> 4);
      else {
        // SHAPE bends a sine into an ever thinner pulse.
        int pure = osc(ph), edge = ph < duty ? 17000 : -17000;
        mid = pure + ((edge - pure) * m[M_SHAPE] >> 7);
      }
    } else {
      int x = readWave(&waves[0], v->pa += ia), y = readWave(&waves[1], v->pb += ib);
      if (other) {
        x = (x + readWave(&waves[2], v->qa += ja)) >> 1;
        y = (y + readWave(&waves[3], v->qb += jb)) >> 1;
      }
      mid = (x * (127 - blend) + y * blend) >> 7;
      side = (x - y) * spread >> 9;
    }
    if (noise)
      mid += ((int)dice() - 32768) * noise >> 8;
    if (hold > 1) {
      if (!((v->age + i) % hold))
        v->keep = mid / (hold * 40) * (hold * 40);
      mid = v->keep;
    }
    // Keep resonance, filter mode and drive independent on each side.
    int l = filterStep(&c, &v->left, mid + side);
    int r = stereo ? filterStep(&c, &v->right, mid - side) : l;
    if (sub) {
      int s = osc(v->ps += subStep);
      if (other)
        s = (s + osc(v->qs += subPair)) >> 1;
      s = s * sub >> 7;
      l += s;
      r += s;
    }
    if (air) {  // the difference of two noises: only the top of it, each side its own
      int zl = (int)dice() - 32768, zr = (int)dice() - 32768;
      l += (zl - v->keep) * air >> 9;
      r += (zr - v->trick) * air >> 9;
      v->keep = zl;
      v->trick = zr;
    }
    if (upper) {
      int s = osc(v->pu += upperStep);
      if (other)
        s = (s + osc(v->qu += upperPair)) >> 1;
      s = s * upper >> 8;
      l += s;
      r += s;
    }
    if (v->dust) {
      l += v->dust;
      r += v->dust;
      v->dust = quarter ? truncShift(v->dust * 81, 8)
                : half  ? truncShift(v->dust * 9, 4)
                        : truncShift(v->dust * 3, 2);
    }
    from += step;
    int g = (from >> 3) * gain >> 8;
    g >>= 1;  // the loudest voice would not fit in 32 bits
    l = clamp(l >> 1, -30000, 30000) * g >> 10;
    r = (stereo || air) ? clamp(r >> 1, -30000, 30000) * g >> 10 : l;
    l = l * gl >> 7;
    r = r * gr >> 7;
    // Carry the previous endpoint over a stride change using the existing
    // short fade. Oscillators and both filter states continue uninterrupted.
    if (changed && !i) {
      v->tailL += v->lastL - l;
      v->tailR += v->lastR - r;
    }
    // Fill the intervening sample from adjacent endpoints, even at
    // chunk boundaries. Include the stolen voice's fading tail once.
    if (half) {
      int ml = (l + v->lastL) >> 1, mr = (r + v->lastR) >> 1;
      if (quarter) {
        out[i][0] += ((ml + v->lastL) >> 1) + v->tailL;
        out[i][1] += ((mr + v->lastR) >> 1) + v->tailR;
        out[i + 2][0] += ((l + ml) >> 1) + v->tailL;
        out[i + 2][1] += ((r + mr) >> 1) + v->tailR;
      }
      out[i + quarter][0] += ml + v->tailL;
      out[i + quarter][1] += mr + v->tailR;
    }
    v->lastL = l;
    v->lastR = r;
    if (v->tailL | v->tailR) {
      int fade = half ? 2731 : 1365;  // /24 or /48 without a divide
      v->tailL -= truncShift(v->tailL * fade, 16) + (v->tailL > 0) - (v->tailL < 0);
      v->tailR -= truncShift(v->tailR * fade, 16) + (v->tailR > 0) - (v->tailR < 0);
    }
    out[i + stride - 1][0] += l + v->tailL;
    out[i + stride - 1][1] += r + v->tailR;
  }
  if (!stereo)
    v->right = v->left;
  v->ampNow = amp;
  v->age = (v->age + n) & 0x3fffffff;
  // A struck sound is over when it has faded, even under a held key.
  int over = amp < (eco ? 64 : 24) && (!v->gate || (v->amp.decaying && !shape[2]));
  if (over && !v->tailL && !v->tailR)
    v->on = 0;
}
#include "thunder.h"
