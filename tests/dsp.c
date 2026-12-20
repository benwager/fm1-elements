// SPDX-License-Identifier: GPL-3.0-only
// Compile the actual device framebuffer, fonts and sound helpers for native tests.
#define FOMA_MVAVE 1
#include "fm1.h"
#include <stdio.h>
typedef struct {
  uint8_t h, pad, first, last;
  const uint8_t *adv, *bw;
  const uint16_t *off;
  const uint8_t *data;
} felucca_font_t;
#include "gen/felucca_font.h"
static void fmt_int(char *buf, int v) { snprintf(buf, 12, "%d", v); }
#include "common.c"
uint16_t *screenPixels(void) { return fb; }
