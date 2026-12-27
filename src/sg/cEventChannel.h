#pragma once
#include "game/vtable.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h" // cIGZPersistSerializableReferent
#include "sg/cEventKeyList.h"
#include "sg/cEventKey.h"

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cEventChannel (lane 261118l, row AN-3c; real C++ inheritance since lane 261123k): an animation's
// event channel, a cEventKeyList with an owner and the channel interface's searches by time and by value. RVAs are
// 1.18.0.187. Objects come from operator new (0x34 bytes); the class factory is Create (registered with the COM
// director, class id 0xbb426c5d). The RTTI's bases: virtual cIGZPersistSerializableReferent, virtual cIEventChannel,
// cEventKeyList (on virtual cIEventKeyList).
//
// Layout (0x34 bytes; the compiler's, checked below and by the slots test):
//   +0x00 primary vtable (the image's 0xe62f18: 0 the deleting destructor 0x9e2390, 1 Append 0x9e1ca0, 2 Insert
//         0x9e1c10: the list's)
//   +0x04 vbptr (the image's 0xe62fe0 {-4, 0x2c, 0x1c, 0x24}: word 1 the key list face, 2 the persist face, 3 the
//         channel face)
//   +0x08 reference count, +0x0c the key vector (cEventKeyList's)
//   +0x18 the owner (set and read through the channel face's slots 16 and 17, bodies shared with other classes)
//   +0x1c vtordisp of the persist face
//   +0x20 the persist face (cIGZPersistSerializableReferent; the image's vtable 0xe62f28, 7 slots)
//   +0x24 vtordisp of the channel face
//   +0x28 the channel face (cIEventChannel; the image's vtable 0xe62f48, 23 slots)
//   +0x2c vtordisp of the key list face
//   +0x30 the key list face (cIEventKeyList; the image's vtable 0xe62fa8, 14 slots)
// The most-derived constructor first stores the interfaces' vtables 0xdaf4a4, 0xe62eb8 and 0xe62e08 at the faces.
//
// The image's face slots are vtordisp thunks (a body's `this` is its face's static place: the persist face's bodies
// object + 0x20, the channel face's object + 0x28) or 8-byte adapters to the list's bodies. Slots 14/15, 18, 19 and 20
// sit in one function with their thunk (db/missed-functions.jsonl); the bodies are hooked, through
// cEventChannelAdapters. The image's bodies shared with other classes (AddRef 0x9e0c84, Release 0x9e0ef2, GetAt
// 0x9e1b70, Count 0x9e1c82, SetOwner 0x9d8f10, GetOwner 0x9d5513) are not hooked; ours are the overrides below.
namespace nGZSceneDBAnim {

// cIEventChannel (iid 0xfb426c63; the image's own table 0xe62eb8): a key list ordered by time, with an owner and
// searches.
class cIEventChannel : public cIEventKeyList {
public:
    virtual cIGZPersistSerializableReferent *AsPersist() = 0;      // 14
    virtual cIGZPersistSerializableReferent *AsPersistConst() = 0; // 15 (the same body)
    virtual void SetOwner(void *owner) = 0;                        // 16
    virtual void *GetOwner() = 0;                                  // 17
    virtual uint32_t FirstAfter(float time, uint32_t start) = 0;     // 18
    virtual uint32_t FirstAtOrAfter(float time, uint32_t start) = 0; // 19
    virtual int32_t FindValue(uint32_t value, int32_t start, bool reverse) = 0; // 20
    virtual int32_t FindValueText(uint32_t value, const char *key, const char *text, int32_t start,
                                  bool reverse) = 0; // 21
    virtual int32_t FindValueNumber(uint32_t value, const char *key, int32_t number, int32_t start,
                                    bool reverse) = 0; // 22
};

class cEventChannel : public virtual cIGZPersistSerializableReferent, public virtual cIEventChannel, public cEventKeyList {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr int32_t kPersistOffset = 0x20; // the persist face's static place (its adapters' distance)
    static constexpr int32_t kChannelOffset = 0x28; // the channel face's
    static constexpr uint32_t kTypeId = 0xbb426c5d;
    static constexpr uint32_t kVersion = 1;

    // 0x9e2520 (cdecl): a new channel, constructed most-derived; its channel face.
    static cIEventChannel *Create();
    // 0x9e2590: the class id.
    static uint32_t TypeId();

    // 0x9e2290 (ret 4, the most-derived flag): the list's constructor (as a base), no owner.
    cEventChannel();
    // 0x9e2330: the class's vtables back, then the list's destructor.
    ~cEventChannel() override; // primary slot 0: the deleting destructor 0x9e2390 (sized delete, 0x34)
    cEventChannel(const cEventChannel &) = delete;
    cEventChannel &operator=(const cEventChannel &) = delete;

    // ---- every face's cIGZUnknown and persist slots (one final overrider each) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;   // 0, 0x9e2b00
    uint32_t AddRef() override;                                // 1 (0x9e0c84, shared: the list's)
    uint32_t Release() override;                               // 2 (0x9e0ef2, shared: the list's)
    void Read(ifaces::cIGZPersistReader *reader) override;     // 3, 0x9e2b90: ReadChannel's work
    cPersistTypeInfo GetTypeInfo() override;                   // 4, 0x9e2ce0 (`this` not read)
    void Write(ifaces::cIGZPersistWriter *writer) override;    // 5, 0x9e2db0: WriteChannel's work
    void *GetOwnerInfo() override;                          // persist 6, 0x9e2c80: the owner's root

    // ---- the key list slots (the list's bodies, but PushBack) ----
    cIGZUnknown *KeyAt(uint32_t index) override;               // 6
    cIGZUnknown *GetAt(uint32_t index) override;               // 7
    uint32_t PushBack(cIGZUnknown *key) override;              // 8, 0x9e23d0: AddKey
    void RemoveAt(uint32_t index) override;                    // 9
    void EraseFrom(uint32_t index) override;                   // 10
    void Clear() override;                                     // 11
    int32_t Find(cIGZUnknown *key, uint32_t start) override;   // 12
    uint32_t Count() override;                                 // 13

    // ---- the channel's own ----
    cIGZPersistSerializableReferent *AsPersist() override;      // 14, 0x9e24e0
    cIGZPersistSerializableReferent *AsPersistConst() override; // 15, 0x9e24e0
    void SetOwner(void *owner) override;                        // 16 (0x9d8f10, shared)
    void *GetOwner() override;                                  // 17 (0x9d5513, shared)
    uint32_t FirstAfter(float time, uint32_t start) override;      // 18, 0x9e2a20
    uint32_t FirstAtOrAfter(float time, uint32_t start) override;  // 19, 0x9e2980
    int32_t FindValue(uint32_t value, int32_t start, bool reverse) override; // 20, 0x9e25c0
    int32_t FindValueText(uint32_t value, const char *key, const char *text, int32_t start,
                          bool reverse) override; // 21, 0x9e2670
    int32_t FindValueNumber(uint32_t value, const char *key, int32_t number, int32_t start,
                            bool reverse) override; // 22, 0x9e2800

    // Read's and Write's bodies with the image's eax (the hooks' adapters pass it on).
    uint32_t ReadChannel(ifaces::cIGZPersistReader *reader);
    uint32_t WriteChannel(ifaces::cIGZPersistWriter *writer);

    void *mOwner; // +0x18
};
static_assert(sizeof(cEventChannel) == cEventChannel::kSize && offsetof(cEventChannel, mOwner) == 0x18,
              "cEventChannel layout");

// The RVA hooks' entry points (src/hook/tables/AnimEvents.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (the persist face's object + 0x20, the channel face's
// object + 0x28); the destructors take the object.
struct cEventChannelAdapters {
    static void __fastcall Destruct(cEventChannel *self, void *);                                       // 0x9e2330
    static cEventChannel *__fastcall DeletingDestructor(cEventChannel *self, void *, uint32_t flags);   // 0x9e2390
    // The persist face's.
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);               // 0x9e2b00
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);             // 0x9e2b90
    static SharedChannelTypeName *__fastcall GetTypeInfo(void *face, void *, SharedChannelTypeName *out); // 0x9e2ce0
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);            // 0x9e2db0
    static void *__fastcall OwnerRoot(void *face, void *);                                              // 0x9e2c80
    // The channel face's.
    static uint32_t __fastcall AddKey(void *face, void *, cIGZUnknown *key);                            // 0x9e23d0
    static void *__fastcall PersistFace(void *face, void *);                                            // 0x9e24e0
    static uint32_t __fastcall FirstAfter(void *face, void *, float time, uint32_t start);              // 0x9e2a20
    static uint32_t __fastcall FirstAtOrAfter(void *face, void *, float time, uint32_t start);          // 0x9e2980
    static int32_t __fastcall FindValue(void *face, void *, uint32_t value, int32_t start, bool reverse); // 0x9e25c0
    static int32_t __fastcall FindValueText(void *face, void *, uint32_t value, const char *key, const char *text,
                                            int32_t start, bool reverse); // 0x9e2670
    static int32_t __fastcall FindValueNumber(void *face, void *, uint32_t value, const char *key, int32_t number,
                                              int32_t start, bool reverse); // 0x9e2800
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag last on the stack), by a C name
// the linker resolves (/alternatename in cEventChannel.cpp). A code address.
extern "C" const uint8_t AN_cEventChannel_Constructor; // 0x9e2290

// The searches the channel and its const proxy share. `View` gives Count() and At(i) (a key's face, both slot calls
// made on each use); a key's slots: 11 the time (float), 12 the value, 14 a property's text (key name, cRZString *out).
namespace event_channel {

inline float KeyTime(void *key) { return static_cast<cIEventKey *>(key)->GetTime(); }
inline uint32_t KeyValue(void *key) { return static_cast<uint32_t>(static_cast<cIEventKey *>(key)->GetValue()); }

// Slot 18: the first index from `start` (unsigned) whose time is after `time`; the count when none is, when `time` is
// at or after the last key's, or when there are no keys.
template <class View> uint32_t FirstAfter(View v, float time, uint32_t start)
{
    const uint32_t n = v.Count();
    if (n == 0) return 0;
    if (time >= KeyTime(v.At(n - 1))) return n;
    for (uint32_t i = start; i < n; ++i)
        if (KeyTime(v.At(i)) > time) return i;
    return n;
}

// Slot 19: as FirstAfter, for the first time at or after `time` (the count when `time` is after the last key's).
template <class View> uint32_t FirstAtOrAfter(View v, float time, uint32_t start)
{
    const uint32_t n = v.Count();
    if (n == 0) return 0;
    if (time > KeyTime(v.At(n - 1))) return n;
    for (uint32_t i = start; i < n; ++i)
        if (KeyTime(v.At(i)) >= time) return i;
    return n;
}

// Slots 20 to 22: from `start` (signed) forward, or backward from `start` (the last index when `start` is at or past
// the count) to 0, the first key whose value is `value` and that `match` accepts; -1 if none.
template <class View, class Match> int32_t FindIndex(View v, uint32_t value, int32_t start, bool reverse, int32_t n,
                                                     Match match)
{
    if (reverse) {
        for (int32_t i = start < n ? start : n - 1; i >= 0; --i) {
            void *const key = v.At(uint32_t(i));
            if (KeyValue(key) == value && match(key)) return i;
        }
    } else {
        for (int32_t i = start; i < n; ++i) {
            void *const key = v.At(uint32_t(i));
            if (KeyValue(key) == value && match(key)) return i;
        }
    }
    return -1;
}

template <class View> int32_t FindValue(View v, uint32_t value, int32_t start, bool reverse)
{
    return FindIndex(v, value, start, reverse, int32_t(v.Count()), [](void *) { return true; });
}

// The property's text read into one local string, built before the count is read and destroyed at the end (or on
// unwind); `test` sees its text.
template <class View, class Test>
int32_t FindValueProperty(View v, uint32_t value, const char *key, int32_t start, bool reverse, Test test)
{
    cRZString text;
    const int32_t n = int32_t(v.Count());
    return FindIndex(v, value, start, reverse, n, [&](void *k) {
        static_cast<cIEventKey *>(k)->GetProperty(key, text.AsInterface());
        return test(text.ToChar());
    });
}

} // namespace event_channel

} // namespace nGZSceneDBAnim
