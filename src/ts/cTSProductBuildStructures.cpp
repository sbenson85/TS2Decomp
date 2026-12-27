#include "ts/cTSProductBuildStructures.h"

#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cITSObjectSelector.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StringKeyParser.h"

#include <algorithm>

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cITSProductAwning_Constructor=??0cITSProductAwning@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductDeckFoundation_Constructor=??0cITSProductDeckFoundation@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductFireplace_Constructor=??0cITSProductFireplace@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductModularStairs_Constructor=??0cITSProductModularStairs@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductRoof_Constructor=??0cITSProductRoof@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductAwning_Constructor=??0cTSProductAwning@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductAwning_Destructor=??1cTSProductAwning@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductDeckFoundation_Constructor=??0cTSProductDeckFoundation@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductDeckFoundation_Destructor=??1cTSProductDeckFoundation@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFireplace_Constructor=??0cTSProductFireplace@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductFireplace_Destructor=??1cTSProductFireplace@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductModularStairs_Constructor=??0cTSProductModularStairs@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductModularStairs_Destructor=??1cTSProductModularStairs@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoof_Constructor=??0cTSProductRoof@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoof_Destructor=??1cTSProductRoof@@UAE@XZ")

namespace {

void SetLowerCase(cRZString &name, const char *text)
{
    name.FromChar(text);
    rzstring::LowerCase(name);
}

// The id of the object definition with that name: 0 without a name, and when there is no such definition.
uint32_t GuidOfObjectNamed(const cRZString &name)
{
    if (name.Strlen() == 0) return 0;
    cITSGlobals *const globals = TSGlobals();
    if (!globals) return 0;
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    if (!definitions) return 0;
    auto *const definition = static_cast<ifaces::cITSObjectSelector *>(definitions->SelectByName(name.ToChar()));
    return definition ? definition->GetGUID() : 0;
}

} // namespace

// ---- the interfaces ----

cITSProductAwning::cITSProductAwning() {}                 // 0xc2406f
cITSProductDeckFoundation::cITSProductDeckFoundation() {} // 0xc22e64
cITSProductFireplace::cITSProductFireplace() {}           // 0xc23bce
cITSProductModularStairs::cITSProductModularStairs() {}   // 0xc23766
cITSProductRoof::cITSProductRoof() {}                     // 0xc24705

// ---- cTSProductAwning ----

cTSProductAwning::cTSProductAwning() {}  // 0xc240a4
cTSProductAwning::~cTSProductAwning() {} // 0xc241da

bool cTSProductAwning::QueryInterface(uint32_t iid, void **out) // 0xc2447c
{
    if (!out) return false;
    if (iid != cITSProductAwning::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductAwning *>(this);
    AddRef();
    return true;
}

void cTSProductAwning::SetAwningId(uint32_t id) { mAwningId = id; }
void cTSProductAwning::SetQCrossModelName(const char *name) { ModelName(AwningPiece::QCross).FromChar(name); }
void cTSProductAwning::SetQExtModelName(const char *name) { ModelName(AwningPiece::QExt).FromChar(name); }
void cTSProductAwning::SetQTModelName(const char *name) { ModelName(AwningPiece::QT).FromChar(name); }
void cTSProductAwning::SetQCapModelName(const char *name) { ModelName(AwningPiece::QCap).FromChar(name); }
void cTSProductAwning::SetHCrossModelName(const char *name) { ModelName(AwningPiece::HCross).FromChar(name); }
void cTSProductAwning::SetHExtModelName(const char *name) { ModelName(AwningPiece::HExt).FromChar(name); }
void cTSProductAwning::SetHTModelName(const char *name) { ModelName(AwningPiece::HT).FromChar(name); }
void cTSProductAwning::SetHCapModelName(const char *name) { ModelName(AwningPiece::HCap).FromChar(name); }
void cTSProductAwning::SetHCapPoleModelName(const char *name) { ModelName(AwningPiece::HCapPole).FromChar(name); }
void cTSProductAwning::SetHCornerModelName(const char *name) { ModelName(AwningPiece::HCorner).FromChar(name); }
void cTSProductAwning::SetTileModelName(const char *name) { ModelName(AwningPiece::Tile).FromChar(name); }
void cTSProductAwning::SetPoleModelName(const char *name) { ModelName(AwningPiece::Pole).FromChar(name); }
uint32_t cTSProductAwning::GetAwningId() { return mAwningId; }
const char *cTSProductAwning::GetQCrossModelName() { return ModelName(AwningPiece::QCross).ToChar(); }
const char *cTSProductAwning::GetQExtModelName() { return ModelName(AwningPiece::QExt).ToChar(); }
const char *cTSProductAwning::GetQTModelName() { return ModelName(AwningPiece::QT).ToChar(); }
const char *cTSProductAwning::GetQCapModelName() { return ModelName(AwningPiece::QCap).ToChar(); }
const char *cTSProductAwning::GetHCrossModelName() { return ModelName(AwningPiece::HCross).ToChar(); }
const char *cTSProductAwning::GetHExtModelName() { return ModelName(AwningPiece::HExt).ToChar(); }
const char *cTSProductAwning::GetHTModelName() { return ModelName(AwningPiece::HT).ToChar(); }
const char *cTSProductAwning::GetHCapModelName() { return ModelName(AwningPiece::HCap).ToChar(); }
const char *cTSProductAwning::GetHCapPoleModelName() { return ModelName(AwningPiece::HCapPole).ToChar(); }
const char *cTSProductAwning::GetHCornerModelName() { return ModelName(AwningPiece::HCorner).ToChar(); }
const char *cTSProductAwning::GetTileModelName() { return ModelName(AwningPiece::Tile).ToChar(); }

const char *cTSProductAwning::GetModelName(AwningPiece piece) // 0xc242e5
{
    const cRZString &name = ModelName(piece);
    return name.Strlen() ? name.ToChar() : nullptr;
}

const char *cTSProductAwning::GetPoleModelName() { return ModelName(AwningPiece::Pole).ToChar(); }

// ---- cTSProductDeckFoundation ----

cTSProductDeckFoundation::cTSProductDeckFoundation() {}  // 0xc22e99
cTSProductDeckFoundation::~cTSProductDeckFoundation() {} // 0xc22fee

void cTSProductDeckFoundation::CopyTo(cTSProductDeckFoundation *target) // 0xc231e6
{
    cTSProduct32BitGUID::CopyTo(target);
    target->SetKind(GetKind());
    target->SetDeckFoundationId(GetDeckFoundationId());
    target->SetWallStyleId(GetWallStyleId());
    target->SetFloorPatternName(GetFloorPatternName());
    target->SetSupportObjectName(GetSupportObjectName());
    target->SetSupportObjectGuid(GetSupportObjectGuid());
    target->SetUpperSupportObjectName(GetUpperSupportObjectName());
    target->SetUpperSupportObjectGuid(GetUpperSupportObjectGuid());
    target->SetSupportSpacing(GetSupportSpacing());
    target->SetSupportLayout(GetSupportLayout());
    target->SetVariant(GetVariant());
}

bool cTSProductDeckFoundation::QueryInterface(uint32_t iid, void **out) // 0xc23441
{
    if (!out) return false;
    if (iid != cITSProductDeckFoundation::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductDeckFoundation *>(this);
    AddRef();
    return true;
}

void cTSProductDeckFoundation::SetGuid(uint32_t guid) // 0xc23523
{
    cTSProduct32BitGUID::SetGuid(guid);
    cRZString digits;
    digits.Sprintf("%x", mDeckFoundationId);
    SetKeyText(digits.ToChar());
}

void cTSProductDeckFoundation::SetKind(DeckKind kind) { mKind = kind; }

void cTSProductDeckFoundation::SetDeckFoundationId(uint32_t id) // 0xc23603
{
    mDeckFoundationId = id;
    cRZString digits;
    digits.Sprintf("%d", id);
    SetKeyText(digits.ToChar());
}

void cTSProductDeckFoundation::SetWallStyleId(uint32_t id) { mWallStyleId = id; }
void cTSProductDeckFoundation::SetFloorPatternName(const char *name) { SetLowerCase(mFloorPatternName, name); }
void cTSProductDeckFoundation::SetSupportObjectName(const char *name) { SetLowerCase(mSupportObjectName, name); }
void cTSProductDeckFoundation::SetSupportObjectGuid(uint32_t guid) { mSupportObjectGuid = guid; }
void cTSProductDeckFoundation::SetUpperSupportObjectName(const char *name) { SetLowerCase(mUpperSupportObjectName, name); }
void cTSProductDeckFoundation::SetUpperSupportObjectGuid(uint32_t guid) { mUpperSupportObjectGuid = guid; }
void cTSProductDeckFoundation::SetSupportSpacing(int32_t tiles) { mSupportSpacing = tiles; }
void cTSProductDeckFoundation::SetSupportLayout(uint32_t layout) { mSupportLayout = layout; }
void cTSProductDeckFoundation::SetVariant(uint32_t variant) { mVariant = variant; }

void cTSProductDeckFoundation::CreateCopy(uint32_t iid, void **out) // 0xc23149
{
    const cRZAutoRefCount<cTSProductDeckFoundation> copy(new cTSProductDeckFoundation);
    CopyTo(copy.Get());
    copy->QueryInterface(iid, out);
}

DeckKind cTSProductDeckFoundation::GetKind() { return mKind; }
uint32_t cTSProductDeckFoundation::GetDeckFoundationId() { return mDeckFoundationId; }
uint32_t cTSProductDeckFoundation::GetWallStyleId() { return mWallStyleId; }
const char *cTSProductDeckFoundation::GetFloorPatternName() { return mFloorPatternName.ToChar(); }
const char *cTSProductDeckFoundation::GetSupportObjectName() { return mSupportObjectName.ToChar(); }

uint32_t cTSProductDeckFoundation::GetSupportObjectGuid() // 0xc236b0
{
    return mSupportObjectGuid ? mSupportObjectGuid : GuidOfObjectNamed(mSupportObjectName);
}

const char *cTSProductDeckFoundation::GetUpperSupportObjectName() { return mUpperSupportObjectName.ToChar(); }

uint32_t cTSProductDeckFoundation::GetUpperSupportObjectGuid() // 0xc23708
{
    return mUpperSupportObjectGuid ? mUpperSupportObjectGuid : GuidOfObjectNamed(mUpperSupportObjectName);
}

int32_t cTSProductDeckFoundation::GetSupportSpacing() { return mSupportSpacing; }
uint32_t cTSProductDeckFoundation::GetSupportLayout() { return mSupportLayout; }
uint32_t cTSProductDeckFoundation::GetVariant() { return mVariant; }

// ---- cTSProductFireplace ----

cTSProductFireplace::cTSProductFireplace() {}  // 0xc23c03
cTSProductFireplace::~cTSProductFireplace() {} // 0xc23d3b

bool cTSProductFireplace::QueryInterface(uint32_t iid, void **out) // 0xc23ecc
{
    if (!out) return false;
    if (iid != cITSProductFireplace::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductFireplace *>(this);
    AddRef();
    return true;
}

void cTSProductFireplace::SetFireplaceId(uint32_t id) // 0xc23ff1
{
    SetGuid(id);
    cRZString digits;
    digits.Sprintf("%d", id);
    SetKeyText(digits.ToChar());
}

void cTSProductFireplace::SetMantleObjectName(const char *name) { SetLowerCase(mMantleObjectName, name); }
void cTSProductFireplace::SetChimneyHearthObjectName(const char *name) { SetLowerCase(mChimneyHearthObjectName, name); }
void cTSProductFireplace::SetChimneyTopObjectName(const char *name) { SetLowerCase(mChimneyTopObjectName, name); }
void cTSProductFireplace::SetChimneyTopFPObjectName(const char *name) { SetLowerCase(mChimneyTopFPObjectName, name); }
void cTSProductFireplace::SetChimneyFoundationObjectName(const char *name)
{
    SetLowerCase(mChimneyFoundationObjectName, name);
}
uint32_t cTSProductFireplace::GetFireplaceId() { return GetGuid(); } // 0xc14fc6
const char *cTSProductFireplace::GetMantleObjectName() { return mMantleObjectName.ToChar(); }
const char *cTSProductFireplace::GetChimneyHearthObjectName() { return mChimneyHearthObjectName.ToChar(); }
const char *cTSProductFireplace::GetChimneyTopObjectName() { return mChimneyTopObjectName.ToChar(); }
const char *cTSProductFireplace::GetChimneyTopFPObjectName() { return mChimneyTopFPObjectName.ToChar(); }
const char *cTSProductFireplace::GetChimneyFoundationObjectName() { return mChimneyFoundationObjectName.ToChar(); }

// ---- cTSProductModularStairs ----

cTSProductModularStairs::cTSProductModularStairs() {}  // 0xc2379b
cTSProductModularStairs::~cTSProductModularStairs() {} // 0xc238a9

bool cTSProductModularStairs::QueryInterface(uint32_t iid, void **out) // 0xc23a61
{
    if (!out) return false;
    if (iid != cITSProductModularStairs::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductModularStairs *>(this);
    AddRef();
    return true;
}

void cTSProductModularStairs::SetObjectGuid(uint32_t guid, StairPiece piece) // 0xc23b57
{
    const auto index = static_cast<uint32_t>(piece);
    if (index < kStairPieceCount) mObjectGuids[index] = guid;
}

uint32_t cTSProductModularStairs::GetObjectGuid(StairPiece piece) // 0xc23a21
{
    const auto index = static_cast<uint32_t>(piece);
    return index < kStairPieceCount ? mObjectGuids[index] : 0;
}

// ---- cTSProductRoof ----

cTSProductRoof::cTSProductRoof() {}  // 0xc2473a
cTSProductRoof::~cTSProductRoof() {} // 0xc2485b

bool cTSProductRoof::QueryInterface(uint32_t iid, void **out) // 0xc24a14
{
    if (!out) return false;
    if (iid != cITSProductRoof::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductRoof *>(this);
    AddRef();
    return true;
}

void cTSProductRoof::SetRoofId(uint32_t id) // 0xc24b73
{
    SetGuid(id);
    cRZString digits;
    digits.Sprintf("%d", id);
    SetKeyText(digits.ToChar());
}

void cTSProductRoof::SetDefaultRoofPatternName(const char *name) { SetLowerCase(mDefaultRoofPatternName, name); }
void cTSProductRoof::SetRoofFloorPatternName(const char *name) { SetLowerCase(mRoofFloorPatternName, name); }

void cTSProductRoof::SetSlope(float slope) // 0xc24b36
{
    constexpr float kFlattest = 0.0001f;
    constexpr float kSteepest = 3.0f;
    mSlope = std::clamp(slope, kFlattest, kSteepest);
}

uint32_t cTSProductRoof::GetRoofId() { return GetGuid(); } // 0xc24c1a
const char *cTSProductRoof::GetDefaultRoofPatternName() { return mDefaultRoofPatternName.ToChar(); }
const char *cTSProductRoof::GetRoofFloorPatternName() { return mRoofFloorPatternName.ToChar(); }
float cTSProductRoof::GetSlope() { return mSlope; }
