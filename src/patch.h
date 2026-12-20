// SPDX-License-Identifier: GPL-3.0-only
// The fields behind each flavour: two oscillators, filter, envelopes, LFO.
enum {
  WA,
  POSA,
  OCTAVE_A,
  BALANCE,
  WB,
  POSB,
  OCTAVE_B,
  FINE,
  MODE_F,
  CUTOFF,
  RESO,
  HEAT,
  ATT,
  DEC,
  SUS,
  REL,
  FATT,
  FDEC,
  FSUS,
  FREL,
  SHAPE_L,
  SPEED_L,
  DEPTH_L,
  DEST_L,
  AMT_F,
  WIDTH_OSC,
  SUB_OSC,
  AMT_SCAN,
  FIELDS_SYNTH
};
typedef struct {
  uint8_t d[FIELDS_SYNTH];
} Design;
