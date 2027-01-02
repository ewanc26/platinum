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

/*
 * Fetch and decode at most one avatar that the rows `first` to
 * `first + visible - 1` still want. Returns 1 when a picture became ready, so
 * the caller should redraw. This is a network operation: call it from the event
 * loop when it is idle, never from drawing code.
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
