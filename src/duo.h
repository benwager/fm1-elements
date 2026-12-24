// SPDX-License-Identifier: GPL-3.0-only
// Two FM-1s in one loop. Both hold the whole song and make their own sound,
// so only changes cross the air: a byte for a turned knob, four messages for
// a note. The player who holds GLO visits. Their own loop waits in memory.
//
// Everything is a control change, and its channel says what it carries.
enum { PROTOCOL = 43 };
enum { W_BYTE = 0, W_NOTE = 6, W_KEY = 10, W_HELD, W_TIME, W_ORDER, W_CHECK, W_LINK };
enum {
  O_HERE = 32,
  O_SAVE = E_SEEK + 1,
  O_SAID,
  O_STATE,
  O_AGAIN,
  O_READY,
  O_RESTART,
  O_SQUEEZE = 40,
  O_PADS = 44,
  O_SOLO = 47
};
enum { L_HELLO = 80, L_WELCOME, L_BYE, L_GOT };
// Byte numbers: the stack, then the sender's own hand patches, then the song.
enum { B_HANDS = LAYERS * P_SIZE, B_SONG = B_HANDS + CAST * P_SIZE, BYTES = B_SONG + G_SIZE };
enum { CELL = 32, NOTE_BLOCKS = NOTES / CELL, BLOCKS = LAYERS + 1 + NOTE_BLOCKS, WINDOW = 24 };
static uint8_t sentByte[BYTES] POOL;  // what the other side has, as far as we know
static uint32_t sentNote[NOTES] POOL;
static Patch arriving[LAYERS] POOL;  // a new layer, until all of it is here
static unsigned touched[BLOCKS] POOL;
static unsigned outCount, outSeen, outMoved, inCount, inTold;  // flow control
static unsigned heardAt, cueAt, settled, again[(BLOCKS + 31) / 32];
static int seeking, parting, fault, pairReady, againAt, ready;
static int friendSlot = -1, friendRec;
static bt_status_t radioState;
static struct {
  uint8_t on, bus, note;
  unsigned seen;
} theirs[32];

static void wire(int lane, int cc, int v) { midi_send(0xb0 | lane, cc, v); }
static void bulk(int lane, int cc, int v) {
  wire(lane, cc, v);
  outCount++;
}
static void tell(int what, int value) {
  if (!linked)
    return;
  if (what >= E_PLAY && what <= E_STOP)
    cueAt = timeNow;
  wire(W_ORDER, what, value);
}

static int byteAt(int id) {
  if (id < B_HANDS) {
    const uint8_t *v = song.stack[id / P_SIZE].v;
    return v[P_USED] ? v[id % P_SIZE] : 0;
  }
  if (id < B_SONG)
    return song.hand[(id - B_HANDS) / P_SIZE].v[(id - B_HANDS) % P_SIZE];
  return song.g[id - B_SONG];
}
static int travels(int id) {  // which output and which layer is in hand stay private
  if (id >= B_SONG)
    return id != B_SONG + G_OUT && id != B_SONG + G_KIND && id - B_SONG <= G_SCALE;
  return id < B_HANDS || (id - B_HANDS) % P_SIZE != P_KIND;
}
static unsigned noteAt(unsigned i) { return i < song.count && occupied(song.note[i]) ? song.note[i] : 0; }
static int blockOf(int id) { return id < B_HANDS ? id / P_SIZE : LAYERS; }
static void layerGone(int l) {
  for (int i = 0; i < P_SIZE; i++) sentByte[l * P_SIZE + i] = arriving[l].v[i] = 0;
  for (int i = 0; i < NOTES; i++)
    if (layerOf(sentNote[i]) == l)
      sentNote[i] = 0;
}
static void sendByte(int id) {
  int v = byteAt(id);
  if (id < B_HANDS && !byteAt(id / P_SIZE * P_SIZE + P_USED)) {  // one message clears a layer and its notes
    id = id / P_SIZE * P_SIZE + P_USED;
    layerGone(id / P_SIZE);
  }
  sentByte[id] = v;
  if (id < B_HANDS || id >= B_SONG)
    touched[blockOf(id)] = timeNow;
  bulk(W_BYTE + (id >> 7), id & 127, v);
}
static int noteCheck(unsigned i, unsigned e) { return ((e ^ e >> 13 ^ e >> 26) + i * 37) & 8191; }
static void sendNote(unsigned i) {
  unsigned e = noteAt(i);
  int c = noteCheck(i, e);
  unsigned part[] = {i | (unsigned)(c & 7) << 11, e & 16383, e >> 14 & 16383,
                     e >> 28 | (unsigned)(c >> 3) << 4};
  sentNote[i] = e;
  touched[LAYERS + 1 + i / CELL] = timeNow;
  for (int k = 0; k < 4; k++) bulk(W_NOTE + k, part[k] & 127, part[k] >> 7);
}
// A layer's USED byte goes last, so the other side never plays half a patch.
static int inOrder(int i) { return i == P_USED ? P_PULSE : i == P_PULSE ? P_USED : i; }
static void flushPatch(int from) {
  for (int i = 0; i < P_SIZE; i++) {
    int id = from + inOrder(i);
    if (travels(id) && byteAt(id) != sentByte[id])
      sendByte(id);
  }
}
static void sendHere(void) {
  static int told;
  int now = kind | (slot + 1) << 4 | (recording ? 256 : 0);
  if (now == told && timeNow - settled < 320)
    return;
  told = now;
  settled = timeNow;
  wire(W_ORDER, O_HERE, kind | (recording ? 16 : 0));
  wire(W_ORDER, O_HERE + 1, slot + 1);
}
static void tellKey(int bus, int note, int vel) {
  if (!linked)
    return;
  if (vel) {
    sendHere();
    flushPatch(bus < LAYERS ? bus * P_SIZE : B_HANDS + kind * P_SIZE);
  }
  wire(W_KEY, note, bus | vel << 4);
}

static int spare(void) { return outCount - outSeen < WINDOW; }
static int pendingIn(int b) {
  if (b < LAYERS) {
    for (int i = 0; i < P_SIZE; i++)
      if (byteAt(b * P_SIZE + i) != sentByte[b * P_SIZE + i])
        return 1;
    return 0;
  }
  if (b == LAYERS) {
    for (int i = B_SONG; i < BYTES; i++)
      if (travels(i) && byteAt(i) != sentByte[i])
        return 1;
    return 0;
  }
  for (unsigned i = (b - LAYERS - 1) * CELL, n = 0; n < CELL; n++)
    if (noteAt(i + n) != sentNote[i + n])
      return 1;
  return 0;
}
static int checkOf(int b) {
  unsigned h = b + 1;
  if (b < LAYERS)
    for (int i = 0; i < P_SIZE; i++) h = h * 31 + byteAt(b * P_SIZE + i);
  else if (b == LAYERS) {
    for (int i = B_SONG; i < BYTES; i++)
      if (travels(i))
        h = h * 31 + byteAt(i);
  } else
    for (unsigned i = (b - LAYERS - 1) * CELL, n = 0; n < CELL; n++) h = h * 16777619u ^ noteAt(i + n);
  return (h ^ h >> 14 ^ h >> 28) & 16383;
}
static void sendChanges(void) {
  for (int l = 0; l < LAYERS && spare(); l++)
    for (int i = 0; i < P_SIZE && spare(); i++) {
      int id = l * P_SIZE + inOrder(i);
      if (byteAt(id) != sentByte[id])
        sendByte(id);
    }
  for (int i = B_SONG; i < BYTES && spare(); i++)
    if (travels(i) && byteAt(i) != sentByte[i])
      sendByte(i);
  for (int i = B_HANDS; i < B_SONG && spare(); i++)
    if (travels(i) && byteAt(i) != sentByte[i])
      sendByte(i);
  unsigned i = 0;
  for (; i < NOTES && spare(); i++)
    if (noteAt(i) != sentNote[i])
      sendNote(i);
  if (host && !ready && i == NOTES && outSeen == outCount) {
    ready = 1;
    wire(W_ORDER, O_READY, 0);
  }
  // What the guest found to be wrong is sent again, all of it.
  for (int b = 0; host && b < BLOCKS && spare(); b++)
    while ((again[b / 32] >> (b % 32) & 1) && spare()) {
      int n = againAt++;
      if (b < LAYERS)
        sendByte(b * P_SIZE + inOrder(n));
      else if (b == LAYERS) {
        if (n < G_SIZE && travels(B_SONG + n))
          sendByte(B_SONG + n);
      } else
        sendNote((b - LAYERS - 1) * CELL + n);
      if (againAt == CELL || (b < LAYERS && !byteAt(b * P_SIZE + P_USED))) {
        againAt = 0;
        again[b / 32] &= ~(1u << (b % 32));
      }
    }
}

static void lostLayer(int l, const char *why) {
  if (slot != l)
    return;
  for (int i = 0; i < 12; i++) takes[i].on = 0;
  if (recording) {
    recording = 0;
    if (songSub < 0 && running)
      cue(E_STOP);
  }
  slot = -1;
  say(why);
}
static void takeByte(int id, int v) {
  if (id >= BYTES || !travels(id))
    return;
  if (id >= B_SONG) {
    if (v > topG[id - B_SONG] || (host && byteAt(id) != sentByte[id]))
      return;  // the host has the last word
    song.g[id - B_SONG] = v;
  } else if (id >= B_HANDS) {
    int i = (id - B_HANDS) % P_SIZE;
    if (validByte((id - B_HANDS) / P_SIZE, i, v))
      friendHand[(id - B_HANDS) / P_SIZE].v[i] = v;
    return;
  } else {
    int l = id / P_SIZE, i = id % P_SIZE, used = song.stack[l].v[P_USED];
    if (host && used && byteAt(id) != sentByte[id])
      return;
    if (i == P_USED && !v) {
      if (used) {
        if (slot == l) {
          song.hand[kind] = song.stack[l];
          song.hand[kind].v[P_USED] = song.hand[kind].v[P_MUTE] = 0;
        }
        post(E_KILL, l, 0, 0);
        lostLayer(l, "YOUR FRIEND CLEARED IT");
        song.stack[l].v[P_USED] = 0;
        wipeNotes(&song, l);
      }
      layerGone(l);
    } else if (!used) {
      arriving[l].v[i] = v;
      if (i != P_USED)
        return;
      for (int k = 0; k < P_SIZE; k++)
        if (!validByte(arriving[l].v[P_KIND], k, arriving[l].v[k]))
          return;  // the checks will ask again
      post(E_KILL, l, 0, 0);
      wipeNotes(&song, l);
      song.stack[l] = arriving[l];
      undoable &= ~(1u << l);
      gone &= ~(1u << l);  // that place belongs to another layer now
      for (int k = 0; k < P_SIZE; k++) sentByte[l * P_SIZE + k] = arriving[l].v[k];
    } else {
      if (!validByte(song.stack[l].v[P_KIND], i, v))
        return;
      if (i == P_KIND && v != song.stack[l].v[i]) {
        post(E_KILL, l, 0, 0);
        lostLayer(l, "YOUR FRIEND GOT THERE FIRST");
        song.stack[l].v[P_FLAV] = song.stack[l].v[P_CHORD] = 0;
      }
      song.stack[l].v[i] = v;
    }
  }
  sentByte[id] = byteAt(id);
  // Both on one knob: repeat the host's answer, so they agree in the end.
  if (host && timeNow - touched[blockOf(id)] < 150)
    bulk(W_BYTE + (id >> 7), id & 127, byteAt(id));
}
static void takeNote(int part, unsigned v) {
  static unsigned p[4];
  static int next;
  if (part != next && part) {
    next = 0;
    return;
  }
  p[part] = v;
  next = part + 1;
  if (next < 4)
    return;
  next = 0;
  unsigned i = p[0] & 2047, e = p[1] | p[2] << 14 | (p[3] & 15) << 28;
  if ((int)(p[0] >> 11 | p[3] >> 4 << 3) != noteCheck(i, e) || (host && noteAt(i) != sentNote[i]))
    return;
  putNote(i, e);
  sentNote[i] = noteAt(i);
  touched[LAYERS + 1 + i / CELL] = timeNow;
}

static int theirBus(int bus) { return bus == HAND ? FRIEND : bus; }
static void theirKey(int note, int v, int refresh) {
  int bus = v & 15, vel = refresh ? 2 : v >> 4 & 3, at = -1, empty = -1;
  if (bus > HAND)
    return;
  for (int i = 0; i < 32; i++) {
    if (theirs[i].on && theirs[i].bus == bus && theirs[i].note == note)
      at = i;
    if (!theirs[i].on)
      empty = i;
  }
  if (refresh && at >= 0) {
    theirs[at].seen = timeNow;
    return;
  }
  if (at < 0)
    at = empty;
  if (at < 0)
    return;
  theirs[at].on = vel > 0;
  theirs[at].bus = bus;
  theirs[at].note = note;
  theirs[at].seen = timeNow;
  post(vel ? E_ON : E_OFF, theirBus(bus), note, vel | 4);
}
// The host says where it is ten times a second. Delays only ever make it look
// late, so the earliest of eight is the truth, give or take the fastest trip.
static int judged, best, far;
static void takeTime(int at) {
  if (host || timeNow - cueAt < 250)
    return;
  if (!running) {
    post(E_SEEK, 0, at & 255, at >> 8);
    cueAt = timeNow;
    judged = far = 0;
    return;
  }
  int sub, part, theirs_ = at >= LOOPING ? at - LOOPING - BAR : at;
  do {
    sub = songSub;
    part = clockPart / (CLOCK_UNIT / 256);
  } while (sub != songSub);
  if (slew > CLOCK_UNIT / 4 || slew < -CLOCK_UNIT / 4)
    return;
  int mine = sub < 0 ? sub : sub % LOOPING, d = (theirs_ - mine) * 256 - part + bpm() * 3;
  if (theirs_ >= 0 && mine >= 0) {
    if (d > LOOPING * 128)
      d -= LOOPING * 256;
    if (d < -LOOPING * 128)
      d += LOOPING * 256;
  }
  if (d > STEP * 128 || d < -STEP * 128) {
    judged = 0;
    if (++far >= 2) {
      far = 0;
      post(E_SEEK, 0, at & 255, at >> 8);
    }
    return;
  }
  far = 0;
  best = judged ? (d > best ? d : best) : d;
  // A wide gap closes at once, a small one by halves.
  int off = magnitude(best);
  if (++judged < (off > 384 ? 3 : 8))
    return;
  judged = 0;
  if (off > 128)
    slew = best * (CLOCK_UNIT / 256) / (off > 384 ? 1 : 2);
}
static void theirOrder(int what, int v) {
  static int idle;
  if (what == E_KILL) {
    if (v >= 127)
      post(E_KILL, 255, 0, 0);
    else if (v <= HAND)
      post(E_KILL, theirBus(v), 0, 0);
  } else if (what == E_PLAY || what == E_COUNT) {
    cueAt = timeNow;
    if (!running)
      post(what, 0, 0, 0);
  } else if (what == E_STOP) {
    cueAt = timeNow;
    if (running) {
      endTake();
      post(E_STOP, 0, 0, 0);
    }
  } else if (what == O_SAVE && host)
    wire(W_ORDER, O_SAID, saveSong());
  else if (what == O_SAID && !host && v < 3)
    say(v ? saveWords[v] : "SAVED ON YOUR FRIEND'S");
  else if (what == O_STATE && !host) {
    idle = v || !running || timeNow - cueAt < 400 ? 0 : idle + 1;
    if (idle > 1) {
      endTake();
      post(E_STOP, 0, 0, 0);
      idle = 0;
    }
  } else if (what == O_AGAIN && host && v < BLOCKS)
    again[v / 32] |= 1u << (v % 32);
  else if (what == O_READY && !host) {
    ready = 1;
    say("YOU ARE IN");
  } else if (what == O_RESTART)
    inCount = inTold = 0;
  else if (what == O_HERE && (v & 15) < KINDS) {
    friendKind = v & 15;
    friendRec = v >> 4 & 1;
  } else if (what == O_HERE + 1 && v <= LAYERS)
    friendSlot = v - 1;
  else if (what >= O_SQUEEZE && what < O_SQUEEZE + 4) {
    int i = what - O_SQUEEZE;
    squeeze[i] = i == 1 || i == 2 ? v : i ? (v - 64) * 2 : v - 64;
  } else if (what >= O_PADS && what < O_PADS + 3) {
    int shift = 7 * (what - O_PADS);
    friendPads = (friendPads & ~(127u << shift)) | ((unsigned)v << shift);
  } else if (what == O_SOLO)
    friendSolo = (friendSolo & ~127u) | v;
  else if (what == O_SOLO + 1)
    friendSolo = (friendSolo & 127u) | (v & 1) << 7;
}
static void takeCheck(int lane, int b, int v) {
  static int low, of = -1;
  if (host || b >= BLOCKS)
    return;
  if (lane == W_CHECK) {
    low = v;
    of = b;
    return;
  }
  if (of != b || timeNow - touched[b] < 300 || pendingIn(b))
    return;
  of = -1;
  if (checkOf(b) != (low | v << 7))
    wire(W_ORDER, O_AGAIN, b);
}

static void letTheirs(void) {
  for (int i = 0; i < 32; i++)
    if (theirs[i].on) {
      theirs[i].on = 0;
      post(E_OFF, theirBus(theirs[i].bus), theirs[i].note, 4);
    }
}
static void leave(const char *why) {
  if (!linked)
    return;
  if (!host) {
    letAll();
    for (int i = 0; i < 12; i++) takes[i].on = 0;
    recording = 0;
  }
  letTheirs();
  linked = 0;
  friendSlot = -1;
  friendRec = 0;
  friendPads = friendSolo = 0;
  slew = 0;
  for (int i = 0; i < 4; i++) squeeze[i] = 0;
  if (!host) {  // home again, as it was
    post(E_STOP, 0, 0, 0);
    post(E_KILL, 255, 0, 0);
    song = file;
    undo.count = 0;
    undoable = redone = handUndo = gone = stepsEdited = 0;
    openSong();
  }
  say(why);
}
static void join(int asHost) {
  linked = 0;
  host = asHost;
  if (!host) {
    letAll();
    endTake();
    post(E_STOP, 0, 0, 0);
    post(E_KILL, 255, 0, 0);
    song.g[G_KIND] = kind;
    file = song;
    slot = -1;
    for (int i = 0; i < LAYERS; i++) song.stack[i].v[P_USED] = 0;
    song.count = 0;
    undo.count = 0;
    undoable = redone = handUndo = gone = stepsEdited = 0;
  }
  for (int l = 0; l < LAYERS; l++)
    for (int i = 0; i < P_SIZE; i++) arriving[l].v[i] = 0;
  for (int i = 0; i < NOTES; i++) sentNote[i] = 0;
  for (int i = 0; i < B_HANDS; i++) sentByte[i] = 0;
  for (int k = 0; k < CAST; k++) {
    fresh(&friendHand[k], k);
    for (int i = 0; i < P_SIZE; i++) sentByte[B_HANDS + k * P_SIZE + i] = friendHand[k].v[i];
  }
  // The guest takes the host's tempo, key and echo, and offers none.
  for (int i = 0; i < G_SIZE; i++) sentByte[B_SONG + i] = host ? 255 : song.g[i];
  for (int b = 0; b < BLOCKS; b++) touched[b] = timeNow;
  for (unsigned i = 0; i < sizeof again / sizeof *again; i++) again[i] = 0;
  outCount = outSeen = inCount = inTold = 0;
  againAt = ready = judged = far = 0;
  friendKind = THUNDER;
  settled = timeNow - 1000;
  cueAt = timeNow - 1000;
  heardAt = outMoved = timeNow;
  linked = 1;
  seeking = 0;
  say(host ? "A FRIEND IS HERE" : "JOINING");
}
static void unpair(const char *why) {
  leave(why);
  seeking = host = 0;
  fault = ble_central(0) != 0;
}

static void transmit(void) {
  static unsigned beat, timed, checked;
  static int hand, held, block, oldSqueeze[4];
  static unsigned oldPads, oldSolo;
  int full = timeNow - beat >= 320;
  if (full) {
    beat = timeNow;
    wire(W_LINK, host ? L_WELCOME : L_HELLO, PROTOCOL);
    if (host) {
      wire(W_ORDER, O_STATE, running);
      for (int l = 0; l < LAYERS; l++)
        if (!song.stack[l].v[P_USED] && timeNow - touched[l] > 1000)
          wipeNotes(&song, l);
    }
    for (int n = 0; n < 2; n++) {  // the hand patches have no checks, so repeat them slowly
      hand = (hand + 1) % (CAST * P_SIZE);
      if (spare() && travels(B_HANDS + hand))
        sendByte(B_HANDS + hand);
    }
  }
  sendHere();
  // Name a few held keys on every pass. One that is not named is let go.
  for (int n = 0; n < 2; n++) {
    held = (held + 1) % SENDERS;
    if (sent[held].on)
      wire(W_HELD, sent[held].note, sent[held].bus);
  }
  int now[] = {sweep + 64, drive, throwing, feedBoost / 2 + 64};
  for (int i = 0; i < 4; i++)
    if (full || now[i] != oldSqueeze[i])
      wire(W_ORDER, O_SQUEEZE + i, clamp(oldSqueeze[i] = now[i], 0, 127));
  if (full || padsNow != oldPads) {
    oldPads = padsNow;
    for (int i = 0; i < 3; i++) wire(W_ORDER, O_PADS + i, padsNow >> (7 * i) & 127);
  }
  if (full || soloNow != oldSolo) {
    oldSolo = soloNow;
    wire(W_ORDER, O_SOLO, soloNow & 127);
    wire(W_ORDER, O_SOLO + 1, soloNow >> 7);
  }
  if (inTold != inCount || full) {
    inTold = inCount;
    wire(W_LINK, L_GOT, inCount & 127);
  }
  if (outSeen == outCount)
    outMoved = timeNow;
  else if (timeNow - outMoved > 700) {
    outCount = outSeen = 0;
    outMoved = timeNow;
    wire(W_ORDER, O_RESTART, 0);
  }
  sendChanges();
  if (!host)
    return;
  if (running && timeNow - timed >= 100) {
    int at = songSub;
    timed = timeNow;
    at = at < 0 ? LOOPING + clamp(at + BAR, 0, BAR - 1) : at % LOOPING;
    wire(W_TIME, at & 127, at >> 7);
  }
  if (timeNow - checked >= 50) {
    checked = timeNow;
    block = (block + 1) % BLOCKS;
    if (timeNow - touched[block] > 300 && !(again[block / 32] >> (block % 32) & 1) && !pendingIn(block)) {
      int c = checkOf(block);
      wire(W_CHECK, block, c & 127);
      wire(W_LINK, block, c >> 7);
    }
  }
}
static void receive(int lane, int cc, int v) {
  if (lane == W_LINK && cc == L_HELLO && !linked && !seeking && !parting) {
    wire(W_LINK, L_WELCOME, PROTOCOL);
    if (v == PROTOCOL)
      join(1);
    else
      say("MATCH BOTH VERSIONS");
  }
  if (lane == W_LINK && cc == L_WELCOME && !linked && seeking) {
    if (v == PROTOCOL)
      join(0);
    else
      unpair("MATCH BOTH VERSIONS");
  }
  if (lane == W_LINK && cc == L_BYE && !host) {
    unpair("YOUR FRIEND LEFT");
    return;
  }
  if (!linked)
    return;
  heardAt = timeNow;
  if (lane < W_KEY)
    inCount++;
  if (lane < W_NOTE)
    takeByte(lane << 7 | cc, v);
  else if (lane < W_KEY)
    takeNote(lane - W_NOTE, cc | v << 7);
  else if (lane == W_KEY)
    theirKey(cc, v, 0);
  else if (lane == W_HELD)
    theirKey(cc, v, 1);
  else if (lane == W_TIME)
    takeTime(cc | v << 7);
  else if (lane == W_ORDER)
    theirOrder(cc, v);
  else if (lane == W_CHECK)
    takeCheck(lane, cc, v);
  else if (cc < BLOCKS)
    takeCheck(lane, cc, v);
  else if (cc == L_GOT) {
    unsigned n = (v - outSeen) & 127;
    if (n && n <= outCount - outSeen) {
      outSeen += n;
      outMoved = timeNow;
    }
  }
}

// Finding each other. Only the seeker scans. Everyone else is listening.
static unsigned retryAt;
static int isFriend(const char *s) {
  // Also recognise the previous name on protocol-compatible devices.
  const char *name = s[0] == 'F' ? "FIRMPAIR" : "ELEMENTS";
  for (int i = 0; i < 8; i++)
    if (s[i] != name[i])
      return 0;
  return !s[8] || s[8] == ' ';
}
static void holdDuo(void) {
  page = DUO;
  notice = 0;
  posterUntil = 0;
  if (linked && host) {
    leave("BACK TO ONE");
    parting = 1;
    cueAt = timeNow;
  } else if (linked)
    unpair("BACK TO YOUR OWN LOOP");
  else if (seeking)
    unpair(0);
  else {
    seeking = 1;
    retryAt = timeNow;
    fault = ble_central(1) != 0;
  }
}
static const char *duoStage(void) {
  if (linked)
    return ready ? "HOLD GLO TO LEAVE" : host ? "SENDING THE LOOP" : "FETCHING THE LOOP";
  if (!seeking)
    return radioState.ble_state == BLE_OFF ? "NO BLUETOOTH HERE" : "HOLD GLO TO JOIN A FRIEND";
  switch (radioState.ble_state) {
    case BLE_OFF:
      return "NO BLUETOOTH HERE";
    case BLE_CONNECTING:
      return "FOUND / CONNECTING";
    case BLE_CONNECTED:
    case BLE_DISCOVERING:
    case BLE_READY:
      return "SAYING HELLO";
    default:
      return fault ? "TRYING AGAIN" : "LOOKING FOR A FRIEND";
  }
}
// A clock from USB or the MIDI jack leads this FM-1, or in a duo the host's (who passes it on).
static void followClock(void) {
#if FOMA_MIDI_CLOCK
  int want = (!linked || host) && !song.g[G_SYNC] ? MIDI_USB | MIDI_TRS : 0;
  if (want != synced) {
    clock_follow(want);
    synced = want;
  }
  int c = clockCue;
  if (c) {
    clockCue = 0;
    if (c == E_STOP)
      endTake();
    tell(c, 0);
  }
  int b = clockLeads() ? (int)clock_bpm() : 0;
  if (b && (b - (60 + song.g[G_TEMPO]) * 100 > 60 || b - (60 + song.g[G_TEMPO]) * 100 < -60))
    song.g[G_TEMPO] = clamp((b + 50) / 100 - 60, 0, 120);
#endif
}
static void radio(void) {
  static unsigned scan, sentAt, waiting, window, greeted;
  followClock();
  bt_status(&radioState);
  bt_status_t b = radioState;
  int up = b.ble_state == BLE_READY;
  // If both were looking, whoever was found becomes the host.
  if (up && !pairReady && !linked && seeking)
    seeking = !!b.ble_role;
  if (!up) {
    parting = 0;
    if (linked)
      unpair(host ? "YOUR FRIEND LEFT" : "LINK LOST / YOUR OWN LOOP");
  }
  if (seeking && !up && timeNow - scan >= 150) {
    scan = timeNow;
    if (b.ble_state == BLE_ADVERTISING && (int)(timeNow - retryAt) >= 0) {
      int rc = ble_scan();
      fault = rc && rc != -2;
      // An uneven pause lets two seekers find each other.
      if (!rc)
        window = timeNow + 2200 + micros() % 1700;
    } else if (b.ble_state == BLE_SCANNING) {
      int found = 0;
      for (int i = 0; i < b.ble_count; i++) {
        char name[25];
        int rssi;
        if (ble_device(i, name, &rssi) || !isFriend(name))
          continue;
        int rc = ble_connect(i);
        fault = rc && rc != -2;
        found = !rc;
        break;
      }
      if (!found && (int)(timeNow - window) >= 0) {
        fault = ble_disconnect() != 0;
        retryAt = timeNow + 850;
      }
    }
  }
  if (linked && timeNow - heardAt > 1500) {
    if (host) {
      leave("YOUR FRIEND LEFT");
      parting = 1;
      cueAt = timeNow;
    } else
      unpair("LINK LOST / YOUR OWN LOOP");
  }
  if (linked || !seeking || b.ble_state == BLE_ADVERTISING || b.ble_state == BLE_SCANNING)
    waiting = timeNow;
  else if (timeNow - waiting > 6000) {
    waiting = timeNow;
    if (up)
      unpair("MATCH BOTH VERSIONS");
    else
      fault = ble_disconnect() != 0;
  }
  uint8_t status, cc, v;
  int src;
  // Leave the rest for the next pass rather than lose a note's end to a full mailbox.
  while (mailIn - mailOut < 40 && (src = midi_read(&status, &cc, &v)))
    if (src != MIDI_BLE)
      heardMidi(status, cc, v);
    else if (up && (status & 0xf0) == 0xb0 && cc < 128 && v < 128)
      receive(status & 15, cc, v);
  for (int i = 0; linked && i < 32; i++)
    if (theirs[i].on && timeNow - theirs[i].seen > 1100) {
      theirs[i].on = 0;
      post(E_OFF, theirBus(theirs[i].bus), theirs[i].note, 4);
    }
  if (up && timeNow - sentAt >= 12) {
    sentAt = timeNow;
    if (linked)
      transmit();
    else if (parting) {
      if (timeNow - cueAt > 3000)
        parting = 0;
      else
        wire(W_LINK, L_BYE, 0);
    } else if (seeking && timeNow - greeted >= 100) {
      greeted = timeNow;
      wire(W_LINK, L_HELLO, PROTOCOL);
    }
  }
  pairReady = up;
}
