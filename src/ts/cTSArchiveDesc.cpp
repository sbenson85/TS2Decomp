#include "ts/cTSArchiveDesc.h"

cITSArchiveDesc *__cdecl cTSArchiveDesc::Create() { return new cTSArchiveDesc; }

bool cTSArchiveDesc::QueryInterface(uint32_t riid, void **out)
{
    if (out == nullptr) return false;
    if (riid != kIid) return cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cITSArchiveDesc *>(this);
    AddRef();
    return true;
}

bool cTSArchiveDesc::GetString(uint32_t key, cIGZString *out)
{
    const auto found = mStrings.find(key);
    if (found == mStrings.end()) return false;
    *out = found->second;
    return true;
}

void cTSArchiveDesc::SetString(uint32_t key, const cIGZString *value) { mStrings[key] = *value; }

void cTSArchiveDesc::Clear() { mStrings.clear(); }
