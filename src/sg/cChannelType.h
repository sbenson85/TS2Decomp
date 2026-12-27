#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"    // cPersistTypeInfo
#include "sg/cChannelStrategy.h"    // cIChannelStrategy
#include "sg/cGeometryBuilder.h"    // cIGZPersistSerializable2
#include "ts/CountedRef.h"
#include "ifaces/cIChannelType.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim's channel types (lane 261117m, row AN-2a; real C++ inheritance since lane 261211d): the heap singletons
// a channel's data (cChannelData, sg/cChannelData.h) asks how many floats it holds, and which strategy blends them.
// cChannelTypeF1..F4 hold 1-4 components; cChannelTypeXYZ (a position) is F3 with its own strategy, cChannelTypeQ (a
// rotation quaternion) F4 with its own strategy and 3 key channels. RVAs are 1.18.0.187.
//
// The RTTI's bases: cChannelTypeF<n> on virtual cIChannelTypeF<n>, on virtual cIChannelType, on virtual
// cIGZPersistSerializable2; cChannelTypeXYZ on virtual cIChannelTypeXYZ (on virtual cIChannelTypeF3), then
// cChannelTypeF3 (at 0); Q likewise on F4. MSVC 14.40 lays them out as the game's compiler did
// (tests/anim_channels_types.cpp checks the constructors' words):
//   +0x00 primary vtable (2 slots: the deleting destructor, SetStrategy)
//   +0x04 vbptr: word 1 the persist face, 2 the cIChannelType face, 3 the cIChannelTypeF<n> part, 4 (XYZ, Q) theirs
//   +0x08 reference count             +0x0c the strategy (counted)
//   +0x10 vtordisp, +0x14 the cIGZPersistSerializable2 face (QI, AddRef, Release, Read, GetTypeInfo, Write)
//   +0x18 vtordisp, +0x1c the cIChannelType face (5 slots), +0x20 its vbptr
//   +0x24 the cIChannelTypeF<n> part's vbptr (no slots of its own); XYZ and Q: +0x28 their part's
// F1-F4 are 0x28 bytes, XYZ and Q 0x2c.
//
// The image's face slots are vtordisp thunks `sub ecx, [ecx - 4]; jmp body`, so a hooked body's `this` is the face's
// static place: the hook rows take the adapters below. Not hooked (bodies the image folds with other classes'): AddRef
// 0x9dc120, Release 0x9dc370, Read 0x9dc310 (XYZ and Q: 0x3b7bd0), SetStrategy 0x9dc390, the component and key counts
// (0x2bc28f, 0x9dcc94, 0x9dd144) and GetHandler (0x7d8120).
namespace nGZSceneDBAnim {

// A channel type (cIChannelType::vftable 0xe62678; slot order = declaration order).
class cIChannelType : public virtual cIGZPersistSerializable2 {
public:
    static constexpr uint32_t kIid = 0x5b016a10;
    virtual uint32_t ComponentCount() = 0;  // 0: the floats one value holds
    virtual uint32_t Count() = 0;           // 1: the floats a channel's data holds (slot 0's answer)
    virtual uint32_t ByteSize() = 0;        // 2: Count floats, in bytes
    virtual int32_t KeyChannelCount() = 0;  // 3: the key channels (a rotation's three angles)
    virtual cIChannelStrategy *GetHandler() = 0; // 4: the strategy that blends and keys the data (uncounted)
};

// The same face as the generated view (ifaces/cIChannelType.h) the channels' and strategies' callers still take.
inline ifaces::cIChannelType *ChannelTypeView(cIChannelType *type)
{
    return reinterpret_cast<ifaces::cIChannelType *>(type);
}

// The 1- to 4-component interfaces (iids by component count): no slots of their own.
inline constexpr uint32_t kChannelTypeFIid[5] = {0, 0xfc16343d, 0x6d41b6f4, 0xfb071a39, 0xfb115a99};

template <uint32_t N> class cIChannelTypeF : public virtual cIChannelType {
public:
    static constexpr uint32_t kIid = kChannelTypeFIid[N];
};

// The position and rotation interfaces: no slots of their own.
class cIChannelTypeXYZ : public virtual cIChannelTypeF<3> {
public:
    static constexpr uint32_t kIid = 0xbb0aff2f;
};
class cIChannelTypeQ : public virtual cIChannelTypeF<4> {
public:
    static constexpr uint32_t kIid = 0x1b115b28;
};

// The 1- to 4-component types' type ids (the persist record's) and names, by component count.
inline constexpr uint32_t kChannelTypeFClassId[5] = {0, 0x3c163443, 0x6d41b703, 0x9b071a30, 0x1b115a91};
inline constexpr const char *kChannelTypeFName[5] = {
        nullptr, "cChannelTypeF1", "cChannelTypeF2", "cChannelTypeF3", "cChannelTypeF4"};

// nGZSceneDBAnim::cChannelTypeF1..F4: N floats a value, blended by cChannelStrategy (class 0xdbd60b2f).
template <uint32_t N> class cChannelTypeF : public virtual cIChannelTypeF<N> {
public:
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kClassId = kChannelTypeFClassId[N];
    static constexpr uint32_t kStrategyClassId = 0xdbd60b2f;
    static constexpr uint32_t kVersion = 1;
    static constexpr ptrdiff_t kPersistFaceOffset = 0x14, kTypeFaceOffset = 0x1c;

    cChannelTypeF();           // ret 4 (the most-derived flag): the strategy asked of the framework
    virtual ~cChannelTypeF();  // primary slot 0 the deleting destructor
    // Primary slot 1: the strategy counted in, the old one released.
    virtual void SetStrategy(cIChannelStrategy *strategy);

    // The singleton (built on first use, kept counted in its cell), as its interface part.
    static cIChannelTypeF<N> *__cdecl Instance();
    static cIGZUnknown *__cdecl InstanceUnknown(); // the singleton as its cIGZUnknown
    static uint32_t __cdecl ClassId();
    // The singleton's cIChannelType face, as the generated view callers type it.
    static ifaces::cIChannelType *Type() { return ChannelTypeView(Instance()); }

    // cIGZUnknown.
    bool QueryInterface(uint32_t riid, void **ppv) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    // cIGZPersistSerializable2.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;
    void Write(ifaces::cIGZPersistWriter *writer) override;
    // Write's body: the type record written and its name released; the release's answer, or the write's without a name.
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer);

    // cIChannelType.
    uint32_t ComponentCount() override;
    uint32_t Count() override;    // 0x9dc260 (all six types)
    uint32_t ByteSize() override; // 0x9dc240 (all six types)
    int32_t KeyChannelCount() override;
    cIChannelStrategy *GetHandler() override;

protected:
    uint32_t mRefCount = 0;                   // +0x08
    fx::CountedRef<cIChannelStrategy> mStrategy; // +0x0c

    friend struct cChannelTypeLayoutCheck;
};

using cChannelTypeF1 = cChannelTypeF<1>;
using cChannelTypeF2 = cChannelTypeF<2>;
using cChannelTypeF3 = cChannelTypeF<3>;
using cChannelTypeF4 = cChannelTypeF<4>;

// nGZSceneDBAnim::cChannelTypeXYZ (type id 0x5b0aff38): a position, F3 blended by cChannelStrategyXYZ (0x3b11af68).
class cChannelTypeXYZ : public virtual cIChannelTypeXYZ, public cChannelTypeF3 {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0x5b0aff38;
    static constexpr uint32_t kStrategyClassId = 0x3b11af68;

    cChannelTypeXYZ(); // 0x9dd310: F3's, then its own strategy in F3's place
    ~cChannelTypeXYZ() override; // 0x9dd470: F3's (deleting 0x9dd4c0)
    static cIChannelTypeXYZ *__cdecl Instance();
    static cIGZUnknown *__cdecl InstanceUnknown();
    static uint32_t __cdecl ClassId();
    static ifaces::cIChannelType *Type() { return ChannelTypeView(Instance()); }

    bool QueryInterface(uint32_t riid, void **ppv) override; // its own iid, then F3's
    void Read(ifaces::cIGZPersistReader *reader) override;   // its own record, then F3's
    cPersistTypeInfo GetTypeInfo() override;
    void Write(ifaces::cIGZPersistWriter *writer) override;
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer); // its own record, then F3's (F3's answer)
};

// nGZSceneDBAnim::cChannelTypeQ (type id 0x1b115b24): a rotation quaternion, F4 blended by cChannelStrategyQ
// (0x9b11af6f), keyed as three angles.
class cChannelTypeQ : public virtual cIChannelTypeQ, public cChannelTypeF4 {
public:
    static constexpr uint32_t kSize = 0x2c;
    static constexpr uint32_t kClassId = 0x1b115b24;
    static constexpr uint32_t kStrategyClassId = 0x9b11af6f;

    cChannelTypeQ(); // 0x9dd780: F4's, then its own strategy in F4's place
    ~cChannelTypeQ() override; // 0x9dd8e0: F4's (deleting 0x9dd930)
    static cIChannelTypeQ *__cdecl Instance();
    static cIGZUnknown *__cdecl InstanceUnknown();
    static uint32_t __cdecl ClassId();
    static ifaces::cIChannelType *Type() { return ChannelTypeView(Instance()); }

    bool QueryInterface(uint32_t riid, void **ppv) override; // its own iid, then F4's
    void Read(ifaces::cIGZPersistReader *reader) override;   // its own record, then F4's
    cPersistTypeInfo GetTypeInfo() override;
    void Write(ifaces::cIGZPersistWriter *writer) override;
    uint32_t WriteTypeRecord(ifaces::cIGZPersistWriter *writer); // its own record, then F4's (F4's answer)

    int32_t KeyChannelCount() override;       // 3
    cIChannelStrategy *GetHandler() override; // 0x9dd960: F4's body, its own copy
};

static_assert(sizeof(cChannelTypeF1) == cChannelTypeF1::kSize && sizeof(cChannelTypeF4) == cChannelTypeF4::kSize &&
                  sizeof(cChannelTypeXYZ) == cChannelTypeXYZ::kSize && sizeof(cChannelTypeQ) == cChannelTypeQ::kSize,
              "channel type sizes");
// The faces' offsets (kPersistFaceOffset, kTypeFaceOffset) are virtual-base offsets, not constants to offsetof:
// tests/anim_channels_types.cpp checks them on live objects.
struct cChannelTypeLayoutCheck {
    static_assert(offsetof(cChannelTypeF1, mRefCount) == 0x08 && offsetof(cChannelTypeF4, mRefCount) == 0x08,
                  "count at +0x08");
    static_assert(offsetof(cChannelTypeF1, mStrategy) == 0x0c && offsetof(cChannelTypeF4, mStrategy) == 0x0c,
                  "strategy at +0x0c");
};

// The hook rows' entry points: `this` as the image passes it (the object for the destructors, the face for the face
// slots), in ecx (__fastcall, edx unused). C is the class whose bodies the image's slot holds.
template <class C> struct cChannelTypeAdapters {
    static void __fastcall Destruct(void *self, void *);
    static void *__fastcall DeletingDestructor(void *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(void *persist, void *, uint32_t riid, void **ppv);
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *persist, void *, cPersistTypeInfo *out);
    static uint32_t __fastcall Write(void *persist, void *, ifaces::cIGZPersistWriter *writer);
};
// The two type-face bodies the six types share (one each in the image), `this` the type face.
struct cChannelTypeFaceAdapters {
    static uint32_t __fastcall Count(void *face, void *);    // 0x9dc260
    static uint32_t __fastcall ByteSize(void *face, void *); // 0x9dc240
};
// Writes a type record (writer slot 28) and releases its name, also when the writer throws (the image's record holder
// releases it on unwind). Answers the name's Release, or the write's answer when there is no name.
uint32_t WriteNamedRecord(ifaces::cIGZPersistWriter *writer, cPersistTypeInfo info);

// Our compiler's constructors (thiscall, the most-derived flag on the stack), named for the hook rows.
extern "C" const uint8_t AN_cChannelTypeF1_Constructor;
extern "C" const uint8_t AN_cChannelTypeF2_Constructor;
extern "C" const uint8_t AN_cChannelTypeF3_Constructor;
extern "C" const uint8_t AN_cChannelTypeF4_Constructor;
extern "C" const uint8_t AN_cChannelTypeXYZ_Constructor;
extern "C" const uint8_t AN_cChannelTypeQ_Constructor;

} // namespace nGZSceneDBAnim

// The singletons' cells, each the interface part Instance() answers. A counted reference in the image: its destructor
// (the Release at exit) is the image's atexit thunk, run by the static initialisers (src/app/StaticInitAtExit.cpp).
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<1> *, 10f5b60);
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<2> *, 10f5b64);
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<3> *, 10f5b68);
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeF<4> *, 10f5b6c);
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeXYZ *, 10f5b74);
TS2_OWNED_STATIC(nGZSceneDBAnim::cIChannelTypeQ *, 10f5b88);
