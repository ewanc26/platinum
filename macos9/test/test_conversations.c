/*
 * test_conversations.c -- host-side tests for the conversation feed: listing,
 * paging, opening a conversation and sending into it, over the stubbed Wolfram
 * transport. Not Classic Mac OS 9 validation.
 */

#include <stdio.h>
#include <string.h>

#include "conversations.h"
#include "wolfram_stub.h"

static int failures;
static int checks;
static char page[32768];

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void respond(int status, const char *body)
{
    fake_status = status;
    fake_http_status = status == WF_OK ? 200 : 500;
    fake_body = body;
    last_url[0] = '\0';
    last_body[0] = '\0';
    last_method = 0;
}

static const char *conversations_page(int first, int n, const char *cursor)
{
    int i;
    char item[320];

    strcpy(page, "{\"conversations\":[");
    for (i = 0; i < n; ++i) {
        sprintf(item,
                "%s{\"id\":\"convo-%d\",\"name\":\"Person %d\","
                "\"handle\":\"@person%d.example\",\"group\":false,"
                "\"preview\":\"See you Saturday.\",\"unread\":%d}",
                i == 0 ? "" : ",", first + i, first + i, first + i,
                i == 0 ? 2 : 0);
        strcat(page, item);
    }
    strcat(page, "]");
    if (cursor != NULL) {
        strcat(page, ",\"cursor\":\"");
        strcat(page, cursor);
        strcat(page, "\"");
    }
    strcat(page, "}");
    return page;
}

static const char *messages_page(const char *cursor)
{
    strcpy(page,
           "{\"messages\":["
           "{\"id\":\"m2\",\"text\":\"See you Saturday\",\"mine\":true,"
           "\"sentAt\":\"2026-10-01T09:05:00.000Z\"},"
           "{\"id\":\"m1\",\"text\":\"Hello\",\"mine\":false,"
           "\"senderName\":\"Bob\",\"senderHandle\":\"@bob.example\","
           "\"sentAt\":\"2026-10-01T09:00:00.000Z\"}"
           "]");
    if (cursor != NULL) {
        strcat(page, ",\"cursor\":\"");
        strcat(page, cursor);
        strcat(page, "\"");
    }
    strcat(page, "}");
    return page;
}

static void test_list_and_paging(void)
{
    static platinum_conversations c;
    platinum_bridge_client *bridge;
    unsigned short dropped;

    bridge = platinum_bridge_client_new("https://bridge.example");
    platinum_conversations_init(&c);
    check(strcmp(c.status, "No conversations loaded.") == 0, "starts empty");

    respond(WF_OK, conversations_page(0, 20, "next"));
    check(platinum_conversations_refresh(&c, bridge) == WF_OK, "first page loads");
    check(c.count == 20 && platinum_conversations_has_older(&c),
          "20 rows and a cursor");
    check(strcmp(c.items[0].name, "Person 0") == 0, "name read");
    check(strcmp(c.items[0].handle, "@person0.example") == 0,
          "handle read as the bridge sent it, with one @");
    check(c.items[0].unread == 2 && c.items[1].unread == 0, "unread count read");
    check(c.items[0].group == 0, "group flag read");
    check(strcmp(c.items[0].preview, "See you Saturday.") == 0, "preview read");

    respond(WF_OK, conversations_page(20, 20, "c2"));
    check(platinum_conversations_load_older(&c, bridge, &dropped) == WF_OK,
          "second page loads");
    check(strstr(last_url, "cursor=next") != NULL, "cursor sent");
    check(c.count == 20 && dropped == 20, "cap of 20 holds");
    check(strcmp(c.items[0].id, "convo-20") == 0,
          "newest rows leave the front");
    check(strcmp(c.list_cursor, "c2") == 0, "cursor moved on");
    strcpy(c.selected_id, "convo-20");
    respond(WF_OK, conversations_page(40, 20, "c2"));
    check(platinum_conversations_load_older(&c, bridge, &dropped) == WF_OK &&
              strcmp(c.selected_id, "convo-20") == 0,
          "paging past the open conversation keeps it open");
    c.selected_id[0] = '\0';

    respond(WF_OK, conversations_page(0, 0, NULL));
    check(platinum_conversations_load_older(&c, bridge, &dropped) == WF_OK,
          "empty older page is not an error");
    check(c.count == 20 && dropped == 0 && !platinum_conversations_has_older(&c),
          "a page without a cursor ends paging");

    respond(WF_OK, "{\"conversations\":[{\"name\":\"No id\"}]}");
    check(platinum_conversations_refresh(&c, bridge) == WF_OK && c.count == 0,
          "a row with no id is not a conversation");
    check(strcmp(c.status, "No conversations.") == 0, "empty list says so");

    respond(WF_OK, "{}");
    check(platinum_conversations_refresh(&c, bridge) == WF_ERR_PARSE,
          "a body without the array is invalid, not empty");
    check(strstr(c.status, "invalid conversation list") != NULL,
          "and it says so");

    respond(WF_ERR_AUTH, "{}");
    check(platinum_conversations_refresh(&c, bridge) == WF_ERR_AUTH,
          "auth failure reported");
    check(strstr(c.status, "Session expired") != NULL, "auth read as expiry");

    respond(WF_ERR_HTTP, "{}");
    check(platinum_conversations_refresh(&c, bridge) != WF_OK, "http failure reported");
    check(strcmp(c.status, "Conversation refresh failed.") == 0, "and named");

    platinum_bridge_client_free(bridge);
}

static void test_open_and_send(void)
{
    static platinum_conversations c;
    platinum_bridge_client *bridge;
    unsigned short dropped;

    bridge = platinum_bridge_client_new("https://bridge.example");
    platinum_conversations_init(&c);

    respond(WF_OK, conversations_page(0, 2, "next"));
    check(platinum_conversations_refresh(&c, bridge) == WF_OK, "list for opening");

    respond(WF_OK, messages_page("older"));
    check(platinum_conversations_open_selected(&c, bridge, 1) == WF_OK,
          "the chosen conversation opens");
    check(strstr(last_url, "/v1/conversation?id=convo-1&limit=20") != NULL,
          "opened by id");
    check(c.message_count == 2, "two messages");
    check(strcmp(c.messages[0].text, "See you Saturday") == 0 && c.messages[0].mine,
          "newest first, mine read");
    check(strcmp(c.messages[0].time, "09:05") == 0, "clock time read");
    check(strcmp(c.messages[1].text, "Hello") == 0 && !c.messages[1].mine,
          "older message is not mine");
    check(strcmp(c.messages[1].sender_name, "Bob") == 0,
          "the other sender is named");
    check(strcmp(c.messages[1].sender_handle, "@bob.example") == 0,
          "the other sender's handle read with one @");
    check(platinum_conversations_has_older_messages(&c), "older page available");

    respond(WF_OK, messages_page(NULL));
    check(platinum_conversations_load_older_messages(&c, bridge, &dropped) == WF_OK,
          "older messages load");
    check(strstr(last_url, "cursor=older") != NULL, "message cursor sent");
    check(dropped == 0 && c.message_count == 4,
          "older messages append under the cap");
    check(strcmp(c.messages[0].id, "m2") == 0,
          "older pages append after the newest");
    check(!platinum_conversations_has_older_messages(&c),
          "a page without a cursor ends paging");

    check(platinum_conversations_open_selected(&c, bridge, 9) == WF_ERR_INVALID_ARG,
          "no such conversation is refused");

    respond(WF_OK, "{\"id\":\"m3\",\"text\":\"New one\",\"mine\":true,"
                   "\"sentAt\":\"2026-10-01T10:00:00.000Z\"}");
    check(platinum_conversations_send(&c, bridge, "  ") == WF_ERR_INVALID_ARG &&
              last_method == 0,
          "blank text is not sent");

    check(platinum_conversations_send(&c, bridge, "\"Hi\"\\") == WF_OK,
          "text is sent");
    check(strcmp(last_body,
                 "{\"convoId\":\"convo-1\",\"text\":\"\\\"Hi\\\"\\\\\"}")
              == 0,
          "body escapes the text and names the conversation");
    check(strcmp(c.messages[0].text, "New one") == 0,
          "the stored message goes to the top");
    check(strcmp(c.status, "Sent.") == 0, "send says it landed");

    {
        char too_long[PLATINUM_CONVERSATION_SEND_MAX + 2];
        memset(too_long, 'a', sizeof(too_long));
        too_long[sizeof(too_long) - 1] = '\0';
        respond(WF_OK, "{}");
        check(platinum_conversations_send(&c, bridge, too_long) == WF_ERR_INVALID_ARG &&
                  last_method == 0,
              "over-long text is refused locally");
        check(strstr(c.status, "too long") != NULL, "and says why");
    }

    respond(WF_ERR_AUTH, "{}");
    check(platinum_conversations_send(&c, bridge, "hello") == WF_ERR_AUTH,
          "auth failure on send reported");
    check(strstr(c.status, "Session expired") != NULL, "auth read as expiry");

    platinum_conversations_close_conversation(&c);
    check(c.selected_id[0] == '\0' && c.message_count == 0,
          "closing forgets the messages");
    respond(WF_OK, "{}");
    check(platinum_conversations_send(&c, bridge, "hello") == WF_ERR_INVALID_ARG &&
              last_method == 0,
          "nothing is sent without an open conversation");

    platinum_bridge_client_free(bridge);
}

static void test_group(void)
{
    static platinum_conversations c;
    platinum_bridge_client *bridge;

    bridge = platinum_bridge_client_new("https://bridge.example");
    platinum_conversations_init(&c);

    /* A group row as both bridges send it: named "Group", no handle. */
    respond(WF_OK,
            "{\"conversations\":["
            "{\"id\":\"convo-group\",\"name\":\"Group\",\"group\":true,"
            "\"preview\":\"Weekend plans\",\"unread\":3}"
            "]}");
    check(platinum_conversations_refresh(&c, bridge) == WF_OK, "group list loads");
    check(c.count == 1 && c.items[0].group == 1, "group flag read");
    check(strcmp(c.items[0].name, "Group") == 0, "group named as one");
    check(c.items[0].handle[0] == '\0', "group has no handle");

    /* Its messages, from two different other participants. */
    respond(WF_OK,
            "{\"messages\":["
            "{\"id\":\"g3\",\"text\":\"Saturday works\",\"mine\":false,"
            "\"senderName\":\"Cat\",\"senderHandle\":\"@cat.example\","
            "\"sentAt\":\"2026-10-01T11:00:00.000Z\"},"
            "{\"id\":\"g2\",\"text\":\"See you Saturday?\",\"mine\":false,"
            "\"senderName\":\"Bob\",\"senderHandle\":\"@bob.example\","
            "\"sentAt\":\"2026-10-01T10:00:00.000Z\"},"
            "{\"id\":\"g1\",\"text\":\"Hello both\",\"mine\":true,"
            "\"sentAt\":\"2026-10-01T09:00:00.000Z\"}"
            "]}");
    check(platinum_conversations_open_selected(&c, bridge, 0) == WF_OK,
          "the group opens");
    check(strstr(last_url, "/v1/conversation?id=convo-group&limit=20") != NULL,
          "group opened by id");
    check(c.message_count == 3, "group messages load");
    check(strcmp(c.messages[0].sender_name, "Cat") == 0 &&
              strcmp(c.messages[1].sender_name, "Bob") == 0,
          "group participants stay distinct");
    check(strcmp(c.messages[0].sender_handle, "@cat.example") == 0,
          "group sender handle read with one @");

    respond(WF_OK, "{\"id\":\"g4\",\"text\":\"on my way\",\"mine\":true,"
                   "\"sentAt\":\"2026-10-01T12:00:00.000Z\"}");
    check(platinum_conversations_send(&c, bridge, "on my way") == WF_OK,
          "sending into the group works");
    check(strcmp(last_body,
                 "{\"convoId\":\"convo-group\",\"text\":\"on my way\"}") == 0,
          "the send names the group conversation");
    check(strcmp(c.messages[0].text, "on my way") == 0,
          "the stored group message goes to the top");

    platinum_bridge_client_free(bridge);
}

/* ---- the native session ---- */

#define ME "did:plc:me"
#define BOB "did:plc:bob"
#define CAT "did:plc:cat"
#define CHAT "did:web:api.bsky.chat#bsky_chat"

static char proxies[8][128];
static char urls[8][64];
static const char *bodies[8];
static long statuses[8];

static void script(int call, int method, const char *url, const char *body)
{
    (void)method;
    (void)body;
    if (call < 1 || call > 7)
        return;
    strcpy(proxies[call], current_proxy);
    strncpy(urls[call], url != NULL ? url : "", sizeof(urls[call]) - 1);
    fake_http_status = statuses[call] != 0 ? statuses[call] : 200;
    fake_status = fake_http_status == 200 ? WF_OK : WF_ERR_HTTP;
    fake_body = bodies[call];
}

static void scripted(const char *first)
{
    int i;

    for (i = 0; i < 8; ++i) {
        bodies[i] = first;
        statuses[i] = 0;
        proxies[i][0] = '\0';
        urls[i][0] = '\0';
    }
    fake_call_count = 0;
    fake_script = script;
    last_method = 0;
}

static platinum_atproto_client *signed_in(void)
{
    static platinum_atproto_session session;
    platinum_atproto_client *client;

    memset(&session, 0, sizeof(session));
    strcpy(session.did, ME);
    strcpy(session.handle, "me.example");
    strcpy(session.pds_url, "https://pds.example");
    strcpy(session.access_jwt, "access");
    strcpy(session.refresh_jwt, "refresh");
    client = platinum_atproto_client_new(session.pds_url);
    check(client != NULL && platinum_atproto_client_set_session(
              client, &session) == WF_OK, "session set");
    return client;
}

static const char *const kConvos =
    "{\"convos\":["
    "{\"id\":\"c1\",\"members\":[{\"did\":\"" ME "\",\"handle\":\"me.example\"},"
    "{\"did\":\"" BOB "\",\"handle\":\"bob.example\",\"displayName\":\"Bob\"}],"
    "\"lastMessage\":{\"text\":\"Hello\"},\"unreadCount\":2},"
    "{\"id\":\"c2\",\"members\":[{\"did\":\"" ME "\"},{\"did\":\"" BOB "\"},"
    "{\"did\":\"" CAT "\"}],\"unreadCount\":0,"
    "\"kind\":{\"$type\":\"x#groupConvo\",\"name\":\"Weekend\"}},"
    "{\"id\":\"alone\",\"members\":[{\"did\":\"" ME "\"}]}"
    "],\"cursor\":\"next\"}";

static const char *const kMessages =
    "{\"messages\":["
    "{\"id\":\"m3\",\"text\":\"Mine\",\"sender\":{\"did\":\"" ME "\"},"
    "\"sentAt\":\"2026-10-01T09:05:00.000Z\"},"
    "{\"id\":\"gone\",\"sender\":{\"did\":\"" BOB "\"}},"
    "{\"id\":\"sys\",\"data\":{}},"
    "{\"id\":\"m2\",\"text\":\"Hi\",\"sender\":{\"did\":\"" BOB "\"}},"
    "{\"id\":\"m1\",\"text\":\"Yo\",\"sender\":{\"did\":\"" CAT "\"}}"
    "],\"relatedProfiles\":[{\"did\":\"" BOB "\",\"handle\":\"bob.example\","
    "\"displayName\":\"Bob\"}]}";

static const char *const kSession =
    "{\"did\":\"" ME "\",\"handle\":\"me.example\","
    "\"accessJwt\":\"a.b.c\",\"refreshJwt\":\"d.e.f\"}";

static void test_long_and_skipped(void)
{
    platinum_atproto_client *client;
    static platinum_conversations c;
    static char body[8192];
    unsigned short dropped;
    int i;

    client = signed_in();
    platinum_conversations_init(&c);
    scripted(kConvos);
    check(platinum_conversations_refresh_native(&c, client) == WF_OK,
          "list again");

    /* A page of nothing but deleted messages still leads to older ones. */
    scripted("{\"messages\":[{\"id\":\"d\",\"sender\":{\"did\":\"" BOB
             "\"}}],\"cursor\":\"back\"}");
    check(platinum_conversations_open_selected_native(&c, client, 0) == WF_OK &&
              c.message_count == 0 &&
              platinum_conversations_has_older_messages(&c),
          "older messages stay reachable");

    strcpy(body, "{\"messages\":[");
    for (i = 0; i < 20; ++i) {
        strcat(body, i == 0 ? "{" : ",{");
        strcat(body, "\"id\":\"m\",\"sender\":{\"did\":\"" ME "\"},\"text\":\"");
        strcat(body, "x\"}");
    }
    strcat(body, "],\"cursor\":\"back\"}");
    scripted(body);
    check(platinum_conversations_load_older_messages_native(&c, client,
                                                            &dropped) == WF_OK,
          "twenty more");
    check(platinum_conversations_load_older_messages_native(&c, client,
                                                            &dropped) == WF_OK &&
              c.message_count == 30 && dropped == 10,
          "the cap is kept");

    scripted("{\"messages\":[{\"id\":\"d\",\"sender\":{\"did\":\"" BOB
             "\"}}]}");
    check(platinum_conversations_load_older_messages_native(&c, client,
                                                            &dropped) == WF_OK &&
              c.message_count == 30 && dropped == 0,
          "entries that are not rows push nothing out");

    strcpy(body, "{\"messages\":[{\"id\":\"l\",\"sender\":{\"did\":\"" ME
                 "\"},\"text\":\"");
    for (i = 0; i < 100; ++i)
        strcat(body, "abcdefghij");
    strcat(body, "\"}]}");
    scripted(body);
    check(platinum_conversations_open_selected_native(&c, client, 0) == WF_OK &&
              c.message_count == 1 &&
              strlen(c.messages[0].text) == PLATINUM_MESSAGE_TEXT_MAX - 1,
          "a long message is cut, not lost");

    fake_script = NULL;
    platinum_atproto_client_free(client);
}

static void test_native(void)
{
    static platinum_conversations c;
    platinum_atproto_client *client;
    unsigned short dropped;

    client = signed_in();
    platinum_conversations_init(&c);

    scripted(kConvos);
    check(platinum_conversations_refresh_native(&c, client) == WF_OK,
          "native list loads");
    check(strcmp(last_nsid, "chat.bsky.convo.listConvos") == 0, "list method");
    check(strcmp(proxies[1], CHAT) == 0, "list is proxied to chat");
    check(current_proxy[0] == '\0', "proxy removed after success");
    check(c.count == 2, "a conversation with nobody else has no row");
    check(strcmp(c.items[0].name, "Bob") == 0 &&
              strcmp(c.items[0].handle, "@bob.example") == 0,
          "the other member names the row, not the viewer");
    check(strcmp(c.items[0].preview, "Hello") == 0 && c.items[0].unread == 2,
          "preview and unread read");
    check(c.items[1].group && strcmp(c.items[1].name, "Weekend") == 0 &&
              c.items[1].handle[0] == '\0',
          "a group keeps its name and has no handle");

    scripted(kMessages);
    check(platinum_conversations_open_selected_native(&c, client, 1) == WF_OK,
          "native messages load");
    check(strcmp(last_nsid, "chat.bsky.convo.getMessages") == 0 &&
              strcmp(proxies[1], CHAT) == 0,
          "messages are proxied to chat");
    check(strcmp(last_param_names[1], "convoId") == 0 &&
              strcmp(last_param_values[1], "c2") == 0,
          "the conversation is named");
    check(c.message_count == 3, "deleted and system messages are not rows");
    check(c.messages[0].mine && !c.messages[1].mine, "own message by DID");
    check(strcmp(c.messages[1].sender_name, "Bob") == 0 &&
              strcmp(c.messages[1].sender_handle, "@bob.example") == 0,
          "sender named from relatedProfiles");
    check(strcmp(c.messages[2].sender_name, CAT) == 0,
          "an unnamed sender falls back to the DID");

    scripted("{\"id\":\"m4\",\"text\":\"on my way\",\"sender\":{\"did\":\"" ME "\"}}");
    check(platinum_conversations_send_native(&c, client, "on my way") == WF_OK,
          "native send");
    check(strcmp(last_nsid, "chat.bsky.convo.sendMessage") == 0 &&
              strcmp(proxies[1], CHAT) == 0,
          "send is proxied to chat");
    check(strcmp(last_body, "{\"convoId\":\"c2\",\"message\":{\"text\":\"on my way\"}}")
              == 0,
          "the text is nested in the message");
    check(c.message_count == 4 && strcmp(c.messages[0].id, "m4") == 0 &&
              c.messages[0].mine,
          "the stored message goes to the top");

    scripted("{}");
    check(platinum_conversations_refresh_native(&c, client) == WF_ERR_PARSE &&
              c.count == 2,
          "a malformed page keeps the loaded rows");

    scripted(kConvos);
    check(platinum_conversations_load_older_native(&c, client, &dropped)
              == WF_OK &&
              c.count == 4 && strcmp(last_param_values[1], "next") == 0,
          "older conversations page by cursor");
    check(strstr(c.status, "Loading") == NULL,
          "the loading status does not stay");

    /* An expired access token: refresh unproxied, retry proxied. */
    scripted(kConvos);
    bodies[1] = "{\"error\":\"ExpiredToken\"}";
    statuses[1] = 401;
    bodies[2] = kSession;
    check(platinum_conversations_refresh_native(&c, client) == WF_OK,
          "refresh and retry");
    check(proxies[2][0] == '\0', "the token refresh is not proxied");
    check(strcmp(proxies[3], CHAT) == 0, "the retry is proxied again");
    check(current_proxy[0] == '\0', "and the proxy is removed afterwards");

    /* Chat refused while the session refreshes happily. */
    scripted("{\"error\":\"InvalidToken\",\"message\":\"Bad token scope\"}");
    statuses[1] = 401;
    bodies[2] = kSession;
    statuses[3] = 401;
    check(platinum_conversations_send_native(&c, client, "hello")
              == WF_ERR_PERMISSION,
          "a refused service is not a lost session");
    check(strstr(c.status, "allow direct messages") != NULL,
          "and says what to change");
    check(platinum_atproto_client_session(client)->access_jwt[0] != '\0',
          "still signed in");
    check(current_proxy[0] == '\0', "proxy removed after failure");
    check(fake_call_count == 3, "a failed send is not sent again");

    /* A session that really is gone. */
    scripted("{\"error\":\"ExpiredToken\"}");
    statuses[1] = 401;
    statuses[2] = 401;
    check(platinum_conversations_refresh_native(&c, client) == WF_ERR_AUTH,
          "a failed token refresh is an auth failure");
    check(strstr(c.status, "Sign in again") != NULL, "asks for sign-in");
    check(c.count == 2 || c.count == 4, "rows kept on failure");

    platinum_conversations_forget(&c);
    check(c.count == 0 && c.message_count == 0 && c.selected_id[0] == '\0',
          "forgetting leaves nothing of the account");

    fake_script = NULL;
    platinum_atproto_client_free(client);
}

int main(void)
{
    test_list_and_paging();
    test_open_and_send();
    test_group();
    test_native();
    test_long_and_skipped();
    if (failures != 0) {
        printf("test_conversations: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("test_conversations: all %d checks passed\n", checks);
    return 0;
}
