# Releasing Elements

The USB identity is the prefix in [firmware.json](../firmware.json), `FM-1_972`, followed by the version as two digits each of major, minor and patch: 1.0.2 reports `FM-1_972010002`. No other firmware on The Firmware Hub used the prefix when it was chosen; check its [identity table](https://thefirmwarehub.com/kb/) before changing it. 1.0.1 reported `FM-1_970`, which zp12 also uses. Identities longer than `FM-1_9NN` do not get the Hub's resume of an interrupted update: an interrupted install finishes through the USB rescue.

## Prepare the files

1. Update the version, release notes and package references. Run `./fm1 test` from a clean checkout. The check workflow builds and tests every push and pull request.
2. Push a tag `vVERSION`. The release workflow (`.github/workflows/release.yml`) runs The Firmware Hub's shared build, `zvenson/fm1-build@v1`: it builds the package on GitHub, signs a build attestation and publishes the package and `SHA256SUMS` as the tag's release. Never attach or replace the `.fwsc` by hand, or the signature no longer matches. Check it with `gh attestation verify elements-VERSION.fwsc --repo benwager/fm1-elements --signer-workflow zvenson/fm1-build/.github/workflows/build.yml`.
3. Verify the tag matches the manifest. Test the package the release workflow published, and record its SHA-256 from the release's `SHA256SUMS`.
4. GitHub attaches the tag's source archives to the release. LICENSE, LICENSING.md, the Apache license and the Terminus notice are in them.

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
