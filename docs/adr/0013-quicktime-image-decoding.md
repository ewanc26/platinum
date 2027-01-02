# 0013: Decode images with Mac OS 9's QuickTime

- Status: accepted; revises ADR 0009 and ADR 0011
- Date: 2027-01-02

## Context

ADR 0009 waited for a C89 decoder with a suitable licence. ADR 0011 found
Wolfram's, built on stb_image, which the Mac target cannot compile. Neither
considered the decoder the target already has: QuickTime ships with Mac OS 9,
and its Graphics Importer reads JPEG and draws it into a GWorld at any size.

Checked on 2027-01-02 against `cdn.bsky.app`: the image links the AppView
returns have no format suffix and are answered with WebP, which QuickTime of
that era cannot read. The same link with `@jpeg` is answered with a baseline
JPEG (the 128 px avatar thumbnail was 5.5 KB).

## Decision

- Decode with QuickTime. No decoder is compiled into Platinum or added to
  Wolfram for this, and it is platform code, so it lives in `macos9/`.
- Look QuickTime up at run time (`GetSharedLibrary`, `FindSymbol`). A strong
  import would stop the application launching on a Mac without it.
- PowerPC only, as native networking is (ADR 0010).
- Ask the CDN for `@jpeg`, cap the response at 64 KB, refuse a source over
  1024 px a side before drawing, and refuse anything that does not start as a
  JPEG.
- Draw from the GWorld with CopyBits. Native pictures do not go through PLIM.
- Use it first for timeline avatars. Fetch one per idle pass of the event loop,
  never from drawing code.
- The bridge image route stays until the remaining pictures are native (#32).

## Consequences

- `avatar_cache` holds decoded pictures rather than PLIM blobs.
- Each fetch opens its own TLS connection and the application does not take
  clicks or keys while it runs; how long that is on a G3 is unmeasured. Fetches
  happen only while the main window is in front, and stop for 60 seconds after
  one gets no good answer. Refreshing the timeline asks again for failed avatars.
- Retro68 ships no declarations for the Graphics Importer. The signatures in
  `image_qt.c` follow Apple's `ImageCompression.h` (their parameter sizes were
  compared with its trap words through a summary of a mirrored copy) and no
  compiler checks them. The Component Manager ones (`OpenADefaultComponent`, `CloseComponent`) could
  not be re-checked against a published header.
- Memory is tight and unmeasured on a Mac. The build keeps Retro68's default
  `SIZE` of 1 MB, and the PowerPC fragment's data section is already 698 KiB
  (mostly `image_encode.c`'s static tables) before 408 KiB of code. The pictures
  add at most 24 GWorlds of 32 x 32 x 32 bits plus whatever QuickTime needs. A
  failed allocation leaves a row without a picture. The partition size needs
  settling on a real Mac.
- Host tests run against a fake QuickTime. When this was decided nothing had run on Mac OS 9 (see the
  emulated run below), so
  ADR 0009's rule stands: no parity row says images are supported until a guest
  run shows it.
- If QuickTime turns out not to serve, ADR 0011's route (a C89 image module in
  Wolfram) is still open.

## Emulated run, 2027-01-02

Run under QEMU with Mac OS 9.2.1 and QuickTime 5.0.2
(`docs/TESTING_MACOS9.md`). The hand-written signatures behaved: every symbol
resolved, `OpenADefaultComponent` and `CloseComponent` returned 0, no instance
was left open after 500 pairs, decoded pixels matched the source and 500
decodes left free memory unchanged. The application drew decoded avatars over a
canned transport. No parity row changes: fetching from the CDN over TLS, and
real hardware, are still untested.
