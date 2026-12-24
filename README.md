![Elements custom firmware for the M-VAVE FM-1, with four illustrated instrument scenes](docs/banner.jpg)

# Elements for the M-VAVE FM-1

Jam wirelessly in DUO on two FM-1s. Stack dirty sub-bass dub wubs, ambient pads and lush piano chords across 8 recorded layers and 12 instruments, each with its own effects, then punch in effects across the whole track. Record it all over USB.

**Record a beat, layer a bass line and keep playing while you edit.** Elements turns the FM-1 into a live looper with 12 instruments, eight recorded layers and a keyboard you can still play over the mix. A second FM-1 can join the same loop wirelessly.

[**Play in your browser**](https://benwager.github.io/fm1-elements/) · [**Download Elements 1.0.3**](https://github.com/benwager/fm1-elements/releases/download/v1.0.3/elements-1.0.3.fwsc) · [Quick start](docs/quick-start.md) · [Player guide](docs/player-guide.md) · [Cheat sheet](docs/cheatsheet.pdf) · [Contributing](CONTRIBUTING.md) · [Release notes](CHANGELOG.md)

| THUNDER · drums | EARTH · sub bass | AIR · pads | SPACE · arps |
|:---:|:---:|:---:|:---:|
| ![Lightning over the THUNDER scene](docs/THUNDER-home.png) | ![EARTH bass controls](docs/EARTH-home.png) | ![Hot air balloons on AIR](docs/AIR-home.png) | ![SPACE arpeggiator scene](docs/SPACE-home.png) |

Each instrument has its own animated scene. Hit a drum to flash the sky or hold a pad to lift the balloons. Tap **HOME** again to hide the controls. Turn a knob to see its value without leaving the picture.

## New in 1.0.3

- **Play it from other gear.** Send notes to the TRS MIDI IN jack or over USB, on one channel or all of them. Follow MIDI clock, or lead other gear with it over USB.
- **Lock a sound to a step.** Give any step its own knob and effect settings.
- **Record the effect pads.** Hold **FX**, tap **REC** and play them into the loop.
- **More bass, more flavours.** PHASE and PUNCH for EARTH and FIRE, and nine new sounds from TALKBOX to MUSIC BOX.

See the [release notes](CHANGELOG.md). Update both FM-1s before you play in DUO.

## Make a loop

1. Turn **PRESETS** to THUNDER. Tap **GLO** to set tempo, key, scale and the length of your next recording. Each layer can loop for 4, 8, 16, 32 or 64 beats.
2. Press **REC**, count four clicks and play. Press **REC** again to finish. The beat keeps running.
3. Switch to EARTH and play a bass line. Try **WUB** and **SLIDE**, then record a take. Add AIR for chords or SPACE for an arpeggio. Turn **ALGORITHM** to change the sound of just that instrument.
4. Tap **SEQ** to edit one bar on the 16 white keys. Hold a step and turn a knob to change it. **OCT− / OCT+** moves between bars. **EDIT** undoes the last change on that layer.
5. Hold **SEL** to mix layers or hold **FX** and play the white keys to perform effects. Stop playback, release the keys and press **SAVE** to keep the loop.

| Edit steps | Mix layers | Shape arps | Play effects |
|:---:|:---:|:---:|:---:|
| ![Step sequencer](docs/Steps.png) | ![Layer mixer](docs/Layers.png) | ![Arpeggiator](docs/Arp.png) | ![Live effect pads](docs/Live-FX.png) |

## Play together

Save both loops first. Start the loop you want to share. On the **other** FM-1, hold **GLO** to join. Both players can record, edit and perform. Each device renders the full mix locally, so you can listen on two sets of headphones or connect one unit to a speaker.

Hold **GLO** again to leave. The visitor's previous loop comes back from memory. In DUO, **SAVE** writes to the host. See the [DUO guide](docs/player-guide.md#play-together) for shared settings and link behaviour.

## Play from a sequencer

Connect a sequencer or keyboard to the **MIDI IN** jack or over USB. Its notes play the selected layer, and you can record them. Tap **GLO** three times from HOME for SETUP, then turn **ALGORITHM** to choose the channel. On the same page, **SYNC** follows an incoming MIDI clock (AUTO), ignores it (OFF) or sends one over USB (SEND). The jack is an input only. See [playing from other gear](docs/player-guide.md#play-from-a-sequencer-or-keyboard).

## Record the mix

Connect a USB data cable and select the FM-1 as a **44.1 kHz stereo input** on a phone or computer. Start recording in your app. USB carries one stereo mix. For a silent input, tap **GLO** three times from HOME and check the USB status. See [phone recording](docs/player-guide.md#usb-recording-on-a-phone) and [Ableton Live](docs/player-guide.md#record-into-ableton).

## Try it or install it

**Back up your work first.** Elements stores one loop. Saving replaces what was there. Other firmware and older development builds can use incompatible storage formats. Reinstalling firmware does not restore overwritten songs.

Open the [online emulator](https://benwager.github.io/fm1-elements/) and click **Switch on**. Click the keys to play, or open the page in two windows and hold **GLO** in one to try DUO. You can play without installing anything.

To run a local copy, start Docker and open a terminal in this repository.

```sh
./fm1 dev
```

Open [localhost:8000](http://localhost:8000) and start the emulator. On Windows use `fm1.cmd dev`.

For hardware, use **only the M-VAVE FM-1**. Open **Install** in Chrome or Edge with a USB data cable connected. Close MIDI apps, choose the matching Elements package and keep power connected throughout the update. The **Rescue** tab covers recovery and returning to stock firmware.

The [hardware checks](docs/release.md) list what was tried on a real FM-1 for each version. The [GitHub release](https://github.com/benwager/fm1-elements/releases/tag/v1.0.3) is built and signed on GitHub from this source by The Firmware Hub's shared build, and includes the firmware, checksums and source archives.

## Build and contribute

```sh
./fm1 build    # build/elements-1.0.3.fwsc and build/web/
./fm1 test     # rebuild both targets and run the tests
```

Start with the [code map and test guide](CONTRIBUTING.md). Bug reports with a short sequence of button presses, a recording or a photo of the DSP meter are especially useful.

## License and credits

Elements is free software under [GPL-3.0-only](LICENSE). Built on [Foma](https://github.com/konsumer/foma) and the [Felucca](https://github.com/hugelton/Felucca) platform. See [credits and third-party licenses](LICENSING.md). This independent project is unaffiliated with M-VAVE.
