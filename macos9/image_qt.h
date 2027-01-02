#ifndef PLATINUM_IMAGE_QT_H
#define PLATINUM_IMAGE_QT_H

#include <MacTypes.h>
#include <Windows.h>

#ifdef __cplusplus
extern "C" {
#endif

/*
 * JPEG decoding with the QuickTime that Mac OS 9 ships (docs/adr/0013). The
 * Graphics Importer reads the file and draws it into an offscreen GWorld at the
 * size asked for, so no decoder is compiled into Platinum.
 *
 * QuickTime is looked up at run time through the Code Fragment Manager, not
 * linked: a Mac with it removed still launches Platinum and shows no pictures.
 * On 68k it is never looked up (ADR 0010: 68k is not a network client).
 * Checked under QEMU with QuickTime 5.0.2 (docs/TESTING_MACOS9.md), not on a
 * Mac.
 */

/* The largest source side accepted, in pixels, whatever size is drawn. */
#define PLATINUM_QT_MAX_SOURCE_SIDE 1024

typedef struct platinum_qt {
    int available;
    short (*open_component)(OSType type, OSType subtype, void **component);
    short (*close_component)(void *component);
    long (*set_data)(void *component, Handle data);
    long (*natural_bounds)(void *component, Rect *bounds);
    long (*set_bounds)(void *component, const Rect *bounds);
    long (*set_gworld)(void *component, void *port, void *device);
    long (*draw)(void *component);
} platinum_qt;

/* A decoded picture. Opaque: it owns an offscreen GWorld. */
typedef struct platinum_picture platinum_picture;

/* Find QuickTime. Returns 1, and sets qt->available, when every call is there. */
int platinum_qt_load(platinum_qt *qt);

/*
 * Decode `length` bytes of JPEG into a side x side picture. Returns NULL when
 * QuickTime is not there, the bytes are not a JPEG, the image is larger than
 * PLATINUM_QT_MAX_SOURCE_SIDE, or anything fails; nothing is left allocated.
 * The bytes may be freed afterwards.
 */
platinum_picture *platinum_qt_decode(const platinum_qt *qt,
                                     const unsigned char *bytes, long length,
                                     short side);

/* Copy the picture into `window` at `dest`. */
void platinum_picture_draw(const platinum_picture *picture, WindowPtr window,
                           const Rect *dest);

/* NULL is allowed. */
void platinum_picture_dispose(platinum_picture *picture);

#ifdef __cplusplus
}
#endif

#endif
