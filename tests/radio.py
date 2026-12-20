"""Join two instruments through both real BLE stacks, one packet each way per event."""

import ctypes, pathlib, subprocess, tempfile

with tempfile.TemporaryDirectory() as tmp:

  def unit(id):
    path = pathlib.Path(tmp) / str(id)
    subprocess.run(
      ["cc", "-O2", "-Wno-everything", "-shared", "-fPIC", "-Iplatform", "-Iplatform/hal", "-Iplatform/src", "tests/radio.c", "tests/dsp.c", "-o", str(path)],
      check=True,
    )
    device = ctypes.CDLL(str(path))
    device.boot_radio(id)
    return device

  host, guest = unit(1), unit(2)
  host.compose(5)
  guest.compose(9)
  host.play_()
  buf = ctypes.create_string_buffer(300)
  now = 0

  def alone(ms, held=0):
    global now
    for _ in range(ms // 3):
      now += 3
      host.step_radio(now, 0)
      guest.step_radio(now, held)

  alone(300)
  alone(700, 1)  # the guest holds GLO
  alone(300)
  assert guest.stage(0)
  guest.discover_packet(buf, host.advertising_packet(buf))
  alone(300)
  length = guest.connect_packet(buf)
  assert length and host.accept_packet(buf, length), "the guest calls the host"

  def together(ms):
    global now
    for k in range(ms // 3):
      now += 3
      host.step_radio(now, 0)
      guest.step_radio(now, 0)
      if k % 4 == 0:  # 12 ms between events
        for s, d in ((host, guest), (guest, host)):
          n = s.transmit_packet(buf)
          if n:
            d.listen_packet(buf, n)

  waited = 0
  while not (host.role() and guest.role()):
    together(60)
    waited += 60
    assert waited < 6000, (host.role(), guest.role(), guest.stage(1), host.stage(1))
  assert (host.role(), guest.role()) == (1, 2)
  print(f"GLO to linked through scan, connect, GATT and hello: {waited} ms after the call")
  together(3000)
  assert guest.layers_() == 1 and guest.playing()
  assert all(host.same_as(i) == guest.same_as(i) for i in range(host.blocks_()))
  for a, b in ((host, guest), (guest, host)):
    a.hold_keys(0b10001)
    together(150)
    assert b.their_keys() == 2
    a.hold_keys(0)
    together(150)
    assert b.their_keys() == 0
  guest.play_()
  together(300)
  assert not host.playing() and not guest.playing()
  print("the loop, live keys both ways and transport over the real BLE stack passed")
