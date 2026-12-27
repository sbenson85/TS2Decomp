// nTSUI::cAlbumManager's storytelling folders (src/ui/cAlbumManagerFolders.cpp): 0x60a6c4 CollectAlbumIds, 0x60abb4
// MoveAlbumsToNeighborhood, 0x60afac RenumberAlbums, 0x60c13b RenumberAlbum and 0x60bb0f RenameAlbumPictures, each with its
// own callees running for real above the file stand-ins. The three sides and the comparison: ui_album_manager_fixture.h.
//
// Narrowed: nothing.
#include "ui_album_manager_fixture.h"

#include "rz/GameAllocator.h"

#include <algorithm>
#include <cstdio>
#include <iterator>
#include <random>
#include <set>
#include <vector>

namespace album_folders_test {

using namespace album_fixture;

enum : unsigned {
    kFramework,
    kGlobals,
    kGameState,
    kHoodInfo,
    kNeighborhood,
    kFamilies,
    kFamily, // three
    kNeighborhoods = kFamily + 3,
    kHood, // three
    kCount = kHood + 3,
};
static_assert(kCount <= svcfx::kFakes);

constexpr uint32_t kHoodNumber = 0x4321;
constexpr uint32_t kFamilyAlbums[] = {0x12, 0, 0xabcdef01};

struct Draw : Files {
    bool hasHoodInfo = true;
    bool hasNeighborhood = true;
    bool movedBefore = false;
    bool hasFamilies = true;
    bool hasNeighborhoods = true;
    uint32_t familyCount = 0;
    uint32_t hoodCount = 0;
    uint32_t kinds[3] = {};
    uint32_t numbers[3] = {};
} gDraw;

cRZString gPrefixes[4]; // the current neighbourhood's, then the others'

uint32_t FamilyIds(Obj *, uint32_t *a)
{
    auto *const ids = reinterpret_cast<std::vector<int16_t, GZServiceAllocator<int16_t>> *>(uintptr_t(a[0]));
    Ev(uint32_t(ids->size()));
    for (uint32_t i = 0; i < gDraw.familyCount; ++i) ids->push_back(int16_t(i % 4 == 3 ? -1 : i % 4)); // -1: a family gone
    return 0;
}
uint32_t FamilyOf(Obj *, uint32_t *a) { return a[0] < 3 ? P(&F(kFamily + a[0])) : 0; }
uint32_t FirstHood(Obj *self, uint32_t *)
{
    self->value[0] = 0;
    return gDraw.hoodCount ? P(&F(kHood)) : 0;
}
uint32_t NextHood(Obj *self, uint32_t *) { return ++self->value[0] < gDraw.hoodCount ? P(&F(kHood + self->value[0])) : 0; }

void Configure()
{
    F(kGlobals).Set(6, "", If(gDraw.hasNeighborhood, kNeighborhood));
    F(kGlobals).Set(8, "", If(gDraw.hasNeighborhoods, kNeighborhoods));
    F(kGlobals).Set(9, "", If(gDraw.hasFamilies, kFamilies));
    F(kGlobals).Set(23, "", &F(kGameState));
    F(kGameState).Set(6, "", If(gDraw.hasHoodInfo, kHoodInfo));
    F(kHoodInfo).Set(8, "", &gPrefixes[0]);
    F(kHoodInfo).Set(12, "", kHoodNumber);
    F(kNeighborhood).Set(9, "", 0xabcd00u | uint32_t(gDraw.movedBefore));
    F(kNeighborhood).Set(10, "", 0u);
    F(kFamilies).Set(11, "d", 0, &FamilyOf);
    F(kFamilies).Set(19, "x", 0, &FamilyIds);
    for (unsigned i = 0; i < 3; ++i) {
        F(kFamily + i).Set(49, "d", kFamilyAlbums[i]);
        F(kHood + i).Set(8, "", &gPrefixes[1 + i]);
        F(kHood + i).Set(12, "", gDraw.numbers[i]);
        F(kHood + i).Set(18, "", gDraw.kinds[i]);
    }
    F(kNeighborhoods).Set(7, "", 0, &FirstHood);
    F(kNeighborhoods).Set(8, "", 0, &NextHood);
}

uint32_t AnyId(std::mt19937 &rng)
{
    const uint32_t ids[] = {0x12, kHoodNumber, 0xabcdef01, 0x34, 0x56};
    return ids[rng() % std::size(ids)];
}

// Pictures, albums and an album's text, with names that belong to the ids above, to others, and to none.
void DrawFiles(std::mt19937 &rng)
{
    char text[80];
    auto kind = [&] { return uint32_t(rng() % 6 ? dscan::kFile : dscan::kFolder); };
    static const char *const kImages[] = {"snapshot_%08x_%08x.jpg", "thumbnail_%08x_%08x.jpg", "Snapshot_%08X_%08X.jpg",
                                          "picture %x %x.jpg", "nsnapshot_%08x_%08x.jpg"};
    for (uint32_t i = rng() % 10; i > 0; --i) {
        const uint32_t id = AnyId(rng);
        std::snprintf(text, sizeof(text), kImages[rng() % 9 % 5], id, uint32_t(rng() % 3));
        gDraw.images.push_back({text, kind()});
    }
    for (uint32_t i = rng() % 5; i > 0; --i) {
        const uint32_t id = rng() % 6 ? AnyId(rng) : 0;
        std::snprintf(text, sizeof(text), rng() % 8 ? "webentry_%08x.album" : "a%x.xml", id);
        gDraw.albums.push_back({text, kind()});
    }
    static const char *const kParts[] = {"<ID>0x%08x</ID>",             "<id>0x%08X</id>", "snapshot_%08x_00000001.jpg",
                                         "SNAPSHOT_%08X_00000000.JPG", "thumbnail_%08x_00000002.jpg",
                                         "<LotID>0x%08x</LotID>"};
    for (uint32_t i = rng() % 8; i > 0; --i) {
        std::string line = rng() % 2 ? "  " : "";
        for (uint32_t part = rng() % 4; part > 0; --part) {
            std::snprintf(text, sizeof(text), kParts[rng() % std::size(kParts)], AnyId(rng));
            line += text;
        }
        gDraw.lines.push_back(line);
    }
    gDraw.exists = rng() % 5 ? 0xffffffffu : uint32_t(rng());
    gDraw.openFails = rng() % 6 == 0 ? uint32_t(rng()) : 0;
    gDraw.hasStorytellingPath = rng() % 8 != 0;
}

void DrawCase(std::mt19937 &rng)
{
    static const char *const kPrefixes[] = {"N002", "Tutorial", "TUTORIAL", "Tutorial2", "a prefix longer than the buffer"};
    gDraw = Draw{};
    gDraw.hasHoodInfo = rng() % 8 != 0;
    gDraw.hasNeighborhood = rng() % 10 != 0;
    gDraw.movedBefore = rng() % 6 == 0;
    gDraw.hasFamilies = rng() % 8 != 0;
    gDraw.hasNeighborhoods = rng() % 8 != 0;
    gDraw.familyCount = rng() % 7;
    gDraw.hoodCount = rng() % 4;
    for (uint32_t &kind : gDraw.kinds) kind = rng() % 4 ? 1 : rng() % 4;
    for (uint32_t &number : gDraw.numbers) number = AnyId(rng);
    for (cRZString &prefix : gPrefixes) {
        prefix.mString = kPrefixes[rng() % 9 % 5];
        prefix.mRefCount = 1;
    }
    DrawFiles(rng);
    Configure();
}

struct Image : World {
    Image()
    {
        gFiles = &gDraw;
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kSlot23Cache, &F(kGameState));
    }
};

void NoPreparation(cAlbumManager &, std::mt19937 &) {}

} // namespace album_folders_test

DIFF_TEST(AlbumManager_CollectAlbumIds, 0x60a6c4)
{
    using namespace album_folders_test;
    Image image;
    RunSides(ctx, "AlbumManager_CollectAlbumIds", 80, &DrawCase, &NoPreparation,
             [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
                 std::set<uint32_t> ids = {7, 0x4321, 99};
                 ALBUM_MEMBER(void, 0x60a6c4, CollectAlbumIds, &ids);
                 b.push_back(uint32_t(ids.size()));
                 b.insert(b.end(), ids.begin(), ids.end());
             });
}

DIFF_TEST(AlbumManager_MoveAlbumsToNeighborhood, 0x60abb4)
{
    using namespace album_folders_test;
    Image image;
    RunSides(ctx, "AlbumManager_MoveAlbumsToNeighborhood", 300, &DrawCase, &NoPreparation,
             [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &) {
                 ALBUM_MEMBER(void, 0x60abb4, MoveAlbumsToNeighborhood);
             });
}

DIFF_TEST(AlbumManager_RenumberAlbums, 0x60afac)
{
    using namespace album_folders_test;
    Image image;
    RunSides(ctx, "AlbumManager_RenumberAlbums", 200, &DrawCase, &NoPreparation,
             [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &) {
                 ALBUM_MEMBER(void, 0x60afac, RenumberAlbums);
             });
}

DIFF_TEST(AlbumManager_RenumberAlbum, 0x60c13b)
{
    using namespace album_folders_test;
    Image image;
    RunSides(ctx, "AlbumManager_RenumberAlbum", 300, &DrawCase, &NoPreparation,
             [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &) {
                 void *const info = rng() % 20 ? &F(kHood) : nullptr;
                 ALBUM_MEMBER(void, 0x60c13b, RenumberAlbum, info);
             });
}

DIFF_TEST(AlbumManager_RenameAlbumPictures, 0x60bb0f)
{
    using namespace album_folders_test;
    Image image;
    RunSides(ctx, "AlbumManager_RenameAlbumPictures", 500, &DrawCase, &NoPreparation,
             [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &) {
                 const cIGZString *const prefix = &gPrefixes[0];
                 const uint32_t oldId = AnyId(rng);
                 const uint32_t newId = AnyId(rng);
                 ALBUM_MEMBER(void, 0x60bb0f, RenameAlbumPictures, prefix, oldId, newId);
             });
}
