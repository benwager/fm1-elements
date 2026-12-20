// SPDX-License-Identifier: GPL-3.0-only
// Run the actual discovery and data path down to the BLE controller boundary.
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define FOMA_BLUETOOTH 1
#define FOMA_MIDI_CLOCK 0
#define FELUCCA_BLE_STUB 1
#define APP_NAME "ELEMENTS"
#define MQ 64u
#define RING_PUBLISH() ((void)0)
#define FM1_TICKS_PER_US 1u
#include "fm1.h"
#undef POOL
#define POOL
static unsigned fm1_ms, mi_w, mi_r, midi_in_q[MQ];
uint32_t micros(void) { return fm1_ms * 1000u; }
static uint32_t fm1_ticks(void) { return micros(); }
static void fm1_ble_irqs_hold(int hold_) { (void)hold_; }
int screen_ready(void) { return 1; }
void screen_folds(int d) { (void)d; }
int battery_raw(void) { return 600; }
int usb_power(void) { return 0; }
#include "bt.c"
#include "../src/main.c"
void midi_send(uint8_t status, uint8_t cc, uint8_t v) {
  bt_midi_out(11u | status << 8 | cc << 16 | (unsigned)v << 24, fm1_ms);
}
int midi_read(uint8_t *s, uint8_t *cc, uint8_t *v) {
  if (mi_w == mi_r)
    return 0;
  unsigned pkt = midi_in_q[mi_r++ % MQ];
  *s = pkt >> 8;
  *cc = pkt >> 16;
  *v = pkt >> 24;
  return pkt & 32 ? MIDI_BLE : MIDI_USB;
}
int settings_load(void *x, unsigned n) {
  (void)x;
  (void)n;
  return -1;
}
int settings_save(const void *x, unsigned n) {
  (void)x;
  (void)n;
  return -1;
}
static int glo, wasGlo;
static unsigned keyMask, keyTap;
int button_pressed(int i) { return glo && !wasGlo && i == BTN_GLO; }
int button_held(int i) { return glo && i == BTN_GLO; }
int encoder(int i) {
  (void)i;
  return 0;
}
int key_pressed(int i) { return keyTap >> i & 1; }
uint32_t keys(void) { return keyMask; }
static void poll(unsigned ms, int held) {  // loop() without the picture
  static int32_t out[256];
  fm1_ms = timeNow = ms;
  wasGlo = glo;
  glo = held;
  bt_loop();
  radio();
  controls();
  keyboard();
  keyTap = 0;
  memset(out, 0, sizeof out);
  audio(out, 128);
}
uint32_t millis(void) { return fm1_ms; }
void led_button(int i, int on) {
  (void)i;
  (void)on;
}
void led_key(int i, int on) {
  (void)i;
  (void)on;
}

// Entry points for two instances joined where the antenna would be.
void boot_radio(int id) {
  setup();
  ble_enable(0);
  bt_addr[0] = id;
  ble_init(bt_addr, 1);
  ble_enable(1);
}
void step_radio(int ms, int held) {
  bt_poll();
  poll(ms, held);
  if (ble_connected())
    ble_host_event();
}
int advertising_packet(uint8_t *buf) {
  memcpy(buf, bll.adv, bll.adv_len);
  return bll.adv_len;
}
void discover_packet(uint8_t *buf, int n) { ble_ll_hw_adv_report(buf, n, 1, 37); }
int connect_packet(uint8_t *buf) {
  if (!ble_ll_initiating())
    return 0;
  memcpy(buf, llc.cind, sizeof llc.cind);
  ble_ll_hw_master_start();
  return sizeof llc.cind;
}
int accept_packet(uint8_t *buf, int n) { return ble_ll_hw_connect_ind(buf, n); }
int transmit_packet(uint8_t *buf) {
  int n = ble_ll_hw_tx(buf);
  if (n)
    ble_ll_hw_tx_acked();
  return n;
}
void listen_packet(uint8_t *buf, int n) { ble_ll_hw_rx(buf, n); }
int role(void) { return linked ? host ? 1 : 2 : 0; }
int stage(int what) { return what ? radioState.ble_state : seeking; }
void hold_keys(unsigned m) {
  keyTap |= m & ~keyMask;
  keyMask = m;
}
int their_keys(void) {
  int n = 0;
  for (int b = 0; b < BUSES; b++)
    for (int i = 0; i < players[b].n; i++) n += players[b].h[i].live == THEIRS;
  return n;
}
void compose(int k) {
  fresh(&song.stack[0], k);
  song.stack[0].v[P_USED] = 1;
  song.stack[0].v[P_K] = k * 5;
  for (int i = 0; i < 16; i++) addNote(packNote(0, i, 7 + i, 2, 3, 1, 0));
  kind = handKind = k;
  slot = 0;
}
int same_as(int b) { return checkOf(b); }
int layers_(void) { return layersUsed(); }
int blocks_(void) { return BLOCKS; }
void play_(void) { transport(); }
int playing(void) { return running; }
