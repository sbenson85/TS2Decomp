#pragma once
#include "game/owned.h"
#include "gz/cIGZMessage2Standard.h"

#include <cstddef>
#include <cstdint>
#include <new>

class cIGZString;

// cRZMessage2Standard: the framework's standard message object (cIGZMessage2Standard, cIGZMessage2, cIGZUnknown). A
// type plus data fields; the message server keeps these in ordered containers, so the type comparisons are part of its
// contract. The game's vtable: RVA 0xda4064 (38 slots: the interface's 37, then the deleting destructor). RVAs are
// 1.18.0.187. Object size 0x2c.
//
// A real class (lane 261201r): the compiler lays its vtable (`??_7cRZMessage2Standard@@6B@`, ours in every build) and
// its constructor and destructor store it; the game's table and ours are a vtable pair to the differential tests
// (tests/vt_pairs.h). The game's constructor (0x1c033d, called from about 400 places) and destructor (0x1c0388) are
// hooked to ours by C names (below), the slots to cRZMessage2StandardAdapters, which run the members qualified on
// messages built with either table. The data getters (slots 9-10, 14-15, 19-20, 24-25 and 32) and AddRef (slot 1) are
// folded with other classes in the image and never hooked.
class cRZMessage2Standard : public cIGZMessage2Standard {
public:
    static constexpr uint32_t kVTable = 0xda4064; // the game's
    static const void *OwnVTable();               // ours: the word our constructor stores
    static constexpr uint32_t kSize = 0x2c;

    // The flag byte: which fields have been set. The setters set their bit (the pointer setters clear it for null);
    // SetType clears kFlagType for a zero type.
    static constexpr uint8_t kFlagType = 0x01;
    static constexpr uint8_t kFlagData1 = 0x02;
    static constexpr uint8_t kFlagData2 = 0x04;
    static constexpr uint8_t kFlagData3 = 0x08;
    static constexpr uint8_t kFlagData4 = 0x10;
    static constexpr uint8_t kFlagExtra = 0x20;
    static constexpr uint8_t kFlagString = 0x40;
    static constexpr uint8_t kFlagObject = 0x80;

    // Messages live in RZMemory blocks (0x1be3b0 / 0x1be3a1). A failed allocation yields null and no object, as the
    // game's call sites check the block before constructing.
    static void *operator new(size_t size) noexcept;
    static void operator delete(void *block);
    static void *operator new(size_t, void *where) noexcept { return where; }
    static void operator delete(void *, void *) noexcept {}

    // 0x1c033d: no reference, no flags, every field zero (bytes 9-11, the flag byte's padding, are left as they were).
    cRZMessage2Standard();
    // 0x1c0388: the extra object, the counted object and the string released, each when set. Virtual: the deleting
    // destructor is slot 37 (0x1c042a), after the interface's 37 slots.
    virtual ~cRZMessage2Standard();
    cRZMessage2Standard(const cRZMessage2Standard &) = delete;
    cRZMessage2Standard &operator=(const cRZMessage2Standard &) = delete;

    // 0x1c0560: a new message, not counted (the COM director's class 0x46df45e7). Null when the allocation fails.
    static cRZMessage2Standard *__cdecl Create();

    // Construction on raw storage, for call sites still built by hand: placement new and an explicit destructor call.
    // Construct is out of line (one function, not inlined into each caller), so a test can stand in for it.
    cRZMessage2Standard *Construct();
    void Destruct() { this->cRZMessage2Standard::~cRZMessage2Standard(); }

    // Slot 0, 0x1c0660: accepts IIDs 1, cIGZMessage2Standard and cIGZMessage2, storing this in *out and taking a
    // reference; other IIDs return false and leave *out alone.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;  // slot 1 (folded 0x148fb0): the count plus one, returned
    // Slot 2, 0x1c0804: the count less one; at one or less the message is deleted (slot 37 with 1) and 0 returned.
    uint32_t Release() override;
    // Slot 3, 0x1c04ea: a new message asked for `iid` (its slot 0) into *out. When it answers, it takes this message's
    // type (this slot 4 into its slot 5) and the result is true; otherwise it is deleted (its slot 37 with 1) and the
    // result is false. A failed allocation returns false and leaves *out alone (the original calls the null object).
    bool Create(uint32_t iid, void **out) override;
    uint32_t GetType() override;                   // slot 4 (folded 0x145770)
    uint32_t SetType(uint32_t type) override;      // slot 5, 0x1c0915: kFlagType set for a nonzero type, cleared for 0
    bool IsEqual(cIGZMessage2 *other) override;    // slot 6, 0x1c03c8: this type equals other's (its slot 4)
    bool IsLess(cIGZMessage2 *other) override;     // slot 7, 0x1c03de: this type below other's (unsigned)

    // The four data words (slots 8-27, five each): whether set, the word as a number and as a pointer (one folded
    // getter each), and the setters (one body each: 0x1c0874, 0x1c0882, 0x1c0890, 0x1c089e), which set the flag.
    bool HasData1() override;                      // slot 8, 0x1c05a0
    uint32_t GetData1() override;                  // slot 9 (folded 0x149cf0)
    void *GetVoid1() override;                     // slot 10 (the same body)
    void SetData1(uint32_t value) override;        // slot 11, 0x1c0874
    void SetVoid1(void *value) override;           // slot 12 (the same body)
    bool HasData2() override;                      // slot 13, 0x1c05a8
    uint32_t GetData2() override;                  // slot 14 (folded 0x149d00)
    void *GetVoid2() override;                     // slot 15
    void SetData2(uint32_t value) override;        // slot 16, 0x1c0882
    void SetVoid2(void *value) override;           // slot 17
    bool HasData3() override;                      // slot 18, 0x1c05b1
    uint32_t GetData3() override;                  // slot 19 (folded 0x148ba0, 4 bytes)
    void *GetVoid3() override;                     // slot 20
    void SetData3(uint32_t value) override;        // slot 21, 0x1c0890
    void SetVoid3(void *value) override;           // slot 22
    bool HasData4() override;                      // slot 23, 0x1c05ba
    uint32_t GetData4() override;                  // slot 24 (folded 0x147d00)
    void *GetVoid4() override;                     // slot 25
    void SetData4(uint32_t value) override;        // slot 26, 0x1c089e
    void SetVoid4(void *value) override;           // slot 27

    // The string, the counted object and the extra object: owned references (RZUnknownSlot::Assign, 0x142080, counts
    // the new one and releases the old one), each flag set for non-null and cleared for null.
    bool HasString() override;                              // slot 28, 0x1c05e0
    // Slot 29, 0x1c05f4: when this has a string (this slot 28), the string's QueryInterface(iid, out); false otherwise.
    bool GetString(uint32_t iid, void **out) override;
    void SetString(const cIGZString *text) override;        // slot 30, 0x1c08f2
    bool HasIGZUnknown() override;                          // slot 31, 0x1c05cc
    cIGZUnknown *GetIGZUnknown() override;                  // slot 32 (folded 0x15e970): no reference taken
    void SetIGZUnknown(cIGZUnknown *object) override;       // slot 33, 0x1c08cf
    bool HasExtra() override;                               // slot 34, 0x1c05c3
    bool GetExtra(uint32_t iid, void **out) override;       // slot 35, 0x1c0582: slot 29 for the extra object
    void SetExtra(cIGZUnknown *object) override;            // slot 36, 0x1c08ac

    uint32_t mRefCount = 0;   // +0x04
    uint8_t mFlags = 0;       // +0x08 the kFlag bits
    uint32_t mType = 0;       // +0x0C
    // The four data words. The interface has a number face (SetData1 / GetData1 ...) and a pointer face (SetVoid1 /
    // GetVoid1 ...) over the same slot, and senders and receivers mix them: a word stored as a number may be read back as
    // a pointer and the other way round (the game has one 4-byte field per slot). The field is the word; the pointer
    // face is the same 32 bits (std::bit_cast, Win32).
    static_assert(sizeof(void *) == sizeof(uint32_t), "cRZMessage2Standard: a data word holds a pointer (Win32)");
    uint32_t mData[4] = {}; // +0x10
    cIGZString *mString = nullptr;  // +0x20
    cIGZUnknown *mObject = nullptr; // +0x24
    cIGZUnknown *mExtra = nullptr;  // +0x28
};

static_assert(sizeof(cRZMessage2Standard) == cRZMessage2Standard::kSize, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mRefCount) == 0x04, "cRZMessage2Standard layout: the count after the vptr");
static_assert(offsetof(cRZMessage2Standard, mFlags) == 0x08, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mType) == 0x0C, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mData) == 0x10, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mString) == 0x20, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mObject) == 0x24, "cRZMessage2Standard layout");
static_assert(offsetof(cRZMessage2Standard, mExtra) == 0x28, "cRZMessage2Standard layout");

// The constructor and destructor as C names for their hook rows (`??0` / `??1`, cRZMessage2Standard.cpp,
// /alternatename): the game's RVAs are these functions themselves.
extern "C" const uint8_t cRZMessage2Standard_Constructor; // 0x1c033d
extern "C" const uint8_t cRZMessage2Standard_Destructor;  // 0x1c0388

// The game's slot RVAs (src/hook/tables/cRZMessage2Standard.cpp): `this` in ecx (a message built with the game's table
// or ours), each running the member qualified, never through the message's vtable.
struct cRZMessage2StandardAdapters {
    using Self = cRZMessage2Standard;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out); // 0x1c0660
    static uint32_t __fastcall Release(Self *self);                                        // 0x1c0804
    static bool __fastcall Create(Self *self, void *, uint32_t iid, void **out);           // 0x1c04ea
    static uint32_t __fastcall SetType(Self *self, void *, uint32_t type);                 // 0x1c0915
    static bool __fastcall IsEqual(Self *self, void *, cIGZMessage2 *other);               // 0x1c03c8
    static bool __fastcall IsLess(Self *self, void *, cIGZMessage2 *other);                // 0x1c03de
    static bool __fastcall HasData1(Self *self);                                           // 0x1c05a0
    static void __fastcall SetData1(Self *self, void *, uint32_t value);                   // 0x1c0874
    static bool __fastcall HasData2(Self *self);                                           // 0x1c05a8
    static void __fastcall SetData2(Self *self, void *, uint32_t value);                   // 0x1c0882
    static bool __fastcall HasData3(Self *self);                                           // 0x1c05b1
    static void __fastcall SetData3(Self *self, void *, uint32_t value);                   // 0x1c0890
    static bool __fastcall HasData4(Self *self);                                           // 0x1c05ba
    static void __fastcall SetData4(Self *self, void *, uint32_t value);                   // 0x1c089e
    static bool __fastcall HasString(Self *self);                                          // 0x1c05e0
    static bool __fastcall GetString(Self *self, void *, uint32_t iid, void **out);        // 0x1c05f4
    static void __fastcall SetString(Self *self, void *, const cIGZString *text);          // 0x1c08f2
    static bool __fastcall HasIGZUnknown(Self *self);                                      // 0x1c05cc
    static void __fastcall SetIGZUnknown(Self *self, void *, cIGZUnknown *object);         // 0x1c08cf
    static bool __fastcall HasExtra(Self *self);                                           // 0x1c05c3
    static bool __fastcall GetExtra(Self *self, void *, uint32_t iid, void **out);         // 0x1c0582
    static void __fastcall SetExtra(Self *self, void *, cIGZUnknown *object);              // 0x1c08ac
    // 0x1c042a: the destructor, then with flag 1 the block freed through RZMemory::Free unless flag 4 is also set (the
    // compiler's `::delete` form: the original hands the block to the image's global sized delete, an empty function).
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};

// Our vtable's address as a link-time constant: a name for `??_7cRZMessage2Standard@@6B@` (cRZMessage2Standard.cpp).
extern "C" const OwnedVTable ts2_cRZMessage2Standard_vftable;
inline const void *cRZMessage2Standard::OwnVTable() { return &ts2_cRZMessage2Standard_vftable; }
