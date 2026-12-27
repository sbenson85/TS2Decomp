#pragma once
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator: storage from the allocator service
#include "gz/cGZPropertySet.h"         // gzany:: type ids and vtables
#include "gz/cIGZAny.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <unordered_set>
#include <utility>

class cIGZString;

// The cIGZAny value classes the property sets hold (lane DQ, from lane DM's structure pass; RVAs 1.18.0.187), in the
// standalone shape (lane GZ; the rest in lane 261204a): each derives from cIGZAny (the image's cGZAny<Value> between
// them has no code or vtable of its own), our vtable is the compiler's, and the hooked slots go through the adapters
// below, which serve the objects the game still builds with its own vtables.
//
// cIGZAny slots: 0 deleting destructor(flags), 1 Assign(source) (copies only from the same type id, returns 1 in
// al, else 0), 2 Compare(other), 3 Clone(), 4 GetType(), 5 GetTypeName() (in the image, the text stored right after
// the class's 6-slot vtable: vtable + 0x18).
//
// Two translation units: AnyUint32 and AnyBoolean (0x14xxxx-0x179xxx) are built for speed (cGZAny.cpp); the
// set's own instantiations of AnySint32 / AnyFloat32 / AnyString / AnyAny (0x1bexxx) and AnyStringSet
// (0x236xxx-0x238xxx) for size (cGZAny.size.cpp). Identical bodies are folded across the family: one deleting
// destructor for AnyUint32 + AnyBoolean (0x14c5f0) and one for AnySint32 + AnyFloat32 + AnyAny (0x1bedcb), one
// Assign for AnySint32 + AnyFloat32 + AnyAny (0x1bf068). Only these classes use the folded bodies, so they are hooked
// (through AnyUint32's and AnySint32's adapters); our vtables have the compiler's own copies.

// The strings and the set AnyStringSet holds. EA's containers take their storage from the allocator service
// (slot 3 allocates, slot 4 frees; 0x177110 for string buffers, 0x1e7190 for list nodes, 0x1d0879 / 0x1d0903 for the
// bucket vector), and the set hashes with nGZLog::HashChars over the text up to its first NUL (h * 33 + c).
// Otherwise this is MSVC 14.40's unordered_set: 0x20 bytes (max load factor, list head and size, bucket vector,
// mask, bucket count), the same code as ours.
using GZString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;
static_assert(sizeof(GZString) == 0x18);

struct GZStringHash {
    size_t operator()(const GZString &text) const;
};

using GZStringSet = std::unordered_set<GZString, GZStringHash, std::equal_to<GZString>, GZServiceAllocator<GZString>>;
static_assert(sizeof(GZStringSet) == 0x20);

// The set's own out-of-line members, as the game calls them (this = the set).
struct GZStringSetOps {
    GZStringSet mSet;

    GZStringSetOps *Construct();                                          // 0x551af0: empty, 8 buckets
    void Destruct();                                                      // 0x551d90
    std::pair<GZStringSet::iterator, bool> Insert(const GZString &text);  // 0x5573a0 (ret 8; /O2 copy)
    std::pair<GZStringSet::iterator, bool> InsertSize(const GZString &text); // 0x236a4b (ret 8; /O1 copy)
    // 0x236b0b (ret 8: result buffer, text); 0x236fc5 is a library match (std::unordered_set::operator=):
    // AnyStringSet::Assign uses the standard operator= directly.
    GZStringSet::iterator Find(const GZString &text);
};
static_assert(sizeof(GZStringSetOps) == 0x20);

namespace gz {

// AnyUint32 (vtable 0xd9f534; type id 0xeb61e4f7).
struct AnyUint32 : public cIGZAny { // a struct, as the original (RTTI .?AUAnyUint32@@)
    static constexpr uint32_t kGameVTable = gzany::kUint32VTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit AnyUint32(uint32_t value) : mValue(value) {}
    AnyUint32(const AnyUint32 &) = default;
    ~AnyUint32() override = default;                     // slot 0, 0x14c5f0 (folded: the vtable reset, delete 8)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x177b90
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x177b70: unsigned -1 / 0 / 1
    cIGZAny *Clone() const override;                     // slot 3, 0x177ab0
    uint32_t GetType() const override;                   // slot 4, 0x179d00
    const char *GetTypeName() const override;            // slot 5, 0x179d10: "AnyUint32"

    uint32_t mValue; // +4
};
static_assert(sizeof(AnyUint32) == 8);
static_assert(offsetof(AnyUint32, mValue) == 4);

// AnyBoolean (vtable 0xd9c670; type id 0xcba908e1): the value is the byte at +4, compared and copied as a raw byte;
// the three bytes after it are never written (Clone leaves them as operator new returned them) nor read.
struct AnyBoolean : public cIGZAny { // a struct, as the original (RTTI .?AUAnyBoolean@@)
    static constexpr uint32_t kGameVTable = gzany::kBooleanVTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit AnyBoolean(uint8_t value) : mValue(value) {}
    AnyBoolean(const AnyBoolean &) = default;
    ~AnyBoolean() override = default;                    // slot 0, 0x14c5f0 (folded, as AnyUint32's)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x14e760: the byte only
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x14e5b0: unsigned bytes
    cIGZAny *Clone() const override;                     // slot 3, 0x14df70
    uint32_t GetType() const override;                   // slot 4, 0x1522b0
    const char *GetTypeName() const override;            // slot 5, 0x1522c0: "AnyBoolean"

    uint8_t mValue; // +4
};
static_assert(sizeof(AnyBoolean) == 8);
static_assert(offsetof(AnyBoolean, mValue) == 4);

// AnySint32 (vtable 0xda3d48; type id 0x0c264712).
struct AnySint32 : public cIGZAny { // a struct, as the original (RTTI .?AUAnySint32@@)
    static constexpr uint32_t kGameVTable = gzany::kSint32VTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit AnySint32(int32_t value) : mValue(value) {}
    AnySint32(const AnySint32 &) = default;
    ~AnySint32() override = default;                     // slot 0, 0x1bedcb (folded: the vtable reset, delete 8)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x1bf068 (folded: the dword)
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x1befcf: signed -1 / 0 / 1
    cIGZAny *Clone() const override;                     // slot 3, 0x1bef56
    uint32_t GetType() const override;                   // slot 4, 0x1bf5c5
    const char *GetTypeName() const override;            // slot 5, 0x1bf5dd: "AnySint32"

    int32_t mValue; // +4
};
static_assert(sizeof(AnySint32) == 8);
static_assert(offsetof(AnySint32, mValue) == 4);

// AnyFloat32 (vtable 0xda3d70; type id 0xabc78708).
struct AnyFloat32 : public cIGZAny { // a struct, as the original (RTTI .?AUAnyFloat32@@)
    static constexpr uint32_t kGameVTable = gzany::kFloat32VTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit AnyFloat32(float value) : mValue(value) {}
    AnyFloat32(const AnyFloat32 &) = default;
    ~AnyFloat32() override = default;                    // slot 0, 0x1bedcb (folded: the vtable reset, delete 8)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x1bf068 (folded: the dword)
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x1befac: -1 when other > this, 1 when this >
                                                          // other, else 0 (NaN on either side compares equal)
    cIGZAny *Clone() const override;                     // slot 3, 0x1bef35
    uint32_t GetType() const override;                   // slot 4, 0x1bf5bf
    const char *GetTypeName() const override;            // slot 5, 0x1bf5d7: "AnyFloat32"

    float mValue; // +4
};
static_assert(sizeof(AnyFloat32) == 8);
static_assert(offsetof(AnyFloat32, mValue) == 4);

// AnyAny (anonymous namespace in the game, vtable 0xda3e00; type id 0xae24d4f7): how a property set stores a value of
// any other type, as the pointer to a Clone of it. The Any itself does not own the clone: its destructor leaves it
// alone (the set's entry code deletes it), Compare orders the pointers and Clone copies the pointer.
struct AnyAny : public cIGZAny {
    static constexpr uint32_t kGameVTable = gzany::kAnyAnyVTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    explicit AnyAny(cIGZAny *held) : mHeld(held) {}
    AnyAny(const AnyAny &) = default;
    ~AnyAny() override = default;                        // slot 0, 0x1bedcb (folded, as AnySint32's)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x1bf068 (folded: the pointer)
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x1bef94: the pointers, unsigned
    cIGZAny *Clone() const override;                     // slot 3, 0x1bef14: shares the held clone
    uint32_t GetType() const override;                   // slot 4, 0x1bf5b9
    const char *GetTypeName() const override;            // slot 5, 0x1bf5d1: "AnyAny"

    cIGZAny *mHeld; // +4 the held value (a clone; not owned)
};
static_assert(sizeof(AnyAny) == 8);
static_assert(offsetof(AnyAny, mHeld) == 4);

// AnyString (vtable 0xda3d98; type id 0x0b8bea18): a counted cIGZString (normally a 0x20-byte cRZString). Copies and
// Assign share the string object, so two AnyStrings can alias one text.
struct AnyString : public cIGZAny { // a struct, as the original (RTTI .?AUAnyString@@)
    static constexpr uint32_t kGameVTable = gzany::kStringVTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    AnyString() : mString(nullptr) {}                    // inline in the game (a null string)
    AnyString(const AnyString &source);                  // 0x1bec79 (ret 4): AddRef the shared string
    explicit AnyString(const cIGZString &text);          // 0x1ce6ab (ret 4): a new cRZString copy of text
    explicit AnyString(const char *text);                // 0x213fbb (ret 4): a new cRZString of text
    AnyString &operator=(const AnyString &) = delete;
    ~AnyString() override;                               // 0x1bed50: Release; slot 0 0x1bedeb
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x1bf097: shares source's string
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x1befeb: case-sensitive CompareTo
    cIGZAny *Clone() const override;                     // slot 3, 0x1bef77: shares the string
    uint32_t GetType() const override;                   // slot 4, 0x1bf5cb
    const char *GetTypeName() const override;            // slot 5, 0x1bf5e3: "AnyString"

    cIGZString *mString; // +4 counted; may be null

private:
    // The counted-pointer assignment the original stores through (RZUnknownSlot::Assign): AddRef the new string,
    // store it, Release the old one; nothing when they are the same object.
    void Share(cIGZString *string);
};
static_assert(sizeof(AnyString) == 8);
static_assert(offsetof(AnyString, mString) == 4);

// AnyStringSet (vtable 0xdac644; type id 0xad9a861e), 0x24 bytes: the set of strings (its deleting destructor
// frees 0x24; +8 / +0xc are the set's list head and size).
struct AnyStringSet : public cIGZAny { // a struct, as the original (RTTI .?AUAnyStringSet@@)
    static constexpr uint32_t kGameVTable = gzany::kStringSetVTable;
    static const void *OwnVTable(); // ours (a vtable pair, tests/vt_pairs.cpp)

    AnyStringSet() = default;                            // inline in the game (an empty set: 0x551af0)
    AnyStringSet(const AnyStringSet &source);            // 0x236c35 (ret 4): the set built from source's strings
    AnyStringSet &operator=(const AnyStringSet &) = delete;
    ~AnyStringSet() override = default;                  // 0x236f02: the set's destructor; slot 0 0x237034
    bool Contains(const GZString &text) const;           // 0x237c75 (ret 4)
    bool Assign(const cIGZAny &source) override;         // slot 1, 0x237679: set assignment
    int32_t Compare(const cIGZAny &other) const override; // slot 2, 0x237621: 1 when both hold the same strings, else 0
    cIGZAny *Clone() const override;                     // slot 3, 0x2375ea
    uint32_t GetType() const override;                   // slot 4, 0x238790
    const char *GetTypeName() const override;            // slot 5, 0x238796: "AnyStringSet"

    GZStringSet mSet; // +4
};
static_assert(sizeof(AnyStringSet) == 0x24);
static_assert(offsetof(AnyStringSet, mSet) == 4);

// The hooks' entry points (docs/standalone-shape.md step 6): `this` in ecx is an object with the game's vtable or
// ours; each forwards to our member by a qualified (non-virtual) call. DeletingDestructor is slot 0 of the game's
// table: the destructor, then with flags & 1 the object's bytes freed.
template <class Value> struct AnyAdapters {
    static Value *__fastcall DeletingDestructor(Value *self, void *, uint32_t flags);
    static bool __fastcall Assign(Value *self, void *, const cIGZAny *source);
    static int32_t __fastcall Compare(const Value *self, void *, const cIGZAny *other);
    static cIGZAny *__fastcall Clone(const Value *self, void *);
    static uint32_t __fastcall GetType(const Value *self, void *);
    static const char *__fastcall GetTypeName(const Value *self, void *);
};

template <class Value> Value *__fastcall AnyAdapters<Value>::DeletingDestructor(Value *self, void *, uint32_t flags)
{
    self->Value::~Value();
    if (flags & 1) ::operator delete(self, sizeof(Value));
    return self;
}

template <class Value> bool __fastcall AnyAdapters<Value>::Assign(Value *self, void *, const cIGZAny *source)
{
    [[msvc::forceinline_calls]] return self->Value::Assign(*source);
}

template <class Value> int32_t __fastcall AnyAdapters<Value>::Compare(const Value *self, void *, const cIGZAny *other)
{
    [[msvc::forceinline_calls]] return self->Value::Compare(*other);
}

template <class Value> cIGZAny *__fastcall AnyAdapters<Value>::Clone(const Value *self, void *)
{
    [[msvc::forceinline_calls]] return self->Value::Clone();
}

template <class Value> uint32_t __fastcall AnyAdapters<Value>::GetType(const Value *self, void *)
{
    [[msvc::forceinline_calls]] return self->Value::GetType();
}

template <class Value> const char *__fastcall AnyAdapters<Value>::GetTypeName(const Value *self, void *)
{
    [[msvc::forceinline_calls]] return self->Value::GetTypeName();
}

// Instantiated next to the bodies, in the file built like the original (cGZAny.cpp: speed; cGZAny.size.cpp: size).
extern template struct AnyAdapters<AnyUint32>;
extern template struct AnyAdapters<AnyBoolean>;
extern template struct AnyAdapters<AnySint32>;
extern template struct AnyAdapters<AnyFloat32>;
extern template struct AnyAdapters<AnyAny>;
extern template struct AnyAdapters<AnyString>;
extern template struct AnyAdapters<AnyStringSet>;

// The hooked constructors and destructors (the game builds and destroys these objects inline as well).
struct AnyStringAdapters {
    static AnyString *__fastcall CopyConstruct(void *memory, void *, const AnyString *source);    // 0x1bec79
    static AnyString *__fastcall ConstructFromString(void *memory, void *, const cIGZString *text); // 0x1ce6ab
    static AnyString *__fastcall ConstructFromChar(void *memory, void *, const char *text);       // 0x213fbb
    static void __fastcall Destruct(AnyString *self, void *);                                     // 0x1bed50
};

struct AnyStringSetAdapters {
    static AnyStringSet *__fastcall CopyConstruct(void *memory, void *, const AnyStringSet *source); // 0x236c35
    static void __fastcall Destruct(AnyStringSet *self, void *);                                     // 0x236f02
    static bool __fastcall Contains(const AnyStringSet *self, void *, const GZString *text);        // 0x237c75
};

} // namespace gz

// Our compiler's tables under C names (src/gz/cGZAny.cpp, src/gz/cGZAny.size.cpp).
extern "C" const OwnedVTable ts2_AnyUint32_vftable;
extern "C" const OwnedVTable ts2_AnyBoolean_vftable;
extern "C" const OwnedVTable ts2_AnySint32_vftable;
extern "C" const OwnedVTable ts2_AnyFloat32_vftable;
extern "C" const OwnedVTable ts2_AnyAny_vftable;
extern "C" const OwnedVTable ts2_AnyString_vftable;
extern "C" const OwnedVTable ts2_AnyStringSet_vftable;
inline const void *gz::AnyUint32::OwnVTable() { return &ts2_AnyUint32_vftable; }
inline const void *gz::AnyBoolean::OwnVTable() { return &ts2_AnyBoolean_vftable; }
inline const void *gz::AnySint32::OwnVTable() { return &ts2_AnySint32_vftable; }
inline const void *gz::AnyFloat32::OwnVTable() { return &ts2_AnyFloat32_vftable; }
inline const void *gz::AnyAny::OwnVTable() { return &ts2_AnyAny_vftable; }
inline const void *gz::AnyString::OwnVTable() { return &ts2_AnyString_vftable; }
inline const void *gz::AnyStringSet::OwnVTable() { return &ts2_AnyStringSet_vftable; }
