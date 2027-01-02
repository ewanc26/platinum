/*
 * image_qt.c -- see image_qt.h.
 *
 * Retro68 has import libraries for QuickTime but no declarations for the
 * Graphics Importer, so the signatures below are written here from Apple's
 * ImageCompression.h and Component Manager interfaces and resolved by name.
 * They are the one part of this file no compiler can check; PlatinumQTProbe
 * (docs/TESTING_MACOS9.md) exercises them in an emulated guest.
 */

#include "image_qt.h"

#include <CodeFragments.h>
#include <Memory.h>
#include <QDOffscreen.h>
#include <Quickdraw.h>
#include <stdlib.h>
#include <string.h>

struct platinum_picture {
    GWorldPtr world;
    Rect bounds;
};

#ifndef __m68k__
/* Pascal strings; "\p" is not C89. */
static unsigned char kQuickTimeLib[] = {
    12, 'Q', 'u', 'i', 'c', 'k', 'T', 'i', 'm', 'e', 'L', 'i', 'b'
};
static unsigned char kInterfaceLib[] = {
    12, 'I', 'n', 't', 'e', 'r', 'f', 'a', 'c', 'e', 'L', 'i', 'b'
};

/* Look `name` up in `library` and store it in the function pointer at `out`.
 * The copy avoids converting an object pointer to a function pointer, which
 * strict C89 does not allow. */
static int qt_symbol(ConnectionID library, const char *name, void *out)
{
    unsigned char pascal_name[64];
    Ptr address = NULL;
    SymClass symbol_class = 0;
    size_t length = strlen(name);

    if (length >= sizeof(pascal_name))
        return 0;
    pascal_name[0] = (unsigned char)length;
    memcpy(pascal_name + 1, name, length);
    if (FindSymbol(library, pascal_name, &address, &symbol_class) != noErr ||
        address == NULL)
        return 0;
    memcpy(out, &address, sizeof(address));
    return 1;
}

static int qt_library(unsigned char *name, ConnectionID *library)
{
    unsigned char error_name[256];
    Ptr main_address = NULL;

    return GetSharedLibrary(name, kPowerPCArch, kReferenceCFrag, library,
                            &main_address, error_name) == noErr;
}
#endif

int platinum_qt_load(platinum_qt *qt)
{
#ifndef __m68k__
    ConnectionID toolbox;
    ConnectionID quicktime;
#endif

    if (qt == NULL)
        return 0;
    memset(qt, 0, sizeof(*qt));
#ifndef __m68k__
    if (!qt_library(kQuickTimeLib, &quicktime) ||
        !qt_library(kInterfaceLib, &toolbox))
        return 0;
    qt->available =
        qt_symbol(toolbox, "OpenADefaultComponent", &qt->open_component) &&
        qt_symbol(toolbox, "CloseComponent", &qt->close_component) &&
        qt_symbol(quicktime, "GraphicsImportSetDataHandle", &qt->set_data) &&
        qt_symbol(quicktime, "GraphicsImportGetNaturalBounds",
                  &qt->natural_bounds) &&
        qt_symbol(quicktime, "GraphicsImportSetBoundsRect",
                  &qt->set_bounds) &&
        qt_symbol(quicktime, "GraphicsImportSetGWorld", &qt->set_gworld) &&
        qt_symbol(quicktime, "GraphicsImportDraw", &qt->draw);
#endif
    return qt->available;
}

/* Draw the opened importer into a new side x side GWorld. */
static platinum_picture *qt_render(const platinum_qt *qt, void *importer,
                                   short side)
{
    platinum_picture *picture;
    CGrafPtr old_port;
    GDHandle old_device;
    PixMapHandle pixels;
    Rect natural;
    int drawn = 0;

    memset(&natural, 0, sizeof(natural));
    if (qt->natural_bounds(importer, &natural) != 0 ||
        natural.right <= natural.left || natural.bottom <= natural.top ||
        (long)natural.right - natural.left > PLATINUM_QT_MAX_SOURCE_SIDE ||
        (long)natural.bottom - natural.top > PLATINUM_QT_MAX_SOURCE_SIDE)
        return NULL;

    picture = (platinum_picture *)malloc(sizeof(*picture));
    if (picture == NULL)
        return NULL;
    memset(picture, 0, sizeof(*picture));
    SetRect(&picture->bounds, 0, 0, side, side);
    if (NewGWorld(&picture->world, 32, &picture->bounds, NULL, NULL, 0) !=
            noErr ||
        picture->world == NULL) {
        free(picture);
        return NULL;
    }

    GetGWorld(&old_port, &old_device);
    SetGWorld(picture->world, NULL);
    pixels = GetGWorldPixMap(picture->world);
    if (LockPixels(pixels)) {
        EraseRect(&picture->bounds);
        drawn = qt->set_gworld(importer, picture->world, NULL) == 0 &&
                qt->set_bounds(importer, &picture->bounds) == 0 &&
                qt->draw(importer) == 0;
        UnlockPixels(pixels);
    }
    SetGWorld(old_port, old_device);

    if (!drawn) {
        platinum_picture_dispose(picture);
        return NULL;
    }
    return picture;
}

platinum_picture *platinum_qt_decode(const platinum_qt *qt,
                                     const unsigned char *bytes, long length,
                                     short side)
{
    platinum_picture *picture = NULL;
    Handle data;
    void *importer = NULL;

    if (qt == NULL || !qt->available || bytes == NULL || length < 4 ||
        side < 1)
        return NULL;
    /* The CDN also answers WebP, which QuickTime cannot read. */
    if (bytes[0] != 0xFF || bytes[1] != 0xD8 || bytes[2] != 0xFF)
        return NULL;

    data = NewHandle(length);
    if (data == NULL)
        return NULL;
    HLock(data);
    memcpy(*data, bytes, (size_t)length);
    HUnlock(data);

    if (qt->open_component('grip', 'JPEG', &importer) == noErr &&
        importer != NULL) {
        if (qt->set_data(importer, data) == 0)
            picture = qt_render(qt, importer, side);
        (void)qt->close_component(importer);
    }
    /* The importer only borrows the handle. */
    DisposeHandle(data);
    return picture;
}

void platinum_picture_draw(const platinum_picture *picture, WindowPtr window,
                           const Rect *dest)
{
    GrafPtr old_port;
    PixMapHandle pixels;

    if (picture == NULL || window == NULL || dest == NULL)
        return;
    pixels = GetGWorldPixMap(picture->world);
    if (!LockPixels(pixels))
        return;
    GetPort(&old_port);
    SetPort((GrafPtr)window);
    CopyBits((BitMap *)*pixels, &window->portBits, &picture->bounds, dest,
             srcCopy, NULL);
    SetPort(old_port);
    UnlockPixels(pixels);
}

void platinum_picture_dispose(platinum_picture *picture)
{
    if (picture == NULL)
        return;
    if (picture->world != NULL)
        DisposeGWorld(picture->world);
    free(picture);
}
