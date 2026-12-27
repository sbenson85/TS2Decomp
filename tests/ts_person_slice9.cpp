// Differential tests for cTSPerson slice 9 (lane 261221x, src/ts/cTSPersonSlice9.cpp):
//   - 0x524440 cTSPerson::Write (primary slot 3)
//   - 0x51e9d0 cTSPerson::Read (primary slot 4)
//   - 0x51f7a0 cTSPerson::SkipLegacyBlock
//
// The streams are scripted: a save is a list of typed values, one per stream call. SaveBuilder writes the layout of a
// save of any version down a second time, independently of the code under test; both sides must ask for exactly those
// types in that order and use the whole save. The library's std::vector<cTSPersonObjectRecord> insert / clear bodies
// (0x524fc0, 0x524940, 0x524790, 0x50fa60, 0x50fc30, 0x50d660) run inside the original Read, with and without a
// reallocation.
//
// Narrowing (docs/verification.md):
//   - cTSObject::Write (0x53ebf0) and cTSObject::Read (0x53b0b0) are stood in on both sides (verified by
//     tests/ts_object_slice11.cpp); neither caller looks at their result.
//   - The original leaves the locals it reads into uninitialised, so after a failed read its counts are whatever the
//     stack held. The fake stream writes 0 into the original's locals when a read fails, except that a run of GetSint16
//     into one local keeps the last value read, as the original does. For ours the failed read writes nothing and the
//     stack is poisoned: ours must start its locals at 0.
//   - SkipLegacyBlock compares an uninitialised format number with 0 when the save has no tag (ORIGINAL-BUG at the
//     source: indeterminate in the game); ours always starts format at 0, and as a fixture choice the stack below the
//     original is cleared first so both sides follow the format == 0 path deterministically.
//   - Counts of reactions and motive increments are not negative (the vector would throw). A negative interaction count
//     is tested: it means none.
//   - Write: the current and previous interaction and every queued one are not null (the original does not check them).
//   - SetPersonData's value is compared by its low word (all the real slot 11 uses): the original pushes the stack's
//     garbage above a word it read.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZIStream.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/StaticGetters.h"
#include "simantics/PrimPerson.h"
#include "simantics/cTSInteraction.h"
#include "ts/cTSObject.h"
#include "ts/cTSPerson.h"

#include <windows.h>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {

uint32_t Pick(std::mt19937 &rng, uint32_t n) { return (rng() >> 8) % n; }
bool Chance(std::mt19937 &rng, uint32_t oneIn) { return Pick(rng, oneIn) == 0; }

// Stream slots, as cIGZIStream and cIGZOStream number them; kPaddedString is the persist record's slot.
enum StreamSlot : uint32_t {
    kUint8 = 5,
    kSint16 = 6,
    kUint16 = 7,
    kSint32 = 8,
    kUint32 = 9,
    kFloat32 = 12,
    kString = 15,
    kPaddedString = 20,
};

struct Token {
    uint32_t slot;
    uint32_t value;
    std::string text;
    bool operator==(const Token &) const = default;
};
using Save = std::vector<Token>;

constexpr size_t kNever = 0xffffffffu;
constexpr uint32_t kVersionNow = 0xe0;
constexpr uint32_t kTag = 0xdeadbeef;
constexpr size_t kObjectCount = 4;
constexpr size_t kMaxInteractions = 64;

struct Box {
    void *const *vt = nullptr;
    uint32_t id = 0;
    int32_t refs = 0;
    int32_t value = 0;
};

// ---- the world of one side ----

struct World {
    // cTSPerson's storage; only the members Write and Read use are constructed.
    alignas(8) uint8_t person[sizeof(cTSPerson)];
    float scores[16]{};
    float oldMotives[16]{};
    Box interactions[kMaxInteractions];
    size_t interactionCount = 0;
    Box objects[kObjectCount];
    Box record;
    bool hasRecord = true;
    bool ours = false;

    // The save being read and the values written.
    const Save *save = nullptr;
    size_t cursor = 0;
    size_t failAt = kNever;
    bool failed = false;
    uint32_t mismatches = 0;
    const void *lastSint16 = nullptr;
    Save written;
    uint32_t version = 0;
    uint32_t error = 0;

    std::vector<uint32_t> trace;

    OurPerson *Person() { return reinterpret_cast<OurPerson *>(person); }
    cTSPersonITS &Its() { return Person()->mITS; }
    Box *NewInteraction(int32_t value, int32_t refs);
};
World *gWorld = nullptr;

// Out of line: GetOwner below must have next to no stack frame of its own (FillStack).
template <typename... Args> __declspec(noinline) void Note(uint32_t tag, Args... args)
{
    difftest::NotCounted nc;
    gWorld->trace.push_back(tag);
    (gWorld->trace.push_back(static_cast<uint32_t>(args)), ...);
}

// Fills the stack below the caller, where the next function called puts its locals: 0 for the original (see the
// narrowing above), garbage for ours.
__declspec(noinline) void FillStack()
{
    volatile uint32_t pad[400];
    const uint32_t word = gWorld->ours ? 0xa5a5a5a5u : 0u;
    for (size_t i = 0; i < 400; ++i) pad[i] = word;
}

bool OnStack(const void *p)
{
    const auto *const tib = reinterpret_cast<const NT_TIB *>(NtCurrentTeb());
    return p >= tib->StackLimit && p < tib->StackBase;
}

// ---- scripted streams ----

const Token *NextToken(uint32_t slot)
{
    World &w = *gWorld;
    const size_t index = w.cursor++;
    if (w.failed || index >= w.failAt || index >= w.save->size()) {
        if (index != w.failAt && !w.failed) ++w.mismatches; // read past the end of a complete save
        w.failed = true;
        Note(slot, 0xfa11u);
        return nullptr;
    }
    const Token &token = (*w.save)[index];
    if (token.slot != slot) ++w.mismatches;
    Note(slot, token.value);
    return &token;
}

template <uint32_t Slot, class T> bool Get(T *out)
{
    static_assert(sizeof(T) <= 4);
    const Token *const token = NextToken(Slot);
    const bool repeated = Slot == kSint16 && out == gWorld->lastSint16;
    gWorld->lastSint16 = Slot == kSint16 ? out : nullptr;
    if (token == nullptr) {
        if (!gWorld->ours && OnStack(out) && !repeated) std::memset(out, 0, sizeof(T));
        return false;
    }
    std::memcpy(out, &token->value, sizeof(T));
    return true;
}

bool GetText(uint32_t slot, cIGZString *out)
{
    const Token *const token = NextToken(slot);
    if (token == nullptr) return false;
    out->FromChar(token->text.c_str(), static_cast<uint32_t>(token->text.size()));
    return true;
}

uint32_t *__fastcall VariantAsUint32Ref(void *, void *) { return &gWorld->version; }
void *gVariantVt[79];
const void *gVariant = gVariantVt;

bool Unexpected()
{
    ++gWorld->mismatches;
    return false;
}

class InStream : public cIGZIStream {
public:
    bool QueryInterface(uint32_t iid, void **out) override
    {
        Note(0x1000, iid, *out != nullptr);
        if (!gWorld->hasRecord) return false;
        ++gWorld->record.refs;
        *out = &gWorld->record;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Skip(uint32_t) override { return Unexpected(); }
    bool GetSint8(int8_t *) override { return Unexpected(); }
    bool GetUint8(uint8_t *v) override { return Get<kUint8>(v); }
    bool GetSint16(int16_t *v) override { return Get<kSint16>(v); }
    bool GetUint16(uint16_t *v) override { return Get<kUint16>(v); }
    bool GetSint32(int32_t *v) override { return Get<kSint32>(v); }
    bool GetUint32(uint32_t *v) override { return Get<kUint32>(v); }
    bool GetSint64(int64_t *) override { return Unexpected(); }
    bool GetUint64(uint64_t *) override { return Unexpected(); }
    bool GetFloat32(float *v) override { return Get<kFloat32>(v); }
    bool GetFloat64(double *) override { return Unexpected(); }
    uint8_t GetRZCharStr(char *, uint32_t) override { return Unexpected(); }
    uint8_t GetGZStr(cIGZString *text) override { return GetText(kString, text); }
    uint32_t GetGZSerializable(cIGZSerializable *) override { return Unexpected(); }
    uint32_t GetVoid(void *, uint32_t) override { return Unexpected(); }
    uint32_t GetError() override
    {
        Note(0x1012);
        return gWorld->failed ? gWorld->error | 1u : gWorld->error;
    }
    void *SetOwner(cIGZVariant *) override
    {
        Unexpected();
        return nullptr;
    }
    cIGZVariant *GetOwner() override
    {
        Note(0x1014);
        FillStack();
        return reinterpret_cast<cIGZVariant *>(&gVariant);
    }
    bool SetByteOrder(uint32_t) override { return Unexpected(); }
    bool Reset() override { return Unexpected(); }
};

class OutStream : public cIGZOStream {
public:
    bool QueryInterface(uint32_t, void **) override { return Unexpected(); }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t Flush() override { return Unexpected(); }
    uint32_t SetSint8(int8_t) override { return Unexpected(); }
    uint32_t SetUint8(uint8_t v) override { return Put(kUint8, v); }
    uint32_t SetSint16(int16_t v) override { return Put(kSint16, static_cast<uint16_t>(v)); }
    uint32_t SetUint16(uint16_t v) override { return Put(kUint16, v); }
    uint32_t SetSint32(int32_t v) override { return Put(kSint32, static_cast<uint32_t>(v)); }
    uint32_t SetUint32(uint32_t v) override { return Put(kUint32, v); }
    uint32_t SetSint64(int64_t) override { return Unexpected(); }
    uint32_t SetUint64(uint64_t) override { return Unexpected(); }
    uint32_t SetFloat32(float v) override
    {
        uint32_t bits;
        std::memcpy(&bits, &v, 4);
        return Put(kFloat32, bits);
    }
    uint32_t SetFloat64(double) override { return Unexpected(); }
    uint8_t SetRZCharStr(const char *) override { return Unexpected(); }
    uint32_t SetGZStr(const cIGZString *text) override
    {
        difftest::NotCounted nc;
        Put(kString, 0);
        gWorld->written.back().text.assign(text->Data(), text->Strlen());
        return 1;
    }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return Unexpected(); }
    uint32_t SetVoid(const void *, uint32_t) override { return Unexpected(); }
    uint32_t GetError() override
    {
        Note(0x1012);
        return gWorld->error;
    }
    void *SetOwner(cIGZVariant *) override
    {
        Unexpected();
        return nullptr;
    }
    cIGZVariant *GetOwner() override
    {
        Unexpected();
        return nullptr;
    }
    bool SetByteOrder(uint32_t) override { return Unexpected(); }
    bool Reset() override { return Unexpected(); }

private:
    static uint32_t Put(uint32_t slot, uint32_t value)
    {
        difftest::NotCounted nc;
        Note(slot, value);
        gWorld->written.push_back({slot, value, {}});
        return 1;
    }
};
InStream gIn;
OutStream gOut;

// ---- the other fakes ----

uint32_t __fastcall BoxAddRef(Box *self, void *)
{
    Note(0x2001, self->id);
    return static_cast<uint32_t>(++self->refs);
}
uint32_t __fastcall BoxRelease(Box *self, void *)
{
    Note(0x2002, self->id);
    return static_cast<uint32_t>(--self->refs);
}
// A saved interaction is one Sint32.
uint32_t __fastcall InteractionWrite(Box *self, void *, cIGZOStream *stream)
{
    Note(0x2003, self->id, stream == &gOut);
    stream->SetSint32(self->value);
    return 1;
}
uint32_t __fastcall InteractionRead(Box *self, void *, cIGZIStream *stream)
{
    Note(0x2004, self->id, stream == &gIn);
    stream->GetSint32(&self->value);
    return 1;
}
bool __fastcall RecordGetPaddedCString(Box *self, void *, cIGZString *out)
{
    if (self != &gWorld->record) Unexpected();
    return GetText(kPaddedString, out);
}

uint32_t __fastcall ComGetClassObject(void *, void *, uint32_t clsid, uint32_t iid, void **out)
{
    Note(0x3003, clsid, iid, *out != nullptr);
    *out = gWorld->NewInteraction(-1, 1);
    return 1;
}

// The object table's reference service: an object is saved as its index + 1, 0 for none.
void __fastcall TableWriteObjectRef(void *, void *, cIGZOStream *stream, Box *object)
{
    Note(0x403e, object ? object->id : 0u);
    stream->SetSint32(object ? static_cast<int32_t>(object - gWorld->objects) + 1 : 0);
}
void __fastcall TableReadObjectRef(void *, void *, cIGZIStream *stream, Box **object)
{
    static int32_t index; // not a stack local: a failed read must leave it alone on both sides
    index = 0;
    stream->GetSint32(&index);
    Note(0x403d, index);
    *object = index > 0 && index <= static_cast<int32_t>(kObjectCount) ? &gWorld->objects[index - 1] : nullptr;
}

bool IsFace(const void *self) { return self == &gWorld->Its(); }

uint32_t __fastcall FaceGetPersonData(void *self, void *, uint32_t field, uint32_t flag)
{
    Note(0x500a, IsFace(self), field, flag);
    return 0xabcd0000u | gWorld->Its().mPersonData[field];
}
void __fastcall FaceSetPersonData(void *self, void *, uint32_t field, uint32_t value, uint32_t flag)
{
    Note(0x500b, IsFace(self), field, value & 0xffffu, flag);
    gWorld->Its().mPersonData[field] = static_cast<uint16_t>(value);
}
float *__fastcall FaceGetAutonomyScoreTable(void *self, void *, uint32_t motive)
{
    Note(0x500f, IsFace(self), motive);
    return &gWorld->scores[motive & 15];
}
float *__fastcall FaceGetOldMotivePtr(void *self, void *, int32_t motive)
{
    Note(0x5010, IsFace(self), motive);
    return &gWorld->oldMotives[motive & 15];
}

uint32_t __fastcall StandBaseWrite(void *self, void *, void *stream)
{
    Note(0x6003, self == gWorld->person, stream == static_cast<cIGZOStream *>(&gOut));
    return 0; // nobody looks at it
}
uint32_t __fastcall StandBaseRead(void *self, void *, void *stream)
{
    Note(0x6004, self == gWorld->person, stream == static_cast<cIGZIStream *>(&gIn));
    FillStack();
    return 0;
}

void *gComVt[8];
void *gInteractionVt[8];
void *gObjectVt[4];
void *gRecordVt[28];
void *gFaceVt[17];
void *gTableVt[64];
void *gGlobalsVt[28];
const void *gCom = gComVt;
const void *gTable = gTableVt;
const void *gGlobals = gGlobalsVt;

void *__fastcall GlobalsGetObjectTable(void *, void *) { return &gTable; }
cIGZCOM *__cdecl StandGZCOM()
{
    Note(0x3000);
    return reinterpret_cast<cIGZCOM *>(&gCom);
}
void *__cdecl GameNew(size_t size) { return ::operator new(size); }
void __cdecl GameDelete(void *block) { ::operator delete(block); }

Box *World::NewInteraction(int32_t value, int32_t refs)
{
    Box &box = interactions[interactionCount];
    if (interactionCount + 1 < kMaxInteractions) ++interactionCount;
    else ++mismatches;
    box = {gInteractionVt, 0x100u + static_cast<uint32_t>(&box - interactions), refs, value};
    return &box;
}

template <class F> void *Code(F *f) { return reinterpret_cast<void *>(f); }

void SetUpVTables()
{
    gVariantVt[78] = Code(&VariantAsUint32Ref);
    gComVt[3] = Code(&ComGetClassObject);
    gInteractionVt[1] = gObjectVt[1] = gRecordVt[1] = Code(&BoxAddRef);
    gInteractionVt[2] = gObjectVt[2] = gRecordVt[2] = Code(&BoxRelease);
    gInteractionVt[3] = Code(&InteractionWrite);
    gInteractionVt[4] = Code(&InteractionRead);
    gRecordVt[20] = Code(&RecordGetPaddedCString);
    gFaceVt[10] = Code(&FaceGetPersonData);
    gFaceVt[11] = Code(&FaceSetPersonData);
    gFaceVt[15] = Code(&FaceGetAutonomyScoreTable);
    gFaceVt[16] = Code(&FaceGetOldMotivePtr);
    gTableVt[62] = Code(&TableWriteObjectRef);
    gTableVt[61] = Code(&TableReadObjectRef);
    gGlobalsVt[26] = Code(&GlobalsGetObjectTable);
}

// Everything both sides call that is not under test; undone when the test ends.
struct Stands {
    void **globalsCell = GameAddress<void *>(0x10cc288);
    void *savedGlobals = *globalsCell;
    void *const *baseVt = vtpair::OurTable(cTSObject::kVTablePrimary);
    shape::StandIn baseWrite{0x53ebf0, shape::VirtualMemberCode(&cTSObject::Write, baseVt), &StandBaseWrite};
    shape::StandIn baseRead{0x53b0b0, shape::VirtualMemberCode(&cTSObject::Read, baseVt), &StandBaseRead};
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&GameDelete)};
    Stands()
    {
        SetUpVTables();
        *globalsCell = &gGlobals;
    }
    ~Stands()
    {
        *globalsCell = savedGlobals;
        gWorld = nullptr;
    }
    Stands(const Stands &) = delete;
    Stands &operator=(const Stands &) = delete;
};

// ---- a person's state ----

uint32_t FiniteFloat(std::mt19937 &rng)
{
    const float value = static_cast<float>(static_cast<int32_t>(rng())) * 0.0001f;
    uint32_t bits;
    std::memcpy(&bits, &value, 4);
    return bits;
}

std::string RandomText(std::mt19937 &rng)
{
    std::string text(Chance(rng, 3) ? 16 + Pick(rng, 30) : Pick(rng, 15), ' '); // past and within the inline buffer
    for (char &c : text) c = static_cast<char>('a' + Pick(rng, 26));
    return text;
}

constexpr uint32_t kWeightFields[] = {0x5d, 0x5e, 0x5f, 0x60, 0x61, 0x62, 0x63, 0x64, 0x65, 0x6a};

struct PersonShape {
    uint32_t seed;
    bool forWrite; // the interactions Write needs are there
};

// Builds the same person (random fields, queues, reactions, increments) in `w`.
void BuildPerson(World &w, const PersonShape &shape)
{
    std::mt19937 rng(shape.seed);
    for (uint8_t &byte : w.person) byte = static_cast<uint8_t>(rng() >> 11);
    for (size_t i = 0; i < 16; ++i) {
        const uint32_t score = FiniteFloat(rng), old = FiniteFloat(rng);
        std::memcpy(&w.scores[i], &score, 4);
        std::memcpy(&w.oldMotives[i], &old, 4);
    }
    for (size_t i = 0; i < kObjectCount; ++i) w.objects[i] = {gObjectVt, 0x200u + static_cast<uint32_t>(i), 100, 0};
    w.record = {gRecordVt, 0x300, 1, 0};

    cTSPersonITS &its = w.Its();
    void *const *const faceVt = gFaceVt;
    std::memcpy(&its, &faceVt, sizeof(faceVt));

    for (RefCountedDeque *const queue : {&its.mPendingQueue, &its.mActionQueue, &its.mHistory}) {
        ::new (queue) RefCountedDeque;
        const uint32_t count = Pick(rng, 7);
        for (uint32_t i = 0; i < count; ++i) {
            void *const item = w.NewInteraction(static_cast<int32_t>(rng()), 0);
            queue->PushBack(&item);
        }
    }
    const auto maybe = [&](bool needed) -> cITSInteraction * {
        const bool present = Chance(rng, 2) || needed;
        const int32_t value = static_cast<int32_t>(rng());
        return present ? reinterpret_cast<cITSInteraction *>(w.NewInteraction(value, 1)) : nullptr;
    };
    RawPointer(its.mCurrentInteraction) = maybe(shape.forWrite);
    RawPointer(its.mPreviousInteraction) = maybe(shape.forWrite);
    RawPointer(its.mSelectedInteraction) = maybe(false);

    ::new (&its.mReactions) std::vector<cTSPersonObjectRecord>;
    its.mReactions.reserve(Pick(rng, 3) * 4);
    for (uint32_t i = Pick(rng, 5); i > 0; --i) {
        const uint32_t object = Pick(rng, kObjectCount + 1);
        its.mReactions.emplace_back(object ? reinterpret_cast<cIGZUnknown *>(&w.objects[object - 1]) : nullptr,
                                    static_cast<int16_t>(rng() >> 7), Chance(rng, 2));
    }

    ::new (&its.mMotiveIncs) PersonMotiveIncs;
    if (const uint32_t capacity = Pick(rng, 3) * 4) {
        its.mMotiveIncs.mFirst = std::allocator<MotiveInc>().allocate(capacity);
        its.mMotiveIncs.mEnd = its.mMotiveIncs.mFirst + capacity;
        its.mMotiveIncs.mLast = its.mMotiveIncs.mFirst + Pick(rng, capacity + 1);
        for (MotiveInc *inc = its.mMotiveIncs.mFirst; inc != its.mMotiveIncs.mLast; ++inc) {
            ::new (inc) MotiveInc{};
            const uint32_t rate = FiniteFloat(rng), target = FiniteFloat(rng);
            inc->mMotive = static_cast<int16_t>(rng() >> 7);
            std::memcpy(&inc->mRate, &rate, 4);
            std::memcpy(&inc->mTarget, &target, 4);
        }
    }
    ::new (&its.mActionName) EmbeddedString;
    its.mActionName.Text() = RandomText(rng);
    w.trace.clear();
}

void DestroyPerson(World &w)
{
    cTSPersonITS &its = w.Its();
    for (PersonInteractionQueue *const queue : {&its.mPendingQueue, &its.mActionQueue, &its.mHistory})
        queue->~PersonInteractionQueue();
    its.mReactions.~vector();
    its.mMotiveIncs.~PersonMotiveIncs();
    its.mActionName.~EmbeddedString();
}

uint32_t IdOf(const void *box) { return box ? static_cast<const Box *>(box)->id : 0; }

// What Write and Read can change, by value; the containers' blocks differ between the sides.
std::vector<uint32_t> Describe(World &w)
{
    std::vector<uint32_t> out;
    const auto bits = [&](float value) {
        uint32_t word;
        std::memcpy(&word, &value, 4);
        out.push_back(word);
    };
    for (const float score : w.scores) bits(score);
    for (const float motive : w.oldMotives) bits(motive);

    cTSPersonITS &its = w.Its();
    for (const RefCountedDeque *const queue : {&its.mPendingQueue, &its.mActionQueue, &its.mHistory}) {
        out.push_back(queue->Size());
        for (uint32_t i = 0; i < queue->Size(); ++i) out.push_back(IdOf(*queue->At(i)));
    }
    out.push_back(IdOf(its.mCurrentInteraction.Get()));
    out.push_back(IdOf(its.mPreviousInteraction.Get()));
    out.push_back(IdOf(its.mSelectedInteraction.Get()));
    out.push_back(static_cast<uint32_t>(its.mReactions.size()));
    out.push_back(static_cast<uint32_t>(its.mReactions.capacity()));
    for (const cTSPersonObjectRecord &reaction : its.mReactions) {
        out.push_back(IdOf(reaction.mObject));
        out.push_back(static_cast<uint16_t>(reaction.mFrame));
        out.push_back(reaction.mSetsGroupObject);
    }
    out.push_back(static_cast<uint32_t>(its.mMotiveIncs.mLast - its.mMotiveIncs.mFirst));
    out.push_back(static_cast<uint32_t>(its.mMotiveIncs.mEnd - its.mMotiveIncs.mFirst));
    for (const MotiveInc *inc = its.mMotiveIncs.mFirst; inc != its.mMotiveIncs.mLast; ++inc) {
        out.push_back(static_cast<uint16_t>(inc->mMotive));
        bits(inc->mRate);
        bits(inc->mTarget);
    }
    const std::string &name = its.mActionName.Text();
    out.push_back(static_cast<uint32_t>(name.size()));
    for (const char c : name) out.push_back(static_cast<uint8_t>(c));

    for (size_t i = 0; i < w.interactionCount; ++i) {
        out.push_back(static_cast<uint32_t>(w.interactions[i].refs));
        out.push_back(static_cast<uint32_t>(w.interactions[i].value));
    }
    for (const Box &object : w.objects) out.push_back(static_cast<uint32_t>(object.refs));
    out.push_back(static_cast<uint32_t>(w.record.refs));
    out.push_back(static_cast<uint32_t>(w.cursor));

    // Every other byte of the person, the containers and pointers described above left out.
    std::vector<uint8_t> raw(w.person, w.person + sizeof(w.person));
    const auto skip = [&](const void *field, size_t size) {
        std::memset(raw.data() + (static_cast<const uint8_t *>(field) - w.person), 0, size);
    };
    skip(&its.mPendingQueue, offsetof(cTSPersonITS, mCutShort) - offsetof(cTSPersonITS, mPendingQueue));
    skip(&its.mReactions, sizeof(its.mReactions));
    skip(&its.mMotiveIncs, sizeof(its.mMotiveIncs));
    skip(&its.mActionName, sizeof(its.mActionName));
    for (size_t i = 0; i + 4 <= raw.size(); i += 4) {
        uint32_t word;
        std::memcpy(&word, raw.data() + i, 4);
        out.push_back(word);
    }
    return out;
}

// ---- the layout of a save, by version ----

uint32_t PersonDataWords(uint32_t version)
{
    static constexpr struct {
        uint32_t below, words;
    } kRows[] = {
        {0x29, 0x40}, {0x6a, 0x50}, {0x6c, 0x51}, {0x6d, 0x53}, {0x6e, 0x58}, {0x73, 0x59}, {0x75, 0x5b}, {0x77, 0x5c},
        {0x78, 0x66}, {0x7b, 0x68}, {0x7c, 0x6b}, {0x7d, 0x6f}, {0x7f, 0x70}, {0x80, 0x76}, {0x82, 0x77}, {0x83, 0x79},
        {0x85, 0x7a}, {0x88, 0x7b}, {0x8a, 0x7c}, {0x8b, 0x90}, {0x97, 0x9d}, {0x99, 0x9e}, {0x9a, 0xa1}, {0x9c, 0xa2},
        {0x9f, 0xa3}, {0xa0, 0xa5}, {0xa2, 0xa6}, {0xa8, 0xa7}, {0xae, 0xaa}, {0xb0, 0xb2}, {0xb3, 0xb3}, {0xb7, 0xb4},
        {0xb8, 0xba}, {0xb9, 0xbd}, {0xba, 0xc0}, {0xbc, 0xc1}, {0xbd, 0xc2}, {0xc3, 0xc3}, {0xc7, 0xc7}, {0xcc, 0xc8},
        {0xce, 0xc9}, {0xcf, 0xcc}, {0xd0, 0xd8}, {0xd1, 0xdb}, {0xd2, 0xe2}, {0xd3, 0xe4}, {0xd5, 0xe5}, {0xd8, 0xe6},
    };
    for (const auto &row : kRows)
        if (version < row.below) return row.words;
    return 0xe7;
}

struct SaveBuilder {
    Save save;
    std::mt19937 &rng;
    uint32_t version;
    bool hasRecord;

    void Put(uint32_t slot, uint32_t value) { save.push_back({slot, value, {}}); }
    void Skipped() { Put(kSint32, rng()); }
    void Floats(uint32_t count)
    {
        while (count--) Put(kFloat32, FiniteFloat(rng));
    }
    void Text(uint32_t slot, uint32_t count = 1)
    {
        while (count--) save.push_back({slot, 0, RandomText(rng)});
    }
    void Interactions()
    {
        const int32_t count = Chance(rng, 12) ? -3 : static_cast<int32_t>(Pick(rng, 7));
        Put(kSint32, static_cast<uint32_t>(count));
        for (int32_t i = 0; i < count; ++i) Skipped();
    }

    void LegacyBlock()
    {
        int32_t format = 0;
        if (version >= 0x3e) {
            const bool badTag = Chance(rng, 5);
            Put(kSint32, badTag ? rng() | 0x10u : kTag); // the tag has bit 4 clear
            if (!badTag) {
                static constexpr int32_t kFormats[] = {2, 2, 2, 3, 1, 0, 0, -1};
                format = kFormats[Pick(rng, 8)];
                Put(kSint32, static_cast<uint32_t>(format));
                if (format >= 2) return;
            }
        }
        if (version < 0x2f) {
            Floats(3);
            Put(kSint16, rng());
            const int32_t pairs = Chance(rng, 8) ? -2 : static_cast<int32_t>(Pick(rng, 4));
            Put(kSint16, static_cast<uint32_t>(pairs));
            for (int32_t i = 0; i < pairs * 2; ++i) Skipped();
        }
        if (version >= 0xd) Skipped();
        if (hasRecord) {
            if (version >= 0x33 && format == 0) {
                Text(kPaddedString, 10);
                const uint32_t pairs = Pick(rng, 4);
                Put(kSint32, pairs);
                Text(kPaddedString, pairs * 2);
            }
            if (version >= 0x3b) Text(kPaddedString, 3);
        }
        if (version >= 0x3d) {
            Skipped();
            Floats(9);
        }
    }

    void PersonData()
    {
        const uint32_t count = PersonDataWords(version);
        std::vector<uint32_t> words(count);
        for (uint32_t &word : words) word = rng() | 1u;
        const uint32_t weights = Pick(rng, 3); // 0: random, 1: all zero, 2: all but one zero
        if (weights != 0) {
            const uint32_t kept = weights == 2 ? kWeightFields[Pick(rng, 10)] : 0u;
            for (const uint32_t field : kWeightFields)
                if (field < count && field != kept) words[field] = 0xffff0000u; // only the low word is read
        }
        for (const uint32_t word : words) Put(kSint16, word);
    }

    void Build()
    {
        if (version <= 0xa) Floats(28);
        if (version >= 3) LegacyBlock();
        if (version >= 4) Floats(16);
        if (version >= 8) Floats(16);
        if (version >= 0xb) PersonData();
        if (version >= 0xd) Skipped();
        if (version >= 0x2b) {
            Skipped(); // the current and the previous interaction
            Skipped();
            Interactions();
            const uint32_t reactions = Pick(rng, 9);
            Put(kSint32, reactions);
            for (uint32_t i = 0; i < reactions; ++i) {
                Put(kSint32, Pick(rng, kObjectCount + 1));
                Skipped();
                Put(kUint8, Pick(rng, 3));
            }
        }
        if (version >= 0x2c) {
            const uint32_t incs = Pick(rng, 9);
            Put(kSint32, incs);
            for (uint32_t i = 0; i < incs; ++i) {
                Skipped();
                Floats(2);
            }
        }
        if (version >= 0x9b) Put(kUint16, rng());
        if (version >= 0x9e) Put(kUint16, rng());
        if (version >= 0x72) {
            const uint32_t selected = Pick(rng, 3);
            Put(kSint32, selected == 2 ? 0x100u : selected);
            if (selected) Skipped();
            Interactions();
        }
        if (version >= 0x9d) Text(kString);
        if (version >= 0xa9) {
            for (int i = 0; i < 3; ++i) Skipped();
            for (int i = 0; i < 8; ++i) Put(kSint16, rng());
        }
        if (version >= 0xb4) Skipped();
        if (version >= 0xb5) Interactions();
        if (version >= 0xcd) {
            Put(kUint32, rng());
            Put(kUint32, rng());
        }
    }
};

// ---- running one side ----

struct Result {
    uint32_t returned = 0;
    std::vector<uint32_t> trace;
    std::vector<uint32_t> state;
    Save written;
    uint32_t mismatches = 0;
    size_t cursor = 0;
    long long leaked = 0;
    int32_t refsLeft = 0;
};

using WriteFn = bool(__thiscall *)(void *, cIGZOStream *);
using ReadFn = bool(__thiscall *)(void *, cIGZIStream *);
using SkipFn = void(__thiscall *)(void *, cIGZIStream *);

struct ReadCase {
    uint32_t version;
    const Save *save;
    size_t failAt;
    bool hasRecord;
    uint32_t error;
    uint32_t personSeed;
};

// Builds the person, runs `call` on it, and takes the person apart again with our code: whichever side allocated a
// block, the other can free it.
template <class Call> Result Run(bool ours, const PersonShape &shape, const ReadCase *read, uint32_t error, Call call)
{
    const auto world = std::make_unique<World>();
    World &w = *world;
    w.ours = ours;
    w.error = error;
    if (read != nullptr) {
        w.version = read->version;
        w.save = read->save;
        w.failAt = read->failAt;
        w.hasRecord = read->hasRecord;
    }
    gWorld = &w;
    Result result;
    {
        difftest::AllocationCounter counter;
        BuildPerson(w, shape);
        result.returned = call(w);
        {
            difftest::NotCounted nc;
            result.trace = w.trace;
            result.state = Describe(w);
            result.written = w.written;
        }
        DestroyPerson(w);
        counter.Stop();
        result.leaked = counter.Blocks();
    }
    result.mismatches = w.mismatches;
    result.cursor = w.cursor;
    const cTSPersonITS &its = w.Its();
    for (size_t i = 0; i < w.interactionCount; ++i) result.refsLeft += w.interactions[i].refs;
    for (const cITSInteraction *const held : {its.mCurrentInteraction.Get(), its.mPreviousInteraction.Get(), its.mSelectedInteraction.Get()})
        result.refsLeft -= held != nullptr;
    for (const Box &object : w.objects) result.refsLeft += object.refs - 100;
    result.refsLeft += w.record.refs - 1;
    gWorld = nullptr;
    return result;
}

size_t FirstDifference(const std::vector<uint32_t> &a, const std::vector<uint32_t> &b)
{
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    return i;
}

void Compare(difftest::Context &ctx, const char *what, uint32_t version, uint32_t seed, const Result &a, const Result &b)
{
    ++ctx.cases;
    if (a.returned != b.returned)
        ctx.Fail("%s v0x%x seed %u: returned %u, ours %u", what, version, seed, a.returned, b.returned);
    if (a.trace != b.trace) {
        const size_t at = FirstDifference(a.trace, b.trace);
        ctx.Fail("%s v0x%x seed %u: calls differ at word %zu of %zu / %zu (0x%x, ours 0x%x)", what, version, seed, at,
                 a.trace.size(), b.trace.size(), at < a.trace.size() ? a.trace[at] : 0u,
                 at < b.trace.size() ? b.trace[at] : 0u);
    }
    if (a.state != b.state) {
        const size_t at = FirstDifference(a.state, b.state);
        ctx.Fail("%s v0x%x seed %u: state differs at word %zu of %zu / %zu (0x%x, ours 0x%x)", what, version, seed, at,
                 a.state.size(), b.state.size(), at < a.state.size() ? a.state[at] : 0u,
                 at < b.state.size() ? b.state[at] : 0u);
    }
    for (const Result *const side : {&a, &b}) {
        if (side->mismatches != 0 || side->leaked != 0 || side->refsLeft != 0)
            ctx.Fail("%s v0x%x seed %u, %s: %u unexpected stream calls, %lld blocks and %d references left", what, version,
                     seed, side == &a ? "original" : "ours", side->mismatches, side->leaked, side->refsLeft);
    }
}

bool OurRead(World &w)
{
    return w.Person()->cTSPerson::Read(As<ifaces::cIGZIStream>(static_cast<cIGZIStream *>(&gIn)));
}
bool OurWrite(World &w)
{
    return w.Person()->cTSPerson::Write(As<ifaces::cIGZOStream>(static_cast<cIGZOStream *>(&gOut)));
}

void RunReadCase(difftest::Context &ctx, ReadFn original, const ReadCase &c, uint32_t seed)
{
    const PersonShape shape{c.personSeed, false};
    const Result a = Run(false, shape, &c, c.error, [&](World &w) { return uint32_t{original(w.person, &gIn)}; });
    const Result b = Run(true, shape, &c, c.error, [&](World &w) { return uint32_t{OurRead(w)}; });
    Compare(ctx, c.failAt == kNever ? "Read" : "Read, cut short", c.version, seed, a, b);
    if (c.failAt == kNever && (a.cursor != c.save->size() || b.cursor != c.save->size()))
        ctx.Fail("Read v0x%x seed %u: used %zu / %zu of %zu saved values", c.version, seed, a.cursor, b.cursor,
                 c.save->size());
    if (c.failAt != kNever && (a.returned != 0 || b.returned != 0))
        ctx.Fail("Read v0x%x seed %u: cut short at %zu but reported no error", c.version, seed, c.failAt);
}

} // namespace

// Every save version from 0 to past the newest, complete and cut short at a random value.
DIFF_TEST(TSPerson9_Read, 0x51e9d0)
{
    const Stands stands;
    const auto original = ctx.Original<ReadFn>(0x51e9d0);
    for (uint32_t version = 0; version <= kVersionNow; ++version) {
        for (uint32_t round = 0; round < 8; ++round) {
            const uint32_t seed = version * 100 + round;
            std::mt19937 rng(seed ^ 0x51e9d0u);
            SaveBuilder builder{{}, rng, version, !Chance(rng, 4)};
            builder.Build();
            ReadCase c{version, &builder.save, kNever, builder.hasRecord, rng() & 0xffffff00u, static_cast<uint32_t>(rng())};
            if (Chance(rng, 4)) c.error |= 1u + Pick(rng, 255); // an error the stream already had
            RunReadCase(ctx, original, c, seed);
            c.failAt = Pick(rng, static_cast<uint32_t>(builder.save.size()));
            RunReadCase(ctx, original, c, seed);
        }
    }
}

// Saves cut short at every one of their values, for a version of each generation of the layout.
DIFF_TEST(TSPerson9_ReadTruncated, 0x51e9d0)
{
    const Stands stands;
    const auto original = ctx.Original<ReadFn>(0x51e9d0);
    for (const uint32_t version : {0x5u, 0x9u, 0xcu, 0x2cu, 0x35u, 0x3du, 0x72u, 0xa0u, kVersionNow}) {
        std::mt19937 rng(version ^ 0x7274u);
        SaveBuilder builder{{}, rng, version, true};
        builder.Build();
        for (size_t failAt = 0; failAt < builder.save.size(); ++failAt)
            RunReadCase(ctx, original, {version, &builder.save, failAt, true, 0, static_cast<uint32_t>(rng())},
                        static_cast<uint32_t>(failAt));
    }
}

DIFF_TEST(TSPerson9_SkipLegacyBlock, 0x51f7a0)
{
    const Stands stands;
    const auto original = ctx.Original<SkipFn>(0x51f7a0);
    for (uint32_t version = 0; version <= 0x48; ++version) {
        for (uint32_t round = 0; round < 24; ++round) {
            const uint32_t seed = version * 100 + round;
            std::mt19937 rng(seed ^ 0x51f7a0u);
            SaveBuilder builder{{}, rng, version, !Chance(rng, 4)};
            builder.LegacyBlock();
            ReadCase c{version, &builder.save, kNever, builder.hasRecord, 0, static_cast<uint32_t>(rng())};
            for (const bool cut : {false, true}) {
                if (cut) {
                    if (builder.save.empty()) break;
                    c.failAt = Pick(rng, static_cast<uint32_t>(builder.save.size()));
                }
                const PersonShape shape{c.personSeed, false};
                const Result a = Run(false, shape, &c, 0, [&](World &w) {
                    FillStack();
                    original(w.person, &gIn);
                    return 0u;
                });
                const Result b = Run(true, shape, &c, 0, [&](World &w) {
                    FillStack();
                    w.Person()->SkipLegacyBlock(&gIn);
                    return 0u;
                });
                Compare(ctx, cut ? "SkipLegacyBlock, cut short" : "SkipLegacyBlock", version, seed, a, b);
                if (!cut && (a.cursor != builder.save.size() || b.cursor != builder.save.size()))
                    ctx.Fail("SkipLegacyBlock v0x%x seed %u: used %zu / %zu of %zu saved values", version, seed, a.cursor,
                             b.cursor, builder.save.size());
            }
        }
    }
}

DIFF_TEST(TSPerson9_Write, 0x524440)
{
    const Stands stands;
    const auto original = ctx.Original<WriteFn>(0x524440);
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed ^ 0x524440u);
        const uint32_t error = (rng() & 0xffffff00u) | (Chance(rng, 3) ? 1u + Pick(rng, 255) : 0u);
        const PersonShape shape{static_cast<uint32_t>(rng()), true};
        const Result a = Run(false, shape, nullptr, error, [&](World &w) { return uint32_t{original(w.person, &gOut)}; });
        const Result b = Run(true, shape, nullptr, error, [&](World &w) { return uint32_t{OurWrite(w)}; });
        Compare(ctx, "Write", kVersionNow, seed, a, b);
        if (a.written != b.written) ctx.Fail("Write seed %u: saves differ", seed);
        if (a.returned != ((error & 0xff) == 0)) ctx.Fail("Write seed %u: returned %u for error 0x%x", seed, a.returned, error);
    }
}

// A save written by either side, read back by either side into another person and written again: the same save (the
// queues Read appends to start empty).
DIFF_TEST(TSPerson9_RoundTrip, 0x51e9d0)
{
    const Stands stands;
    const auto originalWrite = ctx.Original<WriteFn>(0x524440);
    const auto originalRead = ctx.Original<ReadFn>(0x51e9d0);
    const auto write = [&](World &w) { return w.ours ? OurWrite(w) : originalWrite(w.person, &gOut); };
    for (uint32_t seed = 0; seed < 60; ++seed) {
        for (const bool oursWrites : {false, true}) {
            const Save save =
                Run(oursWrites, {seed, true}, nullptr, 0, [&](World &w) { return uint32_t{write(w)}; }).written;
            const ReadCase c{kVersionNow, &save, kNever, true, 0, 0};
            for (const bool oursReads : {false, true}) {
                const Result back = Run(oursReads, {seed + 1000, false}, &c, 0, [&](World &w) {
                    w.Its().mPendingQueue.Clear();
                    w.Its().mActionQueue.Clear();
                    // Read leaves the selected interaction alone when the save has none.
                    if (cITSInteraction *const selected = std::exchange(RawPointer(w.Its().mSelectedInteraction), nullptr))
                        selected->Release();
                    const bool read = w.ours ? OurRead(w) : originalRead(w.person, &gIn);
                    return uint32_t{read && write(w)};
                });
                ++ctx.cases;
                if (back.returned != 1 || back.written != save || back.mismatches != 0 || back.leaked != 0 || back.refsLeft != 0)
                    ctx.Fail("round trip seed %u (write %d, read %d): returned %u, %zu / %zu values, %lld blocks and %d "
                             "references left",
                             seed, oursWrites, oursReads, back.returned, back.written.size(), save.size(), back.leaked,
                             back.refsLeft);
            }
        }
    }
}
