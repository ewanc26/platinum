#ifndef PLATINUM_APPLICATION_H
#define PLATINUM_APPLICATION_H

#include "session.h"
#include "compose.h"
#include "ui.h"
#include "timeline.h"
#include "profile.h"
#include "notifications.h"
#include "conversations.h"
#include "thread.h"
#include "people.h"
#include "search.h"
#include "diagwin.h"
#include "help.h"
#include "apppw.h"
#include "preferences.h"
#include "pairing.h"
#include "scrollbar.h"
#include "avatar_cache.h"
#include "image_qt.h"
#include <Menus.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct platinum_application {
    platinum_session session;
    WindowPtr window;
    platinum_ui_layout layout;
    platinum_ui_state ui;
    platinum_compose compose;
    platinum_timeline timeline;
    platinum_profile profile;
    platinum_notifications notifications;
    platinum_conversations conversations;
    platinum_thread thread;
    platinum_people people;
    platinum_search search;
    platinum_diagwin diagwin;
    platinum_help help;
    wf_status last_error; /* the last bridge failure the application noticed */
    /* The post Delete My Post was chosen on once and waits for a second
     * choice on; empty when none is. */
    char delete_armed[PLATINUM_TIMELINE_URI_SIZE];
    platinum_apppw apppw;
    platinum_preferences preferences;
    platinum_pairing pairing;
    platinum_scrollbar timeline_scrollbar;
    MenuHandle file_menu;
    MenuHandle edit_menu;
    MenuHandle view_menu;
    MenuHandle post_menu;
    MenuHandle window_menu;
    MenuHandle help_menu;
    int running;
    /* Timeline avatars (application_avatars.c). */
    platinum_qt quicktime;
    platinum_avatar_cache avatars;
    wf_xrpc_client *avatar_http; /* NULL when no avatars can be shown */
    long avatar_resume;          /* no fetch before this time(), after a failure */
} platinum_application;

OSErr platinum_application_init(platinum_application *app);
void platinum_application_run(platinum_application *app);
void platinum_application_dispose(platinum_application *app);

#ifdef __cplusplus
}
#endif

#endif
