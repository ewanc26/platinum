#ifndef PLATINUM_AVATAR_CACHE_H
#define PLATINUM_AVATAR_CACHE_H

#include "post_media.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Avatars for the timeline, kept by reference (a post's `author.avatar`). The
 * cache says whether a reference has been fetched and decoded, and holds the
 * decoded picture until something else needs the slot.
 *
 * This module does no network and no Toolbox calls: a picture is an opaque
 * pointer, freed with the callback given to init. That keeps the state machine
 * testable on a host.
 *
 * Slots are bounded. A slot that is fetching is never evicted, so an answer that
 * is on its way always finds its slot; among the others the least recently used
 * goes first.
 */

#define PLATINUM_AVATAR_SLOTS 24
#define PLATINUM_AVATAR_WIDTH 32

enum {
    PLATINUM_AVATAR_EMPTY = 0,
    PLATINUM_AVATAR_PENDING,  /* asked for; the answer has not come back */
    PLATINUM_AVATAR_READY,    /* decoded, and drawable */
    PLATINUM_AVATAR_FAILED    /* the fetch or the decode failed */
};

typedef void (*platinum_avatar_release_fn)(void *picture);

typedef struct platinum_avatar_slot {
    char ref[PLATINUM_MEDIA_REF_MAX];
    int state;
    unsigned long used; /* the tick of the last use, for eviction */
    void *picture;      /* owned when READY */
} platinum_avatar_slot;

typedef struct platinum_avatar_cache {
    platinum_avatar_slot slots[PLATINUM_AVATAR_SLOTS];
    unsigned long tick;
    platinum_avatar_release_fn release;
} platinum_avatar_cache;

void platinum_avatar_cache_init(platinum_avatar_cache *cache,
                                platinum_avatar_release_fn release);
void platinum_avatar_cache_dispose(platinum_avatar_cache *cache);

/* The picture for `ref` if it is ready, and NULL otherwise. Counts as a use. */
void *platinum_avatar_lookup(platinum_avatar_cache *cache, const char *ref);

/*
 * Note that `ref` is wanted. Returns 1 when the caller should fetch it now: the
 * reference now has a pending slot. Returns 0 when the reference is already
 * known in any state, is empty or too long, or no slot can be given to it.
 */
int platinum_avatar_want(platinum_avatar_cache *cache, const char *ref);

/*
 * The fetch for `ref` answered with `picture`, which the cache owns from here
 * on, whatever the outcome. Returns 1 when the slot is ready; 0, releasing the
 * picture, when `ref` was not pending. A NULL picture marks the slot failed.
 */
int platinum_avatar_fulfil(platinum_avatar_cache *cache, const char *ref,
                           void *picture);

/* Give up a pending slot without failing it, so `ref` can be asked for again. */
void platinum_avatar_forget(platinum_avatar_cache *cache, const char *ref);

/* Empty every failed slot, so those references are asked for again. */
void platinum_avatar_retry_failed(platinum_avatar_cache *cache);

#ifdef __cplusplus
}
#endif

#endif
