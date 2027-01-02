# 0014: Size the PowerPC application partition from measurement

- Status: accepted
- Date: 2027-01-02

## Context

The build kept Retro68's default `SIZE` of 1 MB. ADR 0013 noted that the
PowerPC fragment's data was already most of that and that the size needed
settling. No Classic Mac is available, so it was measured under emulation:
QEMU 11.2.0 `mac99`, 512 MB, Mac OS 9.2.1, with virtual memory off, because
PowerPC code then counts against the partition. The program was `PlatinumEmu`
(`docs/TESTING_MACOS9.md`): the real application over canned responses, its
timeline pages padded to 240 KB. A public 20-post `getAuthorFeed` answer was
162 KB on the same day.

## Measured, emulated

- At 1 MB the first timeline page loaded, and loading older posts and
  refreshing both failed: there was no room for the page.
- The heap in use with 40 rows, avatars decoded and no response held was
  1,464,448 bytes in a 3072 KiB run and 1,497,752 bytes in a 2560 KiB run. It
  is sampled when a request is made, so it is not the peak.
- With 40 rows, an older page and a refresh, 1024 KiB failed and 1152 KiB
  passed.
- The Process Manager gave between 562,504 and 575,112 bytes more than `SIZE`,
  varying by run. Why is not known, so the numbers below do not rely on it.

## Calculated, not measured

CI and this build link a transport stub, because the real transport needs Open
Transport headers that Retro68 does not have (#41). What the real one should add:

| Part | Bytes | Basis |
|---|---|---|
| Response, worst case | 655,360 | a chunked response: Wolfram v0.57.0 keeps the raw 256 KiB buffer while `realloc` grows the decoded copy from 128 KiB to 256 KiB |
| BearSSL code and data | 265,712 | all of macTLS's copy (commit 36596d3) compiled with Retro68 `-Os`; an upper bound |
| Trust anchors | 61,304 | `ostls_b3_anchors.c`, compiled the same way |
| macTLS and Wolfram transport code | 153,600 | an estimate; neither was compiled |
| Connections and their state | 102,400 | an estimate; one BearSSL client, X.509 context and record buffer is 39,600 |

With the larger measured figure, 1,497,752 bytes, that is 2,736,128 bytes, about
2,672 KiB.

## Decision

- PowerPC: minimum 2816 KiB, preferred 3072 KiB, in `macos9/resources/size.r`.
  The template's flags are unchanged.
- 68k keeps Retro68's 1 MB. It was not measured: there is no emulated 68k setup
  here, and it is not a network client (ADR 0010).

## Consequences

- Mac OS 9 will not launch Platinum with less than 2816 KiB free, on top of
  whatever the Process Manager adds.
- The allowance has to be measured again once the real transport links, and
  after anything that holds a larger buffer, such as post images.
- CI reads `SIZE` from the built application (`tools/check-partition.py`), so the
  1 MB default cannot come back unnoticed.
- Nothing here is a result from Apple hardware.
