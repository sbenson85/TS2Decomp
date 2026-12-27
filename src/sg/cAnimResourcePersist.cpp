// nGZSceneDBAnim::cAnimResource's persistence (lane 261120b, row AN-5b; members since lane 261122q): Read, GetTypeInfo
// and Write, the virtual base's slots 3-5 behind the image's vtordisp thunks (and our compiler's); the bodies take
// `this` = the virtual base (object + 0xc4). RVAs are 1.18.0.187.
#include "sg/cAnimResource.h"

#include "game/vtable.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIAnimTarget.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/RZAutoRef.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cEventChannel.h"
#include "sg/cSGResource.h"

#include <cstring>

namespace nGZSceneDBAnim {

namespace {

constexpr uint32_t kTargetListIid = 0xfb426c63; // the object Read hands to face slot 15
constexpr uint32_t kTargetIid = 0xa9de45ae;     // cIAnimTarget: each target read
constexpr char kTargetLabel[] = "AnimTarget(%d)"; // 0xe66048: formatted for each target written, then unused

// The type versions Read tests.
constexpr uint32_t kVersionNoRemap2 = 0x1a;  // below: a +0x84 of 2 becomes 100
constexpr uint32_t kVersionFloat90 = 0x1b;   // from: +0x90 is stored
constexpr uint32_t kVersionFloat94 = 0x1c;   // from: +0x94 is stored
constexpr uint32_t kVersionNoRemap = 0x1d;   // below: +0x84 values 11-29 move up 0x59, 30 and up 0xaa

} // namespace

// A release whose frame state terminates if it throws (the original's normal-path releases).
uint32_t cAnimResource::ReleaseOrTerminate(cIGZUnknown *object) noexcept { return object->Release(); }

void cAnimResource::ReleaseOnUnwind(void *object) noexcept
{
    RZAutoRef holder{object};
    holder.ReleaseUnguarded();
}

// 0xa0f880 (ret 4): the type record; cSGResource's part; the name and the event text; the floats and words in the
// layout's order, +0x84 remapped for old versions, +0x90 and +0x94 only from versions 0x1b and 0x1c; two bytes as
// booleans; an object of kTargetListIid handed to face slot 15; then a count and that many targets, each handed to face
// slot 18 and released. The objects are released at the end (and on unwind by their holders), the record's name last.
// The original also builds an empty string per target and only reads its text (no effect; not reproduced). Returns the
// name's release result, else the list's, else the count.
uint32_t cAnimResource::ReadAnimation(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    uint32_t result;
    try {
        cSGResource::Read(reader);
        reader->GetGZStr(&mName);
        reader->GetGZStr(&mEventText);
        mLengthTicks = reader->GetFloat32();
        mHeadingOffset = reader->GetFloat32();
        uint32_t mode = reader->GetUint32();
        mKind = mode;
        if (info.mVersion < kVersionNoRemap2 && mode == 2) {
            mode = 100;
            mKind = mode;
        }
        if (info.mVersion < kVersionNoRemap) {
            if (mode >= 30)
                mKind = mode + 0xaa;
            else if (mode >= 11)
                mKind = mode + 0x59;
        }
        mRate = reader->GetFloat32();
        mPhaseFraction = reader->GetFloat32();
        if (info.mVersion >= kVersionFloat90) mLength = reader->GetFloat32();
        if (info.mVersion >= kVersionFloat94) mUnidentified94 = reader->GetFloat32();
        mTurnAngle = reader->GetFloat32();
        mTime = reader->GetFloat32();
        mAuthoredScale = reader->GetFloat32();
        mGrowthSide = reader->GetFloat32();
        mRecordBits8To11 = reader->GetUint32();
        mHeaderFlagBit0 = reader->GetUint32() != 0;
        mHeaderFlagBit1 = reader->GetUint32() != 0;

        void *list = nullptr;
        uint32_t count;
        try {
            reader->GetObjectRef(kTargetListIid, &list);
            SetEventObject(list);
            count = reader->GetUint32();
            for (uint32_t i = 0; i < count; ++i) {
                void *target = nullptr;
                try {
                    reader->GetObjectRef(kTargetIid, &target);
                    AddTarget(target);
                } catch (...) {
                    ReleaseOnUnwind(target);
                    throw;
                }
                if (target) ReleaseOrTerminate(static_cast<cIGZUnknown *>(target));
            }
        } catch (...) {
            ReleaseOnUnwind(list);
            throw;
        }
        result = list ? ReleaseOrTerminate(static_cast<cIGZUnknown *>(list)) : count;
    } catch (...) {
        ReleaseOnUnwind(info.mName);
        throw;
    }
    if (info.mName) result = ReleaseOrTerminate(info.mName);
    return result;
}

// 0xa105f0 (ret 4; `this` is not read): the type record: a new cRZString("cAnimResource"), AddRef'd, the type id and
// version 0x1d.
cPersistTypeInfo cAnimResource::GetTypeInfo()
{
    cPersistTypeInfo info;
    cRZString *const name = new cRZString("cAnimResource");
    info.mName = name;
    info.mName->AddRef();
    info.mTypeId = cAnimResource::kTypeId;
    info.mVersion = cAnimResource::kVersion;
    return info;
}

// 0xa106c0 (ret 4): the type record (its name released after, and on unwind by its holder); cSGResource's part; the
// name and the event text; the face's getters (slots 36-54, through the vbtable each time) in the order Read reads
// the fields; the +0x38 object's slot-15 answer as an object (0 without one); the target count (slot 51) and each
// target (slot 20) as an object, the count re-read after each. Each target first formats a label with its index into
// a local string that is not used (kept: it allocates for a long label). Returns the last count read.
uint32_t cAnimResource::WriteAnimation(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cAnimResource::GetTypeInfo();
    cPersistTypeInfo *const record = &info;
    try {
        writer->WriteTypeInfo(record);
    } catch (...) {
        ReleaseOnUnwind(info.mName);
        throw;
    }
    if (info.mName) ReleaseOrTerminate(info.mName);
    cSGResource::WriteResource(writer);
    writer->WriteGZStr(&mName);
    writer->WriteGZStr(&mEventText);
    writer->SetFloat32(Word0AsFloat());
    writer->SetFloat32(RecordFloat1C());
    writer->SetUint32(Kind());
    writer->SetFloat32(Rate());
    writer->SetFloat32(PhaseFraction());
    writer->SetFloat32(Length());
    writer->SetFloat32(RecordFloat2C());
    writer->SetFloat32(TurnAngle());
    writer->SetFloat32(Time());
    writer->SetFloat32(RecordFloat38());
    writer->SetFloat32(RecordFloat3C());
    writer->SetUint32(RecordField8Bits8To11());
    writer->SetUint32(HeaderFlagBit0());
    writer->SetUint32(HeaderFlagBit1());
    cIEventChannel *const held = mEventChannel;
    writer->WriteFlaggedObject(held ? held->AsPersistConst() : nullptr);
    writer->SetUint32(TargetCount());

    uint32_t i = 0;
    uint32_t count = TargetCount();
    while (i < count) {
        {
            cRZString text;
            text.Sprintf(kTargetLabel, i);
            writer->WriteFlaggedObject(GetTarget(i));
        }
        ++i;
        count = TargetCount();
    }
    return count;
}

void cAnimResource::Read(ifaces::cIGZPersistReader *reader) { ReadAnimation(reader); }
void cAnimResource::Write(ifaces::cIGZPersistWriter *writer) { WriteAnimation(writer); }
const void *cAnimResource::GetRecord18() { return kRecord18; }
const void *cAnimResource::GetRecord19() { return kRecord19; }

// ---- the adapters (the virtual base's bodies, this = object + 0xc4) ----

namespace {
// The secondary is a virtual base (no static_cast down from it): its static distance.
cAnimResource *FromSecondary(void *secondary)
{
    return reinterpret_cast<cAnimResource *>(static_cast<uint8_t *>(secondary) - cAnimResource::kSecondaryOffset);
}
} // namespace

uint32_t __fastcall cAnimResourceAdapters::Read(void *secondary, void *, ifaces::cIGZPersistReader *reader)
{
    __assume(secondary != nullptr);
    [[msvc::forceinline_calls]] return FromSecondary(secondary)->ReadAnimation(reader);
}

cPersistTypeInfo *__fastcall cAnimResourceAdapters::GetTypeInfo(void *secondary, void *, cPersistTypeInfo *out)
{
    __assume(secondary != nullptr);
    *out = FromSecondary(secondary)->cAnimResource::GetTypeInfo();
    return out;
}

uint32_t __fastcall cAnimResourceAdapters::Write(void *secondary, void *, ifaces::cIGZPersistWriter *writer)
{
    __assume(secondary != nullptr);
    [[msvc::forceinline_calls]] return FromSecondary(secondary)->WriteAnimation(writer);
}

} // namespace nGZSceneDBAnim
