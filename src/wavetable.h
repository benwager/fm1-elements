// SPDX-License-Identifier: GPL-3.0-only
#include "voice_data.h"
#include "rift_data.h"
// The brightest partial stays below ~19 kHz through MIDI note 112.
// A guard sample makes interpolation safe across the phase wrap.
// Pitch and scan are fixed for a render chunk. Resolve the band and the
// two adjacent tables once, leaving only phase interpolation per sample.
typedef struct {
  const int16_t *lo, *hi;
  unsigned shift;
  int mix;
  const void *key;
} WaveRead;
static DSP_INLINE WaveRead prepareWave(int family, unsigned inc, int scan) {
  if (family == 6)
    return (WaveRead){0};
  unsigned band = (inc > 38000000u) + (inc > 76000000u) + (inc > 152000000u) + (inc > 304000000u);
  unsigned pos = clamp(scan, 0, 1023);
  if (family == 7) {
    static const unsigned offsets[] = {0, 1285, 1930, 2255, 2420};
    unsigned stride = 1 + (256 >> band);
    const int16_t *lo = rift + offsets[band] + (pos >> 8) * stride;
    return (WaveRead){lo, lo + stride, 16 + band, pos & 255, lo};
  }
  const int16_t *const *bank = waveset[family][band];
  return (WaveRead){bank[pos >> 8], bank[1 + (pos >> 8)], 16, pos & 255, bank + (pos >> 8)};
}
// Freeze the morph, never the playback phase. Key the cache by the original
// band and frame slot, even when both PCM tables are shared. This keeps
// the timing of the switch to pre-interpolated samples unchanged. Moving scans keep using the normal
// two-table interpolation.
typedef struct {
  const void *key;
  unsigned seen;
  uint16_t filled;
  uint8_t mix, stable;
  int16_t sample[257];
} Cycle;
static Cycle cycles[LAYERS][2] POOL;
static unsigned cycleTick;
static int cycleBudget;
static DSP_INLINE void freezeCycle(Cycle *c, WaveRead *w) {
  if (!w->mix)
    return;
  unsigned size = 1 + (256u >> (w->shift - 16));
  // Let one voice per layer choose the band. Other chord tones may share it.
  if (c->key != w->key || c->mix != w->mix) {
    if (c->seen != cycleTick) {
      c->key = w->key;
      c->mix = w->mix;
      c->filled = c->stable = 0;
      c->seen = cycleTick;
    }
    return;
  }
  if (c->filled == size) {
    w->lo = c->sample;
    w->mix = 0;
    c->seen = cycleTick;
    return;
  }
  if (c->seen == cycleTick)
    return;
  c->seen = cycleTick;
  if (c->stable < 8) {
    c->stable++;
    return;
  }
  if (!cycleBudget)
    return;
  cycleBudget = 0;
  unsigned end = c->filled + 16;
  if (end > size)
    end = size;
  for (unsigned i = c->filled; i < end; i++) {
    int a = w->lo[i];
    c->sample[i] = a + (((w->hi[i] - a) * w->mix) >> 8);
  }
  c->filled = end;
}
static DSP_INLINE int readWave(const WaveRead *w, unsigned phase) {
  if (!w->lo)
    return osc(phase);
  unsigned at = phase >> w->shift, i = at >> 8;
  int f = at & 255;
  const int16_t *lo = w->lo + i, *hi = w->hi + i;
  int a = lo[0] + (((lo[1] - lo[0]) * f) >> 8);
  if (!w->mix)
    return a;
  int b = hi[0] + (((hi[1] - hi[0]) * f) >> 8);
  return a + (((b - a) * w->mix) >> 8);
}
