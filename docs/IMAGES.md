# Images

There are two paths. A native session's timeline avatars are fetched from
`cdn.bsky.app` as JPEG and decoded by Mac OS 9's QuickTime
([ADR 0013](adr/0013-quicktime-image-decoding.md)). Everything else about images
is the bridge path, where the Mac decodes nothing: the bridge fetches, shrinks and
reduces each image to a small indexed-colour bitmap, and the Mac wraps the bytes in
a PixMap and draws them with CopyBits. The rest of this page is the contract for
that path. The test vectors in
[`bridge/test/vectors/image/convert.json`](../bridge/test/vectors/image/convert.json)
are its examples, and the Mac client's parser will be tested against the same
bytes.

What exists today is the native avatar path, the bridge half (the converter and
`GET /v1/image`) and the Mac's reader and PixMap builder, which no window uses.
None of it has drawn anything on a Mac. The Mac also has a C89
encoder, `macos9/image_encode.c`, which produces the same bytes as the converter,
median cut included. It is checked on the host against the vectors and against
stored converter output, and it has never run on a Mac.

Budget, for the target machine, an iMac G3 under Mac OS 9 (a 233 MHz 32-bit
big-endian PowerPC; the blob is written with explicit big-endian stores, so byte
order is not a hazard):

- Static memory: the median cut's tables are about 640 KiB, and the encoder
  allocates nothing else. The Platinum application's memory partition must cover
  that plus the RGBA source, the flattened and shrunk pixels read on the fly, and
  the output blob (at most 80,000 bytes). The partition size has not been
  confirmed on the machine and cannot be measured here.
- Not reentrant: two encodes at once would share the static tables. The
  application must call the encoder from one place, one image at a time.
- Time: encode time on a 233 MHz G3 is unmeasured. The largest image the bridge
  sends is capped by the TypeScript path (a 320 x 320 output, a blob of at most
  80,000 bytes, a source of at most 12 million pixels). Worst-case time is
  estimated from that cap, not measured.

The plan is in [PARITY.md](PARITY.md) under avatars, post images, alt
text, the viewer and link cards (#32), and attaching images (#33).

## Asking for an image

`GET /v1/image?ref=...&w=...&depth=...`, with the usual bearer token.

- `ref` is an opaque reference the bridge put in a post (`author.avatar` and
  `images[].ref`, see [BRIDGE_PROTOCOL.md](BRIDGE_PROTOCOL.md)). It has the shape
  `feed_thumbnail/plain/did:plc:.../bafy...@jpeg`: a kind (`avatar`,
  `avatar_thumbnail`, `feed_thumbnail` or `feed_fullsize`), the account, a blob
  id and `jpeg` or `png`. The Mac passes it back unchanged. It is never a URL,
  and the bridge only ever fetches from `cdn.bsky.app`, so this route cannot be
  turned into a way of making the bridge request somewhere else.
- `w` is the widest picture the Mac wants, 16 to 320, default 320. Height is
  limited to 320. An image is never enlarged.
- `depth` is 4 (16 colours, the default) or 8 (256 colours).

The answer is `200` with `content-type: application/x-platinum-image` and the
blob below, or `400 invalid_image` for a bad request, `413` if the converted
image would still be over the size limit, `502 image_unavailable` if the image
could not be fetched, decoded or was not a JPEG or PNG. Source images over 5 MB
or 12 million pixels are refused. The bridge keeps the last few converted images
in memory (about 4 MB), so scrolling back does not fetch again.

## The blob ("PLIM", version 1)

All numbers are big-endian, as the Mac wants them.

| offset | size | field |
| ------ | ---- | ----- |
| 0 | 4 | magic, the bytes `PLIM` |
| 4 | 1 | version, 1 |
| 5 | 1 | depth in bits per pixel: 4 or 8 |
| 6 | 2 | width in pixels, at least 1 |
| 8 | 2 | height in pixels, at least 1 |
| 10 | 2 | rowBytes: whole bytes per row, rounded up to even |
| 12 | 2 | colour count N, 1 to 2^depth |
| 14 | 2 | reserved, 0 |
| 16 | 3N | palette, N entries of red, green, blue, 8 bits each |
| 16+3N | height x rowBytes | pixels |

Pixels are packed most significant bit first, which is the PixMap order: at depth
4 the left pixel is the high nibble. Each value indexes the palette. The unused
nibble at the end of an odd-width row, and any padding bytes, are 0. The whole
blob is at most 80,000 bytes, which a 320 x 320 image at depth 4 fits within
(51,264). The Mac refuses anything larger without reading on, and refuses a
blob whose declared sizes do not add up to the bytes it received.

The palette is 8-bit; the Mac widens each channel to 16 bits by repeating the byte
(`0xAB` becomes `0xABAB`) when it builds the colour table.

## How the bridge makes it

All integer arithmetic, in this order, so the same input gives the same bytes:

1. Decode (JPEG or PNG only).
2. Flatten transparency onto white: `(c*a + 255*(255-a) + 127) / 255`, integer
   division.
3. Shrink to fit `w` x 320 by averaging the source pixels that fall in each
   destination pixel, each channel rounded half up (`(sum + n/2) / n`).
4. Build a palette of at most 2^depth colours, sorted ascending by
   (red, green, blue). An image with no more colours than that gets exactly its own
   colours. Otherwise it is median cut over a 5-bit-per-channel histogram.
5. Map each pixel to the nearest palette entry by squared RGB distance, the lowest
   index winning a tie. There is no dithering.

The vectors pin steps 1 to 3 and the palette order exactly for images with few
colours, which are the cases small enough to work out by hand. The median cut in
step 4 is part of the contract as well. The Mac encoder must reproduce it byte for
byte: `macos9/test/test_image_encode.c` holds converter output for images that need
it, and `bridge/test/image-encode-snapshots.test.ts` checks the converter still
produces those bytes. Changing the quantiser therefore means changing `convert.ts`
and `image_encode.c` in the same change, and regenerating those snapshots. Which
quantiser the format uses is an owner decision, not a tuning detail.

## What I have not checked

The PixMap and CopyBits calls are written from the Multiversal Interfaces
(the struct layouts, `CopyBits`, `GetCTSeed`) and the stub checker compares their
signatures, but I have not seen Apple's own headers and nothing here has drawn
one of these blobs on a Mac. Two choices to look at first on hardware:

- The destination of `CopyBits` is `&window->portBits`. In a colour window that
  field aliases `portPixMap` and `portVersion` (the Multiversal `GrafPort` and
  `CGrafPort` definitions line up that way), which is how `CopyBits` is told the
  destination is a colour port. If a window turns out not to be, the alternative
  is the pixmap handle from `portPixMap`.
- The colour table gets a fresh seed from `GetCTSeed`, so QuickDraw doesn't reuse
  a stale inverse table from another image.
