// SPDX-License-Identifier: GPL-3.0-only
// One of two instruments, driven by pair.py through a pretend radio.
#include "rig.h"
void start(void) {
  setup();
  pass(100);
  page = HOME;
  posterUntil = 0;
}
void steps_(int n) {
  while (n--) block();
}
int pull(void) {  // the oldest message waiting for the air, or 0
  if (!outIn)
    return 0;
  int m = outbox[0];
  outIn--;
  memmove(outbox, outbox + 1, outIn * 4);
  return m;
}
int waitingOut(void) { return outIn; }
int push(int m) {
  if (inIn - inOut >= 64)
    return 0;
  inbox[inIn++ & 63] = m;
  return 1;
}
void air(int state, int role, int found) {
  bleState = state;
  if (role >= 0)
    bleRole = role;
  bleFound = found;
}
int airState(void) { return bleState; }
int airRole(void) { return bleRole; }
void tapHeld(int b) { tapNow(b); }
void tapB(int b) { tap(b); }
void downB(int b) { down2(b); }
void upB(void) { up2(); }
void keysTo(unsigned m) { down(m); }
void turnE(int e, int n) { turn(e, n); }
void resetHand(int k, int bars) {
  song.g[G_BARS] = bars;
  int a = 0, b = 0;
  for (int i = 0; i < KINDS; i++) {
    if (order[i] == k)
      a = i;
    if (order[i] == kind)
      b = i;
  }
  for (int i = 0; kind != k && i < 40; i++) turn(ENC_PRESETS, a > b ? 1 : -1);
  assert(kind == k);
}
int get(int what) {
  int v[] = {linked,
             host,
             running,
             songSub,
             slot,
             kind,
             recording,
             song.count,
             friendSlot,
             friendKind,
             friendRec,
             page,
             layersUsed(),
             ready,
             (int)gestures,
             mostOut,
             song.g[G_TEMPO],
             (int)(clockPart / (CLOCK_UNIT / 256)),
             seeking,
             saved,
             (int)undoable,
             parting,
             players[FRIEND].n,
             squeeze[0]};
  return v[what];
}
int byteIn(int l, int i) { return song.stack[l].v[i]; }
int live(int bus) {
  int n = 0;
  for (int i = 0; i < TONES; i++) n += tones[i].on && tones[i].gate && tones[i].bus == bus;
  return n;
}
int notes(int l) { return notesIn(l); }
int alike(int b) { return checkOf(b); }
int blocks(void) { return BLOCKS; }
int valid(void) { return validSong(&song); }
void spoil(int i, int v) {  // as if the radio had lost something
  if (i < 2048) {
    song.note[i] = sentNote[i] = v;
  } else {
    song.stack[i - 2048].v[P_K] = v;
    sentByte[(i - 2048) * P_SIZE + P_K] = v;
  }
}
int said(const char *s) { return notice && !strcmp(notice, s); }
void put_(int l, int at, int n) { addNote(packNote(l, at, n, 2, 3, 1, 0)); }
unsigned print_(void) {
  unsigned h = 1;
  for (unsigned i = 0; i < sizeof song.note / 4; i++)
    if (noteAt(i))
      h += noteAt(i) * 2654435761u;
  return h;
}
int loud(void) {
  int m = 0;
  for (int i = 0; i < 512; i++)
    if (abs(heard[i]) > m)
      m = abs(heard[i]);
  return m;
}
