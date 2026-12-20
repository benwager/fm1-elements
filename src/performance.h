// SPDX-License-Identifier: GPL-3.0-only
// Record the stereo bus before any performance processing. There is no
// feedback path into the history and no buffer copy when FREEZE is pressed.
static int16_t historyFX[8192][2], frozenFX[4096][2];
static unsigned writeFX, freezeWrite, freezeRead, brakeAge;
static int fxMix[9];
static DSP_INLINE int fxBlend(int dry, int wet, int amount) { return dry + (((wet - dry) * amount) >> 8); }
static DSP_INLINE int readFX(int k, unsigned delay) {
  unsigned n = writeFX - (delay >> 8);
  if (!(delay & 255))
    return historyFX[n & 8191][k];
  return fxBlend(historyFX[n & 8191][k], historyFX[(n - 1) & 8191][k], delay & 255);
}
// Overlap two offset grains. The read head jumps only at zero weight.
// The delay slope determines the playback speed (reverse, double or half).
static DSP_INLINE int grainFX(int k, unsigned phase, int base, int slope) {
  unsigned a = phase & 4095, b = a ^ 2048;
  int weight = (a < 2048 ? a : 4096 - a) >> 3;
  return fxBlend(readFX(k, base + slope * (int)b), readFX(k, base + slope * (int)a), weight);
}
static DSP_INLINE void performFX(int *bus, unsigned fx) {
  for (int k = 0; k < 2; k++) {
    int sample = limit(bus[k]);
    historyFX[writeFX & 8191][k] = sample;
    if (!fxMix[4])
      frozenFX[freezeWrite][k] = sample;
  }
  if (!fxMix[4]) {
    freezeWrite = (freezeWrite + 1) & 4095;
    freezeRead = 0;
  }
  static unsigned fading, previous;
  static int ramp;
  fx &= ~(unsigned)LOOP_HALF;  // a sequencer gesture, not a bus effect
  if ((fx >> 7) || fading) {
    if (previous != (fx >> 7)) {
      previous = fx >> 7;
      ramp = 256;
    }
    if (ramp) {
      ramp--;
      unsigned used = previous | fading;
      fading = 0;
      for (int i = 0; i < 9; i++)
        if (used & (1u << i)) {
          int target = (fx & (BRAKE << i)) ? 256 : 0;
          fxMix[i] += (target > fxMix[i]) - (target < fxMix[i]);
          if (fxMix[i])
            fading |= 1u << i;
        }
    }
    if (fxMix[0] == 256 && brakeAge >= 14336) {
      bus[0] = bus[1] = 0;
      writeFX++;
      return;
    }
    unsigned phase = lfoPhase;
    int pan = fxMix[5] ? osc(phase * 2u) >> 7 : 0;
    int gate = fxMix[6] ? clamp(128 + (osc(phase * 12u) >> 4), 12, 256) : 0;
    int flange = fxMix[7] ? osc(phase) >> 1 : 0;
    // Ease down just before each beat so the duck doesn't cut a waveform.
    int beat = (phase * 4u) >> 22;
    int swell = beat < 992 ? clamp(beat + 12, 12, 256) : 12 + ((1024 - beat) * 244 >> 5);
    if (fxMix[0]) {
      if (brakeAge < 14336)
        brakeAge++;
    } else
      brakeAge = 0;
    for (int k = 0; k < 2; k++) {
      int y = bus[k];
      if (fxMix[1])
        y = fxBlend(y, grainFX(k, writeFX + 512 * k, 0, 512), fxMix[1] * 3 >> 2);
      if (fxMix[2])
        y = fxBlend(y, grainFX(k, writeFX + 1024 * k, 4096 * 256, -256), fxMix[2] >> 1);
      if (fxMix[3])
        y = fxBlend(y, grainFX(k, writeFX, 128 * 256, 128), fxMix[3]);
      if (fxMix[4]) {
        unsigned n = freezeWrite + freezeRead;
        int hold = frozenFX[n & 4095][k];
        if (freezeRead < 1024)
          hold = fxBlend(frozenFX[(n + 3072) & 4095][k], hold, freezeRead >> 2);
        y = fxBlend(y, hold, fxMix[4] * 7 >> 3);
      }
      if (fxMix[5])
        y = fxBlend(y, y * (320 + (k ? pan : -pan)) / 480, fxMix[5]);
      if (fxMix[6])
        y = fxBlend(y, y * gate >> 8, fxMix[6]);
      if (fxMix[7])
        y = fxBlend(y, readFX(k, 17408 + (k ? flange : -flange)), fxMix[7] >> 1);
      if (fxMix[8])
        y = fxBlend(y, y * swell >> 8, fxMix[8]);
      if (fxMix[0]) {
        // Integrate a linear speed ramp to standstill in 325 ms.
        int slowed = readFX(k, brakeAge * brakeAge / 112);
        int gain = clamp((14336 - (int)brakeAge) / 12, 0, 256);
        y = fxBlend(y, slowed * gain >> 8, fxMix[0]);
      }
      bus[k] = y;
    }
    if (fxMix[4] && ++freezeRead == 3072)
      freezeRead = 0;
  }
  writeFX++;
}
