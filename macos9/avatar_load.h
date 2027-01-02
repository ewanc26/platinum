#ifndef PLATINUM_AVATAR_LOAD_H
#define PLATINUM_AVATAR_LOAD_H

#include <wolfram/xrpc.h>

#include "avatar_cache.h"
#include "timeline.h"

#ifdef __cplusplus
extern "C" {
#endif

/* A 128 px JPEG avatar from the CDN is about 6 KB. */
#define PLATINUM_AVATAR_MAX_BYTES 65536L
#define PLATINUM_AVATAR_URL_MAX 256

/*
 * The URL to fetch for an avatar, from the `author.avatar` of an AppView post:
 * the CDN's thumbnail, as JPEG (a link with no suffix is answered with WebP).
 * Returns 1, or 0 for anything else: another host, a bridge reference, another
 * format, or a URL that does not fit.
 */
int platinum_avatar_url(const char *avatar, char *out, long capacity);

/* Turns fetched bytes into a picture, or NULL. */
typedef void *(*platinum_avatar_decode_fn)(void *userdata,
                                           const unsigned char *bytes,
                                           long length);

enum {
    PLATINUM_AVATAR_LOAD_OFFLINE = -1, /* the request did not get an answer */
    PLATINUM_AVATAR_LOAD_NOTHING = 0,
    PLATINUM_AVATAR_LOAD_READY = 1     /* a picture is ready: redraw */
};

/*
 * Fetch and decode at most one avatar that the rows `first` to
 * `first + visible - 1` still want. Every failure is remembered until
 * platinum_avatar_retry_failed. A transport error, a 408, a 429 or a status that is not
 * 4xx also returns OFFLINE, so the caller can wait before the next fetch. This is a
 * network operation: call it from the event loop when it is idle, never from
 * drawing code.
 */
int platinum_avatar_load_one(platinum_avatar_cache *cache,
                             wf_xrpc_client *http,
                             const platinum_post_preview *posts,
                             long count, long first, long visible,
                             platinum_avatar_decode_fn decode,
                             void *userdata);

#ifdef __cplusplus
}
#endif

#endif
