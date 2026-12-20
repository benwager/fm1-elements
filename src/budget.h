// SPDX-License-Identifier: GPL-3.0-only
// Wall time of the audio callback as a fraction of the hardware block.
// A zero elapsed time is normal in the emulator (simulated sample clock).
static volatile int dspPeak, lightMix;
// FULL and HQ both keep stereo filters and complete envelopes. HQ saves
// oscillator work on backing chords before resorting to ECO.
static int balanced, stereoGain = 256, liveGain = 256;
static int qualityStage(void) { return lightMix ? lightMix + 1 : balanced; }
static unsigned cool;
// ECO 2 is a fallback for overlapping release tails and drum rolls.
static void protectAudio(int stage) {
  balanced = 1;
  if (lightMix < stage)
    lightMix = stage;
  cool = 0;
}
static void checkBudget(unsigned us, unsigned frames) {
  static unsigned window, peak;
  // TIMER4 wraps at about 179 seconds. Discard its one split interval.
  if (!us || us > 100000 || frames != 256)
    return;
  unsigned pct = (us * 441u + 12800u) / 25600u;
  if (pct > peak)
    peak = pct;
  if (pct >= 70 || (pct >= 56 && !balanced)) {
    protectAudio(pct >= 84 ? 2 : pct >= 70 ? 1 : 0);
  } else if (lightMix || balanced) {
    if (pct >= (lightMix == 2 ? 60u : lightMix ? 48u : 38u))
      cool = 0;
    else if ((cool += frames) >= SAMPLE_RATE * 2u) {
      if (lightMix)
        lightMix--;
      else
        balanced = 0;
      cool = 0;
    }
  }
  if ((window += frames) >= SAMPLE_RATE) {
    dspPeak = peak > 999 ? 999 : peak;
    peak = window = 0;
  }
}

// One callback = 256 frames = 139319.73 timer ticks. Measure only when
// the local DSP page is open. The interrupt owns the accumulators.
#if defined(FELUCCA_ID) && !defined(__wasm__) && !FOMA_MVAVE
#include "hal/fm1_time.h"
#else
static unsigned fm1_audio_ticks(void) { return micros() * 24u; }
#endif
enum { METER_BLOCKS = 173, OUTPUT_COST = 2 * BUSES, TOTAL_COST, COSTS };
static volatile int meterOn;
static int metering, meterPeak;
static volatile int meterHold;
static unsigned cost[COSTS];
static volatile unsigned report[2][COSTS], reportCount;
static volatile int reportStage;
static inline unsigned stamp(void) { return metering ? fm1_audio_ticks() : 0; }
static inline void charge(int bucket, unsigned start) {
  if (metering)
    cost[bucket] += fm1_audio_ticks() - start;
}
static void finishMeter(unsigned start) {
  static unsigned sum[COSTS], peak[COSTS], blocks;
  static int stage;
  if (!metering) {
    blocks = 0;
    reportCount = 0;
    return;
  }
  cost[TOTAL_COST] = fm1_audio_ticks() - start;
  int quality = qualityStage();
  if (!blocks || quality > stage)
    stage = quality;
  int louder = !blocks || cost[TOTAL_COST] > peak[TOTAL_COST];
  for (int i = 0; i < COSTS; i++) {
    sum[i] = (blocks ? sum[i] : 0) + cost[i];
    if (louder)
      peak[i] = cost[i];
    cost[i] = 0;
  }
  if (++blocks == METER_BLOCKS) {
    // All peak columns come from the same block so the totals add up.
    if (!meterHold) {
      for (int i = 0; i < COSTS; i++) {
        report[0][i] = sum[i];
        report[1][i] = peak[i];
      }
      reportStage = stage;
      reportCount++;
    }
    blocks = 0;
  }
}

// 24 MHz / 44100 * 256 frames = 139319.73 ticks at 100%.
static unsigned costTenths(unsigned ticks) {
  if (!meterPeak)
    ticks = (ticks + METER_BLOCKS / 2) / METER_BLOCKS;
  return (ticks * 100 + 6966) / 13932;
}
