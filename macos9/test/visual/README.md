# Mac OS 9 reference screenshots

These are screenshots of **PlatinumFixture running in a real Mac OS 9 guest**,
captured through QMP `screendump` by `tools/macos9-qemu/harness.py`. They are
not renders of a host-side imitation and not screenshots of another application.

No reference images are committed yet. The harness has captured the fixture once
under emulation, but on a screen smaller than the fixture's window; see
`docs/TESTING_MACOS9.md`, "Current status".

To produce them (the transfer image is described in the same document):

```sh
python3 tools/macos9-qemu/harness.py run --out macos9-runtime \
  --launch-keys f,i,x,meta_l+o,p,l,a,t,meta_l+o --key-delay 0.6
python3 tools/macos9-qemu/compare.py --actual macos9-runtime \
  --references macos9/test/visual --update
```

Review the images before committing them: they must show the Platinum main
window, not the Finder. Use a fixed guest resolution and the same QEMU version
as the run that recorded the current references, and note both in the
pull request that changes them.

`compare.py` masks the regions passed with `--mask` (pointer, insertion point,
clock) and allows a small fraction of differing pixels. Do not lower those
tolerances to hide a real layout change; update the references deliberately
instead, and say why in the changelog.

Never commit Mac OS 9 installation media, ROMs, VM disks, personal data or
screenshots containing an account name or token.
