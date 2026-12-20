// SPDX-License-Identifier: GPL-3.0-only
#include "rig.h"

// Feed deterministic timings through the audio-side accounting, including
// a wrap and a transient where the loudest CPU consumer changes.
static void window(int spike) {
  for (int i = 0; i < METER_BLOCKS; i++) {
    unsigned start = stamp();
    nowUs += 1000;
    charge(0, start);
    unsigned mark = stamp();
    nowUs += i == spike ? 3000 : 100;
    charge(1 + BUSES, mark);
    mark = stamp();
    nowUs += 500;
    charge(OUTPUT_COST, mark);
    nowUs += 200;
    finishMeter(start);
  }
}
int main(void) {
  setup();
  pass(100);
  for (int i = 0; i < 4; i++) tap(BTN_GLO);
  assert(page == METER && meterOn && metering);
  metering = 0;
  finishMeter(0);
  metering = 1;
  nowUs = 178956900;
  window(27);
  assert(reportCount == 1 && report[1][TOTAL_COST] == 4700 * 24);
  assert(report[1][0] == 1000 * 24 && report[1][BUSES + 1] == 3000 * 24);
  assert(report[0][OUTPUT_COST] == 500 * 24 * METER_BLOCKS);
  assert(costTenths(139320 * METER_BLOCKS) == 1000);
  assert(costTenths(report[0][0]) == 172);
  Song snapshot = song;
  turnKnob(0, 1);
  turnKnob(1, 1);
  assert(meterPeak && meterHold && costTenths(report[1][TOTAL_COST]) == 810);
  assert(costTenths(139320) == 1000 && costTenths(69660) == 500);
  window(-1);
  assert(reportCount == 1 && report[1][TOTAL_COST] == 4700 * 24);
  turnKnob(1, -1);
  window(-1);
  assert(reportCount == 2 && report[1][TOTAL_COST] == 1800 * 24);
  assert(!memcmp(&snapshot, &song, sizeof song));
  tap(BTN_GLO);
  assert(page == HOME && !meterOn && !reportCount);
  puts("DSP timing, rollover, peak, average, hold and exit passed");
}
