#include "textfield.h"

#include <Memory.h>
#include <Quickdraw.h>
#ifdef PLATINUM_NO_SCRAP_H
#include <OSUtils.h> /* Retro68's interfaces: set by CMakeLists.txt */
#else
#include <Scrap.h>
#endif
#include <string.h>

/* 'TEXT', written as a number: a multi-character constant warns. */
#define PLATINUM_SCRAP_TEXT 0x54455854L
/* No field is longer than this. */
#define PLATINUM_TEXTFIELD_INSERT_MAX 1024

TEHandle platinum_textfield_new(WindowPtr window, const Rect *view)
{
    GrafPtr old_port;
    TEHandle field;

    if (window == NULL || view == NULL)
        return NULL;

    /* TENew takes the current port's font, so make the window's the current one. */
    GetPort(&old_port);
    SetPort((GrafPtr)window);
    field = TENew(view, view);
    SetPort(old_port);
    if (field == NULL)
        return NULL;

    TEAutoView(0, field);
    TESetSelect(0, 0, field);
    return field;
}

long platinum_textfield_length(TEHandle field)
{
    if (field == NULL)
        return 0;
    return (long)(*field)->teLength;
}

long platinum_textfield_copy(TEHandle field, char *buffer, long capacity)
{
    CharsHandle text;
    SignedByte state;
    long length;

    if (field == NULL || buffer == NULL || capacity <= 0)
        return -1;

    /* The handle's own size is the allocation, not the text: the length is the
     * record's teLength. */
    length = platinum_textfield_length(field);
    if (length >= capacity) {
        buffer[0] = '\0';
        return -1;
    }

    text = TEGetText(field);
    if (text == NULL && length > 0) {
        buffer[0] = '\0';
        return -1;
    }
    if (length > 0) {
        state = HGetState((Handle)text);
        HLock((Handle)text);
        memcpy(buffer, *text, (size_t)length);
        HSetState((Handle)text, state);
    }
    buffer[length] = '\0';
    return length;
}

void platinum_textfield_set(TEHandle field, const char *text)
{
    long length;

    if (field == NULL || text == NULL)
        return;
    length = (long)strlen(text);
    TESetText((Ptr)text, length, field);
    TESetSelect(length, length, field);
}

int platinum_textfield_key(TEHandle field, const EventRecord *event,
                           long max_chars, int single_line)
{
    unsigned char key;
    long room;

    if (field == NULL || event == NULL)
        return 0;
    if (event->what != keyDown && event->what != autoKey)
        return 0;
    if ((event->modifiers & cmdKey) != 0)
        return 0;

    key = (unsigned char)(event->message & charCodeMask);
    if (single_line && (key == '\r' || key == 3))
        return 0;

    /* Control characters (delete, arrows) are editing, not text, so they are
     * never limited. Return and Enter in a multi-line field add a character. */
    if (key >= 32 || key == '\r') {
        room = max_chars - platinum_textfield_length(field) +
               ((long)(*field)->selEnd - (long)(*field)->selStart);
        if (room < 1 && key != 127)
            return 0;
    }

    TEKey((char)key, field);
    return 1;
}

int platinum_textfield_insert(TEHandle field, const char *text, long length,
                              long max_chars, int single_line)
{
    char clean[PLATINUM_TEXTFIELD_INSERT_MAX];
    long room;
    long used;
    long i;
    char c;

    if (field == NULL || text == NULL || length <= 0)
        return 0;
    room = max_chars - platinum_textfield_length(field) +
           ((long)(*field)->selEnd - (long)(*field)->selStart);
    if (room > (long)sizeof(clean))
        room = (long)sizeof(clean);

    used = 0;
    for (i = 0; i < length; i++) {
        c = text[i];
        if (c == '\n' && i > 0 && text[i - 1] == '\r')
            continue;
        if (c == '\n')
            c = '\r';
        if (c == '\r' && single_line)
            break;
        if (((unsigned char)c < 32 && c != '\r') || (unsigned char)c == 127)
            c = ' ';
        if (used >= room)
            return 0;
        clean[used++] = c;
    }
    if (used == 0)
        return 0;

    if ((*field)->selEnd > (*field)->selStart)
        TEDelete(field);
    TEInsert(clean, used, field);
    return 1;
}

int platinum_textfield_copy_selection(TEHandle field)
{
    CharsHandle text;
    SignedByte state;
    long start;
    long length;
    int copied;

    if (field == NULL)
        return 0;
    start = (long)(*field)->selStart;
    length = (long)(*field)->selEnd - start;
    text = TEGetText(field);
    if (length <= 0 || text == NULL)
        return 0;

    state = HGetState((Handle)text);
    HLock((Handle)text);
    copied = ZeroScrap() == 0 &&
             PutScrap(length, PLATINUM_SCRAP_TEXT, (Ptr)(*text) + start) == 0;
    HSetState((Handle)text, state);
    return copied;
}

int platinum_textfield_cut(TEHandle field)
{
    /* Delete only what is safely on the scrap: there is no Undo. */
    if (!platinum_textfield_copy_selection(field))
        return 0;
    TEDelete(field);
    return 1;
}

int platinum_textfield_paste(TEHandle field, long max_chars, int single_line)
{
    Handle scrap;
    long offset;
    long length;
    int done;

    if (field == NULL)
        return 0;
    scrap = NewHandle(0);
    if (scrap == NULL)
        return 0;

    done = 0;
    length = GetScrap(scrap, PLATINUM_SCRAP_TEXT, &offset);
    if (length > 0) {
        HLock(scrap);
        done = platinum_textfield_insert(field, *scrap, length, max_chars,
                                         single_line);
    }
    DisposeHandle(scrap);
    return done;
}

void platinum_textfield_select_all(TEHandle field)
{
    if (field != NULL)
        TESetSelect(0, 32767, field);
}

int platinum_textfield_can_paste(void)
{
    long offset;

    return GetScrap(NULL, PLATINUM_SCRAP_TEXT, &offset) > 0;
}
