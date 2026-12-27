// Differential tests for cTSUIThumbnailService, slice 2 (lane 261222zv, src/ui/cTSUIThumbnailService.h): construction, the
// slots 40..63 of its +8 face, DoMessage, Import, the two package helpers and the key filter they use. One DIFF_TEST per
// function, original against ours, in the world of tests/ui_thumbnail_service_fx.h (tests/ui_thumbnail_service_slice1.cpp
// says how it works: recording fakes, the +8 vtable replaced by a recording face, the private helpers run for real).
//
// A catalogue product is laid out by hand as the game's are: a material face and one face of its own, each with a virtual
// base table that leads to its cIGZUnknown, its material face, its identity and its wall part. It answers one interface.
//
// Stood in for on both sides besides slice 1's (each verified by its own tests): cRZFileName's constructor from a path
// 0x1c7ef4 (it asks Windows for the current directory), the application's option lists 0x1d0c60, the path builder 0xc0b429,
// and the directory functions 0x1c5031, 0x1c628f and 0x1c5fa0.
//
// Narrowings. The fakes always hand out the pointers these originals dereference without a check:
// - 0x725cb2, 0x72bb88, 0x72c0fd, 0x72c3cb: the persist system. 0x725cb2 also the neighbourhood manager, 0x72bb88 the game
//   state controller. These functions run once the game's services do.
// - 0x726dc2: the neighbourhood info's persist resource, the persist system, and its resource manager; 0x72c4a1: the last.
// - 0x726b27: no thumbnail factory for the image type 0x856ddbac. With one, the original calls the drawn buffer as an
//   image resource. Init (0x72ad5e) registers 18 factories, none of them for that type.
// - 0x72639e: the two byte counts (+0x28, +0x2c) are not compared: 0x7255c4 leaves them as the new block came (its own test
//   shows that with three fills) and Init sets them.
// - 0x728316, 0x728d95, 0x72b01f: a product's faces, whatever interface it answers to.
#include "ui_thumbnail_service_fx.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFileName.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "ui/cTSUIThumbnailServiceKeyFilter.h"
#include "vt_pairs.h"

namespace {

using thumbsvc::KeyFilterByGroups;

template <unsigned Face> const void *ThumbnailServiceVTable()
{
    static void *const table = [] {
        alignas(8) static uint8_t storage[sizeof(cTSUIThumbnailService)];
        ::new (static_cast<void *>(storage)) cTSUIThumbnailService;
        void *vtable;
        std::memcpy(&vtable, storage + Face, sizeof vtable);
        return vtable;
    }();
    return table;
}
const void *KeyFilterVTable()
{
    static void *const table = [] {
        alignas(8) static uint8_t storage[sizeof(KeyFilterByGroups)];
        ::new (static_cast<void *>(storage)) KeyFilterByGroups;
        void *vtable;
        std::memcpy(&vtable, storage, sizeof vtable);
        return vtable;
    }();
    return table;
}
const vtpair::Entry kThumbnailServiceVtPairs[] = {
    {"cTSUIThumbnailService@cTSUIService", cTSUIThumbnailService::kVTable, &ThumbnailServiceVTable<0>},
    {"cTSUIThumbnailService@cITSUIThumbnailService", cTSUIThumbnailService::kThumbnailVTable, &ThumbnailServiceVTable<8>},
    {"cTSUIThumbnailService@cIGZMessageTarget2", cTSUIThumbnailService::kMessageVTable, &ThumbnailServiceVTable<12>},
    {"cTSUIThumbnailService@cITSDataContainer", cTSUIThumbnailService::kDataVTable, &ThumbnailServiceVTable<16>},
    {"KeyFilterByGroups", KeyFilterByGroups::kVTable, &KeyFilterVTable},
};
REGISTER_VT_PAIRS(kThumbnailServiceVtPairs);

// ---- stand-ins ----

// The path taken apart at its last separator and its last dot.
cRZFileName *__fastcall StandFileName(cRZFileName *self, void *, const cRZString *path)
{
    const std::string &text = path->mString;
    Note("cRZFileName", TextHash(text));
    const size_t slash = text.find_last_of("\\/"), start = slash == std::string::npos ? 0 : slash + 1;
    const size_t dot = text.find('.', start), end = dot == std::string::npos ? text.size() : dot;
    const size_t drive = text.size() > 1 && text[1] == ':' ? 2 : 0;
    self->mDrive.Construct(text.substr(0, drive).c_str());
    self->mDir.Construct(text.substr(drive, start - drive).c_str());
    self->mName.Construct(text.substr(start, end - start).c_str());
    self->mExt.Construct(text.substr(end).c_str());
    self->mFull.Construct(text.c_str());
    return self;
}
bool __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    static const char *const names[] = {"C:\\Saves\\Thumbnails\\ObjectThumbnails.package", "C:\\Saves\\Thumbnails\\Other.package",
                                        "D:\\a.package"};
    Note("GetAppOptionList", {id, a, b, uint32_t(mask)});
    for (uint32_t n = gW.script() % 3; n; --n)
        static_cast<GZStringList *>(list)->push_back(GZString(names[gW.script() % 3]));
    return true;
}
bool __cdecl StandThumbnailsPath(const cIGZString *name, cIGZString *out, bool userData, int32_t mask)
{
    Note("BuildNeighborhoodThumbnailsPath", {TextHash(name->ToChar()), userData, uint32_t(mask)});
    out->FromChar((std::string("C:\\Saves\\") + name->ToChar() + "\\Thumbnails\\").c_str());
    return true;
}
uint32_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Note("EnsureDirectory", TextHash(path->mString));
    return gW.Truth(50);
}
uint32_t __cdecl StandPrepareTree(const cRZString *path, uint32_t mask, uint32_t enable)
{
    Note("PrepareTreeForDelete", {TextHash(path->mString), mask, enable & 0xff});
    return gW.Truth(50);
}
uint32_t __cdecl StandRemoveDirectory(const cRZString *path, uint32_t recursive)
{
    Note("RemoveDirectoryPath", {TextHash(path->mString), recursive & 0xff});
    return gW.Truth(50);
}

struct FileStands {
    shape::StandIn fileName{0x1c7ef4, const_cast<uint8_t *>(&cRZFileName_ConstructorPath), &StandFileName};
    shape::StandIn options{0x1d0c60, &appinit::GetAppOptionList, &StandOptionList};
    shape::StandIn path{0xc0b429, &BuildNeighborhoodThumbnailsPath, &StandThumbnailsPath};
    shape::StandIn ensure{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};
    shape::StandIn prepare{0x1c628f, &PrepareTreeForDelete, &StandPrepareTree};
    shape::StandIn remove{0x1c5fa0, &RemoveDirectoryPath, &StandRemoveDirectory};
};

// ---- products ----

constexpr uint32_t kPattern = 0xe9da450e, kTerrainPaint = 0x8b8d69b7, kDeck = 0x2acd1426, kDecoration = 0x2c649910;

struct ProductKind {
    uint32_t iid;
    uint32_t types[2]; // the pictures it may show
};
const ProductKind kKinds[] = {
    {0x69da3f9f, {}},                                                   // object
    {kPattern, {Service::kFloorPatternType, Service::kWallPatternType}},
    {0x8b968389, {}},                                                   // terrain sculpting brush
    {kTerrainPaint, {Service::kTerrainPaintType}},
    {0xaad51b06, {Service::kFenceType}},
    {0x0b4ce79b, {Service::kFenceArchType}},
    {kDeck, {Service::kDeckFoundationType}},
    {0x5036a9c9, {Service::kAwningType}},
    {0x2b394006, {Service::kModularStairsType}},
    {0x09da4246, {}},                                                   // wall
    {0x8b79864b, {Service::kRoofType}},
    {0xcbd7624f, {Service::kRoofPatternType}},
    {0x4b5f3733, {Service::kFireplaceType}},
    {0xec716b82, {}},                                                   // user tool
    {kDecoration, {Service::kNeighborhoodObjectType}},
    {0x12345678, {}},                                                   // nothing the service knows
};

void *BuildProduct()
{
    static const char *const names[] = {"floor_wood", "Wall Brick", ""};
    static const uint32_t keys[] = {0, 1, 0x7fffffff, 0x80000001, 0xffffffff, 0x1234};
    const ProductKind &kind = kKinds[gW.Below(uint32_t(std::size(kKinds)))];
    gW.productIid = kind.iid;
    drawfx::AddRange(&gW.materialFace, sizeof(ProductFace), 0x74000000);
    drawfx::AddRange(&gW.ownFace, sizeof(ProductFace), 0x75000000);
    gW.materialFace = {};
    gW.ownFace = {};
    gW.productUnknown.Reset<kUnknown>(276);
    gW.productUnknown.On(0, [](Fake &self, const uint32_t *a) {
        if (a[0] != gW.productIid) return 0xab00u;
        ++self.refs;
        void *const face = &gW.ownFace;
        std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &face, sizeof(face));
        return 0xab01u;
    });
    gW.productMaterial.Reset<kProduct>(277);
    gW.productMaterial.On(25, gW.product.handler[25]);
    gW.productMaterial.Embed(&gW.materialFace);
    gW.materialFace.Base(kUnknownBase, &gW.productUnknown);
    gW.productOwn.Reset<kProductOwn>(278);
    gW.productOwn.Embed(&gW.ownFace);
    gW.ownFace.Base(kUnknownBase, &gW.productUnknown);
    gW.ownFace.Base(kMaterialFaceBase, &gW.materialFace);
    gW.ownFace.Base(kIdentityBase, &gW.productIdentity);
    gW.ownFace.Base(kEntryBase, &gW.productEntry);
    gW.productOwn.On(1, [](Fake &self, const uint32_t *) { return self.ret[1]; });
    gW.productOwn.Returns(1, gW.Or(gW.selector, 10));
    gW.productOwn.Returns(4, gW.Of(keys));
    gW.productOwn.Returns(6, kind.iid == kPattern ? 1 + gW.Below(3) : gW.Of(keys));
    gW.productOwn.Returns(7, kind.iid == kDecoration ? 2 + gW.Below(3) : gW.Of(keys));
    gW.productOwn.Returns(13, kind.iid == kDeck ? 4 + gW.Below(3) : gW.Of(keys));
    gW.productIdentity.Reset<kProductIdentity>(279);
    gW.productIdentity.On(2, [](Fake &self, const uint32_t *) { return self.ret[2]; });
    gW.productIdentity.Returns(2, gW.Of(keys));
    if (kind.iid == kPattern || kind.iid == kTerrainPaint) gW.productIdentity.Returns(2, names[gW.Below(3)]);
    gW.productEntry.Reset<kProductEntry>(280);
    gW.productEntry.Returns(23, gW.Of(keys));
    gW.productEntry.Returns(41, gW.Below(4));

    for (const uint32_t type : kind.types)
        if (type) gW.service()->mFactories[type] = reinterpret_cast<cITSUIThumbnailFactory *>(&gW.factory[gW.Below(4)]);
    return gW.Chance(4) ? nullptr : &gW.materialFace;
}

// ---- keys and pictures ----

cGZPersistResourceKey PartialKey()
{
    cGZPersistResourceKey key = RandomKey();
    if (gW.Chance(30)) key.type = 0;
    if (gW.Chance(30)) key.group = 0;
    return key;
}
void AddFactory(uint32_t type) { gW.service()->mFactories[type] = reinterpret_cast<cITSUIThumbnailFactory *>(&gW.factory[1]); }
// A picture as the interface asked for. No buffer of the game answers for the image resource; these sometimes do, to show
// what would happen then.
uint32_t GivePicture(uint32_t iid, uint32_t out)
{
    return iid == cIGZPersistBufferResource::kIid ? GiveIf(50, out, gW.imageResource) : GiveIf(60, out, NextBuffer());
}
void *Lot() { return gW.Or(gW.lot, 25); }
void *Neighborhood() { return gW.Or(gW.neighborhood, 5); }
void *Properties() { return gW.Or(gW.properties, 40); }

// The definition's fields: 0x32 is the state its package has a picture of, 0xcc its default state.
void AnswerStates()
{
    gW.definition.value[3] = gW.Below(3);
    gW.definition.value[4] = gW.Below(3);
    gW.definition.On(3, [](Fake &self, const uint32_t *a) {
        return a[0] == 0x32 ? self.value[3] : a[0] == 0xcc ? self.value[4] : 0x5e5e0000u;
    });
}

// ---- a new service ----

void NoteBuilt(const Service &s, vtpair::Side side)
{
    static constexpr uint32_t faces[][2] = {
        {0, Service::kVTable}, {8, Service::kThumbnailVTable}, {0xc, Service::kMessageVTable}, {0x10, Service::kDataVTable}};
    for (const auto &[offset, table] : faces)
        Note("table", {offset, vtpair::IsTableOf(vtpair::WordAt(&s, offset), side, table)});
    Note("mRefCount", uint32_t(s.mRefCount));
    Note("pointers", {Ptr(s.mContext.Get()), Ptr(s.mUnidentified48.Get())});
    Note("cached bytes", {s.mCachedBytes, s.mMaxCachedBytes});
    Note("sizes", {uint32_t(s.mCache.size()), uint32_t(s.mSimGroups.size()), uint32_t(s.mFamilyGroups.size()),
                   uint32_t(s.mNeighborhoodImages.size()), uint32_t(s.mFactories.size())});
    for (const uint32_t id : s.mMessageIds) Note("message", id);
    Note("groups", {s.mObjectGroup, s.mProductGroup, s.mRecoloredObjectGroup, s.mDefaultGroup, s.mNeighborhoodObjectGroup});
    Note("flag", s.mEnlargesSmallPictures);
}

} // namespace

// ---- construction ----

DIFF_TEST(ThumbnailService_Constructor, 0x7255c4)
{
    using Fn = Method<>;
    Stands stands;
    const auto side = [&](Fn fn, uint8_t fill, vtpair::Side which) {
        return drawfx::Side([] {}, [&] {
            std::memset(gW.memory, fill, sizeof(gW.memory));
            Note("result", fn(gW.memory) == shape::P(gW.memory));
            NoteBuilt(*gW.service(), which);
            ctx.Original<void(__thiscall *)(void *)>(0x725791)(gW.memory);
        });
    };
    for (const uint8_t fill : {uint8_t(0), uint8_t(0x5e), uint8_t(0xff)}) {
        const auto original = side(ctx.Original<Fn>(0x7255c4), fill, vtpair::Side::Original);
        const auto ours = side(reinterpret_cast<Fn>(Adapter(&A::Construct)), fill, vtpair::Side::Ours);
        if (!drawfx::Same(ctx, original.first, ours.first, "Constructor", fill, ours.second)) return;
    }
}

DIFF_TEST(ThumbnailService_Create, 0x72639e)
{
    using Fn = void *(__cdecl *)();
    Stands stands;
    const auto side = [&](Fn fn, vtpair::Side which) {
        return drawfx::Side([] {}, [&] {
            auto *const service = static_cast<Service *>(static_cast<cITSUIThumbnailService *>(fn()));
            service->mCachedBytes = service->mMaxCachedBytes = 0; // left as the block came
            NoteBuilt(*service, which);
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x725935)(service, 1);
        });
    };
    const auto original = side(ctx.Original<Fn>(0x72639e), vtpair::Side::Original);
    const auto ours = side(reinterpret_cast<Fn>(Adapter(&Service::Create)), vtpair::Side::Ours);
    drawfx::Same(ctx, original.first, ours.first, "Create", 0, ours.second);
}

DIFF_TEST(ThumbnailService_Destructor, 0x725791)
{
    using Fn = void(__thiscall *)(void *);
    Stands stands;
    const auto side = [&](Fn fn, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side([&] { Build(ctx, cells, seed, 0); }, [&] {
            gW.service()->mUnidentified48 = reinterpret_cast<cIGZUnknown *>(&gW.scene);
            fn(gW.memory);
            for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
            gPrefix.reset();
        });
    };
    for (uint32_t seed = 0; seed < 100; ++seed) {
        const auto original = side(ctx.Original<Fn>(0x725791), seed);
        const auto ours = side(reinterpret_cast<Fn>(Adapter(&A::Destruct)), seed);
        if (!drawfx::Same(ctx, original.first, ours.first, "Destructor", seed, ours.second)) return;
    }
}

// ---- products ----

DIFF_TEST(ThumbnailService_GetScaledProductThumbnail, 0x728316)
{
    using Fn = Method<void *, U, U, U, void **, U>;
    Compare<Fn>(ctx, "GetScaledProductThumbnail", 0x728316, Adapter(&A::GetScaledProductThumbnail), 0, [](Fn fn) {
        void *const product = BuildProduct();
        const U width = Side(), height = Side(), iid = Iid();
        NoteResult(fn(Face(), product, width, height, iid, &gW.out, gW.Flag()));
    }, 4000);
}

DIFF_TEST(ThumbnailService_GetProductThumbnail, 0x728d95)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetProductThumbnail", 0x728d95, Adapter(&A::GetProductThumbnail), 0, [](Fn fn) {
        void *const product = BuildProduct();
        NoteResult(fn(Face(), product, Iid(), &gW.out));
    }, 4000);
}

DIFF_TEST(ThumbnailService_RemoveProductThumbnail, 0x72b01f)
{
    using Fn = Method<void *>;
    Compare<Fn>(ctx, "RemoveProductThumbnail", 0x72b01f, Adapter(&A::RemoveProductThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), BuildProduct())); }, 3000);
}

// ---- lots ----

DIFF_TEST(ThumbnailService_GetScaledLotThumbnail, 0x726c14)
{
    using Fn = Method<U, void *, U, U, U, void **>;
    Compare<Fn>(ctx, "GetScaledLotThumbnail", 0x726c14, Adapter(&A::GetScaledLotThumbnail), 0, [](Fn fn) {
        gW.face.On(44, [](Fake &, const uint32_t *a) { return GiveIf(80, a[3], NextBuffer()); });
        const U group = gW.Of(kGroups), width = Side(), height = Side();
        void *const lot = Lot();
        NoteResult(fn(Face(), group, lot, width, height, Iid(), &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetLotThumbnail, 0x726c81)
{
    using Fn = Method<U, void *, U, void **>;
    Compare<Fn>(ctx, "GetLotThumbnail", 0x726c81, Adapter(&A::GetLotThumbnail), 0, [](Fn fn) {
        gW.face.Returns(49, 0x35ca0002u);
        gW.face.On(46, [](Fake &, const uint32_t *) { return gW.Truth(7); });
        const U group = gW.Of(kGroups);
        void *const lot = Lot();
        NoteResult(fn(Face(), group, lot, Iid(), &gW.out));
    }, 300);
}

DIFF_TEST(ThumbnailService_GetScaledLotPicture, 0x726aba)
{
    using Fn = Method<const void *, void *, U, U, U, void **>;
    Compare<Fn>(ctx, "GetScaledLotPicture", 0x726aba, Adapter(&A::GetScaledLotPicture), 0, [](Fn fn) {
        gW.face.On(46, [](Fake &, const uint32_t *a) { return GiveIf(80, a[3], NextBuffer()); });
        const cGZPersistResourceKey key = RandomKey();
        const U width = Side(), height = Side();
        void *const lot = Lot();
        NoteResult(fn(Face(), &key, lot, width, height, Iid(), &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetLotPicture, 0x726b27)
{
    using Fn = Method<const void *, void *, U, void **>;
    Compare<Fn>(ctx, "GetLotPicture", 0x726b27, Adapter(&A::GetLotPicture), 0, [](Fn fn) {
        gW.imageResource.On(4, [](Fake &, const uint32_t *a) { return GivePicture(a[0], a[1]); });
        cGZPersistResourceKey key = RandomKey();
        if (gW.Chance(70)) key.type = Service::kImageType;
        void *const lot = Lot();
        NoteResult(fn(Face(), &key, lot, Iid(), &gW.out));
    }, 1500);
}

DIFF_TEST(ThumbnailService_StoreLotThumbnail, 0x72c6e1)
{
    using Fn = Method<U, void *, U, U>;
    Compare<Fn>(ctx, "StoreLotThumbnail", 0x72c6e1, Adapter(&A::StoreLotThumbnail), 0, [](Fn fn) {
        gW.face.On(48, [](Fake &, const uint32_t *) { return gW.Truth(50); });
        const U group = gW.args(), format = gW.args(), quality = gW.args();
        NoteResult(fn(Face(), group, Source(), format, quality));
    }, 50);
}

DIFF_TEST(ThumbnailService_StoreThumbnail, 0x72c4a1)
{
    using Fn = Method<const void *, void *, U, U>;
    Compare<Fn>(ctx, "StoreThumbnail", 0x72c4a1, Adapter(&A::StoreThumbnail), kNullServices, [](Fn fn) {
        cGZPersistResourceKey key = PartialKey();
        const U format = gW.args(), quality = gW.args();
        if (gW.Chance(50)) key.type = Service::kImageType;
        NoteResult(fn(Face(), &key, Source(), format, quality));
        Note("key", {key.type, key.group, key.instance, key.resource});
    }, 1500);
}

DIFF_TEST(ThumbnailService_EncodeLotPicture, 0x726d2a)
{
    using Fn = Method<U, U, U, U>;
    Compare<Fn>(ctx, "EncodeLotPicture", 0x726d2a, Adapter(&A::EncodeLotPicture), 0, [](Fn fn) {
        const U high = gW.Chance(80) ? gW.Below(256) : gW.args(), number = gW.Chance(80) ? gW.Below(64) : gW.args();
        const U first = gW.Flag();
        Note("instance", fn(Face(), high, number, first, gW.Flag()));
    }, 200);
}

DIFF_TEST(ThumbnailService_DecodeLotPicture, 0x725c48)
{
    using Fn = Method<U, U *, U *, U *, U *>;
    Compare<Fn>(ctx, "DecodeLotPicture", 0x725c48, Adapter(&A::DecodeLotPicture), 0, [](Fn fn) {
        const U instance = gW.Chance(60) ? 0x35ca0000u | gW.Below(0x10000) : gW.Chance(50) ? gW.Below(4) : gW.args();
        U parts[4] = {0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e};
        NoteResult(fn(Face(), instance, &parts[0], &parts[1], &parts[2], &parts[3]));
        Note("parts", {parts[0], parts[1], parts[2], parts[3]});
    }, 300);
}

// ---- neighbourhoods ----

DIFF_TEST(ThumbnailService_GetScaledNeighborhoodThumbnail, 0x726d58)
{
    using Fn = Method<void *, U, U, U, void **>;
    Compare<Fn>(ctx, "GetScaledNeighborhoodThumbnail", 0x726d58, Adapter(&A::GetScaledNeighborhoodThumbnail), 0, [](Fn fn) {
        gW.face.On(52, [](Fake &, const uint32_t *a) { return GiveIf(80, a[2], NextBuffer()); });
        const U width = Side(), height = Side();
        void *const info = Neighborhood();
        NoteResult(fn(Face(), info, width, height, Iid(), &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetNeighborhoodThumbnail, 0x726dc2)
{
    using Fn = Method<void *, U, void **>;
    FileStands files;
    Compare<Fn>(ctx, "GetNeighborhoodThumbnail", 0x726dc2, Adapter(&A::GetNeighborhoodThumbnail), kWithFrameWork, [](Fn fn) {
        gW.com.On(3, [](Fake &, const uint32_t *a) { return GiveIf(93, a[2], gW.directoryFiles); });
        gW.manager.On(34, [](Fake &, const uint32_t *a) { return GiveIf(90, a[1], gW.segment); });
        gW.manager.On(3, [](Fake &, const uint32_t *a) { return GiveIf(80, a[2], gW.imageResource); });
        void *const info = Neighborhood();
        NoteResult(fn(Face(), info, Iid(), &gW.out));
    }, 3000);
}

// ---- pictures by key ----

DIFF_TEST(ThumbnailService_GetDefaultThumbnail, 0x72641b)
{
    using Fn = Method<void *, U, U, U, void **>;
    Compare<Fn>(ctx, "GetDefaultThumbnail", 0x72641b, Adapter(&A::GetDefaultThumbnail), 0, [](Fn fn) {
        AddFactory(Service::kDefaultType);
        const U instance = gW.args(), resource = gW.Below(2) * 5;
        void *const properties = Properties();
        NoteResult(fn(Face(), properties, instance, resource, Iid(), &gW.out));
    }, 300);
}

DIFF_TEST(ThumbnailService_GetThumbnailWithProperties, 0x7263e8)
{
    using Fn = Method<void *, const void *, U, void **, U>;
    Compare<Fn>(ctx, "GetThumbnailWithProperties", 0x7263e8, Adapter(&A::GetThumbnailWithProperties), 0, [](Fn fn) {
        AddFactory(Service::kDefaultType);
        const cGZPersistResourceKey key = PartialKey();
        void *const properties = Properties();
        const U iid = Iid();
        NoteResult(fn(Face(), properties, &key, iid, &gW.out, gW.Flag()));
    });
}

DIFF_TEST(ThumbnailService_HasDefaultThumbnail, 0x72ac5a)
{
    using Fn = Method<U, U>;
    Compare<Fn>(ctx, "HasDefaultThumbnail", 0x72ac5a, Adapter(&A::HasDefaultThumbnail), 0, [](Fn fn) {
        const U instance = gW.args();
        NoteResult(fn(Face(), instance, gW.args()));
    }, 200);
}

DIFF_TEST(ThumbnailService_HasKeyThumbnail, 0x72ac35)
{
    using Fn = Method<const void *>;
    Compare<Fn>(ctx, "HasKeyThumbnail", 0x72ac35, Adapter(&A::HasKeyThumbnail), 0, [](Fn fn) {
        const cGZPersistResourceKey key = PartialKey();
        NoteResult(fn(Face(), &key));
    }, 200);
}

DIFF_TEST(ThumbnailService_RemoveKeyThumbnail, 0x72aee6)
{
    using Fn = Method<const void *>;
    Compare<Fn>(ctx, "RemoveKeyThumbnail", 0x72aee6, Adapter(&A::RemoveKeyThumbnail), 0, [](Fn fn) {
        const cGZPersistResourceKey key = PartialKey();
        NoteResult(fn(Face(), &key));
    }, 200);
}

DIFF_TEST(ThumbnailService_RemoveDefaultThumbnail, 0x72af0b)
{
    using Fn = Method<U, U>;
    Compare<Fn>(ctx, "RemoveDefaultThumbnail", 0x72af0b, Adapter(&A::RemoveDefaultThumbnail), 0, [](Fn fn) {
        const U instance = gW.args();
        NoteResult(fn(Face(), instance, gW.Below(2) * 5));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetResourceThumbnail, 0x7264ef)
{
    using Fn = Method<const void *, U, U, U, void **, U>;
    Compare<Fn>(ctx, "GetResourceThumbnail", 0x7264ef, Adapter(&A::GetResourceThumbnail), kNullServices, [](Fn fn) {
        static const uint32_t sides[] = {63, 64, 65, 128};
        Service &s = *gW.service();
        s.mEnlargesSmallPictures = gW.Chance(40);
        for (Fake &b : gW.buffer) SetBufferSize(b, gW.Of(sides), gW.Of(sides));
        cTSUIThumbnailCacheKey key = RandomCacheKey();
        if (!s.mCache.empty() && gW.Chance(40)) key = s.mCache.back().mKey;
        const U iid = Iid();
        NoteResult(fn(Face(), &key.mKey, key.mWidth, key.mHeight, iid, &gW.out, gW.Flag()));
    }, 3000);
}

DIFF_TEST(ThumbnailService_GetKeyThumbnail, 0x7267e1)
{
    using Fn = Method<const void *, U, void **>;
    Compare<Fn>(ctx, "GetKeyThumbnail", 0x7267e1, Adapter(&A::GetKeyThumbnail), kNullServices, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        NoteResult(fn(Face(), &key, Iid(), &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetScaledPrebuiltThumbnail, 0x72687c)
{
    using Fn = Method<void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledPrebuiltThumbnail", 0x72687c, Adapter(&A::GetScaledPrebuiltThumbnail), 0, [](Fn fn) {
        AnswerStates();
        gW.face.On(59, [](Fake &, const uint32_t *) { return gW.Truth(50); });
        void *const selector = Selector();
        const U width = Side(), height = Side(), iid = Iid(), state = State();
        NoteResult(fn(Face(), selector, width, height, iid, &gW.out, state, gW.Flag()));
    });
}

DIFF_TEST(ThumbnailService_GetPrebuiltThumbnail, 0x726931)
{
    using Fn = Method<void *, U, void **, U>;
    Compare<Fn>(ctx, "GetPrebuiltThumbnail", 0x726931, Adapter(&A::GetPrebuiltThumbnail), 0, [](Fn fn) {
        AnswerStates();
        gW.face.On(60, [](Fake &, const uint32_t *) { return gW.Truth(50); });
        void *const selector = Selector();
        const U iid = Iid();
        NoteResult(fn(Face(), selector, iid, &gW.out, State()));
    });
}

DIFF_TEST(ThumbnailService_GetCustomThumbnail, 0x7282e0)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetCustomThumbnail", 0x7282e0, Adapter(&A::GetCustomThumbnail), 0, [](Fn fn) {
        AddFactory(Service::kCustomType);
        void *const properties = Properties();
        NoteResult(fn(Face(), properties, Iid(), &gW.out));
    }, 200);
}

// ---- packages ----

DIFF_TEST(ThumbnailService_AdoptPackage, 0x72c0fd)
{
    using Fn = Method<U *, const cRZString *>;
    FileStands files;
    Compare<Fn>(ctx, "AdoptPackage", 0x72c0fd, Code(&Service::AdoptPackage), 0, [](Fn fn) {
        U group = gW.Of(kGroups);
        const cRZString path(gPath.c_str());
        NoteResult(fn(gW.memory, &group, &path));
        Note("group", group);
    }, 800);
}

DIFF_TEST(ThumbnailService_AdoptPackages, 0x72c3cb)
{
    using Fn = Method<U *, U>;
    FileStands files;
    Compare<Fn>(ctx, "AdoptPackages", 0x72c3cb, Code(&Service::AdoptPackages), 0, [](Fn fn) {
        U group = gW.Of(kGroups);
        NoteResult(fn(gW.memory, &group, gW.args()));
        Note("group", group);
    }, 300);
}

DIFF_TEST(ThumbnailService_DoMessage, 0x725cb2)
{
    using Fn = Method<void *>;
    FileStands files;
    Compare<Fn>(ctx, "DoMessage", 0x725cb2, Adapter(&A::DoMessage), 0, [](Fn fn) {
        static const uint32_t types[] = {0xc3, 0xc3, 0xc4, 0xc4, 0xc6, 0xcd, 0x2bea2063, 0x2f90ce2e, 0xc5, 0xc7, 0xcc};
        gW.sent.Returns(4, gW.Of(types));
        NoteResult(fn(static_cast<cIGZMessageTarget2 *>(gW.service()), gW.Or(gW.sent, 3)));
    }, 3000);
}

DIFF_TEST(ThumbnailService_Import, 0x72bb88)
{
    using Fn = Method<void *>;
    FileStands files;
    Compare<Fn>(ctx, "Import", 0x72bb88, Adapter(&A::Import), kWithController, [](Fn fn) {
        gW.controller.Returns(6, gW.Or(gW.neighborhood, 5));
        NoteResult(fn(static_cast<cITSDataContainer *>(gW.service()), gW.Or(gW.importContext, 5)));
    }, 1500);
}

// ---- the key filter ----

DIFF_TEST(ThumbnailService_KeyFilterIsKeyIncluded, 0x72bac7)
{
    using Fn = bool(__thiscall *)(void *, const void *);
    const Fn original = ctx.Original<Fn>(0x72bac7);
    const Fn ours = reinterpret_cast<Fn>(Adapter(&thumbsvc::KeyFilterByGroupsAdapters::IsKeyIncluded));
    std::mt19937 rng(7);
    const auto word = [&] { return rng() % 5 * 0x3fffffffu; };
    for (unsigned i = 0; i < 2000; ++i) {
        KeyFilterByGroups filter;
        for (uint32_t n = rng() % 4; n; --n) filter.mGroups.insert(word());
        const cGZPersistResourceKey key{word(), word(), word(), word()};
        ++ctx.cases;
        const bool x = original(&filter, &key), y = ours(&filter, &key);
        if (x != y) ctx.Fail("group %#x: original %u ours %u", key.group, x, y);
    }
}

DIFF_TEST(ThumbnailService_KeyFilterDeletingDestructor, 0x72590c)
{
    using Fn = Method<U>;
    Stands stands;
    const auto side = [&](Fn fn, uint32_t flags) {
        return drawfx::Side([] {}, [&] {
            auto *const filter = new KeyFilterByGroups;
            for (uint32_t group = 0; group < 3; ++group) filter->mGroups.insert(group);
            {
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const U result = fn(filter, flags);
                deletes.End();
                Note("result", result == shape::P(filter));
                Note("deletes", U(deletes.Count()));
                Note("freed", U(deletes.Deleted(filter)));
                if (flags & 1) Note("size", U(deletes.Is(deletes.Count() - 1, filter, sizeof(KeyFilterByGroups))));
            }
            if (!(flags & 1)) ::operator delete(filter);
        });
    };
    for (uint32_t flags = 0; flags < 4; ++flags) {
        const auto original = side(ctx.Original<Fn>(0x72590c), flags);
        const auto ours = side(reinterpret_cast<Fn>(Adapter(&thumbsvc::KeyFilterByGroupsAdapters::DeletingDestructor)), flags);
        if (!drawfx::Same(ctx, original.first, ours.first, "KeyFilterDeletingDestructor", flags, ours.second)) return;
    }
}
