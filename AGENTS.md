# AGENTS.md

Guidance for AI coding agents working in **platinum**.

Platinum is a native Bluesky / AT Protocol client for Classic Mac OS 9. It is deliberately split into a small native client and a modern bridge service.

This file is for AI coding agents and contributors working in the repository. Read it before making changes. If the code and this document disagree, the code is authoritative; update this document when the architecture changes.

---

## 1. Project intent

Platinum exists to make Bluesky usable from Classic Mac OS 9 hardware without pretending that a 1990s operating system can comfortably host the modern AT Protocol stack.

The project has two deliberately separate components:

1. **Platinum** — the native Mac OS 9 application.
2. **Platinum Bridge** — a modern service that handles OAuth, modern HTTPS and the AT Protocol itself.

The Mac client should feel like a real Classic Mac application, not a web page rendered inside an old browser.

The bridge should remain independently useful as the modern protocol boundary for the client.

Do not collapse these layers merely to make a feature appear faster.

---

## 2. Architecture

The runtime data flow is still through the bridge for screens that have not
migrated, and is becoming direct:

```
Today:   Classic Mac OS 9 --HTTP + JSON--> Platinum Bridge --AT Protocol--> PDS / AppView
Target:  Classic Mac OS 9 --HTTPS + XRPC-------------------------------> PDS / AppView
```

`docs/architecture/native-client-migration.md` is the endpoint-by-endpoint map.
The bridge is transitional: do not add a feature to it alone, and do not move a
screen the migration note still lists as pending without a native test.

### Mac OS 9 side

The native client owns:

- the application UI;
- input and event handling;
- bridge configuration;
- pairing-code entry;
- storage of the bridge token;
- the paired account DID and installation ID;
- presentation of profiles, timelines and notifications;
- composition of posts;
- HTTP/JSON communication with the bridge while a screen is unmigrated;
- the native AT Protocol client for migrated screens: XRPC URLs, DID and handle
  resolution, session refresh, and the calls their view models need.

### Bridge side

While a screen is unmigrated, the bridge owns its upstream work:

- AT Protocol OAuth;
- OAuth state and refresh credentials;
- DPoP;
- DID resolution and identity handling;
- modern HTTPS/TLS;
- PDS/AppView requests;
- bridge-token issuance and revocation;
- translation between the native client protocol and modern AT Protocol APIs.

### Security boundary

One deliberate exception: app-password sign-in (`POST /v1/login/app-password`,
`bridge/src/auth/app-password.ts`) is an operator opt-in, off unless
`PLATINUM_BRIDGE_ALLOW_APP_PASSWORD=1`. The password lives in memory for one
call, never in a file, log, response or error text; the service URL is
restricted to public https hostnames; failures are rate-limited; the stored
PDS session is bridge-side and deleted on revoke. Do not weaken any of these.
Everything below still holds for OAuth pairing.

The Mac client must never need:

- the user's normal Bluesky password;
- an OAuth refresh token;
- an OAuth private key;
- a DPoP private key;
- modern AT Protocol OAuth metadata;
- a PDS session refresh credential.

The Mac client receives only a revocable bridge token after browser-assisted pairing.

If a new feature requires one of the above on Mac OS 9, stop and reconsider the architecture before implementing it.

---

## 3. Repository structure

The important current paths are:

```
platinum/
├── AGENTS.md
├── CHANGELOG.md
├── CONTRIBUTING.md
├── README.md
├── scripts/
│   └── release.sh
├── tools/
│   ├── gen-art.py
│   ├── check-flow.sh
│   ├── check-partition.py
│   ├── ownership.txt
│   └── check-parity.sh
├── docs/
│   └── BRIDGE_PROTOCOL.md
├── bridge/
│   ├── src/
│   ├── package.json
│   ├── tsconfig.json
│   └── .env.example
├── macos9/
│   ├── application.c
│   ├── avatar_cache.c
│   ├── avatar_load.c
│   ├── application.h
│   ├── application_auth.c
│   ├── application_avatars.c
│   ├── application_internal.h
│   ├── application_menus.c
│   ├── application_post.c
│   ├── application_views.c
│   ├── atproto_bootstrap.c
│   ├── atproto_bootstrap.h
│   ├── atproto_client.c
│   ├── atproto_client.h
│   ├── atproto_feed.c
│   ├── atproto_feed.h
│   ├── atproto_identity.c
│   ├── atproto_post.c
│   ├── atproto_prefs.c
│   ├── atproto_prefs.h
│   ├── atproto_session.c
│   ├── atproto_url.c
│   ├── bridge_client.c
│   ├── bridge_client.h
│   ├── apppw.c
│   ├── apppw.h
│   ├── apppw_input.c
│   ├── compose.c
│   ├── compose.h
│   ├── compose_model.c
│   ├── config.c
│   ├── conversations.c
│   ├── conversations_feed.c
│   ├── conversations.h
│   ├── notifications.c
│   ├── notifications_feed.c
│   ├── notifications.h
│   ├── preferences.c
│   ├── prefs_file.c
│   ├── draft.c
│   ├── drawutil.c
│   ├── drawutil.h
│   ├── help.c
│   ├── help.h
│   ├── fixture.c
│   ├── diag.c
│   ├── diagwin.c
│   ├── preferences.h
│   ├── people.c
│   ├── people_feed.c
│   ├── post_media.c
│   ├── profile.c
│   ├── profile_feed.c
│   ├── profile_native.c
│   ├── profile.h
│   ├── config.h
│   ├── image_blob.c
│   ├── image_encode.c
│   ├── image_pix.c
│   ├── image_qt.c
│   ├── main.c
│   ├── muted_words.c
│   ├── named_native.c
│   ├── search.c
│   ├── screen_state.c
│   ├── state_panel.c
│   ├── search_query.c
│   ├── secret.c
│   ├── secret.h
│   ├── session.c
│   ├── session.h
│   ├── scrollbar.c
│   ├── scrollbar.h
│   ├── text_codec.c
│   ├── textfield.c
│   ├── text_codec.h
│   ├── thread.c
│   ├── thread_feed.c
│   ├── thread_native.c
│   ├── timeline.c
│   ├── timeline.h
│   ├── timeline_native.c
│   ├── ui.c
│   ├── ui.h
│   ├── words_native.c
│   └── wraptext.c
└── .github/
    └── workflows/
        └── ci.yml
```

The repository will acquire additional Mac OS 9 application modules as the native UI is implemented. Keep platform-specific code under the Mac-side tree and modern bridge code under `bridge/`.

Do not move shared protocol concepts into a modern abstraction that forces the Mac client to depend on desktop runtime facilities.

---

## 4. Classic Mac OS 9 constraints

Treat Mac OS 9 as the actual target.

### Language

Prefer strict C89 / CodeWarrior-era C.

Do not casually introduce:

- C99 declarations in the middle of blocks;
- `//` comments if the target compiler does not support them;
- `snprintf` or other unavailable libc conveniences;
- POSIX-specific APIs;
- compiler extensions without a concrete target requirement.

Use repository compatibility helpers where one is needed.

### Networking

Use Wolfram's Mac OS 9 transport.

Native AT Protocol networking is PowerPC-only (ADR 0010). The 68k application
still compiles and links, but it is not a supported network client and must not
be described as one.

The intended stack is:

```
Platinum
   |                 |
atproto_* (native)  bridge_client (unmigrated screens)
   |                 |
   +---- Wolfram XRPC/HTTP API ----+
                  |
            Open Transport
                  |
                macTLS
                  |
               network
```

Do not add:

- libcurl;
- OpenSSL;
- pthreads;
- blocking BSD sockets;
- modern desktop HTTP libraries;
- another TLS implementation.

Wolfram's Mac OS 9 transport is built around Open Transport and macTLS. It provides the cooperative transport boundary required by Classic Mac OS.

### Event loop

Classic Mac OS networking must remain cooperative.

Long network operations must yield to the host application's event loop through Wolfram's Mac OS 9 yield callback rather than blocking the UI indefinitely.

Do not hide a blocking network loop inside rendering or input handling.

### Windows

Pass `(WindowPtr)-1L` as `behind` to `NewCWindow`: Inside Macintosh (Toolbox
Essentials, Window Manager) defines it as "in front of all other windows".
Classic Mac OS has no per-application window association to set; windows belong
to the running process. Do not "fix" it.

Event rules every window handler follows:

- `activateEvt` carries `activeFlag` in `event->modifiers`. Set means activate,
  clear means deactivate. Pass it to `HiliteWindow(window, fHilite)` and choose
  `TEActivate` or `TEDeactivate` from it. Never activate unconditionally.
- A `mouseDown` in `inContent` of a window that is not `FrontWindow()` only calls
  `SelectWindow`; it is not delivered to that window's controls.

### Memory

Assume memory is constrained.

Prefer bounded response sizes, explicit ownership, small structs, short-lived request buffers and incremental processing where practical.

Do not retain complete feeds, images or HTTP responses indefinitely without a clear ownership and size policy.

---

## 5. Wolfram dependency

Wolfram is the AT Protocol transport boundary used by Platinum.

The Mac OS 9 transport is provided by the `0.26.0` release line and its Mac OS 9/Open Transport support; 0.26.0 is the minimum. CI builds the transport against v0.57.0 (`ref:` in `.github/workflows/ci.yml`) and diffs the bridge's vectors against that release.

The native bridge in `native/` links Wolfram's host library, which CI builds from v0.57.0, the release the `native-bridge` job pins. The addon and transport jobs pin the same release today, but they remain separate dependencies: bump them deliberately, not as a side effect of an unrelated change.

The bridge runs its update contract (manifest parsing, version comparison,
SHA-256, signature verification), the parsers of the hosted OAuth node's
pairing contract and the record/embed half of post shaping (Wolfram's
`post_display.h` display model, see below) in Wolfram's own C through
Wolfram's Node addon
(`node/wolfram_core.c`, built with `-DWOLFRAM_BUILD_NODE=ON`). The addon
release is pinned in `ci.yml` (the bridge and release-dry-run jobs) and that pin
appears in README.md; bump the pin, README and this file together in the same
PR.

As of v0.57.0 the addon also exposes Wolfram's chat group helpers, age
assurance and notification v2 surfaces. The bridge does not call those yet, so
this bump removes no bridge-side copy. The surfaces it does consume instead of
its own copies are the update contract, the hosted OAuth node's pairing parsers
and the record/embed half of post display shaping.
`tools/build-addon.sh` builds the module into `bridge/build/` and is what
CI runs before the tests; `bridge/src/wolfram.ts` is the one loader for every
contract, and the domain files are thin adapters over it.
The record/embed half of post shaping runs through the addon too:
`bridge/src/domain/display.ts` fills the wire post's text, createdAt, images
and card from Wolfram's `post_display.h` model (`bridge/src/wolfram.ts`'s
`postDisplay`), and the wire bounds, image references and card host are
protocol policy kept thin on top. The embed `$type` the AppView always sends
is part of Wolfram's model: an embed it cannot type shows nothing. No port of
the record/embed shaping stays in `api.ts`.
Run no port of Wolfram's update or pairing-parser logic in TypeScript: the
bridge calls the addon, and `bridge/test/update.test.ts`,
`bridge/test/oauth-node-pairing.test.ts` and `bridge/test/post-display.test.ts`
drive Wolfram's vectors through it.
The files involved are `bridge` rows in `tools/ownership.txt`, not `port` —
the adapters hold no logic of their own.

When changing the Wolfram integration:

1. inspect Wolfram's public headers first;
2. use the public API rather than private implementation details;
3. keep Platinum compatible with the released Wolfram API;
4. update the dependency documentation when the minimum version changes.

Do not add a Platinum-specific fork of Wolfram's transport unless there is a concrete reason the shared implementation cannot support the requirement.

If a Wolfram API is missing, fix Wolfram or store the small amount of client-specific state locally rather than inventing an undocumented API.

---

## 6. Platinum Bridge

The bridge lives under `bridge/` and is a modern Node.js service.

Current package:

- Node.js >= 22;
- TypeScript;
- native Node HTTP server;
- `@atproto/api`;
- `@atproto/oauth-client-node`.

The bridge intentionally has no web framework. Keep the dependency surface small unless there is a concrete operational or security benefit to adding one.

### Environment

The bridge reads:

- `PLATINUM_BRIDGE_URL`;
- `PLATINUM_BRIDGE_PUBLIC_URL`;
- `PLATINUM_BRIDGE_HOST`;
- `PLATINUM_BRIDGE_PORT`;
- `PLATINUM_BRIDGE_DATA_DIR`.

Production OAuth requires `PLATINUM_BRIDGE_PUBLIC_URL` to resolve to the externally reachable bridge origin.

Never commit `.env` or runtime state.

### Persistent bridge state

The current implementation uses file-backed JSON state under `.platinum-bridge/` for:

- OAuth state;
- OAuth sessions;
- bridge tokens.

This is an implementation detail, not part of the wire protocol. A future database/KV implementation must preserve the same security semantics.

### Pairing

Pairing is browser-assisted:

1. the user opens `/login?handle=...`;
2. the browser completes OAuth;
3. the bridge displays a six-character pairing code;
4. Platinum submits that code to `POST /v1/pair`;
5. the bridge returns protocol version 1, a token and DID.

Pairing codes are short-lived, single-use and must never be logged.

The bridge token is long-lived until explicitly revoked.

### API contract

The current protocol is documented in [docs/BRIDGE_PROTOCOL.md](docs/BRIDGE_PROTOCOL.md).

Current endpoints include:

- `GET /health`;
- `GET /client-metadata.json`;
- `GET /login?handle=...`;
- `GET /atproto-oauth-callback`;
- `POST /v1/pair`;
- `POST /v1/revoke`;
- `GET /v1/profile`;
- `GET /v1/timeline`;
- `GET /v1/notifications`;
- `POST /v1/post`.

Authenticated API requests use:

```
Authorization: Bearer <bridge-token>
```

Any endpoint or response-shape change must update `docs/BRIDGE_PROTOCOL.md` and the relevant client code in the same change.

---

## 7. Protocol design

The bridge protocol should remain boring.

Prefer:

- HTTP;
- JSON;
- small request/response objects;
- explicit protocol versioning;
- stable error codes;
- bounded responses;
- simple cursor-based pagination.

Avoid exposing raw modern AT Protocol implementation details to the Mac client unless the client genuinely needs them.

If the bridge can translate a modern protocol change into the existing Platinum API, do that instead of forcing a Mac client update.

When adding a capability, consider whether it belongs as a new bridge endpoint or as an extension of an existing response.

Do not make the Mac client understand OAuth, DPoP or PDS-specific authentication flows.

---

## 8. Authentication and secrets

Never commit:

- account passwords;
- app passwords;
- OAuth refresh tokens;
- OAuth access tokens;
- DPoP keys;
- bridge tokens;
- bridge session files;
- `.env` files;
- private test credentials.

Never log authenticated request headers or token values.

The browser is the authentication UI for OAuth. The Mac client should receive only the pairing result.

Token revocation must invalidate the bridge token server-side. Deleting the token locally is not equivalent to revocation.

---

## 9. Native application design

The native application is not yet complete. As screens are added, keep application state separate from rendering and transport.

A useful boundary is:

```
UI / event loop
       |
application state
       |
bridge client
       |
Wolfram transport
```

Do not let rendering code make arbitrary HTTP requests.

Do not let the bridge client own UI state.

Network operations should be represented as explicit application operations/state transitions so that the event loop can remain responsive.

### Planned core surfaces

The first complete native client should provide:

- first-run bridge configuration;
- pairing;
- profile/account information;
- home timeline;
- notifications;
- post composition;
- replies;
- basic profile navigation;
- sign-out/revocation.

Do not implement every modern Bluesky feature before the basic Classic Mac experience is reliable.

---

## 10. Classic Mac UI direction

Platinum should look like a Classic Mac OS application.

Prefer:

- standard Macintosh controls where appropriate;
- clear menu-bar and window conventions;
- readable bitmap-friendly typography;
- visible focus and selection;
- predictable keyboard/mouse navigation;
- compact layouts suitable for 640×480-era displays;
- explicit progress and error states for network operations.

Do not copy a modern Bluesky web interface literally.

Do not introduce a web rendering engine.

The interface should respect Classic Mac interaction patterns even when the underlying service is modern.

---

## 11. Accessibility and robustness

Classic Mac OS 9 does not provide the accessibility stack available on current platforms, so the application must make its own controls understandable.

Design for:

- keyboard navigation;
- clear focus;
- readable text;
- sufficient contrast;
- no colour-only status indicators;
- useful error messages;
- predictable dialogs;
- graceful handling of unavailable network services.

Do not make network availability a prerequisite for launching the application.

Malformed bridge responses must fail safely rather than corrupting application state.

---

## 12. Error handling

Use Wolfram's existing `wf_status` values at the transport boundary.

Do not invent a second incompatible error system for every Mac-side operation.

Translate errors at the UI boundary into useful user-facing messages.

The bridge should return stable JSON error objects and HTTP status codes. Do not expose stack traces, OAuth credentials or internal filesystem paths to the Mac client.

Treat malformed JSON, missing fields, unsupported protocol versions, expired pairing codes, revoked tokens, oversized responses, network failures and HTTP failures as normal error paths.

---

## 13. Build and validation

Build incrementally: keep build directories and caches and rebuild only what changed. When a step fails, fix that step and resume; never restart the whole build for one failure.

### Bridge

From `bridge/`:

```sh
npm install
npm run check
npm run build
# npm test needs Wolfram's Node addon; build it from the pinned Wolfram
# checkout first (tools/build-addon.sh, run from the repository root).
npm test
```

The current CI runs type checking, the bridge tests and the production build on
Node 22, and builds Wolfram's Node addon from the release tag pinned in `ci.yml`
first, because the update contract runs through it.

Do not claim tests passed if they were not actually run.

### Native bridge

From `native/bridge/`, against a Wolfram checkout and its host build:

```sh
make test                                  # the C89 parts and the adapters
make test_server test_conversations test_write_live   # the Wolfram-backed routes
./test_server
./test_conversations
./test_write_live
```

The Makefile defaults `WOLFRAM_ROOT` to the sibling `../wolfram` and
`WOLFRAM_HOST_BUILD` to its `build-host`; other layouts set both, and
`CJSON_PREFIX` to the prefix holding `include/cjson`. The live tests link
Wolfram's host library and talk to `wolfram/test/mock_pds.c` on the loopback
interface, so they need no network and no account.

The `native-bridge` job does exactly this, with Wolfram built from its pinned
commit first. It is a host build against a mock PDS: it is not a live-PDS test
and not a Mac OS 9 run.

### Mac OS 9 transport

Build the Wolfram transport with:

```sh
cmake -S . -B build-macos9-transport \
  -DWOLFRAM_BUILD_MACOS9_TRANSPORT=ON \
  -DWOLFRAM_MACTLS_ROOT=/path/to/macTLS
cmake --build build-macos9-transport --target wolfram-macos9-transport
```

### Mac OS 9 application

Build the real application with Retro68 (https://github.com/autc04/Retro68),
a GCC-based cross-compiler for Classic Mac OS (68k and PowerPC). The easiest
toolchain is the pinned container image; CI's `macos9-build` job runs the
same command:

```sh
docker run --rm -v "$PWD":/root -v /path/to/wolfram:/root/wolfram \
  ghcr.io/autc04/retro68 tools/build-macos9.sh [68k|ppc|both]
```

Locally built Retro68 works too: `tools/build-macos9.sh [68k|ppc|both]
/path/to/Retro68-build`. The script needs Wolfram's public headers
(`xrpc.h`, `macos9_tls.h`) at `WOLFRAM_INCLUDE_DIR`; inside the image the
default is `/root/wolfram/include`.

The Retro68 build produces `build-macos9-*/Platinum.bin` (MacBinary), plus
`Platinum.APPL` for emulator volumes. `macos9/CMakeLists.txt` lists every
application source and `.github/workflows/ci.yml` compiles every `macos9/*.c`
as strict C89; the drift check verifies both lists stay in step.

The transport is not part of this build. It is Wolfram's, against Open
Transport and macTLS (#41), and CI has neither, so the CI application and the
default local build link the test transport stub (`macos9/test/wolfram_stub.c`,
`PLATINUM_LINK_TRANSPORT_STUB`, on by default). Such a binary compiles,
links and carries its resources but cannot reach the bridge; never ship it.
A real build passes `-DPLATINUM_LINK_TRANSPORT_STUB=OFF
-DPLATINUM_TRANSPORT_LIBS=...` with transport and macTLS libraries built for
the same architecture under the Retro68 toolchain.

The application's icon family, signature ('PTLM'), file type ('APPL') and
bundle resources come from `macos9/resources/icon.r`, generated by
`tools/gen-art.py`; Retro68's resource compiler turns it into the resource
fork during the build.

`macos9/resources/size.r` sets the PowerPC application's memory partition
(minimum 2816 KiB, preferred 3072 KiB; ADR 0014). It is written by hand. Change
the numbers only with a new measurement, and measure with virtual memory off.
CI reads them back from the built application with `tools/check-partition.py`;
change them there too.

A clean C89 host build is not a CodeWarrior build and not Mac OS 9
validation; only a Retro68 build produces a real application, and only
running it (hardware or emulator) validates it.

The Mac-side sources can be checked on a modern host, because the transport is
not part of that check. Compile them as strict C89 against a Wolfram checkout's
public headers and run the tests under `macos9/test/`:
```sh
clang -std=c89 -pedantic-errors -Wall -Wextra -Wno-unused-parameter -Werror \
  -Wdeclaration-after-statement -Wstrict-prototypes -Wvla \
  -I macos9 -I macos9/test/sdk-stubs -I ../wolfram/include \
  -o /tmp/test_bridge_client \
  macos9/bridge_client.c macos9/json_min.c macos9/test/test_bridge_client.c
/tmp/test_bridge_client
```

CI compiles **every** source under `macos9/`, not a portable subset. It does that
against `macos9/test/sdk-stubs/`, declaration-only headers standing in for the
Classic Mac SDK a runner does not have. Read that directory's README before
changing them. They exist because the job used to compile five files and was
blind to the rest, which is how a source could include a header that does not
exist and call `NewCWindow` with the wrong number of arguments and still reach
main.

Two rules follow from the stubs being declarations rather than the real SDK:

A stub signature is the real Classic Mac signature. If a call does not match,
the source is wrong. Fix the source, never the stub; a stub that lies is worse
than a missing stub, because it turns the check green without the code being
real.

A clean compile against the stubs is a dialect and type-consistency check. It
is not a CodeWarrior build, not a QuickDraw link, and not Classic Mac OS 9
validation. Struct layouts and pointer sizes in the stubs are nothing like the
originals.

CI enforces this on every change. Keep the flags in step with Wolfram's own Mac
OS 9 CI job, because the two targets have to accept the same dialect.

`test_bridge_client` stubs the Wolfram transport entry points, so the pairing
path and the malformed-response paths can be exercised without a network or a
Mac. Keep it stubbing rather than linking the real transport, which needs Open
Transport and macTLS. A stub must populate every `wf_response` field, because
`wf_response_free` is only documented as safe on a zeroed struct.

The native Platinum application will require its intended CodeWarrior-era build environment as its application shell develops.

A successful host build is not proof of Classic Mac OS 9 compatibility.

### JSON on the Mac side

The bridge protocol needs only a handful of fields read out of a small response,
so `macos9/json_min.c` does that with bounded buffers and no allocation tree. It
does navigate nested objects and arrays, because the timeline and notification
responses are an array of objects each with a nested author, but it navigates
them with a cursor of two pointers into the caller's own buffer rather than a
tree.

`platinum_json_open` validates the whole document once. Everything after that
happens inside a document already known to be well formed, so navigation cannot
hand back half a token.

Two string accessors exist because they differ in a way that matters.
`platinum_json_string` refuses a value that does not fit, which is what reading a
token or a DID needs. `platinum_json_string_truncating` clips at the last whole
decoded unit and is for text being displayed; it never emits half an escape
sequence. Never use the truncating form for an identifier.

`platinum_json_bool` accepts only `true` and `false`. A string reading "true" is
not a boolean, and coercing one would let a response decide for itself whether
the user has seen a notification.

Do not add cJSON or another JSON library to the Mac client. cJSON is C99 and not
part of the CodeWarrior-era target, and the Wolfram Mac OS 9 transport does not
build it, so depending on it makes the Mac client impossible to build for its
actual platform. Nothing under `macos9/` includes it now, and because CI compiles
every source against the SDK stubs, reaching for it again is a build failure
rather than something to notice later.

When the protocol needs more parsing, extend `json_min` and keep the bounds
explicit. Every entry point is bounded by a caller-supplied buffer and reports
overflow rather than truncating silently.

Read every member of a response before storing any of it. Assigning fields as
they are parsed, then inspecting those fields after the pairing struct has been
freed and zeroed, reports every malformed response as an allocation failure.

### Text outside MacRoman

The wire is UTF-8. `macos9/text_codec.c` converts it to MacRoman for the
Toolbox text stack, and a run of code points MacRoman cannot represent collapses
to one `PLATINUM_TEXT_PLACEHOLDER` (`?`): an emoji ZWJ sequence, a flag and a
CJK word are each one placeholder, not one per code point. That is deliberate,
not a gap to fill by emitting a `?` per code point or dropping the text. The
conversion is display-only; a composed post is converted to UTF-8 before it is
sent. The recorded route, and why Text Encoding Conversion Manager and a bundled
font are deferred, are in `docs/LANGUAGE_BOUNDARIES.md`.

### Hardware validation

When real Mac OS 9 hardware is available, validate:

- application launch;
- window/menu interaction;
- bridge configuration;
- pairing;
- TLS connection;
- timeline loading;
- pagination;
- posting;
- notification loading;
- sign-out/revocation;
- recovery from network failure;
- recovery from a bridge restart.

Do not describe emulator or modern-host testing as hardware validation. The QEMU layer in `docs/TESTING_MACOS9.md` is a separate, recorded layer: it proves a Mac OS 9 guest booted, drew the application and accepted synthetic QMP input. It does not prove timing, Open Transport networking or behaviour on real hardware, and it needs an owner-supplied installation image that is never committed. The guest test programs under `tools/macos9-qemu/guest/` (`PLATINUM_BUILD_EMU`) run the application over canned responses and probe QuickTime; CI builds them for PowerPC and never runs them.

---

## 14. Documentation

Keep these documents aligned:

- `README.md` — user-facing project overview and setup;
- `AGENTS.md` — engineering and agent guidance;
- `docs/BRIDGE_PROTOCOL.md` — wire protocol and security contract;
- `docs/UI_DESIGN.md` — native Classic Mac UI specification.

When changing an endpoint, request/response shape, pairing, authentication, minimum Wolfram version, Mac OS 9 build requirement or persistent state, update the relevant documentation in the same change.

Do not put generated citations, tool output or internal reasoning into repository Markdown.

---

## 15. Git workflow

<!-- flow:begin -->
## Unified flow (canonical: ewanc26/wolfram, docs/flow.md)

This block is byte-identical in every repo of the stack and is drift-checked by CI. Do not edit a copy; change it by PR to wolfram, then copy it out.

- Branch from main as `<type>/<slug>`. Types: feat fix docs ci chore refactor test perf build ui release (titles and commits also allow revert). Slug: lowercase `a-z 0-9 . _ -`.
- Commit subjects and PR titles are Conventional Commits: `type(scope): summary`. Keep commits focused. Never push an empty commit.
- Agent commits end with the `Co-Authored-By:` and `Claude-Session:` trailers the session supplies. PR descriptions use `.github/PULL_REQUEST_TEMPLATE.md` (What this changes, Verification, Docs) and end with the session link.
- Nothing goes straight to main. Branch, open a PR, wait for green CI, merge the PR with a rebase merge (never squash, never a merge commit). Required checks: `CI gate` and `flow / conventions`.
- A rebase merge lands every commit on main as written, so each commit stands alone: a conventional subject, builds, passes tests. Write review fixes as real conventional commits (`fix(scope): ...`), never "address review".
- Never force-push, so a PR branch is never rebased locally, and never merge main into a PR branch (a merge commit breaks the rebase merge; the flow check fails it). If a PR is behind or conflicted and GitHub can still rebase-merge it cleanly, merge it once CI is green on the current head. Otherwise cut a fresh branch from main, cherry-pick the commits, open a new PR linking the old one, and close the old one with a comment.
- Never merge red. Never force-push. Never skip, disable or delete a test to get green: read the job log, reproduce, fix the root cause, wait, repeat. A red main is fixed before anything else.
- Keep `CHANGELOG.md` current in every PR: a change outside docs/, .github/, test/, tests/ and *.md adds or edits a line under `## [Unreleased]` (Added, Changed, Fixed, Removed, Security), in the owner's voice, linking its PR or issue. A change no user can see says `Changelog: none — <reason>` in the PR body instead. `flow / changelog` enforces both, and that every tag has a section. Never hand-edit a released section; `tools/release.sh prepare` moves Unreleased.
- Update AGENTS.md, README and docs/ in the same PR as the change. AGENTS.md is imperative and exact; README and docs are user-facing prose.
- File issues through the forms in `.github/ISSUE_TEMPLATE/` (bug, enhancement, documentation, refactor, test, chore, parity gap, duplication, needs-owner); blank issues are off and security reports go through the private advisory link in `config.yml`. The forms are canonical in wolfram and drift-checked; only the area options differ per repo, and `python3 tools/repo_sync.py forms apply` writes them.
- Label every issue: exactly one kind (bug, enhancement, documentation, refactor, test, chore, question) and at least one `area: <x>`. The taxonomy is `.github/labels.yml` (canonical in wolfram, drift-checked as `flow / labels and metadata`); add a label there, never ad hoc. Repository description, homepage, topics and features are `.github/repo-metadata.yml`; the owner applies it with `tools/apply-repo-metadata.sh`, because agents cannot write repository metadata.
- State exactly what was verified and where (host, emulator, hardware). Never claim hardware you did not use.
- Releases go through the repo's own release script only, and only after every consumer in the stack has been verified against the change.
- Anything only the owner can supply (credentials, hardware results, money, irreversible actions): file an issue labelled `needs-owner` and move on.
- READMEs and logos follow `docs/house-style.md` (wolfram), checked by `flow / style`.
- No secrets in the repo or its CI. No Vercel. No registry publishing.
<!-- flow:end -->

Platinum-specific rules follow; the block above wins where they overlap.

Use feature branches and pull requests.

Keep commits atomic and use conventional commit messages, for example:

- `feat: add timeline screen`;
- `fix(macos9): handle truncated bridge responses`;
- `docs: document bridge pairing`;
- `refactor(bridge): isolate token store`.

Do not combine unrelated cleanup with a feature change.

Platinum's own checks, run by `tools/check-flow.sh` and the other scripts in
`tools/` in the `Flow and drift` job. Branch, title, body, commit and
merge-commit checks are Wolfram's (`flow / conventions`, `.github/workflows/flow.yml`).

- Merge PRs by rebase only, never squash or merge commit. Each commit must be a
  standalone conventional commit that builds and passes tests. Never merge
  `main` into a PR branch (the check fails on any merge commit) and never
  force-push; if a branch is behind or conflicted, cut a fresh branch from
  `main`, cherry-pick, open a new PR linking the old one, close the old one.
- Never commit to `main`. Branch, open a PR, merge only when `CI gate` is green
  (merge rule: by convention until the owner requires `CI gate` in branch
  protection; see CONTRIBUTING.md).
- PR bodies use the canonical template (What this changes, Verification, Docs)
  and say what the verification does not prove: a clean C89 job is not a
  CodeWarrior build and not Mac OS 9.
- Every `macos9/**/*.c` file is listed in the C89 job in `ci.yml` and named in
  section 3 of this file. Adding a source means editing both.
- The Wolfram ref pinned in `ci.yml` appears in README.md and this file. Bump
  all three together.
- A new job in `ci.yml` that should block merge goes in `gate.needs`.
- No release has been published: 0.3.1 and 0.4.0 are `Changelog-baseline`
  versions with no tag. Cutting a release is the owner's call. Never tag and
  never run `scripts/release.sh` without `--dry-run` unless the owner asks. No
  workflow may publish on its own: `release-check` only verifies a pushed tag.
  Every PR with a user-visible change adds an
  entry under Unreleased in `CHANGELOG.md` (Added, Changed, Fixed, Removed,
  Security; Repository for contributor-only changes), in the owner's voice,
  linking the PR. A PR with nothing user-visible says
  `Changelog: none — <reason>` in its body.
- Releases: tag `vX.Y.Z` after bumping `bridge/package.json` and adding a
  `CHANGELOG.md` section. `release-check` reads that version and calls Wolfram's
  reusable release check pinned to v0.57.0; it rejects a mismatch, a tag off
  `main`, a missing changelog section or a red `CI gate`. Publish nothing from CI.
- Feature status lives in `docs/parity.tsv`; `docs/PARITY.md` is generated from it
  with `tools/check-parity.sh --write`. A feature is `implemented` only with a
  file and string that exist in the code; otherwise it names an open issue. When
  you ship or file a feature, edit the row in the same PR. CI fails on a stale
  `PARITY.md`, a missing evidence string, or a closed issue still cited.
- Pairing has two halves. The Mac-to-bridge pairing (`/v1/pair`, `bridge/src/auth/pairing.ts`)
  is Platinum-specific because the Mac cannot do TLS; it is outside Wolfram's
  contract and stays. The bridge's own upstream sign-in is meant to go through a
  Wolfram OAuth node: `bridge/src/auth/oauth-node-pairing.ts` runs Wolfram's
  `oauth_pairing.h` parsers through the Node addon and
  `bridge/src/auth/oauth-node-pairing.test.ts` runs Wolfram's `oauth_pairing.json`
  vectors from `bridge/test/vectors/` through the addon, byte-identical to
  Wolfram's at the vector release pinned in ci.yml (CI diffs them). The
  begin/poll loop — transport, retry, timing — is Platinum glue and stays. It
  is not wired in yet (#75). Change behaviour in Wolfram first, then bump the
  addon pin.
- Updates: the bridge self-updates from this repository's GitHub releases via
  `bridge/src/update/` (`npm run update`). It is opt-in and confirmed, verifies
  the SHA-256 in `update.json` before unpacking, keeps `previous` for rollback,
  never restarts the bridge and never logs or sends a credential. Do not make it
  silent, do not add a registry publish, and never commit a private key (tests make a
  throwaway key in memory). The updater verifies `update.json.sig` against
  `bridge/src/update/update_key.ts` before parsing the manifest and refuses a
  missing or wrong signature; `.github/workflows/sign-release.yml` signs a
  published release with the secret `UPDATE_SIGNING_KEY`. The contract
  (`wf_update_parse_manifest`, `wf_update_compare_versions`,
  `wf_update_verify_signature`, `wf_sha256_buffer`) runs in Wolfram's C through
  the Node addon (`bridge/src/update/` is a thin adapter; the loader is
  `wolfram.ts` and `tools/build-addon.sh` builds the module). It runs Wolfram's
  vectors from `bridge/test/vectors/` (`update/`, `ed25519.json`) through the
  addon, and the copies must stay byte-identical to Wolfram's at the vector
  release pinned in ci.yml (CI diffs them). Change behaviour in Wolfram first,
  then reference the new release tag in ci.yml (pin, README and this file
  updated together). The Mac OS 9 transport now pins the same release; its
  `0.26.0` minimum remains a separate compatibility promise and is not raised
  as a side effect of an addon bump. `scripts/release.sh` is the
  only way to build the inputs and cut a release. See docs/AUTO_UPDATE.md.
- `docs/logo.svg` and `macos9/resources/icon.r` are generated by `tools/gen-art.py`
  from one shape; never edit them by hand, change the script and regenerate. The
  `.r` holds raw `data` resources only and must never include Apple headers or
  art. The Retro68 build compiles it into the application's resource fork
  (`add_application` in `macos9/CMakeLists.txt`); it has not been seen on Mac OS
  9, so the icon family and bundle are still unvalidated as icons until
  something runs there.
- Labels and repository metadata are code: `.github/labels.yml` and
  `.github/repo-metadata.yml`. Their `core` blocks are copied verbatim from
  Wolfram at the release pinned in `ci.yml`; Platinum adds only `area: <x>`
  labels under `local`. CI fails if the files drift from Wolfram's or the live
  labels drift from the file. Every issue gets exactly one kind label (bug,
  enhancement, documentation, refactor, test, chore, question) and at least one
  `area:` label. Live metadata is applied by the owner and only warned about
  until `enforce_live` is true.
- The SDK stubs must match the real Toolbox. `macos9/test/sdk-stubs/signatures.tsv`
  (from the Multiversal Interfaces, regenerated with `tools/gen-signatures.py`)
  is the reference and `tools/check-stubs.py` fails on a stub that differs. A
  difference is allowed only in `known-mismatches.txt`, which tracks #82 and
  only shrinks. When a source calls a stub that is listed there, fix the stub and
  the source against the real signature; never edit the table to fit the code.
  The table is not Apple's Universal Interfaces; say so when you rely on it.
- Shared logic belongs in Wolfram. `tools/check-flow.sh duplication` enforces it:
  no AT Protocol method string (NSID) anywhere under `macos9/` (the Mac speaks
  only the bridge protocol); a raw NSID under `bridge/src/` only in a file owned
  `port`; and every source listed in `tools/ownership.txt` with an owner
  (`platform`, `bridge`, `protocol`, or `port` naming its Wolfram issue or
  header) and a reason. Adding a source means adding its row. Before writing a
  `port`, check Wolfram for the capability and file an issue there if it is
  missing.
- Run `tools/check-flow.sh drift`, `tools/check-flow.sh duplication` and `tools/check-parity.sh` before pushing.

Rationale: the same rules are applied across the stack and the script is the
single copy, so local and CI behaviour cannot differ. Wolfram does not yet host
shared reusable workflows; if it does, replace the local copy rather than
forking it.

If a change crosses the Platinum/Wolfram boundary, keep the changes independently reviewable where practical.

Before opening or updating a pull request:

1. inspect the relevant diff;
2. run the applicable checks;
3. verify version/dependency changes;
4. update documentation;
5. check for accidental secrets or generated files.

Never claim a check was run when it was not.

---

## 16. Security-sensitive review checklist

Before merging a bridge or authentication change, verify:

- OAuth refresh credentials remain server-side;
- pairing codes are single-use;
- pairing codes expire;
- bridge tokens can be revoked;
- tokens are not logged;
- request bodies have sensible size limits;
- post text and other user-controlled values have appropriate bounds;
- OAuth callback/state validation remains intact;
- production OAuth uses an externally reachable HTTPS URL;
- no credentials or runtime session files are committed.

Before merging a Mac OS 9 transport change, verify:

- no blocking modern networking dependency was introduced;
- TLS remains delegated to macTLS;
- Open Transport remains the networking substrate;
- event-loop yielding is preserved;
- response sizes are bounded;
- malformed network input is handled safely.

---

## 17. Agent workflow

Before editing:

1. Read this file.
2. Read the README.
3. Inspect the relevant source, public headers and callers.
4. Inspect Wolfram when the change crosses the transport boundary.
5. Inspect `docs/BRIDGE_PROTOCOL.md` for protocol changes.
6. Inspect CI and build files when changing build inputs.
7. Check existing branches and pull requests when the task concerns ongoing work.

During editing:

- preserve the two-layer architecture;
- keep changes scoped;
- prefer existing abstractions;
- preserve C89/CodeWarrior compatibility on the Mac side;
- avoid unnecessary dependencies;
- update documentation alongside behavioural changes.

After editing:

- run the relevant checks;
- inspect the final diff;
- check for secrets and generated artifacts;
- update this file when architecture or constraints change.

Do not leave speculative compatibility APIs or dead abstractions behind.

---

## 18. Current state and roadmap

The current branch contains the first working bridge architecture and Mac-side bridge client.

### Completed

- Platinum Bridge Node.js service;
- AT Protocol OAuth integration;
- browser-assisted pairing;
- short-lived pairing codes;
- revocable bridge tokens;
- file-backed bridge state;
- bridge profile/timeline/notifications/post endpoints;
- Mac OS 9 bridge client API;
- persistent Classic Mac configuration;
- account session lifecycle and revocation handling;
- native event-driven application shell;
- initial Classic Mac UI layout and visual specification;
- interactive navigation and timeline selection;
- bounded timeline and notification paging (forty rows kept each);
- like and repost with undo (Post menu, `POST /v1/like` and `/v1/repost`);
- search for accounts and posts (`/v1/search/*`, Search window);
- posts lists (an author's posts, a feed) in the thread window, and clickable People rows for feeds, lists and accounts;
- People window for followers, following, likes and reposts;
- other people's profiles with follow state and the pinned post, and follow or unfollow;
- thread window around the selected post (`GET /v1/thread`, forty posts);
- thread mute and unmute from the Thread window (the native session first, bridge fallback);
- reply to the selected post (Post menu, `replyTo` on `POST /v1/post`);
- notifications marked seen on view, by the newest item's own timestamp;
- native TextEdit compose window and bridge-backed post submission;
- live Profile and Notifications windows;
- account Preferences and first-run/re-pairing UI;
- bounded MacRoman/UTF-8 text conversion;
- Wolfram Mac OS 9/Open Transport transport;
- macTLS integration;
- bridge protocol documentation;
- bridge CI;
- a deliberate single-placeholder fallback for text outside the MacRoman
  repertoire, with the route recorded in `docs/LANGUAGE_BOUNDARIES.md`.

### In progress

- converting text outside MacRoman into an installed script, beyond the
  deliberate placeholder;
- user-facing error handling;
- real hardware validation.

### Later

- richer post/thread interactions;
- media handling appropriate to Classic Mac constraints;
- local caching;
- accessibility and keyboard navigation polish;
- release packaging;
- installation/distribution documentation.

Do not expand the roadmap merely to mirror the modern Bluesky feature set. Prioritise a coherent native Mac OS 9 client.

Keep this section current as milestones are completed.

## File naming

Source files are named `<scope>/<atom>.<ext>`: the directory is the scope and the file is one atom. This applies to every language, with the language's own extension (for C, `.c` and `.h`; for C++, `.cpp` and `.hpp`).

<!-- allowed-agents -->
## Allowed agents

Only **Claude** (Anthropic) and **Mistral** (Mistral AI) may be used as coding agents in this repository. This rule supersedes any earlier agent-attribution guidance in this file. This limit keeps the repository's contributor list clean: every agent credited in a commit trailer appears as a contributor. It governs commit metadata only, so outside contributors may use any tool, as long as their commits credit only the agents listed here.

- Agent-assisted commits must credit only one of those agents:
  - `Co-Authored-By: Claude <noreply@anthropic.com>`
  - `Co-Authored-By: Mistral Vibe <vibe@mistral.ai>`
- Allowed agent footers are `🤖 Generated with [Claude Code](https://claude.com/claude-code)` and `🤖 Generated with [Mistral Vibe](https://mistral.ai)`.
- Do not add `Co-Authored-By:` trailers, `Generated with` footers, author names, or committer identities for any other agent or AI tool.
- Do not credit another agent in commit metadata.
