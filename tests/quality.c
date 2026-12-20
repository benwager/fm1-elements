// SPDX-License-Identifier: GPL-3.0-only
// Exercise the real render path with simulated FM-1 callback durations.
#include "rig.h"

static void sustained(unsigned us, int count) {
  while (count--) {
    block();
    checkBudget(us, 256);
  }
}
static int split(const Tone *v) { return v->left.low != v->right.low || v->left.band != v->right.band; }
int main(void) {
  setup();
  pass(100);
  fresh(&song.stack[0], AIR);
  song.stack[0].v[P_USED] = 1;
  fresh(&song.hand[AIR], AIR);
  kind = handKind = AIR;
  slot = -1;
  Tone *pad = startTone(0, AIR, 48, 14, 0, 3, 0, 0, 0);
  Tone *key = startTone(HAND, AIR, 55, 18, MINE, 3, 0, 0, 0);
  assert(pad && key);
  sustained(1500, 100);
  assert(qualityStage() == 0 && !pad->lowRate && !key->lowRate && split(pad) && split(key));
  sustained(3300, 8);
  assert(qualityStage() == 1 && pad->lowRate == 1 && !key->lowRate && split(pad) && split(key));
  sustained(4100, 8);
  assert(qualityStage() == 2 && !stereoGain && liveGain == 256 && !split(pad) && split(key));
  sustained(4900, 8);
  assert(qualityStage() == 3 && !liveGain && !split(key) && key->lowRate == 1);
  // A soft passage must last two seconds. A new peak cancels the recovery.
  sustained(1000, 330);
  checkBudget(4900, 256);
  sustained(1000, 344);
  assert(qualityStage() == 3);
  sustained(1000, 1);
  assert(qualityStage() == 2);
  sustained(3000, 350);
  assert(qualityStage() == 2 && liveGain == 256 && split(key));
  sustained(2000, 345);
  assert(qualityStage() == 1);
  sustained(2400, 350);
  assert(qualityStage() == 1 && stereoGain == 256 && split(pad));
  sustained(1000, 350);
  assert(!qualityStage() && !pad->lowRate && !key->lowRate && key->gate && pad->gate);
  assert(pad->on && key->on && pad->age == key->age);
  puts("FULL, HQ, ECO, ECO2, sustained stereo keys and gradual recovery passed");
}
