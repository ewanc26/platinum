#include "session.h"

#include <stdlib.h>
#include <string.h>

/*
 * The service resolveHandle is asked when a handle serves no well-known
 * document. The public AppView is the documented host for that call and does
 * not need an account, so it does not tie bootstrap to one PDS.
 */
#define PLATINUM_NATIVE_FALLBACK_SERVICE "https://public.api.bsky.app"

void platinum_session_init(platinum_session *session)
{
    if (session == NULL)
        return;

    memset(session, 0, sizeof(*session));
    platinum_config_init(&session->config);
}

void platinum_session_close(platinum_session *session)
{
    if (session == NULL)
        return;

    platinum_bridge_client_free(session->bridge);
    session->bridge = NULL;
    platinum_atproto_client_free(session->client);
    session->client = NULL;
    session->entryway = PLATINUM_ATPROTO_ENTRY_NONE;
    platinum_config_init(&session->config);
}

OSErr platinum_session_load(platinum_session *session)
{
    OSErr err;

    if (session == NULL)
        return paramErr;

    platinum_session_close(session);

    err = platinum_config_load(&session->config);
    if (err == fnfErr) {
        platinum_config_init(&session->config);
        return noErr;
    }
    if (err != noErr)
        return err;

    if (session->config.bridge_url[0] == '\0')
        return noErr;

    session->bridge = platinum_bridge_client_new(session->config.bridge_url);
    if (session->bridge == NULL) {
        platinum_config_init(&session->config);
        return memFullErr;
    }

    if (session->config.bridge_token[0] != '\0') {
        platinum_bridge_client_set_token(session->bridge,
                                         session->config.bridge_token);
    }

    return noErr;
}

OSErr platinum_session_set_bridge_url(platinum_session *session,
                                      const char *bridge_url)
{
    platinum_config updated;
    platinum_bridge_client *bridge;

    if (session == NULL || bridge_url == NULL)
        return paramErr;

    bridge = platinum_bridge_client_new(bridge_url);
    if (bridge == NULL)
        return memFullErr;

    updated = session->config;
    if (platinum_config_set_bridge_url(&updated, bridge_url) != noErr) {
        platinum_bridge_client_free(bridge);
        return paramErr;
    }

    {
        OSErr save_status = platinum_config_save(&updated);
        if (save_status != noErr) {
            platinum_bridge_client_free(bridge);
            return save_status;
        }
    }

    platinum_bridge_client_free(session->bridge);
    session->bridge = bridge;
    session->config = updated;
    return noErr;
}

/* Keep a pairing the bridge issued: save it, then use it. Frees `pairing`. */
static wf_status session_adopt(platinum_session *session,
                               platinum_bridge_pairing *pairing)
{
    platinum_config updated;
    wf_status status;

    updated = session->config;
    if (platinum_config_set_token(&updated, pairing->token) != noErr ||
        platinum_config_set_did(&updated, pairing->did) != noErr ||
        platinum_config_set_installation_id(&updated,
                                             pairing->installation_id) != noErr) {
        platinum_bridge_pairing_free(pairing);
        return WF_ERR_VALIDATION;
    }

    {
        OSErr save_status = platinum_config_save(&updated);
        if (save_status != noErr) {
            platinum_bridge_pairing_free(pairing);
            return WF_ERR_STATE;
        }
    }

    status = platinum_bridge_client_set_token(session->bridge, pairing->token);
    platinum_bridge_pairing_free(pairing);
    if (status != WF_OK)
        return status;

    session->config = updated;
    return WF_OK;
}

wf_status platinum_session_pair(platinum_session *session,
                                const char *code)
{
    platinum_bridge_pairing pairing;
    wf_status status;

    if (session == NULL || session->bridge == NULL || code == NULL)
        return WF_ERR_INVALID_ARG;

    memset(&pairing, 0, sizeof(pairing));
    status = platinum_bridge_pair(session->bridge, code, &pairing);
    if (status != WF_OK)
        return status;
    return session_adopt(session, &pairing);
}

wf_status platinum_session_sign_in_app_password(platinum_session *session,
                                                const char *identifier,
                                                const char *password,
                                                int *reason)
{
    platinum_bridge_pairing pairing;
    wf_status status;

    if (session == NULL || session->bridge == NULL)
        return WF_ERR_INVALID_ARG;

    memset(&pairing, 0, sizeof(pairing));
    status = platinum_bridge_login_app_password(session->bridge, identifier,
                                                password, &pairing, reason);
    if (status != WF_OK)
        return status;
    return session_adopt(session, &pairing);
}

wf_status platinum_session_sign_in_native(platinum_session *session,
                                          const char *handle,
                                          const char *password)
{
    platinum_atproto_client *client;
    platinum_atproto_entryway entryway;
    wf_status status;

    if (session == NULL || handle == NULL || password == NULL)
        return WF_ERR_INVALID_ARG;

    client = NULL;
    entryway = PLATINUM_ATPROTO_ENTRY_NONE;
    status = platinum_atproto_client_connect(
        handle, password, PLATINUM_NATIVE_FALLBACK_SERVICE, NULL, NULL,
        &client, &entryway);
    if (status != WF_OK) {
        platinum_atproto_client_free(client);
        return status;
    }

    platinum_atproto_client_free(session->client);
    session->client = client;
    session->entryway = entryway;
    return WF_OK;
}

wf_status platinum_session_sign_out(platinum_session *session)
{
    wf_status revoke_status;
    OSErr clear_status;
    wf_response response;

    if (session == NULL)
        return WF_ERR_INVALID_ARG;

    revoke_status = WF_OK;
    memset(&response, 0, sizeof(response));
    if (session->bridge != NULL && session->config.bridge_token[0] != '\0') {
        revoke_status = platinum_bridge_revoke(session->bridge, &response);
        wf_response_free(&response);
    }

    if (session->client != NULL) {
        wf_status native_status =
            platinum_atproto_client_sign_out(session->client);
        if (revoke_status == WF_OK)
            revoke_status = native_status;
    }

    clear_status = platinum_config_clear();

    platinum_bridge_client_free(session->bridge);
    session->bridge = NULL;
    platinum_atproto_client_free(session->client);
    session->client = NULL;
    session->entryway = PLATINUM_ATPROTO_ENTRY_NONE;
    platinum_config_init(&session->config);

    if (clear_status != noErr)
        return WF_ERR_STATE;

    return revoke_status;
}

int platinum_session_is_paired(const platinum_session *session)
{
    if (session == NULL)
        return 0;

    if (session->client != NULL)
        return 1;

    return platinum_config_is_paired(&session->config);
}

const platinum_config *platinum_session_config(const platinum_session *session)
{
    if (session == NULL)
        return NULL;

    return &session->config;
}

platinum_bridge_client *platinum_session_bridge(platinum_session *session)
{
    if (session == NULL)
        return NULL;

    return session->bridge;
}

platinum_bridge_client *platinum_session_bridge_same_account(
    platinum_session *session)
{
    const platinum_atproto_session *account;

    account = platinum_session_native_account(session);
    if (account == NULL || strcmp(session->config.did, account->did) != 0)
        return NULL;

    return session->bridge;
}

platinum_atproto_client *platinum_session_client(platinum_session *session)
{
    if (session == NULL)
        return NULL;

    return session->client;
}

const platinum_atproto_session *platinum_session_native_account(
    const platinum_session *session)
{
    if (session == NULL || session->client == NULL)
        return NULL;

    return platinum_atproto_client_session(session->client);
}

platinum_atproto_entryway platinum_session_entryway(
    const platinum_session *session)
{
    if (session == NULL)
        return PLATINUM_ATPROTO_ENTRY_NONE;

    return session->entryway;
}

const char *platinum_session_entryway_name(platinum_atproto_entryway entryway)
{
    if (entryway == PLATINUM_ATPROTO_ENTRY_WELLKNOWN)
        return "the handle's own well-known document";
    if (entryway == PLATINUM_ATPROTO_ENTRY_RESOLVE_HANDLE)
        return "resolveHandle on the public AppView";
    return "not known";
}
