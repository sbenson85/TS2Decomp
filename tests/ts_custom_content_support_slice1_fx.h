#pragma once
// Fixture of tests/ts_custom_content_support_slice1.cpp: the fakes a cTSCustomContentSupport reaches when it installs and
// removes content and exports lot pictures, and a service of each side per case.
//
// The products are pairs of faces with virtual base tables like the game's (their cIGZUnknown, material and wall part faces
// found through them), laid out here by hand, so the declarations of src/ts/cTSCustomContentSupportProducts.h are checked
// too. Strings, keys and names are logged by content (argument kind 'x' and the handler's own logging).
//
// Stood in for on both sides: cRZFileName's path constructor (the real one completes a relative path with
// GetCurrentDirectoryW; this one only splits), GetAppOptionText, EnsureDirectory, PathDelete, PathExists, the message
// server getter, AnyWallUses, and cRZFile's constructor, which leaves a recorder in the block it was given.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_custom_content_names.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/PathFileOps.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSContentRegistry.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPersistSystem.h"
#include "world/WorldCatalog.h"

#include <algorithm>
#include <cstring>
#include <functional>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace ccs1_test {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Sys = cTSCustomContentSupport;
using Adapters = cTSCustomContentSupportAdapters;

enum : unsigned { // the services and managers
    kFramework = 0, kGlobals, kPersist, kManager, kMaterials, kSkins, kBins, kCas, kSceneGraph, kVideo, kUi, kThumbnails,
    kWorld, kPartitions, kRoofs, kTerrain, kRegistry, kCatalog, kServer, kLots, kDefinitions, kObjects, kNeighborhood, kOccupants,
};
enum : unsigned { // the rest
    mSource0 = 0, mTarget0 = mSource0 + 6, mMapper = mTarget0 + 6, mCanvas, mContext, mImages, mFrameResource, mFrame, mPicture,
    mRecord, mFactory, mDefinition, mLot, mBaseLot, mTranslation, mSelector0, kMore = mSelector0 + 6,
};
inline Obj gMore[kMore];
inline Obj &M(unsigned i) { return gMore[i]; }

inline std::mt19937 gRng;
inline uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }
inline uint32_t Bool(uint32_t inverseOdds = 2) { return 0xab00u | (Draw(inverseOdds) != 0); } // in al, the bytes above busy
template <class T = void> T *At(uint32_t word) { return reinterpret_cast<T *>(uintptr_t(word)); }

inline void LogChars(const char *text)
{
    Ev(uint32_t(std::strlen(text)));
    for (; *text; ++text) Ev(uint8_t(*text));
}
inline void LogString(uint32_t at) { LogChars(At<const cRZString>(at)->mString.c_str()); }
inline void LogKey(uint32_t at) // four words: a resource key or a content key
{
    for (int i = 0; i < 4; ++i) Ev(At<const uint32_t>(at)[i]);
}
// An out pointer: whether it was null when the call was made; filled with `obj`, counted.
inline void Fill(uint32_t out, Obj &obj)
{
    Ev(*At<uint32_t>(out) != 0);
    ++obj.refs;
    *At<Obj *>(out) = &obj;
}
// An out pointer with the answer: true fills it, false fills it one time in three.
inline uint32_t Answer(uint32_t out, Obj &obj, uint32_t inverseOdds = 8)
{
    const uint32_t answer = Bool(inverseOdds);
    if ((answer & 1) || Draw(3) == 0) Fill(out, obj);
    return answer;
}

// ---- products ----

struct Product;

// One face: its table and its virtual base table (offsets from the word that points to it: itself, then the bases in order).
struct Face {
    void **table;
    const int32_t *bases;
    Product *product;
    void *slots[40];
    int32_t offsets[7];

    void Reset(Product *owner);
    void Base(unsigned index, const void *face) { offsets[index] = int32_t(P(face) - P(&bases)); }
};
enum ProductKind : unsigned { kObjectProduct, kFenceProduct, kPatternProduct, kRoofProduct, kPaintProduct, kExtraProduct, kNoProduct };
struct Product {
    Face content;       // cIContentProduct: the material face
    Face own;           // the interface it answers for
    Obj unknown;        // its cIGZUnknown
    Obj wallPart;       // a fence's
    ProductKind kind;
    unsigned id;
    uint32_t resource;  // GetResource's answer, 0: none
    uint32_t type;      // a pattern's
    const char *name;
    uint32_t key;

    void Reset(unsigned number, ProductKind what, std::mt19937 &rng);
    void Note(uint32_t what) const { Ev(0x70000000u | id << 16 | what); }
};
constexpr uint32_t kProductIids[] = {0x69da3f9f, 0xaad51b06, 0xe9da450e, 0xcbd7624f, 0x8b8d69b7, 0x2c649910, 0};
inline const char *const kProductNames[] = {"", "blue tiles", "a paint with a name over fifteen characters", "Grass"};
inline Product gProducts[5]; // [0] the one the call gets, the others FindObject's

inline void __fastcall UnexpectedSlot(Face *self, void *) { self->product->Note(0xffff); } // no function calls one
inline bool __fastcall GetResource(Face *self, void *, uint32_t *resource)
{
    self->product->Note(34);
    if (self->product->resource) *resource = self->product->resource;
    return self->product->resource != 0;
}
inline uint32_t __fastcall PatternType(Face *self, void *) { return self->product->Note(6), self->product->type; }
inline const char *__fastcall ProductName(Face *self, void *) { return self->product->Note(7), self->product->name; }
inline uint32_t __fastcall RoofPatternKey(Face *self, void *) { return self->product->Note(8), self->product->key; }

inline void Face::Reset(Product *owner)
{
    table = slots;
    bases = offsets;
    product = owner;
    for (void *&slot : slots) slot = reinterpret_cast<void *>(&UnexpectedSlot);
    for (int32_t &offset : offsets) offset = 0x7fffffff; // not a base of this face
    offsets[0] = -4;
}

// The product whose cIGZUnknown this is, asked for an interface.
inline uint32_t QueryProduct(Obj *self, uint32_t *a)
{
    Product *product = gProducts;
    while (&product->unknown != self) ++product;
    Ev(*At<uint32_t>(a[1]) != 0);
    if (a[0] != kProductIids[product->kind]) return 0xab00;
    ++self->refs;
    *At<void *>(a[1]) = &product->own;
    return 0xab01;
}

inline void Product::Reset(unsigned number, ProductKind what, std::mt19937 &rng)
{
    id = number;
    kind = what;
    resource = rng() % 5 ? 0x5e000000u + rng() % 4 : 0;
    type = rng() % 8 ? 1 + rng() % 2 : rng() % 4;
    name = kProductNames[rng() % 4];
    key = rng() % 3;
    unknown.Reset(600 + number);
    unknown.Set(0, "dx", 0, &QueryProduct); // the out pointer: whether it was null
    wallPart.Reset(620 + number);
    wallPart.Set(23, 0, 0xf0000000u + key);
    content.Reset(this);
    content.Base(1, &unknown);
    content.slots[34] = reinterpret_cast<void *>(&GetResource);
    own.Reset(this);
    own.Base(1, &unknown);
    if (what <= kRoofProduct) own.Base(2, &content);
    if (what == kFenceProduct) own.Base(4, &wallPart);
    if (what == kPatternProduct) {
        own.slots[6] = reinterpret_cast<void *>(&PatternType);
        own.slots[7] = reinterpret_cast<void *>(&ProductName);
    }
    if (what == kRoofProduct) own.slots[7] = reinterpret_cast<void *>(&RoofPatternKey);
    if (what == kPaintProduct) own.slots[4] = reinterpret_cast<void *>(&ProductName);
}

// ---- the world for a seed ----

struct World {
    bool worldDb, catalog, terrain, roofs, partitions, neighborhood, definitions, occupants, materials, ui, thumbnails;
    bool failures;             // class objects, packages and files now and then fail
    bool filled;               // the cache cells hold their services already
    unsigned sources, targets; // packages handed out
};
inline World gWorld;

inline const char *const kFiles[] = {"a.package", "Some_Longer_Package_Name.package", "b", "lot.Sims2Tmp.package", "x_y.PACKAGE"};
inline const char *const kPaths[] = {"C:\\Downloads\\a.package", "c:\\downloads\\A.Package", "D:\\Downloads\\a.package",
                                     "C:\\Other\\a.package", "C:\\Downloads\\b.package", "C:\\Downloads\\a.txt",
                                     "C:\\Users\\Sim\\Documents\\EA Games\\Downloads\\long file name.package"};
inline const char *const kDirectories[] = {"C:\\Downloads\\", "C:\\Users\\Sim\\Documents\\EA Games\\Downloads\\"};
inline const char *const kVersions[] = {"", "1", "1.0.0", "2.0", "10.0", "a long version text 1.0.0.0"};
template <size_t N> const char *Pick(const char *const (&list)[N]) { return list[Draw(uint32_t(N))]; }
inline void Write(uint32_t string, const char *text) { At<cRZString>(string)->mString.assign(text); }

struct ServiceAnswer {
    uint32_t service, iid;
    unsigned fake;
};
constexpr ServiceAnswer kServices[] = {
    {0x7a3e667d, 0x7a3e566d, kGlobals},   {0x056b906e, 0x9af5e924, kPersist},    {0x056b906e, 0x656b8efc, kManager},
    {0xac6965bc, 0x6c69658c, kMaterials}, {0x4bcf1bb0, 0x0bcf1b58, kSkins},      {0x0c4f252f, 0x2c4f2954, kBins},
    {0x4cf22ab5, 0x2cf22a9b, kCas},       {0x9a353ce8, 0xfa353cdb, kSceneGraph}, {0x0bd09b0b, 0xebd09b07, kUi},
    {0x4a037ee3, 0x49ff7d6f, kWorld},     {0x0dc7057a, 0xcdb467ae, kRegistry},
};
inline uint32_t GetSystemService(Obj *, uint32_t *a)
{
    for (const ServiceAnswer &s : kServices) {
        if (s.service != a[0] || s.iid != a[1]) continue;
        if ((s.fake == kWorld && !gWorld.worldDb) || (s.fake == kMaterials && !gWorld.materials) || (s.fake == kUi && !gWorld.ui))
            return 0;
        Fill(a[2], F(s.fake));
        return 1;
    }
    Ev(0xbad);
    return 0;
}
inline uint32_t GetClassObject(Obj *, uint32_t *a)
{
    const uint32_t odds = gWorld.failures ? 6 : 1000;
    switch (a[0]) {
    case 0x086d4a89: // a package: the answer is not looked at
        Fill(a[2], M(mSource0 + gWorld.sources++ % 6));
        return Bool();
    case 0xedbf32a7: return Answer(a[2], M(mMapper), odds);
    case 0xc470d325: return Answer(a[2], M(mCanvas), odds);
    case 0x0ae6320e: return Answer(a[2], M(mContext), odds);
    case 0xa2ffb5d3: return Answer(a[2], M(mImages), odds);
    default: Ev(0xbad); return 0;
    }
}

// ---- stand-ins ----

inline void *__cdecl GameNew(size_t n) { return ::operator new(n); }
inline void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
inline void *__cdecl StandServer() { return &F(kServer); }
inline uint32_t __cdecl StandEnsureDirectory(uint32_t path)
{
    Ev(0x1c5031);
    LogString(path);
    return Draw(2);
}
inline uint32_t __cdecl StandAppOption(uint32_t id, uint32_t out, uint32_t c, uint32_t d, uint32_t e)
{
    for (uint32_t w : {0x1d0c00u, id, c, d, e}) Ev(w);
    LogString(out);
    if (Draw(6)) Write(out, id == 0x8c5aedd5 ? "C:\\LotCatalog\\" : Pick(kDirectories));
    return Draw(2);
}
inline bool __cdecl StandPathExists(const cIGZString &path)
{
    Ev(0x1c1242);
    LogString(P(&path));
    return Draw(3) != 0;
}
inline uint32_t __cdecl StandRemoveFile(uint32_t path)
{
    Ev(0x1c2e25);
    LogString(path);
    return 1;
}
inline bool __cdecl StandAnyWallUses(const uint32_t *key)
{
    Ev(0x7ef590);
    Ev(*key);
    return Draw(2) != 0;
}
inline cRZFileName *__fastcall StandFileName(cRZFileName *self, void *, const cRZString *path)
{
    Ev(0x1c7ef4);
    LogString(P(path));
    self->ConstructEmpty();
    cRZFileName::SplitInto(path, &self->mDrive, &self->mDir, &self->mName, &self->mExt);
    return self;
}

// What cRZFile's constructor leaves in its 0x9c bytes: a counted recorder (slots 1, 2, 3 Open and 5 Close).
struct FileRecorder {
    void **table;
    uint32_t refs;
};
inline uint32_t __fastcall FileAddRef(FileRecorder *self, void *) { return Ev(0xf11e0001), ++self->refs; }
inline uint32_t __fastcall FileRelease(FileRecorder *self, void *)
{
    Ev(0xf11e0002);
    if (--self->refs) return self->refs;
    ::operator delete(self);
    return 0;
}
inline uint32_t __fastcall FileOpen(FileRecorder *, void *, uint32_t access, uint32_t creation, uint32_t sharing)
{
    for (uint32_t w : {0xf11e0003u, access, creation, sharing}) Ev(w);
    return Bool(gWorld.failures ? 6 : 1000);
}
inline uint32_t __fastcall FileClose(FileRecorder *self, void *) { return Ev(0xf11e0005), Ev(self->refs), Bool(); }
inline void *gFileTable[6] = {nullptr, reinterpret_cast<void *>(&FileAddRef), reinterpret_cast<void *>(&FileRelease),
                              reinterpret_cast<void *>(&FileOpen), nullptr, reinterpret_cast<void *>(&FileClose)};
inline FileRecorder *gFile;
inline FileRecorder *__fastcall StandFile(FileRecorder *self, void *, const cIGZString *path)
{
    Ev(0x1c0c07);
    LogString(P(path));
    self->table = gFileTable;
    self->refs = 0;
    return gFile = self;
}

// ---- fake handlers ----

inline uint32_t PathHash(uint32_t string) // a group for a package name
{
    uint32_t h = 0x811c9dc5;
    for (char c : At<const cRZString>(string)->mString) h = (h ^ uint8_t(c)) * 0x01000193;
    return h;
}
inline uint32_t OpenSegment(Obj *, uint32_t *a) // (iid, out, read, directory, name, write, create)
{
    LogString(a[3]);
    LogString(a[4]);
    return Answer(a[1], M(mTarget0 + gWorld.targets++ % 6), gWorld.failures ? 8 : 1000);
}
inline uint32_t ListPictures(Obj *, uint32_t *a) // (keys, group, type)
{
    auto *keys = At<cIGZPersistResourceKeyList>(a[0]);
    Ev(uint32_t(keys->size()));
    const uint32_t n = Draw(7);
    for (uint32_t i = 0; i < n; ++i) keys->push_back({a[2], a[1], 0x1000 + Draw(6), i});
    return n;
}
inline uint32_t ObjectKeys(Obj *, uint32_t *a) // a package's (keys, filter): the filter's answers for a definition and another record
{
    auto *filter = At<cIGZPersistResourceKeyFilter>(a[1]);
    const uint32_t definition[] = {0x4f424a44, 1, 2, 3}, other[] = {0x42484156, 1, 2, 3};
    Ev(filter->IsKeyIncluded(definition));
    Ev(filter->IsKeyIncluded(other));
    const uint32_t n = Draw(3);
    for (uint32_t i = 0; i < n; ++i) At<cIGZPersistResourceKeyList>(a[0])->push_back({0x4f424a44, 0x77, 0x100 + Draw(9), i});
    return n;
}
inline uint32_t DecodePicture(Obj *, uint32_t *a) // (instance, high, number, first, second)
{
    if (Draw(4) == 0) return 0xab00;
    *At<uint32_t>(a[1]) = Draw(3);
    *At<uint32_t>(a[2]) = a[0] & 1 ? 1 : 2 + Draw(60);
    *At<uint8_t>(a[3]) = uint8_t(a[0] >> 1 & 1);
    *At<uint8_t>(a[4]) = uint8_t(Draw(2));
    return 0xab01;
}
inline uint32_t LotPicture(Obj *, uint32_t *a) // (key, base lot info, width, height, iid, out)
{
    LogKey(a[0]);
    return Answer(a[5], M(mPicture), 6);
}
inline uint32_t WriteText(uint32_t out, const char *text)
{
    Write(out, text);
    return Bool();
}
inline uint32_t FindDefinitions(uint32_t out) // a set of selectors
{
    using Set = std::set<cITSObjectSelector *, std::less<cITSObjectSelector *>, GZServiceAllocator<cITSObjectSelector *>>;
    auto *found = At<Set>(out);
    Ev(uint32_t(found->size()));
    const uint32_t n = Draw(5);
    for (uint32_t i = 0; i < n; ++i) found->insert(static_cast<cITSObjectSelector *>(static_cast<void *>(&M(mSelector0 + Draw(6)))));
    return 0x5555;
}
inline uint32_t LogName(Obj *, uint32_t *a) // a WorldName
{
    LogChars(*At<const char *>(a[0]));
    return Bool();
}
inline uint32_t LogServerMessage(uint32_t message)
{
    svcfx::LogMessage(message);
    for (int i = 8; i < 11; ++i) Ev(svcfx::Norm(At<const uint32_t>(message)[i]));
    return Bool();
}

inline cRZString *LotNameString() // the packaged lot's
{
    static cRZString name;
    return &name;
}

inline void SetPackageSlots(Obj &package)
{
    package.Set(3, 0, 0, [](Obj *, uint32_t *) { return Bool(gWorld.failures ? 9 : 1000); });
    package.Set(5, "dd", 0, [](Obj *, uint32_t *) { return Bool(gWorld.failures ? 9 : 1000); });
    package.Set(9, 0, 0xab01u);
    package.Set(10, 0, 0xab01u);
    package.Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), WriteText(a[0], Pick(kPaths)); });
    package.Set(12, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });
    package.Set(19, "xx", 0, &ObjectKeys);
    package.Set(22, "xxd", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Answer(a[1], M(mRecord), 5); });
}

inline void BuildServices(std::mt19937 &rng)
{
    F(kFramework).Set(5, "ddx", 0, &GetSystemService); // out: whether it was null
    F(kFramework).Set(3, "ddx", 0, &GetClassObject);
    svcfx::gFrameworkIndex = kFramework;

    Obj &globals = F(kGlobals);
    globals.Set(6, 0, gWorld.neighborhood ? &F(kNeighborhood) : nullptr);
    globals.Set(12, 0, gWorld.occupants ? &F(kOccupants) : nullptr);
    globals.Set(14, 0, &F(kLots));
    globals.Set(16, 0, gWorld.catalog ? &F(kCatalog) : nullptr);
    globals.Set(24, 0, gWorld.definitions ? &F(kDefinitions) : nullptr);
    globals.Set(26, 0, &F(kObjects));

    Obj &persist = F(kPersist);
    persist.Set(3, 0, &F(kManager));
    persist.Set(5, "xdxdd", 0, [](Obj *, uint32_t *a) {
        return LogKey(a[0]), Answer(a[2], M(mFrameResource), gWorld.failures ? 6 : 1000);
    });
    persist.Set(11, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), PathHash(a[0]); });
    persist.Set(18, "xxd", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), LogString(a[1]), Bool(); });
    persist.Set(22, "dxdxxdd", 0, &OpenSegment);
    persist.Set(36, "xdd", 0, &ListPictures);
    persist.Set(38, "pppp", 0, [](Obj *, uint32_t *) { return Bool(gWorld.failures ? 8 : 1000); });
    persist.Set(45, "p", 0xab01u);

    Obj &manager = F(kManager);
    manager.Set(23, "xx", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), Answer(a[1], M(mFactory), 5); });
    manager.Set(35, 0, rng() % 12 == 0 ? 0xffffffffu : uint32_t(rng() % 6));
    manager.Set(36, "d", 0, [](Obj *, uint32_t *a) { return P(&M(mSource0 + a[0] % 6)); });

    F(kMaterials).Set(6, "p", 0xab01u);
    F(kSkins).Set(40, "pd", 0xab01u);
    F(kBins).Set(4, "pd", 0xab01u);
    F(kCas).Set(17, 0, 0xab01u);
    F(kSceneGraph).Set(42, 0, &F(kVideo));
    F(kVideo).Set(4, "p", 0xab01u);
    F(kUi).Set(4, 0, gWorld.thumbnails ? &F(kThumbnails) : nullptr);
    F(kThumbnails).Set(50, "dxxxx", 0, &DecodePicture);
    F(kThumbnails).Set(45, "xpdddx", 0, &LotPicture);

    F(kWorld).Set(35, 0, gWorld.terrain ? &F(kTerrain) : nullptr);
    F(kWorld).Set(36, 0, gWorld.roofs ? &F(kRoofs) : nullptr);
    F(kWorld).Set(39, 0, gWorld.partitions ? &F(kPartitions) : nullptr);
    F(kWorld).Set(48, "x", 0, &LogName);
    F(kPartitions).Set(54, "x", 0, &LogName);
    F(kRoofs).Set(38, 0, uint32_t(rng() % 3));
    F(kTerrain).Set(21, "x", 0, [](Obj *, uint32_t *a) { return LogString(a[0]), Bool(); });

    Obj &server = F(kServer);
    server.Set(3, "x", 0, [](Obj *, uint32_t *a) { return LogServerMessage(a[0]); });
    server.Set(4, "xd", 0, [](Obj *, uint32_t *a) { return LogServerMessage(a[0]); });
}

inline void BuildCatalogues(std::mt19937 &rng)
{
    Obj &registry = F(kRegistry);
    registry.Set(6, "d", 0xab01u);
    registry.Set(8, "px", 0, [](Obj *, uint32_t *a) { return LogString(a[1]), WriteText(a[1], Pick(kVersions)); });
    registry.Set(15, "xx", 0, [](Obj *, uint32_t *a) {
        LogKey(a[0]);
        *At<uint16_t>(a[1]) = uint16_t(Draw(3) ? 0 : 0x100u << Draw(2));
        return Bool(6);
    });
    registry.Set(20, "p", 0xab01u);
    registry.Set(22, "p", 0, [](Obj *, uint32_t *) { return Bool(5); });
    registry.Set(23, "x", 0, [](Obj *, uint32_t *a) { return LogKey(a[0]), 0u; });
    registry.Set(24, "xxx", 0, [](Obj *, uint32_t *a) {
        LogKey(a[0]);
        LogString(a[1]);
        Write(a[1], Pick(kPaths));
        *At<uint8_t>(a[2]) = uint8_t(Draw(2));
        return Bool(6);
    });

    Obj &catalog = F(kCatalog);
    catalog.Set(7, "p", 0x77u);
    catalog.Set(8, "p", rng() % 10 ? 0xab01u : 0xab00u);
    catalog.Set(9, "px", 0, [](Obj *, uint32_t *a) { return Answer(a[1], M(mTarget0), 5); });
    catalog.Set(12, "p", 0xab01u);
    catalog.Set(14, "p", 0, [](Obj *, uint32_t *) { return Draw(4) ? P(&gProducts[1 + Draw(4)].own) : 0u; });
    for (unsigned slot : {15u, 28u, 44u, 51u, 69u, 74u}) catalog.Set(slot, "p", 0xab00u);

    Obj &lots = F(kLots);
    lots.Set(5, 0, 0x55u);
    lots.Set(11, "xx", 0, [](Obj *, uint32_t *a) {
        LogString(a[0]);
        Write(a[0], Draw(2) ? "lot000000123.package" : "l1");
        *At<int32_t>(a[1]) = int32_t(Draw(200));
        return 0x1111u;
    });
    lots.Set(12, "xdx", 0, [](Obj *, uint32_t *a) {
        LogString(a[0]);
        LogString(a[2]);
        const std::string name = "character_" + std::to_string(a[1]) + "_of_" + At<const cRZString>(a[0])->mString;
        Write(a[2], name.c_str());
        return 0x1212u;
    });

    F(kDefinitions).Set(26, "px", 0, [](Obj *, uint32_t *a) { return FindDefinitions(a[1]); });
    F(kDefinitions).Set(27, "p", 0xab01u);
    F(kDefinitions).Set(55, "dx", 0, [](Obj *, uint32_t *a) { return FindDefinitions(a[1]); });
    F(kObjects).Set(21, 0, 0x2121u);
    F(kObjects).Set(23, "d", 0x2323u);
    F(kNeighborhood).Set(43, "d", 0x4343u);
    F(kOccupants).Set(8, "p", 0x88u);
    for (unsigned i = 0; i < 6; ++i) {
        const unsigned master = rng() % 8;
        M(mSelector0 + i).Set(27, 0, master < 6 ? &M(mSelector0 + master) : nullptr);
        M(mSelector0 + i).Set(28, 0, 0x28000000u + i);
    }
}

inline void BuildPackages(std::mt19937 &rng)
{
    for (unsigned i = 0; i < 6; ++i) SetPackageSlots(M(mSource0 + i)), SetPackageSlots(M(mTarget0 + i));
    M(mMapper).Set(3, 0, &M(mTranslation));
    M(mMapper).Set(4, "dd", 0x44u);
    M(mFactory).Set(3, "pdxdd", 0, [](Obj *, uint32_t *a) { return Answer(a[2], M(mDefinition), 5); });
    M(mRecord).Set(6, 0, 0xab01u);
    M(mDefinition).Set(3, "d", uint32_t(rng() % 5000));
}

// The pictures: their sizes and bounds, the colour type handed out in the caller's own two words.
inline void BuildPictures(std::mt19937 &rng)
{
    LotNameString()->mString.assign(kFiles[rng() % 5]);
    M(mLot).Set(4, 0, &M(mBaseLot));
    M(mLot).Set(8, 0, LotNameString());
    M(mFrameResource).Set(4, "dx", 0, [](Obj *, uint32_t *a) { return Fill(a[1], M(mFrame)), 0xab00u; });
    for (unsigned i : {unsigned(mCanvas), unsigned(mFrame), unsigned(mPicture)}) {
        Obj &image = M(i);
        image.Set(3, "dddd", 0, [](Obj *, uint32_t *) { return Bool(); });
        image.Set(6, "d", 0, [](Obj *, uint32_t *) { return Bool(4); });
        image.Set(7, "d", 0xab01u);
        image.Set(9, 0, 0x100u + i);
        image.Set(10, 0, 0x200u + i);
        image.Set(12, 0, &image.value[4]); // a rectangle inside the fake
        image.Set(15, "x", 0, [](Obj *self, uint32_t *a) {
            At<uint32_t>(a[0])[0] = self->id;
            At<uint32_t>(a[0])[1] = 0x20;
            return a[0];
        });
        image.Set(29, "pppp", 0xab01u);
    }
    M(mContext).Set(17, "p", 0x17u);
    M(mContext).Set(21, "d", 0x21u);
    M(mContext).Set(22, "d", 0x22u);
    M(mContext).Set(24, "x", 0, [](Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 0x24u; }); // a byte
    M(mContext).Set(39, "ppp", 0x39u);
    M(mImages).Set(6, "xdpd", 0, [](Obj *, uint32_t *a) { return Ev(a[0] == P(gFile)), Bool(); });
}

inline void BuildWorld(uint32_t seed)
{
    std::mt19937 rng(seed * 2654435761u + 11);
    svcfx::ResetAll();
    for (unsigned i = 0; i < kMore; ++i) {
        gMore[i].Reset(300 + i);
        svcfx::AddRange(&gMore[i], sizeof(Obj), 0x79000000u + (i << 16));
    }
    gWorld = {};
    for (bool *there : {&gWorld.worldDb, &gWorld.catalog, &gWorld.terrain, &gWorld.roofs, &gWorld.partitions, &gWorld.neighborhood,
                        &gWorld.definitions, &gWorld.occupants, &gWorld.materials, &gWorld.ui, &gWorld.thumbnails})
        *there = rng() % 8 != 0;
    gWorld.failures = rng() % 2 == 0;
    gWorld.filled = rng() % 3 == 0;
    BuildServices(rng);
    BuildCatalogues(rng);
    BuildPackages(rng);
    BuildPictures(rng);
    for (unsigned i = 0; i < 5; ++i) {
        gProducts[i].Reset(i, i ? kObjectProduct : ProductKind(rng() % 7), rng);
        svcfx::AddRange(&gProducts[i], sizeof(Product), 0x71000000u + (i << 16));
    }
    gFile = nullptr;
}

// The cache cells: empty, or holding their services.
constexpr uint32_t kFrameworkCell = 0x10c9378;
struct CellFake {
    uint32_t cell;
    unsigned fake;
};
constexpr CellFake kCells[] = {
    {svcfx::kAppCell, kGlobals}, {0x10faf6c, kPersist}, {0x10faf7c, kMaterials}, {0x10faf80, kRegistry}, {0x10cc458, kSceneGraph},
    {0x10cc8ec, kCas},           {0x10cc45c, kWorld},   {0x10cc298, kWorld},     {0x10cc2d4, kCatalog},
};
inline void SetCells()
{
    *GameAddress<void *>(kFrameworkCell) = &F(kFramework);
    for (const CellFake &c : kCells) {
        const bool there = c.fake == kWorld ? gWorld.worldDb : c.fake == kMaterials ? gWorld.materials : c.fake != kCatalog || gWorld.catalog;
        *GameAddress<void *>(c.cell) = gWorld.filled && there ? &F(c.fake) : nullptr;
    }
}

// ---- a service per case ----

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}
template <class R, class... A> R Content(Sys *service, unsigned slot, A... a)
{
    return Slot<R>(reinterpret_cast<uint8_t *>(service) + 0x20, slot, a...);
}

struct Case {
    difftest::Context &ctx;
    Sys *service;
    bool ours;
    Blob log;
    // The helper at `rva`: the original, or its hook's adapter. A result in al is a bool on both sides.
    template <class R, class... Args, class... A> R Call(uint32_t rva, R(__fastcall *adapter)(Sys *, void *, Args...), A... a)
    {
        auto fn = ours ? adapter : ctx.Original<R(__fastcall *)(Sys *, void *, Args...)>(rva);
        return fn(service, nullptr, a...);
    }
};

inline void DumpText(Blob &b, const cRZString &text)
{
    b.push_back(uint32_t(text.mString.size()));
    for (char c : text.mString) b.push_back(uint8_t(c));
}
template <class Strings> void DumpTexts(Blob &b, const Strings &texts)
{
    b.push_back(uint32_t(texts.size()));
    b.push_back(uint32_t(texts.capacity()));
    for (const ContentString &text : texts) DumpText(b, text.s);
}
inline void DumpRecord(Blob &b, const ContentRecord &r)
{
    b.push_back(r.mType);
    for (uint32_t w : r.mKey) b.push_back(w);
    for (const ContentString *text : {&r.mVersion, &r.mText38, &r.mDescription, &r.mPackagePath}) DumpText(b, text->s);
    b.push_back(svcfx::Norm(P(r.mResource.Get())));
    for (uint32_t w : {r.mFileSize, r.mPartKey.type, r.mPartKey.group, r.mPartKey.instance, r.mPartKey.resource}) b.push_back(w);
}
inline void DumpFile(Blob &b, const ContentImportFile &file)
{
    b.push_back(file.mType);
    for (uint32_t w : file.mKey) b.push_back(w);
    for (const ContentString *text : {&file.mVersion, &file.mSourceName, &file.mFileName}) DumpText(b, text->s);
    b.push_back(file.mLength);
}
inline void DumpService(Blob &b, const Sys &service)
{
    DumpText(b, service.mDownloadsPath.s);
    DumpTexts(b, service.mWrittenFiles);
    DumpText(b, service.mXmlPath.s);
    DumpTexts(b, service.mPackageFiles);
    b.push_back(service.mCurrent != nullptr);
    b.push_back(service.mSimCatalogsChanged);
    b.push_back(uint32_t(service.mRecords.size()));
    b.push_back(uint32_t(service.mRecords.capacity()));
    for (const ContentRecord &r : service.mRecords) DumpRecord(b, r);
}
inline void DumpImports(Blob &b, const ContentImports &imports)
{
    for (const ContentImport &i : imports) {
        DumpText(b, i.mSourceName.s);
        DumpText(b, i.mTargetName.s);
        b.push_back(svcfx::Norm(P(i.mSource.Get())));
        b.push_back(svcfx::Norm(P(i.mTarget.Get())));
        b.push_back(i.mType);
    }
}

struct Fixture {
    difftest::Context &ctx;
    svcfx::AllocatorScope allocator;
    CustomContentNames names{ctx};
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)}, gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
    shape::StandIn server{0x9c5a89, &GetCachedMessageServer, &StandServer};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    shape::StandIn remove{0x1c2e25, &PathDelete, &StandRemoveFile};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandAppOption};
    shape::StandIn exists{0x1c1242, &cRZFile::PathExists, &StandPathExists};
    shape::StandIn walls{0x7ef590, &worldcatalog::AnyWallUses, &StandAnyWallUses};
    shape::StandIn fileName{0x1c7ef4, const_cast<uint8_t *>(&cRZFileName_ConstructorPath), &StandFileName};
    shape::StandIn file{0x1c0c07, const_cast<uint8_t *>(&cRZFile_StringConstructor), &StandFile};

    explicit Fixture(difftest::Context &context) : ctx(context)
    {
        char flag[4];
        svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", flag, sizeof(flag)) != 0;
        globals.SetWord(kFrameworkCell, 0);
        for (const CellFake &c : kCells) globals.SetWord(c.cell, 0);
    }

    // Runs `body(case, rng)` on a service of each side per seed; rng gives both the same case.
    template <class Body> void Run(const char *name, uint32_t seeds, Body body)
    {
        for (uint32_t seed = 1; seed <= seeds; ++seed) {
            Blob logs[2];
            for (int side = 0; side < 2; ++side) {
                if (svcfx::gTrace) fprintf(stderr, "%s seed %u side %d\n", name, seed, side);
                BuildWorld(seed);
                logs[side] = RunSide(seed, side == 1, body);
                svcfx::gRanges.clear();
            }
            if (!svcfx::Same(ctx, logs[0], logs[1], name, seed)) return;
        }
    }

private:
    template <class Body> Blob RunSide(uint32_t seed, bool ours, Body &body)
    {
        void *const memory = ::operator new(sizeof(Sys));
        std::memset(memory, 0, sizeof(Sys));
        if (ours) Adapters::Construct(memory, nullptr);
        else ctx.Original<void *(__thiscall *)(void *)>(0x38e0a0)(memory);
        svcfx::AddRange(memory, sizeof(Sys), 0x7d000000);
        Case c{ctx, static_cast<Sys *>(memory), ours, {}};
        Slot<uint32_t>(memory, 1);
        c.service->mDownloadsPath.s.mString.assign(kDirectories[seed % 2]);
        c.service->mRegistry.Assign(static_cast<cITSContentRegistry *>(static_cast<void *>(&F(kRegistry))));
        c.service->mPersist.Assign(static_cast<cITSPersistSystem *>(static_cast<void *>(&F(kPersist))));
        c.service->mLot = static_cast<cITSLotInfo *>(static_cast<void *>(&M(mLot)));
        SetCells();
        gRng.seed(seed * 1000 + 17);
        std::mt19937 rng(seed * 31 + 5);
        svcfx::gEv.clear();
        body(c, rng);
        DumpService(c.log, *c.service);
        Slot<uint32_t>(memory, 2); // destroys it
        c.log.insert(c.log.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        svcfx::CaptureFakes(c.log);
        for (const Obj &o : gMore) c.log.push_back(uint32_t(o.refs));
        for (const Product &p : gProducts) c.log.push_back(uint32_t(p.unknown.refs));
        return std::move(c.log);
    }
};

// ---- cases ----

inline cIContentProduct *TheProduct(unsigned i = 0)
{
    return static_cast<cIContentProduct *>(static_cast<void *>(&gProducts[i].content));
}
inline cIGZPersistDBSegment *Package(unsigned i) { return static_cast<cIGZPersistDBSegment *>(static_cast<void *>(&M(i))); }

inline ContentImports MakeImports(std::mt19937 &rng, bool lot)
{
    ContentImports imports;
    const unsigned n = rng() % 5;
    if (lot && rng() % 8) imports.emplace_back(ContentString(kFiles[rng() % 5]), kContentLot);
    if (lot && rng() % 3) imports.emplace_back(ContentString(kFiles[rng() % 5]), kContentFamily);
    for (unsigned i = 0; i < n; ++i) {
        const uint32_t type = lot ? (rng() % 9 ? uint32_t(kContentPerson) : uint32_t(rng() % 5)) : uint32_t(rng() % 30);
        imports.emplace_back(ContentString(kFiles[rng() % 5]), type);
    }
    if (rng() % 4 == 0) std::reverse(imports.begin(), imports.end());
    return imports;
}
// The packages as OpenSources leaves them (now and then one that is not open), and targets when asked for.
inline void OpenAll(ContentImports &imports, std::mt19937 &rng, bool targets)
{
    for (unsigned i = 0; i < imports.size(); ++i) {
        if (rng() % 12) imports[i].mSource.Assign(Package(mSource0 + i % 6));
        if (targets && rng() % 6) imports[i].mTarget.Assign(Package(mTarget0 + i % 6));
        if (rng() % 3 == 0) imports[i].mTargetName.s.mString.assign("renamed.package");
    }
}

} // namespace ccs1_test
