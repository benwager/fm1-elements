// SPDX-License-Identifier: GPL-3.0-only
// Exercise each THUNDER voice alone. PCM=1 writes raw stereo for comparisons
// between revisions. Run without PCM to time the renderer without file I/O.
#include "rig.h"
#include <time.h>

int main(void) {
  setup();
  pass(100);
  fresh(&song.stack[0], THUNDER);
  int pcm = getenv("PCM") != NULL;
  for (int kit = 0; kit < 8; kit++) {
    song.stack[0].v[P_FLAV] = kit;
    clock_t start = clock();
    unsigned checksum = 0;
    for (int j = 0; j < (pcm ? 8 : 40); j++) {
      for (int row = 0; row < 8; row++) {
        memset(drums, 0, sizeof drums);
        hitDrum(0, THUNDER, row, 255, 0);
        assert(drums[0].on);
        for (int i = 0; i < 512 && drums[0].on; i++) {
          busK[0][0] = j % 4 == 0 ? 64 : (i / 32 + j * 11) % 128;
          busK[0][1] = (j * 43) % 128;
          busK[0][2] = j * 15 % 128;
          int out[CHUNK][2] = {0};
          renderDrum(drums, out, CHUNK);
          if (pcm && fwrite(out, 1, sizeof out, stderr) != sizeof out)
            return 1;
          checksum += out[CHUNK - 1][0];
        }
      }
    }
    printf("kit %d  %.2f ms  %08x\n", kit, (clock() - start) * 1000.0 / CLOCKS_PER_SEC, checksum);
  }
}
