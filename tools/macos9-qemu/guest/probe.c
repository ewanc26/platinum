/*
 * probe.c -- PlatinumQTProbe: run image_qt.c against the guest's QuickTime and
 * write what happened in a window (docs/TESTING_MACOS9.md). Test tooling only.
 *
 * It reads avatar.jpg, large.jpg (see images.py) and, if present, cdn.jpg from
 * its own folder. Any key quits.
 */

#include <stdio.h>
#include <string.h>

#include <CodeFragments.h>
#include <Events.h>
#include <Files.h>
#include <Fonts.h>
#include <Gestalt.h>
#include <Memory.h>
#include <Quickdraw.h>
#include <Windows.h>

#include "image_qt.h"

#define CYCLES 500
#define FILE_MAX 65536L

/* Component Manager, looked up by name as image_qt.c does. */
typedef struct probe_description {
    OSType type, subtype, manufacturer;
    unsigned long flags, mask;
} probe_description;

typedef void *(*probe_find_fn)(void *after, probe_description *wanted);
typedef long (*probe_count_fn)(void *component);

static WindowPtr window;
static short line_y = 14;
static short line_x = 8;

static void say(const char *text)
{
    unsigned char pname[256];
    size_t length = strlen(text);

    if (length > 255)
        length = 255;
    pname[0] = (unsigned char)length;
    memcpy(pname + 1, text, length);
    MoveTo(line_x, line_y);
    DrawString(pname);
    line_y = (short)(line_y + 13);
}

static void *symbol(const char *library_name, const char *name)
{
    unsigned char plib[64];
    unsigned char psym[64];
    unsigned char error_name[256];
    ConnectionID library;
    Ptr main_address = NULL;
    Ptr address = NULL;
    SymClass kind = 0;

    plib[0] = (unsigned char)strlen(library_name);
    memcpy(plib + 1, library_name, plib[0]);
    psym[0] = (unsigned char)strlen(name);
    memcpy(psym + 1, name, psym[0]);
    if (GetSharedLibrary(plib, kPowerPCArch, kReferenceCFrag,
                         &library, &main_address, error_name) != noErr ||
        FindSymbol(library, psym, &address, &kind) != noErr)
        return NULL;
    return address;
}

static long read_file(const char *name, unsigned char *out)
{
    unsigned char pname[64];
    short file = 0;
    long length = FILE_MAX;

    pname[0] = (unsigned char)strlen(name);
    memcpy(pname + 1, name, pname[0]);
    if (FSOpen(pname, 0, &file) != noErr)
        return 0;
    /* Only reaching the end of the file means all of it was read. */
    if (FSRead(file, &length, out) != eofErr)
        length = 0;
    FSClose(file);
    return length;
}

static long free_memory(void)
{
    long grow = 0;

    (void)MaxMem(&grow);
    return FreeMem() + grow;
}

static void pixel(short x, short y, char *out)
{
    RGBColor colour;

    GetCPixel(x, y, &colour);
    sprintf(out, "%d,%d,%d", colour.red >> 8, colour.green >> 8,
            colour.blue >> 8);
}

static void show(const platinum_picture *picture, short left, short top,
                 short side)
{
    Rect box;

    SetRect(&box, left, top, (short)(left + side), (short)(top + side));
    platinum_picture_draw(picture, window, &box);
}

static void symbols(void)
{
    static const char *const toolbox[] = {"OpenADefaultComponent",
                                          "CloseComponent"};
    static const char *const importer[] = {
        "GraphicsImportSetDataHandle", "GraphicsImportGetNaturalBounds",
        "GraphicsImportSetBoundsRect", "GraphicsImportSetGWorld",
        "GraphicsImportDraw"};
    char line[200];
    int i;

    for (i = 0; i < 2; i++) {
        sprintf(line, "InterfaceLib %s: %s", toolbox[i],
                symbol("InterfaceLib", toolbox[i]) != NULL ? "found"
                                                          : "MISSING");
        say(line);
    }
    for (i = 0; i < 5; i++) {
        sprintf(line, "QuickTimeLib %s: %s", importer[i],
                symbol("QuickTimeLib", importer[i]) != NULL ? "found"
                                                           : "MISSING");
        say(line);
    }
}

/* Open and close importers through the production signatures and count what
 * the Component Manager thinks is still open. */
static void signatures(const platinum_qt *qt)
{
    probe_find_fn find = NULL;
    probe_count_fn count = NULL;
    probe_description wanted = {'grip', 'JPEG', 0, 0, 0};
    void *address;
    void *component = NULL;
    void *instance = NULL;
    long before;
    long open_now = 0;
    short opened = -1;
    short closed = -1;
    long bad = 0;
    int i;
    char line[200];

    address = symbol("InterfaceLib", "FindNextComponent");
    memcpy(&find, &address, sizeof(address));
    address = symbol("InterfaceLib", "CountComponentInstances");
    memcpy(&count, &address, sizeof(address));
    if (find == NULL || count == NULL ||
        (component = find(NULL, &wanted)) == NULL) {
        say("component count: unavailable");
        return;
    }
    before = count(component);
    opened = qt->open_component('grip', 'JPEG', &instance);
    if (instance != NULL) {
        open_now = count(component);
        closed = qt->close_component(instance);
    }
    sprintf(line, "open %d, close %d; instances %ld, %ld open, %ld closed",
            (int)opened, (int)closed, before, open_now, count(component));
    say(line);
    for (i = 0; i < CYCLES; i++) {
        instance = NULL;
        if (qt->open_component('grip', 'JPEG', &instance) != noErr ||
            instance == NULL || qt->close_component(instance) != noErr)
            bad++;
    }
    sprintf(line, "%d open/close pairs: %ld failed, instances %ld", CYCLES,
            bad, count(component));
    say(line);
}

static void decodes(const platinum_qt *qt)
{
    static unsigned char jpeg[FILE_MAX];
    static unsigned char other[FILE_MAX];
    platinum_picture *small;
    platinum_picture *full;
    platinum_picture *picture;
    long length;
    long other_length;
    long before;
    long decoded = 0;
    char line[200];
    char a[20], b[20], c[20], d[20], e[20];
    short top;
    int i;

    length = read_file("avatar.jpg", jpeg);
    sprintf(line, "avatar.jpg: %ld bytes", length);
    say(line);
    if (length == 0) {
        say("avatar.jpg missing or unreadable: nothing below was tested");
        return;
    }
    small = platinum_qt_decode(qt, jpeg, length, 32);
    full = platinum_qt_decode(qt, jpeg, length, 128);
    say(small != NULL && full != NULL ? "decode at 32 and 128: ok"
                                      : "decode at 32 and 128: FAILED");
    top = line_y;
    show(full, 8, top, 128);
    show(small, 144, top, 32);
    /* Centres of: black square, red, green, blue, white. */
    pixel(24, (short)(top + 16), a);
    pixel(24, (short)(top + 48), b);
    pixel(104, (short)(top + 32), c);
    pixel(40, (short)(top + 96), d);
    pixel(104, (short)(top + 96), e);
    line_y = (short)(top + 142);
    sprintf(line, "128: black %s  red %s  green %s", a, b, c);
    say(line);
    sprintf(line, "128: blue %s  white %s", d, e);
    say(line);
    pixel(148, (short)(top + 4), a);
    pixel(148, (short)(top + 12), b);
    pixel(168, (short)(top + 8), c);
    pixel(152, (short)(top + 24), d);
    pixel(168, (short)(top + 24), e);
    sprintf(line, "32: black %s  red %s  green %s", a, b, c);
    say(line);
    sprintf(line, "32: blue %s  white %s", d, e);
    say(line);
    platinum_picture_dispose(small);
    platinum_picture_dispose(full);

    before = free_memory();
    for (i = 0; i < CYCLES; i++) {
        picture = platinum_qt_decode(qt, jpeg, length, 32);
        if (picture != NULL)
            decoded++;
        platinum_picture_dispose(picture);
    }
    sprintf(line, "%d decodes: %ld ok, free %ld before, %ld after", CYCLES,
            decoded, before, free_memory());
    say(line);

    /* The second column: the first is full. */
    line_x = 360;
    line_y = 14;
    other_length = read_file("large.jpg", other);
    if (other_length == 0) {
        say("large.jpg missing: size limit NOT tested");
    } else {
        picture = platinum_qt_decode(qt, other, other_length, 32);
        sprintf(line, "1100 px source (%ld bytes): %s", other_length,
                picture == NULL ? "refused" : "ACCEPTED");
        say(line);
        platinum_picture_dispose(picture);
    }

    picture = platinum_qt_decode(qt, jpeg, 100, 32);
    sprintf(line, "first 100 bytes only: %s",
            picture == NULL ? "refused" : "accepted");
    say(line);
    platinum_picture_dispose(picture);

    picture = platinum_qt_decode(qt, jpeg, length * 2 / 3, 32);
    sprintf(line, "first two thirds (%ld bytes): %s", length * 2 / 3,
            picture == NULL ? "refused" : "accepted");
    say(line);
    platinum_picture_dispose(picture);

    picture = platinum_qt_decode(
        qt, (const unsigned char *)"RIFF0000WEBPVP8 ", 16, 32);
    sprintf(line, "WebP header: %s",
            picture == NULL ? "refused" : "ACCEPTED");
    say(line);
    platinum_picture_dispose(picture);

    other_length = read_file("cdn.jpg", other);
    if (other_length > 0) {
        picture = platinum_qt_decode(qt, other, other_length, 96);
        sprintf(line, "cdn.jpg (%ld bytes): %s", other_length,
                picture != NULL ? "decoded" : "FAILED");
        say(line);
        show(picture, 390, 150, 96);
        platinum_picture_dispose(picture);
    }
}

int main(void)
{
    platinum_qt qt;
    Rect bounds;
    EventRecord event;
    long version = 0;
    char line[200];

    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitCursor();
    SetRect(&bounds, 4, 40, 636, 476);
    window = NewCWindow(NULL, &bounds, (ConstStr255Param)"\010QT probe", true, 0,
                        (WindowPtr)-1L, false, 0);
    if (window == NULL)
        return 1;
    SetPort(window);
    TextFont(0);
    TextSize(9);
    TextFont(3);

    (void)Gestalt('qtim', &version);
    sprintf(line, "QuickTime version %08lx", version);
    say(line);
    symbols();
    sprintf(line, "platinum_qt_load: %d", platinum_qt_load(&qt));
    say(line);
    if (qt.available) {
        signatures(&qt);
        decodes(&qt);
    }
    say("done; any key quits");

    for (;;) {
        if (WaitNextEvent(everyEvent, &event, 30, NULL)) {
            if (event.what == keyDown)
                break;
            if (event.what == updateEvt) {
                BeginUpdate(window);
                EndUpdate(window);
            }
        }
    }
    DisposeWindow(window);
    return 0;
}
