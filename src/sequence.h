// SPDX-License-Identifier: GPL-3.0-only
// Runs in the audio interrupt: the clock, the stack's notes, held keys, the
// arpeggiator and repeats. Recorded notes and live keys take the same path,
// so ARP, CHORD and every knob keep working on a part after it is recorded.
enum { HOLDING = 8, LATER = 24, ARP_MODES = 9 };
static const uint8_t arpPeriod[] = {96, 48, 32, 24, 16, 12};
static const uint8_t paths[][16] = {{0, 4, 2, 5, 1, 6, 3, 4, 0, 5, 2, 7, 3, 6, 1, 4},
                                    {0, 2, 1, 3, 2, 4, 3, 5, 4, 6, 5, 7, 6, 8, 4, 2},
                                    {0, 4, 0, 7, 2, 4, 1, 6, 0, 4, 2, 7, 3, 5, 1, 8}};
typedef struct {
  uint8_t note, vel, live;
  int left;
} Held;
typedef struct {
  Held h[HOLDING];
  int n, at, wait, arping, single;
} Player;
static Player players[BUSES];
static struct {
  uint8_t on, bus, note;
  int vel, in;
} later[LATER];
static int kindOf(int bus) {
  return bus < LAYERS ? song.stack[bus].v[P_KIND] : bus == HAND ? handKind : friendKind;
}
static int arpMode(const Patch *p) { return p->v[P_ARP]; }
static unsigned gateClock[BUSES];
static void flash(int bus, int note) {
  hits[bus] = hits[bus] + 1;
  lastHit[bus] = note;
}

static void strikeDrum(int bus, int note, int gain, int off) {
  hitDrum(bus, kindOf(bus), note & 7, gain, off);
  gateClock[bus] = 0;
  flash(bus, note);
}
static void delayHit(int bus, int note, int gain, int in) {
  for (int i = 0; i < LATER; i++)
    if (!later[i].on) {
      later[i].on = 1;
      later[i].bus = bus;
      later[i].note = note;
      later[i].vel = gain;
      later[i].in = in;
      return;
    }
}
static void strike(int bus, int note, int vel, int live, int slide) {
  int kind = kindOf(bus);
  const Patch *p = patchOf(bus, kind);
  if (drum(kind)) {
    int gain = 96 + vel * 53;
    strikeDrum(bus, note, gain, 0);
    // ROLL: the strike rumbles away in ever softer repeats.
    // POUR: it brings a scatter of other drops with it.
    if (kind == RAIN)
      for (int i = busK[bus][3] * 7 / 127; i > 0; i--)
        delayHit(bus, (int)(dice() % 3) * (dice() & 1 ? 1 : 3) & 7, gain * (int)(30 + dice() % 50) / 127,
                 2 + (int)(dice() % 44));
    int rolls = kind == RAIN || (note & 7) == HAT ? 0 : busK[bus][3] * 5 / 127;
    for (int i = 1; i <= rolls; i++) delayHit(bus, note, gain * (6 - i) / 9, i * 12);
    if ((gestures | loopPads) & ROLL)
      for (int i = 1; i < 4; i++) delayHit(bus, note, gain * 7 / 8, i * 6);
    return;
  }
  int c = mono(kind) ? 0 : p->v[P_CHORD];
  // Pair chord tones that start and stop together. Keep the two halves
  // on opposite sides even when ECO narrows the oscillator stereo image.
  int section = kind == AIR || kind == SEA || kind == SUN;
  int count = chordSize[c], voices = section ? (count + 1) / 2 : count;
  for (int i = 0; i < voices; i++) {
    int index = section ? 2 * i : i;
    Tone *v = startTone(bus, kind, pitchOf(kind, note, chords[c][index]), note, live, vel, slide, 0, i != 0);
    if (!v || !section || count == 1)
      continue;
    v->pan = i == 0 ? -48 : i == 1 ? 48 : 0;
    if (index + 1 < count)
      v->partner = note_inc(pitchOf(kind, note, chords[c][index + 1]));
  }
  flash(bus, note);
}
// A layer playing chords sounds one key at a time: a new key takes over
// from the last, as on the mono layers, so stacked chords cannot pile up
// voices. On 1 NOTE the keys still build a chord of their own.
static int oneChord(int bus, int kind) {
  return !drum(kind) && !mono(kind) && chordSize[patchOf(bus, kind)->v[P_CHORD]] > 1;
}
static void lift(int bus, int i) {
  Player *q = &players[bus];
  Held h = q->h[i];
  q->n--;
  for (int k = i; k < q->n; k++) q->h[k] = q->h[k + 1];
  if (q->arping)
    return;
  int kind = kindOf(bus);
  if (drum(kind))
    return;
  if (mono(kind) && q->n) {
    Held *top = &q->h[q->n - 1];
    if (i == q->n)
      startTone(bus, kind, pitchOf(kind, top->note, 0), top->note, top->live, top->vel, 0, 0, 0);
  } else if (oneChord(bus, kind) && q->n) {
    release(bus, h.note, h.live);
    if (i < q->n)
      return;
    Held *top = &q->h[q->n - 1];
    strike(bus, top->note, top->vel, top->live, 0);
  } else
    release(bus, h.note, h.live);
}
static void hold(int bus, int note, int vel, int live, int left, int slide) {
  Player *q = &players[bus];
  for (int i = 0; i < q->n; i++)
    if (q->h[i].note == note && q->h[i].live == live) {
      for (int k = i; k < q->n - 1; k++) q->h[k] = q->h[k + 1];
      q->n--;
      break;
    }
  // A played bass or chord key wins over its loop. Keep the loop's remaining
  // duration underneath it so releasing the key can resume the right note.
  int kind = kindOf(bus), chord = oneChord(bus, kind);
  int priority = kind == EARTH || kind == FIRE || chord;
  if (priority && !q->arping && !live && q->n == HOLDING && q->h[0].live)
    return;
  if (q->n == HOLDING)
    lift(bus, 0);
  if (!q->n) {
    q->at = 0;
    q->wait = 0;
    q->single = chord;
  }
  int pos = q->n++;
  if (priority && !q->arping && !live) {
    while (pos && q->h[pos - 1].live) {
      q->h[pos] = q->h[pos - 1];
      pos--;
    }
  }
  q->h[pos] = (Held){note, vel, live, left};
  if (!q->arping && pos == q->n - 1) {
    if (pos && chord)
      release(bus, q->h[pos - 1].note, q->h[pos - 1].live);
    strike(bus, note, vel, live, slide);
  }
}
static void letGo(int bus, int note, int who) {
  Player *q = &players[bus];
  for (int i = 0; i < q->n; i++)
    if (q->h[i].live == who && q->h[i].note == note) {
      lift(bus, i);
      return;
    }
}
static void arpStep(int bus) {
  Player *q = &players[bus];
  int kind = kindOf(bus);
  const Patch *p = patchOf(bus, kind);
  const uint8_t *a = p->v + P_ARP;
  int period = arpPeriod[a[1]], off = 1 + period * a[3] / 108, mode = a[0];
  Held h[HOLDING];
  for (int i = 0; i < q->n; i++) {
    int k = i;
    for (; k && h[k - 1].note > q->h[i].note; k--) h[k] = h[k - 1];
    h[k] = q->h[i];
  }
  int hit = drum(kind), c = hit || mono(kind) ? 0 : p->v[P_CHORD], size = chordSize[c], set = q->n * size;
  int m = set * (hit ? 1 : a[2]), at = q->at++, j = at % m;
  if (mode == 2)
    j = m - 1 - j;
  if (mode == 3 && m > 1) {
    j = at % (2 * m - 2);
    if (j >= m)
      j = 2 * m - 2 - j;
  }
  if (mode == 4)
    j = dice() % m;
  if (mode >= 5 && mode < 8)
    j = paths[mode - 5][at & 15] % m;
  arpAt[bus] = at;
  for (int i = 0; i < (mode == 8 ? set : 1); i++) {
    if (mode == 8)
      j = (at / 2 % (hit ? 1 : a[2])) * set + i;
    Held *x = &h[j % set / size];
    if (hit) {
      strikeDrum(bus, x->note, 60 + x->vel * 53 + (at & 1 ? 0 : 30), a[3] < 120 ? off : 0);
      continue;
    }
    int midi = pitchOf(kind, x->note, chords[c][j % set % size]) + 12 * (j / set);
    while (midi > 103) midi -= 12;
    startTone(bus, kind, midi, x->note, x->live, x->vel, 0, off, 0);
    // STARS: now and then a note throws a spark two octaves up.
    if (kind == SPACE && (int)(dice() & 255) < busK[bus][3]) {
      int high = midi + 24;
      while (high > 103) high -= 12;
      startTone(bus, kind, high, 127, x->live, 1, 0, off / 2 + 2, 1);
    }
    flash(bus, x->note);
  }
}
// Read automation before notes, even when a lock was added after the note.
// Pad timing follows transport so reverse and loop cannot trap themselves.
static void readAutomation(int step) {
  unsigned pads = 0, previous = lockMask;
  lockMask = 0;
  unsigned bit = 1u << (step & 15);
  for (unsigned first = 0; first < song.count; first += 32) {
    if (!(eventSteps[first >> 5] & bit))
      continue;
    for (unsigned i = first; i < first + 32 && i < song.count; i++) {
      unsigned e = song.note[i];
      if (!automation(e))
        continue;
      int b = layerOf(e);
      const Patch *p = &song.stack[b];
      if (!p->v[P_USED] || atOf(e) != (step & (steps(p->v[P_BARS]) - 1)))
        continue;
      if (!(e & LOCK)) {
        if (soloMask ? (soloMask >> b & 1) : !p->v[P_MUTE])
          pads |= noteOf(e) | (lenOf(e) - 1) << 7;
        continue;
      }
      int field = lenOf(e) - 1, value = noteOf(e);
      if (!lockField(field) || (field == P_ARP && value >= ARP_MODES) ||
          (field == P_ARP + 1 && value >= RATES))
        continue;
      if (!(lockMask >> b & 1))
        stepPatch[b] = *p;
      lockMask |= 1u << b;
      stepPatch[b].v[field] = value;
    }
  }
  loopPads = pads;
  // Strike-time controls (roll, glide) must also see the first chunk.
  for (int b = 0; b < LAYERS; b++)
    if ((previous | lockMask) >> b & 1)
      for (int i = 0; i < 4; i++) busK[b][i] = patchOf(b, kindOf(b))->v[P_K + i];
}
static void playNotes(void) {
  int at[LAYERS], f = songSub % STEP, s = songSub / STEP;
  if (!f)
    readAutomation(s);
  unsigned pads = gestures | loopPads;
  int window = pads & LOOP_HALF ? 2 : pads & LOOP_BEAT ? 4 : 0;
  static int base, lastWindow;
  if (window && window != lastWindow)
    base = s & ~(window - 1);
  lastWindow = window;
  // Events start on a step or its swung subdivision. Ratchets, held
  // notes and the arpeggiator have independent clocks in advance().
  if (f && f != song.g[G_SWING])
    return;
  if (window)
    s = base + s % window;
  for (int b = 0; b < LAYERS; b++) {
    int len = steps(song.stack[b].v[P_BARS]);
    at[b] = s & (len - 1);
    if (pads & REVERSE)
      at[b] = len - 1 - at[b];
  }
  for (unsigned i = 0; i < song.count; i++) {
    unsigned e = song.note[i];
    int b = layerOf(e), when = atOf(e);
    if (!velOf(e) || when != at[b] || f != (when & 1 ? song.g[G_SWING] : 0) || !song.stack[b].v[P_USED])
      continue;
    int note = noteOf(e), kind = song.stack[b].v[P_KIND];
    if ((pads & LIFT) && !drum(kind))
      note = note >= CHROMA ? clamp(note + 12, CHROMA, 127) : clamp(note + 7, 0, CHROMA - 1);
    // A layer that beats in time takes its step's speed in place of hits.
    int paces = pulses(&song.stack[b]) >= 0;
    if (paces)
      stepPace[b] = repOf(e) - 1;
    hold(b, note, velOf(e), 0, lenOf(e) * STEP / 2 - 1, slideOf(e));
    // The hits share the step, or a shorter note's own length: one that came
    // after the release would have nothing left to end it.
    int room = !drum(kind) && lenOf(e) < 2 ? STEP / 2 : STEP;
    if (!paces)
      for (int r = 1; r < repOf(e); r++) delayHit(b, note, velOf(e), r * room / repOf(e));
  }
}
static volatile int bell;
static int freeSub;
// SYNC on SEND: 24 ticks a beat out over USB, always, and start and stop with
// the loop. Joining halfway through waits for the next bar, so both agree on it.
static void sendClock(void) {
  static int at, started;
  int on = song.g[G_SYNC] == 2 && (!linked || host), go = on && running && songSub >= 0;
  at = running ? songSub : at + 1;
  if (started && !go)
    midi_send(0xfc, started = 0, 0);
  if (go && (!songSub || (!started && !(songSub % BAR)))) {
    midi_send(0xfa, 0, 0);
    started = 1;
  }
  if (on && !(at & 3))
    midi_send(0xf8, 0, 0);
}
static void advance(void) {
  if (running) {
    songSub = songSub + 1;
    if (songSub >= 0 && !(songSub % BAR))
      lfoPhase = 0;
    if (!(songSub % BEAT) && (songSub < 0 || (recording && song.g[G_CLICK]) || song.g[G_CLICK] == 2))
      bell = songSub % BAR ? 350 : 620;
    if (songSub >= 0)
      playNotes();
  }
  sendClock();
  freeSub++;
  for (int i = 0; i < LATER; i++)
    if (later[i].on && --later[i].in <= 0) {
      int b = later[i].bus, kind = kindOf(b);
      later[i].on = 0;
      if (drum(kind))
        strikeDrum(b, later[i].note, later[i].vel < 4 ? 96 + later[i].vel * 53 : later[i].vel, 0);
      else {
        // Only a note still held repeats, or nothing would end the repeat. On
        // a bass, a lead or chords that is the newest, and the arpeggiator
        // strikes its own.
        Player *q = &players[b];
        int one = mono(kind) || oneChord(b, kind);
        for (int k = q->arping ? 0 : q->n; k--;) {
          if (!q->h[k].live && q->h[k].note == later[i].note) {
            strike(b, later[i].note, later[i].vel, 0, 0);
            break;
          }
          if (one)
            break;
        }
      }
    }
  for (int i = 0; i < TONES; i++)
    if (tones[i].on && tones[i].off && !--tones[i].off)
      tones[i].gate = 0;
  for (int i = 0; i < DRUMS; i++)
    if (drums[i].on && drums[i].off && !--drums[i].off)
      drums[i].choke = 1;
  for (int b = 0; b < BUSES; b++) {
    Player *q = &players[b];
    for (int i = q->n - 1; i >= 0; i--)
      if (!q->h[i].live && --q->h[i].left <= 0)
        lift(b, i);
    const Patch *p = patchOf(b, kindOf(b));
    int arping = arpMode(p) > 0;
    int kind = kindOf(b), single = q->n && oneChord(b, kind);
    if (arping != q->arping || (!arping && q->n && single != q->single)) {
      q->single = single;
      q->arping = arping;
      q->at = q->wait = 0;
      release(b, -1, 0);
      release(b, -1, MINE);
      release(b, -1, THEIRS);
      if (!arping && q->n && !drum(kind)) {
        // ARP and 1 NOTE can interleave loop notes and live keys.
        // Restore live priority without changing order within either group.
        if (single || kind == EARTH || kind == FIRE)
          for (int i = 1; i < q->n; i++)
            if (!q->h[i].live) {
              Held h = q->h[i];
              int j = i;
              while (j && q->h[j - 1].live) {
                q->h[j] = q->h[j - 1];
                j--;
              }
              q->h[j] = h;
            }
        for (int i = (single || mono(kind)) ? q->n - 1 : 0; i < q->n; i++)
          strike(b, q->h[i].note, q->h[i].vel, q->h[i].live, 0);
      }
    }
    if (!arping || !q->n)
      continue;
    int period = arpPeriod[p->v[P_ARP + 1]];
    if (running ? songSub >= 0 && !(songSub % period) : --q->wait <= 0) {
      q->wait = period;
      arpStep(b);
    }
  }
}
static void stopNotes(void) {
  loopPads = lockMask = 0;
  for (int b = 0; b < BUSES; b++)
    for (int i = players[b].n - 1; i >= 0; i--)
      if (!players[b].h[i].live)
        lift(b, i);
  for (int i = 0; i < TONES; i++)
    if (tones[i].on && !tones[i].live)
      tones[i].gate = 0;
  for (int i = 0; i < LATER; i++) later[i].on = 0;
}
static unsigned clockPart;
enum { CLOCK_UNIT = 60 * SAMPLE_RATE };
// MIDI clock coming in: 24 ticks a beat lead, and four steps of the
// loop's own clock fall on each. Start and stop come with it.
static volatile int synced, clockCue;
static int owed;
static unsigned ticked = SAMPLE_RATE;
static int clockLeads(void) { return synced && ticked < SAMPLE_RATE / 2; }
#if FOMA_MIDI_CLOCK
static void heardClock(int what) {
  if (what == CLOCK_TICK) {
    while (owed > 0) {
      advance();
      owed--;
    }  // (it came early: catch up)
    advance();
    owed = 3;
    clockPart = 0;
    ticked = 0;
  } else if (what == CLOCK_STOP) {
    if (running) {
      running = 0;
      songSub = -1;
      stopNotes();
      clockCue = E_STOP;
    }
  } else {  // start (or continue, which can't say where): from the top on the next tick
    stopNotes();
    songSub = -1;
    running = 1;
    owed = 0;
    clockPart = 0;
    ticked = 0;
    slew = 0;
    clockCue = E_PLAY;
  }
}
#endif
static void readMail(void) {
  while (mailOut != mailIn) {
    unsigned m = mail[mailOut & 63];
    int what = m & 255, bus = m >> 8 & 255, note = m >> 16 & 255, vel = m >> 24;
    mailOut = mailOut + 1;
    // With the loop stopped, the first key starts the LFO and gate from the top.
    if (what == E_ON && !running && !players[bus].n)
      lfoPhase = 0;
    if (what == E_ON)
      hold(bus, note, vel & 3, vel >> 2 ? THEIRS : MINE, 0, 0);
    else if (what == E_OFF)
      letGo(bus, note, vel >> 2 ? THEIRS : MINE);
    else if (what == E_KILL) {
      for (int b = 0; b < BUSES; b++)
        if (bus == 255 || b == bus)
          players[b].n = 0;
      for (int i = 0; i < LATER; i++)
        if (bus == 255 || later[i].bus == bus)
          later[i].on = 0;
      silence(bus == 255 ? -1 : bus);
    } else if (what == E_STOP) {
      running = 0;
      songSub = -1;
      stopNotes();
    } else if (what == E_SEEK) {  // fall in with a friend who is already playing
      int at = note | vel << 8;
      at = at >= LOOPING ? at - LOOPING - BAR : at;
      if (!running)
        stopNotes();
      songSub = at - 1;
      clockPart = CLOCK_UNIT;
      slew = 0;
      lfoPhase = at > 0 ? (unsigned)(at % BAR) * (0xffffffffu / BAR) : 0;
      running = 1;
    } else {  // play now, or after four clicks
      stopNotes();
      songSub = (what == E_COUNT ? -BAR : 0) - 1;
      clockPart = CLOCK_UNIT;
      running = 1;
    }
  }
}
