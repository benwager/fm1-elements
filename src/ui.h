// SPDX-License-Identifier: GPL-3.0-only
// One button, one page, four knobs, all for the layer in hand. Holding FX,
// SEL or SEQ borrows the keys and knobs until it is let go.
enum { HOME, FX, ENV, LFO, ARP, SEQ, PITCHES, GLOBAL, ECHOES, SETUP, METER, DUO, PAGES };
enum { NONE, PERFORM, STACK, REMIX };
static int page, overlay, borrowed, picked = -1, bare, turned;  // bare: the picture alone
static unsigned turnedAt;
enum { POSTER_MS = 1300 };
static unsigned posterUntil, introStart;
static int introducing = 1;
static const uint8_t whites[] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static int whiteOf(int k) {
  for (int i = 0; i < 16; i++)
    if (whites[i] == k)
      return i;
  return -1;
}

typedef struct {
  uint8_t *at;
  int min, max, step;
  const char *name;
  const char *const *words;
} Field;
static const char *const gateWords[] = {"1/4",  "1/8",   "1/8T",  "1/16",  "1/16T",
                                        "1/32", "3-3-2", "PAIRS", "GALLOP"};
static const char *const shapeWords[] = {"SINE", "TRI", "RAMP", "SQUARE"};
static const char *const lfoWords[] = {"1 BAR", "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const rateWords[] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
static const char *const modeWords[] = {"OFF",   "UP",     "DOWN", "BOUNCE", "RANDOM",
                                        "WEAVE", "SPIRAL", "HOP",  "CHORD"};
static const char *const chordWords[] = {"1 NOTE", "TRIAD", "7TH", "OPEN", "9TH"};
static const char *const keyWords[] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static const char *const scaleWords[] = {"MINOR", "MAJOR", "DORIAN", "DARK", "PENTA", "BLUES", "CHROM"};
static const char *const barWords[] = {"1", "2", "4", "8", "16"};
static const char *const outWords[] = {"STEREO", "MONO L", "PUNCH"};
static const char *const timeWords[] = {"1/16", "1/8T", "1/8", "1/8D"};
static const char *const clickWords[] = {"OFF", "REC", "ON"};
static const char *const onWords[] = {"OFF", "ON"};
static const char *const octaveWords[] = {"-2", "-1", "0", "+1", "+2"};
static const char *const syncWords[] = {"AUTO", "OFF", "SEND"};
static const char *const paceWords[] = {"SAME", "x2", "TRIP", "HALF"};
static const char *const drumWords[2][8] = {
    {"KICK", "SNARE", "HAT", "CLAP", "OPEN", "RIM", "TOM", "SHAKER"},
    {"DROP", "PLINK", "TICK", "SPLAT", "WASH", "BLOCK", "TOK", "SHAKE"}};
static const char *rowWord(int row) { return drumWords[kind == RAIN][row]; }
static const char *const padNames[] = {"ROLL",   "CHOP",   "CRUSH", "DUB",    "LIFT",  "LOOP 1",
                                       "LOOP 2", "REVERS", "BRAKE", "FREEZE", "GHOST", "GLASS",
                                       "HALF",   "ORBIT",  "JET",   "SWELL"};
static const uint16_t padBits[] = {ROLL,  CHOP,   CRUSH, DUB,   LIFT,       LOOP_BEAT, LOOP_HALF, REVERSE,
                                   BRAKE, FREEZE, GHOST, GLASS, HALF_SPEED, ORBIT,     JET,       SWELL};
static uint8_t holdByte;
static const char *targetWord(int i) {
  static const char *const words[] = {"TONE", "LEVEL", "PAN", "ECHO", "PITCH"};
  return i < TO_KNOB ? words[i] : moveNames[movesOf(patch())[i - TO_KNOB]];
}
static uint8_t phaseDial;
static const char *const phases[] = {"OFF", "ON", "RESET", "FREE"};
static Field fieldOn(int bank, int i) {
  uint8_t *v = patch()->v, *g = song.g;
  switch (bank) {
    case HOME:
      // SPACE is the arpeggio, so its first knobs are the ARP page's own.
      if (kind == SPACE && i < 2)
        return i ? (Field){v + P_ARP + 1, 0, 5, 1, "SPEED", rateWords}
                 : (Field){v + P_ARP, 1, 8, 1, "ORBIT", modeWords};
      if (kind == AIR && movesOf(patch())[i] == M_LIFT)
        return (Field){v + P_K + i, 0, 127, 3, v[P_K + i] > AIR_CLEAN ? "BREATH" : "LIFT", 0};
      if (movesOf(patch())[i] == M_RATE)
        return (Field){v + P_K + i, 0, RATES - 1, 1, "RATE", rateWords};
      return (Field){v + P_K + i, 0, 127, 3, moveNames[movesOf(patch())[i]], 0};
    case FX: {
      static const char *const last[] = {"DIRT", "ROOM", "CHORUS", "PHASER", "FLANGE"};
      const char *second = kind == THUNDER ? "COMP" : gentle[kind] ? "PULSE" : "GATE";
      const char *const n[] = {"FILTER", second, "ECHO", last[flairOf(patch())]};
      // ROOM is the same send the layers view shows.
      if (i == FX_DIRT && flairOf(patch()) == ROOM)
        return (Field){v + P_MIX + MIX_ROOM, 0, 127, 3, n[i], 0};
      return (Field){v + P_FX + i, 0, 127, 3, n[i], 0};
    }
    case ENV: {
      static const char *const n[][4] = {{"ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
                                         {"ATTACK", "DECAY", "BODY", "CHOKE"}};
      int hit = drum(kind);
      return (Field){hit && i == 1 ? v + P_K + 1 : v + P_ENV + i, 0, 127, 3, n[hit][i], 0};
    }
    case LFO: {
      static const char *const n[] = {"SHAPE", "RATE", "DEPTH", "TO"};
      static const uint8_t top[] = {3, 7, 127, LFO_TARGETS - 1};
      return (Field){v + P_LFO + i,  0,    top[i],
                     i == 2 ? 3 : 1, n[i], i == 0 ? shapeWords : i == 1 ? lfoWords : 0};
    }
    case ARP: {
      static const char *const n[] = {"MODE", "RATE", "RANGE", "GATE"};
      static const uint8_t top[] = {8, 5, 4, 127};
      return (Field){v + P_ARP + i, i == 2 || (i == 0 && kind == SPACE),        top[i], i == 3 ? 3 : 1,
                     n[i],          i == 0 ? modeWords : i == 1 ? rateWords : 0};
    }
    case PITCHES:  // this layer's; KEY and SCALE belong to every layer, on GLO
      if (!i && bass(kind)) {
        phaseDial = v[P_CHORD] & 3;
        return (Field){&phaseDial, 0, 3, 1, "PHASE", phases};
      }
      if (i == 0)
        return (Field){v + P_CHORD, 0, CHORD_KINDS - 1, 1, "CHORD", chordWords};
      if (i == 1)
        return (Field){v + P_OCT, 0, 4, 1, "OCTAVE", octaveWords};
      if (i == 2)
        return (Field){&holdByte, 0, 1, 1, "HOLD", onWords};
      return (Field){v + P_MIX + MIX_LEVEL, 0, 127, 3, "LEVEL", 0};
    case GLOBAL:
      if (i == 0)
        return (Field){g + G_TEMPO, 0, 120, 1, clockLeads() ? "SYNC" : "TEMPO", 0};
      if (i == 1)
        return (Field){g + G_KEY, 0, 11, 1, "KEY", keyWords};
      if (i == 2)
        return (Field){g + G_SCALE, 0, 6, 1, "SCALE", scaleWords};
      return (Field){g + G_BARS, 0, 4, 1, "BARS", barWords};
    case SETUP:
      if (i == 0)
        return (Field){g + G_SWING, 0, 16, 1, "SWING", 0};
      if (i == 1)
        return (Field){g + G_TUNE, 1, 99, 1, "TUNE", 0};
      if (i == 2)
        return (Field){g + G_OUT, 0, 2, 1, "OUT", outWords};
      return (Field){g + G_SYNC, 0, 2, 1, "SYNC", syncWords};
    default:
      if (i == 0)
        return (Field){g + G_TIME, 0, 3, 1, "TIME", timeWords};
      if (i == 1)
        return (Field){g + G_FEED, 0, 122, 3, "REPEATS", 0};
      if (i == 2)
        return (Field){g + G_ROOM, 0, 127, 3, "ROOM", 0};
      return (Field){g + G_CLICK, 0, 2, 1, "CLICK", clickWords};
  }
}
static Field field(int i) { return fieldOn(page, i); }
static int stepKey = -1, stepTouched, lockBank;
static int lockView(void) { return page == SEQ && stepKey >= 0 && lockBank; }
static int findEvent(int step, int param) {
  for (unsigned i = 0; i < song.count; i++) {
    unsigned e = song.note[i];
    if (automation(e) && layerOf(e) == slot && atOf(e) == step && ((e & LOCK) ? lenOf(e) - 1 : 0) == param)
      return i;
  }
  return -1;
}
static void editLock(int i, int d) {
  Field f = fieldOn(lockBank - 1, i);
  int id = f.at - patch()->v, n = findEvent(editStep, id);
  int value = n < 0 ? *f.at : noteOf(song.note[n]);
  int next = clamp(value + d * f.step, f.min, f.max);
  if (slot < 0 || !lockField(id))
    return;
  editing(0);
  unsigned e = eventAt(slot, editStep, id, next);
  if (n < 0)
    addNote(e);
  else
    song.note[n] = value == f.min && d < 0 ? 0 : e;
}
static unsigned padsNow;
static int padTake = -1, padStep = -1;
static void capturePads(unsigned pads) {
  if (padTake < 0)
    return;
  int tick = songSub;
  if (overlay != PERFORM || !running || tick < 0 || slot != padTake) {
    padTake = -1;
    return;
  }
  int step = tick / STEP % loopSteps();
  if (!pads || (padStep == step && pads == padsNow))
    return;
  if (padStep < 0) {
    snapshot(slot, W_STEPS, 0);
    stepsEdited = 0;
  }
  padStep = step;
  int n = findEvent(step, 0);
  if (n >= 0)
    pads |= noteOf(song.note[n]) | (lenOf(song.note[n]) - 1) << 7;
  unsigned e = eventAt(slot, step, 0, pads);
  if (n >= 0)
    song.note[n] = e;
  else if (!addNote(e))
    padTake = -1;
}
static unsigned stepTime;
static void turnKnob(int i, int d) {
  if (!d)
    return;
  if (page == METER) {
    if (!i)
      meterPeak = d > 0;
    if (i == 1 && reportCount)
      meterHold = d > 0;
    return;
  }
  if (page == DUO)
    return;
  if (page == SEQ) {
    stepTouched = 1;
    if (lockView())
      editLock(i, d);
    else
      editNotes(i, d);
    return;
  }
  Field f = field(i);
  if (page == PITCHES && !i && !bass(kind) && (drum(kind) || mono(kind))) {
    say("ONE NOTE AT A TIME");
    return;
  }
  if (page == PITCHES && i == 1 && drum(kind))
    return;
  if (page == GLOBAL && i == 3 && recording) {
    say("END THE TAKE FIRST");
    return;
  }
  if (page == GLOBAL && i == 0 && clockLeads()) {
    say("TEMPO COMES FROM MIDI");
    return;
  }
  int now = *f.at, next = clamp(now + d * f.step, f.min, f.max);
  // FILTER and PAN catch at their centre.
  if (page == FX && i == FX_FILTER && (now - 64) * (next - 64) < 0)
    next = 64;
  *f.at = next;
  if (f.at == &phaseDial)
    patch()->v[P_CHORD] = (patch()->v[P_CHORD] & ~3) | next;
  if (page == GLOBAL && i == 3)
    say("LENGTH OF THE NEXT LAYER");
}
static Patch *stackPatch(void) {
  return picked >= 0 && song.stack[picked].v[P_USED] ? &song.stack[picked] : patch();
}
static void openPage(int p) {
  page = page == p ? HOME : p;
  posterUntil = 0;
  notice = 0;
  if (page == SEQ) {
    followBar = 1;
    editStep = clamp(editStep, 0, loopSteps() - 1);
  }
}

static void tellKey(int bus, int note, int vel);
static void holdDuo(void);
static unsigned soloNow, friendPads, friendSolo;
// Keys. Remember what each one started, so its release always finds it.
// Notes from MIDI follow the keys in the same list, each with where it came from.
enum { MIDI_NOTES = 16, SENDERS = KEY_COUNT + MIDI_NOTES };
static struct {
  uint8_t on, bus, note;
  uint16_t from;
} sent[SENDERS];
static __attribute__((noinline)) void letKey(int k) {
  if (!sent[k].on)
    return;
  sent[k].on = 0;
  post(E_OFF, sent[k].bus, sent[k].note, 0);
  tellKey(sent[k].bus, sent[k].note, 0);
  captureOff(sent[k].note);
}
static void letKeys(void) {
  for (int k = 0; k < KEY_COUNT; k++) letKey(k);
}
static void letMidi(void) {
  for (int k = KEY_COUNT; k < SENDERS; k++) letKey(k);
}
static void letAll(void) {
  letKeys();
  letMidi();
}
static void startNote(int k, int note, int vel) {
  sent[k].on = 1;
  sent[k].bus = busNow();
  sent[k].note = note;
  post(E_ON, sent[k].bus, note, vel);
  tellKey(sent[k].bus, note, vel);
  captureOn(note, vel);
}
// MIDI names a pitch. One in the scale becomes its degree, so chords and a
// later change of key treat it like a played key. The rest stay chromatic.
static int noteFrom(int pitch) {
  // The General MIDI drums from C1, and the same again in every octave.
  static const uint8_t hit[] = {KICK, RIM, SNARE, CLAP, SNARE, TOM, HAT, TOM, HAT, TOM, OPEN_HAT, TOM};
  if (drum(kind))
    return pitch == 70 ? SHAKER : hit[pitch % 12];
  while (pitch < 24) pitch += 12;
  while (pitch > 108) pitch -= 12;
  for (int n = 0; song.g[G_SCALE] != SCALE_CHROMATIC && n < CHROMA; n++)
    if (pitchOf(kind, n, 0) == pitch)
      return n;
  int note = pitch - home[kind] + 83;
  while (note < CHROMA) note += 12;
  while (note > 127) note -= 12;
  return note;
}
static void heardMidi(int status, int pitch, int vel) {
  int what = status >> 4, from = (status & 15) << 7 | pitch, empty = -1;
  if (song.g[G_MIDI] && (status & 15) != song.g[G_MIDI] - 1)
    return;
  if (what == 11 && (pitch == 120 || pitch >= 123))  // all sound or all notes off
    letMidi();
  if (what != 8 && what != 9)
    return;
  for (int k = KEY_COUNT; k < SENDERS; k++) {
    if (sent[k].on && sent[k].from == from)
      letKey(k);
    if (!sent[k].on)
      empty = k;
  }
  if (what == 8 || !vel || empty < 0)
    return;
  sent[empty].from = from;
  startNote(empty, noteFrom(pitch), 1 + vel * 3 / 128);
}
static int noteFor(int k) {
  int o = patch()->v[P_OCT] - 2;
  if (drum(kind))
    return k % ROWS;
  return song.g[G_SCALE] == SCALE_CHROMATIC ? clamp(CHROMA + 12 + k + 12 * o, CHROMA, 127)
                                            : clamp(14 + k + 7 * o, 0, CHROMA - 1);
}
static int scaleLight(int k) {
  return song.g[G_SCALE] == SCALE_CHROMATIC ? (k + 5) % 12 == song.g[G_KEY] : !(k % 7);
}
static void keyboard(void) {
  static unsigned before, eaten, soloTime[8];
  unsigned down = keys(), taps = down & ~before;
  for (int k = 0; k < KEY_COUNT; k++)
    if (key_pressed(k))
      taps |= 1u << k;
  eaten &= down | taps | before;  // keys pressed for a page rather than for a note
  if (taps)
    posterUntil = 0;
  unsigned pads = 0;
  int solo = 0;
  picked = -1;
  if (page != SEQ || overlay)
    stepKey = -1;
  for (int k = 0; k < KEY_COUNT; k++) {
    unsigned bit = 1u << k;
    int w = whiteOf(k), held = down >> k & 1;
    if (overlay) {
      if (taps & bit) {
        eaten |= bit;
        borrowed = 1;
        if (overlay == REMIX && w >= 0 && w < REMIXES)
          remix(w);
        if (overlay == STACK && w >= 8)
          pickLayer(w - 8);
        if (overlay == STACK && w >= 0 && w < 8)
          soloTime[w] = timeNow;
      }
      if (overlay == PERFORM && w >= 0 && held && eaten & bit)
        pads |= padBits[w];
      if (overlay == STACK && w >= 0 && w < 8 && song.stack[w].v[P_USED] && eaten & bit) {
        if (held) {
          picked = w;
          if (timeNow - soloTime[w] >= 280)
            solo |= 1 << w;
        } else if ((before >> k & 1 || taps & bit) && timeNow - soloTime[w] < 280)
          song.stack[w].v[P_MUTE] ^= 1;
      }
      if (!held && !holdByte)
        letKey(k);
      continue;
    }
    if (page == SEQ) {
      if (taps & bit) {
        eaten |= bit;
        if (w >= 0) {
          followBar = 0;
          int step = editBar * 16 + w;
          lockBank = 0;
          if (stepKey >= 0 && !stepTouched && timeNow - stepTime < 400)
            tapStep(editStep);
          stepKey = -1;
          // A step that is there waits: a tap cuts it, a hold lets the knobs change it.
          if (stepHas(step)) {
            editStep = step;
            stepKey = k;
            stepTouched = 0;
            stepTime = timeNow;
          } else {
            tapStep(step);
            stepKey = slot >= 0 && stepHas(step) ? k : -1;
            stepTouched = 1;
          }
        }
      }
      if (stepKey == k && !held) {
        if (!stepTouched && timeNow - stepTime < 400)
          tapStep(editStep);
        stepKey = -1;
      }
      if (!held && !holdByte)
        letKey(k);
      continue;
    }
    if (taps & bit) {
      int latched = 0;
      for (int j = 0; j < KEY_COUNT; j++) latched |= sent[j].on && (before >> j & 1);
      if (holdByte && !latched) {
        int same = sent[k].on;
        letKeys();
        if (same) {
          eaten |= bit;
          continue;
        }
      }
      letKey(k);
      int note = noteFor(k), vel = drum(kind) ? clamp(3 - k / ROWS, 1, 3) : 3;
      lastNote = note;
      if (drum(kind))
        editRow = note;
      startNote(k, note, vel);
    }
    if (!held && !holdByte)
      letKey(k);
  }
  static int held;
  if (held && !holdByte)
    for (int k = 0; k < KEY_COUNT; k++)
      if (!(down >> k & 1))
        letKey(k);
  held = holdByte;
  capturePads(pads);
  padsNow = overlay == PERFORM ? pads : 0;
  soloNow = solo;
  gestures = padsNow | friendPads;
  soloMask = soloNow | friendSolo;
  before = down;
}

// A button with a hold does its tap when it is let go.
static const uint8_t holders[] = {BTN_FX, BTN_SEL, BTN_SEQ, BTN_PLAY};
enum { HOLDERS = 4 };
static unsigned pressTime;
static int pressing = -1;
static void holds(void) {
  static const uint8_t pages[] = {FX, PITCHES, SEQ}, overlays[] = {PERFORM, STACK, REMIX, STACK};
  static int started;
  if (pressing < 0)
    for (int i = 0; i < HOLDERS; i++)
      if (button_pressed(holders[i])) {
        pressing = i;
        pressTime = timeNow;
        borrowed = 0;
        overlay = overlays[i];
        posterUntil = 0;
        // PLAY starts at once. It stops on release, so a hold can show the layers.
        started = holders[i] == BTN_PLAY && !running;
        if (started)
          transport();
        break;
      }
  if (pressing >= 0 && !button_held(holders[pressing])) {
    if (!borrowed && timeNow - pressTime < 260) {
      if (holders[pressing] != BTN_PLAY)
        openPage(pages[pressing]);
      else if (!started)
        transport();
    }
    pressing = -1;
    overlay = NONE;
    // The whole-mix knobs spring back when FX is let go.
    sweep = drive = throwing = feedBoost = 0;
  }
}
static int showOverlay(void) { return overlay && (borrowed || timeNow - pressTime >= 180); }
static void controls(void) {
  int d[4];
  for (int i = 0; i < 4; i++) d[i] = encoder(ENC_KNOB1 + i);
  int turn = encoder(ENC_SELECT), flavour = encoder(ENC_ALGORITHM), layer = encoder(ENC_PRESETS);
  if (introducing) {
    if (introducing == 1) {
      introStart = timeNow;
      introducing = 2;
    }
    if (keys() || turn || flavour || layer || d[0] || d[1] || d[2] || d[3] || running || linked ||
        timeNow - introStart >= 2450)
      introducing = 0;
    for (int i = 0; introducing && i < BTN_COUNT; i++)
      if (button_pressed(i) || button_held(i))
        introducing = 0;
  }
  holds();
  if (layer) {
    stepKey = -1;
    letAll();
    turnLayer(layer);
    editBar = 0;
    posterUntil = timeNow + POSTER_MS;
  }
  if (flavour) {
    // ALGORITHM sets compressor release on THUNDER and rhythm elsewhere,
    // and on SETUP the MIDI channel.
    if (page == SEQ && stepKey >= 0 && slot >= 0 && !overlay) {
      lockBank = clamp(lockBank + flavour, 0, 2);
      stepTouched = 1;
    } else if (page == PITCHES && bass(kind) && !overlay) {
      uint8_t *v = patch()->v + P_CHORD;
      *v = (clamp((*v >> 2) + flavour, 0, 31) << 2) | (*v & 3);
    } else if (page == SETUP && !overlay) {
      letMidi();
      song.g[G_MIDI] = clamp(song.g[G_MIDI] + flavour, 0, 16);
    } else if (page == FX && !overlay)
      patch()->v[P_PULSE] = clamp(patch()->v[P_PULSE] + flavour, 1, PULSES);
    else
      turnFlavour(flavour);
    posterUntil = 0;
    turned = 4;
    turnedAt = timeNow + 1200;
  }
  if (turn) {
    posterUntil = 0;
    page = clamp(page + turn, HOME, DUO);
    if (page == SEQ)
      followBar = 1;
  }
  if (overlay) {
    for (int i = 0; i < 4; i++)
      if (d[i]) {
        borrowed = 1;
        if (overlay == PERFORM) {
          if (i == 0)
            sweep = clamp(sweep + d[i] * 4, -64, 64);
          if (i == 1)
            drive = clamp(drive + d[i] * 6, 0, 127);
          if (i == 2)
            throwing = clamp(throwing + d[i] * 8, 0, 127);
          if (i == 3)
            feedBoost = clamp(feedBoost + d[i] * 5, -100, 100);
        }
        if (overlay == STACK) {
          uint8_t *v = &stackPatch()->v[P_MIX + i];
          *v = clamp(*v + d[i] * 3, 0, 127);
        }
      }
  } else {
    for (int i = 0; i < 4; i++)
      if (d[i]) {
        turnKnob(i, d[i]);
        posterUntil = 0;
        turned = i;
        turnedAt = timeNow + 1200;
      }
  }
  if (button_pressed(BTN_ENV))
    openPage(ENV);
  if (button_pressed(BTN_LFO))
    openPage(LFO);
  if (button_pressed(BTN_EDIT)) {
    if (overlay == PERFORM && slot >= 0 && !recording) {
      borrowed = 1;
      padTake = -1;
      snapshot(slot, W_STEPS, 0);
      for (unsigned i = 0; i < song.count; i++) {
        unsigned e = song.note[i];
        if (automation(e) && !(e & LOCK) && layerOf(e) == slot)
          song.note[i] = 0;
      }
      say("PADS CLEARED");
    } else
      undoHere();
  }

  static unsigned arpTime, homeTime, saveTime, recTime, gloTime;
  static int gloDown, arpDown, homeDown, saveDown, recDown, wasRecording;
  // GLO opens the shared pages. Held, it joins a friend or leaves again.
  if (button_pressed(BTN_GLO)) {
    gloTime = timeNow;
    gloDown = 1;
  }
  if (gloDown && button_held(BTN_GLO) && timeNow - gloTime >= 600) {
    gloDown = 0;
    holdDuo();
  }
  if (gloDown && !button_held(BTN_GLO)) {
    gloDown = 0;
    openPage(page >= GLOBAL && page < METER ? page + 1 : page == METER ? METER : GLOBAL);
  }
  if (button_pressed(BTN_ARP)) {
    arpTime = timeNow;
    arpDown = 1;
  }
  if (arpDown && button_held(BTN_ARP) && timeNow - arpTime >= 450) {
    holdByte ^= 1;
    arpDown = 0;
    say(holdByte ? "HOLD ON" : "HOLD OFF");
  }
  if (arpDown && !button_held(BTN_ARP)) {
    arpDown = 0;
    openPage(ARP);
  }
  if (button_pressed(BTN_HOME)) {
    homeTime = timeNow;
    homeDown = 1 + (page == HOME && !overlay);
    page = HOME;
    posterUntil = 0;
    notice = 0;
  }
  if (homeDown && button_held(BTN_HOME) && timeNow - homeTime >= 600) {
    homeDown = 0;
    letAll();
    hush(255);
    say("SILENCE");
  }
  // HOME on the home page puts the whole display away, or brings it back.
  if (!button_held(BTN_HOME)) {
    if (homeDown == 2) {
      bare ^= 1;
      turnedAt = 0;
    }
    homeDown = 0;
  }
  if (button_pressed(BTN_SAVE)) {
    saveTime = timeNow;
    saveDown = 1;
  }
  if (saveDown && button_held(BTN_SAVE) && timeNow - saveTime >= 900) {
    Patch *p = patch(), old = *p;
    if (slot >= 0)
      snapshot(slot, W_RESET, 0);
    else {
      undo.hand[kind] = old;
      handUndo = (handUndo | 1u << kind) & ~(256u << kind);
    }
    fresh(p, kind);
    turnFlavour(old.v[P_FLAV]);
    p->v[P_BARS] = old.v[P_BARS];
    p->v[P_USED] = old.v[P_USED];
    p->v[P_OCT] = old.v[P_OCT];
    saveDown = 0;
    say("LAYER RESET / EDIT UNDO");
  }
  if (saveDown && !button_held(BTN_SAVE)) {
    saveDown = 0;
    saveSong();
  }

  if (button_pressed(BTN_REC) && overlay == PERFORM) {
    borrowed = 1;
    if (padTake >= 0)
      padTake = -1;
    else if (slot >= 0 && running && songSub >= 0 && !recording) {
      padTake = slot;
      padStep = -1;
    } else
      say("PLAY A LAYER FIRST");
  } else if (button_pressed(BTN_REC)) {
    recTime = timeNow;
    recDown = 1;
    wasRecording = recording;
    posterUntil = 0;
    if (page == SEQ && !recording)
      page = HOME;
    if (overlay == STACK) {
      borrowed = 1;
      record(!recording);
    } else {
      if (overlay)
        borrowed = 1;
      record(0);
    }
  }
  if (recDown && button_held(BTN_REC)) {
    // Holding REC clears the layer, and holding on clears the whole stack.
    unsigned age = timeNow - recTime;
    if (recDown == 1 && age >= 350) {
      recDown = 2;
      say("KEEP HOLDING TO CLEAR");
    }
    if (recDown == 2 && age >= 900) {
      recDown = 3;
      if (!wasRecording) {
        if (songSub < 0 && running)
          cue(E_STOP);
        recording = 0;
      }
      if (slot >= 0 && !notesIn(slot)) {
        clearLayer();
        gone = 0;
        notice = 0;
      } else if (slot >= 0) {
        snapshot(slot, W_CLEAR, 0);
        clearLayer();
      }
      int left = 0;
      for (int i = 0; i < LAYERS; i++) left += song.stack[i].v[P_USED];
      if (left)
        say("HOLD ON TO CLEAR ALL");
    }
    if (recDown == 3 && age >= 2600) {
      recDown = 4;
      clearAll();
    }
  } else
    recDown = 0;

  int oct = button_pressed(BTN_OCT_UP) - button_pressed(BTN_OCT_DOWN);
  if (button_held(BTN_OCT_UP) && button_held(BTN_OCT_DOWN)) {
    patch()->v[P_OCT] = 2;
    letKeys();
  } else if (oct) {
    if (page == SEQ) {
      followBar = 0;
      editBar = clamp(editBar + oct, 0, (1 << loopBars()) - 1);
      editStep = editBar * 16 + editStep % 16;
    } else if (!drum(kind)) {
      patch()->v[P_OCT] = clamp(patch()->v[P_OCT] + oct, 0, 4);
      static const char *const words[] = {"OCTAVE -2", "OCTAVE -1", "OCTAVE 0", "OCTAVE +1", "OCTAVE +2"};
      say(words[patch()->v[P_OCT]]);
      letKeys();
    }
  }
  if (followBar && running && songSub >= 0)
    editBar = songSub / STEP % loopSteps() / 16;
  editBar = clamp(editBar, 0, (1 << loopBars()) - 1);
  if (recording)
    writeTakes(0);
}
