#include "rz/RZMessageServer.h"
#include "ts/cTSCatalog.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "rz/RZMemory.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCatalogInternal.h"

#include <algorithm>
#include <cstring>
#include <string_view>

// cTSCatalog, the core (lane IK, cleaned by lane 261211f): the lifetime, the products the catalogue holds and everything that
// asks it for them. Loading is in cTSCatalogLoad.cpp. Every call the original makes through a product's, a parser's or a
// service's vtable is made the same way and in the same order (the faces are named in cTSCatalogFaces.h); the containers are
// the real ones (the game's STL is the same MSVC 14.40 library).

using namespace tscatalog;

namespace {

// The pattern name AddPattern lets through a duplicate name check (25 'a's; the string at 0x10806a8, read only there).
constexpr const char *kSpecialPatternName = "aaaaaaaaaaaaaaaaaaaaaaaaa";
static_assert(std::string_view(kSpecialPatternName).size() == 25);

// slot 79's answer (the float at 0xdb13e8, a constant shared by the image).
constexpr float kValueScale = 0.8f;
// GetRandomRootExtra seeds its generator from the clock (the all-ones seed); the site is the address the original's
// constructor call returns to, which seed control keys the clock reading by.
constexpr uint32_t kSeedFromClock = 0xffffffff;
constexpr uint32_t kRandomSite = 0xc105f3;

// A product in a vector, or end when it is not there.
ProductVector::iterator FindProduct(ProductVector &products, void *product)
{
    auto it = products.begin();
    while (it != products.end() && it->Get() != product) ++it;
    return it;
}

} // namespace

bool NameLessIgnoringCase::operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }

// ---- ProductRef ----

void ProductRef::AddRefProduct(void *product) { CountedFace(Product(product))->AddRef(); }
void ProductRef::ReleaseProduct(void *product) { CountedFace(Product(product))->Release(); }

ProductRef::ProductRef(void *product) : mProduct(product)
{
    if (product) AddRefProduct(product);
}

ProductRef::~ProductRef()
{
    if (mProduct) ReleaseProduct(mProduct);
}

void ProductRef::Assign(void *product)
{
    if (product == mProduct) return;
    if (product) AddRefProduct(product);
    void *old = mProduct;
    mProduct = product;
    if (old) ReleaseProduct(old);
}

void **ProductRef::Reset()
{
    if (mProduct) {
        void *old = mProduct;
        mProduct = nullptr;
        ReleaseProduct(old);
    }
    return &mProduct;
}

// ---- cTSCatalog: lifetime and cIGZUnknown ----

cTSCatalog::cTSCatalog() = default;

cTSCatalog::~cTSCatalog()
{
    if (mInitialized) Shutdown();
}

cTSCatalog *cTSCatalog::Create() { return new cTSCatalog; }

bool cTSCatalog::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSCatalog::AddRef() { return ++mRefCount; }

uint32_t cTSCatalog::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void cTSCatalog::Shutdown()
{
    mInitialized = false;
    if (mLoaded) Unload();
}

// Empties the catalogue. The terrain brushes and the guid -> id map are kept (the original leaves them; Load clears the map).
void cTSCatalog::Unload()
{
    mLoaded = false;
    mObjects.clear();
    mObjectsByDefinition.clear();
    mWallParts.clear();
    mWallPartsById.clear();
    mWalls.clear();
    mWallsById.clear();
    mFences.clear();
    mFencesById.clear();
    mDefaultFence.Assign(nullptr);
    mFenceKeys.clear();
    mFenceArches.clear();
    mFenceArchesById.clear();
    mDefaultFenceArch.Assign(nullptr);
    mDeckFoundations.clear();
    mDeckFoundationsById.clear();
    mStairs.clear();
    mStairsByGuid.clear();
    mFireplaces.clear();
    mFireplacesByKey.clear();
    mRoofs.clear();
    mRoofsByKey.clear();
    mRoofPatterns.clear();
    mRoofPatternsByKey.clear();
    mDefaultRoofPattern.Assign(nullptr);
    mExtras.clear();
    mRootExtras.clear();
    mExtrasByGuid.clear();
    mUserTools.clear();
    mUserToolsByKey.clear();
    for (int type = 0; type < kPatternTypes; ++type) {
        mPatterns[type].clear();
        mPatternsByName[type].clear();
        mDefaultPattern[type].Assign(nullptr);
    }
    mTerrainPaints.clear();
    mTerrainPaintsByName.clear();
}

// ---- segments (slots 8, 9) ----

// True when every segment the object's resource has answers interface 0x3b2271bb with an object whose kind is 1.
bool cTSCatalog::AllSegmentsOfKindOne(void *object)
{
    SegmentService(); // fetched here as the original does (the getter caches the service); the answer is not used
    uint32_t resource;
    if (!As<cIProductMaterial>(object)->GetResource(&resource)) return false;
    ServiceRefVector segments{};
    CatalogService()->GetSegmentsForGroup(resource, &segments);
    void *answer = nullptr;
    bool result = true;
    const int32_t count = static_cast<int32_t>(segments.Size());
    for (int32_t i = 0; i < count; ++i) {
        void *segment = segments.mFirst[i];
        if (answer) {
            void *old = answer;
            answer = nullptr;
            As<cIGZUnknown>(old)->Release();
        }
        if (As<cIGZUnknown>(segment)->QueryInterface(0x3b2271bb, &answer) && As<ifaces::cITSPersistDBSegment>(answer)->GetKind() != 1) {
            result = false;
            break;
        }
    }
    segments.ReleaseAndFree();
    if (answer) As<cIGZUnknown>(answer)->Release();
    return result;
}

// The first segment of the object's resource, when the segment service knows every segment's path.
bool cTSCatalog::FindFirstKnownSegment(void *object, void **out)
{
    uint32_t resource;
    if (!object || !As<cIProductMaterial>(object)->GetResource(&resource)) return false;
    ServiceRefVector segments{};
    CatalogService()->GetSegmentsForGroup(resource, &segments);
    bool result = false;
    const int32_t count = static_cast<int32_t>(segments.Size());
    if (count >= 1) {
        cITSContentRegistry *names = SegmentService();
        bool known = true;
        for (int32_t i = 0; i < count; ++i) {
            void *segment = segments.mFirst[i];
            cRZString name;
            As<cIGZPersistDBSegment>(segment)->GetPath(*name.AsInterface());
            const bool ok = names->IsPathRegistered(name.AsInterface());
            if (!ok) {
                known = false;
                break;
            }
        }
        if (known) {
            void *first = segments.mFirst[0];
            *out = first;
            As<cIGZUnknown>(first)->AddRef();
            result = true;
        }
    }
    segments.ReleaseAndFree();
    return result;
}

// ---- adding products ----

void cTSCatalog::AddPattern(uint32_t type, void *patternIn)
{
    cCatalogProduct *pattern = Product(patternIn);
    auto *identity = As<cIProductIdentity<uint32_t>>(Face(pattern, 3));
    if (!identity->HasOwnDefault()) {
        if (cCatalogProduct *fallback = mDefaultPattern[type].Get()) identity->SetDefaultKey(GuidOf(fallback));
    }
    auto *entry = As<cIPatternProduct>(pattern);
    ProductVector &patterns = mPatterns[type];
    auto it = std::lower_bound(patterns.begin(), patterns.end(), pattern,
                               [](const ProductRef &element, cCatalogProduct *value) { return NameLess(element.Get(), value); });
    if (it != patterns.end() && std::strlen(entry->OrderingName()) != 0) {
        const char *name = entry->OrderingName();
        if (std::strcmp(As<cIPatternProduct>(it->Get())->OrderingName(), name) == 0 &&
            std::strcmp(entry->OrderingName(), kSpecialPatternName) != 0)
            return;
    }
    {
        ProductRef held(pattern);
        patterns.insert(it, held);
    }
    mPatternsByName[type][std::string(NameOf(pattern))].Assign(pattern);
}

void cTSCatalog::AddRoofPattern(void *patternIn)
{
    cCatalogProduct *pattern = Product(patternIn);
    mRoofPatterns.emplace_back(pattern);
    mRoofPatternsByKey[As<cIRoofPatternProduct>(pattern)->RoofPatternKey()].Assign(pattern);
}

void cTSCatalog::AddFence(void *fenceIn, bool isDefault)
{
    cCatalogProduct *fence = Product(fenceIn);
    if (mFenceKeys.count(PartKeyOf(fence))) return;
    mIdByGuid[GuidOf(fence)] = mNextId;
    As<cIProductIdentity<uint32_t>>(Face(fence, 3))->SetId(mNextId);
    mFences.push_back(ProductRef(fence));
    mFencesById[mNextId].Assign(fence);
    cCatalogProduct *part = FaceOrNull(fence, 4);
    mWallParts.push_back(ProductRef(part));
    mWallPartsById[mNextId].Assign(part);
    if (isDefault) mDefaultFence.Assign(fence);
    ++mNextId;
    mFenceKeys.insert(PartKeyOf(fence));
}

void cTSCatalog::AddExtra(void *extraIn)
{
    cCatalogProduct *extra = Product(extraIn);
    if (mExtrasByGuid.count(GuidOf(extra))) return;
    mExtras.push_back(ProductRef(extra));
    mExtrasByGuid[GuidOf(extra)].Assign(extra);
    if (As<ifaces::cITSCatalogExtra>(extra)->ParentId() == 0) mRootExtras.push_back(ProductRef(extra));
}

void cTSCatalog::AddTerrainPaint(void *paintIn)
{
    cCatalogProduct *paint = Product(paintIn);
    if (As<cIProductMaterial>(Face(paint, 2))->SortsFirst()) {
        ProductRef held(paint);
        mTerrainPaints.insert(mTerrainPaints.begin(), held);
    } else {
        mTerrainPaints.push_back(ProductRef(paint));
    }
    mTerrainPaintsByName[std::string(As<ifaces::cITSCatalogTerrainPaint>(paint)->Name())].Assign(paint);
}

// The objects of every object definition the definitions table (TSGlobals()'s slot 24) has, then sorted.
void cTSCatalog::AddObjectsFromDefinitions()
{
    auto *definitions = As<ifaces::cITSCatalogDefinitionTable>(TSGlobals()->GetObjectDefTable());
    const int32_t count = definitions->Count();
    for (int32_t i = 0; i < count; ++i) AddObject(definitions->At(i));
    SortByKey(mObjects);
}

// ---- counts, getters, finders ----

uint32_t cTSCatalog::GetObjectCount() { return static_cast<uint32_t>(mObjects.size()); }
void *cTSCatalog::GetObjectAt(uint32_t index) { return mObjects[index].Get(); }
void *cTSCatalog::FindObject(const void *definition) { return FindIn(mObjectsByDefinition, definition); }

bool cTSCatalog::RemoveObject(void *objectIn)
{
    cCatalogProduct *object = Product(objectIn);
    auto node = mObjectsByDefinition.find(As<ifaces::cITSCatalogObject>(object)->GetDefinition());
    if (node == mObjectsByDefinition.end()) return false;
    auto it = FindProduct(mObjects, object);
    if (it == mObjects.end()) return false;
    mObjectsByDefinition.erase(node);
    mObjects.erase(it);
    return true;
}

uint32_t cTSCatalog::GetWallPartCount() { return static_cast<uint32_t>(mWallParts.size()); }
void *cTSCatalog::GetWallPartAt(uint32_t index) { return mWallParts[index].Get(); }
void *cTSCatalog::FindWallPart(uint32_t id) { return FindIn(mWallPartsById, id); }

// The wall parts are stored as their face 4, whose own slot 23 is the key.
void *cTSCatalog::FindWallPartByKey(uint32_t key)
{
    for (auto &entry : mWallPartsById)
        if (As<cIWallPartEntry>(entry.second.Get())->PartKey() == key) return entry.second.Get();
    return nullptr;
}

uint32_t cTSCatalog::GetWallCount() { return static_cast<uint32_t>(mWalls.size()); }
void *cTSCatalog::GetWallAt(uint32_t index) { return mWalls[index].Get(); }
void *cTSCatalog::FindWall(uint32_t id) { return FindIn(mWallsById, id); }

void *cTSCatalog::FindWallByKey(uint32_t key)
{
    for (auto &entry : mWallsById)
        if (PartKeyOf(entry.second.Get()) == key) return entry.second.Get();
    return nullptr;
}

uint32_t cTSCatalog::GetFenceCount() { return static_cast<uint32_t>(mFences.size()); }
void *cTSCatalog::GetFenceAt(uint32_t index) { return mFences[index].Get(); }

void *cTSCatalog::FindFenceByKey(uint32_t key, bool orDefault)
{
    for (auto &entry : mFencesById)
        if (PartKeyOf(entry.second.Get()) == key) return entry.second.Get();
    return orDefault ? GetDefaultFence() : nullptr;
}

void *cTSCatalog::GetDefaultFence() { return mDefaultFence.Get(); }

bool cTSCatalog::RemoveFence(void *fenceIn)
{
    cCatalogProduct *fence = Product(fenceIn);
    // ORIGINAL-BUG: 0xc10110: looks the fence up in mFencesById by its guid, though AddFence (0xc0ef18) files it there
    // under the running mNextId; a fence whose guid is not one of those ids is never removed. Kept.
    auto node = mFencesById.find(GuidOf(fence));
    if (node == mFencesById.end()) return false;
    auto it = FindProduct(mFences, fence);
    if (it == mFences.end()) return false;
    mFencesById.erase(node);
    mFences.erase(it);
    return true;
}

uint32_t cTSCatalog::GetHalfWallCount() { return static_cast<uint32_t>(mHalfWalls.size()); }
void *cTSCatalog::GetHalfWallAt(uint32_t index) { return mHalfWalls[index].Get(); }

void *cTSCatalog::FindHalfWallByKey(uint32_t key)
{
    for (auto &entry : mHalfWallsById)
        if (PartKeyOf(entry.second.Get()) == key) return entry.second.Get();
    return nullptr;
}

uint32_t cTSCatalog::GetFenceArchCount() { return static_cast<uint32_t>(mFenceArches.size()); }
void *cTSCatalog::GetFenceArchAt(uint32_t index) { return mFenceArches[index].Get(); }

void *cTSCatalog::FindFenceArchByKey(uint32_t key, bool orDefault)
{
    for (auto &entry : mFenceArchesById)
        if (PartKeyOf(entry.second.Get()) == key) return entry.second.Get();
    return orDefault ? GetDefaultFenceArch() : nullptr;
}

void *cTSCatalog::GetDefaultFenceArch() { return mDefaultFenceArch.Get(); }

uint32_t cTSCatalog::GetDeckFoundationCount() { return static_cast<uint32_t>(mDeckFoundations.size()); }
void *cTSCatalog::GetDeckFoundationAt(uint32_t index) { return mDeckFoundations[index].Get(); }
void *cTSCatalog::FindDeckFoundation(uint32_t id) { return FindIn(mDeckFoundationsById, id); }

void *cTSCatalog::FindDeckFoundationByKey(uint32_t key)
{
    for (auto &entry : mDeckFoundationsById)
        if (As<cIDeckFoundationEntry>(entry.second.Get())->PartKey() == key) return entry.second.Get();
    return nullptr;
}

uint32_t cTSCatalog::GetPatternCount(uint32_t type) { return static_cast<uint32_t>(mPatterns[type].size()); }
void *cTSCatalog::GetPatternAt(uint32_t type, uint32_t index) { return mPatterns[type][index].Get(); }

void *cTSCatalog::FindPattern(uint32_t type, const char *name, bool orDefault)
{
    if (!name) return nullptr;
    ProductNameMap &byName = mPatternsByName[type];
    auto it = byName.find(std::string(name));
    if (it != byName.end()) return it->second.Get();
    return orDefault ? GetDefaultPattern(type) : nullptr;
}

void *cTSCatalog::GetDefaultPattern(uint32_t type) { return mDefaultPattern[type].Get(); }

bool cTSCatalog::RemovePattern(void *patternIn)
{
    cCatalogProduct *pattern = Product(patternIn);
    const uint32_t type = As<cIPatternProduct>(pattern)->PatternType() == 1 ? 1 : 0;
    ProductNameMap &byName = mPatternsByName[type];
    auto node = byName.find(std::string(NameOf(pattern)));
    if (node == byName.end()) return false;
    auto it = FindProduct(mPatterns[type], pattern);
    if (it == mPatterns[type].end()) return false;
    byName.erase(node);
    mPatterns[type].erase(it);
    return true;
}

uint32_t cTSCatalog::GetTerrainBrushCount() { return static_cast<uint32_t>(mTerrainBrushes.size()); }
void *cTSCatalog::GetTerrainBrushAt(uint32_t index) { return mTerrainBrushes[index].Get(); }

void *cTSCatalog::FindTerrainBrush(const char *name)
{
    if (!name) return nullptr;
    return FindIn(mTerrainBrushesByName, std::string(name));
}

uint32_t cTSCatalog::GetTerrainPaintCount() { return static_cast<uint32_t>(mTerrainPaints.size()); }
void *cTSCatalog::GetTerrainPaintAt(uint32_t index) { return mTerrainPaints[index].Get(); }

void *cTSCatalog::FindTerrainPaint(const char *name)
{
    if (!name) return nullptr;
    return FindIn(mTerrainPaintsByName, std::string(name));
}

// Removes a terrain paint and tells the message server (message 0xec2b981 carrying the paint's face 1).
bool cTSCatalog::RemoveTerrainPaint(void *paintIn)
{
    cCatalogProduct *paint = Product(paintIn);
    auto node = mTerrainPaintsByName.find(std::string(NameOf(paint)));
    if (node == mTerrainPaintsByName.end()) return false;
    auto it = FindProduct(mTerrainPaints, paint);
    if (it == mTerrainPaints.end()) return false;
    cRZMessage2Standard *message = new cRZMessage2Standard;
    message->AddRef();
    message->SetType(0xec2b981);
    message->SetIGZUnknown(CountedFace(paint));
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(message);
    mTerrainPaintsByName.erase(node);
    mTerrainPaints.erase(it);
    message->Release();
    return true;
}

uint32_t cTSCatalog::GetStairsCount() { return static_cast<uint32_t>(mStairs.size()); }
void *cTSCatalog::GetStairsAt(uint32_t index) { return mStairs[index].Get(); }
void *cTSCatalog::FindStairs(uint32_t guid) { return FindIn(mStairsByGuid, guid); }

uint32_t cTSCatalog::GetFireplaceCount() { return static_cast<uint32_t>(mFireplaces.size()); }
void *cTSCatalog::GetFireplaceAt(uint32_t index) { return mFireplaces[index].Get(); }
void *cTSCatalog::FindFireplace(uint32_t key) { return FindIn(mFireplacesByKey, key); }

uint32_t cTSCatalog::GetAwningCount() { return static_cast<uint32_t>(mAwnings.size()); }
void *cTSCatalog::GetAwningAt(uint32_t index) { return mAwnings[index].Get(); }
void *cTSCatalog::FindAwning(uint32_t key) { return FindIn(mAwningsByKey, key); }

void *cTSCatalog::FindAwningByKey(uint32_t key)
{
    for (auto &entry : mAwningsByKey)
        if (As<ifaces::cITSProductAwning>(entry.second.Get())->Key() == key) return entry.second.Get();
    return nullptr;
}

uint32_t cTSCatalog::GetRoofCount() { return static_cast<uint32_t>(mRoofs.size()); }
void *cTSCatalog::GetRoofAt(uint32_t index) { return mRoofs[index].Get(); }
void *cTSCatalog::FindRoof(uint32_t key) { return FindIn(mRoofsByKey, key); }

uint32_t cTSCatalog::GetRoofPatternCount() { return static_cast<uint32_t>(mRoofPatterns.size()); }
void *cTSCatalog::GetRoofPatternAt(uint32_t index) { return mRoofPatterns[index].Get(); }

void *cTSCatalog::FindRoofPattern(uint32_t key, bool orDefault)
{
    auto it = mRoofPatternsByKey.find(key);
    if (it != mRoofPatternsByKey.end()) return it->second.Get();
    return orDefault ? GetDefaultRoofPattern() : nullptr;
}

void *cTSCatalog::GetDefaultRoofPattern() { return mDefaultRoofPattern.Get(); }

bool cTSCatalog::RemoveRoofPattern(void *patternIn)
{
    cCatalogProduct *pattern = Product(patternIn);
    auto node = mRoofPatternsByKey.find(GuidOf(pattern));
    if (node == mRoofPatternsByKey.end()) return false;
    auto it = FindProduct(mRoofPatterns, pattern);
    if (it == mRoofPatterns.end()) return false;
    mRoofPatternsByKey.erase(node);
    mRoofPatterns.erase(it);
    return true;
}

uint32_t cTSCatalog::GetExtraCount() { return static_cast<uint32_t>(mExtras.size()); }
void *cTSCatalog::GetExtraAt(uint32_t index) { return mExtras[index].Get(); }
void *cTSCatalog::FindExtra(uint32_t guid) { return FindIn(mExtrasByGuid, guid); }

void *cTSCatalog::GetRandomRootExtra()
{
    cRZRandom random;
    random.ConstructAt(kSeedFromClock, kRandomSite);
    const uint32_t count = static_cast<uint32_t>(mRootExtras.size());
    if (count == 0) return nullptr;
    return mRootExtras[random.RandomUint32Uniform(count)].Get();
}

bool cTSCatalog::RemoveExtra(void *extraIn)
{
    cCatalogProduct *extra = Product(extraIn);
    auto node = mExtrasByGuid.find(GuidOf(extra));
    if (node == mExtrasByGuid.end()) return false;
    auto it = FindProduct(mExtras, extra);
    if (it == mExtras.end()) return false;
    mExtrasByGuid.erase(node);
    mExtras.erase(it);
    return true;
}

uint32_t cTSCatalog::GetUserToolCount() { return static_cast<uint32_t>(mUserTools.size()); }

void *cTSCatalog::GetUserToolAt(uint32_t index)
{
    if (index >= mUserTools.size()) return nullptr;
    return mUserTools[index].Get();
}

void *cTSCatalog::FindUserTool(uint32_t key) { return FindIn(mUserToolsByKey, key); }

// UNKNOWN: slot 78 always answers 0 and no caller is known. Checked: its body is the image-wide folded `return 0`
// 0x6c6b0 (nGZGraphic4::cPixelFormatUnknown::ReturnZero, 860 references, none catalogue-specific) and the vtable 0xe91b4c
// slot 78 reference; callers.py shows no cITSCatalog caller of slot 78.
uint32_t cTSCatalog::UnidentifiedSlot78() { return 0; }

float cTSCatalog::GetValueScale() { return kValueScale; }

bool cTSCatalog::SortFences()
{
    if (mFences.size() <= 2) return false;
    std::sort(mFences.begin(), mFences.end(), SortKeyLess);
    return true;
}

// ---- defaults and material values ----

// Every wall part without its own default takes the default fence's and the default fence arch's key (when it answers their
// resource types), then its default key (a guid) is resolved to that guid's running id.
void cTSCatalog::ResolveWallPartKeys()
{
    for (ProductRef &entry : mWallParts) {
        cCatalogProduct *part = entry.Get();
        auto *identity = As<cIProductIdentity<uint32_t>>(Face(part, 3));
        if (!identity->HasOwnDefault()) {
            if (cCatalogProduct *fence = mDefaultFence.Get()) {
                ProductRef answer;
                if (As<cIGZUnknown>(Face(part, 1))->QueryInterface(0xaad51b06, answer.Reset()) && answer.Get() != fence)
                    As<cIProductIdentity<uint32_t>>(Face(answer.Get(), 3))->SetDefaultKey(GuidOf(mDefaultFence.Get()));
            }
            if (cCatalogProduct *arch = mDefaultFenceArch.Get()) {
                ProductRef answer;
                if (As<cIGZUnknown>(Face(part, 1))->QueryInterface(0x0b4ce79b, answer.Reset()) && answer.Get() != arch)
                    As<cIProductIdentity<uint32_t>>(Face(answer.Get(), 3))->SetDefaultKey(GuidOf(mDefaultFenceArch.Get()));
            }
        }
        const uint32_t key = identity->GetDefaultKey();
        if (mIdByGuid.find(key) != mIdByGuid.end()) identity->SetDefaultKey(mIdByGuid[key]);
    }
}

void cTSCatalog::ApplyDefaultPattern(uint32_t type)
{
    for (ProductRef &entry : mPatterns[type]) {
        cCatalogProduct *pattern = entry.Get();
        auto *identity = As<cIProductIdentity<uint32_t>>(Face(pattern, 3));
        if (identity->HasOwnDefault()) continue;
        cCatalogProduct *fallback = mDefaultPattern[type].Get();
        if (fallback && pattern != fallback) identity->SetDefaultKey(GuidOf(fallback));
    }
}

void cTSCatalog::ApplyDefaultRoofPattern()
{
    for (ProductRef &entry : mRoofPatterns) {
        cCatalogProduct *pattern = entry.Get();
        auto *identity = As<cIProductIdentity<uint32_t>>(Face(pattern, 3));
        if (identity->HasOwnDefault()) continue;
        cCatalogProduct *fallback = mDefaultRoofPattern.Get();
        if (fallback && pattern != fallback) identity->SetDefaultKey(GuidOf(fallback));
    }
}

void cTSCatalog::ApplyMaterialValues()
{
    ApplyPatternMaterialValues();
    ApplyFenceMaterialValues();
    ApplyFenceArchMaterialValues();
    ApplyRoofPatternMaterialValues();
}

void cTSCatalog::ApplyPatternMaterialValues()
{
    for (int type = 0; type < kPatternTypes; ++type) {
        if (mPatternMaterialValue[type] == 0xffffffff) continue;
        for (ProductRef &entry : mPatterns[type]) ApplyMaterialValue(FaceOrNull(entry.Get(), 2), mPatternMaterialValue[type]);
    }
}

// A fence whose fixed-material-value question answers true takes the value 0x24 instead of the parser's.
void cTSCatalog::ApplyFenceMaterialValues()
{
    if (mFenceMaterialValue == 0xffffffff) return;
    for (ProductRef &entry : mFences) {
        // A fence that divides rooms of kind 1 keeps the fixed value 0x24 whatever the setting says.
        const uint32_t value = As<cIFenceFace>(entry.Get())->DividesRoomKind1() ? 0x24 : mFenceMaterialValue;
        ApplyMaterialValue(Face(entry.Get(), 2), value);
    }
}

void cTSCatalog::ApplyFenceArchMaterialValues()
{
    if (mFenceArchMaterialValue == 0xffffffff) return;
    for (ProductRef &entry : mFenceArches) ApplyMaterialValue(FaceOrNull(entry.Get(), 2), mFenceArchMaterialValue);
}

void cTSCatalog::ApplyRoofPatternMaterialValues()
{
    if (mRoofPatternMaterialValue == 0xffffffff) return;
    for (ProductRef &entry : mRoofPatterns) ApplyMaterialValue(FaceOrNull(entry.Get(), 2), mRoofPatternMaterialValue);
}

void cTSCatalog::ApplyMaterialValue(cCatalogProduct *face, uint32_t value)
{
    auto *material = As<cIProductMaterial>(face);
    // The original asks the face for the name twice per test (once for null, once for the length); the slot calls are
    // observable (Catalog_Slots compares them), so the helper keeps both.
    auto hasName = [material] { return material->GetMaterialName() && std::strlen(material->GetMaterialName()) != 0; };
    if (hasName()) return;
    material->SetMaterialValue(value);
    if (hasName()) material->NoteNamedMaterial();
}
