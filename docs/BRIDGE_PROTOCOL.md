# Platinum Bridge Protocol

Platinum is deliberately split into two layers:

    Mac OS 9 / Platinum
            |
        HTTP + JSON
            |
      Platinum Bridge
            |
       AT Protocol
            |
        PDS / AppView

The Mac application never needs to implement modern OAuth, DPoP, TLS, DID
resolution or the full AT Protocol stack.

## Pairing

1. Open the bridge's /login?handle=... URL in a modern browser.
2. Complete AT Protocol OAuth.
3. The bridge displays a short-lived pairing code.
4. Platinum sends POST /v1/pair with {"code":"..."}.
5. The bridge returns protocol version 1, a bridge token, the account DID, and an installation ID.
6. Platinum stores the bridge token and uses it for authenticated requests.

The pairing code is single-use and expires after ten minutes. OAuth refresh
credentials remain on the bridge and are never sent to Mac OS 9.

## App-password sign-in

A separate path from OAuth, for accounts where browser pairing is not wanted.
It is **off by default**: the operator sets `PLATINUM_BRIDGE_ALLOW_APP_PASSWORD=1`,
because it means the bridge, and the Mac client on the way to it, handle an
app password. Over plain HTTP that password is readable on the network between
the Mac and the bridge; use it only over HTTPS or a network you trust.

`POST /v1/login/app-password` with `{"identifier":"handle","password":"app password","service":"https://bsky.social"}`
(`service` optional, public https hostnames only) returns exactly what
`/v1/pair` returns: `{protocol, token, did, installationId}`. The password is
held in memory for that one call and is never stored or logged; the PDS session
is kept on the bridge in `app-password-sessions.json` (mode 0600), and revoking
the token deletes it. Errors: `403 app_password_disabled`, `400 invalid_service`,
`400 invalid_request`, `401 invalid_credentials` (fixed text, no upstream
detail), `429 too_many_attempts` (five failures per client address per ten
minutes).

## Endpoints

GET /health
GET /client-metadata.json
GET /login?handle=...
POST /v1/pair
POST /v1/login/app-password
POST /v1/revoke
GET /v1/profile?actor=...
GET /v1/follows?actor=...&cursor=...
GET /v1/followers?actor=...&cursor=...
GET /v1/author-feed?actor=...&cursor=...
POST /v1/follow
POST /v1/mute
POST /v1/block
GET /v1/timeline?limit=20&cursor=...
GET /v1/notifications?limit=20&cursor=...
GET /v1/conversations?limit=20&cursor=...
GET /v1/conversation?id=...&limit=20&cursor=...
POST /v1/conversation/message
GET /v1/thread?uri=...
POST /v1/thread/mute
GET /v1/search/actors?q=...
GET /v1/search/posts?q=...
GET /v1/image?ref=...&w=...&depth=...
GET /v1/muted-words
POST /v1/muted-words
GET /v1/feeds
GET /v1/feed?uri=...
GET /v1/lists
GET /v1/list?uri=...
GET /v1/post/likes?uri=...&cursor=...
GET /v1/post/reposts?uri=...&cursor=...
POST /v1/post
POST /v1/post/delete
POST /v1/like
POST /v1/repost
POST /v1/notifications/seen

### Profile response

```json
{
  "did": "did:plc:...",
  "handle": "example.test",
  "displayName": "Example",
  "description": "A short biography.",
  "avatar": "avatar_thumbnail/plain/did:plc:.../bafkrei...@jpeg",
  "followersCount": 12,
  "followsCount": 34,
  "postsCount": 56
}
```

`avatar` is an image reference for `GET /v1/image`, and is absent when the
account has none the bridge would serve.

### Other people's profiles

`GET /v1/profile` with no `actor` is your own account. With `?actor=` (a handle
or a DID, never a URL) it is that account, and the response gains `following`
and `followedBy` (booleans, absent for your own profile) and `pinned`, the
pinned post in the timeline post shape if there is one. `404 actor_not_found`
for an account that doesn't exist; `400 invalid_actor` for something that is not
a handle or DID.

`GET /v1/follows` and `GET /v1/followers` take `actor`, `limit` and `cursor`
and return `{"actors":[{"did","handle","displayName"}],"cursor":"..."}`.
`GET /v1/author-feed` takes the same and returns the timeline response for that
account's own posts, replies left out.

`POST /v1/follow` with `{"did":"did:plc:...","on":true}` sets the follow state
idempotently: the bridge reads the current state first, so the Mac never holds
a follow record URI. Returns `{"did","on"}`.

`POST /v1/mute` and `POST /v1/block` take the same `{"did","on"}` body and are
idempotent in the same way. A mute is private to your account; a block is a
public record, and the bridge deletes it by looking up its key, so the Mac never
holds that either. Another account's profile gains `muted` and `blocking`
booleans (absent for your own). `404 actor_not_found` as for follow.

### Images

`GET /v1/image` returns a small indexed-colour bitmap, not an image file. The
format, the parameters and the errors are in [IMAGES.md](IMAGES.md).

### Muted words

The bridge applies your muted words before it builds a response, so the Mac never
downloads a post it would have to hide. It uses the SDK's own matcher, so
Bluesky's rules apply (whole-word for short words, tags, expiry, "exclude
following"). It filters the home timeline, a feed and post search; a page can
therefore come back with fewer posts than asked for, and `cursor` still moves on.
Threads, notifications and an author's own posts are left alone. If your
preferences can't be read the posts are shown unfiltered, not hidden. The list is
cached for a minute and re-read after any change here.

`GET /v1/muted-words` returns `{"words":[{"value","targets":["content","tag"]}]}`,
at most 100. `POST /v1/muted-words` with `{"value":"...","on":true}` adds (for
content and tags, everyone) or removes a word, idempotently and ignoring case.
`value` is 1 to 100 printable characters (`400 invalid_word`).

### Timeline response

Timeline responses contain only fields that the Classic Mac client needs:

```json
{
  "posts": [
    {
      "uri": "at://did:plc:.../app.bsky.feed.post/...",
      "cid": "bafy...",
      "author": {
        "did": "did:plc:...",
        "handle": "example.test",
        "displayName": "Example",
        "avatar": "avatar_thumbnail/plain/did:plc:.../bafkrei...@jpeg"
      },
      "text": "Hello from Platinum.",
      "createdAt": "2026-10-05T00:00:00.000Z",
      "likeCount": 4,
      "repostCount": 2,
      "replyCount": 1,
      "quoteCount": 0,
      "liked": false,
      "reposted": true,
      "images": [
        { "ref": "feed_thumbnail/plain/did:plc:.../bafkrei...@jpeg", "alt": "A grey heron." }
      ],
      "card": { "uri": "https://example.com/a", "title": "An article", "domain": "example.com" }
    }
  ],
  "cursor": "optional-next-cursor"
}
```

`author.avatar`, `images` and `card` are present only when the post has them. `author.avatar` and each image `ref` are image references for `GET /v1/image` ([IMAGES.md](IMAGES.md)), never URLs: the bridge only emits one for an image on the Bluesky CDN and drops the rest. A CDN link with no format suffix is asked for as JPEG (`@jpeg`), since the CDN otherwise answers with WebP. A reference is at most 300 characters. An avatar is always the 128 px kind. `images` has at most four entries, in order; `alt` is the author's description (at most 300 code points, empty if they gave none). `card` is a link card: `uri` is a web address (http or https, at most 300 characters), `title` at most 100 code points, `domain` the host to show under it. A record-with-media embed contributes its images and card; a quoted record contributes nothing here. The same fields appear on every post shape (a thread's posts, a profile's pinned post, an author feed).

The bridge deliberately does not expose raw feed-view embeds, reply views or AppView-specific extension fields. Clients should treat absent optional author fields as empty. Text fields are bounded by Unicode code point count so the bridge cannot split a UTF-16 surrogate pair when limiting native-client payloads.

### Notifications response

```json
{
  "notifications": [
    {
      "uri": "at://did:plc:.../app.bsky.feed.post/...",
      "cid": "bafy...",
      "author": {
        "did": "did:plc:...",
        "handle": "example.test",
        "displayName": "Example"
      },
      "reason": "like",
      "indexedAt": "2026-10-05T00:01:00.000Z",
      "isRead": true
    }
  ],
  "cursor": "optional-next-cursor"
}
```

`liked` and `reposted` say whether the signed-in account has liked or reposted
the post. The like and repost record URIs stay on the bridge.

### Marking notifications seen

`POST /v1/notifications/seen` with `{"seenAt":"2026-10-05T00:01:00.000Z"}` marks
everything up to that time as read. Send the `indexedAt` of the newest
notification you displayed, exactly as the bridge sent it, not the Mac's clock:
notifications that arrive after the list was fetched then stay unread. A time in
the future is clamped to the bridge's now. Returns `{"seenAt": "..."}`; `400
invalid_seen_at` for anything that is not an ISO 8601 timestamp.

### Conversations

`GET /v1/conversations` returns one row per direct-message conversation:

```json
{
  "conversations": [
    {
      "id": "...",
      "name": "Bob",
      "handle": "@bob.example",
      "avatar": "avatar_thumbnail/...",
      "group": false,
      "preview": "See you Saturday.",
      "unread": 2
    }
  ],
  "cursor": "..."
}
```

The other member names a one-to-one conversation; more than one other member is
a group, named `Group` with no handle or avatar. A conversation with nobody but
the viewer is left out. `limit` is 1 to 50, 20 by default. `cursor` pages the
list.

`GET /v1/conversation?id=` returns one page of messages, newest first:

```json
{
  "messages": [
    { "id": "...", "text": "Hello", "mine": false, "senderName": "Bob", "senderHandle": "@bob.example", "sentAt": "2026-10-01T09:00:00.000Z" }
  ],
  "cursor": "..."
}
```

`mine` is true for the signed-in account's own messages. `senderName` and
`senderHandle` name who sent a message — the sender's display name and their
handle with its `@` — and are left out when the chat service gave neither. A
one-to-one conversation has only one possible other sender, but a group has
several, and without these fields every other participant in a group reads as
the same anonymous sender. Handles in this protocol always carry their `@`;
a client must not add another one. Deleted messages are left out. `id` is
bounded to the characters the chat service uses; anything else is
`400 invalid_conversation`.

`POST /v1/conversation/message` with `{"convoId":"...","text":"..."}` sends a
message and returns the stored message in the shape above. Text is 1 to 1000
characters and must contain something other than spaces (`400 missing_text` or
`400 text_too_long`); an invalid conversation id is `400 invalid_conversation`.

### Thread

`GET /v1/thread?uri=at://...` returns one flat, bounded list so the Mac never
walks a reply tree: ancestors first (oldest at the top, negative `depth`), the
post asked for at `depth` 0, then replies depth-first with positive `depth`.
Each entry is a timeline post plus `depth`. At most 40 posts, 6 levels of
replies and 10 ancestors; `truncated` is true when anything was left out.
Blocked and deleted posts are skipped. `400 invalid_post_ref` for a uri that is
not an `app.bsky.feed.post` AT URI; `404 post_not_found` when the post is gone.

```json
{ "posts": [ { "uri": "at://...", "depth": -1, "text": "..." } ], "truncated": false }
```

`POST /v1/thread/mute` with `{"uri":"at://...","on":true}` mutes or unmutes
the thread the post belongs to. `uri` may name any post in the thread; the
bridge reads that post's record and uses its thread root (`reply.root.uri`, or
the post itself when it is top-level), so the Mac never walks the thread. It
returns `{"uri":"...","root":"at://...","on":true}`. A uri that is not an
`app.bsky.feed.post` AT URI or a missing boolean `on` is `400
invalid_post_ref`; a post that no longer exists is `404 post_not_found` and
nothing is written. Muting a thread is private and leaves no record.

### Search, feeds and lists

`GET /v1/search/actors?q=` returns the account list shape; `GET
/v1/search/posts?q=` returns the timeline shape. Both take `limit` and `cursor`.
`q` is 1 to 100 characters with no control characters (`400 invalid_query`).

`GET /v1/feeds` lists the account's saved custom feeds as
`{"items":[{"uri","name"}]}` (at most 25; the home timeline and lists are left
out). `GET /v1/feed?uri=` returns the timeline shape for one of them.
`GET /v1/lists` lists the account's own lists the same way and `GET
/v1/list?uri=` returns a list's members as an account list. A `uri` must be an
AT URI of the right collection (`400 invalid_uri`); a missing feed or list is
`404 not_found`.

### Who liked or reposted

`GET /v1/post/likes?uri=` and `GET /v1/post/reposts?uri=` take `limit` and
`cursor` and return the same account list as follows and followers:
`{"actors":[{"did","handle","displayName"}],"cursor":"..."}`. `400
invalid_post_ref` for a uri that is not an `app.bsky.feed.post` AT URI; `404
post_not_found` when the post is gone.

### Replying

`POST /v1/post` accepts an optional `"replyTo": {"uri": "...", "cid": "..."}`
naming the post being answered. The bridge reads that post's own record to find
the thread root, so the Mac never needs the root rule: a reply to a top-level
post uses it as both root and parent, and a reply to a reply keeps the original
root. Errors: `400 invalid_post_ref` for a malformed `replyTo`, `404
post_not_found` if the parent has gone.

### Quoting and reply gates

`POST /v1/post` also accepts `"quote": {"uri","cid"}` and `"replyGate"`. A quote
embeds the post; the bridge looks it up and uses its current cid rather than the
one sent, and writes nothing (`404 post_not_found`) if it has gone. A quote can
also be a reply. `replyGate` is `everyone` (the default, no record), `nobody`,
`mentioned`, `following` or `followers`, and is written as a separate threadgate
record after the post. It is refused (`400 invalid_reply_gate`) on a reply, or
with any other value. If the post lands and the gate does not, the post stands
and the reply carries `"replyGateApplied": false`; that field is absent
otherwise.

### Deleting your own post

`POST /v1/post/delete` with `{"uri":"at://..."}` deletes a post. The bridge
checks that the post's repo is your account before it makes any request, and
refuses anyone else's with `403 not_your_post`; `400 invalid_post_ref` for a
malformed uri. Deleting a post that is already gone is not an error. Returns
`{"uri","deleted":true}`.

### Like and repost

`POST /v1/like` and `POST /v1/repost` take `{"uri":"at://...","cid":"...","on":true}`
and set the state to `on`. They are idempotent: the bridge reads the current
state first, so sending `on` twice likes once, and undoing needs no record URI
from the client. The response is the state now and the count to display:

```json
{ "uri": "at://did:plc:.../app.bsky.feed.post/...", "on": true, "count": 5 }
```

The count is the AppView's count adjusted by this change, not a fresh read, so
it can lag other people's activity until the next refresh. Errors:
`400 invalid_post_ref` (the uri is not an `app.bsky.feed.post` AT URI, the cid
is not alphanumeric, or `on` is not a boolean) and `404 post_not_found` when
asked to like or repost a post that no longer exists.

### Post response

Post text is accepted as UTF-8. The native Classic Mac client converts its MacRoman TextEdit buffer to UTF-8 before submitting it and currently limits posts to 300 characters.

```json
{
  "uri": "at://did:plc:.../app.bsky.feed.post/...",
  "cid": "bafy..."
}
```

Authenticated endpoints use:

    Authorization: Bearer <bridge-token>

The protocol intentionally uses plain JSON. This keeps the classic Mac side
small and avoids requiring a complete AT Protocol implementation.

## Security

The bridge is trusted with the OAuth session. Platinum receives only a
revocable bridge token.

Do not expose an HTTP-only bridge to an untrusted network. For deployment,
put it behind HTTPS and an appropriate access boundary.

The initial implementation uses local file-backed state. Installation records contain a hashed token, account DID, creation time, last-used time, optional client metadata, and an optional revocation timestamp. The plaintext token is returned only when the installation is issued.

The protocol does not depend on that storage implementation, so a later database
or managed KV store can replace it.
