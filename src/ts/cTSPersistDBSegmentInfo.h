#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cITSPersistDBSegmentInfo (interface id 0x51509de7, game vtable 0xda6020 in cTSPersistDBSegmentInfo, 22 slots): what
// to open as a database segment. A folder and a file name, the kind of segment (1 a package, 2 a ".files" folder, 3 a
// plain folder, 0 decide from the folder), a 16-bit group and a flag word (1: add the extension, 2: set the group;
// cTSPersistSystem::OpenSegmentByInfo, docs/subsystems/persistence.md). The interface has no destructor slot: deletion
// goes through the implementer's cIGZUnknown.
class cITSPersistDBSegmentInfo : public cIGZUnknown {
public:
    virtual uint32_t GetSegmentParam() = 0;                       // slot 3: handed to the opened segment (its slot 7)
    virtual cRZString *GetFolder() = 0;                           // slot 4
    virtual cRZString *GetName() = 0;                             // slot 5
    virtual uint32_t GetType() = 0;                               // slot 6
    virtual uint16_t GetGroup() = 0;                              // slot 7
    virtual uint32_t GetFlags() = 0;                              // slot 8
    virtual bool TestFlags(uint32_t mask) = 0;                    // slot 9: every bit of mask set
    virtual void SetFromFilePath(const cIGZString &path) = 0;     // slot 10
    // slot 11: SetInfo with strings made from the texts.
    virtual void SetFromText(uint32_t param, const char *folder, const char *name, uint32_t type, bool addExtension) = 0;
    virtual void SetInfo(uint32_t param, const cIGZString &folder, const cIGZString &name, uint32_t type,
                         bool addExtension) = 0;                  // slot 12
    virtual void SetSegmentParam(uint32_t param) = 0;             // slot 13
    virtual uint32_t SetPath(const char *folder, bool flag) = 0;  // slot 14
    virtual uint32_t SetPathFromString(const cIGZString &folder, bool flag) = 0; // slot 15: SetPath with its text
    virtual void SetFolderAndName(const cIGZString &fullPath, uint32_t arg) = 0; // slot 16
    virtual void SetName(const char *name) = 0;                   // slot 17
    virtual void AssignName(const cIGZString &name) = 0;          // slot 18
    virtual void SetType(uint32_t type) = 0;                      // slot 19
    virtual void SetGroup(uint16_t group) = 0;                    // slot 20
    virtual void ChangeFlags(uint32_t mask, bool set) = 0;        // slot 21: |= mask or &= ~mask
};

// cTSPersistDBSegmentInfo: the one implementer (COM class 0x51509ded, created by 0x1df210). Game vtables 0xda6020 (+0)
// and 0xda607c (the cRZUnknown at +4; its cIGZUnknown slots are the compiler's adjustor thunks, its slot 3 the
// destructor thunk 0x1da04b). 0x5c bytes. RVAs are 1.18.0.187.
class cTSPersistDBSegmentInfo : public cITSPersistDBSegmentInfo, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xda6020;
    static constexpr uint32_t kUnknownVTable = 0xda607c;
    static const void *OwnVTable();        // ours, +0
    static const void *OwnUnknownVTable(); // ours, +4
    static constexpr uint32_t kSize = 0x5c;
    static constexpr uint32_t kGZIID_cITSPersistDBSegmentInfo = 0x51509de7;

    cTSPersistDBSegmentInfo();
    ~cTSPersistDBSegmentInfo() override; // deleting 0x1da210, reached through the +4 thunk 0x1da04b
    cTSPersistDBSegmentInfo(const cTSPersistDBSegmentInfo &) = delete;
    cTSPersistDBSegmentInfo &operator=(const cTSPersistDBSegmentInfo &) = delete;

    // The class factory (__cdecl, no arguments; the constructor is inlined into it).
    static cTSPersistDBSegmentInfo *Create(); // 0x1df210

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppvObj) override; // 0x1e2e10; +4 thunk 0x1e2e48
    uint32_t AddRef() override;                                 // folded 0x1dab20 (+4: 0x1dab28)
    uint32_t Release() override;                                // folded 0x1e3970 (+4: 0x1e3978)

    // cITSPersistDBSegmentInfo
    uint32_t GetSegmentParam() override;                        // folded 0x145770
    cRZString *GetFolder() override;                            // folded 0x147780
    cRZString *GetName() override;                              // folded 0x1c6e40
    uint32_t GetType() override;                                // folded 0x1e0950
    uint16_t GetGroup() override;                               // 0x1e0540
    uint32_t GetFlags() override;                               // folded 0x1dff70
    bool TestFlags(uint32_t mask) override;                     // 0x1dcc40
    void SetFromFilePath(const cIGZString &path) override;      // 0x1e0a60
    void SetFromText(uint32_t param, const char *folder, const char *name, uint32_t type,
                     bool addExtension) override;               // 0x1e0c20
    void SetInfo(uint32_t param, const cIGZString &folder, const cIGZString &name, uint32_t type,
                 bool addExtension) override;                   // 0x1e0bd0
    void SetSegmentParam(uint32_t param) override;              // folded 0x149c60
    uint32_t SetPath(const char *folder, bool flag) override;   // 0x1e4f40
    uint32_t SetPathFromString(const cIGZString &folder, bool flag) override; // 0x1e4f20
    void SetFolderAndName(const cIGZString &fullPath, uint32_t arg) override; // 0x1e5090
    void SetName(const char *name) override;                    // 0x1e4dc0
    void AssignName(const cIGZString &name) override;           // 0x1e4db0
    void SetType(uint32_t type) override;                       // folded 0x1e5370
    void SetGroup(uint16_t group) override;                     // 0x1e5250
    void ChangeFlags(uint32_t mask, bool set) override;         // 0x1e4d70

    // Non-virtual helper (0x1e52f0) and its two expansion/base-path classifiers (0xb391b0, 0xb394d0).
    void UpdateGroupFromFolder();                                               // 0x1e52f0
    static int32_t __cdecl FindExpansionPathIndex(const cIGZString &path);      // 0xb391b0
    static bool __cdecl IsBaseOrUserDataPath(const cIGZString &path);           // 0xb394d0

    // (cRZUnknown's reference count at +0x08)
    uint32_t mSegmentParam; // +0x0c: meaning not known; OpenSegmentByInfo hands it to the new segment's slot 7
    cRZString mFolder;      // +0x10
    cRZString mName;        // +0x30
    uint32_t mType;         // +0x50
    uint16_t mGroup;        // +0x54: starts as 0xffff (two bytes of padding follow, never written)
    uint32_t mFlags;        // +0x58: starts as 1 (add the extension)
};

static_assert(sizeof(cTSPersistDBSegmentInfo) == 0x5c, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mRefCount) == 8, "cTSPersistDBSegmentInfo layout: cRZUnknown at +4");
static_assert(offsetof(cTSPersistDBSegmentInfo, mSegmentParam) == 0xc, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mFolder) == 0x10, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mName) == 0x30, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mType) == 0x50, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mGroup) == 0x54, "cTSPersistDBSegmentInfo layout");
static_assert(offsetof(cTSPersistDBSegmentInfo, mFlags) == 0x58, "cTSPersistDBSegmentInfo layout");

// The game's RVAs (src/hook/tables/cTSPersistDBSegmentInfo.cpp): `this` in ecx (the primary, or the cRZUnknown face for
// the +4 thunks), each running the member qualified, never through the object's vtable.
struct cTSPersistDBSegmentInfoAdapters {
    static cTSPersistDBSegmentInfo *__fastcall DeletingDestructor(cTSPersistDBSegmentInfo *self, void *, uint32_t flags);
    static void *__fastcall DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags);
    static bool __fastcall QueryInterface(cTSPersistDBSegmentInfo *self, void *, uint32_t riid, void **ppvObj);
    static bool __fastcall QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppvObj);
    static uint16_t __fastcall GetGroup(cTSPersistDBSegmentInfo *self);
    static bool __fastcall TestFlags(cTSPersistDBSegmentInfo *self, void *, uint32_t mask);
    static void __fastcall SetFromFilePath(cTSPersistDBSegmentInfo *self, void *, const cIGZString &path);
    static void __fastcall SetFromText(cTSPersistDBSegmentInfo *self, void *, uint32_t param, const char *folder,
                                       const char *name, uint32_t type, bool addExtension);
    static void __fastcall SetInfo(cTSPersistDBSegmentInfo *self, void *, uint32_t param, const cIGZString &folder,
                                   const cIGZString &name, uint32_t type, bool addExtension);
    static uint32_t __fastcall SetPath(cTSPersistDBSegmentInfo *self, void *, const char *folder, bool flag);
    static uint32_t __fastcall SetPathFromString(cTSPersistDBSegmentInfo *self, void *, const cIGZString &folder, bool flag);
    static void __fastcall SetFolderAndName(cTSPersistDBSegmentInfo *self, void *, const cIGZString &fullPath, uint32_t arg);
    static void __fastcall SetName(cTSPersistDBSegmentInfo *self, void *, const char *name);
    static void __fastcall AssignName(cTSPersistDBSegmentInfo *self, void *, const cIGZString &name);
    static void __fastcall SetGroup(cTSPersistDBSegmentInfo *self, void *, uint16_t group);
    static void __fastcall ChangeFlags(cTSPersistDBSegmentInfo *self, void *, uint32_t mask, bool set);
    static void __fastcall UpdateGroupFromFolder(cTSPersistDBSegmentInfo *self);
};

// Our vtables' addresses as link-time constants (cTSPersistDBSegmentInfo.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSPersistDBSegmentInfo_vftable, ts2_cTSPersistDBSegmentInfo_unknown_vftable;
inline const void *cTSPersistDBSegmentInfo::OwnVTable() { return &ts2_cTSPersistDBSegmentInfo_vftable; }
inline const void *cTSPersistDBSegmentInfo::OwnUnknownVTable() { return &ts2_cTSPersistDBSegmentInfo_unknown_vftable; }
