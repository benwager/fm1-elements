// SPDX-License-Identifier: GPL-3.0-only
// A bench version of the hardware: time, buttons, keys and knobs.
#define FOMA_BLUETOOTH 1
#define FOMA_MVAVE 1
#include "../src/main.c"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
uint16_t *screenPixels(void);
static unsigned nowUs, keysNow, keyTaps, buttonsNow, buttonTaps;
static int knobs[ENC_COUNT], saved, peak;
static uint8_t store[SETTINGS_MAX];
static int32_t heard[512];
uint32_t micros(void) { return nowUs; }
uint32_t millis(void) { return nowUs / 1000; }
uint32_t keys(void) { return keysNow; }
int key_pressed(int i) { return keyTaps >> i & 1; }
int button_held(int i) { return buttonsNow >> i & 1; }
int button_pressed(int i) { return buttonTaps >> i & 1; }
static int cellRaw = 600, onUsb;
int battery_raw(void) { return cellRaw; }
int usb_power(void) { return onUsb; }
int encoder(int i) {
  int n = knobs[i];
  knobs[i] = 0;
  return n;
}
void led_key(int k, int on) {
  (void)k;
  (void)on;
}
void led_button(int b, int on) {
  (void)b;
  (void)on;
}
int settings_load(void *x, unsigned n) {
  if (saved != (int)n)
    return -1;
  memcpy(x, store, n);
  return 0;
}
int settings_save(const void *x, unsigned n) {
  memcpy(store, x, n);
  saved = n;
  return 0;
}
static int bleState = BLE_IDLE, bleRole, bleFound;
static uint32_t inbox[64], outbox[64];
static int inIn, inOut, outIn, mostOut, inFrom = MIDI_BLE;
int bt_enable(int f) {
  (void)f;
  return 0;
}
void bt_status(bt_status_t *s) {
  *s = (bt_status_t){.ready = 1, .ble_role = bleRole, .ble_state = bleState, .ble_count = bleFound};
}
int ble_central(int on) {
  bleRole = on;
  bleState = BLE_ADVERTISING;
  return 0;
}
int ble_scan(void) {
  bleState = BLE_SCANNING;
  return 0;
}
int ble_device(int i, char *n, int *r) {
  *r = -40;
  if (i >= bleFound)
    return -1;
  strcpy(n, "FIRMPAIR 0001");
  return 0;
}
int ble_connect(int i) {
  (void)i;
  bleState = BLE_CONNECTING;
  return 0;
}
int ble_disconnect(void) {
  bleState = BLE_ADVERTISING;
  return 0;
}
int midi_read(uint8_t *s, uint8_t *a, uint8_t *b) {
  if (inOut == inIn)
    return 0;
  uint32_t m = inbox[inOut++ & 63];
  *s = m;
  *a = m >> 8;
  *b = m >> 16;
  return inFrom;
}
void midi_send(uint8_t s, uint8_t a, uint8_t b) {
  assert(a < 128 && b < 128);
  assert(outIn < 64);  // the radio's own queue is no longer
  outbox[outIn++] = s | (unsigned)a << 8 | (unsigned)b << 16;
  if (outIn > mostOut)
    mostOut = outIn;
}
// A computer's MIDI clock: set hostBpm100 to send ticks, hostSays for a start (CLOCK_START) or stop.
static clock_event_t clockIn[CLOCK_EVENTS];
static int clockN, clockFrom, hostBpm100, hostSays, hostTicks;
static unsigned long long hostNext;  // the next tick's frame, Q16
static unsigned long long hostFrames;
void clock_follow(int f) { clockFrom = f; }
int clock_events(const clock_event_t **e) {
  *e = clockIn;
  return clockN;
}
uint32_t clock_bpm(void) { return clockFrom ? (hostTicks > 1 ? (uint32_t)hostBpm100 : 0) : 12000; }
static void hostClock(void) {
  clockN = 0;
  if (!clockFrom) {
    hostSays = 0;
    return;
  }
  if (hostSays) {
    clockIn[clockN++] = (clock_event_t){0, (uint8_t)hostSays};
    if (hostSays == CLOCK_START)
      hostNext = (hostFrames + 40) << 16;
    if (hostSays == CLOCK_STOP)
      hostBpm100 = 0;
    hostSays = 0;
  }
  if (!hostBpm100) {
    hostTicks = 0;
    hostNext = 0;
    hostFrames += 256;
    return;
  }
  unsigned long long len = (110250ull * 100 << 16) / (unsigned)hostBpm100;
  if (!hostNext)
    hostNext = hostFrames << 16;
  while ((hostNext >> 16) < hostFrames + 256) {
    clockIn[clockN++] = (clock_event_t){(uint16_t)((hostNext >> 16) - hostFrames), CLOCK_TICK};
    hostTicks++;
    hostNext += len;
  }
  hostFrames += 256;
}
static void block(void) {
  loop();
  keyTaps = buttonTaps = 0;
  hostClock();
  memset(heard, 0, sizeof heard);
  audio(heard, 256);
  for (int i = 0; i < 512; i++) {
    assert(abs(heard[i]) <= 30000);
    if (abs(heard[i]) > peak)
      peak = abs(heard[i]);
  }
  nowUs += 5805;
}
static void pass(int ms) {
  for (int t = 0; t < ms * 1000; t += 5805) block();
}
static void down(unsigned mask) {
  keyTaps |= mask & ~keysNow;
  keysNow = mask;
  block();
}
static void strikeKey(int k, int ms) {
  down(1u << k);
  pass(ms);
  down(0);
}
static void down2(int b) {
  buttonTaps |= 1u << b;
  buttonsNow |= 1u << b;
  block();
}
static void up2(void) {
  buttonsNow = 0;
  block();
  block();
}
static void tapNow(int b) {
  unsigned was = buttonsNow;
  down2(b);
  buttonsNow = was;
  block();
}
static void tap(int b) {
  tapNow(b);
  block();
}
static void holdFor(int b, int ms) {
  down2(b);
  pass(ms);
  up2();
}
static void turn(int e, int n) {
  knobs[e] = n;
  block();
}
