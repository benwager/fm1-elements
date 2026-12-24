# Changes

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
