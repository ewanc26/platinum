#ifndef PLATINUM_TIMELINE_H
#define PLATINUM_TIMELINE_H

#include "atproto_client.h"
#include "bridge_client.h"
#include "json_min.h"
#include "muted_words.h"
#include "post_media.h"
#include "text_codec.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Rows kept in memory, and rows asked for per request. Loading an older page
 * past the cap drops the newest rows from the front, so memory stays bounded
 * at MAX_POSTS previews, including their retained viewer record URIs. */
#define PLATINUM_TIMELINE_MAX_POSTS 40
#define PLATINUM_TIMELINE_PAGE 20
#define PLATINUM_TIMELINE_AUTHOR_MAX 64
#define PLATINUM_TIMELINE_HANDLE_MAX 64
#define PLATINUM_TIMELINE_TIME_MAX 32
#define PLATINUM_TIMELINE_CURSOR_MAX 255
#define PLATINUM_TIMELINE_STATUS_MAX 127

#define PLATINUM_TIMELINE_URI_SIZE 513

typedef struct platinum_post_preview {
    char uri[PLATINUM_TIMELINE_URI_SIZE];
    char cid[256];
    /* AppView viewer URIs let native actions undo these exact records. */
    char like_uri[513];
    char repost_uri[513];
    char author[PLATINUM_TIMELINE_AUTHOR_MAX];
    char handle[PLATINUM_TIMELINE_HANDLE_MAX];
    char time[PLATINUM_TIMELINE_TIME_MAX];
    /* The whole post text in MacRoman, wrapped to each window as it is drawn. */
    char text[PLATINUM_TEXT_MAX_CODEPOINTS + 1];
    long like_count;
    long repost_count;
    long reply_count;
    long quote_count;
    int liked;
    int reposted;
    /* Avatar, pictures and link card references, for the windows that draw
     * them. Empty for a post that has none. */
    platinum_post_media media;
} platinum_post_preview;

typedef struct platinum_timeline {
    platinum_post_preview posts[PLATINUM_TIMELINE_MAX_POSTS];
    unsigned short count;
    char cursor[PLATINUM_TIMELINE_CURSOR_MAX + 1];
    char status[PLATINUM_TIMELINE_STATUS_MAX + 1];
    int loading;
    /* The 40-row cap dropped rows from the front on the last page. */
    int capped;
} platinum_timeline;

/* Read one bridge post object (the timeline and thread item shape) into a
 * preview. Returns 0 for a post missing uri, cid or author.did. */
int platinum_timeline_parse_post(platinum_post_preview *post,
                                 platinum_json item);

/*
 * Read one AppView postView into a preview: the display fields come from
 * `record`, the counts from the view, and `viewer.like` / `viewer.repost`
 * decide the two flags. Needed because the AppView returns a postView, not the
 * flat post object the bridge sent. Returns 0 when uri, cid or author.did is
 * missing.
 */
int platinum_timeline_parse_view(platinum_post_preview *post,
                                 platinum_json item);

/* 1 when this AppView postView is hidden by `muted` (text, validated tag
 * facets, and following for exclude-following words). A view that cannot be
 * read is not muted; its parse decides whether it is shown. */
int platinum_timeline_view_is_muted(platinum_json post_view,
                                    const platinum_muted_list *muted);

void platinum_timeline_init(platinum_timeline *timeline);
wf_status platinum_timeline_refresh(platinum_timeline *timeline,
                                    platinum_bridge_client *bridge);
/*
 * Fetch the page after the current cursor and append it. On success `dropped`
 * is how many rows were removed from the front to stay within the cap, so the
 * caller can move its scroll position and selection by the same amount. On
 * failure the rows already loaded are kept and only the status changes.
 * Returns WF_ERR_INVALID_ARG when there is no older page.
 */
wf_status platinum_timeline_load_older(platinum_timeline *timeline,
                                       platinum_bridge_client *bridge,
                                       unsigned short *dropped);
int platinum_timeline_has_older(const platinum_timeline *timeline);

/* The native counterparts: same paging rules and status messages, with the
 * request issued through the authenticated session client instead of the
 * bridge. The page shape is app.bsky.feed.getTimeline's. */
wf_status platinum_timeline_refresh_native(platinum_timeline *timeline,
                                           platinum_atproto_client *client);
wf_status platinum_timeline_load_older_native(
    platinum_timeline *timeline, platinum_atproto_client *client,
    unsigned short *dropped);
/*
 * Native createRecord/deleteRecord path for likes and reposts. Interaction
 * URIs are retained per row so undo deletes only the record AppView reported.
 */
wf_status platinum_timeline_set_engagement_native(
    platinum_timeline *timeline, platinum_atproto_client *client,
    unsigned short index, int repost, int on);

/*
 * Set engagement through the bridge for the legacy paired-session path.
 */
wf_status platinum_timeline_set_engagement(platinum_timeline *timeline,
                                           platinum_bridge_client *bridge,
                                           unsigned short index,
                                           int repost,
                                           int on);
const platinum_post_preview *platinum_timeline_posts(
    const platinum_timeline *timeline);
unsigned short platinum_timeline_post_count(
    const platinum_timeline *timeline);
const char *platinum_timeline_status(const platinum_timeline *timeline);

/*
 * The two steps of deleting a post. `armed` holds PLATINUM_TIMELINE_URI_SIZE
 * bytes and starts empty. Returns 1, and empties it, when `uri` is the post it
 * already holds; otherwise holds `uri` and returns 0, so a choice made on one
 * post never deletes another.
 */
int platinum_post_confirm_delete(char *armed, const char *uri);

#ifdef __cplusplus
}
#endif

#endif
