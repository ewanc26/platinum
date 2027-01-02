/* Opening and refreshing the windows: timeline, thread, profile, people, search and notifications. */

#include "application_internal.h"
#include "drawutil.h"

const char *platinum_application_bridge_notice(platinum_application *app)
{
    platinum_screen_state state;

    if (app == NULL)
        return NULL;
    state = platinum_screen_bridge_state(
        platinum_session_client(&app->session) != NULL,
        platinum_session_bridge(&app->session) != NULL);
    if (state == PLATINUM_SCREEN_READY)
        return NULL;
    return platinum_screen_state_text(state);
}

short platinum_application_selected_post(platinum_application *app)
{
    short index;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return -1;
    index = app->ui.selected_post;
    if (index < 0 || index >= (short)app->timeline.count)
        return -1;
    return index;
}

/*
 * The bridge each window view needs. With no bridge, or with a screen state
 * that has something to say, the window is opened only to show that notice
 * and NULL comes back; the caller then has nothing left to do. One per window
 * kind, because each window opens and reports in its own way.
 */
static platinum_bridge_client *people_bridge(platinum_application *app)
{
    platinum_bridge_client *bridge;
    const char *notice;

    bridge = platinum_session_bridge(&app->session);
    notice = platinum_application_bridge_notice(app);
    if (bridge == NULL || notice != NULL) {
        if (platinum_people_open(&app->people) == noErr) {
            platinum_people_set_status(&app->people,
                                       notice != NULL
                                           ? notice
                                           : "The bridge is unavailable.");
            SelectWindow(app->people.window);
        }
        return NULL;
    }
    return bridge;
}

static platinum_bridge_client *profile_bridge(platinum_application *app)
{
    platinum_bridge_client *bridge;
    const char *notice;

    bridge = platinum_session_bridge(&app->session);
    notice = platinum_application_bridge_notice(app);
    if (bridge == NULL || notice != NULL) {
        if (platinum_profile_open(&app->profile) == noErr) {
            platinum_profile_set_status(&app->profile,
                                        notice != NULL
                                            ? notice
                                            : "The bridge is unavailable.");
            SelectWindow(app->profile.window);
        }
        return NULL;
    }
    return bridge;
}

static platinum_bridge_client *thread_bridge(platinum_application *app)
{
    platinum_bridge_client *bridge;
    const char *notice;

    bridge = platinum_session_bridge(&app->session);
    notice = platinum_application_bridge_notice(app);
    if (bridge == NULL || notice != NULL) {
        if (platinum_thread_open(&app->thread) == noErr) {
            platinum_thread_set_status(&app->thread,
                                       notice != NULL
                                           ? notice
                                           : "The bridge is unavailable.");
            SelectWindow(app->thread.window);
        }
        return NULL;
    }
    return bridge;
}

void platinum_application_refresh_timeline(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;

    if (app == NULL)
        return;

    if (!platinum_session_is_paired(&app->session)) {
        platinum_timeline_init(&app->timeline);
        platinum_application_invalidate(app);
        return;
    }

    /* The native session first. The bridge is only a fallback while screens
     * that still depend on it have not migrated. */
    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);
    if (client == NULL && bridge == NULL) {
        platinum_timeline_init(&app->timeline);
        return;
    }

    app->ui.scroll_row = 0;
    app->ui.selected_post = 0;
    platinum_application_avatars_retry(app);
    status = client != NULL
                 ? platinum_timeline_refresh_native(&app->timeline, client)
                 : platinum_timeline_refresh(&app->timeline, bridge);
    platinum_application_recover_auth(app, status);
    if (app->timeline.count == 0) {
        app->ui.scroll_row = 0;
        app->ui.selected_post = 0;
    }

    platinum_application_relayout(app);
    platinum_scrollbar_set_range(
        &app->timeline_scrollbar,
        (short)app->timeline.count,
        platinum_application_timeline_visible_rows(app),
        app->ui.scroll_row);
    platinum_application_invalidate(app);
}

/* Open the selected post's author in the Profile window. */
/* Another account's profile. The native session first; the bridge is only
 * a fallback. Follow, mute and block writes still need the bridge. */
void platinum_application_show_author(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;
    short index;

    index = platinum_application_selected_post(app);
    if (index < 0)
        return;
    client = platinum_session_client(&app->session);
    bridge = client == NULL ? profile_bridge(app) : NULL;
    if (client == NULL && bridge == NULL)
        return;
    if (platinum_profile_open(&app->profile) != noErr)
        return;

    status = client != NULL
                 ? platinum_profile_load_native(&app->profile, client,
                                                app->timeline.posts[index].handle)
                 : platinum_profile_load(&app->profile, bridge,
                                         app->timeline.posts[index].handle);
    platinum_application_recover_auth(app, status);
    if (app->profile.window != NULL)
        platinum_window_invalidate(app->profile.window);
}

/* Likers, reposters (of the selected post) or followers, following (of the
 * account in the Profile window), in the shared People window. */
void platinum_application_show_people(platinum_application *app,
                                             int menu_item)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const char *route;
    const char *key;
    const char *value;
    const char *heading;
    wf_status status;
    short index;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;

    if (menu_item == 6 || menu_item == 7) {
        index = platinum_application_selected_post(app);
        if (index < 0)
            return;
        key = "uri";
        value = app->timeline.posts[index].uri;
        route = menu_item == 6 ? "/v1/post/likes" : "/v1/post/reposts";
        heading = menu_item == 6 ? "Liked by" : "Reposted by";
        client = platinum_session_client(&app->session);
        if (client != NULL) {
            if (platinum_people_open(&app->people) != noErr)
                return;
            status = menu_item == 6
                         ? platinum_people_likes_native(&app->people, client,
                                                        value, heading)
                         : platinum_people_reposts_native(&app->people, client,
                                                          value, heading);
        } else {
            bridge = people_bridge(app);
            if (bridge == NULL)
                return;
            status = platinum_people_load(&app->people, bridge, route, key,
                                          value, heading);
        }
    } else {
        /* The DID read exactly from the profile, not the clipped display copy. */
        if (app->profile.window == NULL || app->profile.target_did[0] == '\0')
            return;
        client = platinum_session_client(&app->session);
        if (client != NULL) {
            if (platinum_people_open(&app->people) != noErr)
                return;
            status = menu_item == 8
                         ? platinum_people_followers_native(
                               &app->people, client, app->profile.target_did,
                               "Followers of this account")
                         : platinum_people_follows_native(
                               &app->people, client, app->profile.target_did,
                               "Followed by this account");
        } else {
            bridge = people_bridge(app);
            if (bridge == NULL)
                return;
            key = "actor";
            value = app->profile.target_did;
            route = menu_item == 8 ? "/v1/followers" : "/v1/follows";
            heading = menu_item == 8 ? "Followers of this account"
                                     : "Followed by this account";
            status = platinum_people_load(&app->people, bridge, route, key,
                                          value, heading);
        }
    }

    platinum_application_recover_auth(app, status);
    if (app->people.window != NULL)
        platinum_window_invalidate(app->people.window);
}

void platinum_application_more_people(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    dropped = 0;
    client = platinum_session_client(&app->session);
    if (app->people.native_list) {
        /* `path` holds an AT URI now, so never hand it to the bridge. */
        if (client == NULL)
            return;
        status = platinum_named_list_more_native(&app->people, client,
                                                 &dropped);
    } else if (app->people.native_follows || app->people.native_engagement ||
               app->people.native_search) {
        /* `path` is a DID, handle, query or AT URI now, not a bridge route. */
        if (client == NULL)
            return;
        status = platinum_people_more_native(&app->people, client, &dropped);
    } else {
        bridge = platinum_session_bridge(&app->session);
        if (bridge == NULL)
            return;
        status = platinum_people_load_more(&app->people, bridge, &dropped);
    }
    platinum_application_recover_auth(app, status);
    if (status == WF_OK) {
        app->people.scroll_row -= (short)dropped;
        if (app->people.scroll_row < 0)
            app->people.scroll_row = 0;
        ++app->people.scroll_row;
    }
    if (app->people.window != NULL)
        platinum_window_invalidate(app->people.window);
}

/* Run the query typed in the Search window and show the results. */
void platinum_application_run_search(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const char *notice;
    char query[PLATINUM_SEARCH_MAX * 4 + 1];
    int posts;
    wf_status status;

    if (app == NULL || app->search.window == NULL)
        return;
    if (platinum_search_query(&app->search, query, sizeof(query)) < 0) {
        platinum_search_set_status(&app->search,
                                   "Type something to search for (100 characters at most).");
        return;
    }

    /* The native session first; the bridge is only a fallback. */
    if (app->search.mode == PLATINUM_SEARCH_WORD) {
        client = platinum_session_client(&app->session);
        if (client != NULL) {
            status = platinum_words_add_native(client, query);
            if (status == WF_ERR_STATE) {
                platinum_search_set_status(&app->search,
                                           "The word list is full (48 words).");
                return;
            }
            if (status != WF_OK) {
                platinum_search_set_status(&app->search,
                                           "The word could not be added.");
                platinum_application_recover_auth(app, status);
                return;
            }
            platinum_search_close(&app->search);
            platinum_application_show_words(app);
            return;
        }
    }

    client = platinum_session_client(&app->session);
    posts = app->search.mode == PLATINUM_SEARCH_POSTS;
    if (client != NULL) {
        platinum_search_close(&app->search);
        if (posts) {
            if (platinum_thread_open(&app->thread) != noErr)
                return;
            status = platinum_named_search_native(
                &app->thread, client, query, "Posts matching your search");
            platinum_application_recover_auth(app, status);
            if (app->thread.window != NULL)
                platinum_window_invalidate(app->thread.window);
        } else {
            if (platinum_people_open(&app->people) != noErr)
                return;
            status = platinum_people_search_native(
                &app->people, client, query,
                "Accounts matching your search (click one)");
            platinum_application_recover_auth(app, status);
            if (app->people.window != NULL)
                platinum_window_invalidate(app->people.window);
        }
        return;
    }

    bridge = platinum_session_bridge(&app->session);
    notice = platinum_application_bridge_notice(app);
    if (bridge == NULL || notice != NULL) {
        platinum_search_set_status(&app->search,
                                   notice != NULL
                                       ? notice
                                       : "The bridge is unavailable.");
        return;
    }

    if (app->search.mode == PLATINUM_SEARCH_WORD) {
        status = platinum_bridge_set_muted_word(bridge, query, 1);
        if (status != WF_OK) {
            platinum_search_set_status(&app->search,
                                       "The word could not be added.");
            platinum_application_recover_auth(app, status);
            return;
        }
        platinum_search_close(&app->search);
        platinum_application_show_words(app);
        return;
    }

    platinum_search_close(&app->search);

    if (posts) {
        if (platinum_thread_open(&app->thread) != noErr)
            return;
        status = platinum_thread_load_list(&app->thread, bridge,
                                           "/v1/search/posts", "q", query,
                                           "Posts matching your search");
        platinum_application_recover_auth(app, status);
        if (app->thread.window != NULL)
            platinum_window_invalidate(app->thread.window);
    } else {
        if (platinum_people_open(&app->people) != noErr)
            return;
        status = platinum_people_load(&app->people, bridge,
                                      "/v1/search/actors", "q", query,
                                      "Accounts matching your search (click one)");
        platinum_application_recover_auth(app, status);
        if (app->people.window != NULL)
            platinum_window_invalidate(app->people.window);
    }
}

/* Your muted words, in the People window. */
void platinum_application_show_words(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    /* The native session first; the bridge is only a fallback. */
    client = platinum_session_client(&app->session);
    if (client != NULL) {
        if (platinum_people_open(&app->people) != noErr)
            return;
        status = platinum_words_show_native(&app->people, client);
        platinum_application_recover_auth(app, status);
        if (app->people.window != NULL)
            platinum_window_invalidate(app->people.window);
        return;
    }
    bridge = people_bridge(app);
    if (bridge == NULL)
        return;
    status = platinum_people_load_kind(
        &app->people, bridge, PLATINUM_PEOPLE_WORDS, "/v1/muted-words", NULL,
        NULL, "Muted words (click one, then View > Remove Muted Word)");
    platinum_application_recover_auth(app, status);
    if (app->people.window != NULL)
        platinum_window_invalidate(app->people.window);
}

/* Remove the muted word selected in the People window. */
void platinum_application_remove_word(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const platinum_person *row;
    char word[sizeof(row->uri)];
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    row = platinum_people_selection(&app->people);
    if (app->people.window == NULL || app->people.kind != PLATINUM_PEOPLE_WORDS ||
        row == NULL || row->uri[0] == '\0') {
        if (app->people.window != NULL)
            platinum_people_set_status(
                &app->people, "Open Muted Words and click one first.");
        if (app->people.window != NULL)
            platinum_window_invalidate(app->people.window);
        return;
    }
    strcpy(word, row->uri);

    /* The native session first; the bridge is only a fallback. */
    client = platinum_session_client(&app->session);
    if (client != NULL) {
        status = platinum_words_remove_native(client, word);
        if (status != WF_OK) {
            platinum_people_set_status(
                &app->people, status == WF_ERR_NOT_FOUND
                                  ? "That word is no longer in the list."
                                  : "The word could not be removed.");
            platinum_application_recover_auth(app, status);
            if (app->people.window != NULL)
                platinum_window_invalidate(app->people.window);
            return;
        }
        platinum_application_show_words(app);
        return;
    }

    bridge = platinum_session_bridge(&app->session);
    if (bridge == NULL)
        return;
    status = platinum_bridge_set_muted_word(bridge, word, 0);
    if (status != WF_OK) {
        platinum_people_set_status(&app->people,
                                   "The word could not be removed.");
        platinum_application_recover_auth(app, status);
        if (app->people.window != NULL)
            platinum_window_invalidate(app->people.window);
        return;
    }
    platinum_application_show_words(app);
}

/* The author's own posts, in the posts list. */
void platinum_application_show_posts(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const char *handle;
    wf_status status;
    short index;

    index = platinum_application_selected_post(app);
    if (index < 0)
        return;
    handle = app->timeline.posts[index].handle;
    if (handle[0] == '@')
        ++handle;
    if (handle[0] == '\0')
        return;

    client = platinum_session_client(&app->session);
    if (client != NULL) {
        if (platinum_thread_open(&app->thread) != noErr)
            return;
        status = platinum_named_author_native(&app->thread, client, handle,
                                              "Posts by this author");
    } else {
        bridge = thread_bridge(app);
        if (bridge == NULL)
            return;
        status = platinum_thread_load_list(&app->thread, bridge,
                                           "/v1/author-feed", "actor", handle,
                                           "Posts by this author");
    }
    platinum_application_recover_auth(app, status);
    if (app->thread.window != NULL)
        platinum_window_invalidate(app->thread.window);
}

void platinum_application_more_posts(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    dropped = 0;
    client = platinum_session_client(&app->session);
    if (app->thread.native_feed) {
        /* `path` holds an AT URI or an account now, not a bridge route. */
        if (client == NULL)
            return;
        status = platinum_named_feed_more_native(&app->thread, client,
                                                 &dropped);
    } else {
        bridge = platinum_session_bridge(&app->session);
        if (bridge == NULL)
            return;
        status = platinum_thread_load_more(&app->thread, bridge, &dropped);
    }
    platinum_application_recover_auth(app, status);
    if (status == WF_OK) {
        app->thread.scroll_row -= (short)dropped;
        if (app->thread.scroll_row < 0)
            app->thread.scroll_row = 0;
        ++app->thread.scroll_row;
    }
    if (app->thread.window != NULL)
        platinum_window_invalidate(app->thread.window);
}

/* Saved feeds or the account's lists, as rows to click. */
void platinum_application_show_named(platinum_application *app,
                                            int kind)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const char *heading;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    if (kind != PLATINUM_PEOPLE_FEEDS && kind != PLATINUM_PEOPLE_LISTS)
        return;
    heading = kind == PLATINUM_PEOPLE_FEEDS ? "Saved feeds (click one)"
                                            : "My lists (click one)";

    /* The native session first; the bridge is the fallback. */
    client = platinum_session_client(&app->session);
    if (client != NULL) {
        if (platinum_people_open(&app->people) != noErr)
            return;
        status = kind == PLATINUM_PEOPLE_FEEDS
                     ? platinum_named_feeds_native(&app->people, client,
                                                   heading)
                     : platinum_named_lists_native(&app->people, client,
                                                   heading);
    } else {
        bridge = people_bridge(app);
        if (bridge == NULL)
            return;
        status = platinum_people_load_kind(
            &app->people, bridge, kind,
            kind == PLATINUM_PEOPLE_FEEDS ? "/v1/feeds" : "/v1/lists", NULL,
            NULL, heading);
    }
    platinum_application_recover_auth(app, status);
    if (app->people.window != NULL)
        platinum_window_invalidate(app->people.window);
}

/* A clicked row in the People window: open the account, feed or list. */
void platinum_application_open_person(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const platinum_person *row;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    row = platinum_people_selection(&app->people);
    if (row == NULL || row->uri[0] == '\0')
        return;
    if (app->people.kind == PLATINUM_PEOPLE_WORDS) {
        /* A click only selects the word. */
        return;
    }

    /* The native session first; the bridge is the fallback. */
    client = platinum_session_client(&app->session);
    bridge = platinum_session_bridge(&app->session);

    if (app->people.kind == PLATINUM_PEOPLE_FEEDS) {
        if (platinum_thread_open(&app->thread) != noErr)
            return;
        if (client != NULL)
            status = platinum_named_feed_native(&app->thread, client, row->uri,
                                                row->name);
        else if (bridge != NULL)
            status = platinum_thread_load_list(&app->thread, bridge,
                                               "/v1/feed", "uri", row->uri,
                                               row->name);
        else
            return;
        platinum_application_recover_auth(app, status);
        if (app->thread.window != NULL)
            platinum_window_invalidate(app->thread.window);
    } else if (app->people.kind == PLATINUM_PEOPLE_LISTS) {
        /* The list replaces what is in the window, so copy the name first. */
        char name[PLATINUM_PEOPLE_NAME_MAX];
        char uri[sizeof(row->uri)];

        strcpy(name, row->name);
        strcpy(uri, row->uri);
        if (client != NULL)
            status = platinum_named_list_native(&app->people, client, uri,
                                                name);
        else if (bridge != NULL)
            status = platinum_people_load_kind(
                &app->people, bridge, PLATINUM_PEOPLE_ACCOUNTS, "/v1/list",
                "uri", uri, name);
        else
            return;
        platinum_application_recover_auth(app, status);
        if (app->people.window != NULL)
            platinum_window_invalidate(app->people.window);
    } else {
        if (platinum_profile_open(&app->profile) != noErr)
            return;
        if (client != NULL)
            status = platinum_profile_load_native(&app->profile, client,
                                                  row->uri);
        else if (bridge != NULL)
            status = platinum_profile_load(&app->profile, bridge, row->uri);
        else
            return;
        platinum_application_recover_auth(app, status);
        if (app->profile.window != NULL)
            platinum_window_invalidate(app->profile.window);
    }
}

/* Follow or unfollow the account in the Profile window. */
void platinum_application_follow(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    client = platinum_session_client(&app->session);
    bridge = client == NULL ? platinum_session_bridge(&app->session) : NULL;
    if (client == NULL && bridge == NULL)
        return;
    if (app->profile.window == NULL || !app->profile.other) {
        if (app->profile.window != NULL)
            platinum_profile_set_status(
                &app->profile, "Open someone else's profile to follow them.");
        return;
    }

    status = client != NULL
                 ? platinum_profile_set_follow_native(
                       &app->profile, client, !app->profile.following)
                 : platinum_profile_set_follow(&app->profile, bridge,
                                               !app->profile.following);
    platinum_application_recover_auth(app, status);
    platinum_window_invalidate(app->profile.window);
}

/* Mute or block (or undo it) on the account in the Profile window. Muting is
 * private and undone the same way. Blocking is public, so the first request
 * only asks and the same request again within the window does it; any other
 * menu choice disarms it. Unblocking needs no second step. */
void platinum_application_relate(platinum_application *app, int kind)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;
    int on;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    client = platinum_session_client(&app->session);
    bridge = client == NULL ? platinum_session_bridge(&app->session) : NULL;
    if (client == NULL && bridge == NULL)
        return;
    if (app->profile.window == NULL || !app->profile.other) {
        if (app->profile.window != NULL)
            platinum_profile_set_status(
                &app->profile, "Open someone else's profile first.");
        return;
    }

    on = (kind == PLATINUM_RELATION_BLOCK) ? !app->profile.blocking
                                           : !app->profile.muted;
    if (kind == PLATINUM_RELATION_BLOCK && on && !app->profile.block_armed) {
        app->profile.block_armed = 1;
        platinum_profile_set_status(
            &app->profile,
            "Choose Block again to block them. Any other menu choice cancels.");
        return;
    }
    app->profile.block_armed = 0;

    status = client != NULL
                 ? platinum_profile_set_relation_native(&app->profile, client,
                                                        kind, on)
                 : platinum_profile_set_relation(&app->profile, bridge, kind,
                                                 on);
    platinum_application_recover_auth(app, status);
    platinum_window_invalidate(app->profile.window);
}

/* Open the thread around the selected post. The native session first; the
 * bridge is only a fallback while the window has not migrated. */
void platinum_application_show_thread(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;
    short index;

    index = platinum_application_selected_post(app);
    if (index < 0)
        return;
    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);
    if (client == NULL && bridge == NULL) {
        if (platinum_thread_open(&app->thread) == noErr) {
            platinum_thread_set_status(
                &app->thread,
                platinum_screen_state_text(PLATINUM_SCREEN_NEEDS_SIGN_IN));
            SelectWindow(app->thread.window);
        }
        return;
    }
    if (platinum_thread_open(&app->thread) != noErr)
        return;

    status = client != NULL
                 ? platinum_thread_load_native(&app->thread, client,
                                               app->timeline.posts[index].uri)
                 : platinum_thread_load(&app->thread, bridge,
                                        app->timeline.posts[index].uri);
    platinum_application_recover_auth(app, status);
    if (app->thread.window != NULL)
        platinum_window_invalidate(app->thread.window);
}

/* Mute or unmute the thread in the Thread window. The native session first;
 * the bridge is the fallback for a window loaded through it. The window's state
 * and the status line change only after the service confirms. */
void platinum_application_mute_thread(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;
    int on;

    if (app == NULL || app->thread.window == NULL)
        return;
    if (!app->thread.is_thread || app->thread.count == 0 ||
        app->thread.focus < 0 ||
        app->thread.focus >= (short)app->thread.count) {
        platinum_thread_set_status(&app->thread, "Open a thread first.");
        return;
    }

    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);
    if (client == NULL && bridge == NULL) {
        platinum_thread_set_status(
            &app->thread,
            platinum_screen_state_text(PLATINUM_SCREEN_NEEDS_SIGN_IN));
        return;
    }

    on = !app->thread.muted;
    status = client != NULL
                 ? platinum_thread_set_mute_native(&app->thread, client, on)
                 : platinum_thread_set_mute(&app->thread, bridge, on);
    platinum_application_recover_auth(app, status);
    platinum_application_invalidate(app);
}

/* Help > Connection Status. */
void platinum_application_open_diag(platinum_application *app)
{
    if (app == NULL)
        return;
    if (platinum_diagwin_open(&app->diagwin) != noErr)
        return;
    platinum_application_check_diag(app);
    SelectWindow(app->diagwin.window);
}

/* Help > About Platinum and Help > Platinum Help. The help text is local,
 * so unlike the other windows it needs no session or bridge notice. */
void platinum_application_open_help(platinum_application *app, short kind)
{
    if (app == NULL)
        return;
    if (platinum_help_open(&app->help, kind) != noErr)
        return;
    SelectWindow(app->help.window);
}

/* Take a fresh snapshot: ask the paired bridge for /health and the native
 * session's service for describeServer, and read what is known. The sign-in
 * panel shows only when neither is there to ask. Never puts a token anywhere;
 * only whether one is held. */
void platinum_application_check_diag(platinum_application *app)
{
    const platinum_config *config;
    platinum_bridge_client *bridge;
    platinum_atproto_client *client;

    if (app == NULL || app->diagwin.window == NULL)
        return;
    bridge = platinum_session_bridge(&app->session);
    client = platinum_session_client(&app->session);
    platinum_diagwin_set_status(&app->diagwin,
                                bridge == NULL && client == NULL
                                    ? platinum_application_bridge_notice(app)
                                    : NULL);
    config = platinum_session_config(&app->session);
    (void)platinum_diag_check(&app->diagwin.diag, bridge,
                              config != NULL ? config->bridge_url : NULL,
                              platinum_session_is_paired(&app->session),
                              client, app->last_error, (long)FreeMem());
    platinum_window_invalidate(app->diagwin.window);
}

void platinum_application_load_older(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    short old_count;
    wf_status status;

    if (app == NULL || !platinum_timeline_has_older(&app->timeline) ||
        !platinum_session_is_paired(&app->session))
        return;

    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);
    if (client == NULL && bridge == NULL)
        return;

    old_count = (short)app->timeline.count;
    status = client != NULL
                 ? platinum_timeline_load_older_native(&app->timeline, client,
                                                       &dropped)
                 : platinum_timeline_load_older(&app->timeline, bridge,
                                                &dropped);
    platinum_application_recover_auth(app, status);

    if (status == WF_OK) {
        /* Rows dropped from the front shift everything up; keep the reader on
         * the same post, then move to the first new one. */
        app->ui.scroll_row -= (short)dropped;
        app->ui.selected_post -= (short)dropped;
        if (app->ui.scroll_row < 0)
            app->ui.scroll_row = 0;
        if (app->ui.selected_post < 0)
            app->ui.selected_post = 0;
        if ((short)app->timeline.count > old_count - (short)dropped)
            app->ui.selected_post = old_count - (short)dropped;
        {
            short visible = platinum_application_timeline_visible_rows(app);
            if (app->ui.selected_post >= app->ui.scroll_row + visible)
                app->ui.scroll_row = app->ui.selected_post - visible + 1;
        }
    }

    platinum_application_relayout(app);
    platinum_application_invalidate(app);
}

void platinum_application_open_profile(platinum_application *app)
{
    if (app == NULL)
        return;

    if (!platinum_session_is_paired(&app->session)) {
        platinum_profile_set_status(&app->profile,
                                    "Pair an account before viewing Profile.");
        return;
    }

    if (platinum_profile_open(&app->profile) != noErr)
        return;

    {
        platinum_atproto_client *client;
        platinum_bridge_client *bridge2;
        wf_status status;

        client = platinum_session_client(&app->session);
        bridge2 = client != NULL ? NULL : platinum_session_bridge(&app->session);
        if (client == NULL && bridge2 == NULL) {
            platinum_profile_set_status(
                &app->profile,
                platinum_screen_state_text(PLATINUM_SCREEN_NEEDS_SIGN_IN));
            SelectWindow(app->profile.window);
            return;
        }
        status = client != NULL
                     ? platinum_profile_refresh_native(&app->profile, client)
                     : platinum_profile_refresh(&app->profile, bridge2);
        platinum_application_recover_auth(app, status);
    }
}

void platinum_application_open_notifications(platinum_application *app)
{
    if (app == NULL)
        return;

    if (!platinum_session_is_paired(&app->session)) {
        platinum_notifications_init(&app->notifications);
        platinum_application_invalidate(app);
        return;
    }

    if (platinum_notifications_open(&app->notifications) != noErr)
        return;

    if (platinum_session_client(&app->session) == NULL &&
        platinum_session_bridge(&app->session) == NULL) {
        platinum_notifications_set_status(
            &app->notifications,
            platinum_screen_state_text(PLATINUM_SCREEN_NEEDS_SIGN_IN));
        SelectWindow(app->notifications.window);
        return;
    }

    platinum_application_refresh_notifications(app);
}

void platinum_application_older_notifications(
    platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    wf_status status;

    if (app == NULL || !platinum_session_is_paired(&app->session))
        return;
    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);

    status = client != NULL
                 ? platinum_notifications_load_older_native(
                       &app->notifications, client, &dropped)
                 : platinum_notifications_load_older(&app->notifications,
                                                     bridge, &dropped);
    platinum_application_recover_auth(app, status);
    if (status == WF_OK) {
        /* Keep the same rows on screen, then step onto the first new one. */
        app->notifications.scroll_row -= (short)dropped;
        if (app->notifications.scroll_row < 0)
            app->notifications.scroll_row = 0;
        ++app->notifications.scroll_row;
    }
    if (app->notifications.window != NULL)
        platinum_window_invalidate(app->notifications.window);
}

void platinum_application_refresh_notifications(
    platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;

    if (app == NULL)
        return;

    if (!platinum_session_is_paired(&app->session)) {
        platinum_notifications_init(&app->notifications);
        return;
    }

    client = platinum_session_client(&app->session);
    bridge = client != NULL ? NULL : platinum_session_bridge(&app->session);

    {
        wf_status status;

        status = WF_ERR_INVALID_ARG;
        if (client != NULL) {
            status = platinum_notifications_refresh_native(&app->notifications,
                                                           client);
            platinum_application_recover_auth(app, status);
            /* Opening or refreshing the window is reading it. A failure to
             * mark seen is not worth an error: the next refresh tries again. */
            if (status == WF_OK)
                (void)platinum_notifications_mark_seen_native(
                    &app->notifications, client);
        } else if (bridge != NULL) {
            status = platinum_notifications_refresh(&app->notifications,
                                                    bridge);
            platinum_application_recover_auth(app, status);
            if (status == WF_OK)
                (void)platinum_notifications_mark_seen(&app->notifications,
                                                       bridge);
        }
    }
    if (app->notifications.window != NULL)
        platinum_window_invalidate(app->notifications.window);
}

/* Conversations: the list, the open conversation and its composer. */

/* The native session first. The bridge when nobody is signed in, or when the
 * session was refused chat and the same account has a paired bridge. */
static int chat_route(platinum_application *app,
                      platinum_atproto_client **client,
                      platinum_bridge_client **bridge)
{
    *client = platinum_session_client(&app->session);
    *bridge = platinum_session_bridge(&app->session);
    if (app->conversations.native_refused &&
        platinum_session_bridge_same_account(&app->session) != NULL)
        *client = NULL;
    if (*client != NULL)
        *bridge = NULL;
    return *client != NULL || *bridge != NULL;
}

/* 1 when a refused native read should be made again through the bridge. A
 * send is never repeated: the next one takes the bridge. */
static int chat_refused(platinum_application *app,
                        platinum_atproto_client *client, wf_status status)
{
    if (client == NULL || status != WF_ERR_PERMISSION)
        return 0;
    app->conversations.native_refused = 1;
    return platinum_session_bridge_same_account(&app->session) != NULL;
}

/* A stale bridge pairing must not end a native session that still works: the
 * window's status already says to pair again. */
static void chat_recover(platinum_application *app, wf_status status)
{
    if (status == WF_ERR_AUTH && app->conversations.native_refused &&
        platinum_session_bridge_same_account(&app->session) != NULL)
        return;
    platinum_application_recover_auth(app, status);
}

void platinum_application_open_conversations(platinum_application *app)
{
    platinum_screen_state state;

    if (app == NULL)
        return;

    if (platinum_conversations_open_window(&app->conversations) != noErr)
        return;

    state = platinum_screen_native_state(
        platinum_session_client(&app->session) != NULL,
        platinum_session_bridge(&app->session) != NULL);
    if (state != PLATINUM_SCREEN_READY) {
        platinum_conversations_set_status(&app->conversations,
                                          platinum_screen_state_text(state));
        SelectWindow(app->conversations.window);
        return;
    }

    if (platinum_session_is_paired(&app->session))
        platinum_application_refresh_conversations(app);
    else
        platinum_application_invalidate(app);
}

void platinum_application_refresh_conversations(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;
    int was_open;

    if (app == NULL || app->conversations.window == NULL)
        return;

    if (!chat_route(app, &client, &bridge))
        return;

    was_open = app->conversations.selected_id[0] != '\0';
    status = client != NULL
                 ? platinum_conversations_refresh_native(&app->conversations,
                                                         client)
                 : platinum_conversations_refresh(&app->conversations, bridge);
    if (chat_refused(app, client, status))
        status = platinum_conversations_refresh(
            &app->conversations, platinum_session_bridge(&app->session));
    chat_recover(app, status);
    /* A draft must not carry over to whichever conversation is opened next. */
    if (was_open && app->conversations.selected_id[0] == '\0')
        platinum_conversations_clear_composer(&app->conversations);
    if (app->conversations.window != NULL)
        platinum_window_invalidate(app->conversations.window);
}

void platinum_application_older_conversations(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    wf_status status;
    short before;
    short first_new;

    if (app == NULL || app->conversations.window == NULL)
        return;

    if (!chat_route(app, &client, &bridge))
        return;

    dropped = 0;
    before = (short)app->conversations.count;
    status = client != NULL
                 ? platinum_conversations_load_older_native(
                       &app->conversations, client, &dropped)
                 : platinum_conversations_load_older(&app->conversations,
                                                     bridge, &dropped);
    if (chat_refused(app, client, status))
        status = platinum_conversations_load_older(
            &app->conversations, platinum_session_bridge(&app->session),
            &dropped);
    chat_recover(app, status);
    /* Scroll to the first row that arrived, or a short page would land out of
     * sight below the ones already shown. */
    first_new = (short)(before - (short)dropped);
    if (first_new >= 0 && first_new < (short)app->conversations.count)
        app->conversations.list_row = first_new;
    if (app->conversations.window != NULL)
        platinum_window_invalidate(app->conversations.window);
}

void platinum_application_open_conversation(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    wf_status status;

    if (app == NULL || app->conversations.window == NULL)
        return;

    if (!chat_route(app, &client, &bridge))
        return;

    status = client != NULL
                 ? platinum_conversations_open_selected_native(
                       &app->conversations, client, -1)
                 : platinum_conversations_open_selected(&app->conversations,
                                                        bridge, -1);
    if (chat_refused(app, client, status))
        status = platinum_conversations_open_selected(
            &app->conversations, platinum_session_bridge(&app->session), -1);
    chat_recover(app, status);
    if (app->conversations.window != NULL)
        platinum_window_invalidate(app->conversations.window);
}

void platinum_application_older_messages(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    unsigned short dropped;
    wf_status status;

    if (app == NULL || app->conversations.window == NULL)
        return;

    if (!chat_route(app, &client, &bridge))
        return;

    dropped = 0;
    status = client != NULL
                 ? platinum_conversations_load_older_messages_native(
                       &app->conversations, client, &dropped)
                 : platinum_conversations_load_older_messages(
                       &app->conversations, bridge, &dropped);
    if (chat_refused(app, client, status))
        status = platinum_conversations_load_older_messages(
            &app->conversations, platinum_session_bridge(&app->session),
            &dropped);
    chat_recover(app, status);
    if (dropped > 0) {
        app->conversations.message_row -= (short)dropped;
        if (app->conversations.message_row < 0)
            app->conversations.message_row = 0;
    }
    if (app->conversations.window != NULL)
        platinum_window_invalidate(app->conversations.window);
}

void platinum_application_send_message(platinum_application *app)
{
    char text[PLATINUM_CONVERSATION_SEND_MAX + 1];
    char utf8_text[PLATINUM_CONVERSATION_SEND_UTF8_MAX + 1];
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    long length;
    wf_status status;

    if (app == NULL || app->conversations.window == NULL)
        return;

    if (!chat_route(app, &client, &bridge))
        return;

    length = platinum_conversations_composer_text(&app->conversations, text,
                                                  sizeof(text));
    if (length < 0) {
        /* The composer refuses past the bridge's limit, so this is a field
         * this client did not write: send nothing rather than a cut message. */
        return;
    }

    /* The composer holds MacRoman and the wire is UTF-8. */
    if (platinum_text_macroman_to_utf8(text, utf8_text, sizeof(utf8_text),
                                       NULL) < 0)
        return;

    status = client != NULL
                 ? platinum_conversations_send_native(&app->conversations,
                                                      client, utf8_text)
                 : platinum_conversations_send(&app->conversations, bridge,
                                               utf8_text);
    if (status == WF_OK)
        platinum_conversations_clear_composer(&app->conversations);
    else if (chat_refused(app, client, status))
        platinum_conversations_set_status(
            &app->conversations,
            "Not sent. Press Send again to use the bridge.");
    chat_recover(app, status);
    if (app->conversations.window != NULL)
        platinum_window_invalidate(app->conversations.window);
}
