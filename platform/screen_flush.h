// SPDX-License-Identifier: GPL-3.0-only
/* Keep polling keys and BLE between LCD transfers, even during animation.
 * Normal pages use rows. The accordion moves sideways, so send complete
 * vertical slices in the direction of travel to keep each spine together. */
enum { STRIP = 8, STRIPS = SCREEN_H / STRIP };
enum { BAND = 4, BANDS = SCREEN_W / BAND };
static uint32_t displayed[BANDS], valid_strips, dirty_strips;
static uint16_t band_pixels[BAND * SCREEN_H] POOL;
static int fold_request, fold_step, remaining, columns_valid;

void screen_folds(int direction) { fold_request=direction; }

static void flush_column(void) {
  int index=fold_step<0 ? remaining-1 : BANDS-remaining;
  int x=index*BAND;
  // SPI still reads this scratch space until the previous transfer ends.
  lcd_sync();
  uint32_t hash=2166136261u;
  for(int y=0;y<SCREEN_H;y++) {
    for(int k=0;k<BAND;k++) {
      uint16_t v=fb[y*SCREEN_W+x+k];
      band_pixels[y*BAND+k]=v;
      hash=(hash^v)*16777619u;
    }
  }
  if(!columns_valid || hash!=displayed[index]) {
    lcd_blit(x,0,BAND,SCREEN_H,band_pixels);
    displayed[index]=hash;
  }
  if(!--remaining) columns_valid=1;
}
int screen_ready(void) {
  // A new draw starts with clear(). Keep the whole frame immutable while
  // any rows are queued, including the final asynchronous SPI transfer.
  if (remaining || dirty_strips || fb_y0 < fb_y1) return 0;
  lcd_sync();
  return 1;
}
static void screen_flush(void) {
  if(fold_request && fb_y0<fb_y1) {
    valid_strips=0;
    remaining=BANDS;
    fold_step=fold_request;
    fold_request=0;
    fb_y0=SCREEN_H;
    fb_y1=0;
  }
  if(remaining) { flush_column(); return; }
  if (fb_y0 < fb_y1) {
    columns_valid=0;
    for (int i = fb_y0 / STRIP; i * STRIP < fb_y1; i++) dirty_strips |= 1u << i;
    fb_y0 = SCREEN_H;
    fb_y1 = 0;
  }
  if (!dirty_strips) return;
  unsigned i=0;
  while (!(dirty_strips & (1u << i))) i++;
  unsigned bit=1u << i;
  dirty_strips &= ~bit;
  const uint16_t *pixels = fb + i * STRIP * SCREEN_W;
  uint32_t hash = 2166136261u;
  for (int k = 0; k < STRIP * SCREEN_W; k++) hash = (hash ^ pixels[k]) * 16777619u;
  if (!(valid_strips & bit) || displayed[i] != hash) {
    lcd_blit(0, i * STRIP, SCREEN_W, STRIP, pixels);
    displayed[i] = hash;
    valid_strips |= bit;
  }
}
