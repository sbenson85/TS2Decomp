// nTSSG::cChannelFunction and nTSSG::cSharedChannelFunction (lane 261124t): the clock hands and turning platforms
// (layout, kinds and RVAs: src/sg/nTSSGChannelFunction.h).
#include "sg/nTSSGChannelFunction.h"

#include "compgeom/Matrix4.h"
#include "game/vtable.h"
#include "ifaces/WorldClock.h"
#include "ifaces/cIChoreoQueue.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "ifaces/cITSGlobals.h"
#include "rz/RZMemory.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"

#include <cmath>
#include <cstring>
#include <new>

// The constructors' hook targets (nTSSGChannelFunction.h).
#pragma comment(linker, "/alternatename:_AN_nTSSG_cChannelFunction_Constructor=??0cChannelFunction@nTSSG@@QAE@XZ")
#pragma comment(linker, \
                "/alternatename:_AN_nTSSG_cSharedChannelFunction_Constructor=??0cSharedChannelFunction@nTSSG@@QAE@XZ")

namespace nTSSG {

namespace {

constexpr int32_t kNoTime = nGZSceneDBAnim::cChannelFunction::kNoTime;
constexpr float kPi = 3.1415927f;

// Owned static accessors (bound once to avoid bare ts2_rva_* names in logic).
inline cChannelFunctionPool &ChannelFunctionPool() { return ts2_rva_ffc7d0; }
inline float PlatformTurnRate() { return ts2_rva_ffc4f4; }

// The math helpers (nGZCompGeom, __cdecl).
// 0x1a77c0: a rotation quaternion's three Euler angles (returns `out`; ours).
const float *EulerAngles(float *out, const float *quaternion) { return nGZCompGeom::QuaternionToEulerAngles(out, quaternion); }
// 0x1a72c0: the rotation quaternion of three Euler angles (ours).
void RotationOf(float *quaternion, const float *angles) { nGZCompGeom::EulerAnglesToQuaternion(quaternion, angles); }

// The transform the platform's slot 53 fills: a translation, then the rotation quaternion (+0xc).
struct RigidTransform {
    float translation[3];
    float rotation[4];
};

// Typed views for the unidentified receivers used by nTSSG::cChannelFunction.
class cIPlatformTransformView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual void UnidentifiedSlot44() = 0; virtual void UnidentifiedSlot45() = 0; virtual void UnidentifiedSlot46() = 0; virtual void UnidentifiedSlot47() = 0;
    virtual void UnidentifiedSlot48() = 0; virtual void UnidentifiedSlot49() = 0; virtual void UnidentifiedSlot50() = 0; virtual void UnidentifiedSlot51() = 0;
    virtual void UnidentifiedSlot52() = 0;
    virtual RigidTransform *GetTransform(RigidTransform *out) = 0; // slot 53
};

class cIPlatformClockView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0; virtual void UnidentifiedSlot9() = 0; virtual void UnidentifiedSlot10() = 0;
    virtual int32_t StartTime() = 0;                               // slot 11
};

class cIPlatformManagerView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0;
    virtual cIPlatformClockView *Clock() = 0;                      // slot 14
};

class cISpeedSourceProviderView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0; virtual void UnidentifiedSlot5() = 0; virtual void UnidentifiedSlot6() = 0; virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0; virtual void UnidentifiedSlot9() = 0; virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void *SpeedSource() = 0;                               // slot 12
};

class cISpeedSourceView {
public:
    virtual void UnidentifiedSlot0() = 0;  virtual void UnidentifiedSlot1() = 0;  virtual void UnidentifiedSlot2() = 0;  virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;  virtual void UnidentifiedSlot5() = 0;  virtual void UnidentifiedSlot6() = 0;  virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;  virtual void UnidentifiedSlot9() = 0;  virtual void UnidentifiedSlot10() = 0; virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0; virtual void UnidentifiedSlot13() = 0; virtual void UnidentifiedSlot14() = 0; virtual void UnidentifiedSlot15() = 0;
    virtual void UnidentifiedSlot16() = 0; virtual void UnidentifiedSlot17() = 0; virtual void UnidentifiedSlot18() = 0; virtual void UnidentifiedSlot19() = 0;
    virtual void UnidentifiedSlot20() = 0; virtual void UnidentifiedSlot21() = 0; virtual void UnidentifiedSlot22() = 0; virtual void UnidentifiedSlot23() = 0;
    virtual void UnidentifiedSlot24() = 0; virtual void UnidentifiedSlot25() = 0; virtual void UnidentifiedSlot26() = 0; virtual void UnidentifiedSlot27() = 0;
    virtual void UnidentifiedSlot28() = 0; virtual void UnidentifiedSlot29() = 0; virtual void UnidentifiedSlot30() = 0; virtual void UnidentifiedSlot31() = 0;
    virtual void UnidentifiedSlot32() = 0; virtual void UnidentifiedSlot33() = 0; virtual void UnidentifiedSlot34() = 0; virtual void UnidentifiedSlot35() = 0;
    virtual void UnidentifiedSlot36() = 0; virtual void UnidentifiedSlot37() = 0; virtual void UnidentifiedSlot38() = 0; virtual void UnidentifiedSlot39() = 0;
    virtual void UnidentifiedSlot40() = 0; virtual void UnidentifiedSlot41() = 0; virtual void UnidentifiedSlot42() = 0; virtual void UnidentifiedSlot43() = 0;
    virtual float Speed() = 0;                                     // slot 44
    virtual void UnidentifiedSlot45() = 0; virtual void UnidentifiedSlot46() = 0; virtual void UnidentifiedSlot47() = 0; virtual void UnidentifiedSlot48() = 0;
    virtual float Factor() = 0;                                    // slot 49
};

// Private layout of the unreplaced target record returned by the link's slot 4 (rotation quaternion at +0xc8).
struct RotationTargetRecord {
    uint8_t pad[0xc8];
    float rotation[4];
};
static_assert(offsetof(RotationTargetRecord, rotation) == 0xc8, "RotationTargetRecord layout");

// Private layout of the unreplaced link object's base header (speed source provider pointer at +0x18).
struct LinkSourceRecord {
    uint8_t pad[0x18];
    cISpeedSourceProviderView *source;
};
static_assert(offsetof(LinkSourceRecord, source) == 0x18, "LinkSourceRecord layout");

class cIRotationLinkView {
public:
    virtual void UnidentifiedSlot0() = 0; virtual void UnidentifiedSlot1() = 0; virtual void UnidentifiedSlot2() = 0; virtual void UnidentifiedSlot3() = 0;
    virtual RotationTargetRecord *RotationTarget() = 0;            // slot 4
};

// A type record's name, released on unwind while it is held.
struct TypeInfoGuard {
    ::cPersistTypeInfo *record;
    ~TypeInfoGuard()
    {
        if (record && record->mName) record->mName->Release();
    }
};

} // namespace

// A held object's cIGZUnknown, through the object's vbptr (+4) word 1.
cIGZUnknown *cChannelFunction::UnknownOf(void *object)
{
    uint8_t *const vbptr = static_cast<uint8_t *>(object) + 4;
    return reinterpret_cast<cIGZUnknown *>(vbptr + (*reinterpret_cast<const int32_t *const *>(vbptr))[1]);
}

// The quaternion of a link's rotation: its slot 4 object's +0xc8.
float *cChannelFunction::RotationQuaternion(void *link)
{
    return static_cast<cIRotationLinkView *>(link)->RotationTarget()->rotation;
}

// ---- cChannelFunction ----

// 0x2bc630.
cChannelFunction::cChannelFunction() = default;

// 0x2bc710.
cChannelFunction::~cChannelFunction() noexcept(false) { cChannelFunction::Detach(); }

// 0x2bc760. Pops the free list; when it is empty, first takes a block from RZMemory::Malloc (block size + 8 bytes),
// links it into the block list (its first word) and threads its elements, from block + 4, into the free list. A Malloc
// failure is not checked (the original writes through null).
void *__cdecl cChannelFunction::PoolAlloc(uint32_t)
{
    cChannelFunctionPool &pool = ChannelFunctionPool();
    uint8_t *item = static_cast<uint8_t *>(pool.freeList);
    if (!item) {
        const uint32_t blockSize = pool.blockSize;
        const uint32_t elementSize = pool.elementSize;
        void **const block = static_cast<void **>(RZMemory::Malloc(blockSize + 8));
        block[0] = pool.blocks;
        uint8_t *const first = reinterpret_cast<uint8_t *>(block + 1);
        pool.blocks = block;
        const uint32_t count = blockSize / elementSize;
        // With a count of 0 this is first - elementSize, as in the original (it is never so).
        uint8_t *const last = first + uint32_t((count - 1) * elementSize);
        for (uint8_t *p = first; p < last; p += elementSize) {
            void *next = p + elementSize;
            std::memcpy(p, &next, sizeof(next));
        }
        void *nullNext = nullptr;
        std::memcpy(last, &nullNext, sizeof(nullNext));
        item = first;
    }
    void *nextFree = nullptr;
    std::memcpy(&nextFree, item, sizeof(nextFree));
    pool.freeList = nextFree;
    return item;
}

// 0x2bc7e0.
void __cdecl cChannelFunction::PoolFree(void *block)
{
    if (!block) return;
    cChannelFunctionPool &pool = ChannelFunctionPool();
    *static_cast<void **>(block) = pool.freeList;
    pool.freeList = block;
}

// 0x2bcb10. The null check is the original's (the pool does not fail).
cIGZUnknown *__cdecl cChannelFunction::Create()
{
    void *const block = PoolAlloc(kSize);
    if (!block) return nullptr;
    return ::new (block) cChannelFunction;
}

// 0x2bccf0.
bool cChannelFunction::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cIChannelFunction::kIid) return nGZSceneDBAnim::cChannelFunction::QueryInterface(riid, ppv);
    *ppv = static_cast<cIChannelFunction *>(this);
    static_cast<cIGZUnknown *>(this)->AddRef();
    return true;
}

// 0x2bcb90. The base's Init (its answer unused). The argument's cIGZUnknown is asked for the shared half's nTSSG face
// (+0x1c; the reference the query added is dropped at once), and the face's kind says what else is needed:
//   kinds 0 and 1, the game clock (the cached singleton's slot 3; ready when it is not null);
//   kinds 2 and 3, the owner's "platform_rot" object (slot 52): its rotation's Euler angles (through its slot 53's
//   transform), then the owner's slot 54 object's slot 14 object's slot 11 as the start time (the owner's slot 54 is
//   asked three times, the second object's slot 14 twice). Any of them missing, the function is not ready.
// A kind over 3 is not ready either. Returns whether it is ready and the shared face was found.
bool cChannelFunction::Init(void *owner, void *argument)
{
    nGZSceneDBAnim::cChannelFunction::Init(owner, argument);
    bool ready = false;
    if (argument && UnknownOf(argument)->QueryInterface(cISharedChannelFunction::kIid, &mShared)) {
        UnknownOf(mShared)->Release();
        switch (static_cast<cISharedChannelFunction *>(mShared)->Kind()) {
        case 0:
        case 1:
            mClock = As<ifaces::cITSGlobals>(TSGlobals())->GetSimulator();
            ready = mClock != nullptr;
            break;
        case 2:
        case 3: {
            auto *const queue = As<ifaces::cIChoreoQueue>(owner);
            auto *const platform = static_cast<cIPlatformTransformView *>(
                queue->IKTargetNode(static_cast<int32_t>(nGZSceneGraph::NameCrc("platform_rot"))));
            if (!platform) break;
            RigidTransform transform;
            const RigidTransform *const filled = platform->GetTransform(&transform);
            float angles[3];
            const float *const result = EulerAngles(angles, filled->rotation);
            std::memcpy(mAngles, result, 8);
            std::memcpy(mAngles + 2, result + 2, 4);
            if (!queue->GetManager()) break;
            if (!static_cast<cIPlatformManagerView *>(queue->GetManager())->Clock()) break;
            cIPlatformClockView *const clock = static_cast<cIPlatformManagerView *>(queue->GetManager())->Clock();
            mTime = clock->StartTime();
            ready = true;
            break;
        }
        default:
            break;
        }
    }
    return mShared != nullptr && ready;
}

// 0x2bcd70.
void cChannelFunction::Detach()
{
    mSpeedSource = nullptr;
    mClock = nullptr;
    mShared = nullptr;
    nGZSceneDBAnim::cChannelFunction::Detach();
}

// 0x2bc850. A step under 1 ms (as a float) does nothing once the time is set and the first update is done. Otherwise,
// with a link and the shared face, the kind (the face's slot 1):
//   0 and 1 (with the clock): the clock's slot 15 (with 5 for the minutes, 0 for the hours), its low 16 bits signed,
//     gives the angle (pi/30 a minute; pi/6 an hour past 9); the link's rotation becomes that angle about the
//     normalised axis (0, -1, 0);
//   2 and 3 (with the time set): the z angle moved down (2) or up (3) by the step times the platform rate and the speed
//     source's slots 44 and 49 (1 each without one; the source is the link's +0x18 object's slot 12, asked for until it
//     answers), and the link's rotation set from the angles.
// Then the first-update flag is cleared and the base's Update stores the time.
void cChannelFunction::Update(int32_t time)
{
    const int32_t step = int32_t(uint32_t(time) - uint32_t(mTime));
    if (1.0f > float(step) && mTime != kNoTime && mFirst == 0) return;
    if (mLink && mShared) {
        const uint32_t kind = static_cast<cISharedChannelFunction *>(mShared)->Kind();
        switch (kind) {
        case 0:
        case 1: {
            if (!mClock) break;
            auto *const clock = As<ifaces::WorldClock>(mClock);
            float angle;
            if (kind == 1) {
                const int16_t hour = clock->GetOption(0);
                angle = (float(hour) - 9.0f) * kPi / 6.0f;
            } else {
                const int16_t minute = clock->GetOption(5);
                angle = float(minute) * kPi / 30.0f;
            }
            // The axis (0, -1, 0) normalised by its length (1). Keeping 0.0f * s and -1.0f * s preserves the sign bit
            // of -0.0f when sin(half) is -0.0f (verified by AnimChannels_NtsFunction_Update seed 18).
            const float norm = 1.0f / float(std::sqrt(1.0));
            const float axisY = norm * -1.0f;
            const float axisXZ = norm * 0.0f;
            const float half = angle * 0.5f;
            const float s = float(std::sin(double(half)));
            float *const rotation = RotationQuaternion(mLink);
            rotation[0] = axisXZ * s;
            rotation[1] = axisY * s;
            rotation[2] = axisXZ * s;
            rotation[3] = float(std::cos(double(half)));
            break;
        }
        case 2:
        case 3: {
            if (mTime == kNoTime) break;
            if (!mSpeedSource && mLink) {
                if (cISpeedSourceProviderView *const source = reinterpret_cast<LinkSourceRecord *>(mLink)->source)
                    mSpeedSource = source->SpeedSource();
            }
            auto *const speedSource = static_cast<cISpeedSourceView *>(mSpeedSource);
            const float speed = speedSource ? speedSource->Speed() : 1.0f;
            const float factor = speedSource ? speedSource->Factor() : 1.0f;
            const float delta = PlatformTurnRate() * float(step) * speed * factor;
            if (kind == 2) mAngles[2] -= delta;
            else mAngles[2] += delta;
            float rotation[4];
            RotationOf(rotation, mAngles);
            std::memcpy(RotationQuaternion(mLink), rotation, sizeof(rotation));
            break;
        }
        default:
            break;
        }
    }
    mFirst = 0;
    nGZSceneDBAnim::cChannelFunction::Update(time);
}

// ---- cSharedChannelFunction ----

// 0x2bcdb0.
cSharedChannelFunction::cSharedChannelFunction() : mKind(0) {}

// 0x2bceb0. cSharedChannel's members go after this body.
cSharedChannelFunction::~cSharedChannelFunction() {}

// 0x2bcfc0. The original's operator new throws on failure; its null check is kept.
nGZSceneDBAnim::cISharedChannel *cSharedChannelFunction::Create()
{
    void *const block = ::operator new(kSize);
    if (!block) return nullptr;
    cSharedChannelFunction *const object = new (block) cSharedChannelFunction();
    return object;
}

// 0x2bd0c0.
bool cSharedChannelFunction::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    constexpr uint32_t kFunctionIid = 0xac1eb603; // nGZSceneDBAnim::cISharedChannelFunction
    if (riid == kFunctionIid)
        *ppv = static_cast<nGZSceneDBAnim::cISharedChannelFunction *>(this);
    else if (riid == cISharedChannelFunction::kIid) *ppv = static_cast<cISharedChannelFunction *>(this);
    else return cSharedChannel::QueryInterface(riid, ppv);
    AddRef();
    return true;
}

// 0x2bd150: ReadFunction's work.
void cSharedChannelFunction::Read(ifaces::cIGZPersistReader *reader) { ReadFunction(reader); }

// The stream's type record (its name held to the end), cSharedChannel's fields, then the kind (a signed word). Returns
// the record name's Release, or the kind read's eax without a name.
// ORIGINAL-BUG: 0x2bd150 original leaves stack record uninitialized on release; zero-initialized here.
uint32_t cSharedChannelFunction::ReadFunction(ifaces::cIGZPersistReader *reader)
{
    ::cPersistTypeInfo record{};
    reader->ReadTypeInfo(&record);
    TypeInfoGuard guard{&record};
    cSharedChannel::ReadChannel(reader);
    const uint32_t last = uint32_t(reader->GetSint32()); // slot 9, the signed read
    mKind = last;
    guard.record = nullptr;
    if (record.mName) return record.mName->Release();
    return last;
}

// 0x2bd210. A new cRZString holding the class name ("cSharedChannelFunction").
::cPersistTypeInfo cSharedChannelFunction::GetTypeInfo()
{
    auto *const string = new ::cRZString("cSharedChannelFunction");
    ::cPersistTypeInfo info;
    info.mName = string;
    string->AddRef();
    info.mTypeId = kTypeId;
    info.mVersion = 1;
    return info;
}

// 0x2bd2f0: WriteFunction's work.
void cSharedChannelFunction::Write(ifaces::cIGZPersistWriter *writer) { WriteFunction(writer); }

// The type record (this class's own, released after), cSharedChannel's fields, then the kind. Returns the kind write's
// answer.
uint32_t cSharedChannelFunction::WriteFunction(ifaces::cIGZPersistWriter *writer)
{
    ::cPersistTypeInfo type;
    {
        type = cSharedChannelFunction::GetTypeInfo();
        TypeInfoGuard guard{&type};
        writer->WriteTypeInfo(&type);
        guard.record = nullptr;
    }
    if (type.mName) type.mName->Release();
    cSharedChannel::WriteChannel(writer);
    return writer->SetSint32(int32_t(mKind)); // slot 9, the signed write
}

// 0x2bcf90.
bool cSharedChannelFunction::IsConstant()
{
    SetFlag(false);
    return false;
}

void cSharedChannelFunction::Collapse() {}

uint32_t cSharedChannelFunction::ForEachBetween(float, float, float, uint32_t) { return 0; }

uint32_t cSharedChannelFunction::ApplyCached(float, uint32_t, uint32_t, uint32_t) { return 0; }

uint32_t cSharedChannelFunction::Apply(float, int32_t *, void *) { return 0; }

float cSharedChannelFunction::Duration() { return 2147483392.0f; }

uint32_t cSharedChannelFunction::ReplacesBase() { return 1; }

// 0x2bcb80.
uint32_t cSharedChannelFunction::FunctionId() { return cChannelFunction::kClassId; }

void cSharedChannelFunction::SetKind(uint32_t kind) { mKind = kind; }
uint32_t cSharedChannelFunction::Kind() { return mKind; }

// ---- the hooks' adapters ----

using Function = cChannelFunction;
using Shared = cSharedChannelFunction;

using FA = cChannelFunctionAdapters;

void __fastcall FA::Destruct(Function *self, void *)
{
    [[msvc::forceinline_calls]] self->Function::~cChannelFunction();
}
// 0x2bc800. With the flag 4 too the image calls a sized delete that does nothing (0x140fe0 is a bare ret): the block is
// neither pooled nor freed.
Function *__fastcall FA::DeletingDestructor(Function *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Function::~cChannelFunction();
    if ((flags & 1) && !(flags & 4)) Function::PoolFree(self);
    return self;
}
bool __fastcall FA::QueryInterface(void *unknown, void *, uint32_t riid, void **ppv)
{
    return reinterpret_cast<Function *>(static_cast<uint8_t *>(unknown) - Function::kUnknownFaceOffset)
        ->Function::QueryInterface(riid, ppv);
}
bool __fastcall FA::Init(void *face, void *, void *owner, void *argument)
{
    return reinterpret_cast<Function *>(static_cast<uint8_t *>(face) - Function::kFunctionFaceOffset)
        ->Function::Init(owner, argument);
}
void __fastcall FA::Detach(void *face, void *)
{
    reinterpret_cast<Function *>(static_cast<uint8_t *>(face) - Function::kFunctionFaceOffset)->Function::Detach();
}
void __fastcall FA::Update(void *face, void *, int32_t time)
{
    reinterpret_cast<Function *>(static_cast<uint8_t *>(face) - Function::kFunctionFaceOffset)->Function::Update(time);
}

using SA = cSharedChannelFunctionAdapters;

void __fastcall SA::Destruct(Object *self, void *) { self->Shared::~cSharedChannelFunction(); }
SA::Object *__fastcall SA::DeletingDestructor(Object *self, void *, uint32_t flags)
{
    self->Shared::~cSharedChannelFunction();
    if (flags & 1) ::operator delete(self, Shared::kSize);
    return self;
}
bool __fastcall SA::QueryInterface(void *face, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return reinterpret_cast<Shared *>(static_cast<uint8_t *>(face) - Shared::kFaceOffset)
        ->Shared::QueryInterface(riid, ppv);
}
uint32_t __fastcall SA::Read(void *face, void *, ifaces::cIGZPersistReader *reader)
{
    [[msvc::forceinline_calls]] return reinterpret_cast<Shared *>(static_cast<uint8_t *>(face) - Shared::kFaceOffset)
        ->Shared::ReadFunction(reader);
}
nGZSceneDBAnim::SharedChannelTypeName *__fastcall SA::GetTypeName(void *face, void *,
                                                                  nGZSceneDBAnim::SharedChannelTypeName *out)
{
    ::cPersistTypeInfo info;
    [[msvc::forceinline_calls]] info = reinterpret_cast<Shared *>(static_cast<uint8_t *>(face) - Shared::kFaceOffset)
                                           ->Shared::GetTypeInfo();
    out->name = info.mName;
    out->typeId = info.mTypeId;
    out->count = info.mVersion;
    return out;
}
uint32_t __fastcall SA::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    [[msvc::forceinline_calls]] return reinterpret_cast<Shared *>(static_cast<uint8_t *>(face) - Shared::kFaceOffset)
        ->Shared::WriteFunction(writer);
}
bool __fastcall SA::IsConstant(void *face, void *)
{
    [[msvc::forceinline_calls]] return reinterpret_cast<Shared *>(static_cast<uint8_t *>(face) - Shared::kFaceOffset)
        ->Shared::IsConstant();
}
uint32_t __fastcall SA::FunctionId(void *function, void *)
{
    [[msvc::forceinline_calls]] return reinterpret_cast<Shared *>(static_cast<uint8_t *>(function) -
                                                                  Shared::kFunctionFaceOffset)
        ->Shared::FunctionId();
}

} // namespace nTSSG
