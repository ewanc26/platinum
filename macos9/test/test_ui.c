/*
 * test_ui.c -- host-side tests for the main window's UI logic: layout
 * geometry, mouse hit-testing, selection, scrolling and keyboard shortcuts.
 *
 * Links the real ui.c and timeline.c over the stubbed Wolfram transport and the
 * geometry fixtures in ui_stubs.c. No QuickDraw is drawn and this is not a Mac
 * OS 9 run; it checks the state machine and the rectangles, which is where
 * off-by-one and clamp defects live.
 */

#include <stdio.h>
#include <string.h>

#include <Events.h>
#include <Quickdraw.h>

#include "scrollbar.h"
#include "session.h"
#include "timeline.h"
#include "ui.h"

static int failures;
static int checks;
static platinum_session session;

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static void fill(platinum_timeline *timeline, int count, int cursor)
{
    int index;

    platinum_timeline_init(timeline);
    for (index = 0; index < count && index < PLATINUM_TIMELINE_MAX_POSTS;
         ++index) {
        sprintf(timeline->posts[index].author, "Author %d", index);
        sprintf(timeline->posts[index].handle, "@author%d.example", index);
        sprintf(timeline->posts[index].time, "%02d:%02d", 9 + index % 10, index);
        sprintf(timeline->posts[index].text, "Post number %d", index);
        timeline->posts[index].like_count = index;
        timeline->posts[index].repost_count = index / 2;
    }
    timeline->count = (unsigned short)count;
    if (cursor)
        strcpy(timeline->cursor, "next-page");
    else
        timeline->cursor[0] = '\0';
}

static Point point(short x, short y)
{
    Point p;

    p.h = x;
    p.v = y;
    return p;
}

static void layout_for(platinum_ui_layout *layout, short width, short height)
{
    Rect content;

    SetRect(&content, 0, 0, width, height);
    platinum_ui_layout_compute(&content, layout);
}

static int key_action(const platinum_ui_layout *layout,
                      platinum_ui_state *state,
                      const platinum_timeline *timeline,
                      unsigned char key,
                      short modifiers)
{
    EventRecord event;

    memset(&event, 0, sizeof(event));
    event.what = keyDown;
    event.message = (long)key;
    event.modifiers = modifiers;
    return platinum_ui_handle_key(layout, state, &session, timeline, &event);
}

static int rect_ok(const Rect *rect)
{
    return rect->right >= rect->left && rect->bottom >= rect->top;
}

static void test_layout(void)
{
    platinum_ui_layout layout;

    layout_for(&layout, 640, 480);
    check(rect_ok(&layout.toolbar) && rect_ok(&layout.navigation) &&
              rect_ok(&layout.timeline) && rect_ok(&layout.detail) &&
              rect_ok(&layout.timeline_scrollbar),
          "640x480: every region is non-negative");
    check(layout.toolbar.top == 0 && layout.toolbar.bottom == 30,
          "640x480: toolbar is 30 points");
    check(layout.navigation.top == 31 && layout.navigation.right == 116 &&
              layout.navigation.bottom == 361,
          "640x480: navigation sits below the toolbar, above the inspector");
    check(layout.timeline.left == 117 && layout.timeline.bottom == 361,
          "640x480: timeline starts after the navigation column");
    check(layout.timeline_scrollbar.left == 625 &&
              layout.timeline.right == 624,
          "640x480: the scroll bar takes the timeline's last 15 points");
    check(layout.detail.top == 362 && layout.detail.bottom == 480,
          "640x480: inspector takes the documented 118 points");
    check(layout.toolbar.bottom <= layout.navigation.top &&
              layout.navigation.bottom < layout.detail.top,
          "640x480: regions are ordered top to bottom");
    check(layout.navigation.right < layout.timeline.left &&
              layout.timeline.right < layout.timeline_scrollbar.left,
          "640x480: columns are ordered left to right");

    layout_for(&layout, 800, 600);
    check(layout.detail.top == 482 && layout.detail.bottom == 600,
          "800x600: inspector grows with the window");
    check(layout.timeline_scrollbar.left == 785 && layout.timeline.right == 784,
          "800x600: scroll bar hugs the right edge");
    check(layout.navigation.right == 116,
          "800x600: navigation keeps its preferred width");

    layout_for(&layout, 400, 480);
    check(layout.navigation.right == 96,
          "a narrow window uses the compact navigation width");

    layout_for(&layout, 640, 280);
    check(layout.detail.top == 208 && layout.detail.bottom == 280,
          "a short window uses the 72-point inspector");
    check(layout.navigation.bottom == 207,
          "and the timeline stops above it");

    layout_for(&layout, 320, 100);
    check(rect_ok(&layout.toolbar) && rect_ok(&layout.navigation) &&
              rect_ok(&layout.timeline) && rect_ok(&layout.detail),
          "below the minimum size, every region stays non-negative");
    check(layout.navigation.bottom >= layout.navigation.top &&
              layout.detail.top >= layout.navigation.bottom,
          "below the minimum size, regions stay ordered");

    layout_for(&layout, 0, 0);
    check(rect_ok(&layout.toolbar) && rect_ok(&layout.navigation) &&
              rect_ok(&layout.timeline) && rect_ok(&layout.detail),
          "an empty content rect does not make a negative region");
}

static void test_mouse(void)
{
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_timeline timeline;
    int action;

    layout_for(&layout, 640, 480);
    fill(&timeline, 10, 1);
    platinum_ui_state_init(&state);

    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(98, 10));
    check(action == PLATINUM_UI_ACTION_REFRESH, "Refresh starts at its left edge");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(97, 10));
    check(action == PLATINUM_UI_ACTION_NONE, "one point left of Refresh is not Refresh");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(175, 10));
    check(action == PLATINUM_UI_ACTION_REFRESH, "Refresh includes its last point");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(176, 10));
    check(action == PLATINUM_UI_ACTION_NONE, "the gap after Refresh does nothing");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(184, 10));
    check(action == PLATINUM_UI_ACTION_COMPOSE, "Post... starts at its left edge");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(183, 10));
    check(action == PLATINUM_UI_ACTION_NONE, "one point left of Post... is not Post...");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(10, 31));
    check(action == PLATINUM_UI_ACTION_NONE && state.navigation == 0,
          "the first navigation row is Home");

    state.selected_post = 7;
    state.scroll_row = 3;
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(10, 65));
    check(action == PLATINUM_UI_ACTION_NOTIFICATIONS && state.navigation == 1,
          "the second navigation row opens Notifications");
    check(state.selected_post == 0 && state.scroll_row == 0,
          "changing navigation resets the post selection and scroll");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(10, 93));
    check(action == PLATINUM_UI_ACTION_PROFILE && state.navigation == 2,
          "the third navigation row opens Profile");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(10, 121));
    check(action == PLATINUM_UI_ACTION_NONE && state.navigation == 2,
          "a click past the last navigation row changes nothing");

    platinum_ui_state_init(&state);
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 37));
    check(state.selected_post == 0 && state.show_detail == 1,
          "the first timeline row selects post zero");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 100));
    check(state.selected_post == 0, "63 points into a row is still that row");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 101));
    check(state.selected_post == 1, "the next row starts 64 points later");

    state.selected_post = 0;
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 36));
    check(state.selected_post == 0,
          "clicking the Timeline heading does not select row zero");

    state.scroll_row = 2;
    platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 37));
    check(state.selected_post == 2, "a scrolled list selects from the first visible row");

    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 229));
    check(state.selected_post == 5 && action == PLATINUM_UI_ACTION_NONE,
          "a click three rows down selects the sixth visible post");

    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(1, 470));
    check(action == PLATINUM_UI_ACTION_NONE && state.selected_post == 5,
          "clicking the inspector does not change the timeline selection");
}

static void test_keys(void)
{
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_timeline timeline;
    int action;
    int i;

    layout_for(&layout, 640, 480);
    fill(&timeline, 10, 1);
    platinum_ui_state_init(&state);

    check(key_action(&layout, &state, &timeline, downArrow, 0) ==
              PLATINUM_UI_ACTION_NONE &&
              state.selected_post == 1,
          "Down moves the selection by one");

    state.selected_post = 0;
    check(key_action(&layout, &state, &timeline, upArrow, 0) ==
              PLATINUM_UI_ACTION_NONE &&
              state.selected_post == 0,
          "Up at the first post stays there");

    for (i = 0; i < 5; ++i)
        key_action(&layout, &state, &timeline, downArrow, 0);
    check(state.selected_post == 5 && state.scroll_row == 2,
          "moving past the visible rows scrolls one row at a time");

    for (i = 0; i < 4; ++i)
        key_action(&layout, &state, &timeline, upArrow, 0);
    check(state.selected_post == 1 && state.scroll_row == 1,
          "moving back up scrolls the list to keep the selection visible");

    for (i = 0; i < 12; ++i)
        key_action(&layout, &state, &timeline, rightArrow, 0);
    check(state.scroll_row == 6, "Right stops at the last full page");

    for (i = 0; i < 12; ++i)
        key_action(&layout, &state, &timeline, leftArrow, 0);
    check(state.scroll_row == 0, "Left stops at the first row");

    key_action(&layout, &state, &timeline, pageDown, 0);
    check(state.scroll_row == 4, "Page Down moves one page");
    key_action(&layout, &state, &timeline, pageDown, 0);
    check(state.scroll_row == 6, "Page Down clamps to the last full page");
    key_action(&layout, &state, &timeline, pageUp, 0);
    check(state.scroll_row == 2, "Page Up moves one page back");

    state.selected_post = 9;
    action = key_action(&layout, &state, &timeline, downArrow, 0);
    check(action == PLATINUM_UI_ACTION_LOAD_OLDER && state.selected_post == 9,
          "Down on the last post asks for the next page");

    timeline.cursor[0] = '\0';
    action = key_action(&layout, &state, &timeline, downArrow, 0);
    check(action == PLATINUM_UI_ACTION_NONE && state.selected_post == 9,
          "with nothing older, Down on the last post does nothing");

    check(key_action(&layout, &state, &timeline, 'r', cmdKey) ==
              PLATINUM_UI_ACTION_REFRESH,
          "Command-R refreshes");
    check(key_action(&layout, &state, &timeline, 'n', cmdKey) ==
              PLATINUM_UI_ACTION_COMPOSE,
          "Command-N composes");
    check(key_action(&layout, &state, &timeline, 'q', cmdKey) ==
              PLATINUM_UI_ACTION_QUIT,
          "Command-Q quits");
    check(key_action(&layout, &state, &timeline, 'l', cmdKey) ==
              PLATINUM_UI_ACTION_LIKE,
          "Command-L likes");
    check(key_action(&layout, &state, &timeline, 'e', cmdKey) ==
              PLATINUM_UI_ACTION_REPOST,
          "Command-E reposts");
    check(key_action(&layout, &state, &timeline, 'j', cmdKey) ==
              PLATINUM_UI_ACTION_REPLY,
          "Command-J replies");
    check(key_action(&layout, &state, &timeline, 't', cmdKey) ==
              PLATINUM_UI_ACTION_THREAD,
          "Command-T shows the thread");
    check(key_action(&layout, &state, &timeline, 'i', cmdKey) ==
              PLATINUM_UI_ACTION_AUTHOR,
          "Command-I shows the author");
    check(key_action(&layout, &state, &timeline, 'y', cmdKey) ==
              PLATINUM_UI_ACTION_FOLLOW,
          "Command-Y follows");
    check(key_action(&layout, &state, &timeline, 'z', cmdKey) ==
              PLATINUM_UI_ACTION_NONE,
          "an unbound Command key does nothing");

    /* A keyDown the UI does not handle must not consume the selection. */
    state.selected_post = 3;
    check(key_action(&layout, &state, &timeline, 'z', 0) ==
              PLATINUM_UI_ACTION_NONE &&
              state.selected_post == 3,
          "a printable key leaves the selection alone");
}

static void test_edge_cases(void)
{
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_timeline timeline;
    int action;

    layout_for(&layout, 640, 480);

    platinum_ui_state_init(&state);
    check(state.navigation == 0 && state.selected_post == 0 &&
              state.scroll_row == 0 && state.show_detail == 1,
          "the initial state is Home, post zero, showing detail");

    fill(&timeline, 0, 0);
    action = key_action(&layout, &state, &timeline, downArrow, 0);
    check(action == PLATINUM_UI_ACTION_NONE && state.selected_post == 0,
          "an empty timeline ignores Down");
    action = key_action(&layout, &state, &timeline, upArrow, 0);
    check(action == PLATINUM_UI_ACTION_NONE && state.selected_post == 0,
          "an empty timeline ignores Up");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 37));
    check(action == PLATINUM_UI_ACTION_NONE && state.selected_post == 0,
          "an empty timeline cannot be clicked into a selection");
    key_action(&layout, &state, &timeline, pageDown, 0);
    check(state.scroll_row == 0, "an empty timeline does not scroll");

    fill(&timeline, 1, 1);
    platinum_ui_state_init(&state);
    action = key_action(&layout, &state, &timeline, downArrow, 0);
    check(action == PLATINUM_UI_ACTION_LOAD_OLDER && state.selected_post == 0,
          "a one-post timeline asks for more at its end");
    action = platinum_ui_handle_mouse(&layout, &state, &session, &timeline, point(200, 37));
    check(state.selected_post == 0 && state.show_detail == 1,
          "the single row can be selected");

    /* Resizing recomputes geometry but must not reset what the reader chose. */
    state.selected_post = 0;
    state.scroll_row = 0;
    layout_for(&layout, 800, 600);
    check(state.navigation == 0 && state.selected_post == 0,
          "recomputing the layout leaves the selection alone");

    /* Scrolling clamps against the count, not the page size. */
    fill(&timeline, 5, 0);
    layout_for(&layout, 640, 480);
    platinum_ui_state_init(&state);
    key_action(&layout, &state, &timeline, pageDown, 0);
    check(state.scroll_row == 1,
          "with five posts a page-down stops at the last full page");
}

extern const void *stub_text[256];
extern short stub_text_x[256];
extern short stub_text_y[256];
extern short stub_text_length[256];
extern int stub_text_count;

static char avatar_ref[PLATINUM_MEDIA_REF_MAX];
static Rect avatar_box;
static int avatar_calls;

static void record_avatar(void *userdata, const char *ref, WindowPtr window,
                          const Rect *box)
{
    (void)userdata;
    (void)window;
    if (avatar_calls++ == 0) {
        strcpy(avatar_ref, ref);
        avatar_box = *box;
    }
}

static int drawn(const char *text)
{
    int i;

    for (i = 0; i < stub_text_count; i++) {
        if (stub_text[i] == text)
            return i;
    }
    return -1;
}

static void test_avatar_rows(void)
{
    static platinum_timeline timeline;
    static WindowRecord window;
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_session signed_in;
    const char *line;
    short plain_x;
    short width;
    int at;

    memset(&signed_in, 0, sizeof(signed_in));
    signed_in.client = (platinum_atproto_client *)&window;
    SetRect(&window.portRect, 0, 0, 640, 480);
    layout_for(&layout, 640, 480);
    layout.detail.top = layout.detail.bottom;
    fill(&timeline, 1, 0);
    memset(timeline.posts[0].text, 'x', PLATINUM_TEXT_MAX_CODEPOINTS);
    strcpy(timeline.posts[0].media.avatar, "the-avatar");
    line = timeline.posts[0].text;
    platinum_ui_state_init(&state);
    state.selected_post = 1; /* selecting insets a row */

    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    at = drawn(line);
    check(at >= 0 && avatar_calls == 0, "with no hook, no avatar is asked for");
    plain_x = at >= 0 ? stub_text_x[at] : 0;
    check(plain_x == layout.timeline.left + 8, "and the text is not moved");

    state.draw_avatar = record_avatar;
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    check(avatar_calls == 1 && strcmp(avatar_ref, "the-avatar") == 0,
          "the hook is given the post's avatar");
    check(avatar_box.right - avatar_box.left == 32 &&
              avatar_box.bottom - avatar_box.top == 32,
          "in a 32 px box");
    at = drawn(line);
    check(at >= 0 && stub_text_x[at] == plain_x + 38, "the text moves right");
    /* The stub's characters are 7 px wide. A word too long for the row is
     * split, never drawn past it. */
    width = at >= 0 ? (short)(layout.timeline.right - stub_text_x[at]) : 0;
    check(at >= 0 && stub_text_length[at] > 0 &&
              stub_text_length[at] <= width / 7,
          "an overlong word is split at the row");
}

/* The strip's click areas are the buttons it draws, the rows' columns do not
 * run into each other, and selecting a post moves no text. */
static void test_toolbar_and_columns(void)
{
    static platinum_timeline timeline;
    static WindowRecord window;
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_session signed_in;
    int at;
    short y;

    memset(&signed_in, 0, sizeof(signed_in));
    signed_in.client = (platinum_atproto_client *)&window;
    SetRect(&window.portRect, 0, 0, 640, 480);
    layout_for(&layout, 640, 480);
    fill(&timeline, 1, 0);
    platinum_ui_state_init(&state);
    y = (short)(layout.toolbar.top + 10);

    check(platinum_ui_handle_mouse(&layout, &state, &signed_in, &timeline,
                                   point(184, y)) == PLATINUM_UI_ACTION_COMPOSE,
          "Post composes from its left edge");
    check(platinum_ui_handle_mouse(&layout, &state, &signed_in, &timeline,
                                   point(300, y)) == PLATINUM_UI_ACTION_NONE,
          "the empty strip beside Post does nothing");
    check(platinum_ui_handle_mouse(&layout, &state, &signed_in, &timeline,
                                   point(98, y)) == PLATINUM_UI_ACTION_REFRESH,
          "Refresh works from its left edge");

    layout.detail.top = layout.detail.bottom;
    memset(timeline.posts[0].author, 'a', 40);
    timeline.posts[0].author[40] = '\0';
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    at = drawn(timeline.posts[0].author);
    check(at >= 0 && stub_text_length[at] * 7 < 112,
          "a long name stops before the handle");
    y = at >= 0 ? stub_text_y[at] : 0;

    state.selected_post = 1;
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    at = drawn(timeline.posts[0].author);
    check(at >= 0 && stub_text_y[at] == y &&
              stub_text_x[at] == layout.timeline.left + 8,
          "selecting a post moves no text");
}

/*
 * What the timeline rows drew at `x` rebuilds the post from its start, each
 * line within the row, nothing skipped but the spaces it broke at. Returns the
 * number of characters of `text` accounted for, or -1.
 */
static long covered(const char *text, short x, short right, int *lines,
                    int *ellipses)
{
    long at = 0;
    int i;

    *lines = 0;
    *ellipses = 0;
    for (i = 0; i < stub_text_count; i++) {
        const char *piece = (const char *)stub_text[i];
        long length = stub_text_length[i];

        /* The stub's pen stays where MoveTo left it, so an ellipsis has
         * its line's x too. */
        if (stub_text_x[i] == x && length == 1 &&
            (unsigned char)piece[0] == 0xC9) {
            (*ellipses)++;
            continue;
        }
        if (stub_text_x[i] != x || piece < text || piece > text + strlen(text))
            continue;
        while (text[at] == ' ' || text[at] == '\r' || text[at] == '\n')
            at++;
        if (piece != text + at || x + 7 * length > right)
            return -1;
        /* A line ends where a word does. */
        if (text[at + length] != '\0' && text[at + length] != ' ' &&
            text[at + length] != '\r')
            return -1;
        at += length;
        (*lines)++;
    }
    return at;
}

static void test_wrapped_rows(void)
{
    static platinum_timeline timeline;
    static WindowRecord window;
    platinum_ui_layout layout;
    platinum_ui_state state;
    platinum_session signed_in;
    char *text;
    long got;
    int width;
    int lines;
    int ellipses;
    int i;
    short x;

    memset(&signed_in, 0, sizeof(signed_in));
    signed_in.client = (platinum_atproto_client *)&window;
    fill(&timeline, 1, 0);
    text = timeline.posts[0].text;
    platinum_ui_state_init(&state);
    state.selected_post = 1;

    for (width = 512; width <= 640; width += 128) {
        SetRect(&window.portRect, 0, 0, (short)width, 480);
        layout_for(&layout, (short)width, 480);
        layout.detail.top = layout.detail.bottom;
        x = (short)(layout.timeline.left + 8);

        /* Short enough for three lines: every word is drawn. */
        text[0] = '\0';
        for (i = 0; i < 24; i++)
            strcat(text, "word ");
        strcat(text, "end");
        stub_text_count = 0;
        platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
        got = covered(text, x, layout.timeline.right, &lines, &ellipses);
        check(got == (long)strlen(text), "no word is lost between lines");
        check(lines > 1 && lines <= 3 && ellipses == 0, "on up to three lines");

        /* Too long for the row: three lines and an ellipsis. */
        text[0] = '\0';
        for (i = 0; i < 60; i++)
            strcat(text, "word ");
        stub_text_count = 0;
        platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
        got = covered(text, x, layout.timeline.right, &lines, &ellipses);
        check(got > 0 && lines == 3 && ellipses == 1,
              "a post too long for the row says so with an ellipsis");
    }

    /* A selected row's frame sits 2 px in from the 64 px row, its bottom edge
     * 60 px down. No line of the post may reach it. */
    state.selected_post = 0;
    text[0] = '\0';
    for (i = 0; i < 59; i++)
        strcat(text, "word ");
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    lines = 0;
    for (i = 0; i < stub_text_count; i++) {
        const char *piece = (const char *)stub_text[i];

        if (piece >= text && piece <= text + strlen(text)) {
            /* Three points of descent below the baseline. */
            check(stub_text_y[i] + 3 < layout.timeline.top + 6 + 59,
                  "a selected row's line stays inside its frame");
            lines++;
        }
    }
    check(lines == 3, "all three lines of the selected row were seen");
    state.selected_post = 1;

    /* The selected post's pane wraps too, inside the pane and above the
     * counts. */
    SetRect(&window.portRect, 0, 0, 640, 480);
    layout_for(&layout, 640, 480);
    state.selected_post = 0;
    text[0] = '\0';
    for (i = 0; i < 59; i++)
        strcat(text, "word ");
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    got = covered(text, (short)(layout.detail.left + 12),
                  (short)(layout.detail.right - 12), &lines, &ellipses);
    check(got >= (long)strlen(text) - 1 && lines == 4 && ellipses == 0,
          "the selected post is shown whole");
    state.selected_post = 1;
    layout.detail.top = layout.detail.bottom;

    /* A line break is honoured, and blank lines take no room. */
    strcpy(text, "first\r\rsecond");
    stub_text_count = 0;
    platinum_ui_draw(&window, &layout, &state, &signed_in, &timeline);
    got = covered(text, x, layout.timeline.right, &lines, &ellipses);
    check(got == (long)strlen(text) && lines == 2, "line breaks break the line");
}

int main(void)
{
    test_avatar_rows();
    test_toolbar_and_columns();
    test_wrapped_rows();
    test_layout();
    test_mouse();
    test_keys();
    test_edge_cases();

    if (failures != 0) {
        printf("test_ui: %d of %d checks failed\n", failures, checks);
        return 1;
    }
    printf("test_ui: all %d checks passed\n", checks);
    return 0;
}
