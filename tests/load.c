// SPDX-License-Identifier: GPL-3.0-only
// Relative DSP timings on the development machine, not a device CPU meter.
// load LAYERS [effects 0|1] [pads 0|1] [light mix 0|1|2] [first layer]
// METER=1 enables timing. JAM=1 adds a live SUN part. PCM=1 sends interleaved int32 stereo to
// stderr outside the timed interval for sample-for-sample comparisons.
#include "rig.h"
#include <time.h>
enum { RUNS = 3000 };
static unsigned long long nanos(void) {
  struct timespec t;
  clock_gettime(CLOCK_MONOTONIC, &t);
  return t.tv_sec * 1000000000ull + t.tv_nsec;
}
static int compare(const void *x, const void *y) {
  unsigned a = *(const unsigned *)x, b = *(const unsigned *)y;
  return (a > b) - (a < b);
}
int main(int argc, char **argv) {
  int n = argc > 1 ? atoi(argv[1]) : 4, fx = argc > 2 ? atoi(argv[2]) : 0,
      pads = argc > 3 ? atoi(argv[3]) : 0, light = argc > 4 ? atoi(argv[4]) : 0,
      first = argc > 5 ? atoi(argv[5]) : 0;
  int jam = getenv("JAM") != NULL, pcm = getenv("PCM") != NULL;
  setup();
  pass(100);
  balanced = light || getenv("HQ") != NULL;
  song.g[G_TEMPO] = 52;
  for (int i = 0; i < n; i++) {
    int k = (i + first) % KINDS;
    fresh(&song.stack[i], k);
    uint8_t *v = song.stack[i].v;
    v[P_USED] = 1;
    v[P_BARS] = 1;
    v[P_FLAV] = i / KINDS * 3;
    if (fx) {
      v[P_FX] = 44;
      v[P_FX + FX_GATE] = 90;
      v[P_FX + FX_ECHO] = 60;
      v[P_FX + FX_DIRT] = 50;
      v[P_LFO + 2] = 60;
    }
    for (int s = 0; s < 32; s++) {
      if (drum(k)) {
        addNote(packNote(i, s, HAT, 1, 2, 1, 0));
        if (!(s % 4))
          addNote(packNote(i, s, s & 4 ? SNARE : KICK, 1, 3, 1, 0));
      }
      if (mono(k) && !(s % 4))
        addNote(packNote(i, s, 14 + s / 8, 6, 3, 1, 0));
      if ((k == AIR || k == SUN || k == SEA || k == MOON) && !(s % 16))
        addNote(packNote(i, s, 14 + s / 8, 30, 3, 1, 0));
      if ((k == SPACE || k == ICE || k == SIGNAL) && !(s % 8))
        for (int c = 0; c < 3; c++) addNote(packNote(i, s, 14 + c * 2, 30, 3, 1, 0));
    }
  }
  tap(BTN_PLAY);
  if (jam)
    handKind = SUN;
  meterOn = getenv("METER") != NULL;
  static unsigned d[RUNS];
  unsigned top = 0, hot = 0, voices = 0;
  for (int i = -200; i < RUNS; i++) {
    static int32_t out[512];
    memset(out, 0, sizeof out);
    if (jam && i % 64 == 0)
      post(E_ON, HAND, 14 + ((i + 256) / 64) % 6, 3);
    if (jam && (i + 256) % 64 == 48)
      post(E_OFF, HAND, 14 + ((i + 256) / 64) % 6, 0);
    gestures = pads ? DUB | JET | GLASS | ROLL : 0;
    lightMix = light;
    unsigned long long t = nanos();
    audio(out, 256);
    t = nanos() - t;
    if (i < 0)
      continue;
    d[i] = t;
    if (pcm)
      fwrite(out, sizeof out, 1, stderr);
    for (int j = 0; j < 512; j++) {
      unsigned x = abs(out[j]);
      if (x > top)
        top = x;
      hot += x > 18000;
    }
    for (int j = 0; j < TONES; j++) voices += tones[j].on;
  }
  qsort(d, RUNS, sizeof *d, compare);
  if (argc > 6)
    for (kind = 0; kind < KINDS; kind++) {  // how long each picture takes to draw
      slot = -1;
      handKind = kind;
      page = HOME;
      unsigned long long t = nanos();
      for (int i = 0; i < 300; i++) {
        timeNow += 50;
        draw();
      }
      printf("%s %.0f us  ", names[kind], (nanos() - t) / 300000.);
    }
  printf("%d layers fx %d pads %d light %d: median %.1f us p99 %.1f, %.1f voices, peak %u, >18k %.2f%%\n", n,
         fx, pads, light, d[RUNS / 2] / 1000., d[RUNS * 99 / 100] / 1000., voices / (double)RUNS, top,
         hot * 100. / (512 * RUNS));
}
