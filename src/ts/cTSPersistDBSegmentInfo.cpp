#include "ts/cTSPersistDBSegmentInfo.h"

#include "app/AppInit.h"
#include "rz/cRZFileName.h"

#include <cstring>
#include <new>

namespace {

// Holds raw storage for cRZFileName::GetDrivePath, which placement-constructs a cRZString into `out`.
struct PlacementRZString {
    union {
        cRZString value;
    };
    PlacementRZString() {}
    ~PlacementRZString() { value.~cRZString(); }
    PlacementRZString(const PlacementRZString &) = delete;
    PlacementRZString &operator=(const PlacementRZString &) = delete;
};

constexpr uint32_t kAppOptionBaseInstallDir = 0x2bcfce83u;
constexpr uint32_t kAppOptionUserDataDir = 0xebcfce8eu;
constexpr uint32_t kAppOptionExpansionDir = 0x4bcfce5eu;
constexpr uint32_t kOptionFlagStandard = 1;
constexpr uint32_t kOptionFlagExpansion = 0;
constexpr uint32_t kOptionIncludeOverrides = 0;
constexpr int32_t kOptionAnyMask = -1;

} // namespace

// Our vtables under plain names (cTSPersistDBSegmentInfo.h).
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentInfo_vftable=??_7cTSPersistDBSegmentInfo@@6BcITSPersistDBSegmentInfo@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSPersistDBSegmentInfo_unknown_vftable=??_7cTSPersistDBSegmentInfo@@6BcRZUnknown@@@")

// The original first stores a temporary vtable (0xda5c64) at +0 before cRZUnknown's constructor runs on +4; both are
// overwritten by the class's own tables.
cTSPersistDBSegmentInfo::cTSPersistDBSegmentInfo() : mSegmentParam(0), mType(0), mGroup(0xffff), mFlags(1)
{
}

// The vtable stores, the two strings, then cRZUnknown's (its vtable store).
cTSPersistDBSegmentInfo::~cTSPersistDBSegmentInfo() = default;

cTSPersistDBSegmentInfo *cTSPersistDBSegmentInfo::Create()
{
    return new cTSPersistDBSegmentInfo;
}

bool cTSPersistDBSegmentInfo::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (!ppvObj) return false;
    if (riid == kGZIID_cITSPersistDBSegmentInfo) {
        *ppvObj = static_cast<cITSPersistDBSegmentInfo *>(this);
        cRZUnknown::AddRef(); // the original calls 0x148fb0 directly, not through the vtable
        return true;
    }
    return cRZUnknown::QueryInterface(riid, ppvObj);
}

uint32_t cTSPersistDBSegmentInfo::AddRef()
{
    return cRZUnknown::AddRef();
}

uint32_t cTSPersistDBSegmentInfo::Release()
{
    return cRZUnknown::Release();
}

uint32_t cTSPersistDBSegmentInfo::GetSegmentParam()
{
    return mSegmentParam;
}

cRZString *cTSPersistDBSegmentInfo::GetFolder()
{
    return &mFolder;
}

cRZString *cTSPersistDBSegmentInfo::GetName()
{
    return &mName;
}

uint32_t cTSPersistDBSegmentInfo::GetType()
{
    return mType;
}

uint16_t cTSPersistDBSegmentInfo::GetGroup()
{
    return mGroup;
}

uint32_t cTSPersistDBSegmentInfo::GetFlags()
{
    return mFlags;
}

bool cTSPersistDBSegmentInfo::TestFlags(uint32_t mask)
{
    return (mFlags & mask) == mask;
}

void cTSPersistDBSegmentInfo::SetFromFilePath(const cIGZString &path)
{
    SetFolderAndName(path, 1);
    UpdateGroupFromFolder();
    const uint32_t length = path.Strlen();
    cRZString pathCopy(path.Data(), length);
    cRZFileName fileName(pathCopy);
    if (fileName.IsAbsoluteFile()) {
        const bool isPackage = fileName.GetExtension()->IsEqual(".package", false);
        SetType(isPackage ? 1u : 0u);
        ChangeFlags(1, isPackage);
    } else if (fileName.IsAbsoluteDirectory()) {
        SetType(2);
    }
}

// The original's eax on return is whatever its last helper left; nothing relies on it.
void cTSPersistDBSegmentInfo::SetFromText(uint32_t param, const char *folder, const char *name, uint32_t type,
                                          bool addExtension)
{
    cRZString folderString(folder);
    cRZString nameString(name);
    SetInfo(param, folderString, nameString, type, addExtension);
}

void cTSPersistDBSegmentInfo::SetInfo(uint32_t param, const cIGZString &folder, const cIGZString &name, uint32_t type,
                                      bool addExtension)
{
    SetSegmentParam(param);
    SetPathFromString(folder, false);
    UpdateGroupFromFolder();
    AssignName(name);
    SetType(type);
    ChangeFlags(1, addExtension);
}

void cTSPersistDBSegmentInfo::SetSegmentParam(uint32_t param)
{
    mSegmentParam = param;
}

uint32_t cTSPersistDBSegmentInfo::SetPath(const char *folder, bool flag)
{
    mFolder.FromChar(folder);
    if (flag) {
        cRZString basePath;
        appinit::GetAppOptionText(kAppOptionBaseInstallDir, &basePath, kOptionFlagStandard, kOptionIncludeOverrides,
                                  kOptionAnyMask);
        cRZFileName::NormaliseSeparators(&basePath, '\\');
        cRZString normalizedFolder(mFolder);
        cRZFileName::NormaliseSeparators(&normalizedFolder, '\\');
        SetSegmentParam(normalizedFolder.StartsWith(basePath, false) ? 1u : 2u);
    }
    return 0; // original always returns 0
}

// Returns SetPath's result.
uint32_t cTSPersistDBSegmentInfo::SetPathFromString(const cIGZString &folder, bool flag)
{
    return SetPath(folder.ToChar(), flag);
}

void cTSPersistDBSegmentInfo::SetFolderAndName(const cIGZString &fullPath, uint32_t arg)
{
    const uint32_t length = fullPath.Strlen();
    cRZString pathCopy(fullPath.Data(), length);
    cRZFileName fileName(pathCopy);
    {
        PlacementRZString drivePath;
        fileName.GetDrivePath(&drivePath.value);
        SetPathFromString(drivePath.value, arg != 0); // non-zero tells SetPath to classify mSegmentParam against base install dir
    }
    AssignName(*fileName.GetName());
}

void cTSPersistDBSegmentInfo::SetName(const char *name)
{
    mName.FromChar(name);
}

void cTSPersistDBSegmentInfo::AssignName(const cIGZString &name)
{
    mName = name;
}

void cTSPersistDBSegmentInfo::SetType(uint32_t type)
{
    mType = type;
}

void cTSPersistDBSegmentInfo::SetGroup(uint16_t group)
{
    mGroup = group;
}

void cTSPersistDBSegmentInfo::ChangeFlags(uint32_t mask, bool set)
{
    if (set)
        mFlags |= mask;
    else
        mFlags &= ~mask;
}

int32_t __cdecl cTSPersistDBSegmentInfo::FindExpansionPathIndex(const cIGZString &path)
{
    cRZString normalized(path);
    cRZFileName::NormaliseSeparators(&normalized, '\\');
    for (int32_t index = 31; index >= 0; --index) {
        cRZString option;
        if (appinit::GetAppOptionText(kAppOptionExpansionDir, &option, kOptionFlagExpansion, kOptionIncludeOverrides,
                                      static_cast<int32_t>(1u << index))) {
            cRZFileName::NormaliseSeparators(&option, '\\');
            if (_strnicmp(normalized.ToChar(), option.ToChar(), option.Strlen()) == 0) return index;
        }
    }
    return -1;
}

bool __cdecl cTSPersistDBSegmentInfo::IsBaseOrUserDataPath(const cIGZString &path)
{
    cRZString normalized(path);
    cRZFileName::NormaliseSeparators(&normalized, '\\');
    // Matches the original: GetAppOptionText's return value is unchecked, so an unset/empty option falls through to StartsWith.
    cRZString option;
    appinit::GetAppOptionText(kAppOptionBaseInstallDir, &option, kOptionFlagStandard, kOptionIncludeOverrides,
                              kOptionAnyMask);
    cRZFileName::NormaliseSeparators(&option, '\\');
    if (normalized.StartsWith(option, false)) return true;
    appinit::GetAppOptionText(kAppOptionUserDataDir, &option, kOptionFlagStandard, kOptionIncludeOverrides,
                              kOptionAnyMask);
    cRZFileName::NormaliseSeparators(&option, '\\');
    return normalized.StartsWith(option, false);
}

void cTSPersistDBSegmentInfo::UpdateGroupFromFolder()
{
    if (mFolder.mString.empty()) {
        SetGroup(0xffff);
        return;
    }
    const int32_t expansionIndex = FindExpansionPathIndex(mFolder);
    if (expansionIndex >= 0) {
        SetGroup(static_cast<uint16_t>(expansionIndex + 1));
        return;
    }
    if (IsBaseOrUserDataPath(mFolder)) {
        SetGroup(0);
        return;
    }
    SetGroup(0xffff);
}

// ---- adapters

cTSPersistDBSegmentInfo *__fastcall cTSPersistDBSegmentInfoAdapters::DeletingDestructor(cTSPersistDBSegmentInfo *self,
                                                                                      void *, uint32_t flags)
{
    self->cTSPersistDBSegmentInfo::~cTSPersistDBSegmentInfo();
    if (flags & 1) ::operator delete(self, cTSPersistDBSegmentInfo::kSize);
    return self;
}

void *__fastcall cTSPersistDBSegmentInfoAdapters::DeletingDestructorThunk(cRZUnknown *face, void *, uint32_t flags)
{
    return DeletingDestructor(static_cast<cTSPersistDBSegmentInfo *>(face), nullptr, flags);
}

bool __fastcall cTSPersistDBSegmentInfoAdapters::QueryInterface(cTSPersistDBSegmentInfo *self, void *, uint32_t riid,
                                                                void **ppvObj)
{
    return self->cTSPersistDBSegmentInfo::QueryInterface(riid, ppvObj);
}

bool __fastcall cTSPersistDBSegmentInfoAdapters::QueryInterfaceThunk(cRZUnknown *face, void *, uint32_t riid, void **ppvObj)
{
    return static_cast<cTSPersistDBSegmentInfo *>(face)->cTSPersistDBSegmentInfo::QueryInterface(riid, ppvObj);
}

uint16_t __fastcall cTSPersistDBSegmentInfoAdapters::GetGroup(cTSPersistDBSegmentInfo *self)
{
    return self->cTSPersistDBSegmentInfo::GetGroup();
}

bool __fastcall cTSPersistDBSegmentInfoAdapters::TestFlags(cTSPersistDBSegmentInfo *self, void *, uint32_t mask)
{
    return self->cTSPersistDBSegmentInfo::TestFlags(mask);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetFromFilePath(cTSPersistDBSegmentInfo *self, void *,
                                                                 const cIGZString &path)
{
    self->cTSPersistDBSegmentInfo::SetFromFilePath(path);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetFromText(cTSPersistDBSegmentInfo *self, void *, uint32_t param,
                                                             const char *folder, const char *name, uint32_t type,
                                                             bool addExtension)
{
    self->cTSPersistDBSegmentInfo::SetFromText(param, folder, name, type, addExtension);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetInfo(cTSPersistDBSegmentInfo *self, void *, uint32_t param,
                                                         const cIGZString &folder, const cIGZString &name,
                                                         uint32_t type, bool addExtension)
{
    self->cTSPersistDBSegmentInfo::SetInfo(param, folder, name, type, addExtension);
}

uint32_t __fastcall cTSPersistDBSegmentInfoAdapters::SetPath(cTSPersistDBSegmentInfo *self, void *, const char *folder,
                                                             bool flag)
{
    return self->cTSPersistDBSegmentInfo::SetPath(folder, flag);
}

uint32_t __fastcall cTSPersistDBSegmentInfoAdapters::SetPathFromString(cTSPersistDBSegmentInfo *self, void *,
                                                                       const cIGZString &folder, bool flag)
{
    return self->cTSPersistDBSegmentInfo::SetPathFromString(folder, flag);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetFolderAndName(cTSPersistDBSegmentInfo *self, void *,
                                                                  const cIGZString &fullPath, uint32_t arg)
{
    self->cTSPersistDBSegmentInfo::SetFolderAndName(fullPath, arg);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetName(cTSPersistDBSegmentInfo *self, void *, const char *name)
{
    self->cTSPersistDBSegmentInfo::SetName(name);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::AssignName(cTSPersistDBSegmentInfo *self, void *, const cIGZString &name)
{
    self->cTSPersistDBSegmentInfo::AssignName(name);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::SetGroup(cTSPersistDBSegmentInfo *self, void *, uint16_t group)
{
    self->cTSPersistDBSegmentInfo::SetGroup(group);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::ChangeFlags(cTSPersistDBSegmentInfo *self, void *, uint32_t mask, bool set)
{
    self->cTSPersistDBSegmentInfo::ChangeFlags(mask, set);
}

void __fastcall cTSPersistDBSegmentInfoAdapters::UpdateGroupFromFolder(cTSPersistDBSegmentInfo *self)
{
    self->cTSPersistDBSegmentInfo::UpdateGroupFromFolder();
}
