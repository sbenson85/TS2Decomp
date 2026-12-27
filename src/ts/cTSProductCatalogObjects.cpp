#include "ts/cTSProductCatalogObjects.h"

#include "gz/cIGZString.h"
#include "rz/StringKeyParser.h"
#include "ts/cTSObjectSelector.h"

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cITSProductRoofPattern_Constructor=??0cITSProductRoofPattern@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductUserToolProxy_Constructor=??0cITSProductUserToolProxy@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductObject_Constructor=??0cITSProductObject@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductNeighborhoodObject_Constructor=??0cITSProductNeighborhoodObject@nTSCatalogProducts@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofPattern_Constructor=??0cTSProductRoofPattern@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductRoofPattern_Destructor=??1cTSProductRoofPattern@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductUserToolProxy_Constructor=??0cTSProductUserToolProxy@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductUserToolProxy_Destructor=??1cTSProductUserToolProxy@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductObject_Constructor=??0cTSProductObject@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductObject_Destructor=??1cTSProductObject@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductNeighborhoodObject_Constructor=??0cTSProductNeighborhoodObject@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductNeighborhoodObject_Destructor=??1cTSProductNeighborhoodObject@@UAE@XZ")

namespace {

// Word fields of an object definition.
constexpr uint32_t kPriceField = 0x12;
constexpr uint32_t kScoreScaleField = 0x2d;

void SetLowerCase(cRZString &name, const char *text)
{
    name.FromChar(text);
    rzstring::LowerCase(name);
}

int16_t SignedWordField(ifaces::cITSObjectDefinition *definition, uint32_t field)
{
    return static_cast<int16_t>(definition->GetWordField(field));
}

} // namespace

// ---- the interfaces ----

cITSProductRoofPattern::cITSProductRoofPattern() {}     // 0xc1652a
cITSProductUserToolProxy::cITSProductUserToolProxy() {} // 0xc24c47
cITSProductObject::cITSProductObject() {}               // 0xc15249
nTSCatalogProducts::cITSProductNeighborhoodObject::cITSProductNeighborhoodObject() {} // 0xc16b51

// ---- cTSProductRoofPattern ----

cTSProductRoofPattern::cTSProductRoofPattern() {}  // 0xc1655f
cTSProductRoofPattern::~cTSProductRoofPattern() {} // 0xc1669d

bool cTSProductRoofPattern::QueryInterface(uint32_t iid, void **out) // 0xc168b7
{
    if (!out) return false;
    if (iid != cITSProductRoofPattern::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<cITSProductRoofPattern *>(this);
    AddRef();
    return true;
}

// Unlike the other products' ids, which also make the key text decimal, this one leaves SetGuid's hexadecimal digits there.
void cTSProductRoofPattern::SetRoofPatternId(uint32_t id) { SetGuid(id); } // 0xc16ad6

void cTSProductRoofPattern::SetTopTexture(const char *name) { SetLowerCase(mTopTexture, name); }
void cTSProductRoofPattern::SetTopBumpTexture(const char *name) { SetLowerCase(mTopBumpTexture, name); }
void cTSProductRoofPattern::SetMayUseBump(bool mayUseBump) { mMayUseBump = mayUseBump; }
void cTSProductRoofPattern::SetUnderTexture(const char *name) { SetLowerCase(mUnderTexture, name); }
void cTSProductRoofPattern::SetEdgesTexture(const char *name) { SetLowerCase(mEdgesTexture, name); }
void cTSProductRoofPattern::SetTrimTexture(const char *name) { SetLowerCase(mTrimTexture, name); }

uint32_t cTSProductRoofPattern::GetRoofPatternId() { return GetGuid(); } // 0xc16b1e
const char *cTSProductRoofPattern::GetTopTexture() { return mTopTexture.ToChar(); }
const char *cTSProductRoofPattern::GetTopBumpTexture() { return mTopBumpTexture.ToChar(); }
bool cTSProductRoofPattern::MayUseBump() { return mMayUseBump; }
const char *cTSProductRoofPattern::GetUnderTexture() { return mUnderTexture.ToChar(); }
const char *cTSProductRoofPattern::GetEdgesTexture() { return mEdgesTexture.ToChar(); }
const char *cTSProductRoofPattern::GetTrimTexture() { return mTrimTexture.ToChar(); }

// ---- cTSProductUserToolProxy ----

cTSProductUserToolProxy::cTSProductUserToolProxy() {}  // 0xc24c6e
cTSProductUserToolProxy::~cTSProductUserToolProxy() {} // 0xc24d3b

bool cTSProductUserToolProxy::QueryInterface(uint32_t iid, void **out) // 0xc24dcb
{
    if (!out) return false;
    if (iid != cITSProductUserToolProxy::kIid) return cTSProduct::QueryInterface(iid, out);
    *out = static_cast<cITSProductUserToolProxy *>(this);
    AddRef();
    return true;
}

void cTSProductUserToolProxy::SetUserToolClassId(uint32_t classId) // 0xc24e43
{
    mUserToolClassId = classId;
    cRZString digits;
    digits.Sprintf("%x", classId);
    SetKeyText(digits.ToChar());
}

uint32_t cTSProductUserToolProxy::GetUserToolClassId() { return mUserToolClassId; }

// ---- cTSProductObject ----

cTSProductObject::cTSProductObject() {}           // 0xc15270
cTSProductObject::~cTSProductObject() noexcept {} // 0xc15355

bool cTSProductObject::QueryInterface(uint32_t iid, void **out) // 0xc154e2
{
    if (!out) return false;
    if (iid != cITSProductObject::kIid) return cTSProduct::QueryInterface(iid, out);
    *out = static_cast<cITSProductObject *>(this);
    AddRef();
    return true;
}

void cTSProductObject::SetCatalogText(const char *, const char *, uint32_t) {}
void cTSProductObject::SetSubsort(const char *) {}

void cTSProductObject::SetSelector(cITSObjectSelector *selector) // 0xc155d8
{
    mSelector.Assign(selector);

    cRZAutoRefCount<cIGZString> name, description;
    mSelector->GetCatalogName(name.AsOut());
    mSelector->GetCatalogText(description.AsOut());
    ifaces::cITSObjectDefinition *const definition = mSelector->GetDefinition();
    const int32_t price = SignedWordField(definition, kPriceField);
    const char *const descriptionText = description->ToChar();
    // The base class's own: this class's does nothing.
    cTSProduct::SetCatalogText(name->ToChar(), descriptionText, static_cast<uint32_t>(price));

    SetKeyText(mSelector->GetNameText());
    cTSProduct::SetScoreScale(SignedWordField(definition, kScoreScaleField));

    uint32_t table = 0;
    const int32_t entry = selector->GetPlacementKind(&table);
    SetBuildTipFromTable(table, static_cast<uint32_t>(entry));
    AppendBuildTipsToDescriptions();
}

cITSObjectSelector *cTSProductObject::GetSelector() { return mSelector.Get(); }

// ---- cTSProductNeighborhoodObject ----

cTSProductNeighborhoodObject::cTSProductNeighborhoodObject() {}  // 0xc16b86
cTSProductNeighborhoodObject::~cTSProductNeighborhoodObject() {} // 0xc16cbb

bool cTSProductNeighborhoodObject::QueryInterface(uint32_t iid, void **out) // 0xc16e79
{
    if (!out) return false;
    if (iid != nTSCatalogProducts::cITSProductNeighborhoodObject::kIid) return cTSProduct32BitGUID::QueryInterface(iid, out);
    *out = static_cast<nTSCatalogProducts::cITSProductNeighborhoodObject *>(this);
    AddRef();
    return true;
}

void cTSProductNeighborhoodObject::SetKind(NeighborhoodObjectKind kind) { mKind = kind; }
void cTSProductNeighborhoodObject::SetModelName(const cIGZString &name) { mModelName.Copy(name); } // 0xc16f88
void cTSProductNeighborhoodObject::SetAllowedInLot(bool allowed) { mAllowedInLot = allowed; }
void cTSProductNeighborhoodObject::SetRemovedOnLotPlop(bool removed) { mRemovedOnLotPlop = removed; }
void cTSProductNeighborhoodObject::SetAllowedOnRoad(bool allowed) { mAllowedOnRoad = allowed; }
void cTSProductNeighborhoodObject::SetPlacementSurface(NeighborhoodPlacementSurface surface) { mPlacementSurface = surface; }
void cTSProductNeighborhoodObject::SetHeight(float height) { mHeight = height; }

NeighborhoodObjectKind cTSProductNeighborhoodObject::GetKind() { return mKind; }
const cIGZString *cTSProductNeighborhoodObject::GetModelName() { return &mModelName; }
bool cTSProductNeighborhoodObject::IsAllowedInLot() { return mAllowedInLot; }
bool cTSProductNeighborhoodObject::IsRemovedOnLotPlop() { return mRemovedOnLotPlop; }
bool cTSProductNeighborhoodObject::IsAllowedOnRoad() { return mAllowedOnRoad; }
NeighborhoodPlacementSurface cTSProductNeighborhoodObject::GetPlacementSurface() { return mPlacementSurface; }
float cTSProductNeighborhoodObject::GetHeight() { return mHeight; }
