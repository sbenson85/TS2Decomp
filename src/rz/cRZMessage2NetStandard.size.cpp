#include "rz/cRZMessage2NetStandard.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"

#pragma comment(linker, "/alternatename:_ts2_cRZMessage2NetStandard_vftable=??_7cRZMessage2NetStandard@@6BcIGZMessage2NetStandard@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZMessage2NetStandard_serializable_vftable=??_7cRZMessage2NetStandard@@6BcIGZSerializable@@@")
#pragma comment(linker, "/alternatename:_ts2_cRZMessage2NetStandard_message_vftable=??_7cRZMessage2NetStandard@@6BcRZMessage2Standard@@@")

cRZMessage2NetStandard::cRZMessage2NetStandard() = default;
cRZMessage2NetStandard::~cRZMessage2NetStandard() = default;

cRZMessage2Standard *__cdecl cRZMessage2NetStandard::Create() { return new cRZMessage2NetStandard; }

bool cRZMessage2NetStandard::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cIGZMessage2NetStandard::kIid)
        *out = static_cast<cIGZMessage2NetStandard *>(this);
    else if (riid == kSerializableIid)
        *out = static_cast<cIGZSerializable *>(this);
    else
        return cRZMessage2Standard::QueryInterface(riid, out);
    AddRef();
    return true;
}

bool cRZMessage2NetStandard::Write(ifaces::cIGZOStream *stream)
{
    auto *const out = As<cIGZOStream>(stream);
    // ORIGINAL-BUG: the flag byte goes out with the counted object's bit, but the object is not sent, so the message read
    // back says it has an object that is null (0x1c094a).
    out->SetUint8(mFlags);
    out->SetUint32(mType);
    if (HasData1()) out->SetUint32(mData[0]);
    if (HasData2()) out->SetUint32(mData[1]);
    if (HasData3()) out->SetUint32(mData[2]);
    if (HasExtra()) {
        // A message to be sent carries an extra object that can be sent; the setter doesn't check it.
        auto *const extra = static_cast<cIGZSerializable *>(mExtra);
        out->SetUint32(extra->GetGZCLSID());
        extra->Write(stream);
    }
    if (HasString()) out->SetGZStr(mString);
    if (HasData4()) out->SetUint32(mData[3]);
    return true;
}

bool cRZMessage2NetStandard::Read(ifaces::cIGZIStream *stream)
{
    auto *const in = As<cIGZIStream>(stream);
    SetExtra(nullptr);
    SetString(nullptr);
    in->GetUint8(&mFlags);
    in->GetUint32(&mType);
    if (HasData1()) in->GetUint32(&mData[0]);
    if (HasData2()) in->GetUint32(&mData[1]);
    if (HasData3()) in->GetUint32(&mData[2]);
    if (HasExtra()) {
        uint32_t extraClass = 0; // DEVIATION(init): 0x1c0736 tests the word even when the stream had none to give
        in->GetUint32(&extraClass);
        cIGZSerializable *extra = nullptr;
        if (extraClass != 0 && static_cast<uint8_t>(GZCOM()->GetClassObject(extraClass, kSerializableIid, &extra)) != 0) {
            extra->Read(stream);
            SetExtra(extra);
            extra->Release();
        } else {
            SetExtra(nullptr); // clears the flag
        }
    }
    if (HasString()) {
        auto *const text = new cRZString;
        in->GetGZStr(text);
        SetString(text);
    }
    if (HasData4()) in->GetUint32(&mData[3]);
    return true;
}
