#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcNeighborhoodSubPanel.h"
#include "ui/cITSWinProcNeighborhoodUCP.h"
#include "ui/cTSWinProcUCPSubPanel.h"

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;
class cIGZScriptableControlSet;

// The sounds of the camera's buttons, by the name each key is made from.
TS2_OWNED_STATIC(uint32_t, 10de55c); // ui_button_rotate_lp
TS2_OWNED_STATIC(uint32_t, 10de560); // ui_button_zoom_in
TS2_OWNED_STATIC(uint32_t, 10de564); // ui_button_zoom_out

// cTSWinProcNeighborhoodUCP (0x34 bytes; RVAs 1.18.0.187): the control panel of the neighbourhood view: the buttons that
// open its pages (families, lots, options, decorations), those of the album and those that move the camera. It also greets
// the player in a neighbourhood that was not visited before, and offers the neighbourhoods of new packs.
//   +0x00 cRZWinProc4 (the game's vtable 0xdf6e3c, 28 slots)
//   +0x08 cITSWinProcNeighborhoodUCP (0xdf6eb0, 7 slots)
//   +0x0c cIGZMessageTarget2 (0xdf6ed0, 4 slots; QueryInterface does not answer it)
class cTSWinProcNeighborhoodUCP : public cRZWinProc4, public cITSWinProcNeighborhoodUCP, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x34;
    static constexpr uint32_t kOriginalVTable = 0xdf6e3c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf6eb0;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdf6ed0;

    enum Control : uint32_t {
        kFamiliesButton = 0x2be6f563,
        kStudentsButton = 0x8e9db60f, // in its place in a university
        kLotsButton = 0x4be6f571,
        kOptionsButton = 0x2bf08bec,
        kDecorationsButton = 0x2d51756d,
        kAlbumButton = 0xacd99323,
        kCustomContentButton = 0x2bf08bed, // "Custom Content Browser"; 0x74a7f9 always disables it
        kTakePictureButton = 0xcd094d26,
        kRecorderButton = 0xed094d4f,
        kNightButton = 0x0fb31a16,
        kZoomInButton = 0x2be6fb48,
        kZoomOutButton = 0x2be6fb4e,
        kRotateLeftButton = 0x2be6fb52,
        kRotateRightButton = 0x2be6fb57,
        kPageAnchor = 0xaaaa, // in a page's window: where it touches the panel
        kNameBar = 0x4be6ed7e, // the panel's sibling, cTSWinProcNeighborhoodName's window
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();

    cTSWinProcNeighborhoodUCP();                    // 0x749a7c
    ~cTSWinProcNeighborhoodUCP() noexcept override; // 0x749b5f (deleting: 0x749c10)
    cTSWinProcNeighborhoodUCP(const cTSWinProcNeighborhoodUCP &) = delete;
    cTSWinProcNeighborhoodUCP &operator=(const cTSWinProcNeighborhoodUCP &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x74b272
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x74b9f8: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x74c0b2: detached
    bool OnGenMessage3(ifaces::cIGZWin *window, int32_t param1) override;         // slot 8, 0x74c1e6: has another size
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x74c071

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);                      // slot 25, 0x74bbf2
    virtual bool OnButtonToggled(ifaces::cIGZWin *, WindowMessage *) { return false; }                // slot 26 (folded)
    virtual bool OnButtonHeld(ifaces::cIGZWin *window, WindowMessage *message);                       // slot 27, 0x74beb7

    // cITSWinProcNeighborhoodUCP (+0x08)
    uint32_t GetMode() override { return mMode; } // slot 3 (folded)
    void SetMode(uint32_t mode) override;         // slot 4, 0x74b2bf
    void Show() override;                         // slot 5, 0x74b8a6
    void Hide() override;                         // slot 6, 0x74a545

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x74a029

    // 0x749ea0: makes a page: a window procedure of class `classId` for the window `script` lays out in `parent`. Its
    // interface `iid` goes to *page.
    bool LoadPage(ifaces::cIGZWin *parent, uint32_t script, uint32_t classId, uint32_t iid, void **page);
    void TellDecorating(bool decorating); // 0x74b545

    // ---- cTSWinProcNeighborhoodUCPEntered.size.cpp ----

    // 0x74a7f9: the neighbourhood is on the screen. Greets the player when it is a new one, else brings the panel up; and
    // offers a neighbourhood of the newest pack that this one has none of. True.
    bool OnNeighborhoodEntered();
    // 0x749c2f: asks whether to add a neighbourhood of the pack, then which. Whether the player added any.
    bool OfferNeighborhood(uint32_t pack);
    bool AskToAdd(uint32_t script);              // 0x74b003: whether the player says yes to the question `script` holds
    void AnnounceInstalledPack(uint32_t pack);   // 0x74b601
    void RemindOfUnusedPacks();                  // 0x74a555: a dialog, when a pack with neighbourhoods has none in use

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                           // +0x10
    MessageIdSet mMessageIds;                                           // +0x14
    uint32_t mMode = kNoMode;                                           // +0x1c
    cRZAutoRefCount<cIGZWinBtn> mCustomContentButton;                   // +0x20: kCustomContentButton
    cRZAutoRefCount<cITSWinProcNeighborhoodSubPanel> mFamiliesPage;     // +0x24: none where no one lives
    cRZAutoRefCount<cITSWinProcNeighborhoodSubPanel> mLotsPage;         // +0x28
    cRZAutoRefCount<cITSWinProcUCPSubPanel> mOptionsPage;               // +0x2c
    cRZAutoRefCount<cITSWinProcNeighborhoodSubPanel> mDecorationsPage;  // +0x30

private:
    void SnapToPanel(ifaces::cIGZWin *page);
    void HidePages();
    void ShowNameBar(bool shown);
    void SelectNewFamily();
    void OnFlythroughStarting();
    void OnAlbumClosed();
    void PlaceOccupant(uint32_t occupant);

    // Runs the dialog `script` lays out, in the middle of the screen, after `prepare`, if there is one: the button that
    // closed it. The hidden dialog is there until its `controls` are let go of.
    uint32_t RunDialog(uint32_t script, cRZAutoRefCount<cIGZScriptableControlSet> &controls,
                       void (*prepare)(ifaces::cIGZWin *dialog));
};
static_assert(sizeof(cTSWinProcNeighborhoodUCP) == cTSWinProcNeighborhoodUCP::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodUCP, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCP, mMode) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCP, mFamiliesPage) == 0x24, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodUCP, mDecorationsPage) == 0x30, "layout");

// The names of neighbourhoods' packages that a setting keeps, by the setting.
namespace visited_neighborhoods {
bool __cdecl Change(const char *setting, const char *name, bool add); // 0x74a731: whether that changed it
bool __cdecl Has(const char *setting, const char *name);              // 0x74b8b8
} // namespace visited_neighborhoods

extern "C" const uint8_t cTSWinProcNeighborhoodUCP_Constructor; // 0x749a7c
extern "C" const uint8_t cTSWinProcNeighborhoodUCP_Destructor;  // 0x749b5f

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCP_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCP_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodUCP_msgtarget_vftable;
inline const void *cTSWinProcNeighborhoodUCP::OwnVTable() { return &ts2_cTSWinProcNeighborhoodUCP_vftable; }
inline const void *cTSWinProcNeighborhoodUCP::OwnFaceVTable() { return &ts2_cTSWinProcNeighborhoodUCP_face_vftable; }
inline const void *cTSWinProcNeighborhoodUCP::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcNeighborhoodUCP_msgtarget_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcNeighborhood.cpp): each runs the member qualified.
struct cTSWinProcNeighborhoodUCPAdapters {
    using Self = cTSWinProcNeighborhoodUCP;
    using Face = cITSWinProcNeighborhoodUCP;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage3(Self *self, void *, ifaces::cIGZWin *window, int32_t param1);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnButtonHeld(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetMode(Face *face, void *, uint32_t mode);
    static void __fastcall Show(Face *face);
    static void __fastcall Hide(Face *face);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
};
