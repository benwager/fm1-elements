// SPDX-License-Identifier: GPL-3.0-only
// Each layer has its own bus and effects. Everything renders in chunks of 32
// frames: voices, the layer's filter, dirt and dynamics, then the shared echo,
// room and performance effects.
enum { PULSES = 9 };  // gate rhythms or THUNDER compressor releases, stored from 1
static const int releaseMs[PULSES] = {20, 30, 50, 80, 120, 160, 220, 300, 500};
static const uint8_t lfoCycles[] = {1, 2, 4, 8, 12, 16, 24, 32};
enum { TO_TONE, TO_LEVEL, TO_PAN, TO_ECHO, TO_PITCH, TO_KNOB, LFO_TARGETS = TO_KNOB + 4 };
typedef struct {
  int cut, dirt, echo, level, pan, duck, room;  // smoothed
  int detector;
  int low[2], band[2], gate, target, fall, snap, flair, color, stage[2][4], lag[2], used, valid;
} Strip;
static Strip strips[BUSES];
enum { COMB = 1024 };
static int16_t comb[BUSES][COMB] POOL;
static unsigned combAt, flairPhase;
static int lfoWave(int shape, unsigned ph) {
  int x = ph >> 16;
  if (shape == 0)
    return osc(ph);
  if (shape == 1)
    return x < 32768 ? 2 * x - 32768 : 98303 - 2 * x;
  if (shape == 2)
    return 32767 - x;
  return x < 32768 ? 32767 : -32768;
}
static int glideTo(int now, int target) {
  int d = target - now, step = truncShift(d, 2);
  return now + (step ? step : (d > 0) - (d < 0));
}
static int soloed;

static void prepareBus(int b) {
  const Patch *p = patchOf(b, kindOf(b));
  const uint8_t *v = p->v;
  Strip *s = &strips[b];
  int to = v[P_LFO + 3], depth = v[P_LFO + 2];
  int mod = depth ? lfoWave(v[P_LFO], lfoPhase * lfoCycles[v[P_LFO + 1]]) * depth >> 15 : 0;
  for (int i = 0; i < 4; i++)
    busK[b][i] = clamp(v[P_K + i] + (to == TO_KNOB + i ? truncShift(mod, 1) : 0), 0, 127);
  busTone[b] = to == TO_TONE ? truncShift(mod, 1) : 0;
  busPitch[b] = to == TO_PITCH ? mod * v[P_LFO + 2] / 127 * 8 : 0;
  int muted = b < LAYERS && (soloMask ? !(soloMask >> b & 1) : song.stack[b].v[P_MUTE]);
  int wet = to == TO_ECHO ? (mod + v[P_LFO + 2]) / 2 : 0;
  int gain = v[P_MIX + MIX_LEVEL];
  if (depth && to == TO_LEVEL)
    gain = gain * (254 - depth + mod) / 254;
  // Drums have no filter of their own, so TONE sweeps their FILTER down.
  int close = to == TO_TONE && drum(kindOf(b)) ? (v[P_LFO + 2] - mod) / 2 : 0;
  s->cut = glideTo(s->cut, clamp(v[P_FX + FX_FILTER] - 64 - close, -64, 63) * 16);
  int suits = flairOf(p);
  if (suits != s->flair) {
    s->used = 0;
    s->flair = suits;
    s->color = s->dirt = 0;
  }
  s->dirt = glideTo(s->dirt, suits == DIRT ? v[P_FX + FX_DIRT] * 16 : 0);
  s->color = glideTo(s->color, suits >= CHORUS && lightMix < 2 ? v[P_FX + FX_DIRT] * 16 : 0);
  s->echo = glideTo(s->echo, clamp(v[P_FX + FX_ECHO] + wet, 0, 127) * 16);
  s->level = glideTo(s->level, muted ? 0 : gain * 16);
  s->pan =
      glideTo(s->pan, clamp(v[P_MIX + MIX_PAN] - 64 + (to == TO_PAN ? truncShift(mod, 1) : 0), -64, 64) * 16);
  s->room = v[P_MIX + MIX_ROOM];
  s->duck = v[P_MIX + MIX_DUCK];
  if (kindOf(b) == THUNDER) {
    s->target = 256;
    s->snap = 24;
    s->fall = 3;
    return;
  }
  s->detector = 0;
  // GATE fades in from nothing: first the gaps deepen, then the gate shortens.
  // RAIN restarts it on every hit, so it chops the ring and never the strike.
  static const uint8_t cycles[] = {4, 8, 12, 16, 24, 32};
  static const uint16_t patterns[] = {0x9249, 0xcccc, 0xb6db};
  int gate = v[P_FX + FX_GATE], pulse = v[P_PULSE] - 1, window = 57344 - gate * 387;
  s->snap = kindOf(b) == RAIN ? 24 : 3;
  // A drum is loudest at its start, so its gate has to close sooner to be heard.
  if (kindOf(b) == RAIN)
    window = 5000 + (127 - gate) * (127 - gate) * 13 / 4;
  unsigned ph = kindOf(b) == RAIN ? gateClock[b] : lfoPhase;
  if (!gate) {
    s->target = 256;
    s->fall = 3;
    if (gentle[kindOf(b)])
      s->snap = 1;
    return;
  }
  int floor = 256 - clamp(gate * 4, 0, 256), open;
  if (pulse >= 6)
    open = ((patterns[pulse - 6] >> (ph >> 28)) & 1) && (int)(ph >> 12 & 65535) < window;
  else
    open = (int)(ph * cycles[clamp(pulse, 0, 5)] >> 16) < window;
  s->fall = 3;
  s->target = open ? 256 : floor;
  if (gentle[kindOf(b)]) {  // PULSE: a swell with no edges
    s->fall = s->snap = 1;
    floor = 256 - gate * 2;
    if (pulse < 6)
      s->target =
          floor + ((256 - floor) * ((32767 + osc(ph * cycles[clamp(pulse, 0, 5)] + 0x40000000u)) >> 8) >> 8);
    else
      s->target = open ? 256 : floor;
  }
}
// Stereo-linked parallel compression. Use the strip's existing gain ramp
// for a short attack and keep the detector independent of the song clock.
static void drumComp(Strip *s, const int buf[][2], int n, const uint8_t *v) {
  int amount = v[P_FX + FX_GATE];
  if (!amount) {
    s->detector = 0;
    return;
  }
  // Q16 decay per block at 44.1 kHz. Bound peaks before multiplying.
  int ms = releaseMs[clamp(v[P_PULSE] - 1, 0, PULSES - 1)];
  int decay = (1486 * n + ms / 2) / ms;
  int peak = s->detector - ((s->detector * decay + 65535) >> 16);
  for (int i = 0; i < n; i++)
    for (int k = 0; k < 2; k++) {
      int a = magnitude(buf[i][k]);
      if (a > peak)
        peak = a;
    }
  s->detector = clamp(peak, 0, 90000);
  // Wet gain approaches 3x for quiet details and unity at a peak of 8192.
  int wet = (768 * 4096) / (4096 + s->detector);
  s->target = 256 + ((wet - 256) * amount >> 7);
  s->fall = 32;  // Shed makeup gain within a block on the next loud hit.
  s->snap = 3;
}
static DSP_RAM void runStrip(Strip *restrict s, int (*restrict buf)[2], int n) {
  int depth = magnitude(s->cut), high = s->cut > 0, wet = clamp(depth >> 1, 0, 256);
  // Unity strips only need the final sample to seed a later filter sweep.
  if (!wet && !s->dirt && s->gate == 256 && s->target == 256) {
    for (int k = 0; k < 2; k++) {
      s->low[k] = clamp(buf[n - 1][k], -90000, 90000);
      s->band[k] = 0;
    }
    return;
  }
  int fall = high ? 1792 - (depth * 3 >> 1) : (depth * 7 >> 2);  // 256 an octave
  int freq = ((3700 * (512 - (fall & 255))) >> 9) >> (fall >> 8), damp = 4900 - depth * 2;
  int pre = 256 + (s->dirt * 5 >> 2), post = 256 - (s->dirt * 11 >> 7),
      coarse = s->dirt > 1000 ? 1 + (s->dirt - 1000) * 2 : 1;
  for (int i = 0; i < n; i++) {
    s->gate += clamp(s->target - s->gate, -s->fall, s->snap);
    for (int k = 0; k < 2; k++) {
      int y = clamp(buf[i][k], -90000, 90000);
      if (pre > 256) {
        y = limit(y * pre >> 8) * post >> 8;
        if (coarse > 1)
          y = y / coarse * coarse;
      }
      if (wet) {
        s->low[k] = clamp(s->low[k] + (freq * s->band[k] >> 12), -120000, 120000);
        int top = y - s->low[k] - (damp * s->band[k] >> 12);
        s->band[k] = clamp(s->band[k] + (freq * clamp(top, -200000, 200000) >> 12), -120000, 120000);
        y += ((high ? top : s->low[k]) - y) * wet >> 8;
      } else {
        s->low[k] = y;
        s->band[k] = 0;
      }
      buf[i][k] = y * s->gate >> 8;
    }
  }
}
// CHORUS and FLANGE read a short line at two moving points, one for each ear.
// PHASER turns the signal through four all-pass stages instead.
static DSP_RAM void runFlair(int b, Strip *restrict s, int (*restrict buf)[2], int n) {
  int color = s->color >> 3;  // 0..254

  int16_t *line = comb[b];
  if (!s->used) {  // nothing old may leak out of the line
    // Bound the startup cost even when a whole chord lands on beat one.
    // Until the line fills, samples older than valid are silence.
    s->valid = 0;
    for (int k = 0; k < 8; k++) s->stage[k & 1][k >> 1] = 0;
    s->lag[0] = 0;
  }
  s->used = color > 0;
  int flange = s->flair == FLANGE, goal[2], step[2], again = color * 258;  // color/254 in Q16
  for (int k = 0; k < 2; k++) {
    int wave = osc(flairPhase * (flange               ? 1
                                 : s->flair == CHORUS ? 4
                                                      : 2) +
                   b * 700000000u + (unsigned)k * 0x40000000u);
    // Samples in Q8 for the lines, a coefficient in Q12 for the stages.
    goal[k] = s->flair == PHASER ? 2300 + (wave * 1500 >> 15)
              : flange           ? (230 << 8) + truncShift(wave * 190, 7)
                                 : (560 << 8) + truncShift(wave * 220, 7);
    if (!s->lag[0] && !k)
      s->lag[0] = s->lag[1] = goal[0];
    step[k] = (goal[k] - s->lag[k]) / n;
  }
  for (int i = 0; i < n; i++) {
    unsigned at = (combAt + (unsigned)i) & (COMB - 1);
    int wet[2], mid = (buf[i][0] + buf[i][1]) >> 3;
    for (int k = 0; k < 2; k++) {
      s->lag[k] += step[k];
      if (s->flair == PHASER) {
        int x = clamp(buf[i][k], -90000, 90000) >> 1;
        for (int q = 0; q < 4; q++) {
          int y = clamp(s->stage[k][q] - truncShift(x * s->lag[k], 12), -80000, 80000);
          s->stage[k][q] = x + truncShift(y * s->lag[k], 12);
          x = y;
        }
        wet[k] = x * 2;
      } else {
        int delay = s->lag[k] >> 8;
        unsigned from = at - (unsigned)delay;
        int a = delay <= s->valid ? line[from & (COMB - 1)] : 0;
        int c = delay < s->valid ? line[(from - 1) & (COMB - 1)] : 0;
        wet[k] = (a + ((c - a) * (s->lag[k] & 255) >> 8)) * 4;
      }
    }
    if (s->valid < COMB)
      s->valid++;
    if (s->flair != PHASER)
      line[at] = clamp(mid + (flange ? truncShift(truncShift((wet[0] + wet[1]) * 5, 6) * again, 16) : 0),
                       -32767, 32767);
    for (int k = 0; k < 2; k++) buf[i][k] = (buf[i][k] * (512 - color) >> 9) + (wet[k] * color >> 9);
  }
}
// Damped four-line feedback network, and one tempo-synced ping-pong echo.
static int16_t roomLine[4][2048] POOL;
static int roomGain;
static DSP_INLINE void room(int input, int *left, int *right) {
  static const unsigned offsets[] = {1213, 1451, 1669, 1999};
  static int filtered[4];
  static unsigned pos;
  int sum = 0;
  unsigned w = pos++ & 2047;
  for (int i = 0; i < 4; i++) {
    int delta = roomLine[i][(w - offsets[i]) & 2047] - filtered[i];
    filtered[i] += (delta + (delta < 0 ? 3 : 0)) >> (song.g[G_ROOM] > 80 ? 1 : 2);
    sum += filtered[i];
  }
  int send = truncShift(input, 2), reflection = truncShift(sum, 1);
  for (int i = 0; i < 4; i++) {
    int value = (i ? send : -send) + truncShift((reflection - filtered[i]) * roomGain, 14);
    roomLine[i][w] = clamp(value, -32767, 32767);
  }
  *left += (filtered[0] + filtered[2]) * 3 >> 3;
  *right += (filtered[1] + filtered[3]) * 3 >> 3;
}
enum { LINE = 33792 };  // a dotted eighth at 60 BPM is 33075
static int16_t delayL[LINE] POOL, delayR[LINE] POOL;
static unsigned cursor;
static DSP_INLINE unsigned tapIndex(unsigned lag) {
  return cursor >= lag ? cursor - lag : LINE + cursor - lag;
}
static DSP_INLINE void echo(int input, unsigned lag, int feed, int *left, int *right) {
  static unsigned current, prior, blend;
  if (!current)
    current = lag;
  if (current != lag && !blend) {
    prior = current;
    current = lag;
    blend = 1024;
  }
  int a = delayL[tapIndex(current)], b = delayR[tapIndex(current)];
  if (blend) {
    a += truncShift((delayL[tapIndex(prior)] - a) * (int)blend, 10);
    b += truncShift((delayR[tapIndex(prior)] - b) * (int)blend, 10);
    blend--;
  }
  delayL[cursor] = limit(input + truncShift(b * feed, 7));
  delayR[cursor] = truncShift(a * feed, 7);
  if (++cursor == LINE)
    cursor = 0;
  *left += a;
  *right += b;
}
#include "performance.h"
static int masterLow[2], masterBand[2], sweepNow, driveNow, chopGain = 256, outMix;
// The computer gets its own copy 6 dB down, so a full loop reaches USB clean instead of through the limiter.
static DSP_INLINE void master(int *bus, int *sent, unsigned fx, int wet, int freq, int target) {
  performFX(bus, fx);
  chopGain += clamp(target - chopGain, -2, 2);
  for (int k = 0; k < 2; k++) {
    int y = clamp(bus[k], -120000, 120000);
    if (fx & CRUSH)
      y = y / 1400 * 1400;
    if (driveNow)
      y = truncShift(limit(truncShift(y * (256 + driveNow * 5), 8)) * (256 - driveNow), 8);
    if (wet) {
      masterLow[k] = clamp(masterLow[k] + (freq * masterBand[k] >> 12), -120000, 120000);
      int top = y - masterLow[k] - (4600 * masterBand[k] >> 12);
      masterBand[k] = clamp(masterBand[k] + (freq * clamp(top, -200000, 200000) >> 12), -120000, 120000);
      y += ((sweepNow > 0 ? top : masterLow[k]) - y) * wet >> 8;
    } else {
      masterLow[k] = y;
      masterBand[k] = 0;
    }
    y = y * chopGain >> 8;
    if (song.g[G_OUT] == 2)
      y = y * 21 >> 4;  // PUNCH drives the limiter harder
    bus[k] = limit(y);
    if (sent)
      sent[k] = limit(y >> 1);
  }
  // MONO L sums onto the tip for a single line input. Fade, don't click.
  outMix += clamp((song.g[G_OUT] == 1 ? 256 : 0) - outMix, -1, 1);
  if (outMix) {
    int mid = truncShift(bus[0] + bus[1], 1);
    bus[0] = fxBlend(bus[0], mid, outMix);
    bus[1] = fxBlend(bus[1], 0, outMix);
    if (sent) {
      mid = truncShift(sent[0] + sent[1], 1);
      sent[0] = fxBlend(sent[0], mid, outMix);
      sent[1] = fxBlend(sent[1], 0, outMix);
    }
  }
}
static int rooms[CHUNK], echoes[CHUNK], mixed[CHUNK][2];
// Sweep and chop controls are constant between sequencer ticks.
static DSP_RAM void renderOutput(int32_t *out, int32_t *usb, int n, unsigned phaseStep, unsigned lag,
                                 int feed, unsigned fx) {
  static int click;
  int depth = magnitude(sweepNow), wet = clamp(depth >> 1, 0, 256);
  int fall = sweepNow > 0 ? 1792 - (depth * 3 >> 1) : (depth * 7 >> 2);
  int freq = ((3700 * (512 - (fall & 255))) >> 9) >> (fall >> 8);
  int target = (fx & CHOP) && running && (songSub / STEP & 1) ? 0 : 256;
  for (int i = 0; i < n; i++) {
    lfoPhase += phaseStep;
    int bus[2] = {mixed[i][0], mixed[i][1]};
    room(clamp(rooms[i], -60000, 60000), &bus[0], &bus[1]);
    echo(clamp(echoes[i], -60000, 60000), lag, feed, &bus[0], &bus[1]);
    int sent[2];
    master(bus, usb ? sent : 0, fx, wet, freq, target);
    if (bell) {
      click = bell;
      bell = 0;
    }
    int tick = 0;
    if (click) {
      tick = truncShift(osc((unsigned)click * 120000000u) * click, 12);
      click--;
    }
    out[2 * i] += clamp(bus[0] + tick, -30000, 30000);
    out[2 * i + 1] += clamp(bus[1] + (outMix ? 0 : tick), -30000, 30000);
    if (usb) {
      usb[2 * i] = clamp(sent[0] + truncShift(tick, 1), -30000, 30000);
      usb[2 * i + 1] = clamp(sent[1] + (outMix ? 0 : truncShift(tick, 1)), -30000, 30000);
    }
  }
}
static void renderChunk(int32_t *out, int32_t *usb, int n) {
  static int buses[BUSES][CHUNK][2];
  static const uint8_t lengths[] = {15, 20, 30, 45};
  cycleTick++;
  cycleBudget = 1;  // At most 16 new samples across the entire stack.
  unsigned fx = gestures | loopPads;
  // Reduce width quickly under pressure, restore it over a longer ramp.
  stereoGain = clamp(stereoGain + (lightMix ? -n : n / 4), 0, 256);
  liveGain = clamp(liveGain + (lightMix == 2 ? -n : n / 4), 0, 256);
  uint8_t busy[BUSES] = {0};
  int sounding = 0, pairs = 0;
  for (int i = 0; i < TONES; i++)
    if (tones[i].on) {
      busy[tones[i].bus] = 1;
      sounding++;
      pairs += tones[i].partner != 0;
    }
  if (sounding + (pairs + 1) / 2 > toneLimit())
    trimStack();
  for (int i = 0; i < DRUMS; i++)
    if (drums[i].on)
      busy[drums[i].bus] = 1;
  for (int b = 0; b < BUSES; b++) {
    // Keep live controls and scheduled notes ready, including release tails.
    int active = b < LAYERS ? song.stack[b].v[P_USED] : (b == HAND || linked);
    if (busy[b] || active)
      prepareBus(b);
  }
  for (int i = 0; i < n; i++) rooms[i] = echoes[i] = mixed[i][0] = mixed[i][1] = 0;
  for (int b = 0; b < BUSES; b++)
    if (busy[b])
      for (int i = 0; i < n; i++) buses[b][i][0] = buses[b][i][1] = 0;
  for (int i = 0; i < DRUMS; i++)
    if (drums[i].on) {
      int b = drums[i].bus;
      unsigned start = stamp();
      DSP_CALL(renderDrum)(&drums[i], buses[b], n);
      charge(b, start);
    }
  for (int i = 0; i < TONES; i++)
    if (tones[i].on) {
      int b = tones[i].bus;
      unsigned start = stamp();
      DSP_CALL(renderTone)(&tones[i], buses[b], n);
      charge(b, start);
    }
  for (int b = 0; b < BUSES; b++) {
    Strip *s = &strips[b];
    if (!busy[b]) {
      s->low[0] = s->low[1] = s->band[0] = s->band[1] = s->used = s->detector = 0;
      level[b] = level[b] * 7 / 8;
      continue;
    }
    unsigned start = stamp();
    if (s->color >= 8 || s->used)
      DSP_CALL(runFlair)(b, s, buses[b], n);
    if (kindOf(b) == THUNDER)
      drumComp(s, buses[b], n, patchOf(b, THUNDER)->v);
    DSP_CALL(runStrip)(s, buses[b], n);
    charge(BUSES + b, start);
    int gain = s->level >> 2, peak = 0;
    if (!drum(kindOf(b)))
      gain = gain * (32768 - (duckEnv * s->duck >> 7)) >> 15;
    int gl = 256 - (s->pan > 0 ? s->pan >> 2 : 0), gr = 256 + (s->pan < 0 ? s->pan >> 2 : 0);
    int send = (fx & DUB) ? 1100 : clamp(s->echo + (throwing + squeeze[2]) * 8, 0, 2032);
    for (int i = 0; i < n; i++) {
      int l = (clamp(buses[b][i][0], -90000, 90000) * gain >> 9) * gl >> 8;
      int r = (clamp(buses[b][i][1], -90000, 90000) * gain >> 9) * gr >> 8, mid = truncShift(l + r, 1);
      mixed[i][0] += l;
      mixed[i][1] += r;
      rooms[i] += mid * s->room >> 7;
      echoes[i] += mid * send >> 11;
      peak = peak > magnitude(mid) ? peak : magnitude(mid);
    }
    level[b] = peak > level[b] ? peak : level[b] - (level[b] - peak) / 12;
  }
  unsigned phaseStep = (unsigned)bpm() * 406u;
  for (int b = 0; b < BUSES; b++) gateClock[b] += phaseStep * (unsigned)n;
  combAt += (unsigned)n;
  flairPhase += (unsigned)n * 16000u;
  duckEnv -= duckEnv / 90;
  unsigned lag = SAMPLE_RATE * lengths[song.g[G_TIME]] / bpm();
  int feed = clamp(song.g[G_FEED] + feedBoost + squeeze[3] + ((fx & DUB) ? 35 : 0), 0, 122);
  roomGain = 9000 + song.g[G_ROOM] * 54;
  sweepNow = glideTo(sweepNow, clamp(sweep + squeeze[0], -64, 64) * 16);
  driveNow = glideTo(driveNow, clamp(drive + squeeze[1], 0, 127));
  unsigned start = stamp();
  freePhase += phaseStep * (unsigned)n;
  DSP_CALL(renderOutput)(out, usb, n, phaseStep, lag, feed, fx);
  charge(OUTPUT_COST, start);
}
void audio(int32_t *out, uint32_t frames) {
  unsigned begin = micros();
  metering = meterOn && frames == 256;
  unsigned start = stamp();
  readMail();
  int32_t *usb = 0;
#if FOMA_USB_CAPTURE && !defined(__wasm__)
  static int32_t capture[2 * CHUNK];
  if (usb_capture_active())
    usb = capture;
#endif
#if FOMA_MIDI_CLOCK
  const clock_event_t *ev = 0;
  int evs = synced ? clock_events(&ev) : 0, e = 0;
#endif
  for (unsigned at = 0; at < frames; at += CHUNK) {
    int n = frames - at < CHUNK ? (int)(frames - at) : CHUNK;
    int tick = bpm() * 96 * n;
#if FOMA_MIDI_CLOCK
    for (; e < evs && ev[e].at < at + n; e++) heardClock(ev[e].what);
#endif
    if (clockLeads()) {
      // Between ticks, run at the computer's tempo but never past the next tick.
      unsigned b = clock_bpm();
      ticked += n;
      clockPart += b ? b * 96u * (unsigned)n / 100u : (unsigned)tick;
      while (owed > 0 && clockPart >= CLOCK_UNIT) {
        clockPart -= CLOCK_UNIT;
        advance();
        owed--;
      }
      if (!owed)
        clockPart = 0;
    } else {
      // A guest leans a little fast or slow until it lies on the host's beat.
      int lean = clamp(slew, -tick / 16, tick / 16);
      slew = slew - lean;
      clockPart += (unsigned)(tick + lean);
      while (clockPart >= CLOCK_UNIT) {
        clockPart -= CLOCK_UNIT;
        advance();
      }
    }
    // Check early enough to reduce the cost of the same chord attack.
    // 64 frames at 44100 Hz take 1451 us. Ignore a split timer wrap.
    if (frames == 256 && (at == 64 || at == 128) && lightMix < 2) {
      unsigned elapsed = micros() - begin, units = at / 64;
      if (elapsed >= 1016 * units && elapsed < 100000)
        protectAudio(elapsed >= 1219 * units ? 2 : 1);
      else if (!balanced && elapsed >= 813 * units && elapsed < 100000)
        protectAudio(0);
    }
    renderChunk(out + 2 * at, usb, n);
#if FOMA_USB_CAPTURE && !defined(__wasm__)
    if (usb)
      usb_capture_write(usb, n);
#endif
  }
  finishMeter(start);
  checkBudget(micros() - begin, frames);
}
