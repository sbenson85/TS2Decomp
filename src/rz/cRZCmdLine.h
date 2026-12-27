#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <new>

// The command-line object: the process command line split into arguments, plus the switch lookups
// ("/name:value", "-x", "\name") the startup code uses everywhere. Original vtable: RVA 0xd9b4fc
// (1.18.0.187), 17 slots: cIGZCmdLine's 15, the scalar deleting destructor (15) and a
// GetArgument-style accessor (16) that is not part of the interface.
//
// A real class: the compiler lays its vtable (`??_7cRZCmdLine@@6B@`) and its constructors store it. The game's table
// and ours are a vtable pair to the differential tests (tests/vt_pairs.cpp). The game's constructor, destructor and
// slot RVAs are hooked to the Construct forms and cRZCmdLineAdapters (below), which run these members on objects built
// with either table.

// The interface (slot order is ABI; MSVC puts an overload group at the first declaration's position
// in reverse declaration order, so the three IsSwitchPresent and two GetIndexOfSwitch overloads are
// declared in the opposite order to their slots).
class cIGZCmdLine : public cIGZUnknown {
public:
    virtual int32_t ArgC() const = 0;                                       // slot 3
    virtual const char *ArgV(int32_t index) const = 0;                      // slot 4
    virtual bool GetCommandLineText(cIGZString &out) const = 0;             // slot 5
    virtual int32_t Find(const cIGZString &text, bool caseSensitive) const = 0;          // slot 6
    virtual int32_t FindSubString(const cIGZString &text, bool caseSensitive) const = 0; // slot 7
    virtual bool IsSwitchPresent(char sw, cIGZString &param, bool trimQuotes) const = 0;                 // slot 10
    virtual bool IsSwitchPresent(const cIGZString &sw) const = 0;                                        // slot 9
    virtual bool IsSwitchPresent(const cIGZString &sw, cIGZString &param, bool trimQuotes) const = 0;    // slot 8
    virtual int32_t GetIndexOfSwitch(char sw, int32_t start) const = 0;                                  // slot 12
    virtual int32_t GetIndexOfSwitch(const cIGZString &sw, int32_t start) const = 0;                     // slot 11
    virtual bool InsertArgument(const cIGZString &arg, int32_t index) = 0;  // slot 13
    virtual bool EraseArgument(int32_t index) = 0;                          // slot 14
};

// std::vector<cRZString> in the game's layout (MSVC 14.40, 32-byte elements: first, last, end of
// storage), with the instantiated helpers the command line and other classes (cTSStringSet, font
// tables) call. The game's elements are destroyed through their vtable (slot 33, flags 0) and
// copy-constructed with cRZString::Construct(other, 0, -1), so none of this is std::vector.
// Each member is the RVA noted; all are __thiscall on the vector (the first member of the object
// they belong to), the static ones __cdecl.
struct cRZStringVector {
    static constexpr uint32_t kMaxElements = 0x7ffffff;
    static constexpr int kSlotDeletingDestructor = 33; // cRZString's vtable slot used to destroy elements

    cRZString *mFirst;
    cRZString *mLast;
    cRZString *mEnd;

    int32_t Count() const { return static_cast<int32_t>(mLast - mFirst); }

    cRZString *PushBack(const cRZString &value);                  // 0x1ac271: capacity must be spare; returns the old end
    cRZString *EmplaceReallocate(cRZString *where, const cRZString &value); // 0x1ac291: reallocating insert; returns the new element
    cRZString *PushBackAny(const cRZString &value);               // the `if (last == end) realloc else push` pair at the call sites
    cRZString **Insert(cRZString **out, cRZString *where, const cRZString &value); // 0x1ae427 (returns out)
    cRZString **Erase(cRZString **out, cRZString *where);         // 0x1af56e (returns out)
    uint32_t CalculateGrowth(uint32_t newSize) const;             // 0x143994
    void ChangeArray(cRZString *newFirst, uint32_t newSize, uint32_t newCapacity); // 0x1ad8db
    void Tidy();                                                  // 0x1441eb: destroy, free, zero
    void Clear();                                                 // the clear() inlined in the constructor's parser (0x1adb0b has the same shape)
    // 0x14155c (ret 8): assign(first, first + count) (the vector's operator= 0x1420af, cTSStringSet::vf10 0x1eed90):
    // past the capacity, the old elements destroyed and freed and a new block of the geometric growth taken (length_error
    // past kMaxElements) before copy-constructing; past the size, the existing elements assigned and the rest
    // copy-constructed; otherwise the first `count` assigned and the surplus destroyed.
    void AssignCounted(const cRZString *first, uint32_t count);

    static void DestroyRange(cRZString *first, cRZString *last, const void *allocator); // 0x141663 (cdecl)
    static cRZString *UninitializedCopy(const cRZString *first, const cRZString *last, cRZString *dest, const void *allocator); // 0x1ac987 (cdecl)
    static cRZString *CopyBackward(const cRZString *first, const cRZString *last, cRZString *destEnd); // 0x1ae350 (cdecl)
    static cRZString *CopyForward(const cRZString *first, const cRZString *last, cRZString *dest);     // 0x1ae37a (cdecl)
    static cRZString *CopyN(const cRZString *first, uint32_t count, cRZString *dest);                 // 0x141633 (cdecl)
    static cRZString *UninitializedCopyN(const cRZString *first, uint32_t count, cRZString *dest, const void *allocator); // 0x141a91 (cdecl)
};

static_assert(sizeof(cRZStringVector) == 12, "cRZStringVector layout");

class cRZCmdLine : public cIGZCmdLine {
public:
    static constexpr uint32_t kVTable = 0xd9b4fc; // the game's
    static const void *OwnVTable();               // ours: the word our constructors store
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kGZIID_cIGZCmdLine = 0xa31e539c;

    // Constructors (all leave the refcount 0) ------------------------------------------------
    cRZCmdLine();                                     // 0x1ae5e5: empty command line
    explicit cRZCmdLine(const char *text);            // 0x1ae5a3: copy of the text, parsed into arguments
    explicit cRZCmdLine(cIGZCmdLine *other);          // 0x1ae4e8: text and arguments taken from another command line
    cRZCmdLine(const cRZCmdLine &) = delete;
    cRZCmdLine &operator=(const cRZCmdLine &) = delete; // the game's assignment (0x1420d2) is fw_startup::AssignCmdLine

    // Construction on raw storage (placement new, explicit destructor call): what the game's constructor and
    // destructor RVAs are hooked to (thiscall, `this` returned), and what the holders that build one in place use.
    cRZCmdLine *Construct() { return ::new (this) cRZCmdLine(); }
    cRZCmdLine *Construct(const char *text) { return ::new (this) cRZCmdLine(text); }
    cRZCmdLine *Construct(cIGZCmdLine *other) { return ::new (this) cRZCmdLine(other); }
    void Destruct() { this->cRZCmdLine::~cRZCmdLine(); } // 0x14201d

    // cIGZCmdLine slots --------------------------------------------------------------------
    bool QueryInterface(uint32_t riid, void **ppvObj) override;   // slot 0, 0x1af4a0
    uint32_t AddRef() override;                                   // slot 1 (0x148fb0, shared with every refcounted class)
    uint32_t Release() override;                                  // slot 2, 0x1af4d8 (folded with two other classes' Release)
    int32_t ArgC() const override;                                // slot 3, 0x1af537
    const char *ArgV(int32_t index) const override;               // slot 4, 0x1af541
    bool GetCommandLineText(cIGZString &out) const override;      // slot 5, 0x1aedba (folded with two other classes)
    int32_t Find(const cIGZString &text, bool caseSensitive) const override;          // slot 6, 0x1ae9d3
    int32_t FindSubString(const cIGZString &text, bool caseSensitive) const override; // slot 7, 0x1aea85
    bool IsSwitchPresent(char sw, cIGZString &param, bool trimQuotes) const override;              // slot 10, 0x1af321
    bool IsSwitchPresent(const cIGZString &sw) const override;                                     // slot 9, 0x1af09e
    bool IsSwitchPresent(const cIGZString &sw, cIGZString &param, bool trimQuotes) const override; // slot 8, 0x1af0ee
    int32_t GetIndexOfSwitch(char sw, int32_t start) const override;                               // slot 12, 0x1aef39
    int32_t GetIndexOfSwitch(const cIGZString &sw, int32_t start) const override;                  // slot 11, 0x1aedd0
    bool InsertArgument(const cIGZString &arg, int32_t index) override;  // slot 13, 0x1af02a
    bool EraseArgument(int32_t index) override;                          // slot 14, 0x1ae992

    // Not part of the interface: the scalar deleting destructor (slot 15, 0x142229) and an argument accessor.
    virtual ~cRZCmdLine();                                               // 0x14201d
    virtual cRZString *GetArgument(int32_t index) const;                 // slot 16, 0x1ae610 (empty string when out of range)

    // Helpers (__thiscall, `this` unused) -----------------------------------------------------
    void Parse(const cRZString &text, cRZStringVector &out);     // 0x1ae6fe: split the text into arguments
    void RebuildText(cRZStringVector &args, cRZString &text);    // 0x1ae632: join the arguments back into text

    uint32_t mRefCount;      // 0x04
    cRZStringVector mArgs;   // 0x08: the arguments (each a cRZString)
    cRZString mText;         // 0x14: the whole command line as text
    cRZString mEmpty;        // 0x34: stays empty; what ArgV/GetArgument return for an index past the end
};

static_assert(sizeof(cRZCmdLine) == cRZCmdLine::kSize, "cRZCmdLine size");
static_assert(offsetof(cRZCmdLine, mRefCount) == 0x04, "cRZCmdLine layout");
static_assert(offsetof(cRZCmdLine, mArgs) == 0x08, "cRZCmdLine layout");
static_assert(offsetof(cRZCmdLine, mText) == 0x14, "cRZCmdLine layout");
static_assert(offsetof(cRZCmdLine, mEmpty) == 0x34, "cRZCmdLine layout");

// The game's cRZCmdLine slot RVAs (src/hook/tables/cRZCmdLine.cpp): `this` in ecx (an object built with the game's
// table or ours), each running the member qualified, never through the object's vtable.
struct cRZCmdLineAdapters {
    static void *__fastcall DeletingDestructor(cRZCmdLine *self, void *, uint32_t flags); // 0x142229
    static bool __fastcall QueryInterface(cRZCmdLine *self, void *, uint32_t riid, void **ppvObj);
    static int32_t __fastcall ArgC(const cRZCmdLine *self);
    static const char *__fastcall ArgV(const cRZCmdLine *self, void *, int32_t index);
    static int32_t __fastcall Find(const cRZCmdLine *self, void *, const cIGZString &text, bool caseSensitive);
    static int32_t __fastcall FindSubString(const cRZCmdLine *self, void *, const cIGZString &text, bool caseSensitive);
    static bool __fastcall IsSwitchPresentValue(const cRZCmdLine *self, void *, const cIGZString &sw, cIGZString &param,
                                                bool trimQuotes);                                       // slot 8
    static bool __fastcall IsSwitchPresentName(const cRZCmdLine *self, void *, const cIGZString &sw); // slot 9
    static bool __fastcall IsSwitchPresentChar(const cRZCmdLine *self, void *, char sw, cIGZString &param,
                                               bool trimQuotes);                                        // slot 10
    static int32_t __fastcall GetIndexOfSwitchName(const cRZCmdLine *self, void *, const cIGZString &sw, int32_t start);
    static int32_t __fastcall GetIndexOfSwitchChar(const cRZCmdLine *self, void *, char sw, int32_t start);
    static bool __fastcall InsertArgument(cRZCmdLine *self, void *, const cIGZString &arg, int32_t index);
    static bool __fastcall EraseArgument(cRZCmdLine *self, void *, int32_t index);
    static cRZString *__fastcall GetArgument(const cRZCmdLine *self, void *, int32_t index);
};

// Our vtable's address as a link-time constant: a name for `??_7cRZCmdLine@@6B@` (cRZCmdLine.size.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cRZCmdLine_vftable;
inline const void *cRZCmdLine::OwnVTable() { return &ts2_cRZCmdLine_vftable; }
