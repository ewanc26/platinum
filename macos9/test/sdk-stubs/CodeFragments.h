/* sdk-stubs/CodeFragments.h -- see MacTypes.h. */
#ifndef PLATINUM_STUB_CODEFRAGMENTS_H
#define PLATINUM_STUB_CODEFRAGMENTS_H

#include <MacTypes.h>

typedef struct StubCFragConnection *ConnectionID;
typedef unsigned char SymClass;
typedef unsigned long LoadFlags;
typedef const unsigned char *ConstStr63Param;

#define kPowerPCArch 'pwpc'
#define kReferenceCFrag 1

OSErr GetSharedLibrary(ConstStr63Param library, OSType arch,
                       LoadFlags flags, ConnectionID *connection,
                       Ptr *main_address, Str255 error_name);
OSErr FindSymbol(ConnectionID connection, ConstStr255Param name,
                 Ptr *address, SymClass *symbol_class);

#endif
