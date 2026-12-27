#include "ts/cEdithObjectTypeAttribute.h"

#include <new>

cEdithObjectTypeAttribute *cEdithObjectTypeAttribute::Create()
{
    // The original then runs Init(0, 0) inline: id 0 and no values, as constructed.
    return new (std::nothrow) cEdithObjectTypeAttribute;
}

bool cEdithObjectTypeAttribute::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cEdithObjectTypeAttribute::Release()
{
    if (mRefCount < 2) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cEdithObjectTypeAttribute::Init(uint32_t id, uint32_t count)
{
    mId = id;
    mValues.assign(count, 0);
    return true;
}

uint16_t cEdithObjectTypeAttribute::GetValue(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mValues.size()) return 0;
    return mValues[static_cast<uint32_t>(index)];
}

void cEdithObjectTypeAttribute::SetValue(int32_t index, uint16_t value)
{
    if (index >= 0 && static_cast<uint32_t>(index) < mValues.size()) mValues[static_cast<uint32_t>(index)] = value;
}

void cEdithObjectTypeAttribute::ZeroValues() { mValues.assign(mValues.size(), 0); }
