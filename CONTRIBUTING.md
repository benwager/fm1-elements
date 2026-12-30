# Contributing to Elements

A good first change starts with a loop someone can reproduce. For a bug, include the version, hardware or browser, selected instrument and flavour, the exact controls you used, and what happened. For a sound change, record the same phrase before and after. Include the peak DSP reading on an FM-1 if you have one.

## Development loop

Install Docker with Linux containers. The launcher uses the amd64 Foma toolchain. Apple Silicon runs it through emulation. Use `fm1.cmd` on Windows.

```sh
./fm1 dev       # serve the emulator at http://localhost:8000
./fm1 fmt       # format handwritten instrument and test sources
./fm1 test      # rebuild firmware and emulator, then run all checks
```

Use `PORT=8080 ./fm1 dev` if the default port is busy. To reproduce the CI toolchain, set `FOMA_IMAGE` to the image digest in [check.yml](.github/workflows/check.yml). Run `./fm1 image` with the default image name to build locally. The JieLi compiler is a separate vendor tool, downloaded during image construction.

## Where to start

[main.c](src/main.c) includes the instrument headers in dependency order. They form one translation unit with shared static state. Follow the existing order when adding a helper. The platform calls `setup` once, polls `loop` for controls and the display, and invokes `audio` independently.

| Change | Files under `src/` | Check |
| --- | --- | --- |
| A knob, page or shortcut | `ui.h`, `draw.h`, `play.h` | `tests/layers.c` and the emulator |
| Instrument artwork | `light.h`, `intro.h`, `scenes.h`, `draw.h` | HOME, full screen and menu transitions |
| A sound or flavour | `factory.h`, `cast.h`, `patch.h`, `voices.h`, `wavetable.h`, `moves.h` | Compare the same notes at different pitches and velocities |
| Drums | `thunder.h`, `rain.h` | `tests/thunder.c` and first beat after count-in |
| Clock, step editor or saves | `core.h`, `sequence.h`, `play.h` | Record, undo, stop, save and reload |
| Effects, mixing or adaptive quality | `mix.h`, `performance.h`, `budget.h` | `tests/freeze.c`, `meter.c`, `quality.c`, `load.c` |
| Wireless DUO | `duo.h` and `platform/bt.c` | `tests/pair.py`, `radio.py`, `duo.cjs` |
| USB recording | `platform/src/usb.c`, `platform/src/usb_capture.h` | `tests/usb_capture.c` and a host recording |

The hardware API lives in [platform/fm1.h](platform/fm1.h). The browser substitutes [platform/web.c](platform/web.c). Native tests use [tests/rig.h](tests/rig.h) to drive the same instrument code with simulated controls.

## Keep playback reliable

- At 44.1 kHz, 256 frames give the audio callback about 5.8 ms. Keep drawing, allocation, waiting and flash writes out of it. Use integer arithmetic, check divisors and avoid 64-bit division.
- Keep the main loop responsive for USB, radio and the watchdog. Check `screen_ready()` before painting. Keep hardware register access in `platform/hal/`.
- Watch the build's code, RAM and pool reports. The first release has very little spare memory. Test eight backing layers with live chords and effects. Tap GLO four times from HOME to inspect [DSP load](docs/player-guide.md#dsp-meter).
- Preserve saved numeric IDs and packed field order. Test migrations against old saves. Changes to on-air messages need compatibility tests and a protocol version decision.

## Generated files

The normal build uses committed tables. Edit the generator, then commit its output in the same change. These are the versions used to reproduce the current tables.

```sh
python3 -m venv .venv
.venv/bin/python -m pip install numpy==2.4.6 Pillow==13.0.0
.venv/bin/python tools/voices.py   # src/voice_data.h
.venv/bin/python tools/rift.py     # src/rift_data.h
.venv/bin/python tools/scenes.py   # src/plates.h
```

## Before opening a pull request

Run `./fm1 test`. For quicker iterations after a build, use `sh tests/check.sh` with Clang, Python 3 and Node 18+ on macOS or Linux. Run an individual case with `build/tests/$(uname -s)/layers steps`. The radio simulations cover loss and reconnection. Actual timing, USB enumeration and radio range still need hardware.

Keep changes focused. Include screenshots for UI changes, list the tests you ran and flag anything you could not check. Contributions are under [GPL-3.0-only](LICENSE). Include origins and redistribution terms for any additional material.
