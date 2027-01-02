/*
 * test_avatar_load.c -- host-side tests for the avatar fetch: which URL is
 * asked for, one fetch per call, and that a failure is not retried. The
 * transport is the Wolfram stub and the decoder is a fake.
 */

#include <stdio.h>
#include <string.h>

#include "avatar_load.h"
#include "wolfram_stub.h"

static int failures;
static int checks;
static int decodes;
static int refuse;
static char picture;

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void *decode(void *userdata, const unsigned char *bytes, long length)
{
    (void)userdata;
    (void)bytes;
    (void)length;
    decodes++;
    return refuse ? NULL : &picture;
}

static void release(void *p)
{
    (void)p;
}

static void test_urls(void)
{
    char url[PLATINUM_AVATAR_URL_MAX];
    const char *want = "https://cdn.bsky.app/img/avatar_thumbnail/plain/did:plc:a/bafy@jpeg";

    check(platinum_avatar_url("https://cdn.bsky.app/img/avatar/plain/did:plc:a/bafy", url, sizeof(url)) == 1 &&
          strcmp(url, want) == 0, "the AppView link becomes the JPEG thumbnail");
    check(platinum_avatar_url("https://cdn.bsky.app/img/avatar/plain/did:plc:a/bafy@jpeg", url, sizeof(url)) == 1 &&
          strcmp(url, want) == 0, "a JPEG suffix is not doubled");
    check(platinum_avatar_url(want, url, sizeof(url)) == 1 && strcmp(url, want) == 0,
          "a thumbnail link is kept");
    check(platinum_avatar_url("https://cdn.bsky.app/img/avatar/plain/did:plc:a/bafy@png", url, sizeof(url)) == 0,
          "only JPEG is asked for");
    check(platinum_avatar_url("https://cdn.bsky.app.evil.example/img/avatar/plain/d/b", url, sizeof(url)) == 0,
          "another host is refused");
    check(platinum_avatar_url("http://cdn.bsky.app/img/avatar/plain/d/b", url, sizeof(url)) == 0,
          "plain HTTP is refused");
    check(platinum_avatar_url("https://cdn.bsky.app/img/avatar/plain/../x", url, sizeof(url)) == 0,
          "dot segments are refused");
    check(platinum_avatar_url("avatar_thumbnail/plain/did:plc:a/bafy@jpeg", url, sizeof(url)) == 0,
          "a bridge reference is not a URL");
    check(platinum_avatar_url(want, url, 10) == 0 && url[0] == '\0', "no truncation");
    check(platinum_avatar_url(NULL, url, sizeof(url)) == 0, "no avatar");
    {
        /* The longest link a row keeps grows by "_thumbnail" and "@jpeg". */
        static const char stem[] = "https://cdn.bsky.app/img/avatar/plain/did:plc:a/";
        char link[PLATINUM_MEDIA_REF_MAX];

        memset(link, 'b', 300);
        link[300] = '\0';
        memcpy(link, stem, sizeof(stem) - 1);
        check(platinum_avatar_url(link, url, sizeof(url)) == 1 &&
                  strlen(url) == 315,
              "a 300 character link still makes a URL");
    }
}

static void test_load(void)
{
    static platinum_post_preview posts[3];
    platinum_avatar_cache cache;
    /* The stub transport never looks inside the client. */
    wf_xrpc_client *http = (wf_xrpc_client *)&cache;

    strcpy(posts[0].media.avatar, "https://cdn.bsky.app/img/avatar/plain/did:plc:a/one");
    strcpy(posts[1].media.avatar, "https://cdn.bsky.app/img/avatar/plain/did:plc:a/one");
    strcpy(posts[2].media.avatar, "https://cdn.bsky.app/img/avatar/plain/did:plc:a/two");
    platinum_avatar_cache_init(&cache, release);
    fake_status = 0;
    fake_body = "bytes";
    fake_call_count = 0;

    check(platinum_avatar_load_one(&cache, http, posts, 3, 0, 2, decode, NULL) == 1,
          "the first row's avatar arrives");
    check(fake_call_count == 1 && decodes == 1, "one fetch, one decode");
    check(strstr(last_url, "/avatar_thumbnail/plain/did:plc:a/one@jpeg") != NULL,
          "the thumbnail is fetched");
    check(last_max_response_bytes == (size_t)PLATINUM_AVATAR_MAX_BYTES, "the response is capped");
    check(platinum_avatar_load_one(&cache, http, posts, 3, 0, 2, decode, NULL) == 0 &&
          fake_call_count == 1, "a shared author is fetched once, and hidden rows not at all");

    refuse = 1;
    check(platinum_avatar_load_one(&cache, http, posts, 3, 2, 5, decode, NULL) == 0,
          "a decode failure gives no picture");
    check(fake_call_count == 2, "it was fetched");
    check(platinum_avatar_load_one(&cache, http, posts, 3, 2, 5, decode, NULL) == 0 &&
          fake_call_count == 2, "and is not asked for again");
    /* A request with no good answer backs off, and does not hold up the rows
     * after it. */
    platinum_avatar_retry_failed(&cache);
    strcpy(posts[1].media.avatar, "https://cdn.bsky.app/img/avatar/plain/did:plc:a/three");
    refuse = 0;
    fake_call_count = 0;
    fake_status = (int)WF_ERR_HTTP;
    fake_http_status = 503;
    check(platinum_avatar_load_one(&cache, http, posts, 3, 1, 2, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_OFFLINE && strstr(last_url, "/three@jpeg") != NULL,
          "a 503 is reported");
    fake_status = 0;
    check(platinum_avatar_load_one(&cache, http, posts, 3, 1, 2, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_READY && strstr(last_url, "/two@jpeg") != NULL,
          "the next call moves on to the next row's avatar");
    check(platinum_avatar_load_one(&cache, http, posts, 3, 1, 2, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_NOTHING && fake_call_count == 2,
          "and the failed one waits for a retry");
    fake_status = (int)WF_ERR_NETWORK;
    platinum_avatar_cache_dispose(&cache);
    check(platinum_avatar_load_one(&cache, http, posts, 3, 1, 2, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_OFFLINE, "no answer is reported");
    fake_status = 0;
    platinum_avatar_retry_failed(&cache);
    check(platinum_avatar_load_one(&cache, http, posts, 3, 1, 2, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_READY && strstr(last_url, "/three@jpeg") != NULL,
          "a retry asks for the failed one again");
    fake_status = (int)WF_ERR_HTTP;
    fake_http_status = 429;
    platinum_avatar_cache_dispose(&cache);
    check(platinum_avatar_load_one(&cache, http, posts, 3, 2, 1, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_OFFLINE, "a rate limit backs off");
    fake_http_status = 404;
    platinum_avatar_cache_dispose(&cache);
    fake_call_count = 0;
    check(platinum_avatar_load_one(&cache, http, posts, 3, 2, 1, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_NOTHING &&
          platinum_avatar_load_one(&cache, http, posts, 3, 2, 1, decode, NULL) ==
              PLATINUM_AVATAR_LOAD_NOTHING && fake_call_count == 1,
          "a 404 does not back off and is remembered");
    platinum_avatar_cache_dispose(&cache);
}

int main(void)
{
    test_urls();
    test_load();
    printf("avatar load: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
