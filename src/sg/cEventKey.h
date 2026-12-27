#pragma once
#include "game/owned.h"
#include "rz/cRZString.h"
#include "sg/cGeometryBuilder.h" // cIGZPersistSerializable2 (declared there, at global scope)
#include "sg/cSharedChannel.h"   // SharedChannelTypeName: the persist type record

#include <cstddef>
#include <cstdint>

class cIGZString;

// nGZSceneDBAnim::cEventKey (lane 261118k, row AN-3b; real C++ inheritance since lane 261123k): one event of an event
// channel: a time, an integer and a name (a cRZString holding "key=value" properties, read and written by the text
// helpers in sg/EventKeyText.h). RVAs are 1.18.0.187. Objects come from the class's own fixed-size pool (0x9e13f0 /
// 0x9e1470), not the heap. The RTTI's bases: virtual cIEventKey (itself on cIGZPersistSerializable2, on cIGZUnknown).
//
// Layout (0x3c bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe62dac, 1 slot: the deleting destructor 0x9e1490)
//   +0x04 vbptr (the image's 0xe62df0: word 1 = the face (+0x38), relative to +4)
//   +0x08 reference count
//   +0x0c float time
//   +0x10 int32 value
//   +0x14 cRZString name, held inline (built by every constructor, its buffer freed by the destructor)
//   +0x34 vtordisp of the face (= vbtable word 1 - 0x34)
//   +0x38 the face (cIEventKey; the image's vtable 0xe62db4, 15 slots). The most-derived constructor first stores the
//         interface's vtable 0xe62d6c there.
//
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body`, so a body's `this` is the face. The
// thunks of slots 0, 9, 10, 13 and 14 sit in one function with their body (db/missed-functions.jsonl); the bodies are
// hooked, through cEventKeyAdapters. Bodies the image shares with other classes' vtables, not hooked (our overrides
// below, reached through our own tables): AddRef 0x9e14c4 and Release 0x9e169a, SetTime 0x9e1735, SetValue 0x2f472c,
// GetTime 0x9e1769 and GetValue 0x2b6357.
namespace nGZSceneDBAnim {

class cEventKeyConst;

// cIEventKey (iid 0x5b42776d; the image's own table 0xe62d6c): an event key's interface.
class cIEventKey : public cIGZPersistSerializable2 {
public:
    virtual cIEventKey *Clone() = 0;                                     // 6
    virtual void SetTime(float time) = 0;                                // 7
    virtual void SetValue(int32_t value) = 0;                            // 8
    virtual void SetName(const char *name) = 0;                          // 9
    virtual void SetProperty(const char *key, const char *value) = 0;    // 10
    virtual float GetTime() = 0;                                         // 11
    virtual int32_t GetValue() = 0;                                      // 12
    virtual const char *GetName() = 0;                                   // 13
    virtual void GetProperty(const char *key, cIGZString *out) = 0;      // 14
};

class cEventKey : public virtual cIEventKey {
public:
    static constexpr uint32_t kSize = 0x3c;
    static constexpr int32_t kFaceOffset = 0x38; // the virtual base's static place (the adapters' distance)
    static constexpr uint32_t kTypeId = 0x3b427765;
    static constexpr uint32_t kVersion = 5;

    // 0x9e12f0 (ret 4, the most-derived flag): time 0, value 0, an empty name.
    cEventKey();
    // 0x9e1150 (ret 8): a copy of `src`'s time and value and of its name, taken through `src`'s face slot 13 (GetName)
    // and given to this name's FromChar.
    cEventKey(const cEventKey &src);
    // 0x9e1220 (ret 8): from a key of an animation's key table: the time from its unsigned word (+4), the value from
    // its signed word (+6), the name from its primary slot 13.
    explicit cEventKey(const cEventKeyConst &src);
    // 0x9e1370: the class's vtables back, the name's buffer freed (the string's own destructor, inlined: its vtable
    // stored, the buffer freed when it is not the small one, left empty).
    virtual ~cEventKey(); // primary slot 0: the deleting destructor 0x9e1490 (back to the pool)
    cEventKey &operator=(const cEventKey &) = delete;

    // 0x9e1550 (COM factory): allocates from the pool, constructs, and returns the cIGZUnknown face.
    static cIGZUnknown *__cdecl Create();

    // 0x9e13f0 (cdecl; the size is not read) and 0x9e1470 (cdecl; null is ignored).
    static void *__cdecl PoolAlloc(uint32_t size);
    static void __cdecl PoolFree(void *block);
    // noexcept: a null block skips the constructor (the image's Clone checks it), and a constructor that throws gives
    // the block back (the image's unwind).
    static void *operator new(size_t size) noexcept { return PoolAlloc(uint32_t(size)); }
    static void operator delete(void *block) { PoolFree(block); }

    // ---- the face cIEventKey (this = object + 0x38) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;            // 0, 0x9e15c0
    uint32_t AddRef() override;                                         // 1 (0x9e14c4, shared)
    uint32_t Release() override;                                        // 2 (0x9e169a, shared)
    void Read(ifaces::cIGZPersistReader *reader) override;              // 3, 0x9e1620: ReadKey's work
    cPersistTypeInfo GetTypeInfo() override;                            // 4, 0x9e1790 (`this` not read)
    void Write(ifaces::cIGZPersistWriter *writer) override;             // 5, 0x9e1840: WriteKey's work
    cIEventKey *Clone() override;                                       // 6, 0x9e14e0
    void SetTime(float time) override;                                  // 7 (0x9e1735, shared)
    void SetValue(int32_t value) override;                              // 8 (0x2f472c, shared)
    void SetName(const char *name) override;                            // 9, 0x9e1710
    void SetProperty(const char *key, const char *value) override;      // 10, 0x9e16e0
    float GetTime() override;                                           // 11 (0x9e1769, shared)
    int32_t GetValue() override;                                        // 12 (0x2b6357, shared)
    const char *GetName() override;                                     // 13, 0x9e1760
    void GetProperty(const char *key, cIGZString *out) override;        // 14, 0x9e1590

    // Read's and Write's bodies with the image's eax (the slots return nothing, as the interface declares them; the
    // hooks' adapters pass it on).
    uint32_t ReadKey(ifaces::cIGZPersistReader *reader);
    uint32_t WriteKey(ifaces::cIGZPersistWriter *writer);

    uint32_t mRefCount; // +0x08
    float mTime;        // +0x0c
    int32_t mValue;     // +0x10
    // Built and destroyed by hand, as the image's constructors and destructor do.
    union {
        ::cRZString mName; // +0x14
    };
};
static_assert(sizeof(cEventKey) == cEventKey::kSize && offsetof(cEventKey, mRefCount) == 0x08 &&
                  offsetof(cEventKey, mTime) == 0x0c && offsetof(cEventKey, mValue) == 0x10 &&
                  offsetof(cEventKey, mName) == 0x14,
              "cEventKey layout");

// The pool's globals (0x10632b8..0x10632c4): the element size, the block size, the list of blocks and the free list.
// The image's .data starts the sizes at one element's size and 0x1e00; the blocks and the free list are empty.
struct cEventKeyPool {
    uint32_t elementSize = cEventKey::kSize;
    uint32_t blockSize = 0x1e00;
    void *blocks = nullptr;
    void *freeList = nullptr;
};

// The RVA hooks' entry points (src/hook/tables/AnimEvents.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (object + 0x38); the destructors take the object.
struct cEventKeyAdapters {
    static void __fastcall Destruct(cEventKey *self, void *);                                         // 0x9e1370
    static cEventKey *__fastcall DeletingDestructor(cEventKey *self, void *, uint32_t flags);         // 0x9e1490
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);             // 0x9e15c0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);           // 0x9e1620
    static SharedChannelTypeName *__fastcall GetTypeInfo(void *face, void *, SharedChannelTypeName *out); // 0x9e1790
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);          // 0x9e1840
    static cIEventKey *__fastcall Clone(void *face, void *);                                          // 0x9e14e0
    // eax-ignored: SetName's eax is what the string's FromChar or assign leaves; no caller reads it (guard found no direct
    // call site; the slot is called through cIEventKey, declared void, as before this lane).
    static void __fastcall SetName(void *face, void *, const char *name);                             // 0x9e1710
    static void __fastcall SetProperty(void *face, void *, const char *key, const char *value);       // 0x9e16e0
    static const char *__fastcall GetName(void *face, void *);                                        // 0x9e1760
    static void __fastcall GetProperty(void *face, void *, const char *key, cIGZString *out);         // 0x9e1590
};

// The constructors' hooks: our compiler's constructors (thiscall, the most-derived flag last on the stack), by C names
// the linker resolves (/alternatename in cEventKey.cpp). Code addresses.
extern "C" const uint8_t AN_cEventKey_Constructor;          // 0x9e12f0
extern "C" const uint8_t AN_cEventKey_CopyConstructor;      // 0x9e1150
extern "C" const uint8_t AN_cEventKey_FromConstConstructor; // 0x9e1220

} // namespace nGZSceneDBAnim

TS2_OWNED_STATIC(nGZSceneDBAnim::cEventKeyPool, 10632b8);
