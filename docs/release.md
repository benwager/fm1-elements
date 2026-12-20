# Releasing Elements

The first release uses tag `v1.0.1`, package `elements-1.0.1.fwsc` and USB identity `FM-1_970`. The number comes from the prefix in [firmware.json](../firmware.json) plus the last digit of the minor version. Check for conflicts in the [Firmware Hub maker guide](https://thefirmwarehub.com/kb/) before publishing. Patch versions share an identity.

## Prepare the files

1. Update the version, release notes and package references. Run `./fm1 test` from a clean checkout. The workflow builds and tests pull requests and uploads a build artifact. It does not publish releases.
2. Verify the tag matches the manifest. Record a SHA-256 checksum of the exact package you test. Keep that same binary for publication.
3. Use `git archive --format=zip --prefix=elements-1.0.1/ -o build/elements-1.0.1-source.zip v1.0.1` for the corresponding source. Include LICENSE, LICENSING.md, the Apache license and Terminus notice with distribution.

## Hardware checks for 1.0.1

Ben Wager confirmed completion of the following checks on M-VAVE FM-1 hardware. The release package matches the local installer and a clean build of the source.

`elements-1.0.1.fwsc` SHA-256

```
f9450282d12307d2432c1f26f62ad16458f68c3e32de2802b1665fd49992a43b
```

- [x] Install from official V15 and from another custom firmware. Confirm normal boot and controls after cycling power.
- [x] Check USB MIDI, device name and identity. Check that another update can start from Elements without entering rescue manually.
- [x] Follow the Hub's interrupted-update recovery test on a dedicated test device and confirm the loader resumes.
- [x] Record a beat on the first click after count-in, add layers, edit, undo, save, restart and reload.
- [x] Run eight layers with live playing and effects. Check peak load, audio continuity and stereo USB recording.
- [x] Join a running loop with a second FM-1, edit on both, leave, then swap roles. Confirm the visitor's loop returns.
- [x] Record the package hash, devices, results and tester. Update the README's hardware status when complete.

## GitHub and The Firmware Hub

Publish the source on the default branch of your own repository. Create a GitHub release from the matching tag with one firmware package, matching source, license notices, checksums and release notes. Check the attachments from a signed-out browser.

The Hub reads [fmhub.json](../fmhub.json) and [the card](card.png) from the default branch. Confirm the sound origins before submitting. Start a [new submission](https://thefirmwarehub.com/submit/) with the public repository URL. Add the assigned ownership code as the top-level `verify` field and commit it to the default branch. Never invent a code. Add optional demo and emulator links only once they are public and working.
