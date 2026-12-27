#include "ts/cTSProductPartition.h"

#include "rz/StringKeyParser.h"

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cITSProductPartition_Constructor=??0cITSProductPartition@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductWall_Constructor=??0cITSProductWall@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductFence_Constructor=??0cITSProductFence@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductHalfWall_Constructor=??0cITSProductHalfWall@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductFenceArch_Constructor=??0cITSProductFenceArch@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPartition_Constructor=??0cTSProductPartition@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPartition_Destructor=??1cTSProductPartition@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductWall_Constructor=??0cTSProductWall@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductWall_Destructor=??1cTSProductWall@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductHalfWall_Constructor=??0cTSProductHalfWall@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductHalfWall_Destructor=??1cTSProductHalfWall@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFence_Constructor=??0cTSProductFence@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFence_Destructor=??1cTSProductFence@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceArch_Constructor=??0cTSProductFenceArch@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFenceArch_Destructor=??1cTSProductFenceArch@@UAE@XZ")

namespace {

void SetLowerCase(cRZString &name, const char *text)
{
    name.FromChar(text);
    rzstring::LowerCase(name);
}

} // namespace

// ---- the interfaces ----

cITSProductPartition::cITSProductPartition() {} // 0xc157bf
cITSProductWall::cITSProductWall() {}           // 0xc1707b
cITSProductFence::cITSProductFence() {}         // 0xc1577c
cITSProductHalfWall::cITSProductHalfWall() {}   // 0xc1701c
cITSProductFenceArch::cITSProductFenceArch() {} // 0xc22506

// ---- cTSProductPartition ----

cTSProductPartition::cTSProductPartition() {}  // 0xc1fc65
cTSProductPartition::~cTSProductPartition() {} // 0xc1fdcb

void cTSProductPartition::SetDeleteTools(uint32_t tools) { mDeleteTools = tools; }
uint32_t cTSProductPartition::GetDeleteTools() { return mDeleteTools; }

void cTSProductPartition::CopyTo(cTSProductPartition *target) // 0xc1ff57
{
    cTSProduct32BitGUID::CopyTo(target);
    target->SetPartitionId(GetPartitionId());
    target->SetKind(GetKind());
    target->SetMayChangeSurface(MayChangeSurface());
    target->SetMayAttachObjects(MayAttachObjects());
    target->SetMayCutAway(MayCutAway());
    target->SetRequiresFlatBottom(RequiresFlatBottom());
    target->SetRequiresFlatTop(RequiresFlatTop());
    target->SetSubmersible(IsSubmersible());
    target->SetMayPlaceDiagonally(MayPlaceDiagonally());
    target->SetVerticalSpan(GetVerticalSpan());
    target->SetUnidentifiedBits(GetUnidentifiedBits());
    target->SetUnidentifiedNumber(GetUnidentifiedNumber());
    target->SetBlocksLocomotion(BlocksLocomotion());
    target->SetBlocksPlacement(BlocksPlacement());
    target->SetBearsLoad(BearsLoad());
    target->SetBlocksLight(BlocksLight());
    target->SetHasLightMap(HasLightMap());
    target->SetRendered(IsRendered());
    target->SetVariant(GetVariant());
    target->SetDeleteTools(GetDeleteTools());
    target->SetRequiresSupportUnderneath(RequiresSupportUnderneath());
}

bool cTSProductPartition::QueryInterface(uint32_t iid, void **out) // 0xc202c9
{
    if (!out) return false;
    if (iid != cITSProductPartition::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductPartition *>(this);
    AddRef();
    return true;
}

void cTSProductPartition::SetGuid(uint32_t guid) // 0xc2039f
{
    cTSProduct32BitGUID::SetGuid(guid);
    cRZString digits;
    digits.Sprintf("%x", mPartitionId);
    SetKeyText(digits.ToChar());
}

void cTSProductPartition::SetPartitionId(uint32_t id) // 0xc20462
{
    mPartitionId = id;
    cRZString digits;
    digits.Sprintf("%x", id);
    SetKeyText(digits.ToChar());
}

void cTSProductPartition::SetKind(PartitionKind kind) { mKind = kind; }
void cTSProductPartition::SetMayChangeSurface(bool may) { mMayChangeSurface = may; }
void cTSProductPartition::SetMayAttachObjects(bool may) { mMayAttachObjects = may; }
void cTSProductPartition::SetMayCutAway(bool may) { mMayCutAway = may; }
void cTSProductPartition::SetRequiresFlatBottom(bool required) { mRequiresFlatBottom = required; }
void cTSProductPartition::SetRequiresFlatTop(bool required) { mRequiresFlatTop = required; }
void cTSProductPartition::SetSubmersible(bool submersible) { mSubmersible = submersible; }
void cTSProductPartition::SetMayPlaceDiagonally(bool may) { mMayPlaceDiagonally = may; }
void cTSProductPartition::SetVerticalSpan(VerticalSpan span) { mVerticalSpan = span; }
void cTSProductPartition::SetUnidentifiedBits(uint32_t bits) { mUnidentifiedBits = bits; }
void cTSProductPartition::SetUnidentifiedNumber(uint32_t number) { mUnidentifiedNumber = number; }
void cTSProductPartition::SetBlocksLocomotion(bool blocks) { mBlocksLocomotion = blocks; }
void cTSProductPartition::SetBlocksPlacement(bool blocks) { mBlocksPlacement = blocks; }
void cTSProductPartition::SetBearsLoad(bool bears) { mBearsLoad = bears; }
void cTSProductPartition::SetBlocksLight(bool blocks) { mBlocksLight = blocks; }
void cTSProductPartition::SetHasLightMap(bool has) { mHasLightMap = has; }
void cTSProductPartition::SetRendered(bool rendered) { mRendered = rendered; }
void cTSProductPartition::SetVariant(uint32_t variant) { mVariant = variant; }
void cTSProductPartition::AddDeleteTools(uint32_t tools) { mDeleteTools |= tools; }
void cTSProductPartition::RemoveDeleteTools(uint32_t tools) { mDeleteTools &= ~tools; }
void cTSProductPartition::SetRequiresSupportUnderneath(bool required) { mRequiresSupportUnderneath = required; }

void cTSProductPartition::CreateCopy(uint32_t iid, void **out) // 0xc1feba
{
    const cRZAutoRefCount<cTSProductPartition> copy(new cTSProductPartition);
    CopyTo(copy.Get());
    copy->QueryInterface(iid, out);
}

uint32_t cTSProductPartition::GetPartitionId() { return mPartitionId; }
PartitionKind cTSProductPartition::GetKind() { return mKind; }
bool cTSProductPartition::MayChangeSurface() { return mMayChangeSurface; }
bool cTSProductPartition::MayAttachObjects() { return mMayAttachObjects; }
bool cTSProductPartition::MayCutAway() { return mMayCutAway; }
bool cTSProductPartition::RequiresFlatBottom() { return mRequiresFlatBottom; }
bool cTSProductPartition::RequiresFlatTop() { return mRequiresFlatTop; }
bool cTSProductPartition::IsSubmersible() { return mSubmersible; }
bool cTSProductPartition::MayPlaceDiagonally() { return mMayPlaceDiagonally; }
VerticalSpan cTSProductPartition::GetVerticalSpan() { return mVerticalSpan; }
uint32_t cTSProductPartition::GetUnidentifiedBits() { return mUnidentifiedBits; }
uint32_t cTSProductPartition::GetUnidentifiedNumber() { return mUnidentifiedNumber; }
bool cTSProductPartition::BlocksLocomotion() { return mBlocksLocomotion; }
bool cTSProductPartition::BlocksPlacement() { return mBlocksPlacement; }
bool cTSProductPartition::BearsLoad() { return mBearsLoad; }
bool cTSProductPartition::BlocksLight() { return mBlocksLight; }
bool cTSProductPartition::HasLightMap() { return mHasLightMap; }
bool cTSProductPartition::IsRendered() { return mRendered; }
uint32_t cTSProductPartition::GetVariant() { return mVariant; }
bool cTSProductPartition::HasDeleteTools(uint32_t tools) { return (mDeleteTools & tools) != 0; }
bool cTSProductPartition::RequiresSupportUnderneath() { return mRequiresSupportUnderneath; }

// ---- cTSProductWall ----

cTSProductWall::cTSProductWall() // 0xc204ff
{
    SetKind(PartitionKind::Wall);
    SetVerticalSpan(VerticalSpan::FloorToFloor);
    SetUnidentifiedNumber(4);
}

cTSProductWall::~cTSProductWall() {} // 0xc2067f

void cTSProductWall::CopyTo(cTSProductWall *target) // 0xc2089c
{
    cTSProductPartition::CopyTo(target);
    target->SetDefaultPatternName(GetDefaultPatternName());
    target->SetThickness(GetThickness());
}

bool cTSProductWall::QueryInterface(uint32_t iid, void **out) // 0xc209e3
{
    if (!out) return false;
    if (iid != cITSProductWall::kIid) return cTSProductPartition::QueryInterface(iid, out);
    *out = static_cast<cITSProductWall *>(this);
    AddRef();
    return true;
}

void cTSProductWall::CreateCopy(uint32_t iid, void **out) // 0xc207ff
{
    const cRZAutoRefCount<cTSProductWall> copy(new cTSProductWall);
    CopyTo(copy.Get());
    copy->QueryInterface(iid, out);
}

void cTSProductWall::SetDefaultPatternName(const char *name) { SetLowerCase(mDefaultPatternName, name); } // 0xc20afa
void cTSProductWall::SetThickness(WallThickness thickness) { mThickness = thickness; }
const char *cTSProductWall::GetDefaultPatternName() { return mDefaultPatternName.ToChar(); } // 0xc2090d
WallThickness cTSProductWall::GetThickness() { return mThickness; }

// ---- cTSProductHalfWall ----

cTSProductHalfWall::cTSProductHalfWall() // 0xc170be
{
    SetKind(PartitionKind::HalfWall);
    SetVerticalSpan(VerticalSpan::FixedHeight);
    SetMayAttachObjects(false);
    SetMayCutAway(false);
    SetRequiresFlatTop(false);
    SetSubmersible(false);
    SetUnidentifiedNumber(4);
    SetBearsLoad(false);
    SetBlocksLight(false);
    SetDeleteTools(DeleteTools::kPartition);
    SetDefaultPatternName("blank");
}

cTSProductHalfWall::~cTSProductHalfWall() noexcept {} // 0xc172eb

bool cTSProductHalfWall::QueryInterface(uint32_t iid, void **out) // 0xc175cd
{
    if (!out) return false;
    switch (iid) {
    case cITSProductWall::kIid: *out = static_cast<cITSProductWall *>(this); break;
    case cITSProductHalfWall::kIid: *out = static_cast<cITSProductHalfWall *>(this); break;
    case cITSProductFence::kIid: *out = static_cast<cITSProductFence *>(this); break;
    default: return cTSProductWall::QueryInterface(iid, out);
    }
    AddRef();
    return true;
}

uint32_t cTSProductHalfWall::GetPartitionId() { return mFence->GetPartitionId(); }                              // 0xc178f0
void cTSProductHalfWall::SetRailModelName(const char *name) { mFence->SetRailModelName(name); }                 // 0xc1783c
void cTSProductHalfWall::SetDiagRailModelName(const char *name) { mFence->SetDiagRailModelName(name); }         // 0xc17742
void cTSProductHalfWall::SetPostModelName(const char *name) { mFence->SetPostModelName(name); }                 // 0xc17806
void cTSProductHalfWall::SetPostSpacing(uint32_t tiles) { mFence->SetPostSpacing(tiles); }                      // 0xc17816
void cTSProductHalfWall::SetIgnoredBySunHeight(bool ignored) { mFence->SetIgnoredBySunHeight(ignored); }        // 0xc177e0
void cTSProductHalfWall::SetDividesRooms(bool divides) { mFence->SetDividesRooms(divides); }                    // 0xc1778e
const char *cTSProductHalfWall::GetRailModelName() { return mFence->GetRailModelName(); }                       // 0xc1766c
const char *cTSProductHalfWall::GetDiagRailModelName() { return mFence->GetDiagRailModelName(); }               // 0xc174cd
const char *cTSProductHalfWall::GetPostModelName() { return mFence->GetPostModelName(); }                       // 0xc17597
uint32_t cTSProductHalfWall::GetPostSpacing() { return mFence->GetPostSpacing(); }                              // 0xc175a7
bool cTSProductHalfWall::IsIgnoredBySunHeight() { return mFence->IsIgnoredBySunHeight(); }                      // 0xc17571
bool cTSProductHalfWall::DividesRooms() { return mFence->DividesRooms(); }                                      // 0xc1751f

void cTSProductHalfWall::SetFence(cITSProductFence *fence) { mFence = fence; } // 0xc17752

// ---- cTSProductFence ----

cTSProductFence::cTSProductFence() // 0xc157f4
{
    SetKind(PartitionKind::Fence);
    SetMayChangeSurface(false);
    SetMayAttachObjects(true);
    SetMayCutAway(false);
    SetRequiresFlatBottom(false);
    SetRequiresFlatTop(false);
    SetSubmersible(false);
    SetVerticalSpan(VerticalSpan::FixedHeight);
    SetUnidentifiedBits(0xb);
    SetBlocksPlacement(true);
    SetBearsLoad(false);
    SetBlocksLight(false);
    SetHasLightMap(false);
    SetRendered(true);
    AddDeleteTools(DeleteTools::kPartition);
}

cTSProductFence::~cTSProductFence() {} // 0xc159fd

bool cTSProductFence::QueryInterface(uint32_t iid, void **out) // 0xc15ce3
{
    if (!out) return false;
    if (iid != cITSProductFence::kIid) return cTSProductPartition::QueryInterface(iid, out);
    *out = static_cast<cITSProductFence *>(this);
    AddRef();
    return true;
}

void cTSProductFence::SetRailModelName(const char *name) { SetLowerCase(mRailModelName, name); }         // 0xc15f2f
void cTSProductFence::SetDiagRailModelName(const char *name) { SetLowerCase(mDiagRailModelName, name); } // 0xc15e2d
void cTSProductFence::SetPostModelName(const char *name) { SetLowerCase(mPostModelName, name); }         // 0xc15ef1
void cTSProductFence::SetPostSpacing(uint32_t tiles) { mPostSpacing = tiles; }
void cTSProductFence::SetIgnoredBySunHeight(bool ignored) { mIgnoredBySunHeight = ignored; }
void cTSProductFence::SetDividesRooms(bool divides) { mDividesRooms = divides; }
const char *cTSProductFence::GetRailModelName() { return mRailModelName.ToChar(); }         // 0xc15d45
const char *cTSProductFence::GetDiagRailModelName() { return mDiagRailModelName.ToChar(); } // 0xc15bec
const char *cTSProductFence::GetPostModelName() { return mPostModelName.ToChar(); }         // 0xc15cb7
uint32_t cTSProductFence::GetPostSpacing() { return mPostSpacing; }
bool cTSProductFence::IsIgnoredBySunHeight() { return mIgnoredBySunHeight; }
bool cTSProductFence::DividesRooms() { return mDividesRooms; }

// ---- cTSProductFenceArch ----

cTSProductFenceArch::cTSProductFenceArch() // 0xc22549
{
    SetKind(PartitionKind::FenceArch);
    SetMayChangeSurface(false);
    SetMayAttachObjects(false);
    SetMayCutAway(false);
    SetRequiresFlatBottom(true);
    SetRequiresFlatTop(false);
    SetSubmersible(false);
    SetMayPlaceDiagonally(false);
    SetVerticalSpan(VerticalSpan::FixedHeight);
    SetUnidentifiedBits(5);
    SetUnidentifiedNumber(1);
    SetBlocksLocomotion(false);
    SetBlocksPlacement(false);
    SetBearsLoad(false);
    SetBlocksLight(false);
    SetHasLightMap(false);
    SetRendered(true);
    AddDeleteTools(DeleteTools::kPartition);
}

cTSProductFenceArch::~cTSProductFenceArch() {} // 0xc22767

bool cTSProductFenceArch::QueryInterface(uint32_t iid, void **out) // 0xc22aa2
{
    if (!out) return false;
    if (iid != cITSProductFenceArch::kIid) return cTSProductPartition::QueryInterface(iid, out);
    *out = static_cast<cITSProductFenceArch *>(this);
    AddRef();
    return true;
}

void cTSProductFenceArch::SetCenterModelName(const char *name) { SetLowerCase(mCenterModelName, name); }     // 0xc22b5a
void cTSProductFenceArch::SetEastModelName(const char *name) { SetLowerCase(mEastModelName, name); }         // 0xc22b7f
void cTSProductFenceArch::SetWestModelName(const char *name) { SetLowerCase(mWestModelName, name); }         // 0xc22bc6
void cTSProductFenceArch::SetArchPostModelName(const char *name) { SetLowerCase(mArchPostModelName, name); } // 0xc22ba4
const char *cTSProductFenceArch::GetCenterModelName() { return mCenterModelName.ToChar(); }     // 0xc228b8
const char *cTSProductFenceArch::GetEastModelName() { return mEastModelName.ToChar(); }         // 0xc228cb
const char *cTSProductFenceArch::GetWestModelName() { return mWestModelName.ToChar(); }         // 0xc228ee
const char *cTSProductFenceArch::GetArchPostModelName() { return mArchPostModelName.ToChar(); } // 0xc228de
