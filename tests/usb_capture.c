// SPDX-License-Identifier: GPL-3.0-only
// Build the actual USB driver against a polled, indexed endpoint register model.
#include <stdint.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define FM1_USB_TEST 1
#define FOMA_USB_CAPTURE 1
#define FOMA_USB_AUDIO 0
#include "../platform/fm1.h"
#undef POOL
#define POOL
#define RING_PUBLISH() ((void)0)
static unsigned idx, regs[5][32], data, bytes, packets, midi, reply;
static void fm1_usb_sie_wr_start(unsigned r, unsigned v) {
  if (r == 14)
    idx = v;
  else
    regs[r < 14 ? 0 : idx][r] = v;
}
static void fm1_usb_sie_rd_start(unsigned r) {
  data = regs[r < 14 ? 0 : idx][r];
  if (r >= 2 && r <= 6)
    regs[0][r] = 0;
}
static void fm1_usb_ep4_send(void *p, unsigned n) {
  assert(p && idx == 4 && !(regs[4][17] & 1) && (n == 176 || n == 180));
  bytes = n;
  packets++;
}
static void fm1_usb_ep0_send(void *p, unsigned n) {
  if (n)
    reply = *(uint8_t *)p;
}
#define fm1_usb_ep_send(ep, p, n) (midi += (n))
#define fm1_usb_sie_on() 1
#define fm1_usb_sie_done() 1
#define fm1_usb_sie_data() data
#define fm1_usb_sof_take() 1
#define fm1_usb_ep_enable(m) ((void)0)
#define fm1_usb_ep0_buf(p) ((void)0)
#define fm1_usb_ep4_txbuf(p) ((void)0)
#define fm1_usb_ep_txbuf(ep, p) ((void)0)
#define fm1_usb_ep_rxbuf(ep, p) ((void)0)
#define fm1_usb_rx_sync() ((void)0)
#define fm1_usb_reset() ((void)0)
#define fm1_usb_off() ((void)0)
#define fm1_usb_attach(p) ((void)0)
#define fm1_delay_ms(n) ((void)0)
#include "../platform/src/usb.c"

static void control(unsigned type, unsigned req, unsigned val, unsigned iface) {
  uint8_t setup[] = {type, req, val, 0, iface, 0, type == 0x81, 0};
  memcpy(ep0buf, setup, sizeof setup);
  regs[0][S_CSR0] = 1;
  ep0_service();
  assert(regs[0][S_CSR0] != 0x60);
  if (usb.e0_tx) {
    regs[0][S_CSR0] = 0;
    ep0_service();
  }
}

static void stream(unsigned rate) {
  control(1, 11, 1, 2);
  control(0x81, 10, 0, 2);
  assert(usb_capture_active());
  assert(reply == 1 && regs[4][S_TXCSR2] == 0x40);
  unsigned written = 0, read = 0, phase = 0;
  for (unsigned ms = 0; ms < 120000; ms++) {
    phase += rate;
    if (phase >= 256000) {
      phase -= 256000;
      int32_t pcm[512];
      for (int i = 0; i < 256; i++) {
        pcm[i * 2] = (int16_t)written++;
        pcm[i * 2 + 1] = -1 - pcm[i * 2];
      }
      usb_capture_write(pcm, 256);
    }
    regs[0][S_FRAME1] = ms & 255;
    regs[4][S_TXCSR1] = 0;
    if (ms == 88)
      midi_out_event(0x403c9009);
    unsigned prev = packets;
    usb_poll();
    capture_service();  // second poll, still busy
    assert(packets == prev + 1);
    for (unsigned k = 0; k < bytes / 4; k++) {
      if (!cap.primed)
        assert(!cap_tx[k] && !read);
      else {
        assert((uint16_t)cap_tx[k] == (uint16_t)read);
        assert((cap_tx[k] >> 16) == (uint16_t)~read);
        read++;
      }
    }
    assert(!cap.underruns && !cap.overruns);
  }
  assert(read > 5200000 && written - read < 768 && midi);
  printf("%u Hz: %u frames in sequence, stereo and MIDI passed\n", rate, read);
  control(1, 11, 0, 2);
  control(0x81, 10, 0, 2);
  assert(!reply && cap.w == cap.r && !usb_capture_active());
}
int main(void) {
  assert(DEV_DESC[12] == 0x91 && DEV_DESC[13] == 3);
  assert(sizeof STR2 == STR2[0] && sizeof CFG_DESC == 175 && CFG_DESC[4] == 3);
  int endpoints = 0;
  for (unsigned i = 0; i < sizeof CFG_DESC; i += CFG_DESC[i]) {
    const uint8_t *d = CFG_DESC + i;
    assert(d[0] >= 2 && i + d[0] <= sizeof CFG_DESC);
    if (d[1] == 0x24 && d[2] == 2 && d[0] == 12)
      assert(d[4] == 1 && d[5] == 2 && d[7] == 2 && d[8] == 3);
    if (d[1] == 0x24 && d[2] == 2 && d[0] == 11)
      assert(d[4] == 2 && d[6] == 16 && d[7] == 1 && (d[8] + 256 * d[9] + 65536 * d[10]) == 44100);
    if (d[1] == 5) {
      endpoints++;
      if (d[2] == 0x84)
        assert(d[3] == 5 && (d[4] + 256 * d[5]) == 180 && d[6] == 1);
      else
        assert(d[2] == 1 || d[2] == 0x81);
    }
  }
  assert(endpoints == 3);
  usb_start();
  control(0, 9, 1, 0);
  cap.w = cap.r = UINT32_MAX - 400;
  stream(44118);
  stream(44100);
  stream(44070);
  control(1, 11, 1, 2);
  regs[0][S_INTRUSB] = 1;
  usb_poll();
  assert(usb.suspended && !usb_capture_active());
  regs[0][S_INTRUSB] = 2;
  usb_poll();
  assert(!usb.suspended && cap.alt && !cap.primed && usb_capture_active());
  regs[0][S_INTRUSB] = 4;
  usb_poll();
  assert(!cap.alt && !usb.config && !usb_capture_active());
  control(0, 9, 1, 0);
  control(1, 11, 1, 2);
  control(0, 9, 0, 0);
  assert(!cap.alt && !usb.config && !usb_capture_active());
}
