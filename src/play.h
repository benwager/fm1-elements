// SPDX-License-Identifier: GPL-3.0-only
// The foreground side of playing: the layer in hand, takes, undo, the step
// grid's edits and the remix pads.
static int kind, octave, holdOn, lastNote = 14;
static unsigned timeNow, noticeEnd;
static const char *notice;
static void say(const char *s) {
  notice = s;
  noticeEnd = timeNow + 1700;
}
static const char *const names[] = {"THUNDER", "EARTH", "AIR",  "SPACE", "RAIN", "FIRE",
                                    "SUN",     "SEA",   "WIND", "ICE",   "MOON", "SIGNAL"};
static const uint8_t defaults[KINDS][P_SIZE] = {
    // kind,flavour | four knobs | filter gate echo dirt | A D S R | LFO | ARP | level pan room duck | chord
    // octave bars
    {THUNDER, 0, 64,      78, 40, 0, 64,  0,   0,  0,  0, 78, 127, 127, 0,
     3,       0, TO_TONE, 0,  3,  1, 127, 104, 64, 26, 0, 0,  2,   0,   0},
    {EARTH, 0, 60,      40, 30, 12, 64, 0,   0,  0, 6,  50, 112, 32, 0,
     3,     0, TO_TONE, 0,  3,  1,  64, 100, 64, 0, 60, 0,  2,   0,  0},
    {AIR, 0, 64,      84, 30, 16, 64, 0,  14, 40, 72, 92, 104, 104, 0,
     1,   0, TO_TONE, 0,  3,  1,  90, 92, 64, 74, 44, 2,  2,   0,   0},
    {SPACE, 0, 1,       3, 0, 24, 64, 0,  52, 0,  6,  74, 20, 74, 0,
     2,     0, TO_TONE, 5, 3, 2,  72, 92, 64, 48, 30, 1,  2,  0,  0},
    {RAIN, 0, 64,      64, 50, 30, 64,  0,   20, 0,  0, 78, 127, 127, 0,
     3,    0, TO_TONE, 0,  3,  1,  127, 100, 64, 44, 0, 0,  2,   0,   0},
    {FIRE, 0, 64,      50, 60, 24, 64, 0,  0,  0, 5,  60, 104, 34, 0,
     3,    0, TO_TONE, 0,  3,  1,  64, 96, 64, 4, 64, 0,  2,   0,  0},
    {SUN, 0, 64,      50, 40, 20, 64, 0,  16, 0,  4,  72, 30, 58, 0,
     2,   0, TO_TONE, 0,  3,  1,  72, 96, 64, 36, 36, 1,  2,  0,  0},
    {SEA, 0, 64,      30, 40, 40, 64, 0,  10, 30, 30, 80, 112, 66, 0,
     1,   0, TO_TONE, 0,  3,  1,  90, 92, 64, 64, 40, 1,  2,   0,  0},
    {WIND, 0, 50,      30, 30, 30, 64, 0,  40, 0,  14, 70, 104, 50, 0,
     3,    0, TO_TONE, 0,  3,  2,  72, 92, 64, 44, 24, 0,  2,   0,  0},
    {ICE, 0, 50,      64, 40, 30, 64, 0,  44, 0,  0,  82, 0, 80, 0,
     2,   0, TO_TONE, 0,  3,  2,  80, 92, 64, 70, 20, 0,  2, 0,  0},
    {MOON, 0, 40,      30, 40, 30, 64,  0,  10, 40, 62, 86, 95, 110, 0,
     0,    0, TO_TONE, 0,  1,  1,  100, 92, 64, 80, 40, 0,  2,  0,   0},
    {SIGNAL, 0, 60,      10, 16, 20, 64, 0,  24, 0,  0,  60, 90, 30, 0,
     3,      0, TO_TONE, 0,  3,  2,  50, 88, 64, 14, 30, 0,  2,  0,  0}};
static void fresh(Patch *p, int k) {
  for (int i = 0; i < P_SIZE; i++) p->v[i] = i < 28 ? defaults[k][i] : 0;
  p->v[P_PULSE] = 4;
}
static Patch *patch(void) { return slot >= 0 ? &song.stack[slot] : &song.hand[kind]; }
static int busNow(void) { return slot >= 0 ? slot : HAND; }
static int loopBars(void) { return slot >= 0 ? patch()->v[P_BARS] : song.g[G_BARS]; }
static int loopSteps(void) { return steps(loopBars()); }
static int layersUsed(void) {
  int n = 0;
  for (int i = 0; i < LAYERS; i++) n += song.stack[i].v[P_USED] != 0;
  return n;
}
static int notesIn(int layer) {
  int n = 0;
  for (unsigned i = 0; i < song.count; i++) n += velOf(song.note[i]) && layerOf(song.note[i]) == layer;
  return n;
}
static int addTo(Song *s, unsigned e) {
  for (unsigned i = 0; i < s->count; i++)
    if (!occupied(s->note[i])) {
      indexEvent(i, e);
      s->note[i] = e;
      return 1;
    }
  if (s->count == NOTES)
    return 0;
  indexEvent(s->count, e);
  s->note[s->count] = e;
  s->count++;
  return 1;
}
static void putNote(unsigned i, unsigned e) {
  if (!occupied(e)) {
    if (i < song.count)
      song.note[i] = 0;
    return;
  }
  for (unsigned k = song.count; k < i; k++) song.note[k] = 0;
  indexEvent(i, e);
  song.note[i] = e;
  if (i >= song.count)
    song.count = i + 1;
}
static int addNote(unsigned e) {
  // Two players never write to the same place: one has the even entries.
  for (unsigned i = !host; linked && i < NOTES; i += 2)
    if (i >= song.count || !occupied(song.note[i])) {
      putNote(i, e);
      return 1;
    }
  if (!linked && addTo(&song, e))
    return 1;
  say("LOOP FULL");
  return 0;
}
static void wipeNotes(Song *s, int layer) {
  for (unsigned i = 0; i < s->count; i++)
    if (layerOf(s->note[i]) == layer)
      s->note[i] = 0;
  while (s->count && !occupied(s->note[s->count - 1])) s->count--;
}
// Every layer remembers its own last change. EDIT swaps it with the present,
// so pressing it again is redo, and no other layer is touched.
enum { W_TAKE, W_STEPS, W_REMIX, W_CLEAR, W_RESET };
static uint8_t undoWhat[LAYERS];
static unsigned undoable, redone, handUndo, gone, stepsEdited;
static void snapshot(int layer, int what, int isNew) {
  wipeNotes(&undo, layer);
  undo.stack[layer] = song.stack[layer];
  if (isNew)
    undo.stack[layer].v[P_USED] = 0;
  else
    for (unsigned i = 0; i < song.count; i++)
      if (occupied(song.note[i]) && layerOf(song.note[i]) == layer) {
        if (!addTo(&undo, song.note[i])) {
          wipeNotes(&undo, layer);
          undoable &= ~(1u << layer);
          return;
        }
      }
  undoWhat[layer] = what;
  undoable |= 1u << layer;
  redone &= ~(1u << layer);
}
// The layer EDIT would act on: the one in hand, or one like it that has gone.
static int undoLayer(void) {
  if (slot >= 0)
    return undoable >> slot & 1 ? slot : -1;
  int found = -1;
  for (int i = 0; i < LAYERS; i++)
    if ((undoable >> i & 1) && !song.stack[i].v[P_USED] && undo.stack[i].v[P_USED] &&
        undo.stack[i].v[P_KIND] == kind && (found < 0 || (gone >> i & 1)))
      found = i;
  return found;
}
static void swapLayer(int i) {
  int now = song.stack[i].v[P_USED], was = undo.stack[i].v[P_USED];
  unsigned a = 0, b = 0;
  for (;; a++, b++) {  // swap notes in pairs, then move what is left over
    while (a < song.count && !(occupied(song.note[a]) && layerOf(song.note[a]) == i)) a++;
    while (b < undo.count && !(occupied(undo.note[b]) && layerOf(undo.note[b]) == i)) b++;
    if (a >= song.count || b >= undo.count)
      break;
    uint32_t e = song.note[a];
    indexEvent(a, undo.note[b]);
    song.note[a] = undo.note[b];
    undo.note[b] = e;
  }
  unsigned ends = undo.count;
  for (unsigned k = a; k < song.count; k++)
    if (occupied(song.note[k]) && layerOf(song.note[k]) == i) {
      addTo(&undo, song.note[k]);
      song.note[k] = 0;
    }
  for (unsigned k = b; k < ends; k++)
    if (occupied(undo.note[k]) && layerOf(undo.note[k]) == i) {
      addNote(undo.note[k]);
      undo.note[k] = 0;
    }
  // Knob moves made since a take stay: only its notes are undone.
  if (now != was || undoWhat[i] == W_RESET) {
    Patch p = song.stack[i];
    if (!was) {
      post(E_KILL, i, 0, 0);
      song.hand[p.v[P_KIND]] = p;
      song.hand[p.v[P_KIND]].v[P_USED] = 0;
    }
    song.stack[i] = undo.stack[i];
    undo.stack[i] = p;
  }
  redone ^= 1u << i;
}
static void undoHere(void) {
  static const char *const words[] = {"TAKE", "STEPS", "REMIX", "CLEAR", "RESET"};
  static char line[32];
  if (recording) {
    say("END THE TAKE FIRST");
    return;
  }
  int i = undoLayer(), what = W_RESET, again;
  stepsEdited = 0;
  if (i >= 0) {
    what = undoWhat[i];
    if (slot < 0 && (gone >> i & 1)) {  // everything that was cleared together comes back
      for (int k = 0; k < LAYERS; k++)
        if ((gone >> k & 1) && k != i && (undoable >> k & 1) && !song.stack[k].v[P_USED])
          swapLayer(k);
      gone = 0;
    }
    swapLayer(i);
    again = !(redone >> i & 1);
    slot = song.stack[i].v[P_USED] ? i : -1;
  } else if (slot < 0 && (handUndo >> kind & 1)) {
    Patch p = song.hand[kind];
    song.hand[kind] = undo.hand[kind];
    undo.hand[kind] = p;
    handUndo ^= 256u << kind;
    again = !(handUndo >> (8 + kind) & 1);
  } else {
    say("NOTHING TO UNDO HERE");
    return;
  }
  int n = 0;
  const char *const parts[] = {names[kind], ": ", words[what], again ? " REDONE" : " UNDONE"};
  for (int k = 0; k < 4; k++)
    for (const char *s = parts[k]; *s; s++) line[n++] = *s;
  line[n] = 0;
  say(line);
}
// A held key is written when it is let go, and never before its own step has
// passed: the player has already heard that one live.
typedef struct {
  int on, down, note, vel, start, end, layer;
} Take;
static Take takes[12];
static int takeNew, takeWrote;
static void writeTakes(int all) {
  int now = songSub;
  for (int i = 0; i < 12; i++)
    if (takes[i].on) {
      Take *t = &takes[i];
      int size = steps(song.stack[t->layer].v[P_BARS]), at = t->start;
      int longest = at * STEP + size * STEP - STEP / 2;
      if (t->down && (now >= longest || all)) {
        t->down = 0;
        t->end = now < longest ? now : longest;
      }
      if (t->down || (now <= at * STEP + song.g[G_SWING] && !all))
        continue;
      if (!takeWrote) {
        takeWrote = 1;
        snapshot(t->layer, W_TAKE, takeNew);
      }
      int len = clamp((t->end - at * STEP + STEP / 4) / (STEP / 2), 1, 2 * size);
      for (unsigned k = 0; k < song.count; k++)  // the same note twice on one step is one note
        if (velOf(song.note[k]) && layerOf(song.note[k]) == t->layer && atOf(song.note[k]) == at % size &&
            noteOf(song.note[k]) == t->note)
          song.note[k] = 0;
      addNote(packNote(t->layer, at % size, t->note, clamp(len, 1, 512), t->vel, 1, 0));
      t->on = 0;
    }
}
static void captureOn(int note, int vel) {
  if (!recording || slot < 0 || songSub < -BEAT / 2)
    return;
  int at = songSub < 0 ? 0 : (songSub + STEP / 2) / STEP;
  for (int i = 0; i < 12; i++)
    if (!takes[i].on) {
      takes[i] = (Take){1, 1, note, vel, at, 0, slot};
      return;
    }
}
static void captureOff(int note) {
  for (int i = 0; i < 12; i++)
    if (takes[i].on && takes[i].down && takes[i].note == note) {
      takes[i].down = 0;
      takes[i].end = songSub;
      return;
    }
}
static void endTake(void) {
  if (!recording)
    return;
  writeTakes(1);
  recording = 0;
  if (slot >= 0 && !notesIn(slot)) {
    // Nothing was played: hand the layer back with its settings.
    song.hand[kind] = song.stack[slot];
    song.hand[kind].v[P_USED] = 0;
    post(E_KILL, slot, 0, 0);
    song.stack[slot].v[P_USED] = 0;
    slot = -1;
  }
  if (songSub < 0 && running)
    cue(E_STOP);
}
static int claim(void) {
  // Leave a cleared layer's place alone while there is another.
  for (int n = 0; n < 2 * LAYERS; n++) {
    int i = linked && !host ? LAYERS - 1 - n % LAYERS : n % LAYERS;  // a guest fills up from the far end
    if (song.stack[i].v[P_USED] || (n < LAYERS && (undoable >> i & 1)))
      continue;
    Patch p = *patch();
    p.v[P_USED] = 1;
    p.v[P_MUTE] = 0;
    p.v[P_BARS] = song.g[G_BARS];
    hush(busNow());
    wipeNotes(&song, i);  // in a duo, a late note can outlive its layer
    song.stack[i] = p;
    slot = i;
    return 1;
  }
  say("8 LAYERS / CLEAR ONE");
  return 0;
}
static void record(int another) {
  if (recording) {
    endTake();
    return;
  }
  takeNew = slot < 0 || another;
  takeWrote = 0;
  if (takeNew && !claim())
    return;
  for (int i = 0; i < 12; i++) takes[i].on = 0;
  recording = 1;
  if (!running)
    cue(E_COUNT);
}
static void transport(void) {
  if (running) {
    endTake();
    cue(E_STOP);
  } else
    cue(E_PLAY);
}
static void clearLayer(void) {
  if (slot < 0) {
    say("NOTHING RECORDED HERE");
    return;
  }
  int old = slot;
  for (int i = 0; i < 12; i++) takes[i].on = 0;
  recording = 0;
  song.hand[kind] = song.stack[old];
  song.hand[kind].v[P_USED] = song.hand[kind].v[P_MUTE] = 0;
  slot = -1;
  wipeNotes(&song, old);
  song.stack[old].v[P_USED] = 0;
  post(E_KILL, old, 0, 0);
  gone = 1u << old;
  handUndo &= ~(257u << kind);
  say("LAYER GONE / EDIT UNDO");
}
static void clearAll(void) {
  recording = 0;
  for (int i = 0; i < LAYERS; i++)
    if (song.stack[i].v[P_USED]) {
      snapshot(i, W_CLEAR, 0);
      gone |= 1u << i;
    }
  for (int i = 0; i < 12; i++) takes[i].on = 0;
  for (int i = 0; i < LAYERS; i++) song.stack[i].v[P_USED] = 0;
  song.count = 0;
  slot = -1;
  post(E_KILL, 255, 0, 0);
  say("ALL GONE / EDIT UNDO");
}
// The list PRESETS turns through: each of the cast, once per recorded layer.
static int layerList(int list[][2], int *position) {
  int n = 0, at = 0;
  for (int o = 0; o < KINDS; o++) {
    int k = order[o], had = 0;
    for (int i = 0; i < LAYERS; i++)
      if (song.stack[i].v[P_USED] && song.stack[i].v[P_KIND] == k) {
        if (i == slot)
          at = n;
        list[n][0] = k;
        list[n++][1] = i;
        had = 1;
      }
    if (!had) {
      if (k == kind && slot < 0)
        at = n;
      list[n][0] = k;
      list[n++][1] = -1;
    }
  }
  *position = at;
  return n;
}
static void turnLayer(int d) {
  int list[KINDS + LAYERS][2], at;
  int n = layerList(list, &at);
  endTake();
  at = clamp(at + d, 0, n - 1);
  kind = handKind = list[at][0];
  slot = list[at][1];
  song.g[G_KIND] = kind;
}
static void pickLayer(int i) {
  if (!song.stack[i].v[P_USED])
    return;
  if (i != slot)
    endTake();
  slot = i;
  kind = handKind = song.stack[i].v[P_KIND];
}
static void turnFlavour(int d) {
  Patch *p = patch();
  int next = clamp(p->v[P_FLAV] + d, 0, lastFlavour(kind));
  if (next == p->v[P_FLAV])
    return;
  // A knob that now does something else starts where that move starts.
  const uint8_t *was = movesOf(p);
  int before[4] = {was[0], was[1], was[2], was[3]};
  p->v[P_FLAV] = next;
  for (int i = 0; i < 4; i++)
    if (movesOf(p)[i] != before[i])
      p->v[P_K + i] = moveStart[movesOf(p)[i]];
  if (drum(kind))
    return;
  // A flavour brings its own envelope. The knobs and effects stay put.
  const uint8_t *a = designOf(kind, next)->d + ATT;
  for (int i = 0; i < 4; i++) p->v[P_ENV + i] = a[i];
}

enum { REMIXES = 8 };
static const char *const remixNames[] = {"FLIP", "VARY", "HALF", "DOUBLE", "EARLY", "LATE", "THIN", "BUSY"};
static void remix(int what) {
  if (slot < 0 || !notesIn(slot)) {
    say("RECORD SOMETHING FIRST");
    return;
  }
  if (recording) {
    say("END THE TAKE FIRST");
    return;
  }
  snapshot(slot, W_REMIX, 0);
  int size = loopSteps(), hit = drum(kind);
  unsigned end = song.count;
  for (unsigned i = 0; i < end; i++) {
    unsigned e = song.note[i];
    if (!velOf(e) || layerOf(e) != slot)
      continue;
    int at = atOf(e) & (size - 1), note = noteOf(e), len = lenOf(e), rep = repOf(e), vel = velOf(e);
    if (what == 0)
      at = hit ? size - 1 - at : (2 * size - at - (len + 1) / 2) & (size - 1);
    if (what == 1) {
      if (random32() % 3 == 0) {
        if (hit) {
          if (note != KICK)
            note = 1 + random32() % (ROWS - 1);
          else
            at = (at + 2) & (size - 1);
        } else
          note = clamp(note + (int)(random32() % 5) - 2, note >= CHROMA ? CHROMA : 0,
                       note >= CHROMA ? 127 : CHROMA - 1);
      }
    }
    if (what == 2) {
      if (at >= size / 2) {
        song.note[i] = 0;
        continue;
      }
      at *= 2;
      len = clamp(len * 2, 1, 512);
    }
    if (what == 3) {
      at /= 2;
      len = len > 1 ? len / 2 : 1;
      unsigned copy = packNote(slot, at + size / 2, note, len, vel, rep, slideOf(e));
      song.note[i] = packNote(slot, at, note, len, vel, rep, slideOf(e));
      addNote(copy);
      continue;
    }
    if (what == 4)
      at = (at - 1) & (size - 1);
    if (what == 5)
      at = (at + 1) & (size - 1);
    if (what == 6 && (at & 1 || random32() % 4 == 0) && at) {
      song.note[i] = 0;
      continue;
    }
    if (what == 7 && random32() % 3 == 0)
      rep = clamp(rep + 1, 1, 4);
    song.note[i] = packNote(slot, at, note, len, vel, rep, slideOf(e));
  }
  say(remixNames[what]);
}

// The step grid shows one drum at a time, or every pitch of a tuned layer.
static int editStep, editRow, editBar, followBar = 1;
static int stepMatch(unsigned e, int step) {
  return velOf(e) && slot >= 0 && layerOf(e) == slot && atOf(e) == step &&
         (!drum(kind) || (noteOf(e) & 7) == editRow);
}
static int stepHas(int step) {
  for (unsigned i = 0; i < song.count; i++)
    if (stepMatch(song.note[i], step))
      return noteOf(song.note[i]) + 1;
  return 0;
}
static unsigned barMask(int bar, int any) {
  unsigned mask = 0;
  for (unsigned i = 0; i < song.count; i++) {
    unsigned e = song.note[i];
    if (velOf(e) && slot >= 0 && layerOf(e) == slot && atOf(e) / 16 == bar &&
        (any || !drum(kind) || (noteOf(e) & 7) == editRow))
      mask |= 1u << (atOf(e) & 15);
  }
  return mask;
}
static void preview(int note) {
  post(E_ON, busNow(), note, 3);
  post(E_OFF, busNow(), note, 0);
}
// A run of step edits on one layer is undone together.
static void editing(int isNew) {
  static int last;
  if (isNew || !stepsEdited || last != slot || timeNow - stepsEdited > 4000)
    snapshot(slot, W_STEPS, isNew);
  stepsEdited = timeNow | 1;
  last = slot;
}
static void tapStep(int step) {
  editStep = step;
  int isNew = slot < 0;
  if (isNew && !claim())
    return;
  editing(isNew);
  if (stepHas(step)) {
    for (unsigned i = 0; i < song.count; i++)
      if (stepMatch(song.note[i], step))
        song.note[i] = 0;
    // Keep a shared lock while another drum row still plays here.
    for (unsigned i = 0; i < song.count; i++) {
      unsigned e = song.note[i];
      if (velOf(e) && layerOf(e) == slot && atOf(e) == step)
        return;
    }
    for (unsigned i = 0; i < song.count; i++) {
      unsigned e = song.note[i];
      if (automation(e) && (e & LOCK) && layerOf(e) == slot && atOf(e) == step)
        song.note[i] = 0;
    }
    return;
  }
  int note = drum(kind) ? editRow : lastNote;
  addNote(packNote(slot, step, note, drum(kind) ? 1 : 2, 3, 1, 0));
  if (!running)
    preview(note);
}
static void editNotes(int dial, int d) {
  if (drum(kind) && dial == 0) {
    editRow = clamp(editRow + d, 0, ROWS - 1);
    preview(editRow);
    return;
  }
  if (slot < 0)
    return;
  editing(0);
  int size = loopSteps(), heard = -1;
  for (unsigned i = 0; i < song.count; i++) {
    unsigned e = song.note[i];
    if (dial == 2 && drum(kind)) {
      if (velOf(e) && layerOf(e) == slot && (noteOf(e) & 7) == editRow)
        song.note[i] =
            packNote(slot, (atOf(e) + d) & (size - 1), noteOf(e), lenOf(e), velOf(e), repOf(e), slideOf(e));
      continue;
    }
    if (!stepMatch(e, editStep))
      continue;
    int note = noteOf(e), len = lenOf(e), vel = velOf(e), rep = repOf(e), slide = slideOf(e);
    if (dial == 0)
      heard = note = lastNote =
          clamp(note + d, note >= CHROMA ? CHROMA : 0, note >= CHROMA ? 127 : CHROMA - 1);
    if (dial == 1) {
      if (drum(kind))
        vel = clamp(vel + d, 1, 3);
      else
        len = clamp(len + d, 1, 2 * size);
    }
    if (dial == 2)
      slide = d > 0;
    if (dial == 3)
      rep = clamp(rep + d, 1, 4);
    song.note[i] = packNote(slot, editStep, note, len, vel, rep, slide);
  }
  if (heard >= 0 && !running)
    preview(heard);
}

static const uint8_t topG[G_SIZE] = {120, 16, 4, 2, 3, 122, 127, 2, 11, 6, KINDS - 1, 2, 99, 16};
static int validByte(int kindId, int i, int v) {
  if (i == P_FLAV)
    return v <= lastFlavour(kindId);
  if (i == P_CHORD && bass(kindId))
    return v <= 127;
  static const uint8_t top[P_SIZE] = {[P_KIND] = KINDS - 1,
                                      [P_LFO] = 3,
                                      [P_LFO + 1] = 7,
                                      [P_LFO + 3] = LFO_TARGETS - 1,
                                      [P_ARP] = ARP_MODES - 1,
                                      [P_ARP + 1] = 5,
                                      [P_ARP + 2] = 4,
                                      [P_CHORD] = CHORD_KINDS - 1,
                                      [P_OCT] = 4,
                                      [P_BARS] = 4,
                                      [P_MUTE] = 1,
                                      [P_USED] = 1,
                                      [P_PULSE] = PULSES};
  return v >= (i == P_PULSE || i == P_ARP + 2) && v <= (top[i] ? top[i] : 127);
}
static int validSong(const Song *s) {
  if (s->magic != MAGIC || s->count > NOTES)
    return 0;
  for (int i = 0; i < G_SIZE; i++)
    if (s->g[i] > topG[i])
      return 0;
  for (int i = 0; i < KINDS + LAYERS; i++) {
    const uint8_t *v = i < KINDS ? s->hand[i].v : s->stack[i - KINDS].v;
    if (i >= KINDS && !v[P_USED])
      continue;
    if (i < KINDS && v[P_KIND] != i)
      return 0;
    for (int k = 0; k < P_SIZE; k++)
      if (!validByte(v[P_KIND], k, v[k]))
        return 0;
  }
  for (unsigned i = 0; i < s->count; i++) {
    unsigned e = s->note[i];
    if (!occupied(e))
      continue;
    if (automation(e) && (e & LOCK) && !lockField(lenOf(e) - 1))
      return 0;
    const uint8_t *v = s->stack[layerOf(e)].v;
    if (!v[P_USED] || atOf(e) >= steps(v[P_BARS]))
      return 0;
  }
  return 1;
}
static int quiet(void) {
  if (running || recording || keys())
    return 0;
  for (int i = 0; i < BUSES; i++)
    if (players[i].n)
      return 0;
  return 1;
}
static const char *const saveWords[] = {"SAVED", "SAVE FAILED", "STOP AND LET GO TO SAVE"};
static int saveSong(void) {
  if (linked && !host) {
    say("SAVING ON YOUR FRIEND'S");
    tell(E_SEEK + 1, 0);
    return 0;
  }
  int result = 2;
  if (quiet()) {
    file = song;
    // A note still on its way from a friend may have no layer to belong to.
    for (unsigned i = 0; i < file.count; i++) {
      const uint8_t *v = file.stack[layerOf(file.note[i])].v;
      if (!v[P_USED] || atOf(file.note[i]) >= steps(v[P_BARS]))
        file.note[i] = 0;
    }
    result = settings_save(&file, sizeof file) != 0;
  }
  say(saveWords[result]);
  return result;
}
static void openSong(void) {
  for (int i = 0; i < NOTES / 32; i++) eventSteps[i] = 0;
  for (unsigned i = 0; i < song.count; i++) indexEvent(i, song.note[i]);
  slot = -1;
  kind = handKind = song.g[G_KIND];
  for (int i = 0; i < LAYERS; i++)
    if (song.stack[i].v[P_USED] && song.stack[i].v[P_KIND] == kind) {
      slot = i;
      break;
    }
}
static void startSong(void) {
  for (int i = 0; i < CAST; i++) {
    fresh(&song.hand[i], i < KINDS ? i : 0);
    friendHand[i] = song.hand[i];
  }
  static const uint8_t g[G_SIZE] = {48, 2, 1, 0, 3, 58, 76, 1, 0, 0, THUNDER, 0, 50};
  for (int i = 0; i < G_SIZE; i++) song.g[i] = g[i];
  song.magic = MAGIC;
  undo.count = 0;
  undoable = redone = handUndo = gone = 0;
  if (!settings_load(&file, sizeof file)) {
    // Loops saved with fewer layers know nothing about the later ones.
    for (int i = SPACE + 1; i < KINDS; i++)
      if (file.hand[i].v[P_KIND] != i)
        fresh(&file.hand[i], i);
    // The earliest development builds kept a rhythm number where the gate amount is now.
    for (int i = 0; i < CAST + LAYERS; i++) {
      uint8_t *v = i < CAST ? file.hand[i].v : file.stack[i - CAST].v;
      if (v[P_PULSE] || (i >= CAST && !v[P_USED]))
        continue;
      int old = v[P_FX + FX_GATE];
      v[P_PULSE] = old && old <= PULSES ? old : 4;
      v[P_FX + FX_GATE] = old ? 100 : 0;
    }
    if (!file.g[G_TUNE])
      file.g[G_TUNE] = 50;  // (saved before TUNE)
    if (validSong(&file))
      song = file;
    else
      say(file.magic == MAGIC ? "SAVE DAMAGED / NEW LOOP" : "OLDER SAVE / NEW LOOP");
  }
  openSong();
}
