/*
 * test_image_qt.c -- host-side tests for the QuickTime wrapper against a fake
 * Code Fragment Manager, Graphics Importer and GWorld. It checks the order of
 * the calls, the refusals and that nothing is left allocated. It says nothing
 * about what QuickTime itself does: that has not been run.
 */

#include <CodeFragments.h>
#include <Memory.h>
#include <QDOffscreen.h>
#include <Quickdraw.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "image_qt.h"

static int failures;
static int checks;
/* What is open or allocated; all zero after any decode and dispose. */
static int handles, components, worlds, locks;
static const char *missing;  /* a symbol or library that is not there */
static const char *fail_at;  /* a call that fails */
static short source_side = 128;

static void check(int condition, const char *what)
{
    checks++;
    if (!condition) {
        failures++;
        printf("FAIL: %s\n", what);
    }
}

static int fails(const char *call)
{
    return fail_at != NULL && strcmp(fail_at, call) == 0;
}

static short fake_open(OSType type, OSType subtype, void **component)
{
    if (fails("open") || type != 'grip' || subtype != 'JPEG')
        return -1;
    components++;
    *component = &components;
    return 0;
}
static short fake_close(void *c) { (void)c; components--; return 0; }
static long fake_set_data(void *c, Handle h) { (void)c; (void)h; return fails("data"); }
static long fake_natural(void *c, Rect *r)
{
    (void)c;
    r->top = r->left = 0;
    r->right = r->bottom = source_side;
    return fails("natural");
}
static long fake_set_bounds(void *c, const Rect *r) { (void)c; (void)r; return fails("bounds"); }
static long fake_set_gworld(void *c, void *p, void *d) { (void)c; (void)p; (void)d; return fails("gworld"); }
static long fake_draw(void *c) { (void)c; return fails("draw"); }

OSErr GetSharedLibrary(ConstStr63Param library, OSType arch, LoadFlags flags,
                       ConnectionID *connection, Ptr *main_address,
                       Str255 error_name)
{
    (void)arch; (void)flags; (void)main_address; (void)error_name;
    if (missing != NULL && strlen(missing) == library[0] &&
        memcmp(missing, library + 1, library[0]) == 0)
        return -2804;
    *connection = (ConnectionID)&handles;
    return noErr;
}

OSErr FindSymbol(ConnectionID connection, ConstStr255Param name, Ptr *address,
                 SymClass *symbol_class)
{
    static struct { const char *name; void (*fn)(void); } table[7];
    char wanted[64];
    int i;

    (void)connection; (void)symbol_class;
    table[0].name = "OpenADefaultComponent"; table[0].fn = (void (*)(void))fake_open;
    table[1].name = "CloseComponent"; table[1].fn = (void (*)(void))fake_close;
    table[2].name = "GraphicsImportSetDataHandle"; table[2].fn = (void (*)(void))fake_set_data;
    table[3].name = "GraphicsImportGetNaturalBounds"; table[3].fn = (void (*)(void))fake_natural;
    table[4].name = "GraphicsImportSetBoundsRect"; table[4].fn = (void (*)(void))fake_set_bounds;
    table[5].name = "GraphicsImportSetGWorld"; table[5].fn = (void (*)(void))fake_set_gworld;
    table[6].name = "GraphicsImportDraw"; table[6].fn = (void (*)(void))fake_draw;
    memcpy(wanted, name + 1, name[0]);
    wanted[name[0]] = '\0';
    for (i = 0; i < 7; i++) {
        if (strcmp(wanted, table[i].name) == 0 &&
            (missing == NULL || strcmp(missing, wanted) != 0)) {
            memcpy(address, &table[i].fn, sizeof(*address));
            return noErr;
        }
    }
    return -2802;
}

Handle NewHandle(long size)
{
    Handle h;

    if (fails("handle"))
        return NULL;
    h = (Handle)malloc(sizeof(*h));
    *h = (Ptr)malloc((size_t)size);
    handles++;
    return h;
}
void DisposeHandle(Handle h) { free(*h); free(h); handles--; }
void HLock(Handle h) { (void)h; }
void HUnlock(Handle h) { (void)h; }

static PixMap pix;
static PixMapPtr pix_ptr = &pix;

QDErr NewGWorld(GWorldPtr *world, short depth, const Rect *bounds,
                CTabHandle table, GDHandle device, GWorldFlags flags)
{
    (void)depth; (void)bounds; (void)table; (void)device; (void)flags;
    if (fails("world"))
        return -108;
    *world = (GWorldPtr)&worlds;
    worlds++;
    return noErr;
}
void DisposeGWorld(GWorldPtr world) { (void)world; worlds--; }
void GetGWorld(CGrafPtr *port, GDHandle *device) { *port = NULL; *device = NULL; }
void SetGWorld(CGrafPtr port, GDHandle device) { (void)port; (void)device; }
PixMapHandle GetGWorldPixMap(GWorldPtr world) { (void)world; return &pix_ptr; }
Boolean LockPixels(PixMapHandle p) { (void)p; if (fails("lock")) return 0; locks++; return 1; }
void UnlockPixels(PixMapHandle p) { (void)p; locks--; }
void SetRect(Rect *r, short left, short top, short right, short bottom)
{
    r->left = left; r->top = top; r->right = right; r->bottom = bottom;
}
void EraseRect(const Rect *r) { (void)r; }
void GetPort(GrafPtr *port) { *port = NULL; }
void SetPort(GrafPtr port) { (void)port; }
void CopyBits(BitMap *s, BitMap *d, const Rect *sr, const Rect *dr, short mode,
              RgnHandle mask)
{
    (void)s; (void)d; (void)sr; (void)dr; (void)mode; (void)mask;
}

static int clean(void)
{
    return handles == 0 && components == 0 && worlds == 0 && locks == 0;
}

static const unsigned char kJpeg[] = { 0xFF, 0xD8, 0xFF, 0xE0 };
static const unsigned char kWebP[] = { 'R', 'I', 'F', 'F' };

int main(void)
{
    static const char *calls[] = {
        "handle", "open", "data", "natural", "world", "lock", "gworld",
        "bounds", "draw"
    };
    static const char *names[] = {
        "QuickTimeLib", "InterfaceLib", "CloseComponent", "GraphicsImportDraw"
    };
    platinum_qt qt;
    platinum_picture *picture;
    size_t i;

    for (i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        missing = names[i];
        check(platinum_qt_load(&qt) == 0 && !qt.available, names[i]);
        check(platinum_qt_decode(&qt, kJpeg, sizeof(kJpeg), 32) == NULL,
              "no QuickTime, no picture");
    }
    missing = NULL;
    check(platinum_qt_load(&qt) == 1, "QuickTime is found");

    picture = platinum_qt_decode(&qt, kJpeg, sizeof(kJpeg), 32);
    check(picture != NULL, "a JPEG decodes");
    check(handles == 0 && components == 0 && worlds == 1 && locks == 0,
          "only the GWorld is kept");
    platinum_picture_dispose(picture);
    check(clean(), "dispose frees it");

    check(platinum_qt_decode(&qt, kWebP, sizeof(kWebP), 32) == NULL && clean(),
          "not a JPEG");
    source_side = PLATINUM_QT_MAX_SOURCE_SIDE + 1;
    check(platinum_qt_decode(&qt, kJpeg, sizeof(kJpeg), 32) == NULL && clean(),
          "an oversized source");
    source_side = 0;
    check(platinum_qt_decode(&qt, kJpeg, sizeof(kJpeg), 32) == NULL && clean(),
          "an empty source");
    source_side = 128;

    for (i = 0; i < sizeof(calls) / sizeof(calls[0]); i++) {
        fail_at = calls[i];
        check(platinum_qt_decode(&qt, kJpeg, sizeof(kJpeg), 32) == NULL && clean(),
              calls[i]);
    }

    printf("image qt: %d checks, %d failures\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
