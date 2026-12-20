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
  if (timeNow - painted >= (lightMix ? 85u : 50u) && screen_ready()) {
    painted = timeNow;
    draw();
  }
}
