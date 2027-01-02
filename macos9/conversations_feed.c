/*
 * conversations_feed.c -- the Conversations window's protocol half: listing,
 * paging, opening a conversation and sending into it. No QuickDraw here, so it
 * links on a host for tests; conversations.c is the window.
 *
 * Every value is copied out of the response before it is freed, and every copy
 * is bounded by the field's own capacity. A response that does not have the
 * documented shape is reported rather than shown as an empty list: those are
 * different facts, and conflating them hides a broken service.
 *
 * Each operation takes either the bridge or the native session, never both.
 * They differ in the request and in how one row is read; paging, caps and
 * failure handling are shared.
 */
#include "conversations.h"
#include "atproto_feed.h"
#include "json_min.h"
#include "text_codec.h"

#include <string.h>

/* README prose is UTF-8 on the wire and MacRoman on screen. */
static void conversations_copy(char *destination,
                               long capacity,
                               platinum_json object,
                               const char *name)
{
    char utf8[PLATINUM_TEXT_UTF8_CAPACITY];
    char whole[PLATINUM_TEXT_UTF8_CAPACITY];
    long length;

    if (destination == NULL || capacity <= 0)
        return;

    destination[0] = '\0';
    if (platinum_json_string_truncating(object, name, utf8, sizeof(utf8))
        != WF_OK)
        return;

    /* The conversion refuses a short buffer rather than cutting, and MacRoman
     * is never longer than its UTF-8, so convert whole and then cut. */
    length = platinum_text_utf8_to_macroman(utf8, whole, sizeof(whole), NULL);
    if (length < 0)
        return;
    if (length > capacity - 1)
        length = capacity - 1;
    memcpy(destination, whole, (size_t)length);
    destination[length] = '\0';
}

/*
 * Copy a string member exactly as sent or leave it empty. Used for identifiers
 * the bridge will be asked about again: half an identifier is worse than none,
 * because it would address a different conversation.
 */
static void conversations_copy_exact(char *destination,
                                     long capacity,
                                     platinum_json object,
                                     const char *name)
{
    if (destination == NULL || capacity <= 0)
        return;

    destination[0] = '\0';
    if (platinum_json_string(object, name, destination, (size_t)capacity)
        != WF_OK)
        destination[0] = '\0';
}

/* RFC 3339 puts the clock time at a fixed offset after the date's "T". */
static void conversations_time(char *destination,
                               long capacity,
                               platinum_json object,
                               const char *name)
{
    char raw[64];

    if (destination == NULL || capacity <= 0)
        return;

    destination[0] = '\0';
    if (platinum_json_string_truncating(object, name, raw, sizeof(raw))
        != WF_OK)
        return;

    if (strlen(raw) >= 16 && capacity >= 6) {
        memcpy(destination, raw + 11, 5);
        destination[5] = '\0';
    } else {
        long length = platinum_text_utf8_to_macroman(raw, destination,
                                                     capacity, NULL);
        if (length < 0)
            destination[0] = '\0';
    }
}

/*
 * Copy a handle member into `destination` as "@handle". The bridge sends the
 * handle with its @ already on it (docs/BRIDGE_PROTOCOL.md), so the @ is only
 * added when the value does not carry one; adding it unconditionally showed
 * every handle as "@@handle".
 */
static void conversations_copy_handle(char *destination,
                                      long capacity,
                                      platinum_json object,
                                      const char *name)
{
    char raw[PLATINUM_CONVERSATION_HANDLE_MAX + 2];
    long length;

    if (destination == NULL || capacity <= 1)
        return;

    destination[0] = '\0';
    conversations_copy(raw, sizeof(raw), object, name);
    if (raw[0] == '\0')
        return;

    if (raw[0] == '@') {
        length = (long)strlen(raw);
        if (length > capacity - 1)
            length = capacity - 1;
        memcpy(destination, raw, (size_t)length);
        destination[length] = '\0';
    } else {
        length = (long)strlen(raw);
        if (length > capacity - 2)
            length = capacity - 2;
        destination[0] = '@';
        memcpy(destination + 1, raw, (size_t)length);
        destination[length + 1] = '\0';
    }
}

static void conversations_status(platinum_conversations *conversations,
                                 const char *status)
{
    long length;

    if (conversations == NULL)
        return;

    conversations->status[0] = '\0';
    if (status == NULL)
        return;

    length = (long)strlen(status);
    if (length > PLATINUM_CONVERSATIONS_STATUS_MAX)
        length = PLATINUM_CONVERSATIONS_STATUS_MAX;

    memcpy(conversations->status, status, (size_t)length);
    conversations->status[length] = '\0';
    /* No InvalRect here: this file draws nothing. The application invalidates
     * the window after every call that changes it. */
}

static int conversation_parse(platinum_conversation *conversation,
                              platinum_json value)
{
    char did[128];
    long unread;
    int group;

    if (conversation == NULL)
        return 0;

    memset(conversation, 0, sizeof(*conversation));

    /* The id is the only required member: everything else is presentation, and
     * a conversation with no id could not be opened. */
    conversations_copy_exact(conversation->id, sizeof(conversation->id), value,
                             "id");
    if (conversation->id[0] == '\0')
        return 0;

    conversations_copy(conversation->name, sizeof(conversation->name), value,
                       "name");
    if (conversation->name[0] == '\0') {
        /* The bridge names a one-to-one conversation after its other member
         * and a group "Group"; a row with neither still needs a label. */
        conversations_copy_exact(did, sizeof(did), value, "handle");
        if (did[0] != '\0')
            conversations_copy(conversation->name,
                               sizeof(conversation->name), value, "handle");
        else
            strcpy(conversation->name, "Conversation");
    }

    /* An @handle with no handle behind it would read as a bare "@". */
    conversations_copy_handle(conversation->handle,
                              sizeof(conversation->handle), value, "handle");

    conversations_copy(conversation->preview,
                       sizeof(conversation->preview), value, "preview");

    conversation->group = 0;
    if (platinum_json_bool(value, "group", &group) == WF_OK)
        conversation->group = group;

    conversation->unread = 0;
    if (platinum_json_int(value, "unread", &unread) == WF_OK && unread > 0)
        conversation->unread = unread;

    return 1;
}

static int message_parse(platinum_message *message, platinum_json value)
{
    int mine;

    if (message == NULL)
        return 0;

    memset(message, 0, sizeof(*message));

    conversations_copy_exact(message->id, sizeof(message->id), value, "id");
    conversations_copy(message->text, sizeof(message->text), value, "text");
    conversations_copy(message->sender_name, sizeof(message->sender_name),
                       value, "senderName");
    conversations_copy_handle(message->sender_handle,
                              sizeof(message->sender_handle), value,
                              "senderHandle");
    conversations_time(message->time, sizeof(message->time), value, "sentAt");

    message->mine = 0;
    if (platinum_json_bool(value, "mine", &mine) == WF_OK)
        message->mine = mine;

    /* A message with no text has nothing to draw, and a deleted one is left
     * out by the bridge: either way it is not a row. */
    return message->text[0] != '\0';
}

/* "@handle" from a profile that sends its handle bare. */
static void conversations_profile(char *name, long name_capacity,
                                  char *handle, long handle_capacity,
                                  platinum_json profile)
{
    conversations_copy(name, name_capacity, profile, "displayName");
    if (name[0] == '\0')
        conversations_copy(name, name_capacity, profile, "handle");
    conversations_copy_handle(handle, handle_capacity, profile, "handle");
}

/*
 * A chat.bsky convoView. The members include the signed-in account, which is
 * told apart by its DID; a conversation with nobody else in it has no row.
 */
static int conversation_parse_native(platinum_conversation *conversation,
                                     platinum_json value, const char *viewer)
{
    platinum_json members;
    platinum_json member;
    platinum_json other;
    platinum_json kind;
    platinum_json last;
    char did[PLATINUM_ATPROTO_DID_MAX + 1];
    char type[64];
    long count;
    long index;
    long others;
    long unread;
    int group;

    memset(conversation, 0, sizeof(*conversation));

    conversations_copy_exact(conversation->id, sizeof(conversation->id), value,
                             "id");
    if (conversation->id[0] == '\0')
        return 0;

    if (platinum_json_member(value, "members", &members) != WF_OK ||
        platinum_json_count(members, &count) != WF_OK)
        return 0;

    others = 0;
    for (index = 0; index < count; ++index) {
        if (platinum_json_element(members, index, &member) != WF_OK ||
            platinum_json_string(member, "did", did, sizeof(did)) != WF_OK ||
            strcmp(did, viewer) == 0)
            continue;
        if (others == 0)
            other = member;
        ++others;
    }
    if (others == 0)
        return 0;

    group = others > 1;
    type[0] = '\0';
    if (platinum_json_member(value, "kind", &kind) == WF_OK &&
        platinum_json_string(kind, "$type", type, sizeof(type)) == WF_OK &&
        strstr(type, "#groupConvo") != NULL) {
        group = 1;
        conversations_copy(conversation->name, sizeof(conversation->name),
                           kind, "name");
    }

    conversation->group = group;
    if (group) {
        if (conversation->name[0] == '\0')
            strcpy(conversation->name, "Group");
    } else {
        conversations_profile(conversation->name, sizeof(conversation->name),
                              conversation->handle,
                              sizeof(conversation->handle), other);
        if (conversation->name[0] == '\0')
            conversations_copy(conversation->name,
                               sizeof(conversation->name), other, "did");
    }

    /* A deleted or system message has no text, and so no preview. */
    if (platinum_json_member(value, "lastMessage", &last) == WF_OK)
        conversations_copy(conversation->preview,
                           sizeof(conversation->preview), last, "text");

    if (platinum_json_int(value, "unreadCount", &unread) == WF_OK &&
        unread > 0)
        conversation->unread = unread;

    return 1;
}

/*
 * A chat.bsky messageView. The page's relatedProfiles name its senders, who
 * are otherwise only DIDs. Deleted messages have no text and system messages
 * no sender: neither is a row.
 */
static int message_parse_native(platinum_message *message,
                                platinum_json value, platinum_json root,
                                const char *viewer)
{
    platinum_json sender;
    platinum_json profiles;
    platinum_json profile;
    char did[PLATINUM_ATPROTO_DID_MAX + 1];
    char other[PLATINUM_ATPROTO_DID_MAX + 1];
    long count;
    long index;

    memset(message, 0, sizeof(*message));

    if (platinum_json_member(value, "sender", &sender) != WF_OK ||
        platinum_json_string(sender, "did", did, sizeof(did)) != WF_OK)
        return 0;

    conversations_copy_exact(message->id, sizeof(message->id), value, "id");
    conversations_copy(message->text, sizeof(message->text), value, "text");
    conversations_time(message->time, sizeof(message->time), value, "sentAt");
    message->mine = strcmp(did, viewer) == 0;

    if (platinum_json_member(root, "relatedProfiles", &profiles) == WF_OK &&
        platinum_json_count(profiles, &count) == WF_OK) {
        for (index = 0; index < count; ++index) {
            if (platinum_json_element(profiles, index, &profile) != WF_OK ||
                platinum_json_string(profile, "did", other, sizeof(other))
                    != WF_OK ||
                strcmp(other, did) != 0)
                continue;
            conversations_profile(message->sender_name,
                                  sizeof(message->sender_name),
                                  message->sender_handle,
                                  sizeof(message->sender_handle), profile);
            break;
        }
    }
    /* The DID at least tells the participants of a group apart. */
    if (message->sender_name[0] == '\0')
        conversations_copy(message->sender_name,
                           sizeof(message->sender_name), sender, "did");

    return message->text[0] != '\0';
}

static const char *conversations_viewer(platinum_atproto_client *client)
{
    return platinum_atproto_client_session(client)->did;
}

/* Say why a request failed, in the words of whichever path made it. */
static void conversations_failed(platinum_conversations *conversations,
                                 platinum_atproto_client *client,
                                 wf_status status, const char *otherwise)
{
    if (status == WF_ERR_AUTH)
        conversations_status(conversations,
                             client != NULL
                                 ? "Session expired. Sign in again."
                                 : "Session expired. Pair the account again.");
    else if (status == WF_ERR_PERMISSION)
        conversations_status(
            conversations,
            "Chat refused. Does the app password allow direct messages?");
    else
        conversations_status(conversations, otherwise);
}

int platinum_conversations_has_older(const platinum_conversations *conversations)
{
    return conversations != NULL && conversations->list_cursor[0] != '\0' &&
           conversations->count > 0;
}

int platinum_conversations_has_older_messages(
    const platinum_conversations *conversations)
{
    return conversations != NULL && conversations->selected_id[0] != '\0' &&
           conversations->message_cursor[0] != '\0';
}

static int conversations_index_of(const platinum_conversations *conversations,
                                  const char *id)
{
    unsigned short index;

    if (conversations == NULL || id == NULL || id[0] == '\0')
        return -1;

    for (index = 0; index < conversations->count; ++index) {
        if (strcmp(conversations->items[index].id, id) == 0)
            return (int)index;
    }

    return -1;
}

void platinum_conversations_close_conversation(
    platinum_conversations *conversations)
{
    if (conversations == NULL)
        return;

    conversations->selected_id[0] = '\0';
    conversations->selected_name[0] = '\0';
    conversations->message_count = 0;
    conversations->message_row = 0;
    conversations->message_cursor[0] = '\0';
    conversations_status(conversations, "Choose a conversation from the list.");
}

void platinum_conversations_forget(platinum_conversations *conversations)
{
    if (conversations == NULL)
        return;

    memset(conversations->items, 0, sizeof(conversations->items));
    memset(conversations->messages, 0, sizeof(conversations->messages));
    conversations->count = 0;
    conversations->message_count = 0;
    conversations->list_row = 0;
    conversations->message_row = 0;
    conversations->list_cursor[0] = '\0';
    conversations->message_cursor[0] = '\0';
    conversations->selected_id[0] = '\0';
    conversations->selected_name[0] = '\0';
    conversations->native_refused = 0;
}

void platinum_conversations_init(platinum_conversations *conversations)
{
    if (conversations == NULL)
        return;

    memset(conversations, 0, sizeof(*conversations));
    conversations_status(conversations, "No conversations loaded.");
}

/* One page of the conversation list, replacing or appending. */
static wf_status conversations_fetch_list(
    platinum_conversations *conversations, platinum_bridge_client *bridge,
    platinum_atproto_client *client, int append, unsigned short *dropped)
{
    wf_response response;
    platinum_json root;
    platinum_json items;
    platinum_json value;
    platinum_conversation *row;
    static platinum_conversation probe;
    long usable;
    long available;
    long index;
    long drop;
    char path[128 + 3 * PLATINUM_CONVERSATIONS_CURSOR_MAX];
    char cursor[PLATINUM_CONVERSATIONS_CURSOR_MAX];
    wf_status status;
    int parsed;

    memset(&response, 0, sizeof(response));

    if (client == NULL) {
        strcpy(path, "/v1/conversations?limit=20");
        if (append) {
            strcat(path, "&cursor=");
            if (platinum_bridge_query_escape(
                    conversations->list_cursor, path + strlen(path),
                    (long)(sizeof(path) - strlen(path))) < 0)
                return WF_ERR_INVALID_ARG;
        }
    }

    conversations->loading = 1;
    conversations_status(conversations,
                         append ? "Loading older conversations..."
                                : "Loading conversations...");

    status = client != NULL
                 ? platinum_atproto_convos_page(
                       client, append ? conversations->list_cursor : NULL,
                       PLATINUM_CONVERSATIONS_PAGE, &response)
                 : platinum_bridge_get(bridge, path, &response);
    if (status != WF_OK) {
        conversations->loading = 0;
        conversations_failed(conversations, client, status,
                             append ? "Could not load older conversations."
                                    : "Conversation refresh failed.");
        wf_response_free(&response);
        return status;
    }

    if (platinum_json_open(&root, response.body != NULL ? response.body : "")
            != WF_OK ||
        platinum_json_member(root, client != NULL ? "convos"
                                                  : "conversations",
                             &items) != WF_OK ||
        platinum_json_count(items, &available) != WF_OK) {
        conversations->loading = 0;
        conversations_status(
            conversations,
            client != NULL
                ? "The server returned an invalid conversation list."
                : "The bridge returned an invalid conversation list.");
        wf_response_free(&response);
        return WF_ERR_PARSE;
    }

    if (available > PLATINUM_CONVERSATIONS_PAGE)
        available = PLATINUM_CONVERSATIONS_PAGE;

    /* Known good, so only now are rows replaced or dropped. */
    if (!append) {
        conversations->count = 0;
        conversations->list_row = 0;
    }
    /* Only entries that become rows may push older rows out. */
    usable = 0;
    for (index = 0; index < available; ++index) {
        if (platinum_json_element(items, index, &value) != WF_OK)
            continue;
        parsed = client != NULL
                     ? conversation_parse_native(&probe, value,
                                                 conversations_viewer(client))
                     : conversation_parse(&probe, value);
        if (parsed)
            ++usable;
    }
    drop = (long)conversations->count + usable - PLATINUM_CONVERSATIONS_MAX;
    if (drop > (long)conversations->count)
        drop = (long)conversations->count;
    if (drop > 0) {
        memmove(&conversations->items[0], &conversations->items[drop],
                (size_t)((long)conversations->count - drop) *
                    sizeof(conversations->items[0]));
        conversations->count =
            (unsigned short)((long)conversations->count - drop);
        if (dropped != NULL)
            *dropped = (unsigned short)drop;
    }

    for (index = 0; index < available &&
                    conversations->count < PLATINUM_CONVERSATIONS_MAX;
         ++index) {
        if (platinum_json_element(items, index, &value) != WF_OK)
            continue;
        row = &conversations->items[conversations->count];
        parsed = client != NULL
                     ? conversation_parse_native(row, value,
                                                 conversations_viewer(client))
                     : conversation_parse(row, value);
        if (parsed)
            ++conversations->count;
    }

    /* A cursor is copied exactly or not at all. */
    if (platinum_json_string(root, "cursor", cursor, sizeof(cursor)) == WF_OK)
        strcpy(conversations->list_cursor, cursor);
    else
        conversations->list_cursor[0] = '\0';

    wf_response_free(&response);
    conversations->loading = 0;

    /* The open conversation can have been left since the last refresh. */
    if (conversations->selected_id[0] != '\0' &&
        conversations_index_of(conversations, conversations->selected_id) < 0)
        platinum_conversations_close_conversation(conversations);

    if (conversations->count == 0)
        conversations_status(conversations, "No conversations.");
    else if (conversations->selected_id[0] == '\0')
        conversations_status(conversations,
                             "Choose a conversation from the list.");
    else
        conversations_status(conversations,
                             "Return opens a conversation. Command-R refreshes.");

    return WF_OK;
}

wf_status platinum_conversations_refresh(
    platinum_conversations *conversations,
    platinum_bridge_client *bridge)
{
    if (conversations == NULL || bridge == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_list(conversations, bridge, NULL, 0, NULL);
}

wf_status platinum_conversations_refresh_native(
    platinum_conversations *conversations, platinum_atproto_client *client)
{
    if (conversations == NULL || client == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_list(conversations, NULL, client, 0, NULL);
}

wf_status platinum_conversations_load_older(
    platinum_conversations *conversations,
    platinum_bridge_client *bridge,
    unsigned short *dropped)
{
    if (dropped != NULL)
        *dropped = 0;

    if (conversations == NULL || bridge == NULL ||
        !platinum_conversations_has_older(conversations))
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_list(conversations, bridge, NULL, 1, dropped);
}

wf_status platinum_conversations_load_older_native(
    platinum_conversations *conversations, platinum_atproto_client *client,
    unsigned short *dropped)
{
    if (dropped != NULL)
        *dropped = 0;

    if (conversations == NULL || client == NULL ||
        !platinum_conversations_has_older(conversations))
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_list(conversations, NULL, client, 1, dropped);
}

/* One page of messages for the open conversation, replacing or appending. */
static wf_status conversations_fetch_messages(
    platinum_conversations *conversations,
    platinum_bridge_client *bridge,
    platinum_atproto_client *client,
    int append,
    unsigned short *dropped)
{
    wf_response response;
    platinum_json root;
    platinum_json items;
    platinum_json value;
    platinum_message *row;
    static platinum_message probe;
    long usable;
    int parsed;
    long available;
    long index;
    long drop;
    char path[128 + 3 * PLATINUM_CONVERSATION_ID_MAX +
              3 * PLATINUM_CONVERSATIONS_CURSOR_MAX];
    char cursor[PLATINUM_CONVERSATIONS_CURSOR_MAX];
    wf_status status;

    if (dropped != NULL)
        *dropped = 0;

    if (conversations == NULL || conversations->selected_id[0] == '\0')
        return WF_ERR_INVALID_ARG;

    if (client == NULL) {
        strcpy(path, "/v1/conversation?id=");
        if (platinum_bridge_query_escape(conversations->selected_id,
                                         path + strlen(path),
                                         (long)(sizeof(path) - strlen(path))) < 0)
            return WF_ERR_INVALID_ARG;

        strcat(path, "&limit=20");
        if (append) {
            strcat(path, "&cursor=");
            if (platinum_bridge_query_escape(conversations->message_cursor,
                                             path + strlen(path),
                                             (long)(sizeof(path) - strlen(path)))
                < 0)
                return WF_ERR_INVALID_ARG;
        }
    }

    memset(&response, 0, sizeof(response));
    conversations->loading = 1;
    conversations_status(conversations,
                         append ? "Loading older messages..."
                                : "Loading messages...");

    status = client != NULL
                 ? platinum_atproto_messages_page(
                       client, conversations->selected_id,
                       append ? conversations->message_cursor : NULL,
                       PLATINUM_CONVERSATIONS_PAGE, &response)
                 : platinum_bridge_get(bridge, path, &response);
    if (status != WF_OK) {
        conversations->loading = 0;
        conversations_failed(conversations, client, status,
                             append ? "Could not load older messages."
                                    : "Could not load the conversation.");
        wf_response_free(&response);
        return status;
    }

    if (platinum_json_open(&root, response.body != NULL ? response.body : "")
            != WF_OK ||
        platinum_json_member(root, "messages", &items) != WF_OK ||
        platinum_json_count(items, &available) != WF_OK) {
        conversations->loading = 0;
        conversations_status(
            conversations,
            client != NULL ? "The server returned an invalid message list."
                           : "The bridge returned an invalid message list.");
        wf_response_free(&response);
        return WF_ERR_PARSE;
    }

    if (available > PLATINUM_CONVERSATIONS_PAGE)
        available = PLATINUM_CONVERSATIONS_PAGE;

    if (!append) {
        conversations->message_count = 0;
        conversations->message_row = 0;
    }
    usable = 0;
    for (index = 0; index < available; ++index) {
        if (platinum_json_element(items, index, &value) != WF_OK)
            continue;
        parsed = client != NULL
                     ? message_parse_native(&probe, value, root,
                                            conversations_viewer(client))
                     : message_parse(&probe, value);
        if (parsed)
            ++usable;
    }
    drop = (long)conversations->message_count + usable - PLATINUM_MESSAGES_MAX;
    if (drop > (long)conversations->message_count)
        drop = (long)conversations->message_count;
    if (drop > 0) {
        memmove(&conversations->messages[0], &conversations->messages[drop],
                (size_t)((long)conversations->message_count - drop) *
                    sizeof(conversations->messages[0]));
        conversations->message_count =
            (unsigned short)((long)conversations->message_count - drop);
        if (dropped != NULL)
            *dropped = (unsigned short)drop;
    }

    for (index = 0; index < available &&
                    conversations->message_count < PLATINUM_MESSAGES_MAX;
         ++index) {
        if (platinum_json_element(items, index, &value) != WF_OK)
            continue;
        row = &conversations->messages[conversations->message_count];
        parsed = client != NULL
                     ? message_parse_native(row, value, root,
                                            conversations_viewer(client))
                     : message_parse(row, value);
        if (parsed)
            ++conversations->message_count;
    }

    if (platinum_json_string(root, "cursor", cursor, sizeof(cursor)) == WF_OK)
        strcpy(conversations->message_cursor, cursor);
    else
        conversations->message_cursor[0] = '\0';

    wf_response_free(&response);
    conversations->loading = 0;

    if (conversations->message_count == 0)
        conversations_status(
            conversations,
            conversations->message_cursor[0] != '\0'
                ? "Nothing to show here. Older loads more."
                : "No messages yet. Type one below.");
    else
        conversations_status(conversations,
                             "Return opens a conversation. Command-R refreshes.");

    return WF_OK;
}

static wf_status conversations_open_at(platinum_conversations *conversations,
                                       platinum_bridge_client *bridge,
                                       platinum_atproto_client *client,
                                       short index)
{
    const platinum_conversation *chosen;

    if (index < 0)
        index = conversations->list_row;

    if (index < 0 || index >= (short)conversations->count)
        return WF_ERR_INVALID_ARG;

    chosen = &conversations->items[index];
    strcpy(conversations->selected_id, chosen->id);
    strcpy(conversations->selected_name, chosen->name);
    conversations->message_count = 0;
    conversations->message_row = 0;
    conversations->message_cursor[0] = '\0';

    return conversations_fetch_messages(conversations, bridge, client, 0,
                                        NULL);
}

wf_status platinum_conversations_open(platinum_conversations *conversations,
                                      platinum_bridge_client *bridge,
                                      unsigned short index)
{
    if (conversations == NULL || bridge == NULL ||
        index >= conversations->count)
        return WF_ERR_INVALID_ARG;

    return conversations_open_at(conversations, bridge, NULL, (short)index);
}

wf_status platinum_conversations_open_selected(
    platinum_conversations *conversations,
    platinum_bridge_client *bridge,
    short index)
{
    if (conversations == NULL || bridge == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_open_at(conversations, bridge, NULL, index);
}

wf_status platinum_conversations_open_selected_native(
    platinum_conversations *conversations, platinum_atproto_client *client,
    short index)
{
    if (conversations == NULL || client == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_open_at(conversations, NULL, client, index);
}

wf_status platinum_conversations_load_older_messages(
    platinum_conversations *conversations,
    platinum_bridge_client *bridge,
    unsigned short *dropped)
{
    if (dropped != NULL)
        *dropped = 0;

    if (conversations == NULL || bridge == NULL ||
        !platinum_conversations_has_older_messages(conversations))
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_messages(conversations, bridge, NULL, 1,
                                        dropped);
}

wf_status platinum_conversations_load_older_messages_native(
    platinum_conversations *conversations, platinum_atproto_client *client,
    unsigned short *dropped)
{
    if (dropped != NULL)
        *dropped = 0;

    if (conversations == NULL || client == NULL ||
        !platinum_conversations_has_older_messages(conversations))
        return WF_ERR_INVALID_ARG;

    return conversations_fetch_messages(conversations, NULL, client, 1,
                                        dropped);
}

static wf_status conversations_post(platinum_conversations *conversations,
                                    platinum_bridge_client *bridge,
                                    platinum_atproto_client *client,
                                    const char *utf8_text)
{
    static char body[PLATINUM_CONVERSATION_SEND_UTF8_MAX * 6 + 1024];
    static char id[PLATINUM_CONVERSATION_ID_MAX * 6 + 1];
    static char text[PLATINUM_CONVERSATION_SEND_UTF8_MAX * 6 + 1];
    wf_response response;
    platinum_json root;
    platinum_message sent;
    long length;
    long characters;
    int anything;
    int parsed;
    wf_status status;

    if (conversations->selected_id[0] == '\0') {
        conversations_status(conversations,
                             "Choose a conversation before sending.");
        return WF_ERR_INVALID_ARG;
    }

    if (utf8_text == NULL) {
        conversations_status(conversations, "Type a message first.");
        return WF_ERR_INVALID_ARG;
    }

    length = (long)strlen(utf8_text);
    anything = 0;
    {
        long index;
        for (index = 0; index < length; ++index) {
            if (utf8_text[index] != ' ' && utf8_text[index] != '\t' &&
                utf8_text[index] != '\r' && utf8_text[index] != '\n') {
                anything = 1;
                break;
            }
        }
    }

    if (!anything) {
        conversations_status(conversations, "Type a message first.");
        return WF_ERR_INVALID_ARG;
    }

    characters = 0;
    {
        long index;
        for (index = 0; index < length; ++index) {
            if (((unsigned char)utf8_text[index] & 0xC0) != 0x80)
                ++characters;
        }
    }

    if (characters > PLATINUM_CONVERSATION_SEND_MAX ||
        length > PLATINUM_CONVERSATION_SEND_UTF8_MAX) {
        conversations_status(conversations, "That message is too long.");
        return WF_ERR_INVALID_ARG;
    }

    /* The body is built once, here, and never holds anything but the two
     * escaped strings the request asks for. */
    if (platinum_json_escape(id, sizeof(id), conversations->selected_id)
            != WF_OK ||
        platinum_json_escape(text, sizeof(text), utf8_text) != WF_OK) {
        conversations_status(conversations,
                             "That message is too long to send.");
        return WF_ERR_INVALID_ARG;
    }

    if (strlen(id) + strlen(text) + 48 > sizeof(body)) {
        conversations_status(conversations,
                             "That message is too long to send.");
        return WF_ERR_INVALID_ARG;
    }

    strcpy(body, "{\"convoId\":\"");
    strcat(body, id);
    strcat(body, client != NULL ? "\",\"message\":{\"text\":\""
                                : "\",\"text\":\"");
    strcat(body, text);
    strcat(body, client != NULL ? "\"}}" : "\"}");

    memset(&response, 0, sizeof(response));
    conversations->sending = 1;
    conversations_status(conversations, "Sending...");

    /* One path only: a send that failed on one is never tried on the other,
     * because it may have arrived. */
    status = client != NULL
                 ? platinum_atproto_message_send(client, body, &response)
                 : platinum_bridge_post(bridge, "/v1/conversation/message",
                                        body, &response);
    if (status != WF_OK) {
        conversations->sending = 0;
        conversations_failed(conversations, client, status,
                             "The message was not sent.");
        wf_response_free(&response);
        return status;
    }

    /* The answer is the stored message. Reading it is optional: the send
     * already happened, so a body this client does not understand is reported
     * as sent and simply is not added to the list. */
    parsed = 0;
    if (platinum_json_open(&root, response.body != NULL ? response.body : "")
            == WF_OK)
        parsed = client != NULL
                     ? message_parse_native(&sent, root, root,
                                            conversations_viewer(client))
                     : message_parse(&sent, root);
    if (parsed) {
        if (conversations->message_count < PLATINUM_MESSAGES_MAX)
            ++conversations->message_count;
        if (conversations->message_count > 1) {
            memmove(&conversations->messages[1], &conversations->messages[0],
                    (size_t)(conversations->message_count - 1) *
                        sizeof(conversations->messages[0]));
        }
        conversations->messages[0] = sent;
    }

    wf_response_free(&response);
    conversations->sending = 0;
    conversations_status(conversations, "Sent.");

    return WF_OK;
}

wf_status platinum_conversations_send(platinum_conversations *conversations,
                                      platinum_bridge_client *bridge,
                                      const char *utf8_text)
{
    if (conversations == NULL || bridge == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_post(conversations, bridge, NULL, utf8_text);
}

wf_status platinum_conversations_send_native(
    platinum_conversations *conversations, platinum_atproto_client *client,
    const char *utf8_text)
{
    if (conversations == NULL || client == NULL)
        return WF_ERR_INVALID_ARG;

    return conversations_post(conversations, NULL, client, utf8_text);
}
