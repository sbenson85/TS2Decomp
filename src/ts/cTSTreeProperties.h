#pragma once
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "rz/cRZString.h"
#include <cstddef>
#include <cstdint>
#include <vector>

class TreeParameterFlags : public std::vector<uint8_t> {
public:
    // 0x41bb70 (assign bytes) is std::vector<uint8_t>::assign: library code, called directly.
};
static_assert(sizeof(TreeParameterFlags) == 12);

// cITSTreeProperties (interface id 0x1b36c800): 34 slots on the primary face (cIGZSerializable at +0, virtual
// deleting destructor at slot 33). Declared here until a second implementer appears.
class cITSTreeProperties : public cIGZSerializable {
public:
    virtual uint8_t Initialize(void *owner, uint16_t tree) = 0;            // slot 6
    virtual void CopyFrom(void *other) = 0;                                // slot 7
    virtual bool Equals(void *other) = 0;                                  // slot 8
    virtual void LoadFromService() = 0;                                    // slot 9
    virtual void SaveToService() = 0;                                      // slot 10
    virtual uint8_t IsModified() = 0;                                      // slot 11
    virtual void *GetOwner() = 0;                                          // slot 12
    virtual uint16_t GetTreeId() = 0;                                      // slot 13
    virtual void *GetTree() = 0;                                           // slot 14
    virtual void GetScopeName(int32_t scope, cIGZString *out) = 0;         // slot 15
    virtual int32_t GetNameCount(int32_t scope) = 0;                       // slot 16
    virtual void GetName(int32_t scope, int16_t index, cIGZString *out) = 0; // slot 17
    virtual void SetName(int32_t scope, int16_t index, cIGZString *text) = 0; // slot 18
    virtual void RemoveName(int32_t scope, int16_t index) = 0;             // slot 19
    virtual bool GetParameterFlag(int16_t index) = 0;                      // slot 20
    virtual void SetParameterFlag(int16_t index, uint8_t value) = 0;       // slot 21
    virtual uint8_t GetUnidentified23() = 0;                               // slot 22 (see mUnidentified23)
    virtual void InitializeParameters() = 0;                               // slot 23
    virtual void ClearUnidentified23() = 0;                                // slot 24 (see mUnidentified23)
    virtual void GetDescription(cIGZString *out) = 0;                      // slot 25
    virtual void SetDescription(const cIGZString *text) = 0;               // slot 26
    virtual uint32_t GetUnidentified24() = 0;                              // slot 27 (see mUnidentified24)
    virtual void SetUnidentified24(uint32_t value) = 0;                    // slot 28 (see mUnidentified24)
    virtual uint32_t GetUnidentified5C() = 0;                              // slot 29 (see mUnidentified5C)
    virtual void SetUnidentified5C(uint32_t value) = 0;                    // slot 30 (see mUnidentified5C)
    virtual void *GetNameTable(int32_t scope) = 0;                         // slot 31
    virtual cIGZPersistResource *AsPersistResource() = 0;                  // slot 32
    virtual ~cITSTreeProperties() noexcept = default;                      // slot 33
};

// Standalone shape (docs/standalone-shape.md): cITSTreeProperties at +0 (cIGZSerializable / cIGZUnknown),
// cIGZPersistResource at +4; deleting destructor frees 0x60 bytes. Game vtables: 0xdc3b90 (34 slots), 0xdc3c1c (12).
class cTSTreeProperties : public cITSTreeProperties, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdc3b90;
    static constexpr uint32_t kPersistVTable = 0xdc3c1c;
    static const void *OwnVTable();
    static const void *OwnPersistVTable();

    static cTSTreeProperties *__cdecl Create(); // 0x41c320: the COM factory: of no tree yet, not counted

    cTSTreeProperties(void *owner, uint16_t tree); // 0x41bcd0: initialize and create both name tables
    ~cTSTreeProperties() noexcept override;        // 0x41be70: release tables, owner, vector and description

    // cIGZUnknown (secondary face QI / AddRef / Release are compiler adjustor thunks)
    bool QueryInterface(uint32_t id, void **out) override; // 0x41c740 (slot 0; AL only)
    uint32_t AddRef() override;                            // slot 1, folded 0x145260
    uint32_t Release() override;                           // 0x41ca70 (slot 2)

    // cIGZSerializable (+0)
    bool Write(ifaces::cIGZOStream *stream) override;      // 0x41d0b0 (slot 3)
    bool Read(ifaces::cIGZIStream *stream) override;       // 0x41c7a0 (slot 4)
    uint32_t GetGZCLSID() override;                        // 0x41c3d0 (slot 5)

    // cITSTreeProperties (+0)
    uint8_t Initialize(void *owner, uint16_t tree) override; // 0x41c620 (slot 6; returns AL=1)
    void CopyFrom(void *other) override;                     // 0x41bfb0 (slot 7)
    bool Equals(void *other) override;                       // 0x41c0e0 (slot 8)
    void LoadFromService() override;                         // 0x41c6f0 (slot 9)
    void SaveToService() override;                           // 0x41cb90 (slot 10)
    uint8_t IsModified() override;                           // slot 11, folded 0x41bfa0
    void *GetOwner() override;                               // slot 12, folded 0x147d00
    uint16_t GetTreeId() override;                           // slot 13, folded 0x41c600
    void *GetTree() override;                                // 0x41c3b0 (slot 14)
    void GetScopeName(int32_t scope, cIGZString *out) override; // 0x41c570 (slot 15)
    int32_t GetNameCount(int32_t scope) override;            // 0x41c0b0 (slot 16)
    void GetName(int32_t scope, int16_t index, cIGZString *out) override; // 0x41c3e0 (slot 17)
    void SetName(int32_t scope, int16_t index, cIGZString *text) override; // 0x41cf20 (slot 18)
    void RemoveName(int32_t scope, int16_t index) override;  // 0x41caa0 (slot 19)
    bool GetParameterFlag(int16_t index) override;           // 0x41c5b0 (slot 20)
    void SetParameterFlag(int16_t index, uint8_t value) override; // 0x41d070 (slot 21)
    uint8_t GetUnidentified23() override;                    // slot 22, folded 0x41c610 (see mUnidentified23)
    void InitializeParameters() override;                    // 0x41cc30 (slot 23)
    void ClearUnidentified23() override;                     // 0x41d0a0 (slot 24; see mUnidentified23)
    void GetDescription(cIGZString *out) override;           // slot 25, folded 0x41c390
    void SetDescription(const cIGZString *text) override;    // 0x41cf00 (slot 26)
    uint32_t GetUnidentified24() override;                   // slot 27, folded 0x15e970 (see mUnidentified24)
    void SetUnidentified24(uint32_t value) override;         // slot 28, folded 0x2109b0 (see mUnidentified24)
    uint32_t GetUnidentified5C() override;                   // slot 29, folded 0x229b60 (see mUnidentified5C)
    void SetUnidentified5C(uint32_t value) override;         // slot 30, folded 0x230ec0 (see mUnidentified5C)
    void *GetNameTable(int32_t scope) override;              // 0x41c5e0 (slot 31)
    cIGZPersistResource *AsPersistResource() override;       // slot 32, folded 0x1c04e0

    // cIGZPersistResource (+4)
    cGZPersistResourceKey GetKey() override;                            // slot 3, folded 0x1ebbd0
    bool SetKey(const cGZPersistResourceKey &key) override;             // slot 4, folded 0x1eec50
    uint32_t GetType() override;                                        // slot 5, folded 0x46390
    uint32_t GetGroup() override;                                       // slot 6, folded 0x145770
    uint32_t GetInstance() override;                                    // slot 7, folded 0x149cf0
    bool SetType(uint32_t type) override;                               // slot 8, folded 0x1eefc0
    bool SetGroup(uint32_t group) override;                             // slot 9, folded 0x1eeb70
    bool SetInstance(uint32_t instance) override;                       // slot 10, folded 0x1eec40
    uint32_t GetRefCount() override;                                    // slot 11, folded 0x147a30

    // +0x00 / +0x04: compiler-emitted vtable pointers.
    uint32_t mRefCount; // +0x08
    cGZPersistResourceKey mKey; // +0x0c..0x1b: resource key exposed through cIGZPersistResource
    void *mOwner; // +0x1c
    uint16_t mTreeId; // +0x20
    uint8_t mModified; // +0x22
    // UNKNOWN: +0x23 is zero-initialized by our ctor to avoid indeterminate-read UB (original 0x41bcd0 leaves it
    // untouched), cleared by LoadFromService/SetName/RemoveName/ClearUnidentified23 (0x41d0a0), set to 1 by
    // InitializeParameters (0x41cc30), compared in Equals (0x41c0e0), copied in CopyFrom (0x41bfb0), and serialized
    // as a bool dword from version 1 (0x41c7a0/0x41d0b0).
    uint8_t mUnidentified23; // +0x23
    // UNKNOWN: +0x24 is zeroed in Initialize (0x41c620), compared in Equals (0x41c0e0), copied in CopyFrom (0x41bfb0),
    // accessed via slots 27/28 (0x15e970/0x2109b0), and serialized from version 4 (0x41c7a0/0x41d0b0).
    uint32_t mUnidentified24; // +0x24
    void *mLocalNames; // +0x28
    void *mParameterNames; // +0x2c
    cRZString mDescription; // +0x30
    TreeParameterFlags mParameterFlags; // +0x50: helper 0x41d2b0 is library insert(count, value)
    // UNKNOWN: +0x5c defaults to 5 in Initialize (0x41c620), copied in CopyFrom (0x41bfb0), ignored by Equals
    // (0x41c0e0), accessed via slots 29/30 (0x229b60/0x230ec0), and serialized from version 3 (0x41c7a0/0x41d0b0).
    uint32_t mUnidentified5C; // +0x5c
};
static_assert(sizeof(cTSTreeProperties) == 0x60);
static_assert(offsetof(cTSTreeProperties, mRefCount) == 0x08);
static_assert(offsetof(cTSTreeProperties, mKey) == 0x0c);
static_assert(offsetof(cTSTreeProperties, mOwner) == 0x1c);
static_assert(offsetof(cTSTreeProperties, mTreeId) == 0x20);
static_assert(offsetof(cTSTreeProperties, mModified) == 0x22);
static_assert(offsetof(cTSTreeProperties, mUnidentified23) == 0x23);
static_assert(offsetof(cTSTreeProperties, mUnidentified24) == 0x24);
static_assert(offsetof(cTSTreeProperties, mLocalNames) == 0x28);
static_assert(offsetof(cTSTreeProperties, mParameterNames) == 0x2c);
static_assert(offsetof(cTSTreeProperties, mDescription) == 0x30);
static_assert(offsetof(cTSTreeProperties, mParameterFlags) == 0x50);
static_assert(offsetof(cTSTreeProperties, mUnidentified5C) == 0x5c);

// RVA hook adapters (src/hook/tables/cTSTreeProperties.cpp): qualified calls so hooks never loop through the vtable.
struct cTSTreePropertiesAdapters {
    using Self = cTSTreeProperties;
    static Self *__fastcall Construct(Self *self, void *, void *owner, uint16_t tree);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint8_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t id, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static uint8_t __fastcall Initialize(Self *self, void *, void *owner, uint16_t tree);
    static void __fastcall CopyFrom(Self *self, void *, void *other);
    static bool __fastcall Equals(Self *self, void *, void *other);
    static void __fastcall LoadFromService(Self *self, void *);
    static void __fastcall SaveToService(Self *self, void *);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static void __fastcall InitializeParameters(Self *self, void *);
    static void *__fastcall GetTree(Self *self, void *);
    static void __fastcall GetScopeName(Self *self, void *, int32_t scope, cIGZString *out);
    static int32_t __fastcall GetNameCount(Self *self, void *, int32_t scope);
    static void __fastcall GetName(Self *self, void *, int32_t scope, int16_t index, cIGZString *out);
    static void __fastcall SetName(Self *self, void *, int32_t scope, int16_t index, cIGZString *text);
    static void __fastcall RemoveName(Self *self, void *, int32_t scope, int16_t index);
    static bool __fastcall GetParameterFlag(Self *self, void *, int16_t index);
    static void __fastcall SetParameterFlag(Self *self, void *, int16_t index, uint8_t value);
    static void __fastcall ClearUnidentified23(Self *self, void *);
    static void __fastcall SetDescription(Self *self, void *, const cIGZString *text);
    static void *__fastcall GetNameTable(Self *self, void *, int32_t scope);
};

extern "C" void *const ts2_cTSTreeProperties_vftable[];
extern "C" void *const ts2_cTSTreeProperties_persist_vftable[];
inline const void *cTSTreeProperties::OwnVTable() { return ts2_cTSTreeProperties_vftable; }
inline const void *cTSTreeProperties::OwnPersistVTable() { return ts2_cTSTreeProperties_persist_vftable; }
