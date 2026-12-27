#include "ui/cTSUCPState.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUCPState_vftable=??_7cTSUCPState@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUCPState_state_vftable=??_7cTSUCPState@@6BcITSUCPState@@@")

// 0x671b29.
cTSUCPState::cTSUCPState() = default;

// 0x671d64 (deleting 0x671f42): the values go first, each variant released (inside the tree's erase helper, 0x213d61; the populated test compares the counts).
cTSUCPState::~cTSUCPState() = default;

// 0x6729fe: the state face for iid 0xedaf68b1 (counted), anything else cRZUnknown's.
bool cTSUCPState::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid == cITSUCPState::kIID) {
        *out = static_cast<cITSUCPState *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

// 0x67281e.
cRZVariant *cTSUCPState::FindValue(uint32_t key, bool create)
{
    auto found = mValues.find(key);
    if (found != mValues.end()) return found->second.Get();
    if (!create) return nullptr;
    return (mValues[key] = cRZAutoRefCount<cRZVariant>(new cRZVariant())).Get();
}

// 0x672b6b.
bool cTSUCPState::SetBool(uint32_t key, uint8_t value)
{
    cRZVariant *variant = FindValue(key, true);
    if (variant != nullptr) variant->SetValBool(value);
    return variant != nullptr;
}

// 0x672b45.
bool cTSUCPState::SetUint32(uint32_t key, uint32_t value)
{
    cRZVariant *variant = FindValue(key, true);
    if (variant != nullptr) variant->SetValUint32(value);
    return variant != nullptr;
}

// 0x672b1f.
bool cTSUCPState::SetSint32(uint32_t key, int32_t value)
{
    cRZVariant *variant = FindValue(key, true);
    if (variant != nullptr) variant->SetValSint32(value);
    return variant != nullptr;
}

// 0x6727fa.
bool cTSUCPState::GetBool(uint32_t key, uint8_t *out)
{
    cRZVariant *variant = FindValue(key, false);
    return variant != nullptr && variant->GetValBool(out);
}

// 0x6727d6.
bool cTSUCPState::GetUint32(uint32_t key, uint32_t *out)
{
    cRZVariant *variant = FindValue(key, false);
    return variant != nullptr && variant->GetValUint32(out);
}

// 0x6727b2.
bool cTSUCPState::GetSint32(uint32_t key, int32_t *out)
{
    cRZVariant *variant = FindValue(key, false);
    return variant != nullptr && variant->GetValSint32(out);
}
