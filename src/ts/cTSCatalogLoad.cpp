#include "ts/cTSCatalog.h"

#include "app/AppInit.h"
#include "cas/cTSProductPatternFactory.h"
#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceFactory.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalogInternal.h"
#include "ts/cTSCatalogPatternKey.h"
#include "ts/cTSProductBuildStructuresParser.h"
#include "ts/cTSProductCatalogObjects.h"
#include "ts/cTSProductCatalogObjectsParser.h"
#include "ts/cTSProductPartition.h"
#include "ts/cTSProductPartitionParser.h"
#include "ts/cTSProductPatternTerrainParser.h"

#include <map>
#include <new>
#include <set>

// cTSCatalog, loading (lane IK, cleaned by lane 261211f): the factory registration, Load and the loaders of each kind of
// product, with the resource parsers they run. Every product class and resource parser is now ours (partitions, build
// structures, patterns/terrain, roof patterns, user tool proxies, objects and decorations). All are used through the
// views in cTSCatalogFaces.h. The core is in cTSCatalog.cpp.

using namespace tscatalog;

namespace {

// The deck foundation with this guid gets one part, not one for each side (TENTATIVE: what is special about it is unknown).
constexpr uint32_t kSingleSidedDeckGuid = 5;
// Which of a definition resource's values a fireplace takes (0x12; its meaning is unknown).
constexpr uint32_t kFireplaceValueIndex = 0x12;

// A resource parser's lifetime in a loader: referenced (face 1), Begin(0) (face 2); End (face 2) and the release are explicit in
// each loader, where the original makes them.
void ParserAddRef(void *parser)
{
    if (parser) As<cIGZUnknown>(ParserFace(parser, 1))->AddRef();
}
void ParserBegin(void *parser) { As<ifaces::cITSCatalogParserSession>(ParserFace(parser, 2))->Begin(0); }
void ParserEnd(void *parser) { As<ifaces::cITSCatalogParserSession>(ParserFace(parser, 2))->End(); }
void ParserRelease(void *parser) { As<cIGZUnknown>(ParserFace(parser, 1))->Release(); }
void GetResource(void *parser, int32_t index, uint32_t type, void **out) { As<ifaces::cITSCatalogParser>(parser)->GetResource(index, type, out); }
int32_t GetCount(void *parser) { return As<ifaces::cITSCatalogParser>(parser)->GetCount(); }
bool GetDefault(void *parser, uint32_t type, void **out) { return As<ifaces::cITSCatalogParser>(parser)->GetDefault(type, out); }
uint32_t GetMaterialValue(void *parser) { return As<ifaces::cITSCatalogParser>(parser)->GetMaterialValue(0); }

// Each file of the list that exists (cRZFile::PathExists on a cRZString of its name), in reverse order unless `forward`: the
// parser reads it (ReadCatalogFile), then perFile runs.
// afterEach runs after every file of the list, read or not.
struct Nothing {
    void operator()() const {}
};
template <typename PerFile, typename AfterEach = Nothing>
void ForEachExistingFile(void *parser, GZStringList *files, bool forward, PerFile &&perFile, AfterEach &&afterEach = {})
{
    auto visit = [&](const GZString &entry) {
        GZString name(entry);
        const cRZString path(name.c_str());
        const bool exists = cRZFile::PathExists(*path.AsInterface());
        if (exists) {
            ReadCatalogFile(parser, name.c_str());
            perFile();
        }
        afterEach();
    };
    if (forward) {
        for (const GZString &entry : *files) visit(entry);
    } else {
        for (auto it = files->rbegin(); it != files->rend(); ++it) visit(*it);
    }
}

// The service object's slot 5 into a fresh reference (null when there is no service object): the 37-byte getter 0x20db69.
void *QueryService(uint32_t id, uint32_t iid)
{
    void *out = nullptr;
    if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(id, iid, &out);
    return out;
}

constexpr uint32_t kPatternServiceId = 0x056b906e;
constexpr uint32_t kPatternServiceIid = 0x656b8efc;

} // namespace

// ---- cPatternParsingFilter ----

bool cPatternParsingFilter::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cPatternParsingFilter::AddRef() { return ++mRefCount; }

uint32_t cPatternParsingFilter::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cPatternParsingFilter::IsKeyIncluded(const uint32_t *key)
{
    switch (key[0]) {
    case 0x2ac90e94:
    case 0x2cb230b8:
    case 0x4dcadb7e:
    case 0x6d619378:
    case 0xac8ce8fa:
    case 0xaca8ea06:
    case 0xcca8e925:
        return true;
    default:
        return false;
    }
}

// ---- Init and Load ----

// Registers a factory of the pattern catalogue's entries with the persist system's resource manager for their five types.
void cTSCatalog::Init()
{
    if (mInitialized) return;
    ifaces::cITSPersistSystem *service = CatalogService();
    cIGZPersistResourceFactory *const factory = new cTSProductPatternFactory;
    factory->AddRef();
    static constexpr uint32_t kTypes[] = {0xcca8e925, 0xaca8ea06, 0x2cb230b8, 0x6d619378, 0x4dcadb7e};
    for (uint32_t type : kTypes) {
        auto *manager = As<cIGZPersistResourceManager>(service->GetResourceManager());
        manager->RegisterFactory(0xaca74f79, type, factory);
    }
    mInitialized = true;
    factory->Release();
}

void cTSCatalog::Load()
{
    if (!mInitialized) Init();
    if (mLoaded) Unload();
    mNextId = 0;
    mIdByGuid.clear();
    mFenceKeys.clear();
    LoadWallsAndFences();
    ParseHeldPatternKeys();
    SortFences();

    // The app options name each list of resource files by the id of the resource type it holds.
    auto list = [](GZStringList &files, uint32_t option) {
        appinit::GetAppOptionList(option, &files, 1, 0, 0xffffffff);
    };
    GZStringList wallPatterns;
    list(wallPatterns, 0x6bd04212);
    LoadPatterns(1, &wallPatterns);
    GZStringList brushes;
    list(brushes, 0x4bd0420e);
    LoadTerrainBrushes(&brushes);
    GZStringList paints;
    list(paints, 0xebd0423e);
    LoadTerrainPaints(&paints);
    GZStringList floorPatterns;
    list(floorPatterns, 0x6bd0423b);
    LoadPatterns(0, &floorPatterns);
    AddObjectsFromDefinitions();
    GZStringList decks;
    list(decks, 0xabd04238);
    LoadDeckFoundations(&decks);
    GZStringList stairs;
    list(stairs, 0x2bd04237);
    LoadModularStairs(&stairs);
    GZStringList fireplaces;
    list(fireplaces, 0xabd04234);
    LoadFireplaces(&fireplaces);
    GZStringList awnings;
    list(awnings, 0xf03a7ee3);
    LoadAwnings(&awnings);
    GZStringList roofs;
    list(roofs, 0xebd04231);
    LoadRoofs(&roofs);
    GZStringList roofPatterns;
    list(roofPatterns, 0xcbd77a21);
    LoadRoofPatterns(&roofPatterns);
    GZStringList userTools;
    list(userTools, 0x8c7194f2);
    LoadUserToolProxies(&userTools);
    ApplyMaterialValues();
    mLoaded = true;
}

// ---- pattern keys (slots 7, 87) ----

void cTSCatalog::ParsePatternKeysFrom(void *source)
{
    if (!source) return;
    void *holder = QueryService(kPatternServiceId, kPatternServiceIid);
    cPatternParsingFilter *filter = new cPatternParsingFilter;
    filter->AddRef();
    {
        cIGZPersistResourceKeyList keys;
        As<cIGZPersistDBSegment>(source)->GetResourceKeyList(&keys, static_cast<cIGZPersistResourceKeyFilter *>(filter));
        for (const cGZPersistResourceKey &key : keys) AddPatternEntryProduct(&key, this);
    }
    filter->Release();
    ReleaseHeldObject(holder);
}

void cTSCatalog::ParseHeldPatternKeys()
{
    void *holder = QueryService(kPatternServiceId, kPatternServiceIid);
    cPatternParsingFilter *filter = new cPatternParsingFilter;
    filter->AddRef();
    {
        cIGZPersistResourceKeyList keys;
        As<cIGZPersistResourceManager>(holder)->GetResourceKeyList(&keys, static_cast<cIGZPersistResourceKeyFilter *>(filter));
        for (const cGZPersistResourceKey &key : keys) AddPatternEntryProduct(&key, this);
    }
    filter->Release();
    ReleaseHeldObject(holder);
}

// ---- objects and half walls ----

bool cTSCatalog::AddObject(void *definition)
{
    if (!definition || As<ifaces::cITSCatalogDefinition>(definition)->IsExcluded38() || As<ifaces::cITSCatalogDefinition>(definition)->IsExcluded37())
        return false;
    cCatalogProduct *product = Product(new cTSProductObject);
    ProductRef object(FaceOrNull(product, 3));
    cCatalogProduct *face = object.Get();
    if (!face) return false;
    As<ifaces::cITSCatalogObject>(face)->SetDefinition(definition);
    As<cIProductMaterial>(Face(face, 2))->SetObjectSortValue(As<ifaces::cITSCatalogDefinition>(definition)->CatalogValue());
    cCatalogProduct *material = Face(face, 2);
    const bool kindOne = AllSegmentsOfKindOne(material);
    As<cIProductMaterial>(Face(face, 2))->SetKindOneFlag(static_cast<uint32_t>(kindOne));
    mObjects.push_back(object);
    mObjectsByDefinition[definition].Assign(face);
    return true;
}

void cTSCatalog::AddHalfWall(void *sourceIn)
{
    auto *const fence = static_cast<cTSProductFence *>(sourceIn);
    auto *const halfWall = new cTSProductHalfWall;
    ProductRef held(Product(static_cast<cITSProductHalfWall *>(halfWall)));
    cCatalogProduct *face = held.Get();
    halfWall->SetFence(fence);
    // Of what a fence and a half wall have in common, only the catalogue entry is copied: the half wall stays the partition
    // its constructor made it.
    static_cast<cTSProduct *>(fence)->CopyTo(halfWall);
    mIdByGuid[GuidOf(face)] = mNextId;
    As<cIProductIdentity<uint32_t>>(Face(face, 3))->SetId(mNextId);
    mHalfWalls.push_back(held);
    mHalfWallsById[mNextId].Assign(face);
    cCatalogProduct *part = FaceOrNull(face, 4);
    mWallParts.push_back(ProductRef(part));
    mWallPartsById[mNextId].Assign(part);
    ++mNextId;
}

// ---- loaders ----

// Floor (type 0) or wall (type 1) patterns: each file's default pattern, then its patterns through AddPattern; sorted by name,
// the parser's material value kept for the type, the default applied.
void cTSCatalog::LoadPatterns(uint32_t type, GZStringList *files)
{
    constexpr uint32_t kResource = 0xe9da450e;
    void *const parser = new cTSProductPatternParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        ProductRef resource;
        if (GetDefault(parser, kResource, resource.Reset())) mDefaultPattern[type].Assign(resource.Get());
        for (int32_t i = 0; i < count; ++i) {
            GetResource(parser, i, kResource, resource.Reset());
            AddPattern(type, resource.Get());
        }
    });
    if (mPatterns[type].size() > 2)
        std::sort(mPatterns[type].begin(), mPatterns[type].end(),
                  [](const ProductRef &a, const ProductRef &b) { return NameLess(a.Get(), b.Get()); });
    mPatternMaterialValue[type] = GetMaterialValue(parser);
    GetPatternCount(type); // the original asks for the count once more at the end of the load and drops the answer
    ParserEnd(parser);
    ApplyDefaultPattern(type);
    ParserRelease(parser);
}

// Terrain brushes, the first of each name.
void cTSCatalog::LoadTerrainBrushes(GZStringList *files)
{
    constexpr uint32_t kResource = 0x8b968389;
    void *const parser = new cTSProductTerrainSculptBrushParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef brush;
            GetResource(parser, i, kResource, brush.Reset());
            auto *named = As<ifaces::cITSCatalogTerrainBrush>(brush.Get());
            if (mTerrainBrushesByName.find(std::string(named->Name())) == mTerrainBrushesByName.end()) {
                mTerrainBrushes.push_back(brush);
                mTerrainBrushesByName[std::string(named->Name())].Assign(brush.Get());
            }
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadTerrainPaints(GZStringList *files)
{
    constexpr uint32_t kResource = 0x8b8d69b7;
    void *const parser = new cTSProductTerrainPaintParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef paint;
            GetResource(parser, i, kResource, paint.Reset());
            mTerrainPaints.push_back(paint);
            mTerrainPaintsByName[std::string(As<ifaces::cITSCatalogTerrainPaint>(paint.Get())->Name())].Assign(paint.Get());
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadWallsAndFences()
{
    // The app options name each list of resource files by the id of the resource type it holds.
    auto list = [](GZStringList &files, uint32_t option) {
        appinit::GetAppOptionList(option, &files, 1, 0, 0xffffffff);
    };
    GZStringList walls;
    list(walls, 0x2bd0423c);
    LoadWalls(&walls);
    GZStringList fences;
    list(fences, 0xebd04239);
    LoadFences(&fences);
    GZStringList arches;
    list(arches, 0xcbd04239);
    LoadFenceArches(&arches);
    ResolveWallPartKeys();
}

// Walls: each wall resource with a guid not loaded yet gives four parts (wall part face), each with its own running id; the
// wall's guid maps to the first part's id.
void cTSCatalog::LoadWalls(GZStringList *files)
{
    constexpr uint32_t kResource = 0x09da4246;
    void *const parser = new cTSProductWallParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, true, [&] {
        const int32_t count = GetCount(parser);
        ProductRef wall;
        for (int32_t i = 0; i < count; ++i) {
            GetResource(parser, i, kResource, wall.Reset());
            if (mIdByGuid.find(GuidOf(wall.Get())) != mIdByGuid.end()) continue; // a guid already loaded: skipped
            mIdByGuid[GuidOf(wall.Get())] = mNextId;
            for (uint32_t side = 0; side < 4; ++side) {
                ProductRef part;
                cCatalogProduct *source = Face(wall.Get(), 4);
                As<cIWallPartEntry>(source)->CreatePart(kResource, part.Reset());
                As<cIProductIdentity<uint32_t>>(Face(part.Get(), 3))->SetId(mNextId);
                As<cIWallPartEntry>(Face(part.Get(), 4))->SetSide(side);
                uint32_t a = 0, b = 0, c = 0;
                if (As<cIProductMaterial>(Face(part.Get(), 2))->GetSideValues(side, &a, &b, &c))
                    As<cIProductMaterial>(Face(part.Get(), 2))->SetSideValues(a, b, c);
                mWalls.push_back(part);
                mWallsById[mNextId].Assign(part.Get());
                cCatalogProduct *wallPart = FaceOrNull(part.Get(), 4);
                mWallParts.push_back(ProductRef(wallPart));
                mWallPartsById[mNextId].Assign(wallPart);
                ++mNextId;
            }
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadFences(GZStringList *files)
{
    constexpr uint32_t kResource = 0xaad51b06;
    void *const parser = new cTSProductFenceParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        ProductRef fence;
        ProductRef fallback;
        GetDefault(parser, kResource, fallback.Reset());
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            GetResource(parser, i, kResource, fence.Reset());
            AddFence(fence.Get(), fence.Get() == fallback.Get());
        }
        fallback.Reset();
    });
    SortByKey(mFences);
    mFenceMaterialValue = GetMaterialValue(parser);
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadFenceArches(GZStringList *files)
{
    constexpr uint32_t kResource = 0x0b4ce79b;
    void *const parser = new cTSProductFenceArchParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        ProductRef arch;
        ProductRef fallback;
        GetDefault(parser, kResource, fallback.Reset());
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            GetResource(parser, i, kResource, arch.Reset());
            if (arch.Get() == fallback.Get()) mDefaultFenceArch.Assign(arch.Get());
            mIdByGuid[GuidOf(arch.Get())] = mNextId;
            As<cIProductIdentity<uint32_t>>(Face(arch.Get(), 3))->SetId(mNextId);
            mFenceArches.push_back(arch);
            mFenceArchesById[mNextId].Assign(arch.Get());
            cCatalogProduct *part = FaceOrNull(arch.Get(), 4);
            mWallParts.push_back(ProductRef(part));
            mWallPartsById[mNextId].Assign(part);
            ++mNextId;
        }
        fallback.Reset();
    });
    SortByKey(mFenceArches);
    mFenceArchMaterialValue = GetMaterialValue(parser);
    ParserEnd(parser);
    ParserRelease(parser);
}

// Deck foundations: each new resource (by guid) gives two parts (made by the resource itself), numbered by a local counter;
// afterwards each part's default key is resolved to the counter value of that guid's first part.
void cTSCatalog::LoadDeckFoundations(GZStringList *files)
{
    constexpr uint32_t kResource = 0x2acd1426;
    void *const parser = new cTSProductDeckFoundationParser;
    ParserAddRef(parser);
    std::map<uint32_t, uint32_t> firstIdByGuid;
    ParserBegin(parser);
    std::set<uint32_t> seen;
    uint32_t counter = 0;
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef deck;
            GetResource(parser, i, kResource, deck.Reset());
            if (seen.count(GuidOf(deck.Get()))) continue;
            seen.insert(GuidOf(deck.Get()));
            firstIdByGuid[GuidOf(deck.Get())] = counter;
            for (uint32_t side = 0; side < 2; ++side) {
                ProductRef part;
                As<cIDeckFoundationEntry>(deck.Get())->CreatePart(kResource, part.Reset());
                As<cIProductIdentity<uint32_t>>(Face(part.Get(), 3))->SetId(counter);
                As<cIDeckFoundationEntry>(part.Get())->SetSide(side);
                uint32_t a = 0, b = 0, c = 0;
                if (As<cIProductMaterial>(Face(part.Get(), 2))->GetSideValues(side, &a, &b, &c))
                    As<cIProductMaterial>(Face(part.Get(), 2))->SetSideValues(a, b, c);
                mDeckFoundations.push_back(part);
                mDeckFoundationsById[counter].Assign(part.Get());
                ++counter;
                if (GuidOf(deck.Get()) == kSingleSidedDeckGuid) break;
            }
        }
    }, [&] {
        // The default keys are resolved after every file of the list (read or not), over every part loaded so far.
        for (ProductRef &part : mDeckFoundations) {
            auto *identity = As<cIProductIdentity<uint32_t>>(Face(part.Get(), 3));
            const uint32_t key = identity->GetDefaultKey();
            auto it = firstIdByGuid.find(key);
            if (it != firstIdByGuid.end()) As<cIProductIdentity<uint32_t>>(Face(part.Get(), 3))->SetDefaultKey(firstIdByGuid[key]);
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadModularStairs(GZStringList *files)
{
    constexpr uint32_t kResource = 0x2b394006;
    void *const parser = new cTSProductModularStairsParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef stairs;
            GetResource(parser, i, kResource, stairs.Reset());
            if (mStairsByGuid.find(GuidOf(stairs.Get())) == mStairsByGuid.end()) {
                mStairs.push_back(stairs);
                mStairsByGuid[GuidOf(stairs.Get())].Assign(stairs.Get());
            }
        }
    });
    SortByKey(mStairs);
    ParserEnd(parser);
    ParserRelease(parser);
}

// Fireplaces; a fireplace whose definition the definitions table knows takes a value from it.
void cTSCatalog::LoadFireplaces(GZStringList *files)
{
    constexpr uint32_t kResource = 0x4b5f3733;
    auto *definitions = As<ifaces::cITSCatalogDefinitionTable>(TSGlobals()->GetObjectDefTable());
    void *const parser = new cTSProductFireplaceParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef fireplace;
            GetResource(parser, i, kResource, fireplace.Reset());
            auto *entry = As<ifaces::cITSCatalogFireplace>(fireplace.Get());
            const uint32_t definitionId = entry->DefinitionId();
            if (definitionId && definitions) {
                if (void *definition = definitions->Find(definitionId)) {
                    if (void *resource = As<ifaces::cITSCatalogDefinition>(definition)->GetResource())
                        As<cIProductMaterial>(Face(fireplace.Get(), 2))
                            ->SetFireplaceValue(As<ifaces::cITSCatalogDefinitionResource>(resource)->GetValue(kFireplaceValueIndex));
                }
            }
            mFireplaces.push_back(fireplace);
            mFireplacesByKey[entry->Key()].Assign(fireplace.Get());
        }
    });
    SortByKey(mFireplaces);
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadAwnings(GZStringList *files)
{
    constexpr uint32_t kResource = 0x5036a9c9;
    void *const parser = new cTSProductAwningParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef awning;
            GetResource(parser, i, kResource, awning.Reset());
            mAwnings.push_back(awning);
            mAwningsByKey[As<ifaces::cITSProductAwning>(awning.Get())->Key()].Assign(awning.Get());
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

// Roofs, the first of each key.
void cTSCatalog::LoadRoofs(GZStringList *files)
{
    constexpr uint32_t kResource = 0x8b79864b;
    void *const parser = new cTSProductRoofParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    std::set<uint32_t> seen;
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef roof;
            GetResource(parser, i, kResource, roof.Reset());
            auto *entry = As<ifaces::cITSCatalogRoof>(roof.Get());
            if (!seen.count(entry->Key())) {
                mRoofs.push_back(roof);
                mRoofsByKey[entry->Key()].Assign(roof.Get());
                seen.insert(entry->Key());
            }
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}

void cTSCatalog::LoadRoofPatterns(GZStringList *files)
{
    constexpr uint32_t kResource = 0xcbd7624f;
    void *const parser = new cTSProductRoofPatternParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        ProductRef pattern;
        if (GetDefault(parser, kResource, pattern.Reset())) mDefaultRoofPattern.Assign(pattern.Get());
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            GetResource(parser, i, kResource, pattern.Reset());
            AddRoofPattern(pattern.Get());
        }
    });
    SortByKey(mRoofPatterns);
    mRoofPatternMaterialValue = GetMaterialValue(parser);
    ParserEnd(parser);
    ApplyDefaultRoofPattern();
    ParserRelease(parser);
}

void cTSCatalog::LoadUserToolProxies(GZStringList *files)
{
    constexpr uint32_t kResource = 0xec716b82;
    void *const parser = new cTSProductUserToolProxyParser;
    ParserAddRef(parser);
    ParserBegin(parser);
    ForEachExistingFile(parser, files, false, [&] {
        const int32_t count = GetCount(parser);
        for (int32_t i = 0; i < count; ++i) {
            ProductRef tool;
            GetResource(parser, i, kResource, tool.Reset());
            if (tool.Get()) {
                mUserTools.push_back(tool);
                mUserToolsByKey[As<ifaces::cITSCatalogUserTool>(tool.Get())->Key()].Assign(tool.Get());
            }
        }
    });
    ParserEnd(parser);
    ParserRelease(parser);
}
