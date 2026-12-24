// SPDX-License-Identifier: GPL-3.0-only
// Play the whole instrument through its real controls, clock and mixer.
#include "rig.h"
static double energy(int ms) {
  double sum = 0;
  for (int i = 0; i < ms * 1000 / 5805; i++) {
    pass(6);
    for (int n = 0; n < 512; n++) sum += (double)heard[n] * heard[n];
  }
  return sum;
}
static unsigned hash(void) {
  const uint16_t *fb = screenPixels();
  unsigned h = 2166136261u;
  for (int i = 0; i < 240 * 170; i++) h = (h ^ fb[i + 240 * 20]) * 16777619u;
  return h;
}
static void stopped(void) {
  if (running)
    tap(BTN_PLAY);
  assert(!running);
  pass(60);
}
static void blank(void) {
  stopped();
  holdFor(BTN_HOME, 700);
  clearAll();
  pass(400);
  undoable = handUndo = gone = stepsEdited = 0;
  undo.count = 0;
  page = HOME;
  holdByte = 0;
  for (int i = 0; i < KINDS; i++) fresh(&song.hand[i], i);
  song.g[G_CLICK] = 0;
  song.g[G_BARS] = 1;
  song.g[G_TEMPO] = 60;
}
static int place(int k) {
  for (int i = 0; i < KINDS; i++)
    if (order[i] == k)
      return i;
  return -1;
}
static void pickKind(int k) {
  while (kind != k || slot >= 0) {
    int was = kind * 16 + slot;
    turn(ENC_PRESETS, place(kind) < place(k) || (kind == k && slot >= 0) ? 1 : -1);
    assert(was != kind * 16 + slot);
  }
}
static int noteCount(void) {
  int n = 0;
  for (unsigned i = 0; i < song.count; i++) n += velOf(song.note[i]) != 0;
  return n;
}

static int byValue(const void *x, const void *y) {
  uint32_t a = *(const uint32_t *)x, b = *(const uint32_t *)y;
  return (a > b) - (a < b);
}
// The same notes and settings, in whatever order the list holds them.
static int sameSong(const Song *x, const Song *y) {
  static Song a, b;
  a = *x;
  b = *y;
  Song *both[] = {&a, &b};
  for (int k = 0; k < 2; k++) {
    Song *s = both[k];
    unsigned n = 0;
    for (unsigned i = 0; i < s->count; i++)
      if (velOf(s->note[i]))
        s->note[n++] = s->note[i];
    s->count = n;
    qsort(s->note, n, 4, byValue);
    memset(s->note + n, 0, (NOTES - n) * 4);
  }
  return !memcmp(&a, &b, sizeof a);
}
static void testSounds(void) {
  for (int k = 0; k < KINDS; k++)
    for (int f = 0; f <= lastFlavour(k); f++) {
      blank();
      pickKind(k);
      song.hand[k].v[P_FLAV] = 0;
      turn(ENC_ALGORITHM, f);
      assert(patch()->v[P_FLAV] == f);
      peak = 0;
      down(mono(k) ? 1 : 1u | 1u << 2 | 1u << 4);
      double on = energy(700);
      int loud = peak;
      down(0);
      printf("%-8s %d peak %5d energy %.2e\n", names[k], f, loud, on);
      assert(loud > 2000 && loud < 30001);
      pass(k == MOON ? 22000 : 12000);
      peak = 0;
      pass(300);
      if (peak >= 60)
        printf("still sounding: %d\n", peak);
      assert(peak < 60);  // every note ends
    }
}
static void testStack(void) {
  blank();
  pickKind(THUNDER);
  // Drums: count in, two bars, and the layer keeps playing by itself.
  assert(slot < 0 && kind == THUNDER);
  tap(BTN_REC);
  assert(recording && slot == 0 && running && songSub < 0);
  while (songSub < 0) pass(5);
  for (int i = 0; i < 8; i++) {
    while (songSub < i * BEAT) pass(5);
    strikeKey(i & 1 ? 1 : 0, 60);
  }
  tap(BTN_REC);
  assert(!recording && running && notesIn(0) == 8);
  for (unsigned i = 0; i < song.count; i++) assert(!(atOf(song.note[i]) & 3));
  // Then the others, each in one more pass on top.
  for (int k = 1; k < 4; k++) {
    pickKind(k);
    tap(BTN_REC);
    assert(slot == k && recording);
    while (songSub % (2 * BAR) > 60) pass(5);
    strikeKey(3, 600);
    strikeKey(5, 600);
    tap(BTN_REC);
    assert(!recording && notesIn(k) == 2);
  }
  assert(layersUsed() == 4);
  // A second THUNDER keeps its own flavour and leaves the first alone.
  turn(ENC_PRESETS, -20);
  assert(kind == THUNDER && slot == 0);
  Patch first = song.stack[0];
  down2(BTN_SEL);
  tapNow(BTN_REC);
  pass(50);
  up2();
  assert(slot == 4 && recording && kind == THUNDER);
  turn(ENC_ALGORITHM, 5);
  turn(ENC_KNOB1, 9);
  strikeKey(2, 50);
  pass(100);
  tap(BTN_REC);
  assert(layersUsed() == 5 && !memcmp(&first, &song.stack[0], sizeof first) && song.stack[4].v[P_FLAV] == 5);
  // Each one can be heard, and muted, on its own.
  for (int i = 0; i < 5; i++) {
    for (int k = 0; k < 5; k++) song.stack[k].v[P_MUTE] = k != i;
    pass(2500);
    peak = 0;
    pass(4100);
    printf("layer %d alone: peak %d\n", i, peak);
    assert(peak > 700);
  }
  for (int k = 0; k < 5; k++) song.stack[k].v[P_MUTE] = 1;
  pass(7000);
  peak = 0;
  pass(2000);
  assert(peak < 80);
  for (int k = 0; k < 5; k++) song.stack[k].v[P_MUTE] = 0;
  pass(4000);
  // Holding PLAY shows the layers without stopping them.
  int was = running;
  down2(BTN_PLAY);
  pass(300);
  assert(showOverlay() && overlay == STACK);
  down(1);
  pass(40);
  down(0);
  pass(20);
  assert(song.stack[0].v[P_MUTE]);
  down(1);
  pass(40);
  down(0);
  pass(20);
  assert(!song.stack[0].v[P_MUTE]);
  down(4);
  pass(500);
  assert(soloMask == 2);
  down(0);
  pass(20);
  assert(!soloMask && !song.stack[1].v[P_MUTE]);
  up2();
  assert(running == was && !overlay);
  // REC held: this layer, then undo brings it back.
  pickLayer(3);
  assert(kind == SPACE && slot == 3);
  int n = noteCount();
  holdFor(BTN_REC, 1200);
  assert(slot < 0 && layersUsed() == 4 && noteCount() == n - 2);
  tap(BTN_EDIT);
  assert(layersUsed() == 5 && noteCount() == n);
  stopped();
  pass(9000);
  peak = 0;
  pass(300);
  assert(peak < 60);
  // Save, change everything, start again: the saved song is back.
  static Song kept;
  tap(BTN_SAVE);
  assert(saved == sizeof song);
  kept = song;
  clearAll();
  setup();
  assert(!memcmp(&kept, &song, sizeof song));
  store[900] ^= 0xff;
  store[50] = 255;
  setup();
  assert(song.magic == MAGIC);
  saved = 0;
}
static void testPages(void) {
  static const int buttons[] = {BTN_FX, BTN_ENV, BTN_LFO, BTN_ARP, BTN_SEQ, BTN_SEL, BTN_GLO};
  static const int pages[] = {FX, ENV, LFO, ARP, SEQ, PITCHES, GLOBAL};
  for (int k = 0; k < KINDS; k++) {
    blank();
    pickKind(k);
    for (int i = 0; i < 7; i++) {
      tap(buttons[i]);
      assert(page == pages[i]);
      if (page == SEQ) {
        tap(buttons[i]);
        assert(page == HOME);
        continue;
      }
      for (int d = 0; d < 4; d++) {
        Field f = field(d);
        Patch others[KINDS];
        memcpy(others, song.hand, sizeof others);
        turn(ENC_KNOB1 + d, 90);
        if (*f.at != f.max)
          assert(page == PITCHES && d < 2 && (drum(k) || (mono(k) && !d)));
        turn(ENC_KNOB1 + d, -90);
        turn(ENC_KNOB1 + d, -90);
        if (*f.at != f.min)
          assert((page == PITCHES && d < 2 && (drum(k) || (mono(k) && !d))));
        for (int o = 0; o < KINDS; o++)
          if (o != k)
            assert(!memcmp(&others[o], &song.hand[o], sizeof(Patch)));
      }
      tap(buttons[i]);
      if (pages[i] == GLOBAL) {
        assert(page == ECHOES);
        tap(BTN_GLO);
        assert(page == SETUP);
        tap(BTN_GLO);
        assert(page == METER && meterOn);
        tap(BTN_GLO);
      }
      assert(page == HOME);
    }
  }
}
static void testKnobs(void) {
  // Every knob and effect changes the sound of its own layer.
  static int32_t a[200 * 512], b[200 * 512];
  for (int k = 0; k < KINDS; k++)
    for (int f = P_K; f < P_CHORD; f++) {
      if (f == P_LFO || f == P_LFO + 1 || f == P_LFO + 3 || f == P_MIX + MIX_DUCK ||
          (f >= P_ARP && f < P_MIX) || (k == SPACE && f < P_K + 2))
        continue;
      if (drum(k) && f == P_ENV + 1)
        continue;
      if (flairs[k][0] == ROOM && f == P_FX + FX_DIRT)
        continue;
      for (int go = 0; go < 2; go++) {
        blank();
        pickKind(k);
        song.hand[k].v[P_MIX + MIX_ROOM] = 0;
        song.hand[k].v[P_K + 3] = 0;
        if (go)
          song.hand[k].v[f] = f == P_FX + FX_GATE ? 100 : song.hand[k].v[f] > 64 ? 5 : 120;
        pass(1500);
        seed = 1;
        lfoPhase = 0;
        memset(tones, 0, sizeof tones);
        memset(drums, 0, sizeof drums);
        clockPart = 0;
        down(drum(k) ? 2 : 1);
        int32_t *to = go ? b : a;
        for (int i = 0; i < 200; i++) {
          if (i == 20 && f == P_ENV + 3)
            down(0);
          if (i == 60)
            down(mono(k) ? 9 : 0);
          if (i == 70 && f != P_ENV + 3)
            down(mono(k) ? 8 : 0);
          if (i == 90)
            down(0);
          pass(6);
          memcpy(to + i * 512, heard, sizeof heard);
        }
        down(0);
      }
      double diff = 0, sum = 0;
      for (int i = 0; i < 200 * 512; i++) {
        diff += abs(a[i] - b[i]);
        sum += abs(a[i]);
      }
      if (diff < sum / 50) {
        printf("%s field %d barely changes: %f\n", names[k], f, diff / sum);
        assert(0);
      }
    }
}
static double renderDiff(int k, int flav, int knob, int low, int high) {
  static int32_t a[200 * 512], b[200 * 512];
  for (int go = 0; go < 2; go++) {
    blank();
    pickKind(k);
    song.hand[k].v[P_MIX + MIX_ROOM] = 0;
    song.hand[k].v[P_FX + FX_ECHO] = 0;
    song.hand[k].v[P_FLAV] = flav;
    for (int i = 0; i < 4; i++) song.hand[k].v[P_K + i] = moveStart[movesOf(&song.hand[k])[i]];
    song.hand[k].v[P_K + knob] = go ? high : low;
    pass(1500);
    seed = 1;
    lfoPhase = 0;
    memset(tones, 0, sizeof tones);
    clockPart = 0;
    down(1);
    int32_t *to = go ? b : a;
    for (int i = 0; i < 200; i++) {
      if (i == 60)
        down(mono(k) ? 9 : 0);
      if (i == 70)
        down(mono(k) ? 8 : 0);
      if (i == 90)
        down(0);
      pass(6);
      memcpy(to + i * 512, heard, sizeof heard);
    }
    down(0);
  }
  double diff = 0, sum = 0;
  for (int i = 0; i < 200 * 512; i++) {
    diff += abs(a[i] - b[i]);
    sum += abs(a[i]);
  }
  return diff / (sum + 1);
}
static void testFlavours(void) {
  // Every knob of every flavour does something, and the flavours differ in what they offer.
  for (int k = 0; k < KINDS; k++) {
    if (drum(k) || k == SPACE)
      continue;
    for (int f = 4; f <= lastFlavour(k); f++)
      for (int i = 0; i < 4; i++) {
        Patch probe = {.v = {[P_KIND] = k, [P_FLAV] = f}};
        int m = movesOf(&probe)[i], top = m == M_RATE ? RATES - 1 : 120;
        double d = renderDiff(k, f, i, m == M_RATE ? 0 : 5, top);
        if (d < 0.02) {
          printf("%s %s knob %s barely changes: %f\n", names[k], flavours[k][f], moveNames[m], d);
          assert(0);
        }
      }
    assert(memcmp(moveSets[k][0], moveSets[k][5], 4));
  }
  // A new flavour brings its own knobs, starting where they start.
  blank();
  pickKind(EARTH);
  turn(ENC_ALGORITHM, 4);
  assert(movesOf(patch())[2] == M_RATE && patch()->v[P_K + 2] == moveStart[M_RATE]);
  page = HOME;
  Field f = field(2);
  assert(f.max == RATES - 1 && f.words);
  // A wub layer's steps set its speed and play once.
  blank();
  pickKind(EARTH);
  turn(ENC_ALGORITHM, -8);
  tap(BTN_REC);
  pass(3000);
  down(1);
  pass(400);
  down(0);
  pass(200);
  tap(BTN_REC);
  assert(slot >= 0 && pulses(patch()) == M_WUB);
  for (unsigned i = 0; i < song.count; i++)
    if (velOf(song.note[i])) {
      unsigned e = song.note[i];
      song.note[i] = packNote(layerOf(e), atOf(e), noteOf(e), lenOf(e), velOf(e), 3, slideOf(e));
    }
  int n = hits[slot];
  pass(4000);
  assert(stepPace[slot] == 2);
  assert(hits[slot] - n <= 4);
  stopped();
}
static void testArp(void) {
  blank();
  pickKind(SPACE);
  for (int mode = 1; mode < ARP_MODES; mode++) {
    patch()->v[P_ARP] = mode;
    int n = hits[HAND];
    down(1 | 8 | 32);
    pass(1000);
    down(0);
    assert(hits[HAND] - n >= 7);
    pass(600);
    int end = hits[HAND];
    pass(500);
    assert(end == hits[HAND]);
  }
  // ARP on AIR, then latch it and play something else over it.
  blank();
  pickKind(AIR);
  tap(BTN_ARP);
  turn(ENC_KNOB1, 1);
  holdFor(BTN_ARP, 600);
  assert(holdByte);
  down(1 | 4);
  pass(50);
  down(0);
  int n = hits[HAND];
  pass(1000);
  assert(hits[HAND] - n > 4);
  down2(BTN_FX);
  pass(300);
  down(1u << 7);
  pass(50);
  assert(gestures);
  n = hits[HAND];
  pass(800);
  assert(hits[HAND] - n > 2);
  down(0);
  up2();
  assert(!gestures);
  holdFor(BTN_ARP, 600);
  pass(50);
  n = hits[HAND];
  pass(800);
  assert(hits[HAND] - n < 2);
  // A recorded chord goes on being arpeggiated.
  blank();
  pickKind(SPACE);
  tap(BTN_REC);
  while (songSub < 0) pass(5);
  down(1 | 4 | 16);
  pass(1500);
  down(0);
  pass(20);
  tap(BTN_REC);
  assert(notesIn(slot) == 3);
  while (songSub % (2 * BAR) > 30) pass(5);
  n = hits[0];
  pass(1400);
  assert(hits[0] - n > 6);
  stopped();
}
static void testSteps(void) {
  // (SUBMARINE: a flavour without a wub, so its steps keep their hits)
  blank();
  pickKind(EARTH);
  turn(ENC_ALGORITHM, 5);
  assert(pulses(patch()) < 0);
  tap(BTN_SEQ);
  assert(page == SEQ);
  down(1);
  pass(30);
  down(0);
  pass(30);
  assert(slot == 0 && stepHas(0));
  turn(ENC_KNOB1, 3);
  turn(ENC_KNOB2, 4);
  turn(ENC_KNOB3, 1);
  turn(ENC_KNOB4, 2);
  unsigned e = song.note[0];
  assert(lenOf(e) == 6 && slideOf(e) && repOf(e) == 3);
  tap(BTN_OCT_UP);
  assert(editBar == 1);
  down(1u << 26);
  pass(30);
  down(0);
  pass(30);
  assert(stepHas(31));
  down(1u << 26);
  pass(30);
  down(0);
  pass(30);
  assert(!stepHas(31));
  tap(BTN_PLAY);
  int n = hits[0];
  pass(8500);
  assert(hits[0] - n >= 6);
  stopped();
  // Every remix leaves a valid song, and undo returns the first one.
  blank();
  pickKind(THUNDER);
  tap(BTN_SEQ);
  for (int i = 0; i < 16; i += 2) {
    down(1u << whites[i]);
    pass(30);
    down(0);
    pass(30);
  }
  static Song kept;
  kept = song;
  for (int i = 0; i < REMIXES; i++) {
    down2(BTN_SEQ);
    pass(250);
    down(1u << whites[i]);
    pass(30);
    assert(validSong(&song));
    down(0);
    up2();
    assert(page == SEQ && memcmp(&kept, &song, sizeof song));
    tap(BTN_EDIT);
    assert(sameSong(&kept, &song));
  }
  // Fill the list. It must refuse politely and still fit in a save.
  while (song.count < NOTES) addNote(packNote(0, random32() % 32, random32() % 8, 1, 1, 1, 0));
  assert(!addNote(packNote(0, 0, 0, 1, 1, 1, 0)) && validSong(&song));
}
static void testGate(void) {
  // THUNDER blends in compression and recovers faster at short releases.
  int previous = 0;
  for (int r = 1; r <= PULSES; r++) {
    Strip s = {.gate = 256, .target = 256};
    uint8_t v[P_SIZE] = {[P_PULSE] = r};
    int buf[CHUNK][2] = {{24000, 1000}};
    drumComp(&s, buf, CHUNK, v);
    assert(s.target == 256);
    v[P_FX + FX_GATE] = 127;
    drumComp(&s, buf, CHUNK, v);
    assert(s.target < 256);
    buf[0][0] = 500;
    for (int i = 0; i < 100; i++) drumComp(&s, buf, CHUNK, v);
    assert(s.detector > previous);
    previous = s.detector;
    if (r == 1)
      assert(s.target > 256);
  }
  // The remaining layers keep their rhythmic gate or pulse.
  for (int k = 0; k < KINDS; k++) {
    if (k == THUNDER)
      continue;
    for (int rhythm = 2; rhythm < 5; rhythm++) {
      double last = 0, first = 0;
      for (int g = 0; g <= 120; g += 20) {
        blank();
        fresh(&song.stack[0], k);
        uint8_t *v = song.stack[0].v;
        v[P_USED] = 1;
        v[P_BARS] = 0;
        v[P_MIX + MIX_ROOM] = 0;
        v[P_PULSE] = rhythm;
        v[P_FX + FX_GATE] = g;
        v[P_FX + FX_ECHO] = 0;
        v[P_ARP] = 0;
        v[P_K + 3] = 0;
        for (int s = 0; s < 16; s += 4)
          addNote(packNote(0, s, !drum(k) ? 14 : s & 4 ? SNARE : KICK, !drum(k) ? 8 : 1, 3, 1, 0));
        tap(BTN_PLAY);
        pass(1000);
        double e = energy(4000);
        stopped();
        if (!g)
          first = last = e;
        assert(e < last * 1.4);
        last = e;
        if (g == 20 || g == 60)
          printf("%4.0f ", 100 * e / first);
      }
      printf("%-8s gate %s leaves %.0f%%\n", names[k], gateWords[rhythm - 1], 100 * last / first);
      assert(last < first * .7);
    }
  }
  // ALGORITHM changes release on THUNDER's FX page and flavour on HOME.
  blank();
  pickKind(THUNDER);
  tap(BTN_FX);
  turn(ENC_ALGORITHM, 2);
  assert(!strcmp(field(FX_GATE).name, "COMP"));
  assert(patch()->v[P_PULSE] == 6 && !patch()->v[P_FLAV]);
  tap(BTN_FX);
  turn(ENC_ALGORITHM, 2);
  assert(patch()->v[P_PULSE] == 6 && patch()->v[P_FLAV] == 2);
  // SELECT turns pages from HOME and leaves the tempo alone.
  int tempo = song.g[G_TEMPO];
  turn(ENC_SELECT, 1);
  assert(page == FX && song.g[G_TEMPO] == tempo);
  turn(ENC_SELECT, -3);
  assert(page == HOME);
}
static int addSteps(int k, int at, int n) {
  pickKind(k);
  tap(BTN_SEQ);
  for (int i = 0; i < n; i++) {
    down(1u << whites[at + i]);
    pass(30);
    down(0);
    pass(30);
  }
  tap(BTN_SEQ);
  return slot;
}
static void testUndo(void) {
  blank();
  int a = addSteps(THUNDER, 0, 3), b = addSteps(EARTH, 4, 4);
  assert(a == 0 && b == 1);
  // Undo on THUNDER touches THUNDER only, though EARTH was edited later.
  pickLayer(a);
  assert(slot == a);
  tap(BTN_EDIT);
  assert(slot < 0 && !notesIn(a) && notesIn(b) == 4);
  tap(BTN_EDIT);
  assert(slot == a && notesIn(a) == 3 && notesIn(b) == 4);
  pickLayer(b);
  assert(slot == b);
  // A second edit later, with a knob move in between: the knob stays.
  pass(4200);
  tap(BTN_SEQ);
  down(1);
  pass(30);
  down(0);
  pass(30);
  tap(BTN_SEQ);
  assert(notesIn(b) == 5);
  turn(ENC_KNOB1, 5);
  int knob = patch()->v[P_K];
  tap(BTN_EDIT);
  assert(notesIn(b) == 4 && patch()->v[P_K] == knob);
  // A layer with nothing to undo says so and changes nothing.
  static Song kept;
  kept = song;
  pickKind(AIR);
  tap(BTN_EDIT);
  kept.g[G_KIND] = AIR;
  assert(sameSong(&kept, &song));
  // Reset settings, undo it. Clear, go elsewhere, come back, undo it.
  pickLayer(b);
  holdFor(BTN_SAVE, 1000);
  assert(patch()->v[P_K] != knob);
  tap(BTN_EDIT);
  assert(patch()->v[P_K] == knob);
  holdFor(BTN_REC, 1200);
  assert(slot < 0 && !notesIn(b));
  turn(ENC_PRESETS, 1);
  tap(BTN_EDIT);
  assert(!notesIn(b));
  pickKind(EARTH);
  tap(BTN_EDIT);
  assert(slot == b && notesIn(b) == 4 && patch()->v[P_K] == knob);
  stopped();
  // Clear everything, and everything comes back.
  holdFor(BTN_REC, 2900);
  assert(!layersUsed() && !noteCount());
  tap(BTN_EDIT);
  assert(layersUsed() == 2 && noteCount() == 7);
  // Loops saved by the first 4.0 had a rhythm number in GATE.
  stopped();
  tap(BTN_SAVE);
  Song *f = (Song *)store;
  f->stack[0].v[P_PULSE] = 0;
  f->stack[0].v[P_FX + FX_GATE] = 5;
  setup();
  assert(layersUsed() == 2 && song.stack[0].v[P_PULSE] == 5 && song.stack[0].v[P_FX + FX_GATE] == 100);
  saved = 0;
}
static void testHold(void) {
  // Holding a step edits it. Tapping it cuts it.
  blank();
  addSteps(THUNDER, 0, 2);
  tap(BTN_SEQ);
  down(1);
  pass(60);
  turn(ENC_KNOB4, 2);
  turn(ENC_KNOB2, -1);
  down(0);
  pass(30);
  int found = 0;
  for (unsigned i = 0; i < song.count; i++)
    if (stepMatch(song.note[i], 0)) {
      found++;
      assert(repOf(song.note[i]) == 3 && velOf(song.note[i]) == 2);
    }
  assert(found == 1 && notesIn(slot) == 2);
  down(1);
  pass(600);
  down(0);
  pass(30);
  assert(notesIn(slot) == 2);
  down(1);
  pass(60);
  down(0);
  pass(30);
  assert(notesIn(slot) == 1);
}
static int gated(int bus, int tag) {
  int n = 0;
  for (int i = 0; i < TONES; i++)
    n += tones[i].on && tones[i].gate && tones[i].bus == bus && (tag < 0 || tones[i].tag == tag);
  return n;
}
// A layer playing chords takes one key at a time; on 1 NOTE keys stack.
static void testChords(void) {
  blank();
  pickKind(AIR);
  patch()->v[P_CHORD] = 4;
  patch()->v[P_ARP] = 0;
  advance();
  hold(HAND, 12, 3, MINE, 0, 0);
  int voices = gated(HAND, 12);
  assert(voices > 0);
  hold(HAND, 14, 3, 0, 100, 0);
  delayHit(HAND, 14, 3, 1);
  advance();
  assert(gated(HAND, 12) == voices && gated(HAND, 14) == 0);
  patch()->v[P_ARP] = 1;
  advance();
  hold(HAND, 16, 3, 0, 100, 0);
  patch()->v[P_ARP] = 0;
  advance();
  assert(gated(HAND, 12) == voices && gated(HAND, -1) == voices);
  letGo(HAND, 12, MINE);
  assert(gated(HAND, 16) == voices);
  patch()->v[P_CHORD] = 0;
  advance();
  assert(gated(HAND, -1) == 2);
  patch()->v[P_CHORD] = 4;
  advance();
  assert(gated(HAND, -1) == voices);
  letGo(HAND, 14, 0);
  letGo(HAND, 16, 0);
  assert(!gated(HAND, -1));
  const int kinds[] = {SUN, AIR, SEA, ICE, MOON};
  for (unsigned k = 0; k < sizeof kinds / sizeof *kinds; k++) {
    blank();
    pickKind(kinds[k]);
    patch()->v[P_CHORD] = 4;
    down(1);
    pass(60);
    int one = gated(HAND, -1);
    assert(one > 0);
    down(1 | 4);
    pass(60);
    down(1 | 4 | 16);
    pass(60);
    assert(gated(HAND, -1) == one);
    int top = players[HAND].h[players[HAND].n - 1].note;
    assert(gated(HAND, top) == one);
    down(1 | 4);
    pass(60);
    assert(gated(HAND, -1) == one && gated(HAND, top) == 0);
    down(0);
    pass(60);
    assert(gated(HAND, -1) == 0);
    patch()->v[P_CHORD] = 0;
    down(1 | 4 | 16);
    pass(60);
    assert(gated(HAND, -1) >= 3);
    down(0);
    pass(60);
  }
}
static void testPictures(void) {
  for (int k = 0; k < KINDS; k++) {
    blank();
    pickKind(k);
    pass(1500);
    tap(BTN_HOME);
    pass(120);
    lfoPhase = 0;
    unsigned quietPicture = hash();
    down(drum(k) ? 1 : 1 | 2 | 16);
    pass(90);
    assert(hash() != quietPicture);
    down(0);
  }
}
static void loudFrom(int from) {
  // Eight full layers, everything up, every pad: never past the limiter.
  blank();
  for (int i = 0; i < LAYERS; i++) {
    fresh(&song.stack[i], (i + from) % KINDS);
    uint8_t *v = song.stack[i].v;
    v[P_USED] = 1;
    v[P_BARS] = 0;
    v[P_MIX] = 127;
    v[P_FX + FX_DIRT] = i * 18;
    v[P_FX + FX_ECHO] = 120;
    v[P_MIX + MIX_ROOM] = 127;
    v[P_FX] = i & 1 ? 20 : 110;
    v[P_K + 3] = i > 3 ? 120 : 0;
    v[P_FX + FX_GATE] = i * 16;
    v[P_PULSE] = i + 1;
    v[P_LFO + 2] = 127;
    v[P_LFO + 3] = i % LFO_TARGETS;
    v[P_FLAV] = i;
    for (int s = 0; s < 16; s += 2)
      for (int c = 0; c < 3; c++)
        addNote(packNote(i, s, !drum((i + from) % KINDS) ? 10 + c * 2 + s : c, 3, 3, 2, 0));
  }
  song.g[G_FEED] = 122;
  song.g[G_ROOM] = 127;
  assert(validSong(&song));
  tap(BTN_PLAY);
  peak = 0;
  pass(4000);
  down2(BTN_FX);
  pass(250);
  for (int i = 0; i < 16; i++) {
    down(1u << whites[i]);
    pass(350);
  }
  down(0);
  turn(ENC_KNOB1, -14);
  turn(ENC_KNOB2, 30);
  turn(ENC_KNOB3, 30);
  turn(ENC_KNOB4, 30);
  pass(1000);
  down(0x5555555);
  pass(1500);
  down(0);
  up2();
  assert(!sweep && !drive && !throwing && !feedBoost);
  pass(1000);
  printf("eight layers and every pad: peak %d\n", peak);
  assert(peak > 15000 && peak <= 30000);
  stopped();
  pass(15000);
  holdFor(BTN_HOME, 700);
  pass(1000);
}
static void testLoud(void) {
  loudFrom(0);
  loudFrom(4);
}
static void locked(int t0) {
  int k = hostTicks - t0;
  assert(running);
  assert(songSub >= 4 * (k - 1) && songSub <= 4 * k - 1);
}
static void testSync(void) {
  blank();
  fresh(&song.stack[0], EARTH);
  song.stack[0].v[P_USED] = 1;
  song.stack[0].v[P_BARS] = 0;
  for (int s = 0; s < 16; s += 4) addNote(packNote(0, s, 0, 3, 3, 2, 0));
  // Ticks alone set the tempo; the loop waits for the computer's start.
  hostBpm100 = 12800;
  pass(600);
  assert(!running && bpm() == 128 && clockLeads());
  int t0 = hostTicks;
  hostSays = CLOCK_START;
  block();
  for (int i = 0; i < 40; i++) {
    pass(200);
    locked(t0);
  }
  hostBpm100 = 13333;
  for (int i = 0; i < 40; i++) {
    pass(200);
    locked(t0);
  }
  assert(bpm() == 133);
  page = GLOBAL;
  turn(ENC_KNOB1, 5);
  assert(bpm() == 133);
  page = HOME;
  printf("followed %d ticks to step %d\n", hostTicks - t0, songSub);
  hostSays = CLOCK_STOP;
  block();
  block();
  assert(!running);
  // With no clock coming, PLAY runs on its own tempo again.
  pass(1200);
  assert(!clockLeads());
  tap(BTN_PLAY);
  pass(1000);
  assert(running && songSub > 170 && songSub < 260);  // about 213 at 133
  stopped();
  // A start from the computer while it plays begins again from the top.
  hostBpm100 = 12000;
  tap(BTN_PLAY);
  pass(500);
  t0 = hostTicks;
  hostSays = CLOCK_START;
  block();
  pass(1000);
  locked(t0);
  hostSays = CLOCK_STOP;
  block();
  block();
  assert(!running);
  pass(1200);
}
// SYNC on SEND: the loop's own clock goes out, and nothing coming in is followed.
static void testSend(void) {
  blank();
  hostBpm100 = 12800;
  song.g[G_SYNC] = 2;
  pass(100);
  outIn = 0;
  int ticks = 0, starts = 0, stops = 0, since = 0, from = 0;
  for (int b = 0; b < 1300; b++) {  // 120 BPM: 48 ticks a second, playing or not
    if (b == 200 || b == 900)
      buttonTaps = buttonsNow = 1u << BTN_PLAY;
    if (b == 201 || b == 901)
      buttonsNow = 0;
    if (b == 700)  // over to OFF and back while it plays: in again on a bar
      song.g[G_SYNC] = 1;
    if (b == 720)
      song.g[G_SYNC] = 2;
    block();
    assert(!clockLeads());
    for (int i = 0; i < outIn; i++) {
      int what = outbox[i] & 255;
      assert(what == 0xf8 || what == 0xfa || what == 0xfc);
      if (what == 0xfa) {
        assert(running && songSub >= 0 && songSub % BAR < 4 && (outbox[i + 1] & 255) == 0xf8);
        since = 0;
        from = songSub / BAR * BAR;
        starts++;
      }
      stops += what == 0xfc;
      ticks += what == 0xf8;
      since += what == 0xf8;
    }
    if (starts && stops < starts)
      assert(since - 1 == (songSub - from) / 4);
    outIn = 0;
  }
  printf("sent %d ticks\n", ticks);
  assert(starts == 2 && stops == 2 && ticks > 48 * 1280 * 0.0058 - 3 && ticks < 48 * 1280 * 0.0058055 + 3);
  // After the count-in for a take, the start falls on the first beat.
  buttonTaps = 1u << BTN_REC;
  for (starts = 0; !starts;) {
    outIn = 0;
    block();
    for (int i = 0; i < outIn; i++) starts += (outbox[i] & 255) == 0xfa;
    assert(!starts == (songSub < 0));
  }
  song.g[G_SYNC] = 0;
  hostBpm100 = 0;
  outIn = 0;
  stopped();
  outIn = 0;
}
static void testBare(void) {
  blank();
  pickKind(AIR);
  pass(1500);
  tap(BTN_HOME);
  page = HOME;
  bare = 0;
  pass(200);
  unsigned full = hash();
  const uint16_t *fb = screenPixels();
  tap(BTN_HOME);
  pass(120);
  assert(bare && page == HOME && hash() != full);
  for (int i = 0; i < 240 * 240; i++)
    assert(fb[i] != (uint16_t)(INK >> 8 | INK << 8) || i / 240 < 235);  // no header and no dials
  // A turned knob shows itself, then leaves.
  turn(ENC_KNOB2, 3);
  pass(120);
  int strip = fb[240 * 208 + 200];
  assert(strip == (uint16_t)(INK >> 8 | INK << 8));
  pass(1500);
  int dark = 0;
  for (int i = 0; i < 240; i++) dark += fb[240 * 208 + i] == (uint16_t)(INK >> 8 | INK << 8);
  assert(dark < 200);
  // From another page HOME comes home first. Held, it silences and changes nothing.
  tap(BTN_FX);
  pass(100);
  assert(page == FX);
  tap(BTN_HOME);
  pass(100);
  assert(page == HOME && bare);
  holdFor(BTN_HOME, 700);
  assert(bare);
  pass(1800);
  tap(BTN_HOME);
  pass(100);
  assert(!bare);
  // The battery: steady at an edge, and it falls and rises a bar at a time.
  cellRaw = 600;
  pass(20000);
  assert(bars() == 3);
  for (int i = 0; i < 20; i++) {
    cellRaw = i & 1 ? 589 : 593;
    pass(1000);
  }
  assert(bars() <= 3 && bars() >= 2);
  int was = bars(), moved = 0;
  for (int i = 0; i < 40; i++) {
    cellRaw = i & 1 ? 589 : 592;
    pass(1000);
    moved += bars() != was;
    was = bars();
  }
  assert(moved < 2);
  cellRaw = 545;
  pass(20000);
  assert(bars() == 1);
  cellRaw = 500;
  pass(20000);
  assert(bars() == 0);
  cellRaw = 640;
  pass(20000);
  assert(bars() == 3);
  cellRaw = -1;
  pass(2000);
  assert(bars() == -1);
  cellRaw = 600;
  pass(1500);
  assert(bars() == 3);
}
// Inspect the cutoff and transient at the same instant for each clock.
static void testBassPhase(void) {
  blank();
  pickKind(EARTH);
  patch()->v[P_K + 1] = 127;
  prepareBus(HAND);
  lfoPhase = 0;
  freePhase = 0x10000000u;  // halfway through an eighth-note cycle
  Tone initial = *startTone(HAND, EARTH, 36, 14, 1, 3, 0, 0, 0);
  int cut[5], out[CHUNK][2] = {0};
  for (int i = 0; i < 5; i++) {
    patch()->v[P_CHORD] = i == 4 ? 125 : i;
    Tone v = initial;
    renderTone(&v, out, CHUNK);
    cut[i] = v.cut;
    assert((v.pu != 0) == (i == 4));
  }
  assert(cut[1] > cut[0] && cut[2] == cut[1] && cut[3] == cut[1]);
  patch()->v[P_CHORD] = 0;
  hush(255);
  block();
}
static void testAutomation(void) {
  testBassPhase();
  blank();
  pickKind(FIRE);
  assert(sizeof(Song) == 8856 && validSong(&song));
  turn(ENC_ALGORITHM, 8);
  tap(BTN_SEL);
  turn(ENC_KNOB1, 2);
  turn(ENC_ALGORITHM, 31);
  assert(patch()->v[P_CHORD] == 126 && patch()->v[P_FLAV] == 8);
  tap(BTN_SEQ);
  down(1);
  turn(ENC_ALGORITHM, 1);
  assert(lockView());
  int original = patch()->v[P_K + 1];
  turn(ENC_KNOB2, 2);
  turn(ENC_KNOB3, 10);
  turn(ENC_ALGORITHM, 1);
  turn(ENC_KNOB1, -3);
  turn(ENC_KNOB4, 12);
  down(0);
  assert(stepHas(0) && noteCount() == 1 && song.count == 5);
  assert(patch()->v[P_K + 1] == original && validSong(&song));
  tap(BTN_PLAY);
  assert(lockMask && busK[slot][1] == original + 6 && busK[slot][2] == RATES - 1);
  assert(patchOf(slot, FIRE)->v[P_FX] == 55 && patchOf(slot, FIRE)->v[P_FX + FX_DIRT] == 36);
  pass(140);
  assert(!lockMask && busK[slot][1] == original);
  down2(BTN_FX);
  tapNow(BTN_REC);
  assert(padTake == slot && !recording);
  int at = songSub / STEP;
  down((1u << whites[9]) | (1u << whites[15]));
  pass(150);
  down(0);
  up2();
  assert(padTake < 0 && findEvent(at, 0) >= 0 && findEvent(at + 1, 0) >= 0);
  tap(BTN_PLAY);
  assert(!loopPads && !lockMask);
  tap(BTN_EDIT);
  assert(findEvent(at, 0) < 0 && findEvent(0, P_K + 1) >= 0);
  tap(BTN_EDIT);
  assert(findEvent(at, 0) >= 0);
  pass(300);
  assert(!saveSong());
  Song copy = song;
  clearAll();
  startSong();
  assert(!memcmp(&copy, &song, sizeof song));
  readAutomation(at);
  assert(loopPads == (FREEZE | SWELL));
  patch()->v[P_MUTE] = 1;
  readAutomation(at);
  assert(!loopPads);
  patch()->v[P_MUTE] = 0;
  readAutomation(at + 2);
  assert(!loopPads);
  page = SEQ;
  editBar = 0;
  down(1);
  turn(ENC_ALGORITHM, 1);
  turn(ENC_KNOB2, -100);
  assert(noteOf(song.note[findEvent(0, P_K + 1)]) == 0);
  turn(ENC_KNOB2, -1);
  down(0);
  assert(findEvent(0, P_K + 1) < 0 && stepHas(0));
  strikeKey(0, 40);
  assert(!stepHas(0) && findEvent(0, P_FX) < 0 && findEvent(at, 0) >= 0);
  assert(!validByte(THUNDER, P_FLAV, 8) && !validByte(SUN, P_CHORD, 5));
  unsigned e = eventAt(7, 255, 0, 65535);
  assert(automation(e) && layerOf(e) == 7 && atOf(e) == 255 && !velOf(e));
  assert(!automation(packNote(7, 255, 127, 512, 3, 4, 1)));
}
static void midi(int status, int a, int b) {
  inbox[inIn++ & 63] = (unsigned)status | (unsigned)a << 8 | (unsigned)b << 16;
}
static int midiDown(void) {
  int n = 0;
  for (int k = KEY_COUNT; k < SENDERS; k++) n += sent[k].on;
  return n;
}
// Notes over USB or the MIDI jack play the layer in hand, on the chosen channel.
static void testMidi(void) {
  blank();
  inFrom = MIDI_TRS;
  pickKind(EARTH);
  assert(!song.g[G_MIDI]);
  midi(0x95, 36, 127);
  block();
  assert(players[HAND].n == 1 && players[HAND].h[0].vel == 3);
  // A hold latches keys, never MIDI, and velocity zero is an end too.
  holdByte = 1;
  midi(0x95, 36, 0);
  block();
  block();
  holdByte = 0;
  assert(!players[HAND].n && !midiDown());
  // ALGORITHM on SETUP picks the channel. It leaves the flavour alone.
  page = SETUP;
  int flavour = patch()->v[P_FLAV];
  turn(ENC_ALGORITHM, 6);
  assert(song.g[G_MIDI] == 6 && patch()->v[P_FLAV] == flavour);
  page = HOME;
  midi(0x94, 36, 100);
  midi(0xb5, 1, 64);
  midi(0xe5, 0, 64);
  block();
  assert(!players[HAND].n);
  static const uint8_t force[][2] = {{1, 1}, {42, 1}, {43, 2}, {85, 2}, {86, 3}, {127, 3}};
  for (int i = 0; i < 6; i++) {
    midi(0x95, 40, force[i][0]);
    block();
    assert(players[HAND].n == 1 && players[HAND].h[0].vel == force[i][1]);
    midi(0x85, 40, 64);
    block();
    assert(!players[HAND].n);
  }
  // Every pitch sounds where it was sent, in any scale and on any layer.
  for (int k = 0; k < KINDS; k++)
    for (int scale = 0; scale <= SCALE_CHROMATIC; scale++) {
      kind = k;
      song.g[G_SCALE] = scale;
      song.g[G_KEY] = scale;
      for (int pitch = 0; pitch < 128; pitch++) {
        int n = noteFrom(pitch);
        if (drum(k)) {
          assert(n >= 0 && n < ROWS);
          continue;
        }
        assert(n >= 0 && n < 128 && pitchOf(k, n, 0) % 12 == pitch % 12);
        if (pitch >= home[k] - 19 && pitch <= home[k] + 44 && pitch >= 24 && pitch <= 108)
          assert(pitchOf(k, n, 0) == pitch);
      }
    }
  kind = THUNDER;
  assert(noteFrom(36) == KICK && noteFrom(38) == SNARE && noteFrom(42) == HAT && noteFrom(46) == OPEN_HAT &&
         noteFrom(39) == CLAP && noteFrom(37) == RIM && noteFrom(45) == TOM && noteFrom(70) == SHAKER);
  // Turning to another layer ends what MIDI holds, and the late note-off is harmless.
  blank();
  song.g[G_MIDI] = song.g[G_SCALE] = song.g[G_KEY] = 0;
  pickKind(EARTH);
  midi(0x90, 40, 100);
  block();
  assert(players[HAND].n == 1);
  turn(ENC_PRESETS, 1);
  assert(!players[HAND].n && !midiDown());
  midi(0x80, 40, 0);
  block();
  // All notes off, and a burst larger than the player leaves nothing behind.
  for (int i = 0; i < 30; i++) midi(0x90, 40 + i, 100);
  for (int i = 0; i < 30; i++) midi(0x80, 40 + i, 0);
  for (int i = 0; i < 6; i++) block();
  assert(!players[HAND].n && !midiDown());
  midi(0x90, 50, 100);
  midi(0x90, 52, 100);
  block();
  midi(0xb0, 123, 0);
  block();
  assert(!players[HAND].n && !midiDown());
  // MIDI records like the keys, and a save keeps the channel.
  pickKind(EARTH);
  song.g[G_MIDI] = 6;
  tap(BTN_REC);
  while (songSub < STEP) block();
  midi(0x95, 36, 127);
  pass(200);
  midi(0x85, 36, 0);
  pass(200);
  tap(BTN_REC);
  assert(slot >= 0 && notesIn(slot) == 1);
  stopped();
  tap(BTN_SAVE);
  setup();
  assert(song.g[G_MIDI] == 6 && layersUsed() == 1);
  saved = 0;
  inFrom = MIDI_BLE;
}
// A loop's sound that no note holds and no timer ends would ring for good.
static int stray(int bus) {
  const Player *q = &players[bus];
  int n = 0;
  for (int i = 0; i < TONES; i++) {
    const Tone *v = &tones[i];
    if (!v->on || !v->gate || v->bus != bus || v->live || v->off)
      continue;
    int kept = 0;
    for (int k = 0; k < q->n; k++) kept |= !q->h[k].live && q->h[k].note == v->tag;
    n += !kept;
  }
  return n;
}
static void onlyLayer(int k, int flav, int chord, int arp) {
  Patch *p = &song.stack[0];
  fresh(p, k);
  p->v[P_FLAV] = flav;
  p->v[P_USED] = p->v[P_BARS] = 1;
  if (!mono(k))
    p->v[P_CHORD] = chord;
  p->v[P_ARP] = arp;
  song.count = 0;
}
static unsigned rolled;
static int roll(int n) {
  rolled = rolled * 1664525u + 1013904223u;
  return (int)(rolled >> 16) % n;
}
// HITS repeats a step inside its own length, and every repeat ends with it.
static void testHits(void) {
  for (int k = 0; k < KINDS; k++)
    for (int chord = 0; chord < (drum(k) || mono(k) ? 1 : 5); chord += 2)
      for (int len = 1; len <= 4; len++)
        for (int rep = 1; rep <= 4; rep++) {
          int flav = 0;
          blank();
          onlyLayer(k, flav, chord, 0);
          while (pulses(&song.stack[0]) >= 0 && flav < lastFlavour(k)) onlyLayer(k, ++flav, chord, 0);
          assert(pulses(&song.stack[0]) < 0);
          if (k == RAIN)
            song.stack[0].v[P_K + 3] = 0;  // POUR scatters drops of its own
          song.note[0] = packNote(0, 4, drum(k) ? SNARE : 14, len, 3, rep, 0);
          song.count = 1;
          tap(BTN_PLAY);
          while (songSub < 4 * STEP - 1) block();
          int n = hits[0];
          while (songSub < 7 * STEP) {
            block();
            assert(!stray(0));
          }
          assert(hits[0] - n == rep);
          assert(!gated(0, -1) && !players[0].n);
        }
  // Whatever overlaps: chords, slides, the arpeggiator and shared steps.
  for (int round = 0; round < 400; round++) {
    int k;
    do k = roll(KINDS);
    while (drum(k));
    blank();
    int flav = roll(lastFlavour(k) + 1), chord = roll(5), arp = roll(3) ? 0 : 1 + roll(ARP_MODES - 1);
    onlyLayer(k, flav, chord, arp);
    song.g[G_SWING] = roll(12);
    for (int i = 0; i < 14; i++) {
      int at = roll(16), note = 7 + roll(14), len = 1 + roll(8), rep = 1 + roll(4);
      song.note[i] = packNote(0, at, note, len, 3, rep, roll(2));
    }
    song.count = 14;
    tap(BTN_PLAY);
    while (songSub < BAR + 2 * BEAT) {
      block();
      assert(!stray(0));
    }
    tap(BTN_PLAY);
    assert(!gated(0, -1));
  }
}
int main(int argc, char **argv) {
  setup();
  pass(100);
  struct {
    const char *n;
    void (*f)(void);
  } all[] = {{"sounds", testSounds}, {"stack", testStack},
             {"pages", testPages},   {"knobs", testKnobs},
             {"arp", testArp},       {"steps", testSteps},
             {"gate", testGate},     {"undo", testUndo},
             {"hold", testHold},     {"pictures", testPictures},
             {"loud", testLoud},     {"bare", testBare},
             {"sync", testSync},     {"flavours", testFlavours},
             {"chords", testChords}, {"automation", testAutomation},
             {"midi", testMidi},     {"send", testSend},
             {"hits", testHits}};
  for (unsigned i = 0; i < sizeof all / sizeof *all; i++)
    if (argc < 2 || !strcmp(argv[1], all[i].n)) {
      all[i].f();
      printf("%s passed\n", all[i].n);
      fflush(stdout);
    }
}
