/* sdk-stubs/Scrap.h -- see MacTypes.h. */
#ifndef PLATINUM_STUB_SCRAP_H
#define PLATINUM_STUB_SCRAP_H

#include <MacTypes.h>

long ZeroScrap(void);
long PutScrap(long length, ResType theType, const void *source);
long GetScrap(Handle destination, ResType theType, long *offset);

#endif
