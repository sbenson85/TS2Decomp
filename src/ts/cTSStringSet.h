#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZCmdLine.h" // cRZStringVector
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

class cIGZString;
class cITSObjectFileRef;
class cITSPersistDBRecord;
namespace ifaces {
class cIGZOStream;
}

// cITSStringSet (interface id 0xfb4cb0de): the 38-slot primary interface of cTSStringSet (vtable 0xda67fc).
// Slot order matches the original vtable; slot 35 is the virtual destructor (deleting destructor 0x1eb230).
class cITSStringSet : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xfb4cb0de;

    virtual cIGZPersistResource *GetPersistResource() = 0;                                  // slot 3  (0x1c04e0)
    virtual void CopyFrom(cIGZUnknown *other) = 0;                                          // slot 4  (0x1eb620)
    virtual uint32_t GetStringCount(int32_t language) = 0;                                  // slot 5  (0x1eb6e0)
    virtual const cRZString *GetString(uint32_t index, int32_t language) = 0;               // slot 6  (0x1ebfb0)
    virtual bool GetStringInto(cIGZString *out, uint32_t index, int32_t language) = 0;      // slot 7  (0x1ec080)
    virtual bool GetStringExact(cIGZString *out, uint32_t index, int32_t language) = 0;     // slot 8  (0x1ebb70)
    virtual void CopyStringFrom(cITSStringSet *source, uint32_t sourceIndex, uint32_t index) = 0; // slot 9  (0x1eeca0)
    virtual void SetString(const cIGZString *text, uint32_t index, int32_t language) = 0;   // slot 10 (0x1eed90)
    virtual void InsertString(const cIGZString *text, uint32_t index, int32_t unusedLanguage) = 0; // slot 11 (0x1ec360)
    virtual uint32_t AppendStringFrom(cITSStringSet *source, uint32_t sourceIndex) = 0;     // slot 12 (0x1eb510)
    virtual uint32_t AppendString(const cIGZString *text, int32_t language) = 0;            // slot 13 (0x1eb550)
    virtual void RemoveString(uint32_t index, int32_t unusedLanguage) = 0;                  // slot 14 (0x1ee3b0)
    virtual bool GetComment(cIGZString *out, uint32_t index, int32_t unusedLanguage) = 0;   // slot 15 (0x1ebb20)
    virtual void SetComment(const cIGZString *text, uint32_t index, int32_t unusedLanguage) = 0; // slot 16 (0x1ee930)
    virtual void SetKey(const uint32_t *key) = 0;                                           // slot 17 (0x1eeba0)
    virtual void SetKeyFromFile(cITSObjectFileRef *file, uint32_t instance, uint32_t type) = 0; // slot 18 (0x1eebf0)
    virtual uint32_t Load() = 0;                                                            // slot 19 (0x6c6b0)
    virtual uint32_t LoadFromFile(cITSObjectFileRef *file, uint32_t instance) = 0;          // slot 20 (0x1ec790)
    virtual uint32_t Commit() = 0;                                                          // slot 21 (0x1ee510)
    virtual uint32_t SaveToFile(cITSObjectFileRef *file, uint32_t instance) = 0;            // slot 22 (0x1ee4f0)
    virtual void LoadAll() = 0;                                                             // slot 23 (0x1eb8f0)
    virtual bool GetName(cIGZString *out) = 0;                                              // slot 24 (0x1ebbe0)
    virtual void SetName(const cIGZString *text) = 0;                                       // slot 25 (0x1eec60)
    virtual uint16_t GetInstanceId() = 0;                                                   // slot 26 (0x1ebbc0, shared_vf)
    virtual void SetInstance(int16_t instance) = 0;                                         // slot 27 (0x1eeb90)
    virtual bool IsWritable() = 0;                                                          // slot 28 (0x1eb580)
    virtual void SortByText() = 0;                                                          // slot 29 (0x1eefd0)
    virtual void ResetSortOrder() = 0;                                                      // slot 30 (0x1ef250)
    virtual uint32_t GetSortedIndex(uint32_t position) = 0;                                 // slot 31 (0x1ebf20)
    virtual void Clear() = 0;                                                               // slot 32 (0x1ee360)
    virtual void SetShowSource(uint8_t show) = 0;                                           // slot 33 (0x1ee690)
    virtual uint8_t GetShowSource() = 0;                                                    // slot 34 (0x1ebb10, 4 B)
    virtual ~cITSStringSet() = default;                                                     // slot 35 (0x1eb230)
    virtual uint32_t GetGroup() = 0;                                                        // slot 36 (0x149cf0)
    virtual void SetGroupId(uint32_t group) = 0;                                            // slot 37 (0x1eeb80, shared_vf)
};

// cTSStringSet: the text resource behind STR#, CTSS, TTAs and FAMs records (framework class 0xdb4cb0f9,
// interface cITSStringSet 0xfb4cb0de, own class iid 0xfb4cbaab). Every member is __thiscall and /O2 ("speed" profile);
// RVAs are 1.18.0.187.
//
// Texts are stored per language (the record's language byte minus 1; 0 is the default, -1 as an argument means the
// current language, cached in 0xff275c from the language service). Indices are 1-based. A set is created empty by
// its factory with only its key; GetStrings/GetComments load one language at a time from the record on first use.
//
// Standalone shape (docs/standalone-shape.md): real C++ class deriving from cITSStringSet (+0) and cIGZPersistResource (+4).
// The compiler emits both vtables; hook-table RVAs forward through cTSStringSetAdapters (qualified non-virtual calls).
//
// The map value owns its strings: the original's map destructor (_Erase_tree 0x1eab00) Tidies each vector
// (0x1441eb) and its copy-assign (0x1eaf90, library) copies them. StringList gives cRZStringVector those semantics.
struct cTSStringSetStringList : cRZStringVector {
    cTSStringSetStringList() : cRZStringVector{} {}
    cTSStringSetStringList(const cTSStringSetStringList &other);            // copy-construct the strings
    cTSStringSetStringList &operator=(const cTSStringSetStringList &other); // assign (map copy-assign)
    ~cTSStringSetStringList();                                              // Tidy 0x1441eb

    void Resize(uint32_t count); // 0x1ef460 (ret 4): shrink by destroying tail elements or grow with empty cRZStrings
    static cRZString *__cdecl ConstructEmpty(cRZString *dest, uint32_t count); // 0x1eaca0 (cdecl)
};
static_assert(sizeof(cTSStringSetStringList) == 12);

// std::map<signed char, vector<cRZString>>: 8 bytes (head, size), 0x20-byte nodes (key at +0x10, vector at +0x14).
// The key compares signed (jl in the original's lower_bound 0x1eab50).
using cTSStringSetMap = std::map<signed char, cTSStringSetStringList>;
static_assert(sizeof(cTSStringSetMap) == 8);

class cTSStringSet : public cITSStringSet, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xda67fc;        // cITSStringSet, 38 slots
    static constexpr uint32_t kPersistVTable = 0xda6898; // cIGZPersistResource face at +4, 12 slots
    static constexpr uint32_t kIid = 0xfb4cb0de;         // cITSStringSet
    static constexpr uint32_t kClassIid = 0xfb4cbaab;    // cTSStringSet itself (QI gives the primary)
    static constexpr uint32_t kPersistIid = 0x456b8f1d;  // cIGZPersistResource (+4 face)
    static constexpr uint32_t kClassId = 0xdb4cb0f9;     // framework class (COMDirectorData: 0x1eba70)
    static constexpr uint32_t kTypeSTR = 0x53545223;     // 'STR#': SetKey's default type
    static constexpr uint32_t kTypeCTSS = 0x43545353;    // 'CTSS' catalog descriptions
    static constexpr uint32_t kTypeTTAs = 0x54544173;    // 'TTAs' pie-menu strings
    static constexpr int kLanguageCount = 44;            // loops run 0..43
    static constexpr int kNameSize = 0x40;               // record name field (factory Write pads to it)

    cTSStringSet();            // 0x1eace0
    ~cTSStringSet() override;  // 0x1eae50 body; slot 35 deleting destructor 0x1eb230
    cTSStringSet(const cTSStringSet &) = delete;
    cTSStringSet &operator=(const cTSStringSet &) = delete;

    static cTSStringSet *Create(); // 0x1eba70 (cdecl, 86 B): COM creator for kClassId

    // cIGZUnknown (shared across +0 and +4; MSVC emits the +4 adjustor thunks 0x1ee2d2 / 0x1448e9 / 0x1ee34a).
    bool QueryInterface(uint32_t riid, void **out) override; // 0x1ee280, slot 0
    uint32_t AddRef() override;                              // 0x145260, slot 1 (shared)
    uint32_t Release() override;                             // 0x1ee330, slot 2

    // cITSStringSet (primary vtable at +0).
    cIGZPersistResource *GetPersistResource() override;                                  // 0x1c04e0, slot 3 (shared)
    void CopyFrom(cIGZUnknown *other) override;                                          // 0x1eb620, slot 4
    uint32_t GetStringCount(int32_t language) override;                                  // 0x1eb6e0, slot 5
    const cRZString *GetString(uint32_t index, int32_t language) override;               // 0x1ebfb0, slot 6
    bool GetStringInto(cIGZString *out, uint32_t index, int32_t language) override;      // 0x1ec080, slot 7
    bool GetStringExact(cIGZString *out, uint32_t index, int32_t language) override;     // 0x1ebb70, slot 8
    void CopyStringFrom(cITSStringSet *source, uint32_t sourceIndex, uint32_t index) override; // 0x1eeca0, slot 9
    void SetString(const cIGZString *text, uint32_t index, int32_t language) override;   // 0x1eed90, slot 10
    void InsertString(const cIGZString *text, uint32_t index, int32_t unusedLanguage) override; // 0x1ec360, slot 11
    uint32_t AppendStringFrom(cITSStringSet *source, uint32_t sourceIndex) override;     // 0x1eb510, slot 12
    uint32_t AppendString(const cIGZString *text, int32_t language) override;            // 0x1eb550, slot 13
    void RemoveString(uint32_t index, int32_t unusedLanguage) override;                  // 0x1ee3b0, slot 14
    bool GetComment(cIGZString *out, uint32_t index, int32_t unusedLanguage) override;   // 0x1ebb20, slot 15
    void SetComment(const cIGZString *text, uint32_t index, int32_t unusedLanguage) override; // 0x1ee930, slot 16
    void SetKey(const uint32_t *key) override;                                           // 0x1eeba0, slot 17
    void SetKeyFromFile(cITSObjectFileRef *file, uint32_t instance, uint32_t type) override; // 0x1eebf0, slot 18
    uint32_t Load() override;                                                            // 0x6c6b0, slot 19 (shared: 0)
    uint32_t LoadFromFile(cITSObjectFileRef *file, uint32_t instance) override;          // 0x1ec790, slot 20
    uint32_t Commit() override;                                                          // 0x1ee510, slot 21
    uint32_t SaveToFile(cITSObjectFileRef *file, uint32_t instance) override;            // 0x1ee4f0, slot 22
    void LoadAll() override;                                                             // 0x1eb8f0, slot 23
    bool GetName(cIGZString *out) override;                                              // 0x1ebbe0, slot 24
    void SetName(const cIGZString *text) override;                                       // 0x1eec60, slot 25
    uint16_t GetInstanceId() override;                                                   // 0x1ebbc0, slot 26 (shared_vf, unhooked)
    void SetInstance(int16_t instance) override;                                         // 0x1eeb90, slot 27
    bool IsWritable() override;                                                          // 0x1eb580, slot 28
    void SortByText() override;                                                          // 0x1eefd0, slot 29
    void ResetSortOrder() override;                                                      // 0x1ef250, slot 30
    uint32_t GetSortedIndex(uint32_t position) override;                                 // 0x1ebf20, slot 31
    void Clear() override;                                                               // 0x1ee360, slot 32
    void SetShowSource(uint8_t show) override;                                           // 0x1ee690, slot 33
    uint8_t GetShowSource() override;                                                    // 0x1ebb10, slot 34 (4 B, unhooked)
    uint32_t GetGroup() override;                                                        // 0x149cf0 (+0 slot 36) / 0x145770 (+4 slot 6)
    void SetGroupId(uint32_t group) override;                                            // 0x1eeb80, slot 37 (shared_vf, unhooked)

    // cIGZPersistResource (secondary vtable at +4; slots 3/4/8/9/10 are cross-family shared_vf, unhooked).
    cGZPersistResourceKey GetKey() override;                       // 0x1ebbd0, +4 slot 3 (shared_vf)
    bool SetKey(const cGZPersistResourceKey &key) override;        // 0x1eec50, +4 slot 4 (shared_vf)
    uint32_t GetType() override;                                   // 0x46390,  +4 slot 5 (shared)
    uint32_t GetInstance() override;                               // 0x149cf0, +4 slot 7 (shared)
    bool SetType(uint32_t type) override;                          // 0x1eefc0, +4 slot 8 (shared_vf)
    bool SetGroup(uint32_t group) override;                        // 0x1eeb70, +4 slot 9 (shared_vf)
    bool SetInstance(uint32_t instance) override;                  // 0x1eec40, +4 slot 10 (shared_vf)
    uint32_t GetRefCount() override;                               // 0x147a30, +4 slot 11 (shared)

    // Non-virtual members.
    cTSStringSetStringList *GetStrings(signed char language);   // 0x1ecf60 (ret 4, 4.8 KB): find or load mStrings
    cTSStringSetStringList *GetComments(signed char language);  // 0x1ec7e0 (ret 4, 1.9 KB): find or load mComments
    cRZStringVector *GetOrAddStrings(signed char language);     // 0x1eb860 (ret 4): find or insert, no loading
    void LoadAllLanguages();                                    // 0x1ec7b0: GetStrings(0..43)
    void MarkNeedsText(uint32_t index, int32_t language);       // 0x1eb250 (ret 8): placeholder comment
    bool WriteStrings(ifaces::cIGZOStream *stream);             // 0x1ef4e0 (ret 4): the 0xfffd body (cIGZOStream)
    static bool OpenResourceRecord(const uint32_t *key, cITSPersistDBRecord **record); // 0x1ec1c0 (cdecl)
    static bool IsValidUtf8(const uint8_t *bytes, int32_t length);                     // 0x1b285f (cdecl): well-formed UTF-8

    // +0x00: cITSStringSet vtable pointer
    // +0x04: cIGZPersistResource vtable pointer
    uint32_t mRefCount;           // +0x08
    uint32_t mKey[4];             // +0x0c type, group, instance, instance high (face key: +4 + 8)
    cRZString mName;              // +0x1c the record's 64-byte name (written by GetStrings/GetComments)
    cTSStringSetMap mStrings;     // +0x3c language -> texts
    cTSStringSetMap mComments;    // +0x44 language -> comments (only language 0 is used)
    std::vector<uint32_t> mSortOrder; // +0x4c positions 0..count (slots 29-31; push_back realloc 0x18b860)
    uint8_t mShowSource;          // +0x58 slot 33/34; GetStringInto appends the source for language -1
    cRZString mSourceName;        // +0x5c file name of the key's segment (slot 33)
};

static_assert(sizeof(cTSStringSet) == 0x7c, "cTSStringSet layout (factory news 0x7c)");
static_assert(offsetof(cTSStringSet, mRefCount) == 0x08);
static_assert(offsetof(cTSStringSet, mKey) == 0x0c);
static_assert(sizeof(cGZPersistResourceKey) == 4 * sizeof(uint32_t));
static_assert(offsetof(cTSStringSet, mName) == 0x1c);
static_assert(offsetof(cTSStringSet, mStrings) == 0x3c);
static_assert(offsetof(cTSStringSet, mComments) == 0x44);
static_assert(offsetof(cTSStringSet, mSortOrder) == 0x4c);
static_assert(offsetof(cTSStringSet, mShowSource) == 0x58);
static_assert(offsetof(cTSStringSet, mSourceName) == 0x5c);

// Qualified non-virtual forwarders for the hook table (never hook a virtual method pointer directly).
struct cTSStringSetAdapters {
    using Self = cTSStringSet;
    static Self *__fastcall Construct(Self *self, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static void __fastcall CopyFrom(Self *self, void *, cIGZUnknown *other);
    static uint32_t __fastcall GetStringCount(Self *self, void *, int32_t language);
    static const cRZString *__fastcall GetString(Self *self, void *, uint32_t index, int32_t language);
    static bool __fastcall GetStringInto(Self *self, void *, cIGZString *out, uint32_t index, int32_t language);
    static bool __fastcall GetStringExact(Self *self, void *, cIGZString *out, uint32_t index, int32_t language);
    static void __fastcall CopyStringFrom(Self *self, void *, cITSStringSet *source, uint32_t sourceIndex, uint32_t index);
    static void __fastcall SetString(Self *self, void *, const cIGZString *text, uint32_t index, int32_t language);
    static void __fastcall InsertString(Self *self, void *, const cIGZString *text, uint32_t index, int32_t unusedLanguage);
    static uint32_t __fastcall AppendStringFrom(Self *self, void *, cITSStringSet *source, uint32_t sourceIndex);
    static uint32_t __fastcall AppendString(Self *self, void *, const cIGZString *text, int32_t language);
    static void __fastcall RemoveString(Self *self, void *, uint32_t index, int32_t unusedLanguage);
    static bool __fastcall GetComment(Self *self, void *, cIGZString *out, uint32_t index, int32_t unusedLanguage);
    static void __fastcall SetComment(Self *self, void *, const cIGZString *text, uint32_t index, int32_t unusedLanguage);
    static void __fastcall SetKey(Self *self, void *, const uint32_t *key);
    static void __fastcall SetKeyFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance, uint32_t type);
    static uint32_t __fastcall LoadFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance);
    static uint32_t __fastcall Commit(Self *self, void *);
    static uint32_t __fastcall SaveToFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance);
    static void __fastcall LoadAll(Self *self, void *);
    static bool __fastcall GetName(Self *self, void *, cIGZString *out);
    static void __fastcall SetName(Self *self, void *, const cIGZString *text);
    static void __fastcall SetInstance(Self *self, void *, int16_t instance);
    static bool __fastcall IsWritable(Self *self, void *);
    static void __fastcall SortByText(Self *self, void *);
    static void __fastcall ResetSortOrder(Self *self, void *);
    static uint32_t __fastcall GetSortedIndex(Self *self, void *, uint32_t position);
    static void __fastcall Clear(Self *self, void *);
    static void __fastcall SetShowSource(Self *self, void *, uint8_t show);
};

// cTSResourceFactoryStringSet (framework class 0xdb4cb1e8, cIGZPersistResourceFactory vtable 0xda68cc, 8 slots,
// 8 bytes). Registered for STR# and CTSS (cTSPersistSystem::Init). Slots 0/2 are the factories' shared_vf bodies
// 0x1ee250/0x1ee310 (QI ids 1 and 0xa56b8f17; Release deletes through slot 7 below 2); slot 1 is 0x148fb0 (verified);
// slot 5 Read is shared_vf 0x1474b0 (returns 0: strings load lazily). Standalone shape: real C++ class deriving from
// cIGZPersistResourceFactory.
class cTSResourceFactoryStringSet : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xda68cc;
    static constexpr uint32_t kClassId = 0xdb4cb1e8;
    static constexpr uint32_t kIid = 0xa56b8f17; // cIGZPersistResourceFactory

    cTSResourceFactoryStringSet() : mRefCount(0) {}
    virtual ~cTSResourceFactoryStringSet() = default; // slot 7: deleting destructor 0x1eb200

    static cTSResourceFactoryStringSet *Create(); // 0x1eba40 (cdecl, 37 B): new 8, vtable, 0

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x1ee250 (shared_vf)
    uint32_t AddRef() override;                              // slot 1, 0x148fb0 (shared_vf)
    uint32_t Release() override;                             // slot 2, 0x1ee310 (shared_vf)
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;               // slot 3, 0x1eb710
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4,
                              uint32_t a5) override;         // slot 4, 0x1eb7c0
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0x1474b0 (shared_vf: false)
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0x1ef2c0

    uint32_t mRefCount; // +4
};

static_assert(sizeof(cTSResourceFactoryStringSet) == 8);
static_assert(offsetof(cTSResourceFactoryStringSet, mRefCount) == 4);

struct cTSResourceFactoryStringSetAdapters {
    using Self = cTSResourceFactoryStringSet;
    static bool __fastcall CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                          uint32_t a4, uint32_t a5);
    static bool __fastcall CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4,
                                                uint32_t a5);
    static bool __fastcall Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
