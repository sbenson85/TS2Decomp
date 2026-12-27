#include "ts/ObjectQueries.h"

#include "ifaces/GscObjectTable.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"

cITSObject *__cdecl ObjectOf(int32_t objectId)
{
    return static_cast<cITSObject *>(TSGlobals()->GetObjectTable()->FindObject(objectId));
}
