/* Composing, replying, quoting, engaging and deleting. */

#include "application_internal.h"

#include "atproto_feed.h"
#include "atproto_post.h"

/*
 * Bring the compose window forward, or open it on the selected post. Returns
 * the post to answer and opens compose for it, or NULL when there is nothing
 * to answer (or compose is already up and has just been brought forward).
 */
static const platinum_post_preview *compose_for_selected(platinum_application *app)
{
    short index = platinum_application_selected_post(app);

    if (index < 0)
        return NULL;
    if (app->compose.window != NULL) {
        SelectWindow(app->compose.window);
        return NULL;
    }
    if (platinum_compose_open(&app->compose) != noErr)
        return NULL;
    return &app->timeline.posts[index];
}

/* Open a compose window that answers the selected post. */
void platinum_application_reply(platinum_application *app)
{
    const platinum_post_preview *post = compose_for_selected(app);

    if (post == NULL)
        return;
    (void)platinum_compose_set_reply(&app->compose, post->uri, post->cid,
                                     post->handle);
    SelectWindow(app->compose.window);
    platinum_application_invalidate(app);
}

/*
 * Delete the selected post if it is yours. Deleting cannot be undone, so the
 * first request only asks; the same request again does it, and any other menu
 * choice cancels. The selected post must be in the signed-in repo.
 */
void platinum_application_delete_post(platinum_application *app)
{
    platinum_atproto_client *client;
    platinum_bridge_client *bridge;
    const platinum_atproto_session *session;
    const platinum_config *config;
    const char *owner_did;
    const platinum_post_preview *post;
    wf_status status;
    short index;

    index = platinum_application_selected_post(app);
    if (index < 0)
        return;

    client = platinum_session_client(&app->session);
    bridge = NULL;
    config = NULL;
    owner_did = NULL;
    if (client != NULL) {
        session = platinum_atproto_client_session(client);
        if (session == NULL || session->did[0] == '\0') {
            app->delete_armed[0] = '\0';
            strcpy(app->timeline.status, "Session expired. Sign in again.");
            platinum_application_invalidate(app);
            return;
        }
        owner_did = session->did;
    } else {
        bridge = platinum_session_bridge(&app->session);
        config = platinum_session_config(&app->session);
        if (bridge == NULL || config == NULL) {
            app->delete_armed[0] = '\0';
            strcpy(app->timeline.status,
                   "Deleting a post needs a signed-in account or a paired bridge.");
            platinum_application_invalidate(app);
            return;
        }
        owner_did = config->did;
    }

    post = &app->timeline.posts[index];
    if (!platinum_post_uri_is_in_repo(post->uri, owner_did)) {
        app->delete_armed[0] = '\0';
        strcpy(app->timeline.status, "That is not your post, so I can't delete it.");
        platinum_application_invalidate(app);
        return;
    }
    if (!platinum_post_confirm_delete(app->delete_armed, post->uri)) {
        strcpy(app->timeline.status,
               "Choose Delete My Post again to delete this post for good. Any other menu choice cancels.");
        platinum_application_invalidate(app);
        return;
    }

    status = client != NULL
                 ? platinum_atproto_delete_post(client, post->uri)
                 : platinum_bridge_delete_post(bridge, post->uri);
    platinum_application_recover_auth(app, status);
    if (status != WF_OK) {
        strcpy(app->timeline.status, "The post could not be deleted.");
        platinum_application_invalidate(app);
        return;
    }
    platinum_application_refresh_timeline(app);
    platinum_application_invalidate(app);
}

/*
 * A new, plain post: opens compose (or brings it forward) and puts back the
 * text that was left unsent last time, if any.
 */
void platinum_application_new_post(platinum_application *app)
{
    char draft[PLATINUM_DRAFT_MAX + 1];

    if (app == NULL)
        return;
    if (app->compose.window != NULL) {
        SelectWindow(app->compose.window);
        return;
    }
    if (platinum_compose_open(&app->compose) != noErr)
        return;
    if (platinum_draft_load(draft, sizeof(draft)) == noErr && draft[0] != '\0') {
        platinum_compose_set_text(&app->compose, draft);
        platinum_compose_set_status(&app->compose,
                                    "Restored the post you did not send.");
    }
    SelectWindow(app->compose.window);
}

/*
 * Close the compose window. A new post that was not sent keeps its text as a
 * draft (empty text clears the draft); a sent post clears it. A reply or a quote
 * is not kept, so it can never come back as a plain post.
 */
void platinum_application_close_compose(platinum_application *app,
                                               int sent)
{
    char text[PLATINUM_COMPOSE_MAX_TEXT + 1];

    if (app == NULL)
        return;
    if (app->compose.window != NULL) {
        if (sent) {
            (void)platinum_draft_clear();
        } else if (app->compose.reply_uri[0] == '\0' &&
                   app->compose.quote_uri[0] == '\0') {
            if (platinum_compose_get_text(&app->compose, text,
                                          sizeof(text)) == noErr)
                (void)platinum_draft_save(text);
            else
                (void)platinum_draft_clear();
        }
    }
    platinum_compose_close(&app->compose);
}

/* Open compose as a quote of the selected post. */
void platinum_application_quote(platinum_application *app)
{
    const platinum_post_preview *post = compose_for_selected(app);

    if (post == NULL)
        return;
    (void)platinum_compose_set_quote(&app->compose, post->uri, post->cid,
                                     post->handle);
    SelectWindow(app->compose.window);
    platinum_application_invalidate(app);
}

/* Like or repost the selected post, or undo it if the row says it is done. */
void platinum_application_engage(platinum_application *app, int repost)
{
    platinum_bridge_client *bridge;
    platinum_atproto_client *client;
    const platinum_post_preview *post;
    wf_status status;
    short index;

    index = platinum_application_selected_post(app);
    if (index < 0)
        return;

    post = &app->timeline.posts[index];
    client = platinum_session_client(&app->session);
    bridge = platinum_session_bridge(&app->session);
    if (client != NULL) {
        status = platinum_timeline_set_engagement_native(
            &app->timeline, client, (unsigned short)index, repost,
            repost ? !post->reposted : !post->liked);
    } else if (bridge != NULL) {
        status = platinum_timeline_set_engagement(
            &app->timeline, bridge, (unsigned short)index, repost,
            repost ? !post->reposted : !post->liked);
    } else {
        strcpy(app->timeline.status,
               "Likes and reposts need a signed-in account.");
        platinum_application_invalidate(app);
        return;
    }
    platinum_application_recover_auth(app, status);
    platinum_application_invalidate(app);
}

void platinum_application_post_status(platinum_application *app,
                                             wf_status status)
{
    int native;

    if (app != NULL && status != WF_OK)
        app->last_error = status;
    if (app == NULL || app->compose.window == NULL)
        return;

    native = platinum_session_client(&app->session) != NULL;
    if (status == WF_ERR_AUTH)
        platinum_compose_set_status(&app->compose,
                                    native
                                        ? "Session expired. Sign in again; your draft is preserved."
                                        : "Session expired. Use File > Pair Account; your draft is preserved.");
    else if (status == WF_ERR_NOT_FOUND)
        platinum_compose_set_status(&app->compose,
                                    "That post is gone, so nothing was sent.");
    else if (status == WF_ERR_HTTP)
        platinum_compose_set_status(&app->compose,
                                    native ? "Your server rejected the post."
                                           : "The bridge rejected the post.");
    else if (status == WF_ERR_NETWORK || status == WF_ERR_TIMEOUT)
        platinum_compose_set_status(&app->compose,
                                    native ? "Your server could not be reached."
                                           : "The bridge could not be reached.");
    else
        platinum_compose_set_status(&app->compose,
                                    "The post could not be sent.");
}

/* Submit through the paired bridge: POST /v1/post. */
static wf_status submit_bridge(platinum_application *app,
                               platinum_bridge_client *bridge,
                               const char *utf8_text, int *gate_failed)
{
    char *body;
    wf_response response;
    wf_status status;

    body = platinum_bridge_post_body_ex(utf8_text,
                                        app->compose.reply_uri,
                                        app->compose.reply_cid,
                                        app->compose.quote_uri,
                                        app->compose.quote_cid,
                                        app->compose.reply_gate);
    if (body == NULL)
        return WF_ERR_ALLOC;
    memset(&response, 0, sizeof(response));
    status = platinum_bridge_post(bridge, "/v1/post", body, &response);
    free(body);
    *gate_failed = status == WF_OK && response.body != NULL &&
                   platinum_bridge_reply_gate_failed(response.body);
    wf_response_free(&response);
    return status;
}

/*
 * Send the post. The native session goes first, the way delete, like and
 * repost do; the bridge serves only when nobody is signed in natively. A
 * native createRecord that fails is never sent again through the bridge: the
 * service may already have the post, and sending it twice would publish it
 * twice.
 */
void platinum_application_submit_post(platinum_application *app)
{
    char text[PLATINUM_COMPOSE_MAX_TEXT + 1];
    char utf8_text[PLATINUM_TEXT_UTF8_CAPACITY];
    wf_status status;
    platinum_atproto_client *client;
    const platinum_atproto_session *session;
    platinum_bridge_client *bridge;
    int gate_failed;

    if (app == NULL || app->compose.window == NULL)
        return;

    client = platinum_session_client(&app->session);
    bridge = client == NULL ? platinum_session_bridge(&app->session) : NULL;
    if (client != NULL) {
        session = platinum_atproto_client_session(client);
        if (session == NULL || session->did[0] == '\0') {
            platinum_compose_set_status(&app->compose,
                                        "Session expired. Sign in again; your draft is preserved.");
            return;
        }
    } else if (bridge == NULL) {
        platinum_compose_set_status(
            &app->compose,
            "Posting needs a signed-in account or a paired bridge.");
        return;
    }

    if (platinum_compose_get_text(&app->compose,
                                  text,
                                  sizeof(text)) != noErr) {
        platinum_compose_set_status(&app->compose,
                                    "Enter up to 300 MacRoman characters.");
        return;
    }

    if (platinum_text_macroman_to_utf8(text,
                                       utf8_text,
                                       sizeof(utf8_text),
                                       NULL) < 0) {
        platinum_compose_set_status(&app->compose,
                                    "The post text could not be encoded.");
        return;
    }

    platinum_compose_set_posting(&app->compose, 1);
    platinum_application_invalidate(app);
    gate_failed = 0;
    if (client != NULL)
        status = platinum_atproto_publish(
            client, utf8_text, app->compose.reply_uri, app->compose.reply_cid,
            app->compose.quote_uri, app->compose.quote_cid,
            platinum_bridge_reply_gate_name(app->compose.reply_gate),
            &gate_failed);
    else
        status = submit_bridge(app, bridge, utf8_text, &gate_failed);
    platinum_compose_set_posting(&app->compose, 0);

    if (status == WF_ERR_ALLOC) {
        platinum_compose_set_status(&app->compose,
                                    "Not enough memory to prepare the post.");
        return;
    }
    if (status != WF_OK) {
        platinum_application_post_status(app, status);
        platinum_application_recover_auth(app, status);
        return;
    }

    platinum_compose_set_status(&app->compose, NULL);
    platinum_application_close_compose(app, 1);
    SelectWindow(app->window);
    platinum_application_refresh_timeline(app);
    if (gate_failed) {
        /* The post is out; say plainly that the limit was not set. */
        strcpy(app->timeline.status,
               "Posted, but I could not limit who can reply. Anyone can.");
    }
    platinum_application_invalidate(app);
}
