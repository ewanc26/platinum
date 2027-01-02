/* sdk-stubs/QDOffscreen.h -- see MacTypes.h. */
#ifndef PLATINUM_STUB_QDOFFSCREEN_H
#define PLATINUM_STUB_QDOFFSCREEN_H

#include <MacTypes.h>

typedef struct StubCGrafPort *CGrafPtr;
typedef CGrafPtr GWorldPtr;
typedef struct StubGDevice **GDHandle;
typedef PixMapPtr *PixMapHandle;
typedef long GWorldFlags;
typedef short QDErr;

QDErr NewGWorld(GWorldPtr *offscreen, short depth, const Rect *bounds,
                CTabHandle table, GDHandle device, GWorldFlags flags);
void DisposeGWorld(GWorldPtr offscreen);
void GetGWorld(CGrafPtr *port, GDHandle *device);
void SetGWorld(CGrafPtr port, GDHandle device);
PixMapHandle GetGWorldPixMap(GWorldPtr offscreen);
Boolean LockPixels(PixMapHandle pixels);
void UnlockPixels(PixMapHandle pixels);

#endif
