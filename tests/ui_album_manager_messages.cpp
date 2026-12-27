// nTSUI::cAlbumManager::DoMessage (0x609ae3; src/ui/cAlbumManagerMessages.cpp) and ShowAlbum (0x60cec3). DoMessage's cases
// run against stand-ins for the members they call (each has its own test: ui_album_manager.cpp, ui_album_manager_camera.cpp,
// ui_album_manager_folders.cpp); StopCapture runs for real. The three sides and the comparison: ui_album_manager_fixture.h.
//
// Narrowed:
// - 0x609ae3 (DoMessage), message 0xad0cfda4: when the neighbourhood panel is missing before the welcome window is shown it is
//   missing afterwards too. The original (0x60a1b9) would give a panel that is only there afterwards the message's address as
//   its mode; ours leaves it alone.
// - 0x609ae3, message 0xad98d9d9: the message has its standard face; the original (0x60a07c) uses it without a check. Message
//   0xcc7ab4bd: both questions for the face get the same answer; the original (0x609fc0) uses the first one's unchecked.
//   Every sender's message is a cRZMessage2Standard.
// - 0x60cec3 (ShowAlbum): there is always a game state; the original tests it at 0x60cede and then uses it unchecked
//   (0x60cf99).
// - 0x60cec3: the album viewer's constructor (0x60e7b8, called at 0x60cf20) is stood in for on both sides: it needs the
//   window manager; its own test is ui_winproc_view_story_album.cpp. The stand-in checks the block's size and gives the face the manager uses its slots.
#include "ui_album_manager_fixture.h"

#include "app/SpecialFolders.h"

#include <malloc.h>

#include <algorithm>
#include <iterator>
#include <random>

namespace album_messages_test {

using namespace album_fixture;

enum : unsigned {
    kFramework,
    kGlobals,
    kGameState,
    kHoodInfo,
    kOtherHood,
    kNeighborhoods,
    kMessage,
    kStandard,
    kCommandLine,
    kToolbar,
    kPanel,
    kPanelAfter,
    kWelcome,
    kFlash,
    kViewer,
    kViewerWindow,
    kAlbum,
    kWindow,
    kFamily,
    kCount,
};
static_assert(kCount <= svcfx::kFakes);

struct Draw : Files {
    uint32_t type = 0;
    bool hasStandard = true;
    bool hasText = true;
    bool hasData1 = true;
    bool hasData2 = true;
    uint32_t data1 = 0;
    uint32_t data2 = 0;
    bool hasGameState = true;
    bool hasHoodInfo = true;
    bool isTutorial = false;
    bool hasOtherHood = true;
    bool noWelcome = false;
    bool createsWelcome = true;
    uint32_t panels = 0; // 0 none, 1 the same twice, 2 another afterwards, 3 gone afterwards
    bool flashRuns = false;
    uint32_t mode = 0;
    bool hasActiveFamily = true;
    bool wasPaused = false;
} gDraw;

cRZString gText, gHoodPrefix;
unsigned gPanelAsks;

uint32_t MessageFace(Obj *, uint32_t *a)
{
    if (!gDraw.hasStandard) return 0xabcd00;
    WriteOut(a[1], kStandard);
    return 0xabcd01;
}
uint32_t MessageText(Obj *, uint32_t *a)
{
    if (!gDraw.hasText) return 0xabcd00;
    gText.AddRef();
    cIGZString *const text = &gText;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &text, 4);
    return 0xabcd01;
}
uint32_t ClassObject(Obj *, uint32_t *a)
{
    if (!gDraw.createsWelcome) return 0xabcd00;
    WriteOut(a[2], kWelcome);
    return 0xabcd01;
}
uint32_t SwitchPresent(Obj *, uint32_t *a)
{
    EvText(reinterpret_cast<const cIGZString *>(uintptr_t(a[0])));
    return 0xabcd00u | uint32_t(gDraw.noWelcome);
}
uint32_t MatchesName(Obj *, uint32_t *a)
{
    EvChars(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 0xabcd00u | uint32_t(gDraw.isTutorial);
}
uint32_t PanelNow(Obj *, uint32_t *)
{
    const bool after = gPanelAsks++ != 0;
    if (!gDraw.panels || (after && gDraw.panels == 3)) return 0;
    return P(&F(after && gDraw.panels == 2 ? kPanelAfter : kPanel));
}

// Hiding the capture window can call back into the manager: what it would answer then.
uint32_t HideWindow(Obj *, uint32_t *)
{
    const auto &manager = *reinterpret_cast<const cAlbumManager *>(gObject);
    Ev(manager.mCaptureActive);
    Ev(uint32_t(manager.mCapturedFile.mString.size()));
    return 0;
}

void Configure(std::mt19937 &)
{
    gPanelAsks = 0;
    gText.mString = "C:/a path/for the copy.bmp";
    gText.mRefCount = 1;
    gHoodPrefix.mString = "N007";
    *GameAddress<uint32_t>(svcfx::kSlot23Cache) = P(If(gDraw.hasGameState, kGameState));
    F(kFramework).Set(3, "ddx", 0, &ClassObject);
    F(kFramework).Set(21, "", &F(kCommandLine));
    F(kCommandLine).Set(9, "x", 0, &SwitchPresent);
    F(kGlobals).Set(8, "", &F(kNeighborhoods));
    F(kGlobals).Set(23, "", If(gDraw.hasGameState, kGameState));
    F(kNeighborhoods).Set(9, "d", If(gDraw.hasOtherHood, kOtherHood));
    F(kOtherHood).Set(8, "", &gHoodPrefix);
    F(kGameState).Set(5, "", gDraw.mode);
    F(kGameState).Set(6, "", If(gDraw.hasHoodInfo, kHoodInfo));
    F(kGameState).Set(14, "", If(gDraw.hasActiveFamily, kFamily));
    F(kHoodInfo).Set(16, "x", 0, &MatchesName);
    F(kMessage).Set(0, "dx", 0, &MessageFace);
    F(kMessage).Set(4, "", gDraw.type);
    F(kStandard).Set(8, "", 0xabcd00u | uint32_t(gDraw.hasData1));
    F(kStandard).Set(9, "", gDraw.data1);
    F(kStandard).Set(13, "", 0xabcd00u | uint32_t(gDraw.hasData2));
    F(kStandard).Set(14, "", gDraw.data2);
    F(kStandard).Set(29, "dx", 0, &MessageText);
    F(kToolbar).Set(18, "", 0u);
    F(kToolbar).Set(19, "", 0u);
    F(kToolbar).Set(20, "", 0xabcd00u | uint32_t(gDraw.wasPaused));
    F(kToolbar).Set(23, "", 0x77u);
    F(kToolbar).Set(25, "dd", 0u);
    F(kToolbar).Set(88, "", 0, &PanelNow);
    for (unsigned panel : {kPanel, kPanelAfter}) {
        F(panel).Set(3, "", 11u);
        F(panel).Set(4, "d", 0u);
    }
    for (unsigned slot : {3, 4, 6, 10}) F(kWelcome).Set(slot, "", 1u);
    F(kFlash).Set(5, "", 0xabcd00u | uint32_t(gDraw.flashRuns));
    F(kWindow).Set(85, "", 0, &HideWindow);
    F(kViewer).Set(7, "", 0u);
}

// ---- the members' stand-ins ----

void LogText(const cIGZString *text)
{
    EvText(text);
    if (text) Ev(gText.mRefCount);
}
void __fastcall StandMoveAlbums(cAlbumManager *self, void *)
{
    Ev(kMark | 0x20);
    Ev(P(self) - P(gObject));
}
bool __fastcall StandFamilyPortrait(cAlbumManager *self, void *)
{
    Ev(kMark | 0x21);
    Ev(P(self) - P(gObject));
    return false;
}
void __fastcall StandShowAlbum(cAlbumManager *self, void *)
{
    Ev(kMark | 0x22);
    Ev(P(self) - P(gObject));
}
void __fastcall StandRenumberAlbums(cAlbumManager *self, void *)
{
    Ev(kMark | 0x23);
    Ev(P(self) - P(gObject));
}
bool __fastcall StandSnapPicture(cAlbumManager *self, void *, const cIGZString *copyTo, bool capturing, uint32_t quality,
                                 uint32_t size)
{
    Ev(kMark | 0x24);
    Ev(P(self) - P(gObject));
    LogText(copyTo);
    Ev(capturing);
    Ev(quality);
    Ev(size);
    Ev(self->mPictureInProgress);
    return false;
}
void __fastcall StandSnapWithoutMarker(cAlbumManager *self, void *, const cIGZString *copyTo, uint32_t quality,
                                       uint32_t size)
{
    Ev(kMark | 0x25);
    Ev(P(self) - P(gObject));
    LogText(copyTo);
    Ev(quality);
    Ev(size);
    Ev(self->mPictureInProgress);
}
bool __fastcall StandTakePicture(cAlbumManager *self, void *, const cIGZString *copyTo, uint32_t quality, uint32_t width,
                                 uint32_t height, bool cropToFrame)
{
    Ev(kMark | 0x26);
    Ev(P(self) - P(gObject));
    LogText(copyTo);
    for (uint32_t word : {quality, width, height, uint32_t(cropToFrame), uint32_t(self->mPictureInProgress)}) Ev(word);
    return false;
}
bool __fastcall StandDeleteAlbum(nTSUI::cIAlbumManager *face, void *, uint32_t id)
{
    Ev(kMark | 0x27);
    Ev(P(face) - P(gObject));
    Ev(id);
    EvText(static_cast<cAlbumManager *>(face)->GetNeighborhoodDirectory());
    return false;
}
bool __fastcall StandSelectContextAlbum(nTSUI::cIAlbumManager *face, void *)
{
    Ev(kMark | 0x28);
    Ev(P(face) - P(gObject));
    return false;
}
bool __fastcall StandSaveAlbum(nTSUI::cIAlbumManager *face, void *)
{
    Ev(kMark | 0x29);
    Ev(P(face) - P(gObject));
    return false;
}
bool __cdecl StandEnsureDirectory(const cRZString *path)
{
    Ev(kMark | 0x2a);
    EvText(path);
    return false;
}

struct Image : World {
    shape::StandIn deleteAlbum{0x609967, OurFaceBody(8, 9), &StandDeleteAlbum};
    shape::StandIn selectContext{0x60d70e, OurFaceBody(8, 14), &StandSelectContextAlbum};
    shape::StandIn saveAlbum{0x60c38a, OurFaceBody(8, 10), &StandSaveAlbum};
    shape::StandIn ensureDirectory{0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory};

    Image()
    {
        gFiles = &gDraw;
        svcfx::gFrameworkIndex = kFramework;
        globals.Set(0x10c9378, &F(kFramework));
        globals.Set(svcfx::kAppCell, &F(kGlobals));
        globals.Set(svcfx::kSlot23Cache, &F(kGameState));
        globals.Set(0x10cc28c, &F(kToolbar));
    }
};

struct MemberStands {
    shape::StandIn moveAlbums{0x60abb4, &cAlbumManager::MoveAlbumsToNeighborhood, &StandMoveAlbums};
    shape::StandIn familyPortrait{0x608fa2, &cAlbumManager::AddFamilyPortrait, &StandFamilyPortrait};
    shape::StandIn showAlbum{0x60cec3, &cAlbumManager::ShowAlbum, &StandShowAlbum};
    shape::StandIn renumberAlbums{0x60afac, &cAlbumManager::RenumberAlbums, &StandRenumberAlbums};
    shape::StandIn snapPicture{0x60d08d, &cAlbumManager::SnapPicture, &StandSnapPicture};
    shape::StandIn snapWithoutMarker{0x60a962, &cAlbumManager::SnapPictureWithoutMarker, &StandSnapWithoutMarker};
    shape::StandIn takePicture{0x60a20a, &cAlbumManager::TakePicture, &StandTakePicture};
};

constexpr uint32_t kMessages[] = {
    0xb6,       0xc5,       0xc6,       0xda,       0x2cbfccef, 0x6d1bb700, 0x6dade3b4,
    0x72b20b2c, 0x8ca297e2, 0xad0cfda4, 0xad98d9d9, 0xcc7ab4bd, 0xccbf5043, 0xcd63f35c,
    0xcde2cc2d, 0xecbf5058,
    // Asked for in the constructor and not answered; not the manager's; and the neighbours of the compiler's ranges.
    0x8c801b18, 0x0ccf2ce5, 0, 0xb7, 0xc4, 0xc7, 0xd9, 0xdb, 0x6d067282, 0xffffffff,
};

// ---- the viewer's stand-in ----

void *gViewerBlock;

struct ViewerFace {
    static uint32_t __fastcall Count(void *face, void *)
    {
        Ev(kMark | 0x30);
        Ev(P(face) - P(gViewerBlock));
        return 1;
    }
    static uint32_t __fastcall Release(void *face, void *)
    {
        Ev(kMark | 0x31);
        Ev(P(face) - P(gViewerBlock));
        return 1;
    }
    static bool __fastcall OpenWindow(void *face, void *, void **out)
    {
        Ev(kMark | 0x32);
        Ev(P(face) - P(gViewerBlock));
        Ev(P(out) - P(gObject));
        Ev(P(*out));
        WriteOut(P(out), kViewerWindow);
        return false;
    }
    static void __fastcall Show(void *face, void *)
    {
        Ev(kMark | 0x33);
        Ev(P(face) - P(gViewerBlock));
    }
    static inline const void *const kTable[] = {nullptr, reinterpret_cast<const void *>(&Count),
                                                reinterpret_cast<const void *>(&Release), nullptr, nullptr,
                                                reinterpret_cast<const void *>(&OpenWindow), nullptr,
                                                reinterpret_cast<const void *>(&Show)};
};

void *__fastcall StandConstructViewer(void *memory, void *)
{
    Ev(kMark | 0x34);
    Ev(uint32_t(_msize(memory)));
    gViewerBlock = memory;
    const void *const table = ViewerFace::kTable;
    std::memcpy(static_cast<uint8_t *>(memory) + 8, &table, 4);
    return memory;
}

} // namespace album_messages_test

DIFF_TEST(AlbumManager_DoMessage, 0x609ae3)
{
    using namespace album_messages_test;
    Image image;
    MemberStands members;
    constexpr uint32_t kPerMessage = 48;
    uint32_t seed = 0;
    uint32_t answered = 0;
    RunSides(
        ctx, "AlbumManager_DoMessage", uint32_t(std::size(kMessages)) * kPerMessage,
        [&](std::mt19937 &rng) {
            const uint32_t which = seed++ / kSides / kPerMessage;
            gDraw = Draw{};
            gDraw.type = kMessages[which];
            gDraw.hasStandard = gDraw.type == 0xad98d9d9 || rng() % 6 != 0;
            gDraw.hasText = rng() % 3 != 0;
            gDraw.hasData1 = rng() % 4 != 0;
            gDraw.hasData2 = rng() % 4 != 0;
            gDraw.data1 = rng() % 5;
            gDraw.data2 = uint32_t(rng());
            gDraw.hasGameState = rng() % 8 != 0;
            gDraw.hasHoodInfo = rng() % 6 != 0;
            gDraw.isTutorial = rng() % 4 == 0;
            gDraw.hasOtherHood = rng() % 4 != 0;
            gDraw.hasStorytellingPath = rng() % 4 != 0;
            gDraw.noWelcome = rng() % 5 == 0;
            gDraw.createsWelcome = rng() % 3 != 0;
            gDraw.panels = rng() % 4;
            gDraw.flashRuns = rng() % 3 == 0;
            Configure(rng);
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            if (rng() % 2) Hold(m.mCameraFlash, kFlash);
            if (rng() % 2) Hold(m.mNeighborhoodWelcome, kWelcome);
            if (rng() % 2) Hold(m.mViewStoryAlbum, kViewer);
            if (rng() % 2) Hold(m.mViewStoryAlbumWindow, kViewerWindow);
            if (rng() % 2) Hold(m.mCaptureWindow, kWindow);
            m.mCaptureActive = rng() % 2 != 0;
            m.mPictureInProgress = rng() % 4 == 0;
            m.mCapturedFile.mString = "C:/an earlier picture.jpg";
        },
        [&](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            const bool result = ALBUM_CALL(bool, 0x609ae3, DoMessage, static_cast<void *>(&F(kMessage)));
            answered += result;
            b.push_back(result);
            CaptureText(b, gText);
        });
    if (!answered) ctx.Fail("no message was answered");
}

DIFF_TEST(AlbumManager_ShowAlbum, 0x60cec3)
{
    using namespace album_messages_test;
    Image image;
    shape::CodePatch construct(0x60e7b8, reinterpret_cast<const void *>(&StandConstructViewer));
    shape::CodePatch constructOurs(const_cast<uint8_t *>(&nTSUI_cTSWinProcViewStoryAlbum_Constructor),
                                   reinterpret_cast<const void *>(&StandConstructViewer));
    uint32_t made = 0;
    RunSides(
        ctx, "AlbumManager_ShowAlbum", 120,
        [&](std::mt19937 &rng) {
            gDraw = Draw{};
            const uint32_t modes[] = {0x0bea28c2, 0xabea28c7, 0};
            gDraw.mode = modes[rng() % std::size(modes)];
            gDraw.hasActiveFamily = rng() % 3 != 0;
            gDraw.wasPaused = rng() % 2 != 0;
            gViewerBlock = nullptr;
            Configure(rng);
        },
        [](cAlbumManager &m, std::mt19937 &rng) {
            if (rng() % 2) Hold(m.mViewStoryAlbum, kViewer);
            if (rng() % 2) Hold(m.mViewStoryAlbumWindow, kAlbum);
        },
        [&](difftest::Context &ctx, cAlbumManager &m, int side, std::mt19937 &, Blob &b) {
            ALBUM_MEMBER(void, 0x60cec3, ShowAlbum);
            b.push_back(P(m.mViewStoryAlbum.Get()) == P(gViewerBlock) + 8);
            if (gViewerBlock) {
                ++made;
                m.mViewStoryAlbum = nullptr; // before its block goes
                ::operator delete(gViewerBlock);
            }
        });
    if (!made) ctx.Fail("no viewer was made");
}
