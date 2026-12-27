// nTSUI::cAlbumManager (src/ui/cAlbumManager.cpp): the constructor, the factory, the album, capture and import slots, and the
// file name helpers. DoMessage and ShowAlbum are in ui_album_manager_messages.cpp, the camera in ui_album_manager_camera.cpp,
// the storytelling folders in ui_album_manager_folders.cpp, the picture files in ui_album_manager_images.cpp, and
// LoadAlbumById (0x60aaac) in ui_tutorial_parser_album_loader.cpp. Each case of a member runs three sides on an object built
// from the same draw, in a world of recording fakes (tests/ts_services_fixture.h, ui_album_manager_fixture.h):
//   side 0: the original function on an object with the original vtables,
//   side 1: ours, through the hook's adapter, on an object with the original vtables (one the game built before the hooks),
//   side 2: ours through our own vtables (the game with our factory, and the standalone build).
// The free functions run the original and ours. Below the class everything that touches the disk, the string tables or a UI
// script is a stand-in on both sides: it logs its arguments as text and answers from the draw. Compared: results, that
// log with every call on a fake in order, the fakes' reference counts, the object's members, and the blocks left live.
//
// Narrowed:
// - 0x608881 (constructor) and 0x60a622 (Create): the capture mode and argument (+0xf0, +0xf4) are not compared; the original
//   leaves them unset (StartCapture writes them before anything reads them), ours zeroes them.
// - 0x60aff1 (StartCapture): only the low byte of each SetFlag call's value is compared: in the second the original passes
//   the byte IsFlagSet answered with the upper bytes of its own mode argument left in the word (the slot takes a flag).
// - 0x6094ae (CreateAlbum): a family always has a current lot; the original (0x609566) calls it without a check.
// - 0x60c38a (SaveAlbum): there is a current album (0x60c3aa reads it unchecked), and the file writer has its XML interface
//   (0x60c4cd uses the answer unchecked).
// - 0x60d70e (SelectContextAlbum) is compared by al only: what it leaves in eax is SelectAlbum's (0x60cb43) bool.
// - 0x608e6f (CreateEntry): CreateAlbum (0x6094ae) always succeeds here; the original uses the album without a check.
// - 0x60a85c (GetContextAlbumId, and through it 0x60d70e): there is always a current lot; the original reads its number
//   without a check once it has found the last one.

#include "ui_album_manager_fixture.h"

#include "app/ReportText.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZBuffer.h"
#include "ui/cAlbumManagerImages.h"

#include <cstdio>
#include <iterator>
#include <map>
#include <random>
#include <string>

namespace album_test {

using namespace album_fixture;

enum : unsigned {
    kFramework,
    kServer,
    kGlobals,
    kGameState,
    kHoodInfo,
    kSeason,
    kLot,
    kOldLot,
    kNeighborhood,
    kFamily,
    kAlbum,
    kNewAlbum,
    kEntryA,
    kEntryB,
    kFileWriter,
    kXml,
    kWindow,
    kNewWindow,
    kControls,
    kWinProc,
    kToolbar,
    kApp,
    kSystem,
    kItem,
    kCount,
    // The import cases have no window: they use those fakes for the context, its neighbourhood face and the segment.
    kContext = kWindow,
    kHood = kNewWindow,
    kSegment = kControls,
};
static_assert(kCount <= svcfx::kFakes);

// What the fakes and stand-ins answer, drawn per case.
struct Draw : Files {
    bool hasGameState = true;
    bool hasNeighborhood = true;
    bool hasOldLot = true;
    bool hasCurrentLot = true;
    bool hasFamily = true;
    bool hasSeason = true;
    bool createsAlbum = true;
    bool loadsAlbum = true;
    bool hasFileWriter = true;
    bool hasWinProc = true;
    bool loadsScript = true;
    bool hasFlag = false;
    bool hasToolbar = true;
    bool cachedSystems = true; // the persist and common systems' cells are filled
    bool hasHoodFace = true;
    bool hasSegment = true;
    bool dirty = false;
    uint32_t mode = 0;
    uint32_t kind = 0;
    uint32_t familyField0C = 0;
    uint32_t familyAlbumId = 0x77001122;
    int32_t lotNumber = 7;
    uint32_t albumId = 5;
    uint32_t style = 0;
    uint32_t entryCount = 0;
    uint32_t seconds = 0;
    std::map<uint32_t, uint32_t> mapped;
} gDraw;

appbase::cRZDate gDate(3, 14, 2006);
nTSUI::cIAlbum::KeywordList *gKeywords;

cRZString gHoodName, gHoodPrefix, gFamilyName, gLotName, gOldLotName;
cRZString gAlbumText[6], gEntryText[4];
std::string gSegmentPath;

// ---- the fakes' answers ----

uint32_t ClassObject(Obj *, uint32_t *a)
{
    unsigned fake = kCount;
    if (a[0] == 0x4c78b5de && gDraw.createsAlbum) fake = kNewAlbum;
    if (a[0] == 0x0c7e8d17 && gDraw.hasFileWriter) fake = kFileWriter;
    if (a[0] == 0x4c968065 && gDraw.hasWinProc) fake = kWinProc;
    if (fake == kCount) return 0xabcd00; // only al says whether it worked
    WriteOut(a[2], fake);
    return 0xabcd01;
}
uint32_t Service(Obj *, uint32_t *a)
{
    if (a[0] != 0x04fa845b) return 0; // only the message server is asked for here; the other services' cells are filled
    WriteOut(a[2], kServer);
    return 1;
}
uint32_t NotificationTarget(Obj *, uint32_t *a)
{
    Ev(a[0] - P(gObject));
    return 1;
}
uint32_t TextArgument(Obj *, uint32_t *a)
{
    EvChars(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 1;
}
uint32_t SetId(Obj *self, uint32_t *a) { return self->value[0] = a[0]; }
uint32_t GetId(Obj *self, uint32_t *) { return self->value[0]; }
uint32_t EntryAt(Obj *, uint32_t *a) { return a[0] % 3 == 1 ? 0 : P(&F(a[0] % 3 ? kEntryB : kEntryA)); }
uint32_t SetStream(Obj *, uint32_t *a)
{
    Ev(P(gOpenFile) == a[0]);
    return 0;
}
uint32_t XmlFace(Obj *, uint32_t *a)
{
    WriteOut(a[1], kXml);
    return 1;
}
uint32_t SetFlag(Obj *, uint32_t *a)
{
    Ev(a[1] & 0xff);
    return 0;
}
// Showing and hiding the window can call back into the manager: what it would answer then.
uint32_t NoteActive(Obj *, uint32_t *)
{
    Ev(gObject[offsetof(cAlbumManager, mCaptureActive)]);
    return 1;
}
uint32_t ShowDialog(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const cIGZString *>(uintptr_t(a[0])));
    EvText(reinterpret_cast<const cIGZString *>(uintptr_t(a[1])));
    return 0;
}
uint32_t ContextFace(Obj *, uint32_t *a)
{
    if (!gDraw.hasHoodFace) return 0xabcd00;
    WriteOut(a[1], kHood);
    return 1;
}
uint32_t ContextHeld(Obj *, uint32_t *a)
{
    if (!gDraw.hasSegment) return 0xabcd00;
    WriteOut(a[1], kSegment);
    return 1;
}
uint32_t MappedId(Obj *, uint32_t *a)
{
    const auto found = gDraw.mapped.find(a[0]);
    if (found == gDraw.mapped.end()) return 0xabcd00;
    *reinterpret_cast<uint32_t *>(uintptr_t(a[1])) = found->second;
    return 1;
}
uint32_t SegmentPath(Obj *, uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar(gSegmentPath.c_str());
    return 0;
}

void ConfigureFakes()
{
    ResetSide();
    F(kFramework).Set(3, "ddx", 0, &ClassObject);
    F(kFramework).Set(5, "ddx", 0, &Service);
    F(kFramework).Set(37, "", &F(kApp));
    F(kApp).Set(5, "", "The Sims 2, a name longer than the buffer");
    for (unsigned slot : {5, 6}) F(kServer).Set(slot, "xd", 0, &NotificationTarget);
    F(kGlobals).Set(6, "", If(gDraw.hasNeighborhood, kNeighborhood));
    F(kGlobals).Set(23, "", If(gDraw.hasGameState, kGameState));
    F(kGameState).Set(5, "", gDraw.mode);
    F(kGameState).Set(6, "", &F(kHoodInfo));
    F(kGameState).Set(7, "", If(gDraw.hasSeason, kSeason));
    F(kGameState).Set(9, "", If(gDraw.hasCurrentLot, kLot));
    F(kGameState).Set(16, "", If(gDraw.hasFamily, kFamily));
    F(kHoodInfo).Set(4, "", &gHoodName);
    F(kHoodInfo).Set(8, "", &gHoodPrefix);
    F(kHoodInfo).Set(12, "", 0x4321u);
    F(kSeason).Set(18, "", gDraw.kind);
    F(kLot).Set(18, "", uint32_t(gDraw.lotNumber));
    F(kLot).Set(19, "", &gLotName);
    F(kOldLot).Set(19, "", &gOldLotName);
    F(kNeighborhood).Set(57, "d", If(gDraw.hasOldLot, kOldLot));
    F(kFamily).Set(37, "", &gFamilyName);
    F(kFamily).Set(41, "", 0x1357u);
    F(kFamily).Set(49, "d", gDraw.familyAlbumId);
    F(kFamily).Set(57, "", gDraw.familyField0C);
    for (unsigned i : {kAlbum, kNewAlbum}) {
        Obj &album = F(i);
        album.value[0] = gDraw.albumId;
        album.Set(3, "d", 0, &SetId);
        album.Set(4, "", 0, &GetId);
        album.Set(5, "", gDraw.entryCount);
        album.Set(6, "d", 0, &EntryAt);
        album.Set(8, "d", &F(kEntryA));
        album.Set(10, "", 0u);
        album.Set(14, "", &gAlbumText[0]);
        album.Set(15, "", gKeywords);
        album.Set(17, "", &gAlbumText[1]);
        for (unsigned slot : {18, 22, 24, 28}) album.Set(slot, "x", 0, &TextArgument);
        album.Set(19, "", &gAlbumText[2]);
        album.Set(20, "d", 0u);
        album.Set(21, "", 0x9abcu);
        album.Set(23, "", &gAlbumText[3]);
        album.Set(25, "", &gAlbumText[4]);
        album.Set(26, "d", 0u);
        album.Set(27, "", uint32_t(-12345));
        album.Set(29, "", &gAlbumText[5]);
        album.Set(31, "", gDraw.style);
        album.Set(35, "", 0xabcd00u | uint32_t(gDraw.dirty));
    }
    for (unsigned i : {kEntryA, kEntryB}) {
        F(i).Set(4, "", &gEntryText[0]);
        F(i).Set(8, "", &gDraw.seconds);
        F(i).Set(10, "", &gDate);
        F(i).Set(12, "", &gEntryText[1]);
        F(i).Set(14, "", &gEntryText[2]);
        F(i).Set(16, "", &gEntryText[3]);
        F(i).Set(18, "", i == kEntryA ? 0u : 0xfeedbeefu);
    }
    F(kFileWriter).Set(0, "dx", 0, &XmlFace);
    F(kFileWriter).Set(3, "xd", 0, &SetStream);
    F(kXml).Set(3, "", 1u);
    for (unsigned slot : {4, 5, 9, 10}) F(kXml).Set(slot, "x", 0, &TextArgument);
    for (unsigned i : {kWindow, kNewWindow}) {
        F(i).Set(28, "", 0, &NoteActive);
        F(i).Set(82, "d", 0xabcd00u | uint32_t(gDraw.hasFlag));
        F(i).Set(83, "dx", 0, &SetFlag);
        F(i).Set(84, "d", 0, &NoteActive);
        F(i).Set(85, "", 0u);
    }
    F(kControls).Set(8, "d", &F(kNewWindow));
    F(kNewWindow).Set(4, "", 0, &NoteActive); // as the welcome window: its Shutdown
    F(kToolbar).Set(82, "xxddd", 0, &ShowDialog);
}

void ConfigureImportFakes()
{
    F(kContext).Set(0, "dx", 0, &ContextFace);
    F(kContext).Set(12, "dx", 0, &ContextHeld);
    F(kHood).Set(29, "dx", 0, &MappedId);
    F(kSegment).Set(11, "x", 0, &SegmentPath);
}

// ---- the stand-ins ----

bool __cdecl StandLoadScript(uint32_t instance, cIGZUnknown *argument, cIGZWinProc *winProc, cIGZScriptableControlSet **out,
                             bool screenSized)
{
    Ev(kMark | 13);
    Ev(instance);
    Ev(TagOf(argument));
    Ev(TagOf(winProc));
    Ev(TagOf(*out));
    Ev(screenSized);
    if (!gDraw.loadsScript) return false;
    WriteOut(P(out), kControls);
    return true;
}
bool __fastcall StandLoadAlbum(cAlbumManager *self, void *, uint32_t id)
{
    Ev(kMark | 14);
    Ev(P(self) - P(gObject));
    Ev(id);
    if (!gDraw.loadsAlbum) return false;
    self->mCurrentAlbum = reinterpret_cast<nTSUI::cIAlbum *>(&F(kNewAlbum));
    return true;
}
struct Image : World {
    nTSUI::cIAlbum::KeywordList keywords;
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &StandLoadScript};
    shape::StandIn loadAlbum{0x60aaac, &cAlbumManager::LoadAlbumById, &StandLoadAlbum};

    Image()
    {
        gFiles = &gDraw;
        svcfx::gFrameworkIndex = kFramework;
        gKeywords = &keywords;
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(svcfx::kPersistCell, &F(kSystem));
        globals.Set(0x10faf64, &F(kSystem));
        globals.Set(svcfx::kMessageServerCell, &F(kServer));
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kSlot23Cache, &F(kGameState));
        globals.Set(0x10cc28c, &F(kToolbar));
    }
    ~Image() { gKeywords = nullptr; }
    // Cached services: an absent one is an empty cell and a framework that has none, which logs that it was asked.
    void DrawCells()
    {
        *GameAddress<uint32_t>(0x10cc28c) = P(If(gDraw.hasToolbar, kToolbar));
        for (uint32_t cell : {svcfx::kPersistCell, 0x10faf64u}) *GameAddress<uint32_t>(cell) = P(If(gDraw.cachedSystems, kSystem));
    }
};

void SetTexts(std::mt19937 &rng)
{
    static const char *const kTexts[] = {"", "Goth", "Pleasantview", "a name too long for the string's own buffer", "50% <b>&"};
    auto pick = [&] { return kTexts[rng() % std::size(kTexts)]; };
    for (cRZString *text : {&gHoodName, &gFamilyName, &gLotName, &gOldLotName}) text->mString = pick();
    for (cRZString &text : gAlbumText) text.mString = pick();
    for (cRZString &text : gEntryText) text.mString = pick();
    gHoodPrefix.mString = "N002";
}

// The common shape: draw the answers, build the fakes and the object, run `act` on each side, compare.
template <class DrawCase, class Prepare, class Act>
void Run(difftest::Context &ctx, const char *what, uint32_t cases, DrawCase draw, Prepare prepare, Act act)
{
    Image image;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            std::mt19937 rng(seed * 2654435761u + 17);
            gDraw = Draw{};
            SetTexts(rng);
            draw(gDraw, rng);
            ConfigureFakes();
            image.DrawCells();
            Box box;
            cAlbumManager *const m = Make(box.bytes, side);
            m->mNeighborhoodDirectory.mString = "C:/hood/N001/Storytelling/";
            prepare(*m, rng);
            svcfx::gEv.clear();
            Blob &b = blobs[side];
            act(ctx, *m, side, rng, b);
            CaptureEffects(b);
            CaptureObject(b, *m);
            m->cAlbumManager::~cAlbumManager();
        }
        Compare(ctx, blobs, kSides, what, seed);
    }
}

void NoPreparation(cAlbumManager &, std::mt19937 &) {}

// Fills every member that owns something.
void Populate(cAlbumManager &m, std::mt19937 &rng)
{
    auto maybe = [&](auto &member, unsigned fake) {
        if (rng() % 4) Hold(member, fake);
    };
    maybe(m.mUnidentified20, kItem);
    maybe(m.mUnidentified24, kLot);
    maybe(m.mUnidentified28, kOldLot);
    maybe(m.mUnidentified68, kFamily);
    maybe(m.mUnidentified6c, kServer);
    maybe(m.mCurrentAlbum, kAlbum);
    maybe(m.mViewStoryAlbum, kEntryA);
    maybe(m.mViewStoryAlbumWindow, kEntryB);
    maybe(m.mNeighborhoodWelcome, kNewWindow);
    maybe(m.mCaptureControls, kControls);
    maybe(m.mCaptureWindow, kWindow);
    maybe(m.mCameraFlash, kWinProc);
    maybe(m.mUnidentifiedf8, kToolbar);
    maybe(m.mUnidentified144, kSystem);
    for (uint32_t i = 0, n = rng() % 4; i < n; ++i)
        m.mUnidentified18.emplace_back(rng() % 2 ? "short" : "a text on the heap, longer than fifteen");
    for (uint32_t i = 0, n = rng() % 6; i < n; ++i) {
        const unsigned fake = rng() % 2 ? kItem : kHoodInfo;
        m.mUnidentified2c.emplace_back(rng() % 7 ? reinterpret_cast<cIGZUnknown *>(&F(fake)) : nullptr);
    }
    for (uint32_t i = 0, n = rng() % 6; i < n; ++i) m.mUnidentified38.push_back(uint32_t(rng()));
    for (cRZString *text : {&m.mUnidentified48, &m.mUserDirectory, &m.mNeighborhoodDirectory, &m.mCapturedFile,
                            &m.mLotName, &m.mFamilyName})
        text->mString = rng() % 2 ? "C:/a path on the heap/of a string/" : "";
}

bool gPictureAdded;
bool __cdecl StandAddAlbumPicture(const char *path, const cGZRect *bounds, uint32_t quality, bool withKind)
{
    Ev(kMark | 0x18);
    EvChars(path);
    for (int32_t side : {bounds->left, bounds->top, bounds->right, bounds->bottom}) Ev(uint32_t(side));
    Ev(quality);
    Ev(withKind);
    return gPictureAdded;
}

void DrawAlbum(Draw &d, std::mt19937 &rng)
{
    d.exists = uint32_t(rng());
    d.loadsAlbum = rng() % 3 != 0;
    d.createsAlbum = rng() % 4 != 0;
    d.hasFamily = rng() % 3 != 0;
    d.familyField0C = rng() % 4;
    d.lotNumber = int32_t(rng() % 200);
    d.albumId = uint32_t(rng() % 3);
    d.dirty = rng() % 2 != 0;
    d.openFails = rng() % 6 == 0;
    d.hasFileWriter = rng() % 6 != 0;
    d.cachedSystems = rng() % 4 != 0;
}

void MaybeCurrentAlbum(cAlbumManager &m, std::mt19937 &rng)
{
    if (rng() % 3) Hold(m.mCurrentAlbum, kAlbum);
}

uint32_t AnyId(std::mt19937 &rng) { return rng() % 6 == 0 ? 0xffffffffu : uint32_t(rng() % 3); }

void DrawContext(Draw &d, std::mt19937 &rng)
{
    DrawAlbum(d, rng);
    const uint32_t modes[] = {0x0bea28c2, 0xabea28c7, 0xcbea28f9, 0};
    d.mode = modes[rng() % std::size(modes)];
    d.hasNeighborhood = rng() % 4 != 0;
    d.hasOldLot = rng() % 4 != 0;
}

void PrepareContext(cAlbumManager &m, std::mt19937 &rng)
{
    MaybeCurrentAlbum(m, rng);
    m.mLotNumber = uint32_t(rng() % 100);
    m.mLotName.mString = "the lot before";
    m.mFamilyName.mString = "the family before";
}

void DrawImport(Draw &d, std::mt19937 &rng)
{
    d.hasHoodFace = rng() % 12 != 0;
    d.hasSegment = rng() % 12 != 0;
    d.openFails = rng() % 3 ? 0 : uint32_t(rng());
    // Ids that map in chains, to themselves, and not at all.
    d.mapped = {{0x12, 0x34}, {0x34, 0x56}, {0x56, 0x12}, {0xabcdef01, 0x7}, {0x9, 0x9}, {0xabcdef02, 0xabcdef02}};
    const uint32_t ids[] = {0x12, 0x34, 0x56, 0xabcdef01, 0xabcdef02, 0x9, 0x77};
    auto id = [&] { return ids[rng() % std::size(ids)]; };
    auto kind = [&] { return uint32_t(rng() % 8 ? dscan::kFile : dscan::kFolder); };
    char text[80];
    static const char *const kImages[] = {"snapshot_%08x_%08x.jpg", "thumbnail_%08x_%08x.jpg", "Snapshot_%08X_%08X.jpg",
                                          "picture %x %x.jpg", "l_%08x_%08x.jpg", // the end of a thumbnail's
                                          "snapshot_%08X_%08X.jpg"};
    for (uint32_t i = rng() % 14; i > 0; --i) {
        const char *const format = kImages[rng() % 11 % 6];
        const uint32_t image = id();
        std::snprintf(text, sizeof(text), format, image, uint32_t(rng() % 3));
        d.images.push_back({text, kind()});
    }
    static const char *const kAlbums[] = {"webentry_%08x.xml", "webentry_%08x.xml", "a%x.xml"};
    for (uint32_t i = rng() % 4; i > 0; --i) {
        const char *const format = kAlbums[rng() % 3];
        std::snprintf(text, sizeof(text), format, rng() % 8 ? id() : 0u);
        d.albums.push_back({text, kind()});
    }
    static const char *const kParts[] = {"<ID>0x%08x</ID>",             "<id>0x%08X</id>",
                                         "snapshot_%08x_00000001.jpg",  "SNAPSHOT_%08X_00000000.JPG",
                                         "thumbnail_%08x_00000002.jpg", "<LotID>0x%08x</LotID>"};
    for (uint32_t i = rng() % 8; i > 0; --i) {
        std::string line = rng() % 2 ? "  " : "";
        for (uint32_t part = rng() % 4; part > 0; --part) {
            const char *const format = kParts[rng() % std::size(kParts)];
            std::snprintf(text, sizeof(text), format, id());
            line += d.images.empty() || rng() % 3 ? text : d.images[rng() % d.images.size()].name;
        }
        d.lines.push_back(line);
    }
    gSegmentPath = rng() % 2 ? "C:\\Downloads\\hood\\N001_Neighborhood.package" : "C:/x/N001.package";
}

// A free function on the original and ours: `act(ours, rng, blob)`.
template <class DrawCase, class Act>
void RunFree(difftest::Context &ctx, const char *what, uint32_t cases, DrawCase draw, Act act)
{
    Image image;
    for (uint32_t seed = 0; seed < cases; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 2654435761u + 3);
            gDraw = Draw{};
            draw(gDraw, rng);
            ConfigureFakes();
            image.DrawCells();
            act(side == 1, seed, rng, blobs[side]);
            CaptureEffects(blobs[side]);
        }
        Compare(ctx, blobs, 2, what, seed);
    }
}

} // namespace album_test

DIFF_TEST(AlbumManager_Construct, 0x608881)
{
    using namespace album_test;
    Image image;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        gDraw = Draw{};
        ConfigureFakes();
        Box box;
        std::memset(box.bytes, 0xa5, sizeof(box.bytes));
        auto *const m = reinterpret_cast<cAlbumManager *>(box.bytes);
        if (side == 0) {
            void *const result = ctx.Original<void *(__thiscall *)(void *)>(0x608881)(box.bytes);
            if (result != box.bytes) ctx.Fail("the constructor returns %p for %p", result, box.bytes);
            for (unsigned f = 0; f < std::size(kFaces); ++f) {
                if (vtpair::WordAt(box.bytes, kFaces[f]) != P(GameAddress<void>(kGameTables[f]))) ctx.Fail("face %u's vtable", f);
            }
            m->mCaptureMode = 0; // left unset by the original: not compared
            m->mCaptureArgument = 0;
        } else {
            const void *const result = cAlbumManagerAdapters::Construct(box.bytes, nullptr);
            if (result != box.bytes) ctx.Fail("our constructor's adapter returns %p for %p", result, box.bytes);
        }
        CaptureEffects(blobs[side]);
        CaptureObject(blobs[side], *m);
        m->cAlbumManager::~cAlbumManager();
    }
    Compare(ctx, blobs, 2, "AlbumManager_Construct", 0);
}

// The factory: a new manager's album face, with the original's vtables on one side and ours on the other.
DIFF_TEST(AlbumManager_Create, 0x60a622)
{
    using namespace album_test;
    Image image;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        gDraw = Draw{};
        ConfigureFakes();
        using Fn = nTSUI::cIAlbumManager *(__cdecl *)();
        difftest::AllocationCounter allocations;
        auto *const m = static_cast<cAlbumManager *>((side ? &cAlbumManager::Create : ctx.Original<Fn>(0x60a622))());
        const uint32_t blocks = uint32_t(allocations.Blocks());
        for (unsigned f = 0; f < std::size(kFaces); ++f) {
            const auto which = side ? vtpair::Side::Ours : vtpair::Side::Original;
            if (!vtpair::IsTableOf(vtpair::WordAt(m, kFaces[f]), which, kGameTables[f])) ctx.Fail("face %u's vtable", f);
        }
        m->mCaptureMode = 0; // left unset by the original: not compared
        m->mCaptureArgument = 0;
        blobs[side].push_back(blocks);
        CaptureEffects(blobs[side]);
        CaptureObject(blobs[side], *m);
        delete m;
    }
    Compare(ctx, blobs, 2, "AlbumManager_Create", 0);
}

DIFF_TEST(AlbumManager_QueryInterface, 0x60b1b0)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_QueryInterface", 3, [](Draw &, std::mt19937 &) {},
        [](cAlbumManager &m, std::mt19937 &rng) { m.mRefCount = int32_t(rng() % 3); },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            for (uint32_t riid : {0u, 1u, 0x0bd09a11u, 0x8db5bf48u, 0xac758b34u, 0xac758b35u, 0x452294aau}) {
                void *out = &F(kItem);
                b.push_back(ALBUM_CALL(bool, 0x60b1b0, QueryInterface, riid, &out));
                b.push_back(out == &F(kItem) ? 0xffffu : P(out) - P(&m));
                b.push_back(uint32_t(m.mRefCount));
            }
            // The ids that are not the manager's go to the base, which checks for a null out.
            b.push_back(ALBUM_CALL(bool, 0x60b1b0, QueryInterface, 0x0bd09a11u, static_cast<void **>(nullptr)));
        });
}

DIFF_TEST(AlbumManager_Init, 0x60aa89)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_Init", 4, [](Draw &, std::mt19937 &) {},
        [](cAlbumManager &m, std::mt19937 &rng) {
            for (uint32_t i = rng() % 3; i > 0; --i) m.mMessageIds.insert(uint32_t(rng()));
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_CALL(bool, 0x60aa89, Init));
        });
}

DIFF_TEST(AlbumManager_Shutdown, 0x60cffe)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_Shutdown", 200, [](Draw &, std::mt19937 &) {},
        [](cAlbumManager &m, std::mt19937 &rng) {
            Populate(m, rng);
            for (uint32_t i = rng() % 3; i > 0; --i) m.mMessageIds.insert(uint32_t(rng()));
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_CALL(bool, 0x60cffe, Shutdown));
        });
}

DIFF_TEST(AlbumManager_AddSnapshot, 0x60993f)
{
    using namespace album_test;
    shape::StandIn addPicture(0x75f5b3, &nTSUI::AddAlbumPicture, &StandAddAlbumPicture);
    Run(
        ctx, "AlbumManager_AddSnapshot", 8, [](Draw &, std::mt19937 &) {}, &NoPreparation,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const cGZRect bounds = {1, 2, 300, 400};
            gPictureAdded = rng() % 2 != 0;
            const uint32_t quality = uint32_t(rng());
            b.push_back(ALBUM_CALL(bool, 0x60993f, AddSnapshot, "C:/a picture.bmp", &bounds, quality));
        });
}

// cRZAutoRefCount's assignment, another copy of 0x1ab60e.
DIFF_TEST(AlbumManager_CountedAssignment, 0x57ca80)
{
    using namespace album_test;
    using Counted = cRZAutoRefCount<cIGZUnknown>;
    Image image;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        gDraw = Draw{};
        ConfigureFakes();
        for (unsigned before : {unsigned(kItem), unsigned(kLot), unsigned(kCount)}) {
            for (unsigned after : {unsigned(kItem), unsigned(kLot), unsigned(kCount)}) {
                Counted held;
                if (before != kCount) Hold(held, before);
                using Fn = Counted *(__thiscall *)(Counted *, cIGZUnknown *);
                const auto assign = side ? reinterpret_cast<Fn>(shape::MemberCode(
                                               static_cast<Counted &(Counted::*)(cIGZUnknown *)>(&Counted::operator=)))
                                         : ctx.Original<Fn>(0x57ca80);
                auto *const value = after == kCount ? nullptr : reinterpret_cast<cIGZUnknown *>(&F(after));
                blobs[side].push_back(assign(&held, value) == &held);
                blobs[side].push_back(TagOf(held.Get()));
            }
        }
        CaptureEffects(blobs[side]);
    }
    Compare(ctx, blobs, 2, "AlbumManager_CountedAssignment", 0);
}

DIFF_TEST(AlbumManager_Destructor, 0x608e4d, 0x608c25)
{
    using namespace album_test;
    Image image;
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[kSides];
        for (int side = 0; side < kSides; ++side) {
            gDraw = Draw{};
            ConfigureFakes();
            std::mt19937 rng(seed * 2654435761u + 29);
            Blob &b = blobs[side];
            b.reserve(1024);
            difftest::AllocationCounter allocations;
            void *const storage = ::operator new(sizeof(cAlbumManager));
            cAlbumManager &m = *Make(storage, side);
            Populate(m, rng);
            svcfx::gEv.clear();
            const uint32_t mode = seed % 3; // deleting, destroying only, the base destructor
            const uint32_t flags = (seed / 3 % 2 ? 2u : 0u) | (mode == 0 ? 1u : 0u); // only bit 0 frees
            if (mode == 2) ALBUM_CALL(void, 0x608c25, Destruct);
            else b.push_back(ALBUM_CALL(void *, 0x608e4d, DeletingDestructor, flags) == storage);
            CaptureEffects(b);
            if (mode != 0) ::operator delete(storage);
            b.push_back(uint32_t(allocations.Blocks()));
        }
        Compare(ctx, blobs, kSides, "AlbumManager_Destructor", seed);
    }
}

DIFF_TEST(AlbumManager_SelectAlbum, 0x60cb43)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_SelectAlbum", 400, &DrawAlbum, &MaybeCurrentAlbum,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            if (rng() % 8 == 0) F(kAlbum).value[0] = 0xffffffff; // an album with the "no album" id
            const uint32_t id = AnyId(rng);
            b.push_back(ALBUM_CALL(bool, 0x60cb43, SelectAlbum, id));
        });
}

DIFF_TEST(AlbumManager_CreateAlbum, 0x6094ae)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_CreateAlbum", 300, &DrawAlbum, &MaybeCurrentAlbum,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t id = AnyId(rng);
            b.push_back(ALBUM_CALL(bool, 0x6094ae, CreateAlbum, id));
        });
}

DIFF_TEST(AlbumManager_DeleteAlbum, 0x609967)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_DeleteAlbum", 300, &DrawAlbum, &MaybeCurrentAlbum,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t id = AnyId(rng);
            b.push_back(ALBUM_CALL(bool, 0x609967, DeleteAlbum, id));
        });
}

DIFF_TEST(AlbumManager_AlbumExists, 0x609408)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_AlbumExists", 60, &DrawAlbum, &NoPreparation,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t id = uint32_t(rng());
            b.push_back(ALBUM_CALL(bool, 0x609408, AlbumExists, id));
        });
}

DIFF_TEST(AlbumManager_SaveAlbum, 0x60c38a)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_SaveAlbum", 300,
        [](Draw &d, std::mt19937 &rng) {
            DrawAlbum(d, rng);
            d.albumId = uint32_t(rng());
            d.style = rng() % 3;
            d.entryCount = rng() % 4;
            const uint32_t seconds[] = {0, 59, 3599, 3600, 86399, 86400, 0xffffffff, uint32_t(rng())};
            d.seconds = seconds[rng() % std::size(seconds)];
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            Hold(m.mCurrentAlbum, kAlbum);
            gKeywords->clear();
            for (uint32_t i = rng() % 4; i > 0; --i)
                gKeywords->emplace_back(new cRZString(rng() % 2 ? "party" : "a keyword longer than the buffer"));
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_CALL(bool, 0x60c38a, SaveAlbum));
            for (auto &keyword : *gKeywords) b.push_back(keyword->mRefCount);
        });
}

DIFF_TEST(AlbumManager_CreateEntry, 0x608e6f)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_CreateEntry", 100,
        [](Draw &d, std::mt19937 &rng) {
            DrawAlbum(d, rng);
            d.createsAlbum = true; // the original uses the selected album without a check
        },
        &MaybeCurrentAlbum,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            const uint32_t id = uint32_t(rng() % 3);
            b.push_back(ALBUM_CALL(uint32_t, 0x608e6f, CreateEntry, id));
        });
}

DIFF_TEST(AlbumManager_SelectContextAlbum, 0x60d70e)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_SelectContextAlbum", 200, &DrawContext, &PrepareContext,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_CALL(bool, 0x60d70e, SelectContextAlbum));
        });
}

DIFF_TEST(AlbumManager_GetContextAlbumId, 0x60a85c)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_GetContextAlbumId", 200, &DrawContext, &PrepareContext,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            b.push_back(ALBUM_CALL(uint32_t, 0x60a85c, GetContextAlbumId));
        });
}

DIFF_TEST(AlbumManager_FirstUseMessage, 0x60ce0d)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_FirstUseMessage", 120,
        [](Draw &d, std::mt19937 &rng) {
            d.hasGameState = rng() % 8 != 0;
            d.hasCurrentLot = rng() % 3 != 0;
            d.lotNumber = int32_t(rng() % 3);
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            m.mNeighborhoodMessageShown = rng() % 3 == 0;
            m.mLotMessageShown = rng() % 3 == 0;
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &) {
            ALBUM_CALL(void, 0x60ce0d, ShowFirstUseMessage);
            ALBUM_CALL(void, 0x60ce0d, ShowFirstUseMessage); // a second time: nothing more
        });
}

DIFF_TEST(AlbumManager_Capture, 0x60aff1, 0x609486, 0x60a94d, 0x60a92c)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_Capture", 400,
        [](Draw &d, std::mt19937 &rng) {
            d.hasWinProc = rng() % 5 != 0;
            d.loadsScript = rng() % 5 != 0;
            d.hasFlag = rng() % 2 != 0;
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            if (rng() % 2) {
                Hold(m.mCaptureWindow, kWindow);
                Hold(m.mCaptureControls, kControls);
            }
            m.mCaptureMode = uint32_t(rng() % 4);
            m.mCaptureActive = rng() % 2 != 0;
            m.mCapturedFile.mString = rng() % 3 ? "C:/hood/N001/Storytelling/snapshot_1_2.jpg" : "";
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            for (int step = 0; step < 6; ++step) {
                switch (rng() % 4) {
                case 0: {
                    const uint32_t mode = rng() % 8 ? uint32_t(rng() % 4) : 0x12345678u;
                    const int32_t argument = int32_t(rng());
                    b.push_back(ALBUM_CALL(bool, 0x60aff1, StartCapture, mode, argument));
                    break;
                }
                case 1: b.push_back(ALBUM_CALL(bool, 0x609486, StopCapture)); break;
                case 2: b.push_back(ALBUM_CALL(bool, 0x60a94d, HasCapturedFile)); break;
                default: {
                    cRZString path("an earlier path");
                    b.push_back(ALBUM_CALL(bool, 0x60a92c, GetCapturedFilePath, static_cast<cIGZString *>(&path)));
                    CaptureText(b, path);
                }
                }
            }
        });
}

DIFF_TEST(AlbumManager_Import, 0x60b205)
{
    using namespace album_test;
    Run(ctx, "AlbumManager_Import", 400, &DrawImport, &NoPreparation,
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &rng, Blob &b) {
            ConfigureImportFakes();
            void *const context = rng() % 20 ? &F(kContext) : nullptr;
            b.push_back(ALBUM_CALL(bool, 0x60b205, Import, context));
        });
}

// The slots whose bodies the image shares with other classes: not hooked, but ours must answer the same.
DIFF_TEST(AlbumManager_FoldedSlots, 0x237d60, 0x4e4420)
{
    using namespace album_test;
    Run(
        ctx, "AlbumManager_FoldedSlots", 30, [](Draw &, std::mt19937 &) {},
        [](cAlbumManager &m, std::mt19937 &rng) {
            Populate(m, rng);
            m.mSelectedContextId = uint32_t(rng());
            m.mCaptureActive = rng() % 2 != 0;
        },
        [](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            const int from = side == 2 ? 2 : 0; // no adapters: side 1 runs the original again
            b.push_back(Call<uint32_t>(ctx, m, from, 0x237d60, nullptr) - P(&m));
            b.push_back(Call<uint32_t>(ctx, m, from, 0x4e4420, nullptr) - P(&m));
            b.push_back(Tag(Call<uint32_t>(ctx, m, from, 0x254bb0, nullptr)));
            b.push_back(Call<uint32_t>(ctx, m, from, 0x2309ea, nullptr));
            b.push_back(Tag(Call<uint32_t>(ctx, m, from, 0x24bdb0, nullptr)));
            b.push_back(Call<bool>(ctx, m, from, 0x156180, nullptr));
        });
}

DIFF_TEST(AlbumManager_AlbumIdFromFilename, 0x60a78c)
{
    using namespace album_test;
    static const char *const kPaths[] = {
        "webentry_1234abcd.xml", "webentry_00000012.xml", "C:/a/b/webentry_0000ffff.xml", "C:\\hood\\webentry_FFFFFFFF.xml",
        "webentry_12345678",     "webentry_1234567",      "webentry_123.x",               "a.xml",
        "C:/a/long directory/x.xml", "C:/directory/webentry_12.xml", "someother12345678.xml", "webentry_xyz45678.xml", "",
    };
    RunFree(
        ctx, "AlbumManager_AlbumIdFromFilename", uint32_t(std::size(kPaths)), [](Draw &, std::mt19937 &) {},
        [&](bool ours, uint32_t seed, std::mt19937 &, Blob &b) {
            const cRZString path(kPaths[seed]);
            using Fn = uint32_t(__cdecl *)(const cRZString *);
            b.push_back((ours ? &nTSUI::AlbumIdFromFilename : ctx.Original<Fn>(0x60a78c))(&path));
        });
}

DIFF_TEST(AlbumManager_ParseImageFilename, 0x75fcb0)
{
    using namespace album_test;
    static const char *const kNames[] = {
        "snapshot_00000012_00000003.jpg", "thumbnail_abcdef01_FFFFFFFF.jpg", "a_1_2.x", "__.", "a_1_2", "a_1.2_3.jpg",
        "a.jpg", "a_1.jpg", "", "_0x10_0x20.", "snap_shot_12_34.jpg", "a_12_a name that is longer than the buffer.jpg",
    };
    RunFree(
        ctx, "AlbumManager_ParseImageFilename", uint32_t(std::size(kNames)), [](Draw &, std::mt19937 &) {},
        [&](bool ours, uint32_t seed, std::mt19937 &, Blob &b) {
            const cRZString name(kNames[seed]);
            uint32_t id = 0x11111111, index = 0x22222222;
            using Fn = bool(__cdecl *)(const cIGZString *, uint32_t *, uint32_t *);
            b.push_back((ours ? &nTSUI::ParseImageFilename : ctx.Original<Fn>(0x75fcb0))(&name, &id, &index));
            b.push_back(id);
            b.push_back(index);
            CaptureText(b, name);
        });
}

DIFF_TEST(AlbumManager_ImageFilenames, 0x75f7c7, 0x75fb15, 0x75fc52)
{
    using namespace album_test;
    RunFree(
        ctx, "AlbumManager_ImageFilenames", 120,
        [](Draw &d, std::mt19937 &rng) {
            d.hasSeason = rng() % 5 != 0;
            d.kind = rng() % 5 ? 4 + rng() % 5 : uint32_t(rng());
        },
        [&](bool ours, uint32_t, std::mt19937 &rng, Blob &b) {
            const uint32_t id = uint32_t(rng()), index = uint32_t(rng() % 100);
            const bool withKind = rng() % 3 != 0;
            using Format = bool(__cdecl *)(uint32_t, uint32_t, cIGZString *, bool);
            cRZString name("an earlier name");
            b.push_back((ours ? &nTSUI::FormatSnapshotFilename : ctx.Original<Format>(0x75f7c7))(id, index, &name, withKind));
            CaptureText(b, name);
            b.push_back((ours ? &nTSUI::FormatThumbnailFilename : ctx.Original<Format>(0x75fb15))(id, index, &name, withKind));
            CaptureText(b, name);
            using Letter = bool(__cdecl *)(cIGZString *);
            b.push_back((ours ? &nTSUI::GetNeighborhoodKindLetter : ctx.Original<Letter>(0x75fc52))(&name));
            CaptureText(b, name);
        });
}

DIFF_TEST(AlbumManager_ShowMessageBox, 0x743e2d)
{
    using namespace album_test;
    RunFree(
        ctx, "AlbumManager_ShowMessageBox", 8, [](Draw &d, std::mt19937 &rng) { d.hasToolbar = rng() % 3 != 0; },
        [&](bool ours, uint32_t, std::mt19937 &, Blob &) {
            const cRZString text("the message's text");
            using Fn = void(__cdecl *)(const cIGZString *);
            (ours ? &nTSUI::ShowMessageBox : ctx.Original<Fn>(0x743e2d))(&text);
        });
}
