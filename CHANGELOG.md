# Changelog

Release tags are `vX.Y.Z` and must match `bridge/package.json`; the
`release-check` workflow refuses a tag that does not, or that has no section
here. Unreleased entries are grouped as Added, Changed, Fixed, Removed and
Security, plus Repository for changes only contributors see, and each links its
pull request.

## [Unreleased]

### Changed

- The Wolfram pin moves from v0.45.0 to v0.57.0, the newest Wolfram release, in CI, the release check and the flow check. ([#211](https://github.com/ewanc26/platinum/issues/211))

### Added

- Conversations now work without a paired bridge. The window lists, reads and sends chat through the Mac's own signed-in session, using your app password, which has to allow direct messages. If chat is refused and a bridge is paired with the same account, the bridge is used instead. Long messages are shortened rather than left out. Sending accented and other non-ASCII characters is also fixed, and messages no longer stay on screen after you sign out. It has been tested against a stand-in transport only, not a real account or a Mac. ([#244](https://github.com/ewanc26/platinum/pull/244))
- The C bridge now mutes and unmutes threads (`POST /v1/thread/mute`), so a Mac that falls back to it keeps Mute Thread. It finds the thread root from the post's own record, as the Node bridge does. Tested against a mock PDS, not a live one. ([#237](https://github.com/ewanc26/platinum/pull/237))
- The native timeline shows avatars. The Mac fetches each one from the Bluesky CDN as JPEG and decodes it with the QuickTime that Mac OS 9 ships, without the bridge. It has been tested against a fake QuickTime only and not yet run on a Mac. ([#232](https://github.com/ewanc26/platinum/pull/232))
- Posting, replying and quoting now go through the Mac's own signed-in session, so they work without a paired bridge. The post is written straight to your PDS with its links, mentions and hashtags marked, a reply keeps its thread root, a quote uses the AppView's copy of the post, and a reply gate is set under the post's own record key. The bridge still posts when nobody is signed in natively. ([#198](https://github.com/ewanc26/platinum/issues/198))
- Connection Status now checks the service you signed in to natively, not only the bridge: it asks that server's `describeServer` and shows its DID or why it failed, alongside the bridge's health when a bridge is paired. Signed in without a bridge, the window shows its lines instead of asking you to pair one. ([#199](https://github.com/ewanc26/platinum/issues/199))

### Fixed

- The Conversations window can show older conversations: an Older button above the list, when there are more. Command-R goes back to the newest. ([#262](https://github.com/ewanc26/platinum/pull/262))
- Refreshing or changing a window behind another one now repaints that window, not whichever was drawn last. ([#260](https://github.com/ewanc26/platinum/pull/260))
- Delete My Post now asks again if the selection has moved. The second choice used to delete whichever post was then selected. ([#261](https://github.com/ewanc26/platinum/pull/261))
- Cut, Copy, Paste and Select All now work in the text fields, through the clipboard other applications use. The password field is left out. ([#258](https://github.com/ewanc26/platinum/pull/258))
- Command-K, W, F and comma now work from the main window, and Command-Q while Sign In is in front. Closing a window leaves the one behind it in front, quitting no longer throws away an unsent reply or quote, and asking for another kind of search replaces the open Search window. ([#257](https://github.com/ewanc26/platinum/pull/257))
- The PowerPC application now asks for enough memory: 3 MB, and no less than 2.75 MB. With the old 1 MB, loading older posts and refreshing ran out of memory in an emulated Mac OS 9 guest. ([#255](https://github.com/ewanc26/platinum/pull/255))
- The main window now repaints after another window has closed, such as Sign In. Until then refreshing and moving the selection looked like they did nothing. ([#253](https://github.com/ewanc26/platinum/pull/253))
- Down on the last row now loads older posts, and Command-L, E, J, T and I now act on the selected post. Until then the keys did nothing; only the menus worked. ([#253](https://github.com/ewanc26/platinum/pull/253))
- The Add Muted Word menu item ends in an ellipsis, since it opens a window that asks for the word. ([#252](https://github.com/ewanc26/platinum/pull/252))
- Push buttons are drawn with rounded corners, as Mac OS buttons are, instead of as plain boxes. ([#252](https://github.com/ewanc26/platinum/pull/252))
- File > Close Window closes the front window. With Notifications, Thread, Profile and most other windows in front it quit Platinum instead. ([#252](https://github.com/ewanc26/platinum/pull/252))
- Text no longer overlaps or runs off the Mac's windows. The timeline's heading no longer prints over the first post, selecting a post no longer shifts its text, long names, handles and statuses are shortened, a long profile description wraps, "muted" and "blocked" no longer print on top of each other, conversation rows no longer collide, and Refresh and Post... respond where they are drawn. Tested on the host only, not on a Mac. ([#249](https://github.com/ewanc26/platinum/pull/249))
- A post that comes to more than 300 bytes once converted for the Mac, such as one with many decomposed accents, no longer shows as empty. The Mac shows as much as it holds and ends it with an ellipsis. ([#242](https://github.com/ewanc26/platinum/pull/242))
- The Conversations window now redraws. Its update and activate events were never passed to it, so it stayed blank after being covered, and the pending update was delivered again and again. ([#239](https://github.com/ewanc26/platinum/pull/239))
- Long posts no longer lose words in the Mac's timeline. Text was cut into 111-character lines, wider than a row, so the end of each line was never drawn. Posts now wrap at word breaks to the width of the timeline, the selected-post pane, the thread window and a pinned post, and end in an ellipsis where they do not fit. ([#235](https://github.com/ewanc26/platinum/pull/235))
- The Mac no longer drops an avatar or picture whose reference is longer than 191 characters. Both bridges serve references of up to 300. ([#234](https://github.com/ewanc26/platinum/pull/234))
- The native bridge's `/v1/profile` now sends your avatar, and other people's, as the Node bridge does. It had left the field out. ([#233](https://github.com/ewanc26/platinum/pull/233))
- Avatars and post images are no longer dropped. The AppView now links them without a format suffix, which both bridges refused; they now ask the CDN for JPEG. ([#231](https://github.com/ewanc26/platinum/pull/231))
- Muting and unmuting from the Profile window now call `app.bsky.graph.muteActor` and `unmuteActor`, the methods the lexicon defines. The `app.bsky.actor.mute` and `unmute` names the Mac used do not exist. ([#226](https://github.com/ewanc26/platinum/pull/226))
- The native bridge's `/v1/notifications` now returns valid JSON. No notification object in a page was closed, so a client could not read any non-empty reply. ([#228](https://github.com/ewanc26/platinum/pull/228))
- The native bridge now likes, reposts, follows, mutes, blocks, deletes posts and opens a saved feed or list through Wolfram instead of answering `500 bridge_error`. Each write reads the viewer state first and is a no-op when the state already matches, as the Node bridge does. Mock-PDS tests cover every route and run in CI. ([#196](https://github.com/ewanc26/platinum/issues/196))

### Security

- Signing out of a native session now ends it on the PDS: the Mac calls `com.atproto.server.deleteSession` with the refresh token before wiping it. The local sign-out still completes if the call fails, and Preferences says the server may not have heard. ([#197](https://github.com/ewanc26/platinum/issues/197))

### Changed

- The bridge builds with `@atproto/api` 0.32, TypeScript 7 and Node 26 type definitions. ([#182](https://github.com/ewanc26/platinum/pull/182), [#183](https://github.com/ewanc26/platinum/pull/183), [#184](https://github.com/ewanc26/platinum/pull/184), [#201](https://github.com/ewanc26/platinum/pull/201))

## [0.4.0]

Changelog-baseline: 0.4.0 — the version was bumped in #195 but never tagged or published.

### Added

- Text the Mac cannot show now draws as one deliberate placeholder instead of a `?` per code point: a run of characters outside MacRoman, including emoji, flags and Japanese, collapses to `PLATINUM_TEXT_PLACEHOLDER` so a post stays legible and never draws as garbage. The wire stays UTF-8 and the route is recorded in `docs/LANGUAGE_BOUNDARIES.md`; host tests cover the mapping, the collapsing, the bounds and malformed input. ([#188](https://github.com/ewanc26/platinum/issues/188))

- Deleting your own post uses the Mac's session first: the exact `app.bsky.feed.post` record is removed with `com.atproto.repo.deleteRecord`, falling back to the bridge only when there is no native client. The two-step confirmation remains, and a post in another repo is refused before any request. Host tests cover the request, ownership checks, malformed input, expired sessions and network failure. ([#177](https://github.com/ewanc26/platinum/pull/177))

- Account and post search are read by the Mac itself: `app.bsky.actor.searchActors` fills the People window and `app.bsky.feed.searchPosts` fills the posts list through the native session, falling back to the bridge otherwise. Both keep the 20-row pages, 40-row cap and cursor paging, and post results apply muted words best-effort the way feeds do. Host tests cover both queries, paging, the cap, filtering, malformed answers and failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- Follow, mute and block are written by the Mac itself: the Profile window creates and deletes `app.bsky.graph.follow` and `app.bsky.graph.block` records through `com.atproto.repo.createRecord` and `deleteRecord`, and calls `app.bsky.actor.mute` and `unmute`, falling back to the bridge when there is no native session. The exact follow and block record URIs from the AppView (or the create answer) are kept, so an undo deletes only that record; the block confirmation still asks twice. Host tests cover create, undo, record-URI retention, malformed answers and failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- Who Liked This and Who Reposted This are read by the Mac itself: the People window loads `app.bsky.feed.getLikes` and `app.bsky.feed.getRepostedBy` through the native session, falling back to the bridge otherwise. Both keep the People window's 20-row pages, 40-row cap and cursor paging. Host tests cover both methods, paging, the drop and the failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- An account's posts are read by the Mac itself: Show Author's Posts loads `app.bsky.feed.getAuthorFeed` through the native session with the bridge's `posts_no_replies` filter, falling back to the bridge otherwise. The posts list keeps its 20-row pages, 40-row cap, cursor paging and muted-word filtering. Host tests cover the filter, paging, the drop and the failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- Followers and following are read by the Mac itself: Show Followers and Show Following load `app.bsky.graph.getFollowers` and `app.bsky.graph.getFollows` through the native session, falling back to the bridge otherwise. Both keep the People window's 20-row pages, 40-row cap and cursor paging, and a clicked account opens through the native profile read first. Host tests cover both methods, paging, the drop and the failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- Saved Feeds and My Lists are read by the Mac itself: the Feeds window loads `savedFeedsPrefV2` (or the older `savedFeedsPref`) with `app.bsky.actor.getPreferences` and names the feeds through `app.bsky.feed.getFeedGenerators`, and My Lists loads the signed-in account's lists with `app.bsky.graph.getLists`, falling back to the bridge otherwise. Saved feeds keep the bridge's limit of 25 and are named eight at a time to stay within the query's parameter cap; lists ask for 50 and show at most 40. Opening a saved feed reads `app.bsky.feed.getFeed` and a list's members `app.bsky.graph.getList`, both with the same 20-row pages, 40-row cap, cursor paging and muted-word filtering. Host tests cover both preference shapes, the batching, the two paged lists, ordering and the failure paths. ([#177](https://github.com/ewanc26/platinum/pull/177))

- The Thread window can mute and unmute its thread: Post > Mute or Unmute Thread resolves the thread root from the open post's own record and calls `app.bsky.graph.muteThread` or `unmuteThread` through the Mac's native session, falling back to the bridge otherwise. The window and the status line change only after the service confirms, and a failure leaves both alone. Host tests cover the bridge route, the native root lookup and the failure paths. ([#143](https://github.com/ewanc26/platinum/issues/143))

- The muted-words screen reads and writes through the Mac's native session first: it loads `mutedWordsPref` from `app.bsky.actor.getPreferences` and saves changes with `putPreferences` as one read-modify-write, falling back to the bridge when there is no native session. Words keep their tag/content targets, exclude-following and expiry; a word that cannot be shown in MacRoman is left out, and removal matches the exact UTF-8 value. Host tests cover the serialiser, the round trip, add/remove and the failure paths. ([#174](https://github.com/ewanc26/platinum/pull/174))

- Profiles read through the Mac's native session first: the Profile window loads `app.bsky.actor.getProfile` with viewer follow state and the pinned post, falling back to the bridge otherwise. Follow, mute and block still go through the bridge. ([#172](https://github.com/ewanc26/platinum/pull/172))

- Threads open through the Mac's native session first: the Thread window reads `app.bsky.feed.getPostThread` with the native flatten and falls back to the bridge otherwise, the way the timeline and notifications already do. ([#171](https://github.com/ewanc26/platinum/pull/171))

- The native client flattens `app.bsky.feed.getPostThread` in C the way the bridge did: ancestors oldest first, the post at depth 0, replies depth-first, at most 40 posts, six reply levels and ten ancestors, with blocked and missing posts skipped. Host tests cover the order, focus, pruning and not-found paths. The Thread window still reads through the bridge. ([#170](https://github.com/ewanc26/platinum/pull/170))

- The native timeline filters itself with the account's muted words: the Mac reads `mutedWordsPref` from `app.bsky.actor.getPreferences` and skips matching posts on text, tag facets and follow state, the way the bridge did server-side. A preferences failure shows the page unfiltered. Host tests cover the prefs parse and the content, tag and failure paths. ([#169](https://github.com/ewanc26/platinum/pull/169))

- The app-password sign-in window follows the shared keyboard and state rules: Tab and Shift-Tab move through the handle, the password, Cancel and Sign In in drawing order, Return activates the focused button and signs in from a field, and Escape and Command-period cancel. While the account is resolved the window shows the loading panel, and on success it becomes the signed-in view — the handle, the server and which handle method found the account — with Close as the only stop; the password is wiped first. Host tests cover the focus and Return rules. ([#168](https://github.com/ewanc26/platinum/pull/168))

- Help menu items About Platinum and Platinum Help open local windows: the About box and a guide to the current shortcuts, account pairing and windows, with one Close button following the shared keyboard rules. Host tests cover the content and hit-testing. ([#165](https://github.com/ewanc26/platinum/pull/165))

- Likes and reposts now use the Mac's native AT Protocol session alongside the native timeline. Platinum creates `app.bsky.feed.like` and `app.bsky.feed.repost` records with UTC timestamps, retains the URIs AppView reports, and deletes only the signed-in account's exact interaction record when undone. Host tests cover create, undo, URI ownership checks and row-state updates. The bridge path remains for bridge-paired sessions. ([#159](https://github.com/ewanc26/platinum/pull/159))

- Thread, People, Conversations, Search, Notifications, the main timeline and Connection Status adopt the shared state panel (ADR 0012): a window with nothing to show draws the framed panel with its action button, and a window that already has rows keeps them and reports a failure on one line at the bottom. The panel's Sign In and Pair a Bridge open their own window and leave the current one open behind it. ([#161](https://github.com/ewanc26/platinum/pull/161))

- Every adopted window follows one keyboard rule (ADR 0012): Return activates the default action (the panel's button when a panel is showing), Escape and Command-period cancel or close, and Tab and Shift-Tab move focus in drawing order. ([#161](https://github.com/ewanc26/platinum/pull/161))

- The timeline and the notifications list say when the 40-row cap has dropped older rows, instead of losing them silently. ([#161](https://github.com/ewanc26/platinum/pull/161))

- A shared empty-and-state panel replaces bare error sentences: one framed panel with a title, wrapped message and an action button, laid out with the existing text and button helpers. Profile uses it first for the sign-in and bridge notices, with Sign In opening the app-password window and Pair a Bridge opening the pairing window; the other windows keep their existing status lines until they adopt it. Layout and wrapping are host-tested at 640x480 and 800x600 and at narrow and short sizes. ([#156](https://github.com/ewanc26/platinum/pull/156))

- The native client has a C89 muted-word matcher: the same rules as Wolfram and the bridge (whole words versus substrings, content and tag targets, exclude-following, expiry judged at a caller-supplied clock), with 39 host checks. It is not wired to the Muted Words screen yet, which still reads through the bridge. ([#156](https://github.com/ewanc26/platinum/pull/156))

- Notifications are fetched by the Mac itself: the window, Command-R and page-back go through `app.bsky.notification.listNotifications`, and opening or refreshing it marks the newest loaded item seen through `app.bsky.notification.updateSeen`. Paging, the 40-row cap and the seen mark keep the bridge's rules. ([#156](https://github.com/ewanc26/platinum/pull/156))

- A screen that still needs the bridge now says so instead of failing silently: "This screen still uses the bridge. Pair one under File > Pair Account." With no session it says "Sign in first: choose File > Sign In with App Password." `macos9/screen_state.c` decides and is host-tested; Profile, Thread, Search, Feeds and Lists, Conversations and Compose use it. ([#156](https://github.com/ewanc26/platinum/pull/156))

- The home timeline is fetched by the Mac itself: the window, Refresh and Load Older Posts go through the native session to `app.bsky.feed.getTimeline`, with the same 40-post cap, paging and failure rules as before. Likes and reposts still use the bridge. ([#156](https://github.com/ewanc26/platinum/pull/156))

- Signing in no longer needs a bridge address: File > Sign In with App Password asks for the handle and the app password, finds the account's own PDS from the handle, and signs in there. Preferences says which handle method found it (the handle's well-known document, or `resolveHandle` on the public AppView). The session is memory-only until Keychain persistence can be built, so a restart asks again. ([#156](https://github.com/ewanc26/platinum/pull/156))

### Changed

- Folded the checks every application window restated into one routine each: `platinum_application_selected_post()` for the selected row, a bridge gate per window kind (`people_bridge`, `profile_bridge`, `thread_bridge`) that opens the window only to show the screen-state notice, and one compose opener shared by Reply and Quote. No behaviour change; `jscpd --min-tokens 80 --min-lines 12` reports no clones across the application files. ([#173](https://github.com/ewanc26/platinum/pull/173))

- Folded the repeated window-handling blocks in `macos9/application.c` into one routine per window kind plus shared main-action and secondary-event forwarders, and the JSON string helpers in `macos9/json_min.c` into a single clipped-string helper. No behaviour change; `jscpd --min-tokens 80 --min-lines 12` over the two files now reports no clones. ([#166](https://github.com/ewanc26/platinum/pull/166))

- The bridge's port of Wolfram's OAuth node pairing contract now matches Wolfram's C driver. A 404 ends a pairing with the contract's message, other non-2xx replies are retried, and a zero or negative `expires_at` means no expiry. Sign-in does not use it yet; wiring it in is tracked in [#75](https://github.com/ewanc26/platinum/issues/75).

- Verified the Keychain question against the pinned Retro68 image: it ships no `Keychain.h`, `CarbonLib` or `KeychainLib`, so the refresh token cannot be persisted without an untested shim. ADR 0007 and `docs/research/2026-10-31-keychain-surface.md` record the check and the smallest shim that would unblock it. ([#156](https://github.com/ewanc26/platinum/pull/156))

- The app-password window has no bridge URL field any more; it is a handle field, a password field and Sign In. The plain-http warning went with the field, because every native request is https. ([#156](https://github.com/ewanc26/platinum/pull/156))

### Changed

- Release tag checks call Wolfram's reusable release-check workflow, pinned to v0.44.1. The bridge version is still read from `bridge/package.json`, but the tag/version/changelog, on-main and `CI gate` checks are shared rather than local. ([wolfram#232](https://github.com/ewanc26/wolfram/pull/232))

- CI builds and tests the native bridge in `native/`: it installs the C libraries, builds Wolfram's host library from a pinned commit and runs the C89 parts and the Wolfram-backed routes against a mock PDS. No job compiled `native/` before, so a header change could reach `main` without a build. ([#147](https://github.com/ewanc26/platinum/pull/147))

Releases are paused until I've run Platinum on Mac OS 9 ([#62](https://github.com/ewanc26/platinum/issues/62)). Every pull request that changes something you'd notice adds a line here.

### Added

- The timeline has a native data source: `app.bsky.feed.getTimeline` through the authenticated session client, with the AppView postView shape (text and timestamp from `record`, counts and `viewer` state from the view), the same 40-row cap and drop-from-the-front paging as the bridge path, and the same failure and empty-state messages. It is host-tested; the window still calls the bridge. ([#156](https://github.com/ewanc26/platinum/pull/156))

- The Mac client can find and sign in to an account's own PDS: the handle's HTTPS well-known document, a `resolveHandle` fallback, the DID document and its `#atproto_pds` endpoint, then `createSession` on the discovered server. The DID document must name the handle in `alsoKnownAs`, so a document for another account cannot be used. 37 host checks drive the request order, the fallbacks and the refusals through a scripted fetch; nothing calls it from the UI yet, so the bridge remains the runtime. Native networking is PowerPC-only (ADR 0010). ([#156](https://github.com/ewanc26/platinum/pull/156))

- The Mac client has the authenticated XRPC session layer: `createSession` with a wiped password scratch, authenticated GET and POST, one `refreshSession` and retry when the access token expires, and a save hook for the refresh material. 48 host checks drive success, refusal, refresh, failed refresh, a non-auth error and a malformed POST body through a scripted transport. No screen calls it yet, so the bridge remains the runtime. ([#156](https://github.com/ewanc26/platinum/pull/156))

- The Mac client has the first native AT Protocol core: https-only service bases, encoded XRPC URLs, `did:plc` and `did:web` resolution, and `createSession`/`refreshSession` parsing with expiry checks and token wiping. 148 host checks cover it. No screen uses it yet, so the bridge remains the runtime; the migration map and ADRs are in [docs/architecture/native-client-migration.md](docs/architecture/native-client-migration.md). ([#156](https://github.com/ewanc26/platinum/pull/156))

- The Mac target's test layers are written down and partly built: `macos9/test/test_ui.c` covers layout geometry, hit-testing, selection, scrolling and every keyboard shortcut on the host; a deterministic `PlatinumFixture` application (built only with `-DPLATINUM_BUILD_FIXTURE=ON`) draws fixture data through the production UI for a Mac OS 9 guest; and `tools/macos9-qemu/harness.py` boots that guest headlessly with QMP, sends keys and pointer events and captures screenshots. The runtime layer has not run here: no owner-supplied Mac OS 9 installation is present, and nothing is downloaded. See [docs/TESTING_MACOS9.md](docs/TESTING_MACOS9.md). ([#155](https://github.com/ewanc26/platinum/pull/155))
- The Mac client has a Conversations window: the direct-message list, the open conversation's messages, and a one-line composer with Send, an Older button for the next message page, Command-R to refresh and Command-O for older messages. `macos9/conversations_feed.c` is the protocol half and is host-tested against a mock PDS; `macos9/conversations.c` is the window, which has been compiled for Mac OS 9 but not run on it. Refs [#98](https://github.com/ewanc26/platinum/issues/98).
- The Mac client keeps avatars by reference in a bounded cache (`macos9/avatar_cache.c`): a reference is wanted once, fetched through the bridge, and parsed into a ready image, a failed one is not asked for again, and a fetch in progress is never evicted. Nothing draws an avatar yet. Refs [#32](https://github.com/ewanc26/platinum/issues/32).
- The TypeScript bridge serves the account's conversations, one conversation's messages and sending a message: `GET /v1/conversations`, `GET /v1/conversation?id=` and `POST /v1/conversation/message` now call the chat service through the account's PDS, with the same limits as the native bridge (1 to 50 rows, 20 by default, a bounded cursor, and at most 1000 characters in a message). Deleted messages are skipped and a conversation with nobody but the viewer is left out. Refs [#98](https://github.com/ewanc26/platinum/issues/98).

- The native C bridge (`native/bridge`) is a standalone HTTP/JSON service that serves `docs/BRIDGE_PROTOCOL.md` through Wolfram's typed calls, so the Mac client no longer needs Node behind it. Every dispatched route answers live: profile, publishing and reply gates, timeline and feeds, thread flattening, notifications, actor and post search, follows and engagement, conversations, and muted words. Its C89 route modules and Wolfram adapters are host-tested against a mock PDS; it has not run on Mac OS 9. Refs [#120](https://github.com/ewanc26/platinum/issues/120).

### Changed

- A muted-word write is read back through the bridge's own preferences reader: the test serves the `putPreferences` body as the next `getPreferences`, so the new word appears beside the stored one and a removal leaves the other word and the unrelated preference intact. It still does not prove a live PDS kept the write. ([#148](https://github.com/ewanc26/platinum/pull/148))

- The record/embed half of post shaping runs in Wolfram's C through the Node addon too: the display model of `post_display.h` (post text, createdAt, validated facets, image list, embed kind, external card, video, quote) fills the wire post, with the text bounds, image references and card host kept as bridge policy on top. An embed Wolfram's model cannot type — no or lying `$type` — shows nothing, as every real AppView response is typed anyway. CI builds the addon from a bumped pin. ([#135](https://github.com/ewanc26/platinum/pull/135))

- The bridge runs the parsers of the hosted OAuth node's pairing contract (Wolfram's `oauth_pairing.h`) in Wolfram's C through the Node addon too; the port under `bridge/src/auth/` is an adapter now, the begin/poll loop stays Platinum glue, and CI builds the addon from a bumped pin. ([#134](https://github.com/ewanc26/platinum/pull/134))

- The bridge runs its updater's contract — manifest parsing, version comparison, SHA-256 and Ed25519 verification — in Wolfram's C through Wolfram's Node addon, built in CI from a pinned Wolfram commit. The TypeScript ports under `bridge/src/update/` are thin adapters over it, and the bridge tests drive Wolfram's vectors through the C unchanged. ([#133](https://github.com/ewanc26/platinum/pull/133))

- The bridge writes its state files one at a time and atomically, and each write uses its own temporary file. Overlapping saves to the session, state and app-password stores no longer lose each other's updates. ([#117](https://github.com/ewanc26/platinum/issues/117))

- The bridge keeps its installations in memory with an index by token hash, so an authenticated request no longer scans `installations.json`. The file is still the store, and every write updates both. ([#116](https://github.com/ewanc26/platinum/issues/116))

- The bridge rewrites an installation's `lastUsedAt` at most once every ten minutes, not on every authenticated request. ([#116](https://github.com/ewanc26/platinum/issues/116))

- Document that C++ must remain outside the strict-C89 Mac OS 9 application target. ([#113](https://github.com/ewanc26/platinum/pull/113))

- Signing in needs the handle and password: the bridge reads the account's PDS from its DID document (`#atproto_pds`) and logs in there, so the host the account lives on no longer has to be typed. It falls back to the entered host when the document cannot be read. ([#112](https://github.com/ewanc26/platinum/pull/112))

- CI builds the Mac OS 9 sources against Wolfram v0.35.0 and checks the bridge's vectors against it (was v0.28.0). ([#107](https://github.com/ewanc26/platinum/pull/107), [#109](https://github.com/ewanc26/platinum/pull/109))

### Added

- The Mac client builds as a real Mac OS 9 application with Retro68: `macos9/CMakeLists.txt` compiles every source as strict C89, `tools/build-macos9.sh` builds 68k and PowerPC variants, and `.github/workflows/ci.yml` has a `macos9-build` job on the pinned Retro68 container image, with the job in the merge gate. CI links the test transport stub, because Open Transport and macTLS are not available there (#41), so the CI binary cannot reach the bridge and is not shippable. Nothing on the Mac uses the image encoder yet, and it has not run on Mac OS 9. ([#62](https://github.com/ewanc26/platinum/issues/62), [#131](https://github.com/ewanc26/platinum/pull/131))

- The Mac client has a C89 encoder for the image blob that produces the bridge's bytes for every image, median cut included. Host tests check it against the bridge's vectors and stored converter output, and a differential run matched the converter byte for byte on 3,180 generated images, 2,220 of which went through the median cut. Nothing on the Mac uses it yet, and it has not run on Mac OS 9. ([#120](https://github.com/ewanc26/platinum/issues/120))

- `scripts/release.sh --prerelease` publishes the GitHub release as a pre-release, which the bridge's updater does not offer as an update. The `RELEASES_PAUSED` marker is removed, so releases can go out again. ([#121](https://github.com/ewanc26/platinum/pull/121))

- The bridge now puts image references in its post JSON: `author.avatar` (the 128 px avatar), up to four `images` with their alt text, and a link `card` (address, title, host), on every post shape. They are references for `GET /v1/image`, never URLs, and only for images on the Bluesky CDN. The Mac client reads them into each post preview (`macos9/post_media.c`) but does not draw them yet. ([#106](https://github.com/ewanc26/platinum/pull/106))
- The bridge's updater checks a signature. Each release's `update.json` gets a detached Ed25519 signature, `update.json.sig`, made by a GitHub Actions job with a key that exists only as a repository secret, and the updater verifies it against the public key built in before it reads the manifest, refusing a release that has none or a wrong one. It runs Wolfram's Ed25519 vectors. No release has been cut with it, because releases are paused. [#49](https://github.com/ewanc26/platinum/issues/49)
- The Mac client can ask the bridge for an image, check the bitmap it gets back against the contract and turn it into a QuickDraw PixMap. No window draws one yet, and none of it has run on a Mac. [#102](https://github.com/ewanc26/platinum/pull/102)
- The bridge can turn an image into a small indexed-colour bitmap for the Mac to draw: `GET /v1/image`, JPEG and PNG in, at most 320 pixels wide, 16 or 256 colours, with the format written up in docs/IMAGES.md and pinned by test vectors. Nothing on the Mac draws one yet. [#100](https://github.com/ewanc26/platinum/pull/101)
- Help > Connection Status shows the bridge address, whether you're signed in, the bridge's health answer, the last failure and free memory. Closing New Post without sending keeps its text as a draft, and the next New Post puts it back. [#99](https://github.com/ewanc26/platinum/pull/99)
- Delete My Post (Post menu) deletes the selected post if it's yours. Choose it twice: the first time it only asks. The bridge refuses anyone else's post too. [#97](https://github.com/ewanc26/platinum/pull/97)
- File > Sign In with App Password... signs you in with a handle and an app password, if the bridge allows it. The password is typed into a masked box, wiped as soon as it's used, and the window warns when the bridge address is plain http. [#96](https://github.com/ewanc26/platinum/pull/96)
- Quote Post... (Post menu) opens the compose window as a quote of the selected post, and new posts and quotes have a "Who can reply" button that steps through Everyone, Nobody, People you mention, People you follow and Your followers. If the limit can't be set the post still goes out and I say so. [#95](https://github.com/ewanc26/platinum/pull/95)
- The bridge can post a quote of another post, and set who may reply to a new post (everyone, nobody, people you mention, follow, or who follow you). The Mac compose window can't ask for either yet. [#93](https://github.com/ewanc26/platinum/pull/94)
- View > Muted Words lists your muted words; Add Muted Word... and Remove Muted Word edit them. Posts matching one are hidden from the timeline, feeds and post search. [#92](https://github.com/ewanc26/platinum/pull/92)
- The bridge now hides posts matching your muted words from the timeline, feeds and post search, and can list, add and remove them. The Mac side can't manage them yet. [#90](https://github.com/ewanc26/platinum/pull/91)
- Mute or Unmute and Block or Unblock (Post menu) act on the account in the Profile window, which says in words whether you've muted or blocked them. Blocking asks first: choose it twice. [#89](https://github.com/ewanc26/platinum/pull/89)
- The bridge can mute and block an account, each idempotently, and another account's profile now says whether you've muted or blocked them. The Mac side isn't wired up yet. [#87](https://github.com/ewanc26/platinum/pull/88)
- Search Accounts and Search Posts (View menu; Command-F searches posts). Results open in the People window or the posts list, forty at a time. [#86](https://github.com/ewanc26/platinum/pull/86)
- Show Author's Posts, Saved Feeds and My Lists: an author's own posts, your saved feeds and your lists, all clickable and paged, with accounts in any list opening their profile. [#81](https://github.com/ewanc26/platinum/pull/81)
- The bridge can search accounts and posts, list your saved feeds and lists, and return a feed's posts or a list's members. The Mac side isn't wired up yet. [#80](https://github.com/ewanc26/platinum/pull/80)
- Who Liked This, Who Reposted This, Show Followers and Show Following (Post menu) open a People window listing the accounts, forty at a time. The bridge can list who liked or reposted a post. [#79](https://github.com/ewanc26/platinum/pull/79)
- Show Author's Profile (Post menu, Command-I) opens someone else's profile with their counts, whether you follow each other and their pinned post, and Follow or Unfollow (Command-Y) acts on it. [#78](https://github.com/ewanc26/platinum/pull/78)
- Show Thread (View menu, Command-T) opens the conversation around the selected post: what it replied to above, and the replies below, indented. I keep forty posts at most and say when some are left out. [#77](https://github.com/ewanc26/platinum/pull/77)
- The bridge can show anyone's profile (with whether you follow them, and their pinned post), list who someone follows and who follows them, return their own posts, and follow or unfollow, all idempotently. The Mac side isn't wired up yet. [#73](https://github.com/ewanc26/platinum/pull/74)
- Reply to the selected post from the Post menu (Command-J). The compose window says who you're replying to. [#71](https://github.com/ewanc26/platinum/pull/72)
- The bridge can return a post's thread as one flat list and post a reply to a specific post, working out the thread root itself. The Mac side isn't wired up yet. [#70](https://github.com/ewanc26/platinum/pull/70)
- The bridge can update itself from this repository's releases, when you ask it to: it checks the SHA-256 first, keeps the previous version for rollback, and never restarts itself. [#50](https://github.com/ewanc26/platinum/pull/50)
- You can sign in to the bridge with an app password instead of the browser, if the operator turns it on. Off by default, and the password is never stored or logged. [#55](https://github.com/ewanc26/platinum/pull/55)
- The timeline pages back: View > Load Older Posts, or Down Arrow on the last post. I keep forty posts at most. [#59](https://github.com/ewanc26/platinum/pull/59)
- Like, unlike, repost and undo a repost from the new Post menu (Command-L, Command-E). The bridge side is idempotent, so pressing twice does no harm. [#60](https://github.com/ewanc26/platinum/pull/60), [#61](https://github.com/ewanc26/platinum/pull/61)
- Opening Notifications marks them seen, up to the newest one shown, and the list pages back the same way the timeline does. [#64](https://github.com/ewanc26/platinum/pull/64)
- A logo, and a Mac icon family generated from the same shape (not yet built into an application). [#57](https://github.com/ewanc26/platinum/pull/57)

### Changed

- The Mac client no longer depends on cJSON; it reads the bridge's JSON with a small bounded C89 reader, and every Mac source compiles as strict C89 in CI. [#21](https://github.com/ewanc26/platinum/pull/21), [#23](https://github.com/ewanc26/platinum/pull/23)
- `/health` reports the bridge's real version instead of a stale one. [#50](https://github.com/ewanc26/platinum/pull/50)
- The README follows the layout the rest of the stack uses. [#57](https://github.com/ewanc26/platinum/pull/57)

### Fixed

- Group direct messages work: a message's sender is now carried from the chat service through the bridge and the native bridge to the Mac, so each message in a group is drawn under its own sender's name instead of every other participant collapsing into one anonymous "Them". Conversation handles are also no longer doubled to "@@handle" against a real bridge; the Mac host test fixture that hid that by feeding a handle without its "@" now matches the wire. ([#194](https://github.com/ewanc26/platinum/pull/194))
- The Mac client returned `overrunErr` from `platinum_compose_get_text`, a constant no real Mac OS 9 interface defines: the host stubs had it, so every host check stayed green and only the new Retro68 application build caught it. It returns `paramErr` now, and the stubs cannot invent constants any more — the arrow, page-up and page-down key codes the list windows navigate by are the standard KCHR character codes, and the stubs' event, mask and modifier values now match the Multiversal Interfaces the real toolchain ships. None of it has run on Mac OS 9. ([#131](https://github.com/ewanc26/platinum/pull/131))
- The very first save of the settings file would have failed on a real Mac: `FSMakeFSSpec` reports "not found" for a file that doesn't exist yet, and I treated that as an error, so pairing for the first time could not store its token. Saving now creates the file. Settings and drafts also share one file reader and writer now, and File > New Post no longer opens a second compose window on top of one that is already open. [#99](https://github.com/ewanc26/platinum/pull/99)
- The compose and pairing windows now call TextEdit the way the Toolbox defines it. They had been written against calls that don't exist (a nine-argument `TENew`, a `TEKey` that took a key map), so the 300-character and six-character limits couldn't have worked and the text read back included whatever sat after it in the handle. The limits are now enforced when you type. [#85](https://github.com/ewanc26/platinum/pull/85)
- Saving and loading the preferences file passed `FSWrite` and `FSRead` the buffer and the byte count the wrong way round, which on a real Mac would have used the count as the buffer. The Control Manager calls use the real names, and the stand-in constants for window parts, permissions and folder types now match the real ones. [#84](https://github.com/ewanc26/platinum/pull/84)
- Windows hilite and dim properly when they gain and lose focus, text fields stop blinking in background windows, and clicking a background window brings it forward instead of pressing whatever was under the pointer. [#53](https://github.com/ewanc26/platinum/pull/53)
- The application state no longer lives on the stack, which on a Classic Mac is small and fixed at launch. [#59](https://github.com/ewanc26/platinum/pull/59)
- `POST /v1/revoke` now goes through the same bearer check as every other `/v1` route. An unknown token gets `401 invalid_token` instead of `404`, and revoking no longer depends on the upstream session still restoring. ([#125](https://github.com/ewanc26/platinum/pull/125))

### Changed

- A check that the Mac SDK stand-ins match the real Toolbox signatures (from the Multiversal Interfaces), with the 60-odd that don't listed and tracked in #82. [#83](https://github.com/ewanc26/platinum/pull/83)
- A Node port of Wolfram's OAuth pairing contract, verified against Wolfram's shared vectors. It isn't used yet; wiring the bridge to a Wolfram OAuth node is tracked in #75. [#76](https://github.com/ewanc26/platinum/pull/76)
- Pull requests are checked by Wolfram's shared flow workflow (conventions, house style, drift), and the PR template and the agent flow rules are Wolfram's, byte for byte. The README's licence badge says licence. [#69](https://github.com/ewanc26/platinum/pull/69)
- The bridge's updater runs Wolfram's own version, checksum and manifest test vectors, and follows Wolfram's manifest rules exactly: notes are optional, upper-case hashes are accepted, and versions may carry build metadata. [#68](https://github.com/ewanc26/platinum/pull/68)
- The contribution flow is enforced in CI: conventional commits, a single `CI gate`, rebase-only merges, and a check that every Mac source is compiled. [#24](https://github.com/ewanc26/platinum/pull/24), [#54](https://github.com/ewanc26/platinum/pull/54)
- A parity table against Cobalt and Indigo, built from the code and checked in CI. [#44](https://github.com/ewanc26/platinum/pull/44)
- A guard that stops logic Wolfram owns being copied into the bridge or the Mac client. [#58](https://github.com/ewanc26/platinum/pull/58)
- A release dry run on every pull request, with real releases blocked while they're paused. [#63](https://github.com/ewanc26/platinum/pull/63)
- Labels and repository metadata as code, checked against Wolfram's. [#65](https://github.com/ewanc26/platinum/pull/65)

- The bridge, native bridge and Mac OS 9 CI jobs build Wolfram from the released v0.45.0 tag instead of three stale refs. The bridge's canonical vectors are unchanged, and its tests, native host tests and native route tests pass against the tag. ([#189](https://github.com/ewanc26/platinum/issues/189))

- Dependabot updates use the existing `area: bridge` and `area: ci` labels instead of three labels outside the canonical taxonomy. ([#191](https://github.com/ewanc26/platinum/pull/191))

## [0.3.1]

Changelog-baseline: 0.3.1 — the version bridge/package.json carried when releases were first gated; never tagged because releases are paused (#62).

The version `bridge/package.json` already carried when releases were first
gated. Earlier history is in git.
