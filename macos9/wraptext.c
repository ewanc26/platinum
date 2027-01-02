#include <stddef.h>
#include <Quickdraw.h>

#include "wraptext.h"

/* MacRoman horizontal ellipsis. */
static const char kEllipsis[] = "\xC9";

static int is_break(char c)
{
    return c == '\r' || c == '\n';
}

static int is_space(char c)
{
    return c == ' ' || c == '\t' || is_break(c);
}

/* How many bytes of `text` fit in `width` before a line break. */
static short fitting(const char *text, short width)
{
    short length = 0;
    long used = 0;

    while (text[length] != '\0' && !is_break(text[length])) {
        used += CharWidth((unsigned char)text[length]);
        if (used > width)
            break;
        length++;
    }
    return length;
}

short platinum_draw_wrapped(const char *text, short x, short y, short width,
                            short leading, short max_lines)
{
    short line;

    if (text == NULL)
        return 0;
    while (is_space(*text))
        text++;

    for (line = 0; line < max_lines && *text != '\0'; line++) {
        short length = fitting(text, width);
        const char *next;
        int cut;

        /* Step back to the last space, unless the line already ends on one. */
        if (text[length] != '\0' && !is_space(text[length])) {
            short word = length;

            while (word > 0 && !is_space(text[word - 1]))
                word--;
            if (word > 0)
                length = word;
        }
        /* A width no character fits in still moves on. */
        if (length == 0)
            length = 1;

        next = text + length;
        while (is_space(*next))
            next++;

        cut = line == max_lines - 1 && *next != '\0';
        if (cut) {
            short room = (short)(width - CharWidth((unsigned char)kEllipsis[0]));
            short shorter = fitting(text, room);

            if (shorter < length)
                length = shorter;
        }
        while (length > 0 && is_space(text[length - 1]))
            length--;

        MoveTo(x, (short)(y + line * leading));
        DrawText((Ptr)text, 0, length);
        if (cut)
            DrawText((Ptr)kEllipsis, 0, 1);

        text = next;
    }
    return line;
}
