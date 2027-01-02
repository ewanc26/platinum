/*
 * application_avatars.c -- timeline avatars: when to fetch one, and how the
 * timeline draws it (docs/adr/0013). Only the native session has them: a bridge
 * post names its avatar by a bridge reference, which this path does not fetch.
 */

#include "application_internal.h"

#include "avatar_load.h"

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

void platinum_application_avatars_idle(platinum_application *app)
{
    if (app->avatar_http == NULL ||
        platinum_session_client(&app->session) == NULL)
        return;
    if (platinum_avatar_load_one(
            &app->avatars, app->avatar_http,
            platinum_timeline_posts(&app->timeline),
            (long)platinum_timeline_post_count(&app->timeline),
            app->ui.scroll_row,
            platinum_application_timeline_visible_rows(app), decode_avatar,
            app))
        platinum_application_invalidate(app);
}
