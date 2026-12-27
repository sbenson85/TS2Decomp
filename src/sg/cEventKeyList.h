#pragma once
#include "gz/cIGZUnknown.h"
#include "sg/cGeometryBuilder.h" // cIGZPersistSerializable2 (declared there, at global scope)
#include "sg/cSharedChannel.h"   // SharedChannelTypeName: the persist type record
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// nGZSceneDBAnim::cEventKeyList (lane 261118k, row AN-3b; real C++ inheritance since lane 261123k): the counted event
// keys of an event channel (each element a cEventKey's face), in a std::vector of counted pointers (the game's
// instances of the vector's members are library code: _Tidy 0x14c060, _Emplace_reallocate 0x18c0c0, emplace 0x9e18d0,
// _Move_unchecked 0x1d6df0; ours are our STL's). RVAs are 1.18.0.187. Objects come from operator new (0x20 bytes). The
// RTTI's bases: virtual cIEventKeyList (itself on cIGZPersistSerializable2, on cIGZUnknown).
//
// Layout (0x20 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe62e44: 0 the deleting destructor 0x9e1ac0, 1 Append 0x9e1ca0, 2 Insert
//         0x9e1c10)
//   +0x04 vbptr (the image's 0xe62e8c: word 1 = the face (+0x1c), relative to +4)
//   +0x08 reference count
//   +0x0c std::vector<fx::CountedRef<cIGZUnknown>> the keys
//   +0x18 vtordisp of the face (= vbtable word 1 - 0x18)
//   +0x1c the face (cIEventKeyList; the image's vtable 0xe62e54, 14 slots). The most-derived constructor first stores
//         the interface's vtable 0xe62e08 there.
//
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`, so a body's `this` is the face at
// its static place (object + 0x1c, in a channel too: there the vtordisp makes up the difference). The thunk of slot 12
// sits in one function with its body (db/missed-functions.jsonl); the bodies are hooked, through cEventKeyListAdapters.
// Bodies the image shares with other classes' vtables, not hooked (our overrides below, reached through our own
// tables): AddRef 0x9e0c84, Release 0x9e0ef2, GetAt 0x9e1b70 (slots 6 and 7) and Count 0x9e1c82.
namespace nGZSceneDBAnim {

// cIEventKeyList (iid 0xbb427bfe; the image's own table 0xe62e08): a list of counted event keys.
class cIEventKeyList : public cIGZPersistSerializable2 {
public:
    virtual cIGZUnknown *KeyAt(uint32_t index) = 0;                 // 6 (the same body as 7)
    virtual cIGZUnknown *GetAt(uint32_t index) = 0;                 // 7
    virtual uint32_t PushBack(cIGZUnknown *key) = 0;                // 8
    virtual void RemoveAt(uint32_t index) = 0;                      // 9
    virtual void EraseFrom(uint32_t index) = 0;                     // 10
    virtual void Clear() = 0;                                       // 11
    virtual int32_t Find(cIGZUnknown *key, uint32_t start) = 0;     // 12
    virtual uint32_t Count() = 0;                                   // 13
};

class cEventKeyList : public virtual cIEventKeyList {
public:
    static constexpr uint32_t kSize = 0x20;
    static constexpr int32_t kFaceOffset = 0x1c; // the virtual base's static place (the adapters' distance)
    static constexpr uint32_t kTypeId = 0x9b427bf9;
    static constexpr uint32_t kVersion = 1;

    using KeyRef = fx::CountedRef<cIGZUnknown>;
    using KeyVector = std::vector<KeyRef>;

    // 0x9e1a30 (ret 4, the most-derived flag): no keys.
    cEventKeyList();
    // 0x9e1a90: the class's vtables back, then the vector destroyed (each key released, the storage freed).
    virtual ~cEventKeyList(); // primary slot 0: the deleting destructor 0x9e1ac0 (sized delete, 0x20)
    cEventKeyList(const cEventKeyList &) = delete;
    cEventKeyList &operator=(const cEventKeyList &) = delete;

    // 0x9e1b90 (COM factory): allocates, constructs, and returns the cIGZUnknown face.
    static cIGZUnknown *__cdecl Create();

    // ---- the primary's own slots ----
    virtual uint32_t Append(cIGZUnknown *key);              // 1, 0x9e1ca0: as the face's PushBack
    virtual uint32_t Insert(cIGZUnknown *key, uint32_t index); // 2, 0x9e1c10: counted, inserted before `index`

    // ---- the face cIEventKeyList (this = object + 0x1c) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;            // 0, 0x9e1d30
    uint32_t AddRef() override;                                         // 1 (0x9e0c84, shared)
    uint32_t Release() override;                                        // 2 (0x9e0ef2, shared)
    void Read(ifaces::cIGZPersistReader *reader) override;              // 3, 0x9e1d90: ReadList's work
    cPersistTypeInfo GetTypeInfo() override;                            // 4, 0x9e2060 (`this` not read)
    void Write(ifaces::cIGZPersistWriter *writer) override;             // 5, 0x9e2120: WriteList's work
    cIGZUnknown *KeyAt(uint32_t index) override;                        // 6 (0x9e1b70, shared)
    cIGZUnknown *GetAt(uint32_t index) override;                        // 7 (0x9e1b70, shared)
    uint32_t PushBack(cIGZUnknown *key) override;                       // 8, 0x9e1af0
    void RemoveAt(uint32_t index) override;                             // 9, 0x9e1f50
    void EraseFrom(uint32_t index) override;                            // 10, 0x9e1fc0
    void Clear() override;                                              // 11, 0x9e1ed0
    int32_t Find(cIGZUnknown *key, uint32_t start) override;            // 12, 0x9e1bd0
    uint32_t Count() override;                                          // 13 (0x9e1c82, shared)

    // Read's and Write's bodies with the image's eax (the slots return nothing, as the interface declares them; the
    // hooks' adapters pass it on).
    uint32_t ReadList(ifaces::cIGZPersistReader *reader);
    uint32_t WriteList(ifaces::cIGZPersistWriter *writer);

    uint32_t mRefCount; // +0x08
    KeyVector mKeys;    // +0x0c
};
static_assert(sizeof(cEventKeyList) == cEventKeyList::kSize && sizeof(cEventKeyList::KeyVector) == 0xc &&
                  offsetof(cEventKeyList, mRefCount) == 0x08 && offsetof(cEventKeyList, mKeys) == 0x0c,
              "cEventKeyList layout");

// The RVA hooks' entry points (src/hook/tables/AnimEvents.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (object + 0x1c); the destructors and the primary's slots take
// the object.
struct cEventKeyListAdapters {
    static void __fastcall Destruct(cEventKeyList *self, void *);                                       // 0x9e1a90
    static cEventKeyList *__fastcall DeletingDestructor(cEventKeyList *self, void *, uint32_t flags);   // 0x9e1ac0
    static uint32_t __fastcall Append(cEventKeyList *self, void *, cIGZUnknown *key);                   // 0x9e1ca0
    static uint32_t __fastcall Insert(cEventKeyList *self, void *, cIGZUnknown *key, uint32_t index);   // 0x9e1c10
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);               // 0x9e1d30
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x9e1d90
    static SharedChannelTypeName *__fastcall GetTypeInfo(void *face, void *, SharedChannelTypeName *out); // 0x9e2060
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x9e2120
    static uint32_t __fastcall PushBack(void *face, void *, cIGZUnknown *key);                          // 0x9e1af0
    static void __fastcall RemoveAt(void *face, void *, uint32_t index);                                // 0x9e1f50
    static void __fastcall EraseFrom(void *face, void *, uint32_t index);                               // 0x9e1fc0
    static void __fastcall Clear(void *face, void *);                                                   // 0x9e1ed0
    static int32_t __fastcall Find(void *face, void *, cIGZUnknown *key, uint32_t start);               // 0x9e1bd0
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag last on the stack), by a C name
// the linker resolves (/alternatename in cEventKeyList.cpp). A code address.
extern "C" const uint8_t AN_cEventKeyList_Constructor; // 0x9e1a30

} // namespace nGZSceneDBAnim
