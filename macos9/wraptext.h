#ifndef PLATINUM_WRAPTEXT_H
#define PLATINUM_WRAPTEXT_H

#include <MacTypes.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Draw MacRoman `text` from (x, y) in the current port as at most `max_lines`
 * lines of `width` pixels, `leading` apart, measured in the port's font. Lines
 * break at spaces and line breaks; a word wider than a line is split. When the
 * text does not fit, the last line ends in an ellipsis. Returns the number of
 * lines drawn. NULL or empty text draws nothing.
 */
short platinum_draw_wrapped(const char *text, short x, short y, short width,
                            short leading, short max_lines);

#ifdef __cplusplus
}
#endif

#endif
