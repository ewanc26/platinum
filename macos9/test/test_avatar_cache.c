/*
 * test_avatar_cache.c -- host-side tests for the avatar cache: the state of each
 * reference, what it does with an answer, which slot gives way, and that every
 * picture it is given is released once. Not Classic Mac OS 9 validation.
 */

#include <stdio.h>
#include <string.h>

#include "avatar_cache.h"

static int failures;
static int checks;
static int released;

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void release(void *picture)
{
    (void)picture;
    released++;
}

/* Stands in for a decoded picture; the cache only holds the pointer. */
static char picture_a;

static void ref_name(char *out, int n)
{
    sprintf(out, "https://cdn.bsky.app/img/avatar/plain/did:plc:%d/bafy%d", n, n);
}

static void test_states(void)
{
    platinum_avatar_cache cache;

    released = 0;
    platinum_avatar_cache_init(&cache, release);
    check(platinum_avatar_lookup(&cache, "avatar/x") == NULL, "an unknown ref is not ready");
    check(platinum_avatar_want(&cache, "avatar/x") == 1, "the first want fetches");
    check(platinum_avatar_want(&cache, "avatar/x") == 0, "a pending ref is not fetched twice");
    check(platinum_avatar_lookup(&cache, "avatar/x") == NULL, "a pending ref is not ready");
    check(platinum_avatar_fulfil(&cache, "avatar/x", &picture_a) == 1, "an answer is taken");
    check(platinum_avatar_lookup(&cache, "avatar/x") == &picture_a, "the picture is the one sent");
    check(platinum_avatar_want(&cache, "avatar/x") == 0, "a ready ref is not fetched again");
    platinum_avatar_cache_dispose(&cache);
    check(released == 1, "dispose releases the picture once");
}

static void test_bad_answers(void)
{
    platinum_avatar_cache cache;

    released = 0;
    platinum_avatar_cache_init(&cache, release);
    check(platinum_avatar_want(&cache, "avatar/bad") == 1, "a ref is wanted once");
    check(platinum_avatar_fulfil(&cache, "avatar/bad", NULL) == 0, "a failure is not ready");
    check(platinum_avatar_lookup(&cache, "avatar/bad") == NULL, "a failed ref has no picture");
    check(platinum_avatar_want(&cache, "avatar/bad") == 0, "a failed ref is not refetched");
    check(platinum_avatar_fulfil(&cache, "avatar/never", &picture_a) == 0, "an unasked answer is refused");
    check(released == 1, "and its picture is released");
    platinum_avatar_cache_dispose(&cache);
    check(released == 1, "a failed slot has nothing to release");
}

static void test_refs_refused(void)
{
    platinum_avatar_cache cache;
    char long_ref[400];

    platinum_avatar_cache_init(&cache, release);
    check(platinum_avatar_want(&cache, NULL) == 0, "no ref is refused");
    check(platinum_avatar_want(&cache, "") == 0, "an empty ref is refused");
    memset(long_ref, 'a', sizeof(long_ref) - 1);
    long_ref[sizeof(long_ref) - 1] = '\0';
    check(platinum_avatar_want(&cache, long_ref) == 0, "an over-long ref is refused");
    long_ref[300] = '\0';
    check(platinum_avatar_want(&cache, long_ref) == 1, "a 300 character ref is kept");
    platinum_avatar_cache_dispose(&cache);
}

static void test_eviction(void)
{
    platinum_avatar_cache cache;
    char ref[PLATINUM_MEDIA_REF_MAX];
    int i;

    released = 0;
    platinum_avatar_cache_init(&cache, release);

    /* Fill every slot with a ready avatar, in order. */
    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        ref_name(ref, i);
        platinum_avatar_want(&cache, ref);
        platinum_avatar_fulfil(&cache, ref, &picture_a);
    }

    /* Using the first one makes the second the least recently used. */
    ref_name(ref, 0);
    check(platinum_avatar_lookup(&cache, ref) != NULL, "the first avatar is still there");

    ref_name(ref, PLATINUM_AVATAR_SLOTS);
    check(platinum_avatar_want(&cache, ref) == 1, "a new ref gets a slot by eviction");
    check(released == 1, "eviction releases the picture");
    ref_name(ref, 1);
    check(platinum_avatar_lookup(&cache, ref) == NULL, "the least recently used one went");
    ref_name(ref, 0);
    check(platinum_avatar_lookup(&cache, ref) != NULL, "a recently used one stayed");

    platinum_avatar_cache_dispose(&cache);
    check(released == PLATINUM_AVATAR_SLOTS, "every picture was released once");
}

static void test_pending_never_evicted(void)
{
    platinum_avatar_cache cache;
    char ref[PLATINUM_MEDIA_REF_MAX];
    int i;

    platinum_avatar_cache_init(&cache, release);

    /* Every slot is fetching, so nothing can be given up for a new reference. */
    for (i = 0; i < PLATINUM_AVATAR_SLOTS; i++) {
        ref_name(ref, i);
        check(platinum_avatar_want(&cache, ref) == 1, "each pending ref gets a slot");
    }
    ref_name(ref, PLATINUM_AVATAR_SLOTS);
    check(platinum_avatar_want(&cache, ref) == 0, "with every slot fetching, nothing is evicted");

    /* An answer frees its slot for the next reference to use. */
    ref_name(ref, 0);
    check(platinum_avatar_fulfil(&cache, ref, &picture_a) == 1, "one answer arrives");
    ref_name(ref, PLATINUM_AVATAR_SLOTS);
    check(platinum_avatar_want(&cache, ref) == 1, "a ready slot can now be given up");

    platinum_avatar_cache_dispose(&cache);
}

int main(void)
{
    test_states();
    test_bad_answers();
    test_refs_refused();
    test_eviction();
    test_pending_never_evicted();

    printf("avatar cache: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
