"""Play two instruments together over a slow, late and lossy pretend radio."""

import ctypes, pathlib, random, subprocess, sys, tempfile

NAMES = "linked host running at slot kind recording count friendSlot friendKind friendRec page layers ready gestures most tempo part seeking saved undoable parting friendKeys squeeze".split()
BLE = dict(IDLE=1, ADV=2, SCAN=3, CONNECTING=4, READY=7)
OCT_DOWN, OCT_UP, FX, SEL, ENV, LFO, EDIT, GLO, HOME, SAVE, ARP, SEQ, PLAY, REC = range(14)
SELECT, ALGO, K1, K2, K3, K4, PRESETS = range(7)
tmp = tempfile.TemporaryDirectory()
first = pathlib.Path(tmp.name) / "unit"
subprocess.run(
  [
    "cc",
    "-O2",
    "-Wall",
    "-Wextra",
    "-Wno-unused-function",
    "-fsanitize=undefined",
    "-fsanitize-undefined-trap-on-error",
    "-shared",
    "-fPIC",
    "-Iplatform",
    "tests/pair.c",
    "tests/dsp.c",
    "-o",
    first,
  ],
  check=True,
)
made = 0


class Unit:
  def __init__(self, saved=False):
    global made
    made += 1
    path = first.with_name(f"unit{made}")
    path.write_bytes(first.read_bytes())
    self.c = ctypes.CDLL(str(path))
    self.c.start()

  def __getattr__(self, n):
    return self.c.get(NAMES.index(n)) if n in NAMES else getattr(self.c, n)


class Air:
  """About 350 messages a second each way, up to 25 ms late."""

  def __init__(self, a, b, per=4, loss=0.0, seed=1):
    self.a, self.b, self.per, self.loss, self.up = a, b, per, loss, False
    self.late = {a: [], b: []}
    self.t, self.r = 0, random.Random(seed)

  def run(self, ms):
    for _ in range(int(ms / 11.61)):
      self.t += 1
      self.a.steps_(2)
      self.b.steps_(3 if self.t % 1500 == 0 else 2)  # its crystal runs 330 ppm fast
      self.link()
      for s, d in ((self.a, self.b), (self.b, self.a)):
        while self.late[d] and self.late[d][0][0] <= self.t:
          m = self.late[d].pop(0)[1]
          if self.up:
            assert d.push(m) or self.loss, "the receiver's queue overflowed"
        for _ in range(self.per):
          m = s.pull()
          if not m:
            break
          if self.up and self.r.random() >= self.loss:
            when = max(self.t + self.r.choice((0, 0, 1)), self.late[d][-1][0] if self.late[d] else 0)
            self.late[d].append((when, m))

  def link(self):
    a, b = self.a, self.b
    if self.up:
      if a.airRole() == b.airRole():  # the seeker let go
        self.up = False
        for u in (a, b):
          u.air(BLE["ADV"], 0, 0)
          self.late[u].clear()
      return
    for s, d in ((a, b), (b, a)):
      if s.airState() == BLE["SCAN"]:
        s.air(BLE["SCAN"], -1, int(d.airState() == BLE["ADV"]))
      if s.airState() == BLE["CONNECTING"]:
        s.air(BLE["READY"], 1, 0)
        d.air(BLE["READY"], 0, 0)
        self.up = True
        return
      if s.airState() == BLE["IDLE"]:
        s.air(BLE["ADV"], -1, 0)

  def hold_glo(self, u):
    u.downB(GLO)
    self.run(800)
    u.upB()

  def same(self, why):
    bad = [i for i in range(self.a.blocks()) if self.a.alike(i) != self.b.alike(i)]
    assert not bad, (why, bad)
    assert self.a.valid() and self.b.valid(), why

  def apart(self):
    """How far B is from A, in ms."""
    n = (self.b.at - self.a.at) * 256 + self.b.part - self.a.part
    return n / 256 * 60000 / (60 + self.a.tempo) / 96


def loop(u, kind, keys, bars=1):
  """Record a simple layer alone."""
  u.resetHand(kind, bars)
  u.tapB(REC)
  u.steps_(400)
  for k in keys:
    u.keysTo(1 << k)
    u.steps_(40)
    u.keysTo(0)
    u.steps_(30)
  u.tapB(REC)


def both(**kw):
  a, b = Unit(), Unit()
  return a, b, Air(a, b, **kw)


THUNDER, EARTH, AIR, SPACE, RAIN, FIRE, SUN, SEA, WIND, ICE, MOON, SIGNAL = range(12)


def test_automation():
  a, b, air = both()
  a.resetHand(FIRE, 0)
  a.turnE(ALGO, 9)
  a.tapB(SEL)
  a.turnE(K1, 2)
  a.turnE(ALGO, 31)
  a.tapB(SEQ)
  a.keysTo(1)
  a.turnE(ALGO, 1)
  a.turnE(K2, 4)
  a.keysTo(0)
  a.tapB(PLAY)
  assert a.count == 2
  air.hold_glo(b)
  air.run(3000)
  assert a.linked and b.linked and b.count == 2
  air.same("bass controls and lock on join")
  a.downB(FX)
  a.tapHeld(REC)
  a.keysTo(1 << 16 | 1 << 26)
  air.run(250)
  a.keysTo(0)
  a.upB()
  air.run(1600)
  assert a.count > 2 and a.print_() == b.print_()
  air.same("recorded pads")
  a.downB(FX)
  a.tapHeld(EDIT)
  a.upB()
  air.run(1600)
  assert a.print_() == b.print_() and a.notes(a.slot) == 1
  air.same("pad clear preserves lock")
  print("bass, locks and recorded pads passed")


def test_join():
  a, b, air = both()
  loop(a, THUNDER, (0, 2, 1, 2))
  loop(a, EARTH, (0, 4, 2))
  loop(b, AIR, (5, 7))
  b.tapB(PLAY)
  before, count = b.print_(), b.layers
  assert a.running and a.layers == 2 and count == 1
  air.run(200)
  air.hold_glo(b)
  air.run(3000)
  assert b.linked and a.linked and a.host and not b.host
  assert b.layers == 2 and a.ready and b.ready
  air.same("the guest has the host's loop")
  assert b.running, "the guest falls in"
  air.run(4000)
  assert abs(air.apart()) < 15, air.apart()
  # Live notes, both ways, and their releases.
  b.resetHand(ICE, 1)
  air.run(200)
  b.keysTo(1 | 1 << 4)
  air.run(100)
  assert a.friendKind == ICE and a.friendKeys == 2 and a.live(9) == b.live(8) == 2
  b.keysTo(0)
  air.run(100)
  assert not a.friendKeys and not a.live(9)
  # A knob turned on one side turns on the other, for hands and layers.
  b.turnE(K1, 9)
  a.turnE(K1, 5)
  air.run(300)
  air.same("knobs")
  # Both record at the same time, each a layer of their own.
  a.resetHand(SEA, 1)
  a.tapB(REC)
  b.tapB(REC)
  for k in (3, 6, 8, 10):
    a.keysTo(1 << k)
    b.keysTo(1 << (k + 9))
    air.run(260)
    assert a.friendRec and b.friendRec
    a.keysTo(0)
    b.keysTo(0)
    air.run(160)
  a.tapB(REC)
  b.tapB(REC)
  air.run(1500)
  assert a.layers == b.layers == 4 and a.notes(a.slot) == 4 and b.notes(b.slot) == 4, (a.notes(a.slot), b.notes(b.slot))
  assert a.slot != b.slot and a.friendSlot == b.slot and b.friendSlot == a.slot
  air.same("two takes at once")
  # Undo belongs to whoever played it.
  sa, sb = a.slot, b.slot
  b.tapB(EDIT)
  air.run(800)
  assert a.layers == 3 and a.slot == sa and not a.notes(sb)
  b.tapB(EDIT)
  air.run(800)
  assert a.layers == 4 and a.notes(sb) == 4
  air.same("undo and redo")
  # Transport from either side.
  b.tapB(PLAY)
  air.run(700)
  assert not a.running and not b.running
  a.tapB(PLAY)
  air.run(2500)
  assert a.running and b.running and abs(air.apart()) < 15, air.apart()
  # Pads are for the whole mix, so both hear them.
  b.downB(FX)
  air.run(300)
  b.keysTo(1)
  b.turnE(K1, 4)
  air.run(100)
  assert a.gestures == b.gestures == 1 and a.squeeze == 16
  b.keysTo(0)
  b.upB()
  air.run(100)
  assert not a.gestures and not a.squeeze
  # The guest's SAVE keeps the loop on the host.
  b.tapB(SAVE)
  air.run(300)
  assert not a.saved and b.said(b"STOP AND LET GO TO SAVE")
  a.tapB(PLAY)
  air.run(400)
  b.tapB(SAVE)
  air.run(300)
  assert a.saved and not b.saved and b.said(b"SAVED ON YOUR FRIEND'S")
  # And home again.
  kept = a.print_()
  air.hold_glo(b)
  air.run(600)
  assert not a.linked and not b.linked and not b.running
  assert b.print_() == before and b.layers == count and b.slot >= 0 and b.kind == AIR
  assert a.print_() == kept and a.layers == 4
  print("join, fall in, play, record together, undo, transport, pads, save and leave passed")
  print("  most messages waiting:", a.most, b.most)


def test_host_leaves():
  a, b, air = both()
  loop(a, SUN, (0, 4))
  air.run(100)
  air.hold_glo(b)
  air.run(2500)
  assert a.linked and b.layers == 1
  b.keysTo(5)
  air.run(100)
  assert a.friendKeys == 2
  air.hold_glo(a)
  air.run(800)
  assert not a.linked and not b.linked and not b.layers and not a.friendKeys and a.running
  b.keysTo(0)
  # Pair again, the other way about.
  air.run(500)
  air.hold_glo(a)
  air.run(3000)
  assert b.host and a.linked and not a.host and not a.layers
  # The radio dies: the guest goes home and the host plays on.
  b.tapB(PLAY)
  air.run(500)
  air.up = False
  for u in (a, b):
    u.air(BLE["ADV"], -1, 0)
  air.late[a].clear(), air.late[b].clear()
  a.steps_(50), b.steps_(50)
  assert not a.linked and a.layers == 1 and not b.linked and b.running
  print("host leaves, swap roles and lost link passed")


def test_both_seek():
  a, b, air = both()
  b.steps_(37)  # no two are switched on at the same moment
  a.downB(GLO)
  b.downB(GLO)
  air.run(800)
  a.upB()
  b.upB()
  air.run(6000)
  assert a.linked and b.linked and a.host != b.host
  print("both looking at once passed")


def test_heal():
  a, b, air = both()
  for k, keys in ((THUNDER, (0, 1, 2, 3)), (FIRE, (0, 3)), (MOON, (2, 4))):
    loop(a, k, keys)
  air.hold_glo(b)
  air.run(3000)
  air.same("start")
  b.spoil(0, 0)
  b.spoil(1001, 0x60000400)
  b.spoil(2048, 99)
  air.run(9000)
  air.same("checks mend what was lost")
  # Both fight over one knob of one layer. They must end up agreeing.
  while b.slot != 0:
    b.turnE(PRESETS, -1 if b.kind else 1)
  while a.slot != 0:
    a.turnE(PRESETS, -1)
  for i in range(30):
    a.turnE(K2, 1 if i % 3 else -2)
    b.turnE(K2, -1)
    air.run(23)
  air.run(600)
  air.same("one knob, two hands")
  # One clears the layer the other is recording into.
  b.tapB(REC)
  b.keysTo(1)
  air.run(200)
  a.downB(REC)
  air.run(1200)
  a.upB()
  b.keysTo(0)
  air.run(1200)
  assert b.slot == -1 and not b.recording and a.layers == 2
  air.same("cleared under their hands")
  print("repairs, shared knobs and cleared layers passed")


def test_lossy():
  for seed in range(4):
    a, b, air = both(loss=0.02, seed=seed)
    loop(a, THUNDER, (0, 1, 2, 3))
    loop(a, SIGNAL, (0, 3, 5))
    air.hold_glo(b)
    air.run(4000)
    assert a.linked and b.linked
    r = random.Random(seed)
    for _ in range(120):
      u = r.choice((a, b))
      what = r.random()
      if what < 0.5:
        u.keysTo(1 << r.randrange(27))
        air.run(r.randrange(30, 200))
        u.keysTo(0)
      elif what < 0.7:
        u.turnE(r.choice((K1, K2, K3, K4, ALGO)), r.randrange(-4, 5))
      elif what < 0.8:
        u.tapB(REC)
      elif what < 0.9:
        u.turnE(PRESETS, r.choice((-1, 1)))
      elif what < 0.95:
        u.tapB(EDIT)
      else:
        u.tapB(r.choice((PLAY, SEQ, HOME)))
      air.run(r.randrange(20, 150))
      assert a.linked and b.linked
    for u in (a, b):
      if u.recording:
        u.tapB(REC)
    air.loss = 0
    air.run(9000)
    assert not a.friendKeys and not b.friendKeys
    assert a.running == b.running
    air.same(f"storm {seed}")
  print("two hundred lost messages, no stuck notes, same loop passed")


def test_full():
  a, b, air = both()
  for k in (THUNDER, EARTH, AIR, SPACE, FIRE, SUN, ICE):
    loop(a, k, (0, 2))
  for l in range(7):
    for s in range(32):
      for c in range(3):
        a.put_(l, s, 7 + c * 2)
  air.hold_glo(b)
  t = 0
  while not (b.linked and b.ready):
    air.run(100)
    t += 1
    assert t < 400
  print(f"a full loop of {a.count} notes arrives in {t / 10:.1f} s")
  air.same("a full loop")
  # One place is left. Both want it.
  a.resetHand(WIND, 1), b.resetHand(MOON, 1)
  assert a.slot < 0 and b.slot < 0
  a.tapB(REC)
  b.tapB(REC)
  air.run(6000)
  for u in (a, b):
    if u.recording:
      u.keysTo(1)
      air.run(200)
      u.keysTo(0)
      air.run(200)
      u.tapB(REC)
  air.run(9000)
  assert a.layers == b.layers == 8, (a.layers, b.layers)
  air.same("the last place")
  for _ in range(3):
    a.downB(REC)
    air.run(3000)
    a.upB()
    air.run(500)
    assert not a.layers and not b.layers
    a.tapB(EDIT)
    air.run(9000)
    air.same("everything cleared and back")
  print("full loop, last place and clear all passed")


for name, f in list(globals().items()):
  if name.startswith("test_") and (len(sys.argv) < 2 or sys.argv[1] in name):
    f()
