# Testing Platinum on Mac OS 9

There are four layers, and passing one proves nothing about the next. Every
report of this work names the layer it ran.

| Layer | Command | Proves | Does not prove |
|---|---|---|---|
| C89 sources | `make` target in CI `macos9`, or the loop in `ci.yml` | every Mac source is strict C89 and agrees with the SDK declarations | that it links, runs or draws |
| UI logic | `macos9/test/test_ui.c` | layout rectangles, hit-testing, selection, scrolling and shortcuts | anything about QuickDraw output |
| Retro68 build | `tools/build-macos9.sh 68k` / `ppc` | a real Classic Mac application compiles and links for both CPUs (68k CODE resource, PowerPC PEF) | that it launches |
| Runtime | `tools/macos9-qemu/harness.py run` | a Mac OS 9 guest boots, draws, accepts QMP input and is screenshotted | live bridge behaviour; the fixture has no transport |

Physical hardware remains a fifth layer and is still the only one that validates
Platinum against a real Mac. See AGENTS.md, "Hardware validation".

## Host UI logic tests

`macos9/test/test_ui.c` links the real `ui.c` and `timeline.c` over the stub
transport and `macos9/test/ui_stubs.c`. That second file is the narrow exception
to the "declaration-only" rule in `macos9/test/sdk-stubs/README.md`: it
implements only the Toolbox calls `ui.c` makes, with real rectangle geometry and
no-op drawing. It is not linked into the application, and no SDK declaration was
changed for it.

Covered: 640×480 and 800×600 layouts, compact and short windows, content
rectangles below the minimum and empty rectangles; every region non-negative and
ordered; toolbar button edges; navigation rows; timeline row boundaries and the
heading strip; scrolling clamps for arrows and paging; Down-at-the-end asking
for the next page and doing nothing without one; every Command shortcut; empty,
one-post and full timelines; and that recomputing the layout preserves state.

Run it the way CI does:

```sh
clang -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-parameter \
  -Werror -Wdeclaration-after-statement -Wstrict-prototypes -Wvla \
  -I macos9 -I macos9/test/sdk-stubs -I macos9/test -I wolfram/include \
  -o /tmp/test_ui \
  macos9/ui.c macos9/wraptext.c macos9/timeline.c macos9/post_media.c macos9/text_codec.c \
  macos9/state_panel.c macos9/screen_state.c macos9/bridge_client.c \
  macos9/json_min.c macos9/test/wolfram_stub.c macos9/test/ui_stubs.c \
  macos9/test/test_ui.c && /tmp/test_ui
```

## Fixture application

`macos9/fixture.c` builds `PlatinumFixture` when
`-DPLATINUM_BUILD_FIXTURE=ON` is passed. It links the production `ui.c`,
`timeline.c` and drawing code, fills the timeline from compiled-in data and
links the transport stub, so it has no token, no preferences and no network.
Its creator is `PTLF`, not `PTLM`, and releases build without it.

Keys `1`–`9` and `0` select: populated timeline, empty, one post, long text,
selected post with the inspector, loading, error, unpaired, 640×480 and
800×600 content. Arrows and the mouse go through the real
`platinum_ui_handle_*` functions, so input changes what the next screenshot
shows. The mapping lives in `tools/macos9-qemu/harness.py`.

## Runtime layer: QEMU

Requirements, all supplied by the owner and none by this repository:

- `qemu-system-ppc` with the `mac99` machine (run with QEMU 11.2.0);
- an installed Mac OS 9 PowerPC disk image (run with 9.2.1);
- optionally an HFS image containing `PlatinumFixture`, written on the host and
  closed before QEMU starts. It is attached as a CD-ROM.

No ROM file is needed: QEMU's own OpenBIOS boots Mac OS 9. Leave
`PLATINUM_OS9_ROM` unset unless you have firmware for `-bios`; the "Mac OS ROM"
file from a System Folder is not that.

Make the transfer image with `hfsutils`:

```sh
dd if=/dev/zero of=fix.hfs bs=1m count=4
hformat -l FIX fix.hfs
hcopy -m build-macos9-ppc/PlatinumFixture.bin :
humount
```

Point the harness at them:

```sh
export PLATINUM_OS9_BASE=/path/to/macos9.qcow2      # required
export PLATINUM_OS9_TRANSFER=/path/to/fixture.hfs   # optional
python3 tools/macos9-qemu/harness.py check
```

`check` prints the QEMU version and whether `mac99` is present, then reports
every missing input and exits 2. It never downloads anything: Mac OS 9 media and
ROMs are not committed, redistributed or fetched by CI.

A run boots `-machine mac99 -display none` with a fresh qcow2 overlay whose base
is opened read-only, and drives the guest only through structured QMP:
`input-send-event` for keys and pointer, `screendump` for images. It does not use
`human-monitor-command`, and `-nographic` is not used because the guest needs
its display device even when the host has no window.

```sh
python3 tools/macos9-qemu/harness.py run --out macos9-runtime \
  --launch-keys f,i,x,meta_l+o,p,l,a,t,meta_l+o --key-delay 0.6
```

Boot is detected by waiting for a framebuffer with actual content, bounded by
`--boot-timeout`, not by one fixed sleep. `--debug-vnc` exposes
`vnc=127.0.0.1:1` for a developer; nothing binds a public interface. `--keep`
retains the overlay and `qemu.log`, `summary.json`, `qemu-command.json` and the
screenshots for inspection. The overlay is deleted at the end otherwise.

The fixture has to be launched inside the guest. The keys above type the CD's
name and Command-O, then the start of the application's name and Command-O.
Classic Mac OS 9 has no AppleScript or Accessibility UI scripting, so nothing in
the harness relies on it.

## Test programs: the application under emulation

`PLATINUM_BUILD_EMU=ON tools/build-macos9.sh ppc` builds two more PowerPC
programs from `tools/macos9-qemu/guest/`. Neither is ever part of a release.

- `PlatinumEmu` is the application with `main.c` replaced by an in-memory
  transport (`canned.c`) over the test stub. Sign in with any made-up
  `something.example.com` handle and any password. Production code does the rest:
  sign-in, the timeline and its paging, and avatar decoding of `avatar.jpg` from
  the application's folder. The first post of each page reports free heap, the
  lowest free heap at any request, the partition size and whether virtual memory
  is on. The figures are sampled when a request is made, before its response is
  allocated, so they are not the peak.
- `PlatinumQTProbe` runs `image_qt.c` against the guest's QuickTime and writes
  the results in a window: each symbol lookup, the Component Manager open and
  close return values and instance count, pixel values of the decoded test
  picture, free memory around 500 decodes, and what is refused.

`python3 tools/macos9-qemu/guest/images.py OUTDIR` writes the JPEGs (it needs
macOS `sips`). Copy them beside the programs with `hcopy -r`.

The QEMU mouse under `mac99,via=pmu` moves by relative, accelerated steps, so
pointing needs feedback from screenshots; the keyboard reaches most things. The
USB tablet device was not recognised by this guest.

## Screenshots and references

The harness writes `scenario-<name>.ppm` through QMP `screendump`, requesting
PPM so comparison needs no Python packages.

```sh
python3 tools/macos9-qemu/compare.py --actual macos9-runtime \
  --references macos9/test/visual --mask 0,0,16,16
```

`compare.py` counts pixels whose channels differ by more than `--tolerance` and
fails a scenario when more than `--allowed-fraction` of the unmasked pixels
differ. Use `--mask` for regions that cannot be stable (pointer, insertion
point, clock). `--update` writes the actual screenshots in as references; do
that only from a real guest run, and commit references only once they are
stable. With no references present it exits 2 — "not verified", never a pass.

## CI

The C89 and Retro68 jobs stay on GitHub-hosted runners and build the fixture.
The runtime job is `.github/workflows/macos9-runtime.yml`: manual dispatch only,
on a self-hosted runner labelled `macos9`, with the media at the paths the
runner exports. It is not a required check, because a public runner cannot hold
legal Mac OS 9 media, and it fails loudly rather than skipping when the media
are absent.

## Current status

- Host C89 compile and `test_ui`: run in CI on every pull request.
- Retro68 68k and PowerPC builds, including the fixture: run in CI on every
  pull request. The PowerPC job checks that `Platinum.pef` and
  `PlatinumFixture.pef` exist and start with the PowerPC PEF header
  (`Joy!peffpwpc`). The CI binaries link the test transport stub and cannot
  reach the bridge.
- QEMU runtime, by hand on 2027-01-02 (QEMU 11.2.0 `mac99`, Mac OS 9.2.1,
  QuickTime 5.0.2), not in CI:
  - the harness booted the guest and captured all ten fixture scenarios. There
    are no committed references, so nothing was compared;
  - `PlatinumQTProbe`: all seven symbols resolved; open and close returned 0 and
    the instance count went 0, 1, 0, and stayed 0 after 500 pairs; 500 decodes
    succeeded with free memory unchanged; pixels matched the source at 32 and
    128 pixels; a 1100-pixel source, a JPEG cut at 100 bytes or at two thirds
    and a WebP header were refused; a `@jpeg` avatar saved from the Bluesky CDN
    decoded;
  - `PlatinumEmu` signed in, showed a timeline with decoded avatars and paged it.
  This is emulation over canned responses. Live fetching, TLS, timing and real
  hardware are untested.
