# Removing the Node bridge: the non-C remainder and the order of work

Status: analysis and plan, 2027-01-02. It changes no code and decides nothing
that is the owner's to decide. The screen-by-screen state is in
[native-client-migration.md](native-client-migration.md); the C bridge is
described in [NATIVE_BRIDGE.md](../NATIVE_BRIDGE.md).

## Result

- No file in `bridge/src` does anything that C cannot do.
- Elsewhere in the repository, the only things that cannot be C are files whose
  format an outside tool fixes (GitHub's YAML, CMake, Make, Rez input) and
  files that are not programs. The other scripts can be C; nobody has written
  them in C. See "Non-C files outside `bridge/src`".
- What stops the removal is work not yet written, a toolchain gap (Keychain),
  a C89 gap in a dependency (the image decoder), unverified hardware behaviour (entropy),
  and security decisions (OAuth on the Mac, the Mac-to-bridge link).
- The one step that is outside any Platinum code is OAuth consent: the account's
  authorisation server shows a web page, which the user opens in a browser on
  another device. The hosted node that drives it is itself C.

## What was run and what was only read

Run on a macOS host, against Wolfram v0.57.0 built from its tag:

- `make test` in `native/bridge`: passed.
- `test_publish_live` (55 checks), `test_write_live` (94),
  `test_image_source_wolfram` (11), `test_timeline_live` (18),
  `test_notifications_live` (20), `test_conversations` (55), `test_auth` (43):
  passed.
- `test_server` (15 of 187 checks failed), `test_image_cdn` (3 of 11) and
  `test_profile_live` (2 of 18): failed. The cause is confirmed: Homebrew's
  libmicrohttpd 1.0.11 reports port 0 for ephemeral binds, so the mock PDS is
  reached at `127.0.0.1:0` and the `port > 0` check fails. The same three suites
  pass on Linux in a container built from the `native-bridge` CI steps:
  `test_server` (188 checks), `test_image_cdn` (11), `test_profile_live` (18).
- A strict C89 syntax check with clang of Wolfram's `pairing.c`,
  `oauth_pairing.h` and `image.c`.

Only read: the Node and C sources, the Wolfram transport and OAuth node, the
ADRs, research notes and issues #75 and #119. Not run: the Node tests, a Retro68
build, a real PDS or OAuth node, an emulator or Mac OS 9 hardware.

## Every file in `bridge/src`

"C bridge" means `native/bridge`. "Mac" means `macos9/`, from searching the
sources. No entry is impossible in C.

| File | C bridge | Mac | What is left |
|---|---|---|---|
| `server.ts` | `server.c`, `routes.c`, `server_http.c`, `main.c`; gaps below | still calls it, see below | route gaps below |
| `config.ts` | `config.c` | bridge URL in preferences | none |
| `wolfram.ts` | not needed: C calls Wolfram directly | not needed | delete with the addon |
| `auth/app-password.ts` | `auth.c`, `policy.c` | native `createSession` | a test of a successful C login |
| `auth/oauth-node-pairing.ts` | `auth.c` uses the hosted node | no | a test of a successful C begin and poll |
| `auth/pairing.ts` | `pairing.c`, `auth.c` | entry window only | C answers 409 while the browser step is open |
| `auth/tokens.ts` | `token.c`, `token_persist.c`, `sha256.c` | not needed without a bridge | state migration (step 4) |
| `storage/file.ts` | `fsstore.c`, `token_persist.c` | preferences | state migration (step 4) |
| `storage/interfaces.ts` | types only | types only | none |
| `atproto/client.ts` | `auth.c` | `atproto_client.c` | none |
| `atproto/errors.ts` | handled per route | `atproto_client.c` | none |
| `http/json.ts` | `server_http.c`, `server.c` | not applicable | none |
| `http/errors.ts` | handled per route | not applicable | none |
| `domain/api.ts` | `*_route.c`, `*_routes.c`, `*_live.c`, `*_wolfram.c` | `atproto_*.c`, `*_native.c`; conversations only through the bridge | thread mute and profile fields, below |
| `domain/types.ts` | C structs | C structs | none |
| `domain/display.ts` | `timeline_wolfram.c` over `post_display.h` | `post_media.c` reads only the bridge's `images` and `card`; native pages parse no embeds | Mac work: portable, `json_min` or a C89 build of Wolfram's model |
| `domain/muted.ts` | `muted_live.c` | `muted_words.c` | C bridge ignores "exclude following" |
| `image/fetch.ts` | `image_cdn.c`, `image_route.c` | nothing calls `/v1/image`; no image is drawn yet (#32) | Mac: decoder, below, then fetch and draw |
| `image/convert.ts` | `../plim`, Wolfram decoder | `image_encode.c` | C refuses sides over 2048 px |
| `update/cli.ts` | none | not applicable | portable POSIX C, in the C bridge |
| `update/install.ts` | none | not applicable | portable POSIX C (download, unpack, symlink swap) |
| `update/manifest.ts` | none | not applicable | call Wolfram `update.h` |
| `update/signature.ts` | none | not applicable | call Wolfram `update.h` |
| `update/version.ts` | none | not applicable | call Wolfram `update.h` |
| `update/update_key.ts` | none | not applicable | a C constant |

The native updater for the Mac application is a separate item (#48).

### What the Mac still calls

The native screens keep a bridge fallback, so the Mac sources still name every
data route: profile, timeline, thread and thread mute, notifications and seen,
like, repost, follow, mute, block, post and delete, the people, search, feed and
list reads, muted words, and the three conversation routes, which have no native
path at all. They also call `/health`, `/v1/pair` and `/v1/revoke`. Wrappers for
`/v1/image` and `/v1/login/app-password` exist in `bridge_client.c`, but no
window reaches them.

## Non-C files outside `bridge/src`

From `git ls-files` at `73cd178`: 111 tracked files end in something other than
`.c`, `.h` or `.md`. The 25 in `bridge/src` are in the table above. The other 86
are below. Markdown is prose and is not counted.

Three different things are kept apart here: a **format fixed by a tool** (the
tool reads nothing else), **not written in C yet** (it could be), and **data**
(not a program).

| Files | Count | Class | Why, and what would change it |
|---|---|---|---|
| `bridge/package.json`, `tsconfig.json`, `.env.example`, `.gitignore` | 4 | goes with the Node bridge | npm and TypeScript configuration |
| `bridge/test/*.ts` | 21 | goes with the Node bridge | tests of the Node code; check each behaviour has a C test before deleting |
| `bridge/test/vectors/**` | 7 | data | JSON. C checks read the image vectors and CI compares the rest with Wolfram's; move, do not rewrite |
| `.github/workflows/*.yml` | 5 | format fixed by a tool | GitHub Actions reads workflows only as YAML. The shell in their `run:` steps could call C programs |
| `.github/ISSUE_TEMPLATE/*.yml`, `.github/dependabot.yml` | 11 | format fixed by a tool | GitHub reads these as YAML |
| `.github/labels.yml`, `repo-metadata.yml` | 2 | data | CI compares their shared `core` blocks with Wolfram's |
| `macos9/CMakeLists.txt` | 1 | format fixed by a tool | `tools/build-macos9.sh` builds through Retro68's CMake toolchain files and CMake reads only its own language. Dropping CMake would mean writing our own build driver: possible, not planned |
| `native/bridge/Makefile` | 1 | format fixed by a tool | Make syntax; same remark |
| `macos9/resources/icon.r` | 1 | format fixed by a tool | Rez input, compiled by Retro68's `add_application`; generated, so the generator is the code |
| `tools/build-addon.sh` | 1 | goes with the Node bridge | builds the Node addon |
| `tools/build-macos9.sh`, `check-flow.sh`, `check-parity.sh` | 3 | not written in C yet | process and text handling; a C program can do it |
| `tools/check-stubs.py`, `check-image-vectors.py`, `gen-art.py`, `gen-signatures.py` | 4 | not written in C yet | file reading and writing; `gen-signatures.py` also needs HTTPS |
| `tools/macos9-qemu/harness.py`, `compare.py` | 2 | not written in C yet | drives QEMU over a socket in JSON and compares PPM images |
| `scripts/release.sh` | 1 | not written in C yet | packages the Node bridge; see "Releases" |
| `scripts/verify-release.mts` | 1 | not written in C yet | imports the Node bridge's update code; see "Releases" |
| `macos9/test/fixtures/**.json`, `sdk-stubs/*.tsv` and `*.txt`, `tools/ownership.txt`, `docs/parity.tsv` | 15 | data | test inputs and tables |
| `native/bridge/fixtures/*.png`, `docs/hero.png`, `docs/logo.svg` | 4 | data | images |
| `.gitignore`, `LICENSE` | 2 | data | Git's ignore list and the licence text |

The scripts marked "not written in C yet" are development tools. None runs on
the Mac or in the bridge. Whether rewriting them is worth it is a separate
choice; C can do what they do.

## Where the C bridge does not yet match Node

[NATIVE_BRIDGE.md](../NATIVE_BRIDGE.md) says every route the Mac calls is served.
That is not so today:

- `POST /v1/thread/mute` is not in the C route table.
- `GET /v1/profile` omits `avatar`, `banner`, `followedBy` and `pinned`.
- `GET /client-metadata.json` and `GET /atproto-oauth-callback` answer 501. This
  is intended: those belong to the OAuth node.
- `GET /login` and `POST /v1/pair` follow a different flow (C gives the code
  first and the Mac may get 409). The Mac client reports any status other than
  200 as the same HTTP error.

This list is what reading found, not a full comparison. There is no test that
runs both bridges and compares their replies.

## Could `wf_oauth_pair_run` sign Platinum in?

**Secrets: yes, by contract.** The node holds the OAuth refresh token and the
DPoP private key. The Mac would receive a node bearer, the handle, the DID and
the node's URL. No OAuth private key or refresh credential reaches it.

**Build: not as it stands, at v0.57.0 or v0.61.0.**

- `src/session/oauth/pairing.c` is not in the `wolfram-macos9-transport` sources.
- It uses cJSON, which ADR 0002 keeps off the Mac, and it fails strict C89
  (mixed declarations, loop declarations).
- `oauth_pairing.h` alone passes the C89 syntax check.

The smallest route is a C89 build of the pairing client in Wolfram, or the same
contract read with `json_min` on the Mac (which `AGENTS.md` would class as a
port, so Wolfram is preferred). The caller must supply a sleep hook that yields
to the event loop and a clock hook that returns Unix time.

What the bearer costs, read from the node source and `oauth-node.md`:

- it lasts 30 days, and there is no revoke operation;
- a node restart forgets every session;
- every request goes through the node operator, and the proxy holds one lock
  across each upstream call;
- the proxy labels every reply `application/json`, including blobs;
- without Keychain it must be kept in memory only (sign in at every launch) or
  written to disk unprotected.

**Question for Ewan.** `AGENTS.md` section 2 says the Mac "receives only a
revocable bridge token after browser-assisted pairing", and ADR 0005 says there
is no OAuth pairing flow on the Mac. A node bearer is neither a bridge token nor,
today, revocable. Should both be changed to allow the Mac to hold a node bearer,
and does that wait for revocation and persistence in the node?

A related point for the same review: the same section forbids a "PDS session
refresh credential" on the Mac, but native app-password sign-in already holds a
refresh token in the Mac's memory (ADR 0007). One of the two needs updating.

## What is blocked, why, and the smallest remainder

| Area | Kind of limit | Why | Smallest remainder |
|---|---|---|---|
| OAuth with DPoP on the Mac itself | security decision | ADR 0005: no reviewed way to make a long-lived P-256 key | the hosted node route above, or a revised ADR |
| Entropy | platform, unverified | no hardware random source; macTLS's `macEntropy` is a vendor claim that has not been run here, and the Mac application calls no entropy code of its own | link a macTLS that has it and test a cold boot on real PowerPC |
| Keychain | toolchain | the pinned Retro68 image had no `Keychain.h` or `KeychainLib` (research note of 2026-10-31, not re-checked) | a guest-tested declaration and link library; the calls are C |
| 68k networking | platform and toolchain | macTLS is PowerPC only; no verified 68k TLS is available (ADR 0010) | none planned: 68k loses networking when the bridge goes |
| Image decoding on the Mac | C dialect of a dependency | `image.h` pulls in headers that are not C89 and `stb_image.h` uses `//` comments; unchanged at v0.61.0 (ADR 0011) | a standalone C89 image module in Wolfram; then test on the guest |
| Mac-to-bridge link (#119) | platform and security decision | see below | a certificate macTLS trusts, or a plain path in the transport |

### The Mac-to-bridge link

The documents disagree with the transport. Wolfram's
`src/transport/xrpc_mac9.c` opens every connection with `wf_macos9_connect`,
which always starts TLS; an `http://` URL only changes the default port. So,
from the source, a Mac build with the real transport cannot talk to either
bridge over plain HTTP. This has not been run. CI links a stub transport, so it
cannot show it.

That also means "the Mac cannot speak TLS" (#75, #119 and
[NATIVE_BRIDGE.md](../NATIVE_BRIDGE.md)) is wrong for PowerPC. The choices for
#119, which remain the owner's:

- TLS in front of the C bridge, with a certificate that chains to a root in
  macTLS's built-in bundle. The transport passes no custom trust anchor, so a
  private certificate authority would not be accepted without a Wolfram change.
- A plain HTTP path in Wolfram's transport for private addresses. Passwords and
  tokens would then cross the LAN in clear text.

Removing the bridge altogether removes this link.

## Removal order

The Mac stores one bridge address and one token, and a token is good only on the
bridge that issued it. So Node routes cannot be retired a group at a time while
Macs are paired with Node: moving a Mac to the C bridge moves all its routes at
once. The order is therefore to finish the C bridge, cut over, then delete.

Before the cutover:

1. Close the C bridge gaps: thread mute and the four profile fields, each with a
   test.
2. Make the tests gate: add `test_profile_live`, `test_publish_live`,
   `test_image_source_wolfram`, `test_timeline_live`,
   `test_notifications_live` and `test_image_cdn` to the `native-bridge` CI job.
   `test_auth` is done: it did not compile on Linux (`mkdtemp`) and was not in
   CI; it now builds and passes on Linux and macOS and runs in the job. The job
   runs four live suites now. Add success tests for app-password
   login and node pairing.
3. Settle sign-in (#75) and the link (#119).
4. Decide how existing installations move. Node keeps `installations.json`; the C
   bridge keeps `tokens.txt`. Without a converter, every Mac pairs again.
5. Package and document the C bridge, and decide whether it needs an updater
   before people move to it. The release script packages only Node.

Cutover:

6. Make the C bridge the documented bridge, and move or re-pair each Mac.

Then delete:

7. Move the vectors out of `bridge/test/vectors`. The C and Mac checks read the
   image vectors there, and CI diffs the others.
8. Replace the release path (below), in the same pull request as step 9 or
   before it.
9. Delete `bridge/`, `tools/build-addon.sh`, the Node addon build and the Node
   CI jobs (including `gate.needs`), and update `AGENTS.md`, `README.md`,
   `tools/ownership.txt` and `tools/check-flow.sh`. This can be several commits,
   but they are not separately usable stages.

### Releases

Deleting `bridge/` breaks all of these, so none can be left for later:

| File | What it takes from `bridge/` | What it needs |
|---|---|---|
| `scripts/release.sh` | runs npm, packages `dist/` and `node_modules`, writes `update.json` for `platinum-bridge` | build and package the C bridge, and the Mac application if it is to ship |
| `scripts/verify-release.mts` | imports `bridge/src/update/` | the same checks in C over Wolfram `update.h` |
| `ci.yml` release dry run | runs both of the above and reads `bridge/package.json` | follow them |
| `sign-release.yml` | checks out `bridge/src/update/update_key.ts` and extracts a single-quoted key from it | move the public key (for example to a C header) and change the checkout and extraction; signing itself is unchanged |
| `release-check.yml` | reads the version from `bridge/package.json` | a new home for the version |
| `tools/check-flow.sh release` | reads the same version | the same new home |

No release has been published, so no installed copy updates itself from one
today. Before the first release that carries the C bridge, decide whether it
keeps the `platinum-bridge` application and archive names. The Node updater
would accept a newer signed archive under those names and install something it
cannot start, so different names are the safer choice if any Node release ships
first.

The C bridge is itself transitional. Once every screen is native, and images
decode on the Mac, it goes too, as the migration plan says.
