// SPDX-License-Identifier: GPL-3.0-only
#include "rig.h"

static void checkCycles(void) {
  Cycle c = {0};
  // Neighbouring bands can share the first frame but differ in the next.
  WaveRead a = prepareWave(0, 35000000u, 355), b = prepareWave(0, 70000000u, 355);
  assert(a.lo == b.lo && a.hi != b.hi);
  for (int i = 0; i < 32; i++) {
    WaveRead w = a;
    cycleTick++;
    cycleBudget = 1;
    freezeCycle(&c, &w);
    if (i == 31)
      assert(w.lo == c.sample);
  }
  cycleTick++;
  freezeCycle(&c, &b);
  assert(b.lo != c.sample);
  a = prepareWave(0, 35000000u, 99);
  b = prepareWave(0, 70000000u, 99);
  assert(a.lo == b.lo && a.hi == b.hi && a.key != b.key);
  for (int family = 0; family < 8; family++)
    for (int b = 0; b < 5; b++) {
      WaveRead live = prepareWave(family, 35000000u << b, 677), w;
      for (int i = 0; i < 32; i++) {
        cycleTick++;
        cycleBudget = 1;
        w = live;
        freezeCycle(&c, &w);
      }
      if (family != 6)
        assert(w.lo == c.sample);
      for (unsigned i = 0; i < 65536; i++) {
        unsigned phase = i * 65537u;
        assert(abs(readWave(&live, phase) - readWave(&w, phase)) <= 1);
      }
      cycleTick++;
      w = prepareWave(family, 35000000u << b, 678);
      freezeCycle(&c, &w);
      assert(w.lo != c.sample);
    }
}

static void checkKick(void) {
  fresh(&song.stack[0], THUNDER);
  busK[0][0] = 64;
  // Skipping the unused noise in a kick tail must preserve the next hit.
  Drum tail = {.on = 1, .kind = THUNDER, .age = 3000, .env = 12000, .amp = 12000};
  int out[32][2] = {0};
  unsigned saved = seed;
  for (int i = 0; i < 32; i++) dice();
  unsigned expected = seed;
  seed = saved;
  renderDrum(&tail, out, 32);
  assert(seed == expected);
  int reference[PRINT_LEN];
  for (int passNo = 0; passNo < 3; passNo++) {
    Drum v = {.bright = 32767, .originalTone = 64};
    for (int i = 0; i < PRINT_START + PRINT_LEN; i++) {
      slot = passNo == 1 && i >= 1600 && i < 1800 ? 0 : -1;
      int noise[2] = {0}, x, y, side;
      int tone = passNo == 2 && i == 1600 ? 65 : 64;
      if (tone != 64)
        v.originalTone = 255;
      Drum direct = v;
      Strike tuning = tuneStrike(&v, tone, 64);
      strikeBlock(&v, &tuning, tone, 1, noise + 1, &x, &side);
      slot = 0;
      strikeBlock(&direct, &tuning, tone, 1, noise + 1, &y, &side);
      assert(x == y && v.phase[0] == direct.phase[0]);
      if (i >= PRINT_START) {
        if (!passNo)
          reference[i - PRINT_START] = x;
        if (passNo == 1)
          assert(x == reference[i - PRINT_START]);
      }
      v.age++;
    }
    assert(printCount == PRINT_LEN);
  }
}

static void checkChords(void) {
  const int section[] = {AIR, SEA, SUN};
  for (int b = 0; b < 3; b++)
    for (int c = 0; c < CHORD_KINDS; c++) {
      memset(tones, 0, sizeof tones);
      int k = section[b];
      fresh(&song.stack[b], k);
      song.stack[b].v[P_CHORD] = c;
      strike(b, 14, 3, MINE, 0);
      int count = 0, pitches = 0;
      for (int i = 0; i < TONES; i++)
        if (tones[i].on) {
          Tone *v = &tones[i];
          assert(v->inc == note_inc(pitchOf(k, 14, chords[c][pitches])));
          pitches++;
          count++;
          if (v->partner) {
            assert(pitches < chordSize[c]);
            assert(v->partner == note_inc(pitchOf(k, 14, chords[c][pitches])));
            pitches++;
          }
        }
      assert(pitches == chordSize[c] && count == (pitches + 1) / 2);
      release(b, 14, MINE);
      for (int i = 0; i < TONES; i++) assert(!tones[i].gate);
    }
  memset(tones, 0, sizeof tones);
}

int main(void) {
  setup();
  pass(100);
  checkCycles();
  checkKick();
  checkChords();
  slot = -1;
  for (int l = 0; l < LAYERS; l++) {
    fresh(&song.stack[l], l);
    song.stack[l].v[P_USED] = 1;
    for (int step = 0; step < 16; step += 4) addNote(packNote(l, step, drum(l) ? KICK : 14, 8, 3, 1, 0));
  }
  tap(BTN_PLAY);
  for (int stage = 0; stage < 4; stage++)
    for (int l = 0; l < LAYERS; l++) {
      balanced = stage > 0;
      lightMix = stage > 1 ? stage - 1 : 0;
      pickLayer(l);
      patch()->v[P_K] = 50 + l;
      post(E_ON, busNow(), 17, 3);
      int voices = 0;
      // The arpeggiator can be between gates at any single observation.
      for (int t = 0; t < 100; t++) {
        block();
        for (int j = 0; j < TONES; j++)
          voices += tones[j].bus == l && tones[j].on && tones[j].live && tones[j].gate;
      }
      assert(running && slot == l && busK[l][0] == 50 + l);
      if (!drum(l))
        assert(voices);
      post(E_OFF, busNow(), 17, 0);
      pass(160);
      assert(song.count == 32);
    }
  puts("Cycles, kick, eight-layer playback, edits and live keys passed");
}
