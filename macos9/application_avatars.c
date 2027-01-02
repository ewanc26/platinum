/*
 * application_avatars.c -- timeline avatars: when to fetch one, and how the
 * timeline draws it (docs/adr/0013). Only the native session has them: a bridge
 * post names its avatar by a bridge reference, which this path does not fetch.
 */

#include "application_internal.h"

#include <time.h>

#include "avatar_load.h"

/* How long to leave the network alone after a request gets no answer. */
#define AVATAR_BACKOFF_SECONDS 60

static void release_picture(void *picture)
{
    platinum_picture_dispose((platinum_picture *)picture);
}

static void *decode_avatar(void *userdata, const unsigned char *bytes,
                           long length)
{
    platinum_application *app = (platinum_application *)userdata;

    return platinum_qt_decode(&app->quicktime, bytes, length,
                              PLATINUM_AVATAR_WIDTH);
}

static void draw_avatar(void *userdata, const char *ref, WindowPtr window,
                        const Rect *box)
{
    platinum_application *app = (platinum_application *)userdata;

    platinum_picture_draw(
        (const platinum_picture *)platinum_avatar_lookup(&app->avatars, ref),
        window, box);
}

void platinum_application_avatars_init(platinum_application *app)
{
    platinum_avatar_cache_init(&app->avatars, release_picture);
    app->avatar_http = NULL;
    app->avatar_resume = 0;
    if (platinum_qt_load(&app->quicktime))
        app->avatar_http = wf_xrpc_client_new("https://cdn.bsky.app");
}

void platinum_application_avatars_dispose(platinum_application *app)
{
    platinum_avatar_cache_dispose(&app->avatars);
    if (app->avatar_http != NULL) {
        wf_xrpc_client_free(app->avatar_http);
        app->avatar_http = NULL;
    }
}

void platinum_application_avatars_bind(platinum_application *app)
{
    int shown = app->avatar_http != NULL &&
                platinum_session_client(&app->session) != NULL;

    app->ui.draw_avatar = shown ? draw_avatar : NULL;
    app->ui.avatar_userdata = app;
}

void platinum_application_avatars_retry(platinum_application *app)
{
    platinum_avatar_retry_failed(&app->avatars);
    app->avatar_resume = 0;
}

/* Redraw only the avatar column, so the rest of the window does not flash. */
static void invalidate_gutter(platinum_application *app)
{
    GrafPtr old_port;
    Rect gutter;

    gutter = app->layout.timeline;
    gutter.right = gutter.left + PLATINUM_AVATAR_WIDTH + 8;
    GetPort(&old_port);
    SetPort((GrafPtr)app->window);
    InvalRect(&gutter);
    SetPort(old_port);
}

void platinum_application_avatars_idle(platinum_application *app)
{
    int loaded;
    long wait;

    /* A fetch holds up input, so none is made while another window is being
     * used. */
    if (app->avatar_http == NULL || FrontWindow() != app->window ||
        platinum_session_client(&app->session) == NULL)
        return;
    /* A wait longer than the backoff means the clock was set back. */
    wait = app->avatar_resume - (long)time(NULL);
    if (wait > 0 && wait <= AVATAR_BACKOFF_SECONDS)
        return;
    loaded = platinum_avatar_load_one(
        &app->avatars, app->avatar_http,
        platinum_timeline_posts(&app->timeline),
        (long)platinum_timeline_post_count(&app->timeline),
        app->ui.scroll_row,
        platinum_application_timeline_visible_rows(app), decode_avatar, app);
    if (loaded == PLATINUM_AVATAR_LOAD_READY)
        invalidate_gutter(app);
    else if (loaded == PLATINUM_AVATAR_LOAD_OFFLINE)
        app->avatar_resume = (long)time(NULL) + AVATAR_BACKOFF_SECONDS;
}
