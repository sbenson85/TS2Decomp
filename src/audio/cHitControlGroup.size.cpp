// cHitControlGroup (lane 261223o): see cHitControlGroup.h. The game built this module for size (/O1).
#include "audio/cHitControlGroup.h"

// 0xb2e181
bool cHitControlGroup::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIHitControlGroup::kIid) return false;
    *out = static_cast<cIHitControlGroup *>(this);
    AddRef();
    return true;
}

// 0xb2e3b1
uint32_t cHitControlGroup::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// +4 slot 33, 0xb2e587
bool cHitControlGroup::UnidentifiedSlot33(uint32_t name)
{
    mName.Copy(*reinterpret_cast<const cIGZString *>(name));
    return true;
}

// +4 slot 34 (folded 0x96a874)
bool cHitControlGroup::UnidentifiedSlot34(int32_t *name)
{
    reinterpret_cast<cIGZString *>(name)->Copy(mName);
    return true;
}
