#include "ts/cTSPersistGroupIDTranslation.h"

cITSPersistGroupIDTranslation *__cdecl cTSPersistGroupIDTranslation::Create() { return new cTSPersistGroupIDTranslation; }

bool cTSPersistGroupIDTranslation::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSPersistGroupIDTranslation::kIid)
        *out = static_cast<cITSPersistGroupIDTranslation *>(this);
    else if (riid == kKeyTranslationIid)
        *out = static_cast<cITSPersistKeyTranslation *>(this);
    else
        return cRZUnknown::QueryInterface(riid, out);
    AddRef();
    return true;
}

void cTSPersistGroupIDTranslation::SetGroupTranslation(uint32_t from, uint32_t to) { mGroups[from] = to; }

bool cTSPersistGroupIDTranslation::TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to)
{
    *to = *from;
    const auto listed = mGroups.find(from->group);
    if (listed != mGroups.end()) {
        to->group = listed->second;
        return true;
    }
    if (mDefaultGroup == 0) return false;
    to->group = mDefaultGroup;
    return true;
}
