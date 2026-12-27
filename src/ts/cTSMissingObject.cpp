#include "ts/cTSMissingObject.h"

cTSMissingObject *__cdecl cTSMissingObject::Create() { return new cTSMissingObject; }

bool cTSMissingObject::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSMissingObject::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSMissingObject::Init(const cIGZString *name, uint32_t guid, int32_t objectType, int16_t saveIndex, uint32_t tileFlag,
                            uint32_t unidentified38)
{
    mName = *name;
    mGuid = guid;
    mObjectType = objectType;
    mSaveIndex = saveIndex;
    mTileFlag = tileFlag;
    mProxyGuid = unidentified38;
    return true;
}
