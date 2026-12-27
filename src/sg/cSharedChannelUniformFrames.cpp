// nGZSceneDBAnim::cSharedChannelUniformFrames (lane 261116o, row AN-1g; own slots lane 261117e, row AN-1g2; real C++
// inheritance since lane 261122l): the special members, the stream and the frame list slots (declarations in
// cSharedChannelUniformFrames.h).
#include "sg/cSharedChannelUniformFrames.h"

#include "game/vtable.h"
#include "ifaces/cIChannelData.h"
#include "ifaces/cIChannelType.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "sg/cChannelStrategy.h"
#include "sg/cTSSGSystemRefs.h"

#include <new>
#include <string>

// The constructor's hook target (AN_cSharedChannelUniformFrames_Constructor, cSharedChannelUniformFrames.h).
#pragma comment(linker, "/alternatename:_AN_cSharedChannelUniformFrames_Constructor=??0cSharedChannelUniformFrames@nGZSceneDBAnim@@QAE@XZ")

namespace nGZSceneDBAnim {
namespace {

constexpr uint32_t kTypeId = 0x5b1aa574;
constexpr uint32_t kListIid = 0x5b1aa57c;
constexpr uint32_t kFrameClass = 0x3b071a5b;
constexpr uint32_t kFrameIid = 0xbb017251;
constexpr float kFramesPerSecond = 30.0f;
constexpr float kMillisecondsPerSecond = 1000.0f;

// Frames implement ifaces::cIChannelData (AddRef/Release through their virtual base at vbptr +4).

// A type record's name, released on unwind while it is held.
struct TypeInfoGuard {
    cPersistTypeInfo *record;
    ~TypeInfoGuard()
    {
        if (record && record->mName) record->mName->Release();
    }
};

} // namespace

// ---- the special members ------------------------------------------------------------------------------------------

// 0x9e5a60.
cSharedChannelUniformFrames::cSharedChannelUniformFrames() : mFrames() {}

// 0x9e5b20. The frames' vector and cSharedChannel's members go after this body.
cSharedChannelUniformFrames::~cSharedChannelUniformFrames() {}

// 0x9e62c0. The original's operator new throws on failure; its null check is kept.
cISharedChannel *cSharedChannelUniformFrames::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cSharedChannelUniformFrames *const object = new (block) cSharedChannelUniformFrames();
    return object;
}

// 0x9e6330.
uint32_t UniformFramesTypeId() { return kTypeId; }

// ---- cISharedChannel ----------------------------------------------------------------------------------------------

// 0x9e64d0.
bool cSharedChannelUniformFrames::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kListIid) return cSharedChannel::QueryInterface(riid, ppv);
    *ppv = static_cast<cISharedChannelUniformFrames *>(this);
    AddRef();
    return true;
}

// 0x9e6540: ReadFrames's work.
void cSharedChannelUniformFrames::Read(ifaces::cIGZPersistReader *reader) { ReadFrames(reader); }

// The stream's type record (its name held to the end), cSharedChannel's fields, the frame count, then with frames a
// flag word and, for each frame, a new frame from the framework (class 0x3b071a5b) given the target, the flag and the
// values (the target's component count of them), appended (list slot 2). Returns the eax the last Release left. The
// original never checks the framework's result: a frame it does not make crashes it, as here.
// ORIGINAL-BUG: the record's name is released on unwind only once the stream's call has returned: a name the stream
// hands out before throwing leaks.
uint32_t cSharedChannelUniformFrames::ReadFrames(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo record{};
    reader->ReadTypeInfo(&record);
    TypeInfoGuard guard{&record};
    cSharedChannel::ReadChannel(reader);
    uint32_t count = reader->GetUint32();
    uint32_t result = 0;
    if (count != 0) {
        const bool flag = reader->GetUint32() != 0;
        const uint32_t components = GetTarget()->Count();
        do {
            nTSSG::SGVirtualRef frame;
            cIGZCOM *const framework = GZCOM();
            framework->GetClassObject(kFrameClass, kFrameIid, &frame.mObject);
            auto *const frameData = As<ifaces::cIChannelData>(frame.mObject);
            frameData->SetType(GetTarget());
            frameData->SetFlag(flag ? 1 : 0);
            reader->GetFloat32Array(frameData->GetValues(), components);
            PushBack(frame.mObject);
            if (frame.mObject) {
                void *const object = frame.mObject;
                frame.mObject = nullptr;
                result = nTSSG::CountedBase(object, 4)->Release();
            }
        } while (--count != 0);
    }
    guard.record = nullptr;
    if (record.mName) result = record.mName->Release();
    return result;
}

// 0x9e67f0. A new cRZString holding the class name (27 characters, so the std::string allocates); its block is freed
// when that allocation throws. The original does not check the allocation.
cPersistTypeInfo cSharedChannelUniformFrames::GetTypeInfo()
{
    auto *string = static_cast<::cRZString *>(::operator new(sizeof(::cRZString)));
    try {
        ::new (string) ::cRZString("cSharedChannelUniformFrames");
    } catch (...) {
        ::operator delete(string);
        throw;
    }
    cPersistTypeInfo info;
    info.mName = reinterpret_cast<cIGZUnknown *>(string);
    info.mName->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 5;
    return info;
}

// 0x9e68e0: WriteFrames's work.
void cSharedChannelUniformFrames::Write(ifaces::cIGZPersistWriter *writer) { WriteFrames(writer); }

// The type record (this class's own, released after), cSharedChannel's fields, the frame count (list slot 5), then
// with frames the first frame's flag byte and each frame's values (with the target's component count). Returns the
// last frame count asked, 0 with no frames.
uint32_t cSharedChannelUniformFrames::WriteFrames(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo type;
    {
        type = cSharedChannelUniformFrames::GetTypeInfo();
        TypeInfoGuard guard{&type};
        writer->WriteTypeInfo(&type);
        guard.record = nullptr;
    }
    if (type.mName) type.mName->Release();
    cSharedChannel::WriteChannel(writer);
    writer->SetUint32(static_cast<uint32_t>(Count()));
    if (Count() == 0) return 0;
    writer->SetUint32(uint32_t(As<ifaces::cIChannelData>(mFrames.data()[0].mObject)->GetFlag()));
    const uint32_t components = GetTarget()->Count();
    int32_t count;
    for (int32_t i = 0; i < (count = Count()); ++i)
        writer->SetFloat32Array(const_cast<float *>(As<ifaces::cIChannelData>(mFrames.data()[i].mObject)->GetSource()),
                                components);
    return static_cast<uint32_t>(count);
}

// 0x9e6120. The first frame's values against each later frame's, component by component (a NaN never equal).
bool cSharedChannelUniformFrames::IsConstant()
{
    const int32_t count = Count();
    if (count > 0) {
        const int32_t components = static_cast<int32_t>(GetTarget()->Count());
        const float *const first = As<ifaces::cIChannelData>(FrameAt(0))->GetSource();
        for (int32_t i = 1; i < count; ++i) {
            const float *const values = As<ifaces::cIChannelData>(FrameAt(i))->GetSource();
            for (int32_t j = 0; j < components; ++j) {
                if (!(values[j] == first[j])) {
                    SetFlag(false);
                    return false;
                }
            }
        }
    }
    SetFlag(true);
    return true;
}

// 0x9e6450.
void cSharedChannelUniformFrames::Collapse()
{
    IsConstant();
    if (!GetFlag()) return;
    for (int32_t i = Count() - 1; i > 0; --i) EraseAt(static_cast<uint32_t>(i));
}

// 0x9e5f90. The frame times are index * 1000 / 30 milliseconds; the indexes come from truncating time * 30 / 1000.
uint32_t cSharedChannelUniformFrames::ForEachBetween(float from, float to, float, uint32_t visitor)
{
    const bool skipEqual = static_cast<uint8_t>(visitor) != 0;
    if (GetTarget() == nullptr) return 0;
    if (GetTarget()->GetHandler() == nullptr) return 0;
    if (from > to) return 0;
    if (skipEqual && from == to) return 0;
    const int32_t count = Count();
    auto *const sink = As<cIChannelStrategy>(GetTarget()->GetHandler());
    int32_t start = static_cast<int32_t>(from * kFramesPerSecond / kMillisecondsPerSecond);
    const float startTime = static_cast<float>(start) * kMillisecondsPerSecond / kFramesPerSecond;
    if (from > startTime)
        ++start;
    else if (startTime == from && start > 0)
        ++start;
    int32_t end = static_cast<int32_t>(to * kFramesPerSecond / kMillisecondsPerSecond);
    const float endTime = static_cast<float>(end) * kMillisecondsPerSecond / kFramesPerSecond;
    if (endTime > to)
        --end;
    else if (endTime == to && end < count - 1)
        --end;
    if (start > end || start >= count || end < 0) return 0;
    const int32_t last = end < count ? end : count - 1;
    for (int32_t i = start < 0 ? 0 : start; i <= last; ++i)
        sink->Clear(As<ifaces::cIChannelData>(FrameAt(i)));
    return 0;
}

// Slot 17's shared body.
uint32_t cSharedChannelUniformFrames::ApplyCached(float, uint32_t, uint32_t, uint32_t) { return 0; }

// 0x9e5c70. `out` must share this channel's target (its slot 5), and that target its slot 0 or slot 4. Before 0 the
// first frame is applied to it (its values through out's slot 3, its flag byte through slot 4); at or after the last
// frame the last; otherwise the two frames around `time` go to the target evaluator's slot 2 with their weights.
// ORIGINAL-BUG: when the last frame is null the in-between path runs with an index past the end (no bounds check); a
// NaN time gives index 0x80000000, which GetFrame's index * 4 wraps to frame 0.
uint32_t cSharedChannelUniformFrames::Apply(float time, int32_t *, void *out)
{
    if (out == nullptr) return 0;
    auto *const outData = As<ifaces::cIChannelData>(out);
    if (outData->GetType() == nullptr) return 0;
    if (GetTarget() == nullptr) return 0;
    ifaces::cIChannelType *const target = GetTarget();
    ifaces::cIChannelType *const theirs = outData->GetType();
    if (theirs != target) return 0;
    const uint32_t theirFirst = theirs->ComponentCount(); // theirs asked first each time
    if (theirFirst != target->ComponentCount()) {
        const auto *const theirFourth = theirs->GetHandler();
        if (theirFourth != target->GetHandler()) return 0;
    }
    if (Count() == 0) return 0;
    if (0.0f > time) {
        if (GetFrame(0) == nullptr) return 0;
        outData->SetValues(As<ifaces::cIChannelData>(GetFrame(0))->GetSource());
        outData->SetFlag(As<ifaces::cIChannelData>(GetFrame(0))->GetFlag());
        return 1;
    }
    const int32_t index = static_cast<int32_t>(time * kFramesPerSecond / kMillisecondsPerSecond);
    if (index >= Count() - 1 && GetFrame(Count() - 1) != nullptr) {
        outData->SetValues(As<ifaces::cIChannelData>(GetFrame(Count() - 1))->GetSource());
        auto *const last = As<ifaces::cIChannelData>(GetFrame(Count() - 1));
        outData->SetFlag(last->GetFlag());
        return 1;
    }
    if (GetFrame(index) == nullptr) return 0;
    const int32_t next = index + 1;
    if (GetFrame(next) == nullptr) return 0;
    const float weight =
        (static_cast<float>(next) * kMillisecondsPerSecond / kFramesPerSecond - time) * kFramesPerSecond /
        kMillisecondsPerSecond;
    auto *const evaluator = As<cIChannelStrategy>(GetTarget()->GetHandler());
    const float otherWeight = 1.0f - weight;
    auto *const nextFrame = As<ifaces::cIChannelData>(GetFrame(next));
    auto *const frame = As<ifaces::cIChannelData>(GetFrame(index));
    evaluator->Blend2(outData, frame, weight, nextFrame, otherWeight, false);
    return 1;
}

// 0x9e6220.
float cSharedChannelUniformFrames::Duration()
{
    if (Count() <= 1) return 0.0f;
    return static_cast<float>(Count() - 1) * kMillisecondsPerSecond / kFramesPerSecond;
}

// 0x9e63b0.
uint32_t cSharedChannelUniformFrames::ReplacesBase()
{
    if (Count() == 0) return 0;
    return As<ifaces::cIChannelData>(GetFrame(0))->GetFlag();
}

// ---- cISharedChannelUniformFrames ---------------------------------------------------------------------------------

void *cSharedChannelUniformFrames::GetFrame(int32_t index) { return mFrames.data()[index].mObject; }
void *cSharedChannelUniformFrames::FrameAt(int32_t index) { return mFrames.data()[index].mObject; }
int32_t cSharedChannelUniformFrames::Count() { return static_cast<int32_t>(mFrames.size()); }

// 0x9e5bb0. The frame is held in a local reference while it is appended (copied in place, or by the growing insert),
// then the local released.
void cSharedChannelUniformFrames::PushBack(void *frame)
{
    nTSSG::SGVirtualRef local;
    local.mObject = frame;
    if (frame) nTSSG::CountedBase(frame, 4)->AddRef();
    mFrames.push_back(local);
}

// 0x9e66d0. The later frames are assigned down one place (the new one AddRef'd before the old one is released, both
// through their virtual bases; nothing when they are the same), then the last one released and dropped.
void cSharedChannelUniformFrames::EraseAt(uint32_t index)
{
    nTSSG::SGVirtualRef *const last = mFrames.data() + mFrames.size();
    for (nTSSG::SGVirtualRef *to = mFrames.data() + index, *from = to + 1; from != last; ++to, ++from) {
        void *const old = to->mObject;
        void *const value = from->mObject;
        if (value == old) continue;
        if (value) nTSSG::CountedBase(value, 4)->AddRef();
        to->mObject = value;
        if (old) nTSSG::CountedBase(old, 4)->Release();
    }
    mFrames.pop_back();
}

// 0x9e6360.
int32_t cSharedChannelUniformFrames::IndexOf(void *frame, uint32_t start)
{
    const uint32_t count = static_cast<uint32_t>(static_cast<int32_t>(mFrames.size()));
    for (uint32_t i = start; i < count; ++i)
        if (mFrames.data()[i].mObject == frame) return static_cast<int32_t>(i);
    return -1;
}

// 0x9e62b0.
float cSharedChannelUniformFrames::FrameSeconds() { return 0.03f; }

// 0x9e67e0.
float cSharedChannelUniformFrames::FrameMilliseconds() { return 33.333332f; }

// ---- the hooks' adapters ------------------------------------------------------------------------------------------

namespace {
using Adapters = cSharedChannelUniformFramesAdapters;
// The object from the face's static place (the image's `this` for each face's bodies).
cSharedChannelUniformFrames *FromFace(void *face)
{
    return reinterpret_cast<cSharedChannelUniformFrames *>(static_cast<uint8_t *>(face) -
                                                           cSharedChannelUniformFrames::kFaceOffset);
}
cSharedChannelUniformFrames *FromList(void *list)
{
    return reinterpret_cast<cSharedChannelUniformFrames *>(static_cast<uint8_t *>(list) -
                                                           cSharedChannelUniformFrames::kFrameFaceOffset);
}
} // namespace

void __fastcall Adapters::Destruct(Object *self, void *)
{
    self->cSharedChannelUniformFrames::~cSharedChannelUniformFrames();
}
Adapters::Object *__fastcall Adapters::DeletingDestructor(Object *self, void *, uint32_t flags)
{
    self->cSharedChannelUniformFrames::~cSharedChannelUniformFrames();
    if (flags & 1) ::operator delete(self, cSharedChannelUniformFrames::kSize);
    return self;
}
bool __fastcall Adapters::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::QueryInterface(riid, ppv);
}
uint32_t __fastcall Adapters::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::ReadFrames(reader);
}
SharedChannelTypeName *__fastcall Adapters::GetTypeName(void *face, void *, SharedChannelTypeName *out)
{
    cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = FromFace(face)->cSharedChannelUniformFrames::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall Adapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::WriteFrames(writer);
}
bool __fastcall Adapters::IsConstant(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::IsConstant();
}
void __fastcall Adapters::Collapse(void *face, void *)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelUniformFrames::Collapse();
}
void __fastcall Adapters::ForEachFrameBetween(void *face, void *, float from, float to, float step, uint32_t visitor)
{
    [[msvc::forceinline_calls]] FromFace(face)->cSharedChannelUniformFrames::ForEachBetween(from, to, step, visitor);
}
bool __fastcall Adapters::Apply(void *face, void *, float time, int32_t *ids, void *out)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::Apply(time, ids, out) != 0;
}
float __fastcall Adapters::Duration(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::Duration();
}
uint32_t __fastcall Adapters::FirstFrameFlag(void *face, void *)
{
    [[msvc::forceinline_calls]] return FromFace(face)->cSharedChannelUniformFrames::ReplacesBase();
}
void __fastcall Adapters::PushBack(void *list, void *, void *frame)
{
    [[msvc::forceinline_calls]] FromList(list)->cSharedChannelUniformFrames::PushBack(frame);
}
void __fastcall Adapters::EraseAt(void *list, void *, uint32_t index)
{
    [[msvc::forceinline_calls]] FromList(list)->cSharedChannelUniformFrames::EraseAt(index);
}
int32_t __fastcall Adapters::IndexOf(void *list, void *, void *frame, uint32_t start)
{
    [[msvc::forceinline_calls]] return FromList(list)->cSharedChannelUniformFrames::IndexOf(frame, start);
}
float __fastcall Adapters::FrameSeconds(void *list, void *)
{
    [[msvc::forceinline_calls]] return FromList(list)->cSharedChannelUniformFrames::FrameSeconds();
}
float __fastcall Adapters::FrameMilliseconds(void *list, void *)
{
    [[msvc::forceinline_calls]] return FromList(list)->cSharedChannelUniformFrames::FrameMilliseconds();
}

} // namespace nGZSceneDBAnim
