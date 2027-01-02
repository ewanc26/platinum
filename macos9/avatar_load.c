/* avatar_load.c -- see avatar_load.h. */

#include "avatar_load.h"

#include <string.h>

static const char kAvatar[] = "https://cdn.bsky.app/img/avatar/";
static const char kThumbnail[] = "https://cdn.bsky.app/img/avatar_thumbnail/";

int platinum_avatar_url(const char *avatar, char *out, long capacity)
{
    const char *path;
    const char *suffix;
    size_t length;

    if (out == NULL || capacity <= 0)
        return 0;
    out[0] = '\0';
    if (avatar == NULL)
        return 0;
    if (strncmp(avatar, kAvatar, sizeof(kAvatar) - 1) == 0)
        path = avatar + sizeof(kAvatar) - 1;
    else if (strncmp(avatar, kThumbnail, sizeof(kThumbnail) - 1) == 0)
        path = avatar + sizeof(kThumbnail) - 1;
    else
        return 0;
    if (strncmp(path, "plain/", 6) != 0 || strchr(path, '?') != NULL ||
        strchr(path, '#') != NULL || strstr(path, "..") != NULL)
        return 0;

    suffix = strchr(path, '@');
    if (suffix != NULL && strcmp(suffix, "@jpeg") != 0)
        return 0;
    length = sizeof(kThumbnail) - 1 + strlen(path);
    if (suffix == NULL)
        length += 5;
    if (length >= (size_t)capacity)
        return 0;
    strcpy(out, kThumbnail);
    strcat(out, path);
    if (suffix == NULL)
        strcat(out, "@jpeg");
    return 1;
}

int platinum_avatar_load_one(platinum_avatar_cache *cache,
                             wf_xrpc_client *http,
                             const platinum_post_preview *posts,
                             long count, long first, long visible,
                             platinum_avatar_decode_fn decode,
                             void *userdata)
{
    char url[PLATINUM_AVATAR_URL_MAX];
    char ref[PLATINUM_MEDIA_REF_MAX];
    wf_response response;
    void *picture = NULL;
    wf_status status;
    long index;

    if (cache == NULL || http == NULL || posts == NULL || decode == NULL ||
        first < 0)
        return 0;

    for (index = first; index < count && index < first + visible; ++index) {
        if (!platinum_avatar_want(cache, posts[index].media.avatar))
            continue;
        /* The rows may be replaced while the fetch yields. */
        strcpy(ref, posts[index].media.avatar);
        if (platinum_avatar_url(ref, url, sizeof(url))) {
            memset(&response, 0, sizeof(response));
            status = wf_http_get_public(http, url, PLATINUM_AVATAR_MAX_BYTES,
                                        &response);
            if (status == WF_OK) {
                if (response.body != NULL && response.body_len > 0 &&
                    response.body_len <= PLATINUM_AVATAR_MAX_BYTES)
                    picture = decode(userdata,
                                     (const unsigned char *)response.body,
                                     (long)response.body_len);
            } else if (status != WF_ERR_HTTP || response.status < 400 ||
                       response.status >= 500 || response.status == 408 ||
                       response.status == 429) {
                /* Failed too, so the next call moves on to another. */
                wf_response_free(&response);
                (void)platinum_avatar_fulfil(cache, ref, NULL);
                return PLATINUM_AVATAR_LOAD_OFFLINE;
            }
            wf_response_free(&response);
        }
        return platinum_avatar_fulfil(cache, ref, picture);
    }
    return 0;
}
