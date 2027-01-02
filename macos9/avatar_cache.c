#include "avatar_cache.h"

#include <string.h>

static void release_slot(platinum_avatar_cache *cache,
                         platinum_avatar_slot *slot)
{
    if (slot->picture != NULL && cache->release != NULL)
        cache->release(slot->picture);
    slot->picture = NULL;
    slot->ref[0] = '\0';
    slot->state = PLATINUM_AVATAR_EMPTY;
    slot->used = 0;
}

static int usable_ref(const char *ref)
{
    return ref != NULL && ref[0] != '\0' && strlen(ref) < PLATINUM_MEDIA_REF_MAX;
}

static platinum_avatar_slot *find_slot(platinum_avatar_cache *cache, const char *ref)
{
    int i;

    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        platinum_avatar_slot *slot = &cache->slots[i];

        if (slot->state != PLATINUM_AVATAR_EMPTY && strcmp(slot->ref, ref) == 0) {
            return slot;
        }
    }
    return NULL;
}

/* A slot for `ref`: an empty one if there is one, else the least recently used
 * slot that is not fetching. NULL when every slot is fetching. */
static platinum_avatar_slot *claim_slot(platinum_avatar_cache *cache, const char *ref)
{
    platinum_avatar_slot *victim = NULL;
    int i;

    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        platinum_avatar_slot *slot = &cache->slots[i];

        if (slot->state == PLATINUM_AVATAR_EMPTY) {
            victim = slot;
            break;
        }
        if (slot->state != PLATINUM_AVATAR_PENDING &&
            (victim == NULL || slot->used < victim->used)) {
            victim = slot;
        }
    }
    if (victim == NULL) {
        return NULL;
    }

    release_slot(cache, victim);
    strcpy(victim->ref, ref);
    victim->used = ++cache->tick;
    return victim;
}

void platinum_avatar_cache_init(platinum_avatar_cache *cache,
                                platinum_avatar_release_fn release)
{
    memset(cache, 0, sizeof(*cache));
    cache->release = release;
}

void platinum_avatar_cache_dispose(platinum_avatar_cache *cache)
{
    int i;

    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        release_slot(cache, &cache->slots[i]);
    }
    cache->tick = 0;
}

void *platinum_avatar_lookup(platinum_avatar_cache *cache, const char *ref)
{
    platinum_avatar_slot *slot;

    if (!usable_ref(ref)) {
        return NULL;
    }
    slot = find_slot(cache, ref);
    if (slot == NULL || slot->state != PLATINUM_AVATAR_READY) {
        return NULL;
    }
    slot->used = ++cache->tick;
    return slot->picture;
}

int platinum_avatar_want(platinum_avatar_cache *cache, const char *ref)
{
    platinum_avatar_slot *slot;

    if (!usable_ref(ref) || find_slot(cache, ref) != NULL) {
        return 0;
    }
    slot = claim_slot(cache, ref);
    if (slot == NULL) {
        return 0;
    }
    slot->state = PLATINUM_AVATAR_PENDING;
    return 1;
}

int platinum_avatar_fulfil(platinum_avatar_cache *cache, const char *ref,
                           void *picture)
{
    platinum_avatar_slot *slot;

    slot = usable_ref(ref) ? find_slot(cache, ref) : NULL;
    if (slot == NULL || slot->state != PLATINUM_AVATAR_PENDING) {
        if (picture != NULL && cache->release != NULL)
            cache->release(picture);
        return 0;
    }
    if (picture == NULL) {
        slot->state = PLATINUM_AVATAR_FAILED;
        return 0;
    }
    slot->picture = picture;
    slot->state = PLATINUM_AVATAR_READY;
    slot->used = ++cache->tick;
    return 1;
}

void platinum_avatar_forget(platinum_avatar_cache *cache, const char *ref)
{
    platinum_avatar_slot *slot;

    slot = usable_ref(ref) ? find_slot(cache, ref) : NULL;
    if (slot != NULL && slot->state == PLATINUM_AVATAR_PENDING)
        release_slot(cache, slot);
}

void platinum_avatar_retry_failed(platinum_avatar_cache *cache)
{
    int i;

    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        if (cache->slots[i].state == PLATINUM_AVATAR_FAILED)
            release_slot(cache, &cache->slots[i]);
    }
}
