#include "ts/cTSProductPatternTerrain.h"

#include "rz/StringKeyParser.h"

// The compiler's constructors and destructors for the hook table and the tests.
#pragma comment(linker, "/alternatename:_AN_cITSProductStringID_Constructor=??0cITSProductStringID@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductPattern_Constructor=??0cITSProductPattern@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductTerrainPaint_Constructor=??0cITSProductTerrainPaint@nTSCatalogProducts@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cITSProductTerrainSculptBrush_Constructor=??0cITSProductTerrainSculptBrush@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductStringID_Constructor=??0cTSProductStringID@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductStringID_Destructor=??1cTSProductStringID@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPattern_Constructor=??0cTSProductPattern@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductPattern_Destructor=??1cTSProductPattern@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainPaint_Constructor=??0cTSProductTerrainPaint@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainPaint_Destructor=??1cTSProductTerrainPaint@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainSculptBrush_Constructor=??0cTSProductTerrainSculptBrush@@QAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSProductTerrainSculptBrush_Destructor=??1cTSProductTerrainSculptBrush@@UAE@XZ")

namespace {

void SetLowerCase(cRZString &name, const char *text)
{
    name.FromChar(text);
    rzstring::LowerCase(name);
}

} // namespace

// ---- the interfaces ----

cITSProductStringID::cITSProductStringID() {}                             // 0xc14c37
cITSProductPattern::cITSProductPattern() {}                               // 0xc14c02
nTSCatalogProducts::cITSProductTerrainPaint::cITSProductTerrainPaint() {} // 0xc16048
cITSProductTerrainSculptBrush::cITSProductTerrainSculptBrush() {}         // 0xc20ca0

// ---- cTSProductStringID ----

cTSProductStringID::cTSProductStringID() {}  // 0xc1f3e4
cTSProductStringID::~cTSProductStringID() {} // 0xc1f4ce

void cTSProductStringID::CopyTo(cTSProductStringID *target) // 0xc1f5de
{
    cTSProduct::CopyTo(target);
    target->SetStringId(GetStringId());
    if (HasDefaultStringId()) target->SetDefaultStringId(GetDefaultStringId());
}

bool cTSProductStringID::QueryInterface(uint32_t iid, void **out) // 0xc1f6dd
{
    if (!out) return false;
    if (iid != cITSProductStringID::kIid) return cTSProduct::QueryInterface(iid, out);
    *out = static_cast<cITSProductStringID *>(this);
    AddRef();
    return true;
}

void cTSProductStringID::SetStringId(const char *id) // 0xc1f7a7
{
    SetLowerCase(mStringId, id);
    SetKeyText(id);
}

void cTSProductStringID::SetDefaultStringId(const char *id) // 0xc1f801
{
    SetLowerCase(mDefaultStringId, id);
    mHasDefaultStringId = true;
}

const char *cTSProductStringID::GetStringId() { return mStringId.ToChar(); }
const char *cTSProductStringID::GetDefaultStringId() { return mDefaultStringId.ToChar(); }
bool cTSProductStringID::HasDefaultStringId() { return mHasDefaultStringId; }

// ---- cTSProductPattern ----

cIGZUnknown *__cdecl cTSProductPattern::Create() { return new cTSProductPattern; }

cTSProductPattern::cTSProductPattern() {}  // 0xc14c5e
cTSProductPattern::~cTSProductPattern() {} // 0xc14d90

bool cTSProductPattern::QueryInterface(uint32_t iid, void **out) // 0xc1500c
{
    if (!out) return false;
    if (iid != cITSProductPattern::kIid) return cTSProductStringID::QueryInterface(iid, out);
    *out = static_cast<cITSProductPattern *>(this);
    AddRef();
    return true;
}

void cTSProductPattern::SetPatternType(PatternType type) { mPatternType = type; }
void cTSProductPattern::SetPatternName(const char *name) { SetStringId(name); }

void cTSProductPattern::SetMaterialName(const char *name) // 0xc15115
{
    SetLowerCase(mMaterialName, name);
    SetKeyText(name);
}

void cTSProductPattern::SetSurfaceType(const char *type) { SetLowerCase(mSurfaceType, type); }
void cTSProductPattern::SetRoutingCost(float cost) { mRoutingCost = cost; }
void cTSProductPattern::SetPatternFileName(const char *name) { SetLowerCase(mPatternFileName, name); }
PatternType cTSProductPattern::GetPatternType() { return mPatternType; }
const char *cTSProductPattern::GetPatternName() { return GetStringId(); }
const char *cTSProductPattern::GetMaterialName() { return mMaterialName.ToChar(); }
const char *cTSProductPattern::GetSurfaceType() { return mSurfaceType.ToChar(); }
float cTSProductPattern::GetRoutingCost() { return mRoutingCost; }
const char *cTSProductPattern::GetPatternFileName() { return mPatternFileName.ToChar(); }

// ---- cTSProductTerrainPaint ----

cTSProductTerrainPaint::cTSProductTerrainPaint() {}  // 0xc1607d
cTSProductTerrainPaint::~cTSProductTerrainPaint() {} // 0xc16199

bool cTSProductTerrainPaint::QueryInterface(uint32_t iid, void **out) // 0xc16367
{
    if (!out) return false;
    if (iid != cITSProductTerrainPaint::kIid) return cTSProductStringID::QueryInterface(iid, out);
    *out = static_cast<cITSProductTerrainPaint *>(this);
    AddRef();
    return true;
}

void cTSProductTerrainPaint::SetName(const char *name) { SetStringId(name); }
void cTSProductTerrainPaint::SetSoundSuffix(const char *suffix) { mSoundSuffix.FromChar(suffix); }
void cTSProductTerrainPaint::SetBrushWidth(float width) { mBrushWidth = width; }
void cTSProductTerrainPaint::SetFlags(uint8_t flags) { mFlags |= flags; }
const char *cTSProductTerrainPaint::GetName() { return GetStringId(); }

const char *cTSProductTerrainPaint::GetSoundSuffix() // 0xc164f5
{
    return TestFlags(TerrainPaintFlag::kHasSoundSuffix) ? mSoundSuffix.ToChar() : nullptr;
}

float cTSProductTerrainPaint::GetBrushWidth() { return mBrushWidth; }
bool cTSProductTerrainPaint::TestFlags(uint8_t mask) { return (mFlags & mask) != 0; }

// ---- cTSProductTerrainSculptBrush ----

cTSProductTerrainSculptBrush::cTSProductTerrainSculptBrush() {}  // 0xc20cd5
cTSProductTerrainSculptBrush::~cTSProductTerrainSculptBrush() {} // 0xc20e00

bool cTSProductTerrainSculptBrush::QueryInterface(uint32_t iid, void **out) // 0xc21018
{
    if (!out) return false;
    if (iid != cITSProductTerrainSculptBrush::kIid) return cTSProductStringID::QueryInterface(iid, out);
    *out = static_cast<cITSProductTerrainSculptBrush *>(this);
    AddRef();
    return true;
}

void cTSProductTerrainSculptBrush::SetName(const char *name) { SetStringId(name); }
void cTSProductTerrainSculptBrush::SetProfileTextureId(uint32_t id) { mProfileTextureId = id; }
void cTSProductTerrainSculptBrush::SetOperationName(const char *name) { mOperationName.FromChar(name); }
void cTSProductTerrainSculptBrush::SetCursorName(const char *name) { mCursorName.FromChar(name); }
void cTSProductTerrainSculptBrush::SetWidth(float width) { mWidth = width; }
void cTSProductTerrainSculptBrush::SetStrength(float strength) { mStrength = strength; }
const char *cTSProductTerrainSculptBrush::GetName() { return GetStringId(); }
uint32_t cTSProductTerrainSculptBrush::GetProfileTextureId() { return mProfileTextureId; }
const char *cTSProductTerrainSculptBrush::GetOperationName() { return mOperationName.ToChar(); }
const char *cTSProductTerrainSculptBrush::GetCursorName() { return mCursorName.ToChar(); }
float cTSProductTerrainSculptBrush::GetWidth() { return mWidth; }
float cTSProductTerrainSculptBrush::GetStrength() { return mStrength; }
