// SPDX-License-Identifier: GPL-3.0-only
#include "fm1.h"
#include "core.h"
#include "patch.h"
#include "factory.h"
#include "moves.h"
#include "budget.h"
#include "voices.h"
#include "sequence.h"
#include "mix.h"
#include "play.h"
#include "ui.h"
#include "duo.h"
#include "draw.h"
void setup(void) {
  for (int i = 0; i < 2049; i++) waveTable[i] = sine((unsigned)i << 21);
  startSong();
  fault = bt_enable(BT_MIDI) != 0;
}
void loop(void) {
  static unsigned painted;
  timeNow = millis();
  radio();
  controls();
  keyboard();
  meterOn = page == METER;
  if (!meterOn)
    meterHold = 0;
  // Keys wait while a picture is painted, so it never takes more than a third of the time.
  unsigned gap = lightMix ? 85 : 50, rest = (unsigned)drawTime * 3 / 16;
  if (timeNow - painted >= (rest > gap ? rest : gap) && screen_ready()) {
    painted = timeNow;
    draw();
    if (!meterOn)
      drawTime += ((int)(millis() - timeNow) * 16 - drawTime) / 4;
  }
}
