#ifndef PLATINUM_UI_H
#define PLATINUM_UI_H

#include "session.h"
#include "timeline.h"

#include <Events.h>
#include <Quickdraw.h>
#include <Windows.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct platinum_ui_layout {
    Rect toolbar;
    Rect navigation;
    Rect timeline;
    Rect timeline_scrollbar;
    Rect detail;
} platinum_ui_layout;

typedef struct platinum_ui_state {
    short navigation;
    short selected_post;
    short scroll_row;
    int show_detail;
    /* 0 no control, 1 Refresh, 2 Post..., 3 the timeline panel action. */
    short focus;
    /* Draws the avatar for `ref` in `box`, or nothing if it has no picture yet.
     * NULL when this window shows no avatars, and rows keep their full width. */
    void (*draw_avatar)(void *userdata, const char *ref, WindowPtr window,
                        const Rect *box);
    void *avatar_userdata;
} platinum_ui_state;

enum {
    PLATINUM_UI_ACTION_NONE = 0,
    PLATINUM_UI_ACTION_REFRESH = 1,
    PLATINUM_UI_ACTION_COMPOSE = 2,
    PLATINUM_UI_ACTION_QUIT = 3,
    PLATINUM_UI_ACTION_PROFILE = 4,
    PLATINUM_UI_ACTION_NOTIFICATIONS = 5,
    PLATINUM_UI_ACTION_LOAD_OLDER = 6,
    PLATINUM_UI_ACTION_LIKE = 7,
    PLATINUM_UI_ACTION_REPOST = 8,
    PLATINUM_UI_ACTION_REPLY = 9,
    PLATINUM_UI_ACTION_THREAD = 10,
    PLATINUM_UI_ACTION_AUTHOR = 11,
    PLATINUM_UI_ACTION_FOLLOW = 12,
    PLATINUM_UI_ACTION_SIGN_IN = 13,
    PLATINUM_UI_ACTION_PAIR = 14
};

void platinum_ui_state_init(platinum_ui_state *state);
void platinum_ui_layout_compute(const Rect *content,
                                platinum_ui_layout *layout);
void platinum_ui_draw(WindowPtr window,
                      const platinum_ui_layout *layout,
                      const platinum_ui_state *state,
                      const platinum_session *session,
                      const platinum_timeline *timeline);

int platinum_ui_handle_mouse(const platinum_ui_layout *layout,
                             platinum_ui_state *state,
                             const platinum_session *session,
                             const platinum_timeline *timeline,
                             Point where);

int platinum_ui_handle_key(const platinum_ui_layout *layout,
                           platinum_ui_state *state,
                           const platinum_session *session,
                           const platinum_timeline *timeline,
                           EventRecord *event);

#ifdef __cplusplus
}
#endif

#endif
