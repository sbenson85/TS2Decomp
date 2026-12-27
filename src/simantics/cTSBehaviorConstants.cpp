#include "simantics/cTSBehaviorConstants.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

#include <algorithm>
#include <new>

cTSBehaviorConstants *cTSBehaviorConstants::Create()
{
    return new (std::nothrow) cTSBehaviorConstants;
}

bool cTSBehaviorConstants::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kIid || riid == kSerializableIid)
        *out = static_cast<cITSBehaviorConstants *>(this);
    else if (riid == kPersistIid)
        *out = static_cast<cIGZPersistResource *>(this);
    else
        return false;
    AddRef();
    return true;
}

uint32_t cTSBehaviorConstants::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSBehaviorConstants::Write(ifaces::cIGZOStream *stream)
{
    // The name's bytes, then zeros up to the 0x40-byte field (none for a longer name, set through SetName).
    const uint32_t length = mName.Strlen();
    stream->SetVoid(mName.ToChar(), length);
    for (uint32_t i = length; i < kNameBytes; ++i) stream->SetUint8(0);
    const int32_t count = static_cast<int32_t>(GetCount());
    stream->SetSint16(static_cast<int16_t>((mFlag ? 0x8000 : 0) | (count & kMaxCount)));
    for (int32_t i = 0; i < count; ++i) stream->SetSint16(HasConstant(i) ? GetConstant(i) : 0);
    return stream->GetError() == 0;
}

bool cTSBehaviorConstants::Read(ifaces::cIGZIStream *stream)
{
    // UB-guard narrowing (0x46d120): the original ran an unbounded strlen over an uninitialized 0x40-byte stack buffer;
    // zero-initialize and scan bounded to the field instead.
    char text[kNameBytes] = {};
    stream->GetVoid(text, kNameBytes);
    const char *end = std::find(text, text + kNameBytes, '\0');
    mName.mString.assign(text, static_cast<size_t>(end - text));
    int16_t word = 0;
    stream->GetSint16(&word);
    const int32_t count = word & kMaxCount;
    mFlag = static_cast<uint8_t>((static_cast<uint16_t>(word) >> 15) & 1);
    mConstants.clear();
    for (int32_t i = 0; i < count; ++i) {
        int16_t value = 0;
        stream->GetSint16(&value);
        mConstants.emplace_hint(mConstants.end(), i, value);
    }
    return stream->GetError() == 0;
}

bool cTSBehaviorConstants::HasConstant(int32_t index)
{
    return mConstants.find(index) != mConstants.end();
}

int16_t cTSBehaviorConstants::GetConstant(int32_t index)
{
    const auto found = mConstants.find(index);
    return found == mConstants.end() ? int16_t(0) : found->second;
}

void cTSBehaviorConstants::SetConstant(int32_t index, int16_t value)
{
    mConstants[index] = value;
}

bool cTSBehaviorConstants::GetName(cIGZString *out)
{
    out->Copy(mName);
    return true;
}

void cTSBehaviorConstants::SetName(const cIGZString *name)
{
    mName.Copy(*name);
}
