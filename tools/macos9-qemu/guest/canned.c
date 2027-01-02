/*
 * canned.c -- PlatinumEmu: the real application over a transport that answers
 * from memory, for measuring it and watching it run under emulation
 * (docs/TESTING_MACOS9.md). Test tooling only: it replaces main.c, links the
 * scripted transport stub and never reaches a network.
 *
 * The heap figures are sampled when a request is made, before its response is
 * allocated: they are not the peak.
 *
 * Everything above the transport is the production code, so sign in with any
 * made-up handle under .example.com and any password.
 *
 * Avatars are whatever "avatar.jpg" holds in the application's folder, decoded
 * by the guest's own QuickTime.
 *
 * The first post of every timeline page reports the heap as it stood when that
 * page was asked for:
 *   free  bytes free in the heap, counting what it has not grown into yet
 *   low   the smallest "free" seen at any request
 *   size  the partition the Process Manager gave the application
 *   vm    1 if virtual memory is on
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <Files.h>
#include <Gestalt.h>
#include <Memory.h>
#include <Processes.h>

#include "application.h"
#include "wolfram/xrpc.h"
#include "wolfram_stub.h"

#define CANNED_POSTS 20
/* The client caps a response at 256 KiB; pad a page close to it. */
#define CANNED_PAGE_BYTES (240L * 1024L)
#define CANNED_DID "did:plc:abcdefghijklmnopqrstuvwx"
#define CANNED_PDS "https://pds.example.com"

static long canned_low = 0x7fffffffL;
static long canned_requests;
static char canned_handle[128] = "emu.example.com";
/* Outside the application heap, so the canned data does not count against the
 * partition. The stub copies it into the heap as the transport would. */
static Handle canned_reply;
static Handle canned_avatar;
static long canned_avatar_length;

static long canned_free(void)
{
    long ungrown = (long)(GetApplLimit() - (Ptr)ApplicationZone()->bkLim);

    return FreeMem() + (ungrown > 0 ? ungrown : 0);
}

static void canned_sample(void)
{
    long now = canned_free();

    if (now < canned_low)
        canned_low = now;
}

static char *canned_buffer(long bytes)
{
    OSErr err;

    if (canned_reply != NULL)
        TempDisposeHandle(canned_reply, &err);
    canned_reply = TempNewHandle(bytes, &err);
    if (canned_reply == NULL)
        return NULL;
    TempHLock(canned_reply, &err);
    return *canned_reply;
}

static void canned_load_avatar(void)
{
    static unsigned char name[] = {10, 'a', 'v', 'a', 't', 'a', 'r', '.',
                                   'j', 'p', 'g'};
    short file = 0;
    long length = 0;
    OSErr err;

    if (FSOpen(name, 0, &file) != noErr)
        return;
    if (GetEOF(file, &length) == noErr && length > 0) {
        canned_avatar = TempNewHandle(length, &err);
        if (canned_avatar != NULL) {
            TempHLock(canned_avatar, &err);
            if (FSRead(file, &length, *canned_avatar) == noErr) {
                canned_avatar_length = length;
            } else {
                TempDisposeHandle(canned_avatar, &err);
                canned_avatar = NULL;
            }
        }
    }
    FSClose(file);
}

static long canned_partition(void)
{
    ProcessSerialNumber psn = {0, kCurrentProcess};
    ProcessInfoRec info;

    memset(&info, 0, sizeof(info));
    info.processInfoLength = sizeof(info);
    if (GetProcessInformation(&psn, &info) != noErr)
        return -1;
    return (long)info.processSize;
}

static void canned_text(const char *text)
{
    char *out = canned_buffer((long)strlen(text) + 1);

    if (out != NULL) {
        strcpy(out, text);
        fake_body = out;
    }
}

static void canned_timeline(void)
{
    char *out = canned_buffer(CANNED_PAGE_BYTES + 32768L);
    long used;
    long vm = 0;
    long pad = CANNED_PAGE_BYTES / CANNED_POSTS - 900;
    static long page;
    int i;

    if (out == NULL)
        return;
    (void)Gestalt(gestaltVMAttr, &vm);
    used = sprintf(out, "{\"cursor\":\"page%ld\",\"feed\":[", ++page);
    for (i = 0; i < CANNED_POSTS; i++) {
        char text[300];

        if (i == 0)
            sprintf(text, "free %ld low %ld size %ld vm %ld req %ld",
                    canned_free(), canned_low, canned_partition(), vm & 1,
                    canned_requests);
        else
            sprintf(text, "Canned post %d of page %ld. The quick brown fox "
                          "jumps over the lazy dog, twice, to fill a row and "
                          "the detail pane.", i, page);
        used += sprintf(
            out + used,
            "%s{\"post\":{\"uri\":\"at://" CANNED_DID
            "/app.bsky.feed.post/p%ld-%d\",\"cid\":\"bafyreicanned%ld%d\","
            "\"author\":{\"did\":\"" CANNED_DID "\",\"handle\":"
            "\"person%d.example.com\",\"displayName\":\"Person %d\","
            "\"avatar\":\"https://cdn.bsky.app/img/avatar/plain/" CANNED_DID
            "/bafkrei%ld%d\"},\"record\":{\"$type\":\"app.bsky.feed.post\","
            "\"createdAt\":\"2027-01-01T12:00:00.000Z\",\"text\":\"%s\"},"
            "\"replyCount\":1,\"repostCount\":2,\"likeCount\":3,\"pad\":\"",
            i == 0 ? "" : ",", page, i, page, i, i, i, page, i, text);
        memset(out + used, 'x', (size_t)pad);
        used += pad;
        used += sprintf(out + used, "\"}}");
    }
    strcpy(out + used, "]}");
    fake_body = out;
}

/* XRPC queries reach the script as the method name; their parameters are
 * recorded by the stub. */
static int canned_has_param(const char *name)
{
    size_t i;

    for (i = 0; i < last_param_count; i++) {
        if (strcmp(last_param_names[i], name) == 0)
            return 1;
    }
    return 0;
}

/* Twenty conversations with a cursor, then a last page of five. */
static void canned_convos(int older)
{
    static char out[8192];
    long used;
    int i;

    used = sprintf(out, "{\"convos\":[");
    /* A short last page, which is the harder one to show. */
    for (i = 0; i < (older ? 5 : 20); i++)
        used += sprintf(
            out + used,
            "%s{\"id\":\"c%d-%d\",\"members\":[{\"did\":\"did:plc:other%d\","
            "\"handle\":\"friend%d.example.com\",\"displayName\":"
            "\"%s friend %d\"}],\"unreadCount\":0}",
            i == 0 ? "" : ",", older, i, i, i, older ? "Older" : "Newest", i);
    sprintf(out + used, "]%s}", older ? "" : ",\"cursor\":\"next\"");
    canned_text(out);
}

static void canned_script(int call, int method, const char *url,
                          const char *body)
{
    static char small[1024];

    canned_sample();
    canned_requests++;
    fake_status = WF_OK;
    fake_http_status = 200;
    fake_body = "{}";
    fake_body_len = 0;
    if (url == NULL)
        return;

    if (strstr(url, "/.well-known/atproto-did") != NULL) {
        const char *host = url + strlen("https://");
        size_t length = strcspn(host, "/");

        if (length < sizeof(canned_handle)) {
            memcpy(canned_handle, host, length);
            canned_handle[length] = '\0';
        }
        canned_text(CANNED_DID);
    } else if (strstr(url, "plc.directory") != NULL) {
        sprintf(small,
                "{\"id\":\"" CANNED_DID "\",\"alsoKnownAs\":[\"at://%s\"],"
                "\"service\":[{\"id\":\"#atproto_pds\",\"type\":"
                "\"AtprotoPersonalDataServer\",\"serviceEndpoint\":\""
                CANNED_PDS "\"}]}", canned_handle);
        canned_text(small);
    } else if (strstr(url, "createSession") != NULL ||
               strstr(url, "refreshSession") != NULL) {
        sprintf(small,
                "{\"did\":\"" CANNED_DID "\",\"handle\":\"%s\","
                "\"accessJwt\":\"a.canned.access\","
                "\"refreshJwt\":\"a.canned.refresh\",\"active\":true}",
                canned_handle);
        canned_text(small);
    } else if (strstr(url, "getPreferences") != NULL) {
        canned_text("{\"preferences\":[]}");
    } else if (strstr(url, "getTimeline") != NULL) {
        canned_timeline();
    } else if (strstr(url, "cdn.bsky.app/img/") != NULL) {
        if (canned_avatar != NULL) {
            fake_body = *canned_avatar;
            fake_body_len = (size_t)canned_avatar_length;
        } else {
            fake_status = WF_ERR_HTTP;
            fake_http_status = 404;
        }
    } else if (strstr(url, "getProfile") != NULL) {
        sprintf(small,
                "{\"did\":\"" CANNED_DID "\",\"handle\":\"%s\","
                "\"displayName\":\"Emulated Account\",\"description\":"
                "\"Canned profile.\",\"followersCount\":10,"
                "\"followsCount\":20,\"postsCount\":30}", canned_handle);
        canned_text(small);
    } else if (strstr(url, "chat.bsky.convo.listConvos") != NULL) {
        canned_convos(canned_has_param("cursor"));
    } else if (strstr(url, "listNotifications") != NULL) {
        canned_text("{\"notifications\":[]}");
    }
}

int main(void)
{
    static platinum_application app;
    OSErr err;

    fake_script = canned_script;
    canned_load_avatar();
    err = platinum_application_init(&app);
    if (err != noErr)
        return (int)err;

    platinum_application_run(&app);
    platinum_application_dispose(&app);
    return 0;
}
