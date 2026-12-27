#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"

#include <cstdint>
#include <cstdarg>
#include <cstddef>
#include <cstring>
#include <new>
#include <string>

// The game's cIGZString implementation: vtable pointer, std::string (MSVC 14.40 STL, identical to ours), reference
// count. Original vtable: RVA 0xd9b470 (1.18.0.187), 34 slots (cIGZString's 33 + the vector deleting destructor).
//
// A real class: the compiler lays its vtable (`??_7cRZString@@6B@`, ours in every build) and its constructors store it.
// The game's table and ours are a vtable pair to the differential tests (tests/vt_pairs.h); tools/matchcheck.py ties
// ours to 0xd9b470 by the RTTI name. The game's constructor, destructor and slot RVAs are hooked to cRZStringAdapters
// (below), which run these members on strings built with either table.
class cRZString : public cIGZString {
public:
    static constexpr uint32_t kVTable = 0xd9b470; // the game's (its owned symbol: ts2_rva_d9b470)
    static const void *OwnVTable();               // ours: the word our constructors store
    static const void *GameVTable();              // the game's (0xd9b470), for code a raw-word difftest compares
    static const void *VTable() { return OwnVTable(); } // what inline builders not yet converted store
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_cIGZString = 0x089b7dc8;

    // The refcount starts at 0, as in the game's constructors.
    cRZString() : mRefCount(0) {}                                                     // 0x144f5b
    explicit cRZString(const char *text) : mString(text), mRefCount(0) {}            // 0x14116d
    explicit cRZString(const cIGZString &other);                                      // 0x144f2a
    // Inline-only forms (no RVA of their own: the game's callers build these in place).
    cRZString(const char *text, uint32_t length) : mString(text, length), mRefCount(0) {}
    explicit cRZString(const std::string &text) : mString(text), mRefCount(0) {}
    // 0x141eb3, also the copy constructor (vector<cRZString>::push_back 0x1ba265 calls it with 0, npos): the text,
    // and a new count of 0.
    cRZString(const cRZString &other, uint32_t pos = 0, uint32_t count = 0xFFFFFFFFu)
        : mString(other.mString, pos, count), mRefCount(0)
    {
    }
    cRZString &operator=(const cRZString &) = delete;
    // 0x1ad827: the text assigned (the count kept), the string returned.
    cRZString &operator=(const char *text);
    // 0x1ad812: the text appended (the count kept), the string returned.
    cRZString &operator+=(const char *text);

    // Construction on raw storage, for the hook-shaped holders not yet given real members: placement new and an explicit
    // destructor call (no vtable call, as the game's inline builders and destroyers). The four Construct forms are what
    // the game's constructor RVAs are hooked to (thiscall, `this` returned, as the game's), so a holder's call to one
    // is the game's call to that constructor.
    cRZString *Construct() { return ::new (this) cRZString(); }
    cRZString *Construct(const char *text) { return ::new (this) cRZString(text); }
    cRZString *Construct(const cIGZString &other) { return ::new (this) cRZString(other); }
    cRZString *Construct(const cRZString &other, uint32_t pos, uint32_t count)
    {
        return ::new (this) cRZString(other, pos, count);
    }
    void Destruct() { this->cRZString::~cRZString(); }

    bool QueryInterface(uint32_t riid, void **ppvObj) override; // slot 0
    uint32_t AddRef() override;                                 // slot 1
    uint32_t Release() override;                                // slot 2

    void FromChar(const char *src) override;                    // slot 4
    void FromChar(const char *src, uint32_t len) override;      // slot 3
    // Slots 5/6 share one function in the game; slot 7 is a 4-byte getter shared with other classes.
    const char *ToChar() const override { return mString.c_str(); }  // slot 5
    const char *Data() const override { return mString.c_str(); }    // slot 6
    uint32_t Strlen() const override { return static_cast<uint32_t>(mString.size()); } // slot 7
    bool IsEmpty() const override { return mString.empty(); }        // slot 8

    bool IsEqual(const cIGZString *other, bool caseSensitive) const override;           // slot 12
    // Slot 11, the reference form: forwards through this string's own vtable to slot 12. The game's body
    // (0x1ad030, `mov eax, [ecx]; jmp [eax + 0x30]`) is folded with five other classes' slot 11: not hooked.
    bool IsEqual(const cIGZString &other, bool caseSensitive) const override { return IsEqual(&other, caseSensitive); }
    bool IsEqual(const char *other, bool caseSensitive) const override;                 // slot 10
    bool IsEqual(const char *other, uint32_t len, bool caseSensitive) const override;   // slot 9
    int32_t CompareTo(const cIGZString &other, bool caseSensitive) const override;          // slot 15
    int32_t CompareTo(const char *other, bool caseSensitive) const override;                // slot 14
    int32_t CompareTo(const char *other, uint32_t len, bool caseSensitive) const override;  // slot 13

    cRZString &operator=(const cIGZString &other) override;     // slot 16
    void Copy(const cIGZString &other) override;                // slot 17
    void Resize(uint32_t size) override;                        // slot 18
    cRZString *Append(const char *other) override;                          // slot 21
    cRZString *Append(const char *other, uint32_t len) override;            // slot 20
    cRZString *Append(const cIGZString &other) override;                    // slot 19
    cRZString *Insert(uint32_t pos, const char *other, uint32_t len) override; // slot 23
    cRZString *Insert(uint32_t pos, const cIGZString &other) override;         // slot 22
    cRZString *Replace(uint32_t pos, const char *other, uint32_t count) override; // slot 25
    cRZString *Replace(uint32_t pos, const cIGZString &other) override;           // slot 24
    cRZString *Erase(uint32_t pos, uint32_t count) override;                // slot 26
    int32_t Find(const char *other, uint32_t pos, bool caseSensitive) const override;         // slot 28
    int32_t Find(const cIGZString &other, uint32_t pos, bool caseSensitive) const override;   // slot 27
    int32_t RFind(const char *other, uint32_t pos, bool caseSensitive) const override;        // slot 30
    int32_t RFind(const cIGZString &other, uint32_t pos, bool caseSensitive) const override;  // slot 29
    cRZString *Sprintf(const char *fmt, ...) override;                                        // slot 31 (__cdecl)
    cRZString *SprintfVaList(const char *fmt, va_list args) override;                         // slot 32
    // Slot 33, the vector deleting destructor (0x1cbea8; the compiler's in our table).
    virtual ~cRZString() {}

    // Non-virtual prefix tests. 0x1acb54: the first `len` bytes of `text` equal the start of this string
    // (false if len exceeds the size); case-insensitive compares lowercased copies (CRT _strlwr, so NUL
    // ends the text). 0x1acb2c: the same with the other string's Strlen (slot 7) then ToChar (slot 5).
    bool StartsWith(const char *text, uint32_t len, bool caseSensitive) const;
    bool StartsWith(const cIGZString &other, bool caseSensitive) const;
    // 0x1ad622: splits at the first `separator`; when found, `out` receives the prefix and this string keeps the tail
    // after `separator` (returns true); when absent, `out` receives this string's entire text, this string becomes
    // empty, and it returns false.
    bool SplitAt(char separator, cRZString &out);

    // 0x1ad5f0 (next to SplitAt): drops the text up to and including the first `separator` (all of it without one);
    // returns whether there was one.
    bool SkipPast(char separator);

    const cIGZString *AsInterface() const { return this; }
    cIGZString *AsInterface() { return this; }

    // Transitional: the vtable word as `mVTable`, for the inline builders outside src/rz that still store a table into
    // raw storage (the game's for embedded strings, ours elsewhere) instead of running a constructor. Each such store is
    // a hook-shaped straggler to convert to a constructor (lane 261201o's report lists them); new code never uses it.
    const void *VTableWordForBuilders() const
    {
        const void *word;
        std::memcpy(&word, static_cast<const void *>(this), sizeof word);
        return word;
    }
    void SetVTableWordForBuilders(const void *word) { std::memcpy(static_cast<void *>(this), &word, sizeof word); }
    __declspec(property(get = VTableWordForBuilders, put = SetVTableWordForBuilders)) const void *mVTable;

    std::string mString;
    uint32_t mRefCount;
};

static_assert(sizeof(cRZString) == 0x20, "cRZString layout: vptr, std::string, refcount");
static_assert(offsetof(cRZString, mRefCount) == 0x1c, "cRZString layout: refcount at 0x1c");

// The game's cRZString RVAs (src/hook/tables/cRZString.cpp): `this` in ecx (a string built with the game's table or
// ours), each running the member qualified, never through the string's vtable.
struct cRZStringAdapters {
    static void __fastcall Destruct(cRZString *self);                                           // 0x141193
    // 0x1cbea8, slot 33. Bit 1 of `flags`: `self` is the first element of a `new[]` array whose count is the dword
    // before it; every element is destroyed, last first, and with bit 0 the block (count, elements) is freed; returns
    // the block. Otherwise this one string is destroyed, freed with bit 0, and `self` returned.
    static void *__fastcall DeletingDestructor(cRZString *self, void *, uint32_t flags);

    static bool __fastcall QueryInterface(cRZString *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall Release(cRZString *self);
    static void __fastcall FromCharLen(cRZString *self, void *, const char *src, uint32_t len);
    static void __fastcall FromChar(cRZString *self, void *, const char *src);
    static bool __fastcall IsEmpty(const cRZString *self);
    static bool __fastcall IsEqualCharLen(const cRZString *self, void *, const char *other, uint32_t len, bool cs);
    static bool __fastcall IsEqualChar(const cRZString *self, void *, const char *other, bool cs);
    static bool __fastcall IsEqualString(const cRZString *self, void *, const cIGZString *other, bool cs);
    static int32_t __fastcall CompareToCharLen(const cRZString *self, void *, const char *other, uint32_t len, bool cs);
    static int32_t __fastcall CompareToChar(const cRZString *self, void *, const char *other, bool cs);
    static int32_t __fastcall CompareToString(const cRZString *self, void *, const cIGZString &other, bool cs);
    static cRZString *__fastcall Assign(cRZString *self, void *, const cIGZString &other);
    static void __fastcall Copy(cRZString *self, void *, const cIGZString &other);
    static void __fastcall Resize(cRZString *self, void *, uint32_t size);
    static cRZString *__fastcall AppendString(cRZString *self, void *, const cIGZString &other);
    static cRZString *__fastcall AppendCharLen(cRZString *self, void *, const char *other, uint32_t len);
    static cRZString *__fastcall AppendChar(cRZString *self, void *, const char *other);
    static cRZString *__fastcall InsertString(cRZString *self, void *, uint32_t pos, const cIGZString &other);
    static cRZString *__fastcall InsertCharLen(cRZString *self, void *, uint32_t pos, const char *other, uint32_t len);
    static cRZString *__fastcall ReplaceString(cRZString *self, void *, uint32_t pos, const cIGZString &other);
    static cRZString *__fastcall ReplaceCharCount(cRZString *self, void *, uint32_t pos, const char *other,
                                                  uint32_t count);
    static cRZString *__fastcall Erase(cRZString *self, void *, uint32_t pos, uint32_t count);
    static int32_t __fastcall FindString(const cRZString *self, void *, const cIGZString &other, uint32_t pos, bool cs);
    static int32_t __fastcall FindChar(const cRZString *self, void *, const char *other, uint32_t pos, bool cs);
    static int32_t __fastcall RFindString(const cRZString *self, void *, const cIGZString &other, uint32_t pos, bool cs);
    static int32_t __fastcall RFindChar(const cRZString *self, void *, const char *other, uint32_t pos, bool cs);
    static cRZString *__cdecl Sprintf(cRZString *self, const char *fmt, ...); // `this` on the stack, as the slot
    static cRZString *__fastcall SprintfVaList(cRZString *self, void *, const char *fmt, va_list args);
    static bool __fastcall SplitAt(cRZString *self, void *, char separator, cRZString &out); // 0x1ad622
    static bool __fastcall SkipPast(cRZString *self, void *, char separator);                  // 0x1ad5f0
};

// The game's vtable (owned.h, OwnedVTable): `offset ts2_rva_d9b470`, for code that names the game's table itself.
TS2_OWNED_STATIC(const OwnedVTable, d9b470);

// The empty text the game keeps (an owned static: the image's in the hooked game, owned_statics.cpp's otherwise): what code
// passes where the original names 0xd9b9d0.
TS2_OWNED_STATIC(const char, d9b9d0)[];

// Our vtable's address as a link-time constant: a name for `??_7cRZString@@6B@` (cRZString.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cRZString_vftable;
inline const void *cRZString::OwnVTable() { return &ts2_cRZString_vftable; }
inline const void *cRZString::GameVTable() { return &ts2_rva_d9b470; }
