# Changes

## 1.0.4

**New pictures**

- Every instrument's scene is redrawn with light, weather and water that move with the music: reflections, glows, drifting cloud, a lava field under FIRE, an aurora over ICE. The full picture now reaches the bottom of the screen in all twelve.
- Near and far layers slide at their own speeds as the view sways, and clouds drift faster the nearer they are.
- SPACE flies over a cratered moon, and in SEA a humpback breaches once **DEPTH** is up.
- The opening sunrise is redrawn to match.
- The DSP page shows how long a picture takes to paint (**PIC MS**).

**USB recording**

- A recording now carries exactly what the headphones play, limiter included, so drum hits no longer jump out of it. It peaks below −9 dBFS, which suits camera apps.
- Fixed pops in recordings, heard on a phone but never in the headphones. The USB audio now keeps an even pace however busy the synth is; before, a phone could read a few samples too early and record silence.
- SETUP counts any breaks in the USB audio (**GAPS**).

**Updating** — Saved loops, sounds and the DUO link are unchanged from 1.0.3. The USB identity is `FM-1_972010004`.

## 1.0.3

**Play it from other gear**

- Play the selected layer from a sequencer or keyboard, over the TRS MIDI IN jack or USB MIDI, with velocity and note-off. Turn **ALGORITHM** on the SETUP page to receive on one channel (1–16) or all of them (OMNI).
- Follow MIDI clock from the TRS MIDI IN jack as well as USB, or set **SYNC** to **SEND** to lead other gear with clock, start and stop over USB.

**New sounds**

- Added nine flavours: TALKBOX, STEEL GROWL and HOT BRASS on FIRE, STAB and BOING on WIND, NOEL and MUSIC BOX on ICE, DROID and SCRATCH on SIGNAL.
- Added **PHASE** and **PUNCH** on **SEL** for EARTH and FIRE, to choose where the wub opens and drive the bass harder.

**New ways to build a loop**

- Lock sound and FX knobs to a single step in **SEQ**.
- Record the performance pads into a layer: hold **FX** and tap **REC**.

**Fixed**

- Notes that never stopped: a half-step note with **HITS** on 2 or more now fits its hits inside its own length, and a hit no longer sounds after its note has ended, been replaced on a bass or lead layer, or been handed to the arpeggiator.

**Also**

- The opening sunrise shows the version number in the bottom right corner.

**Updating** — Loops saved in 1.0.2 load in 1.0.3. DUO needs 1.0.3 on both FM-1s, because the link changed. Loops that use step locks, recorded pads or the new flavours are not meant for older versions. The USB identity is `FM-1_972010003`.

## 1.0.2

- Elements has its own USB identity, `FM-1_972010002`: the identity now carries the version (major, minor and patch). 1.0.1 reported `FM-1_970`, which another firmware also uses.
- Releases are built, signed and published on GitHub by The Firmware Hub's shared build workflow, so the Hub can show that the package was built from this source.

## 1.0.1

First public version of Elements for the M-VAVE FM-1.

- Play 12 illustrated instruments and record up to eight looping layers with independent lengths.
- Edit a bar on the 16 white keys, remix a pattern, undo a take or use the keys for live effects.
- Shape each instrument with its own controls, envelopes, LFO and arpeggiator.
- Blend in parallel compression on THUNDER with **COMP** and adjust its release with **ALGORITHM**.
- Join another FM-1 wirelessly in DUO. Both players can edit the loop and hear the full mix.
- Record stereo audio over USB at 44.1 kHz and follow MIDI clock.
- Inspect layer and effect costs on the DSP page. Adaptive processing reduces synthesis load during dense passages.

**Storage** — Save stores one loop on the device and replaces the previous one. Back up other firmware's data before installing. Use the same Elements version on both devices for DUO.
