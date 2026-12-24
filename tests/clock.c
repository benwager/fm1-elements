// SPDX-License-Identifier: GPL-3.0-only
// The clock that is followed: from USB or the MIDI jack, one at a time.
#include <assert.h>
#include <stdio.h>
#define CLOCK_MUL ((uint64_t)44100u * 4294967296u / 1000000u)
#include "../platform/clock.c"
void midi_send(uint8_t s, uint8_t a, uint8_t b) { (void)s, (void)a, (void)b; }
void midi_frame(uint32_t at) { (void)at; }
static double now, next[5];
static int seen[5];
// Run for a while with a tick every so many microseconds from each source, 0 for none.
static void run(double seconds, double usb, double trs, double ble) {
  const double every[5] = {0, usb, trs, 0, ble};
  for (double end = now + seconds * 1e6; now < end;) {
    now += 256e6 / 44100;
    for (int s = 1; s < 5; s++)
      for (; every[s] && next[s] < now; next[s] += every[s])
        if (next[s] > now - 256e6 / 44100)
          clock_in(0xF8, (uint32_t)s, (uint32_t)next[s]);
    clock_block(256, (uint32_t)now);
    const clock_event_t *e;
    for (int i = 0, n = clock_events(&e); i < n; i++) seen[e[i].what]++;
  }
}
static int near(int bpm) { return clock_bpm() + 100 > (unsigned)bpm * 100 && clock_bpm() < (unsigned)bpm * 100 + 100; }
int main(void) {
  const double at120 = 60e6 / 24 / 120, at90 = 60e6 / 24 / 90;
  clock_follow(MIDI_USB | MIDI_TRS);
  run(3, 0, at90, 0);
  assert(near(90));  // the jack alone
  seen[CLOCK_TICK] = 0;
  run(3, at120, at90, 0);
  assert(near(90) && seen[CLOCK_TICK] >= 106 && seen[CLOCK_TICK] <= 110);  // USB joins: no change
  clock_in(0xFC, MIDI_USB, (uint32_t)now);
  run(.1, at120, at90, 0);
  assert(!seen[CLOCK_STOP]);  // nor can it stop the loop
  run(5, at120, 0, 0);
  assert(near(120));  // the jack stops, and USB takes over
  run(2, 0, 0, 0);
  assert(!clock_bpm());
  run(2, 0, 0, at90);
  assert(!clock_bpm());  // a duo's link never leads
  clock_in(0xFA, MIDI_TRS, (uint32_t)now);
  run(1, 0, at120, 0);
  assert(seen[CLOCK_START] == 1);
  puts("clock from the jack, USB, both and neither passed");
}
