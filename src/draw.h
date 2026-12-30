// SPDX-License-Identifier: GPL-3.0-only
#define INK RGB(16, 20, 19)
#define GOLD RGB(255, 222, 145)
#define DIM RGB(186, 187, 172)
#define PINE RGB(42, 49, 46)
#define MOSS RGB(63, 72, 66)
#define PAPER RGB(255, 246, 220)
static const uint16_t tint[] = {RGB(255, 115, 68), RGB(105, 193, 232), RGB(82, 210, 161), RGB(255, 194, 61)};
static const uint16_t cover[KINDS] = {RGB(139, 155, 205), RGB(243, 183, 101), RGB(174, 209, 94),
                                      RGB(246, 140, 112), RGB(124, 197, 207), RGB(240, 96, 58),
                                      RGB(255, 194, 61),  RGB(78, 167, 176),  RGB(115, 222, 208),
                                      RGB(167, 219, 228), RGB(150, 148, 200), RGB(255, 160, 82)};
static const char *const tags[KINDS] = {"BIG DRUMS",  "SUB BASS",   "PADS",      "ARPEGGIO",
                                        "PERCUSSION", "HEAVY BASS", "WARM KEYS", "STRINGS",
                                        "LEAD",       "BELLS",      "DRONE",     "DIGITAL"};
static const char *const flavours[KINDS][11] = {
    {"SIEGE", "TITAN", "QUAKE", "SLAM", "TAIKO", "RAZOR", "CUT", "LOFT"},
    {"NIGHT FERRY", "UNDERCURRENT", "SILT", "PRESSURE DROP", "LOW TIDE", "SUBMARINE", "BRINE", "HALFLIGHT"},
    {"MOON POOL", "CIRROSTRATUS", "PALE BLUE", "HINTERLAND", "DAYBREAK", "MIRAGE", "VAPOUR TRAIL",
     "NIGHT GARDEN"},
    {"PEARL", "DEW", "PRISM", "KOTO", "MICA", "PETAL", "LYRA", "FLOE"},
    {"TIN ROOF", "PUDDLE", "GUTTER", "BAMBOO", "CAVE", "GLASS", "DRIZZLE", "MONSOON"},
    {"FAULT LINE", "AFTERSHOCK", "BLACK TIDE", "JUGGERNAUT", "IRON JAW", "CHAIN DRIVE", "NIGHTHAWK",
     "GOLD KILLER", "TALKBOX", "STEEL GROWL", "HOT BRASS"},
    {"FELT", "TINE", "OPAL", "HONEY", "EMBER", "AMBER", "HARVEST", "RIPPLE"},
    {"NORTH SEA", "CELLO ROOM", "SILVER BOWS", "FELT ROSIN", "DOWNBOW", "VAULT", "PENDULUM", "SPINDRIFT"},
    {"TRADE WIND", "WHISTLE", "REED", "KITE", "HOLLOW", "SIROCCO", "PENNANT", "GALE", "STAB", "BOING"},
    {"ICICLE", "CHIME", "SLEIGH", "CELESTE", "HOAR", "BOWL", "CRYSTAL", "THAW", "NOEL", "MUSIC BOX"},
    {"BLUE HOUR", "STILL WATER", "ECLIPSE", "ALPENGLOW", "UMBRA", "SEA GLASS", "TRANQUIL", "FAR SIDE"},
    {"PIXEL", "MODEM", "PAGER", "LASER", "FAX", "UPLOAD", "SONAR", "TILT", "DROID", "SCRATCH"}};
#ifndef APP_VER  // tools/build.py gives it, from firmware.json
#define APP_VER "0.0.0"
#endif
#include "scenes.h"
#include "intro.h"
static __attribute__((noinline)) int label(int x, int y, const char *s, int c) {
  return text(x, y, s, c, FONT_SMALL);
}
static __attribute__((noinline)) int number(int x, int y, int n, int c) {
  char b[12];
  format_int(b, n);
  return label(x, y, b, c);
}
static __attribute__((noinline)) int bold(int x, int y, const char *s, int c) {
  label(x, y, s, c);
  return label(x + 1, y, s, c);
}
static __attribute__((noinline)) void right(int x, int y, const char *s, int c) {
  label(x - text_width(s, FONT_SMALL), y, s, c);
}
// Stock firmware's own steps for the cell's divided voltage.
static int bars(void) {
  static unsigned read;
  static int raw = -1, shown = -1;
  if (read && timeNow - read < 1000)
    return shown;
  read = timeNow | 1;
  int now = battery_raw();
  if (now < 0)
    return shown = -1;
  raw = raw < 0 ? now * 16 : raw + (now * 16 - raw) / 8;
  int level = raw >= 591 * 16 ? 3 : raw >= 561 * 16 ? 2 : raw >= 531 * 16 ? 1 : 0;
  // Wait for a clear change, so a level on the edge does not flicker.
  if (shown < 0 || level > shown + 1 || level < shown)
    shown = level;
  else if (level > shown && raw >= (537 + 30 * shown) * 16)
    shown = level;
  return shown;
}
static void cell(int x, int y) {
  int n = bars();
  if (n < 0)
    return;
  int c = n ? DIM : tint[0];
  frame(x, y, 21, 11, c);
  rect(x + 21, y + 3, 2, 5, c);
  if (usb_power()) {  // a bolt: it is charging
    for (int i = 0; i < 7; i++)
      rect(x + (i < 4 ? 12 : 13) - i + (i > 3) * 2, y + 2 + i, i == 3 ? 5 : 2, 1, GOLD);
    return;
  }
  for (int i = 0; i < n; i++) rect(x + 2 + i * 6, y + 2, 5, 7, n == 1 ? tint[0] : PAPER);
}
static void dial(int i, const char *name, int v, const char *word, int c) {
  int x = 6 + i * 59;
  rect(x, 199, 51, 2, c);
  label(x, 202, name, overlay ? GOLD : DIM);
  if (word)
    label(x, 219, word, c);
  else
    number(x, 219, v, c);
}
static int shownValue(const Field *f, int i) {
  if (page == GLOBAL && i == 0)
    return 60 + *f->at;
  if (page == SETUP && i == 1)
    return *f->at - 50;
  if (page == FX && i == FX_FILTER)
    return magnitude(*f->at - 64);
  return *f->at;
}
static void dials(void) {
  if (lockView()) {
    for (int i = 0; i < 4; i++) {
      Field f = fieldOn(lockBank - 1, i);
      int n = findEvent(editStep, f.at - patch()->v);
      int v = clamp(n < 0 ? *f.at : noteOf(song.note[n]), f.min, f.max);
      dial(i, f.name, v, f.words ? f.words[v] : 0, n < 0 ? DIM : tint[i]);
    }
    return;
  }
  if (page == SEQ) {
    static const char *const tuned[] = {"NOTE", "LENGTH", "SLIDE", "HITS"}, *const drums_[] = {
                                                                                "SOUND", "FORCE", "SHIFT",
                                                                                "HITS"};
    static const char *const hard[] = {"", "SOFT", "MID", "HARD"};
    unsigned e = 0;
    for (unsigned i = 0; i < song.count; i++)
      if (stepMatch(song.note[i], editStep))
        e = song.note[i];
    for (int i = 0; i < 4; i++) {
      const char *word = e ? 0 : "-";
      int v = 0;
      if (e && i == 0)
        word =
            noteOf(e) >= CHROMA ? keyWords[(noteOf(e) + 1) % 12] : keyWords[pitchOf(kind, noteOf(e), 0) % 12];
      if (e && i == 1)
        v = (lenOf(e) + 1) / 2;
      if (e && i == 2)
        word = onWords[slideOf(e)];
      if (e && i == 3)
        v = repOf(e);
      if (e && i == 3 && pulses(patch()) >= 0)
        word = paceWords[repOf(e) - 1];
      if (drum(kind)) {
        if (i == 0)
          word = rowWord(editRow);
        if (i == 1 && e)
          word = hard[velOf(e)];
        if (i == 2)
          word = "< >";
      }
      dial(i, i == 3 && pulses(patch()) >= 0 ? moveNames[pulses(patch())] : (drum(kind) ? drums_ : tuned)[i],
           v, word, tint[i]);
    }
    return;
  }
  for (int i = 0; i < 4; i++) {
    Field f = field(i);
    int v = shownValue(&f, i);
    const char *word = f.words ? f.words[v] : 0, *name = f.name;
    if (page == LFO && i == 3)
      word = targetWord(v);
    if (page == FX && i == FX_FILTER) {
      name = *f.at < 64 ? "LOPASS" : *f.at > 64 ? "HIPASS" : "FILTER";
      if (*f.at == 64)
        word = "OPEN";
    }
    if (page == FX && i == FX_GATE && !v)
      word = "OFF";
    if (page == ARP && i == 2 && drum(kind))
      word = "-";
    if (page == PITCHES && !i && !bass(kind) && (drum(kind) || mono(kind)))
      word = chordWords[0];
    if (page == PITCHES && i == 1 && drum(kind))
      word = "-";
    dial(i, name, v, word, tint[i]);
  }
}
static void header(void) {
  int s = songSub;
  // Only the count. It is red while a take is running.
  int counting = s < 0 && running, beat = counting ? (s + BAR) / BEAT + 1
                                          : s < 0  ? 1
                                                   : s / BEAT % (loopSteps() / 4) + 1;
  int x = label(number(8, 1, beat, recording ? tint[0] : PAPER), 1, "/", DIM);
  number(x, 1, counting ? 4 : loopSteps() / 4, recording ? tint[0] : PAPER);
  for (int i = 0; i < LAYERS; i++)
    if (song.stack[i].v[P_USED]) {
      int c = song.stack[i].v[P_MUTE] ? PINE : cover[song.stack[i].v[P_KIND]],
          h = 3 + clamp(level[i] / 500, 0, 8);
      rect(106 + i * 7, 14 - h, 5, h, c);
      if (i == slot)
        rect(106 + i * 7, 15, 5, 2, PAPER);
      else if (linked && i == friendSlot)
        rect(106 + i * 7, 15, 5, 2, tint[0]);
    }
  cell(209, 3);
}
static void stepStrip(int y) {
  unsigned mask = barMask(editBar, 1);
  int at = running && songSub >= 0 ? songSub / STEP % loopSteps() : -1;
  for (int i = 0; i < 16; i++) {
    int on = mask >> i & 1;
    rect(8 + i * 14, y, 11, 3, at == editBar * 16 + i ? WHITE : on ? cover[kind] : i % 4 ? PINE : MOSS);
  }
}
// HOME always uses the same square composition. Controls cover its edges.
static void homeScene(void) {
  view.x = 0;
  view.y = HOME_TOP;
  view.left = 0;
  view.right = 240;
  view.half = 0;
  view.full = bare;  // the controls cover the rest
  scene(kind, busNow());
  view.full = 0;
}
static void barePage(void) {
  const char *name = notice, *word = 0;
  int v = 0, fill = -1, c = GOLD;
  if (!name && (int)(turnedAt - timeNow) > 0) {
    if (turned == 4) {
      name = names[kind];
      word = flavours[kind][patch()->v[P_FLAV]];
      c = cover[kind];
    } else {
      Field f = field(turned);
      name = f.name;
      v = *f.at;
      word = f.words ? f.words[v] : 0;
      c = tint[turned];
      fill = (v - f.min) * 224 / (f.max - f.min);
    }
  }
  if (!name)
    return;
  rect(0, 206, 240, 34, INK);
  label(8, 212, name, c);
  if (word)
    right(232, 212, word, PAPER);
  else if (fill >= 0) {
    char b[12];
    format_int(b, v);
    right(232, 212, b, PAPER);
  }
  if (fill >= 0) {
    rect(8, 232, 224, 3, PINE);
    rect(8, 232, fill, 3, c);
  }
}
static void homePage(void) {
  rect(0, 0, 240, HOME_TOP, INK);
  header();
  rect(0, 189, 240, 51, INK);
  rect(0, 170, 240, 19, cover[kind]);
  if (notice) {
    bold(8, 171, notice, INK);
  } else {
    bold(8, 171, names[kind], INK);
    right(232, 171, flavours[kind][patch()->v[P_FLAV]], INK);
  }
  stepStrip(192);
  dials();
}
// Tenths of a percent of the audio deadline, rounded only for display.
static void costNumber(int x, int y, unsigned ticks, int c) {
  unsigned v = costTenths(ticks);
  int end = number(x, y, v / 10, c);
  number(label(end, y, ".", c), y, v % 10, c);
}
static int drawTime;  // of a picture lately, in sixteenths of a millisecond
static void meterPage(void) {
  unsigned row[COSTS], version;
  int stage;
  do {
    version = reportCount;
    for (int i = 0; i < COSTS; i++) row[i] = report[meterPeak][i];
    stage = reportStage;
  } while (version != reportCount);
  rect(0, 0, 240, 20, GOLD);
  bold(6, 2, meterPeak ? "DSP PEAK %" : "DSP AVG %", INK);
  right(233, 2, stage == 3 ? "ECO2" : stage == 2 ? "ECO" : stage ? "HQ" : "FULL", INK);
  if (!version || !row[TOTAL_COST]) {
    label(12, 104, version ? "DSP NEEDS FM-1 HARDWARE" : "MEASURING...", DIM);
    return;
  }
  costNumber(113, 2, row[TOTAL_COST], INK);
  label(6, 21, "LAYER", DIM);
  label(90, 21, "SND", DIM);
  label(141, 21, "FX", DIM);
  label(187, 21, "SUM", GOLD);
  unsigned rest = row[TOTAL_COST] - row[OUTPUT_COST];
  unsigned max = 0;
  for (int b = 0; b < BUSES; b++)
    if (row[b] + row[b + BUSES] > max)
      max = row[b] + row[b + BUSES];
  for (int b = 0; b < BUSES; b++) {
    int y = 38 + 16 * b, used = b >= LAYERS || song.stack[b].v[P_USED];
    int c = used ? cover[kindOf(b)] : MOSS;
    unsigned sound = row[b], fx = row[b + BUSES];
    rest -= sound + fx;
    if (b & 1)
      rect(0, y, 240, 16, PINE);
    if (b < LAYERS)
      number(6, y, b + 1, c);
    label(b < LAYERS ? 20 : 6, y,
          b == HAND     ? "LIVE"
          : b == FRIEND ? "DUO"
          : used        ? names[kindOf(b)]
                        : "-",
          c);
    if (used || sound || fx) {
      costNumber(90, y, sound, PAPER);
      costNumber(141, y, fx, DIM);
      int hot = max && sound + fx == max;
      if (hot)
        rect(183, y, 57, 16, GOLD);
      costNumber(187, y, sound + fx, hot ? INK : GOLD);
    }
  }
  label(6, 199, "FX+OUT", DIM);
  costNumber(72, 199, row[OUTPUT_COST], PAPER);
  label(127, 199, "OTHER", DIM);
  costNumber(187, 199, rest, PAPER);
  label(6, 220, "1 AVG/PEAK", DIM);
  number(label(104, 220, "PIC MS ", DIM), 220, drawTime >> 4, PAPER);
  right(233, 220, meterHold ? "2 HELD" : "2 HOLD", meterHold ? GOLD : DIM);
}
// USB configuration and the host opening the audio interface are distinct.
// The bolt only reports configuration. Neither tells us which app is recording.
static const char *usbStatus(void) {
  if (!usb_power())
    return "USB NO LINK";
#if FOMA_USB_CAPTURE && !defined(__wasm__)
  if (usb_capture_active())
    return "USB AUDIO OPEN";
#endif
  return "USB READY / AUDIO IDLE";
}
static void settingsPage(void) {
  static const char *const titles[] = {"",      "FX",   "ENVELOPE", "LFO",         "ARP",
                                       "STEPS", "KEYS", "GLOBAL",   "ECHO + ROOM", "SETUP"};
  int shared = page == GLOBAL || page == ECHOES || page == SETUP, c = shared ? GOLD : cover[kind];
  rect(0, 20, 240, 24, c);
  bold(8, 24, shared ? "ALL LAYERS" : names[kind], INK);
  right(232, 24, titles[page], INK);
  view.x = 8 - 28;
  view.y = 52;
  view.left = 8;
  view.right = 85;
  view.half = 1;
  scene(kind, busNow());
  rect(8, 127, 77, 22, INK);
  if (page == SETUP) {
    int x = label(8, 130, "MIDI ", DIM);
    if (song.g[G_MIDI])
      number(label(x, 130, "CH", GOLD), 130, song.g[G_MIDI], GOLD);
    else
      label(x, 130, "OMNI", GOLD);
  } else if (shared) {
    // The busiest audio block of the last second, as a share of its deadline.
    int x = label(8, 130, lightMix == 2 ? "ECO2 " : lightMix ? "ECO " : "DSP ", DIM);
    label(number(x, 130, dspPeak, c), 130, "%", c);
  } else if (page == FX && kind == THUNDER) {
    int x = label(8, 130, "REL ", DIM);
    label(number(x, 130, releaseMs[patch()->v[P_PULSE] - 1], GOLD), 130, "MS", GOLD);
  } else if (page == FX)
    label(label(8, 130, field(FX_GATE).name, DIM) + 4, 130, gateWords[patch()->v[P_PULSE] - 1], GOLD);
  else
    label(8, 130, page == PITCHES ? scaleWords[song.g[G_SCALE]] : flavours[kind][patch()->v[P_FLAV]], c);
  for (int i = 0; i < 4; i++) {
    Field f = field(i);
    int x = 96 + i * 36, top = page == FX && i == FX_FILTER, v = *f.at,
        fill = (v - f.min) * 22 / (f.max - f.min + !(f.max - f.min));
    if (v > f.min && !fill)
      fill = 1;
    int low = top ? (v < 64 ? v * 22 / 128 : 11) : 0,
        high = top ? (v > 64 ? 11 + (v - 64) * 11 / 63 : 11) : fill;
    if (page == LFO && i == 2) {  // the dot rides the live wave
      int w = (lfoWave(patch()->v[P_LFO], lfoPhase * lfoCycles[patch()->v[P_LFO + 1]]) + 32768) * 21 >> 16;
      high = fill;
      low = 0;
      rect(x + 31, 138 - w * 4, 3, 3, PAPER);
    }
    if (top && high == low)
      high = low + 1;
    for (int y = 0; y < 22; y++) rect(x, 138 - y * 4, 30, 3, y >= low && y < high ? tint[i] : PINE);
  }
  if (notice)
    label(8, 168, notice, GOLD);
  else if (page == PITCHES && bass(kind))
    number(label(8, 168, "ALGO  PUNCH ", DIM), 168, patch()->v[P_CHORD] >> 2, GOLD);
  else if (page == FX && kind == THUNDER)
    label(8, 168, "ALGO: RELEASE / HOLD: PADS", DIM);
  else if (page == SETUP) {
    int x = label(8, 168, usbStatus(), usb_power() ? GOLD : DIM) + 8;
#if FOMA_USB_CAPTURE && !defined(__wasm__)
    if (usb_capture_active())  // breaks in the recording since the host opened it
      number(label(x, 168, "GAPS ", DIM), 168, usb_capture_gaps(), PAPER);
#else
    (void)x;
#endif
  } else {
    static const char *const hints[] = {"",
                                        "ALGO: GATE TIME / HOLD: PADS",
                                        "SELECT TURNS PAGES",
                                        "SELECT TURNS PAGES",
                                        "HOLD ARP TO LATCH KEYS",
                                        "",
                                        "HOLD SEL FOR THE LAYERS",
                                        "GLO AGAIN FOR ECHO",
                                        "GLO AGAIN FOR SETUP",
                                        "GLO AGAIN FOR DSP"};
    label(8, 168, page == FX && gentle[kind] ? "ALGO: PULSE TIME / HOLD PADS" : hints[page], DIM);
  }
  stepStrip(190);
  dials();
}
// Both players side by side, each with the layer they have in hand.
static void half(int x, int k, int bus, int lives, const char *who, int rec) {
  view.x = x - 63;
  view.y = 48;
  view.left = x;
  view.right = x + 114;
  view.half = 0;
  scene(k, bus);
  rect(x, 198, 114, 19, cover[k]);
  bold(x + 4, 199, names[k], INK);
  label(label(x + 4, 28, who, PAPER) + 6, 28, rec ? "REC" : lives ? "IN THE LOOP" : "", rec ? tint[0] : DIM);
}
static void duoPage(void) {
  half(4, kind, busNow(), slot >= 0, "YOU", recording);
  if (linked)
    half(122, friendKind, friendSlot >= 0 ? friendSlot : FRIEND, friendSlot >= 0, "FRIEND", friendRec);
  else {
    rect(122, 48, 114, 169, PINE);
    label(126, 28, "FRIEND", MOSS);
    // Rings go out while we look.
    for (int i = 0; i < 4; i++) {
      int r = seeking ? 8 + (int)(timeNow / 24 + i * 12) % 48 : 12 + i * 13, c = seeking ? r < 26   ? GOLD
                                                                                           : r < 42 ? tint[3]
                                                                                                    : MOSS
                                                                                         : MOSS;
      for (int v = -r; v <= r; v++) {
        int w = root(r * r - v * v), in = magnitude(v) < r - 1 ? root((r - 2) * (r - 2) - v * v) : -1;
        if (in < 0)
          rect(179 - w, 130 + v, 2 * w + 1, 1, c);
        else {
          rect(179 - w, 130 + v, w - in, 1, c);
          rect(180 + in, 130 + v, w - in, 1, c);
        }
      }
    }
    rect(176, 127, 7, 7, seeking ? PAPER : MOSS);
  }
  label(8, 222, notice ? notice : duoStage(), GOLD);
}
static int hitsAt(int step) {
  for (unsigned i = 0; i < song.count; i++)
    if (stepMatch(song.note[i], step))
      return repOf(song.note[i]);
  return 0;
}
static void stepsPage(void) {
  rect(0, 20, 240, 24, cover[kind]);
  bold(8, 24, names[kind], INK);
  right(232, 24, "STEPS", INK);
  int bars = 1 << loopBars(), at = running && songSub >= 0 ? songSub / STEP % loopSteps() : -1;
  number(label(number(label(8, 50, "OCT: BAR ", DIM), 50, editBar + 1, PAPER), 50, "/", DIM), 50, bars,
         PAPER);
  right(232, 50, slot < 0 ? "NEW LAYER" : drum(kind) ? rowWord(editRow) : "ALL NOTES", cover[kind]);
  // Two rows of eight, as the white keys fall under two hands.
  for (int i = 0; i < 16; i++) {
    int x = 8 + (i % 8) * 28, y = 72 + (i / 8) * 46, step = editBar * 16 + i, n = stepHas(step);
    int c = n ? cover[kind] : i % 4 ? PINE : MOSS;
    rect(x, y, 26, 40, c);
    if (step == at)
      rect(x, y + 36, 26, 4, WHITE);
    if (step == editStep)
      frame(x - 1, y - 1, 28, 42, PAPER);
    if (n && !drum(kind))
      label(x + 4, y + 10, n - 1 >= CHROMA ? keyWords[n % 12] : keyWords[pitchOf(kind, n - 1, 0) % 12], INK);
    else if (!n)
      number(x + 4, y + 10, i + 1, i % 4 ? MOSS : DIM);
    // One dot for each time the step sounds.
    for (int h = 0; h < hitsAt(step); h++) rect(x + 3 + h * 5, y + 29, 4, 4, INK);
  }
  label(8, 170,
        lockView() ? (lockBank == 1 ? "SOUND LOCK / BELOW MIN CLEARS" : "FX LOCK / BELOW MIN CLEARS")
        : notice   ? notice
                   : "TAP CUT / HOLD + ALGO LOCK",
        notice ? GOLD : DIM);
  stepStrip(190);
  dials();
}
static void padsPage(void) {
  label(8, 24, "WHOLE MIX", GOLD);
  right(232, 24, padTake >= 0 ? "REC PADS" : notice ? notice : "REC FOR PADS", DIM);
  for (int i = 0; i < 16; i++) {
    int x = 6 + (i % 4) * 58, y = 46 + (i / 4) * 36, on = ((gestures | loopPads) & padBits[i]) != 0;
    rect(x, y, 54, 32, on ? tint[i / 4] : PINE);
    number(x + 3, y, i + 1, on ? INK : DIM);
    label(x + 3, y + 15, padNames[i], on ? INK : PAPER);
  }
  dial(0, sweep < 0 ? "LOPASS" : sweep > 0 ? "HIPASS" : "SWEEP", magnitude(sweep), 0, tint[0]);
  dial(1, "DRIVE", drive, 0, tint[1]);
  dial(2, "THROW", throwing, 0, tint[2]);
  dial(3, "REPEATS", feedBoost, 0, tint[3]);
}
static void remixPage(void) {
  bold(8, 24, names[kind], cover[kind]);
  right(232, 24, "REMIX / EDIT UNDO", DIM);
  for (int i = 0; i < REMIXES; i++) {
    int x = 6 + (i % 4) * 58, y = 50 + (i / 4) * 48;
    rect(x, y, 54, 42, PINE);
    number(x + 3, y + 3, i + 1, DIM);
    label(x + 3, y + 21, remixNames[i], cover[kind]);
  }
  label(8, 160, notice ? notice : "WHITE KEYS 1-8", GOLD);
  stepStrip(190);
}
static void stackPage(void) {
  const uint8_t *v = stackPatch()->v;
  label(8, 22, "1-8 MUTE/HOLD SOLO", DIM);
  right(232, 22, "9-16 PICK", DIM);
  int at = running && songSub >= 0 ? songSub / STEP % 16 : -1;
  for (int i = 0; i < LAYERS; i++) {
    const Patch *p = &song.stack[i];
    int y = 42 + i * 17, k = p->v[P_KIND], quietNow = soloMask ? !(soloMask >> i & 1) : p->v[P_MUTE];
    number(4, y, i + 1, i == slot ? PAPER : DIM);
    if (!p->v[P_USED]) {
      frame(18, y, 66, 16, PINE);
      continue;
    }
    int c = quietNow ? PINE : cover[k];
    rect(18, y, 66, 16, c);
    label(22, y, names[k], quietNow ? DIM : INK);
    if (i == slot || i == picked)
      frame(17, y - 1, 68, 17, PAPER);
    int bar = running && songSub >= 0 ? songSub / STEP % steps(p->v[P_BARS]) / 16 : 0;
    unsigned mask = 0;
    for (unsigned n = 0; n < song.count; n++)
      if (velOf(song.note[n]) && layerOf(song.note[n]) == i && atOf(song.note[n]) / 16 == bar)
        mask |= 1u << (atOf(song.note[n]) & 15);
    for (int s = 0; s < 16; s++)
      rect(90 + s * 9, y + 3, 7, 10, s == at ? WHITE : mask >> s & 1 ? (quietNow ? MOSS : c) : PINE);
  }
  if (notice)
    label(8, 181, notice, GOLD);
  else
    label(label(8, 181, "REC ADDS ANOTHER ", DIM), 181, names[kind], cover[kind]);
  static const char *const n[] = {"LEVEL", "PAN", "ROOM", "DUCK"};
  for (int i = 0; i < 4; i++) {
    int x = v[P_MIX + i];
    dial(i, n[i], i == MIX_PAN ? magnitude(x - 64) : x, i == MIX_PAN && x == 64 ? "CENTRE" : 0, tint[i]);
  }
}
// PRESETS uses the same order as the encoder, including repeated instruments.
static void poster(void) {
  static int last = -1, dir;
  int list[KINDS + LAYERS][2], at;
  int n = layerList(list, &at);
  if (last != at)
    dir = last > at ? 1 : -1;
  last = at;
  screen_folds(dir);
  // Open the new print from a narrow blade, biased toward the incoming side.
  int age = clamp(POSTER_MS - (int)(posterUntil - timeNow), 0, 280);
  int fold = (280 - age) * (280 - age) / 1600;
  int slide = dir * fold * 3 / 4;
  int left = 49 + fold - slide, edge = 191 - fold - slide;
  int navy = RGB(6, 23, 36), accent = cover[kind];
  clear(navy);
  // Share HOME's picture window. The dividers move, not the resting artwork.
  view.y = HOME_TOP;
  view.half = 0;
  // Let the middle print cover the inner edges of its neighbours.
  for (int side = -1; side <= 1; side += 2) {
    int i = at + side;
    if (i < 0 || i >= n)
      continue;
    int bus = list[i][1];
    view.left = side < 0 ? 0 : edge - 23;
    view.right = side < 0 ? left + 24 : 240;
    view.x = (side < 0 ? left - 26 : edge + 26) - 120;
    scene(list[i][0], bus < 0 ? HAND : bus);
  }
  view.left = at ? left : -24;
  view.right = at + 1 < n ? edge : 264;
  view.x = (at && at + 1 < n) ? -slide : 0;
  view.slant = 1;
  scene(kind, busNow());
  view.slant = 0;
  for (int y = 0; y < 150; y++) {
    int dx = (75 - y) * 3 / 10;
    for (int i = 0; i < 2; i++) {
      if (i ? at + 1 == n : !at)
        continue;
      int x = (i ? edge : left) + dx;
      rect(x - 3, HOME_TOP + y, 6, 1, navy);
      rect(x - 1, HOME_TOP + y, 2, 1, PAPER);
      int r = 8 - magnitude(y - (i ? 150 - age * 3 / 4 : age * 3 / 4));
      if (r > 0)
        rect(x - r, HOME_TOP + y, 2 * r, 1, PAPER);
    }
  }
  if (slot >= 0)
    number(bold(8, 2, "LAYER ", PAPER), 2, slot + 1, PAPER);
  else
    bold(8, 2, "REC TO ADD", PAPER);
  right(233, 2, flavours[kind][patch()->v[P_FLAV]], accent);
  int base = HOME_TOP + 150;
  rect(0, base, 240, 2, accent);
  int w = text_width(names[kind], FONT_BIG) + 27;
  for (int y = 0; y < 43; y++) rect(0, base + y, w - y / 4, 1, accent);
  for (int i = 0; i < 2; i++) text(7 + i, base + 5, names[kind], navy, FONT_BIG);
  right(233, base + 14, tags[kind], PAPER);
  for (int i = 0; i < n; i++) {
    int x = i * 240 / n, end = (i + 1) * 240 / n;
    for (int y = i == at ? 221 : 228; y < 240; y++) {
      int dx = (235 - y) / 3;
      int start = i ? x + dx : 0, stop = i == n - 1 ? 240 : end + dx - 2;
      rect(start, y, stop - start, 1, cover[list[i][0]]);
    }
  }
}
static void lamps(void) {
  static const int8_t of[PAGES] = {BTN_HOME, BTN_FX,  BTN_ENV, BTN_LFO, BTN_ARP, BTN_SEQ,
                                   BTN_SEL,  BTN_GLO, BTN_GLO, BTN_GLO, BTN_GLO, BTN_GLO};
  static const uint8_t all[] = {BTN_HOME, BTN_FX, BTN_ENV, BTN_LFO, BTN_ARP, BTN_SEQ, BTN_SEL, BTN_GLO};
  for (unsigned i = 0; i < sizeof all; i++)
    led_button(all[i], of[page] == all[i] || (all[i] == BTN_ARP && holdByte));
  // GLO stays lit in a duo, and blinks while looking for one.
  if (linked || seeking)
    led_button(BTN_GLO, linked || timeNow / 300 % 2);
  led_button(BTN_PLAY, running);
  led_button(BTN_REC, recording && (songSub >= 0 || (songSub + BAR) / BEAT % 2 == 0));
  led_button(BTN_EDIT, undoLayer() >= 0 || (slot < 0 && (handUndo >> kind & 1)));
  unsigned down = keys(), mask = page == SEQ && !overlay ? barMask(editBar, 0) : 0;
  int now =
      running && songSub >= 0 && songSub / STEP % loopSteps() / 16 == editBar ? songSub / STEP & 15 : -1;
  for (int k = 0; k < KEY_COUNT; k++) {
    int w = whiteOf(k), lit = !drum(kind) && scaleLight(k);
    if (page == SEQ)
      lit = w >= 0 && ((mask >> w & 1) ^ (w == now));
    if (overlay == PERFORM)
      lit = w >= 0;
    if (overlay == REMIX)
      lit = w >= 0 && w < REMIXES;
    if (overlay == STACK)
      lit = w >= 0 && song.stack[w & 7].v[P_USED] && (w < 8 ? !song.stack[w].v[P_MUTE] : w - 8 == slot);
    led_key(k, lit ^ (int)(down >> k & 1) || sent[k].on);
  }
}
static void draw(void) {
  lamps();
  if (notice && (int)(noticeEnd - timeNow) <= 0)
    notice = 0;
  if (introducing) {
    sunrise(timeNow - introStart);
    right(234, 222, APP_VER, PAPER);
    return;
  }
  if (posterUntil && (int)(posterUntil - timeNow) > 0 && !overlay) {
    poster();
    return;
  }
  posterUntil = 0;
  if (page == HOME && !showOverlay()) {
    homeScene();
    if (bare)
      barePage();
    else
      homePage();
  } else {
    clear(INK);
    header();
    if (showOverlay()) {
      if (overlay == PERFORM)
        padsPage();
      else if (overlay == STACK)
        stackPage();
      else
        remixPage();
    } else if (page == SEQ)
      stepsPage();
    else if (page == DUO)
      duoPage();
    else if (page == METER)
      meterPage();
    else
      settingsPage();
  }
  if (running && songSub < 0) {
    rect(0, 60, 240, 84, INK);
    for (int i = 0; i < 4; i++) {
      int on = i == (songSub + BAR) / BEAT;
      rect(8 + i * 58, 66, 50, 70, on ? cover[kind] : PINE);
      text(25 + i * 58, 84, (const char *const[]){"1", "2", "3", "4"}[i], on ? INK : PAPER, FONT_BIG);
    }
  }
}
