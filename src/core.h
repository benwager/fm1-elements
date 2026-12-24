// SPDX-License-Identifier: GPL-3.0-only
// Keep the sample loops in the FM-1's separate executable SRAM. They run
// only in audio(), with flash enabled for the read-only sample banks.
// As in fm1_flash.h, a volatile pointer spans the PI32 direct-call range.
#if defined(FELUCCA_ID) && !defined(__wasm__) && !FOMA_MVAVE
#define DSP_RAM __attribute__((section(".ram_text"), noinline, used))
#define DSP_CALL(fn) (*(__typeof__(&fn) volatile){&fn})
#define DSP_INLINE inline __attribute__((always_inline))
#else
#define DSP_RAM
#define DSP_CALL(fn) fn
#define DSP_INLINE inline
#endif
// The whole instrument: a cast of layers, up to eight of them stacked in a
// loop, and one shared list of notes. PRESETS picks a layer and every other
// control belongs to it.
// Saved loops hold these numbers, so new layers go on the end.
enum { THUNDER, EARTH, AIR, SPACE, RAIN, FIRE, SUN, SEA, WIND, ICE, MOON, SIGNAL, KINDS, CAST = 12 };
static const uint8_t order[KINDS] = {THUNDER, RAIN, EARTH, FIRE,  SUN,  AIR,
                                     SEA,     WIND, ICE,   SPACE, MOON, SIGNAL};
static DSP_INLINE int bass(int k) { return k == EARTH || k == FIRE; }
static int lastFlavour(int k) { return k == FIRE ? 10 : k == WIND || k == SIGNAL || k == ICE ? 9 : 7; }
static int drum(int kind) { return kind == THUNDER || kind == RAIN; }
static int mono(int kind) { return kind == EARTH || kind == FIRE || kind == WIND; }
// Live keys have a bus of their own, and so does a friend's hand in a duo.
enum { LAYERS = 8, HAND = LAYERS, FRIEND, BUSES, NOTES = 2048 };
enum {
  P_KIND,
  P_FLAV,
  P_K,
  P_FX = P_K + 4,
  P_ENV = P_FX + 4,
  P_LFO = P_ENV + 4,
  P_ARP = P_LFO + 4,
  P_MIX = P_ARP + 4,
  P_CHORD = P_MIX + 4,
  P_OCT,
  P_BARS,
  P_MUTE,
  P_USED,
  P_PULSE,
  P_SIZE = 32
};
enum { FX_FILTER, FX_GATE, FX_ECHO, FX_DIRT };
// The last effect suits the flavour (moves.h), and gentle layers swell where others chop.
enum { DIRT, ROOM, CHORUS, PHASER, FLANGE };
static const uint8_t gentle[CAST] = {0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 1, 0};
enum { MIX_LEVEL, MIX_PAN, MIX_ROOM, MIX_DUCK };
enum {
  G_TEMPO,
  G_SWING,
  G_BARS,
  G_OUT,
  G_TIME,
  G_FEED,
  G_ROOM,
  G_CLICK,
  G_KEY,
  G_SCALE,
  G_KIND,
  G_SYNC,
  G_TUNE,
  G_MIDI,  // the channel notes come in on, 0 for all of them
  G_SIZE = 16
};
enum { KICK, SNARE, HAT, CLAP, OPEN_HAT, RIM, TOM, SHAKER, ROWS };
enum { STEP = 24, BEAT = 4 * STEP, BAR = 4 * BEAT, CHUNK = 32, CHROMA = 64, MAGIC = 0x46503430 };
typedef struct {
  uint8_t v[P_SIZE];
} Patch;
typedef struct {
  uint32_t magic;
  uint8_t g[G_SIZE];
  Patch hand[CAST], stack[LAYERS];
  uint32_t count, note[NOTES];
} Song;
_Static_assert(sizeof(Song) <= SETTINGS_MAX, "the loop must fit the settings flash");
static Song song, undo POOL;
static Song file POOL;
static Patch friendHand[CAST] POOL;
static volatile int friendKind;
static volatile int slot = -1;  // Selected loop bypasses the backing caches.

// One note in 32 bits. A velocity of zero marks a deleted entry, so a single
// write adds or removes a note while the audio interrupt reads the list.
static unsigned packNote(int layer, int at, int note, int len, int vel, int rep, int slide) {
  return (unsigned)note | (unsigned)layer << 7 | (unsigned)at << 10 | (unsigned)(len - 1) << 18 |
         (unsigned)(rep - 1) << 27 | (unsigned)vel << 29 | (unsigned)slide << 31;
}
static int noteOf(unsigned e) { return e & 127; }
static int layerOf(unsigned e) { return e >> 7 & 7; }
static int atOf(unsigned e) { return e >> 10 & 255; }
static int lenOf(unsigned e) { return 1 + (e >> 18 & 511); }  // half steps
static int repOf(unsigned e) { return 1 + (e >> 27 & 3); }
static int velOf(unsigned e) { return e >> 29 & 3; }
static int slideOf(unsigned e) { return e >> 31; }

// Velocity zero with bit 31 set is automation. Bits 0..6 and 18..26
// hold a pad mask, or a knob value and field index when bit 27 is set.
// Plain zero remains a free slot. Keep all 128 playable pitches.
enum { LOCK = 1 << 27 };
static int occupied(unsigned e) { return e >> 29; }
static int automation(unsigned e) { return (e >> 29) == 4; }
static int lockField(int i) {
  return (i >= P_K && i < P_ENV) || i == P_MIX + MIX_ROOM || i == P_ARP || i == P_ARP + 1;
}
static unsigned eventAt(int b, int step, int field, unsigned value) {
  return packNote(b, step, value & 127, 1 + (field ? field : (int)(value >> 7)), 0, field ? 2 : 1, 1);
}
// Each 32-slot block lists the sixteenths that may contain automation.
// A stale bit after deletion only costs a scan. Rebuild on song load.
static uint16_t eventSteps[NOTES / 32];
static void indexEvent(unsigned i, unsigned e) {
  if (automation(e))
    eventSteps[i >> 5] |= 1u << (atOf(e) & 15);
}
static volatile unsigned loopPads;
static volatile int soloMask;
static unsigned freePhase;
static Patch stepPatch[LAYERS];
static unsigned lockMask;
static DSP_INLINE int clamp(int x, int a, int b) { return x < a ? a : x > b ? b : x; }
// PI32 emits an integer divide even for signed x/2. Keep C's rounding
// towards zero instead of introducing a DC bias on negative half-cycles.
static DSP_INLINE int truncShift(int x, unsigned bits) {
  return (x + ((x >> 31) & ((1 << bits) - 1))) >> bits;
}
static DSP_INLINE int magnitude(int x) { return x < 0 ? -x : x; }
static int16_t waveTable[2049];
static DSP_INLINE int osc(unsigned phase) {
  unsigned n = phase >> 21;
  int a = waveTable[n], f = (phase >> 16) & 31;
  return a + (((waveTable[n + 1] - a) * f + 16) >> 5);
}
static DSP_INLINE int limit(int x) {
  int a = x < 0 ? -x : x;
  if (a <= 18000)
    return x;
  int y = 30000 - 144000000 / (a - 6000);
  return x < 0 ? -y : y;
}

// Seven degrees in every scale, so a recorded part follows a change of scale.
static const uint8_t scales[][7] = {{0, 2, 3, 5, 7, 8, 10}, {0, 2, 4, 5, 7, 9, 11},  {0, 2, 3, 5, 7, 9, 10},
                                    {0, 1, 3, 5, 7, 8, 10}, {0, 3, 3, 5, 7, 10, 10}, {0, 3, 5, 6, 7, 10, 10},
                                    {0, 2, 3, 5, 7, 8, 10}};
enum { SCALE_CHROMATIC = 6 };
static const uint8_t chords[][5] = {{0}, {0, 2, 4}, {0, 2, 4, 6}, {0, 4, 9}, {0, 2, 4, 6, 8}};
static const uint8_t chordSize[] = {1, 3, 4, 3, 5};
enum { CHORD_KINDS = 5 };
static const uint8_t home[CAST] = {0, 36, 48, 60, 0, 36, 60, 60, 72, 72, 48, 60};
static int pitchOf(int kind, int note, int offset) {
  if (note >= CHROMA) {
    static const uint8_t minor[] = {0, 2, 3, 5, 7, 8, 10, 12, 14, 15};
    return clamp(home[kind] + note - 83 + minor[offset], 24, 108);
  }
  int d = note + offset;
  return clamp(home[kind] - 24 + song.g[G_KEY] + 12 * (d / 7) + scales[song.g[G_SCALE]][d % 7], 24, 108);
}
static int bpm(void) { return 60 + song.g[G_TEMPO]; }
static int steps(int bars) { return 16 << bars; }

// What the foreground and the audio interrupt tell each other.
static volatile int running, recording, songSub = -1, handKind;
static volatile unsigned lfoPhase, gestures;
static volatile int hits[BUSES], lastHit[BUSES], arpAt[BUSES], level[BUSES];
static volatile int sweep, drive, throwing, feedBoost;  // whole-mix knobs while FX is held
static volatile int squeeze[4], slew;                   // a friend's, and a nudge to keep time with them
enum { E_ON = 1, E_OFF, E_KILL, E_PLAY, E_COUNT, E_STOP, E_SEEK };
enum { MINE = 1, THEIRS = 2, LOOPING = 256 * STEP };  // whose key, and the longest loop
static volatile uint32_t mail[64];
static volatile unsigned mailIn, mailOut;
// Called from everywhere and never in a hurry: one copy keeps the flash free.
static __attribute__((noinline)) void post(int what, int bus, int note, int vel) {
  if (mailIn - mailOut >= 64)
    return;
  mail[mailIn & 63] = (unsigned)what | (unsigned)bus << 8 | (unsigned)note << 16 | (unsigned)vel << 24;
  mailIn = mailIn + 1;
}
// In a duo, what one player does reaches the other through these.
static int linked, host;
static void tell(int what, int value);
static void cue(int what) {
  post(what, 0, 0, 0);
  tell(what, 0);
}
static void hush(int bus) {
  post(E_KILL, bus, 0, 0);
  tell(E_KILL, bus & 127);
}
enum {
  ROLL = 1,
  CHOP = 2,
  CRUSH = 4,
  DUB = 8,
  LIFT = 16,
  LOOP_BEAT = 32,
  REVERSE = 64,
  BRAKE = 128,
  GHOST = 256,
  GLASS = 512,
  HALF_SPEED = 1024,
  FREEZE = 2048,
  ORBIT = 4096,
  LOOP_HALF = 8192,
  JET = 16384,
  SWELL = 32768
};
