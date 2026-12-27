#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cNotificationHelp1.h"
#include "ui/cITSWinAnimatedBMP.h"
#include "ui/cITSWinProcWantInfoPopup.h"
#include "ui/cTSWinProcUCPSubPanel.h"
#include "ui/cTSWinProcWantThumbnail.h"

#include <cstddef>
#include <cstdint>
#include <deque>
#include <vector>

class cIGZWin;
class cITSWantInstance;
class cITSWantSimulator;
struct WantRefList;

// cITSWinProcPanelWantsAndFears (iid 0x4d8fb504, 9 slots): what the panels that hold the wants and fears panel ask of it.
class cITSWinProcPanelWantsAndFears : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4d8fb504;

    virtual cITSWinProcUCPSubPanel *GetSubPanel() = 0; // slot 3
    virtual void SetNeighbor(int16_t neighborId) = 0;  // slot 4: whose wants; shown by the next UnidentifiedPanel4
    virtual void SetPopupBesidePanel(bool on) = 0;     // slot 5
    virtual void SetScoreIsEmpty(bool on) = 0;         // slot 6
    virtual void SetPopupForOuting(bool on) = 0;       // slot 7
    // slot 8: moves the change of the number of slots on, one step a call. It waits for `canClear` before the wants of the
    // first four slots are cleared, and then for `canOpen` before the new slots open.
    virtual void Animate(bool canClear, bool canOpen) = 0;
};

// cTSWinProcPanelWantsAndFears (0x118 bytes; RVAs 1.18.0.187): the wants and the fears of a Sim. The window has a child for
// each of the seven layouts, which differ in how many wants and fears they have room for; the one that fits is shown.
// Changing the layout is animated: the old one's half that grows is cleared, a picture opens over the new one's, the wants
// roll in and the picture closes again.
//
// Faces: cRZWinProc4 (the game's vtable 0xde6714), cITSWinProcUCPSubPanel (0xde677c at +8) and
// cITSWinProcPanelWantsAndFears (0xde67c0 at +0x14).
class cTSWinProcPanelWantsAndFears : public cTSWinProcUCPSubPanel, public cITSWinProcPanelWantsAndFears {
public:
    static constexpr uint32_t kSize = 0x118;
    static constexpr uint32_t kOriginalVTable = 0xde6714;
    static constexpr uint32_t kOriginalFaceVTable = 0xde677c;
    static constexpr uint32_t kOriginalWantsVTable = 0xde67c0;

    static constexpr uint32_t kLayoutCount = 7;
    static constexpr uint32_t kFirstFearSlot = 100; // a slot's number: a want's index, or this and a fear's

    using Slots = std::deque<uint32_t>;
    using Thumbnails = std::vector<cRZAutoRefCount<cITSWinProcWantThumbnail>>;

    // Where the change of the layout is.
    enum State : uint32_t {
        kStill = 0,
        kFifthWant = 1, // the wants grew from four: waits for canClear
        kWantsGrow = 2,
        kFearsGrow = 3,
        kWantsCleared = 4, // waits for canOpen
        kOpenWants = 5,
        kWantsOpening = 6,
        kWantsClosing = 7,
        kOpenFears = 8,
        kFearsOpening = 9,
        kFearsClosing = 10,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnWantsVTable();

    static cITSWinProcPanelWantsAndFears *Create(); // 0x663523 (__cdecl): a new one, not counted

    cTSWinProcPanelWantsAndFears();                    // 0x662950
    ~cTSWinProcPanelWantsAndFears() noexcept override; // 0x662b72 (deleting: 0x662e14)
    cTSWinProcPanelWantsAndFears(const cTSWinProcPanelWantsAndFears &) = delete;
    cTSWinProcPanelWantsAndFears &operator=(const cTSWinProcPanelWantsAndFears &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x664653
    uint32_t AddRef() override { return cTSWinProcUCPSubPanel::AddRef(); }
    uint32_t Release() override { return cTSWinProcUCPSubPanel::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x663113
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x666a43: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x667313: detached

    // cITSWinProcUCPSubPanel
    void UnidentifiedPanel4() override; // slot 4, 0x6647a6: everything anew, without animations

    // cITSWinProcPanelWantsAndFears
    cITSWinProcUCPSubPanel *GetSubPanel() override { return this; }             // slot 3, 0x662e77
    void SetNeighbor(int16_t neighborId) override { mNeighborId = neighborId; } // slot 4, 0x664b24
    void SetPopupBesidePanel(bool on) override { mPopupBesidePanel = on; }      // slot 5, 0x664b6a
    void SetScoreIsEmpty(bool on) override;                                     // slot 6, 0x664b92
    void SetPopupForOuting(bool on) override { mPopupForOuting = on; }          // slot 7, 0x664bac
    void Animate(bool canClear, bool canOpen) override;                         // slot 8, 0x665de6

    // The layouts. The first two use nothing of the object.
    uint32_t LayoutFor(uint32_t wants, uint32_t fears);                                         // 0x663569
    bool GetLayout(uint32_t layout, uint32_t *windowId, uint32_t *wants, uint32_t *fears);      // 0x6635f8: each may be null
    cIGZWin *LayoutWindow();                                                                    // 0x6635ad: the current one's
    void HideLayout(cIGZWin *window, bool wantsAtOnce, bool fearsAtOnce);                       // 0x66384c: at once, not fading
    void ShowLayout(cIGZWin *window, bool wantsAtOnce, bool fearsAtOnce, bool wants, bool fears); // 0x665144
    // A new thumbnail in the child `id` of a layout's window; its interface `iid` goes to `out`. Uses nothing of the object.
    bool MakeThumbnail(cIGZWin *window, uint32_t id, uint32_t iid, void **out); // 0x662fcc

    // The wants.
    void Refresh(bool rollWants, bool rollFears); // 0x6656d8: from the simulator
    void RefreshWant(uint32_t index);             // 0x666802: replaced in its slot
    void RefreshFear(uint32_t index);             // 0x665a41
    void ClearOtherLayouts();                     // 0x662f1e
    void SelectWant(cITSWantInstance *want);      // 0x6652be: with the popup that describes it; null closes it
    void SelectNothing();                         // 0x6639ae
    void LockWant(cITSWantInstance *want);        // 0x6639b6
    void UnlockWant(cITSWantInstance *want);      // 0x66560d

    // The locked slots, the one locked last at the end.
    int32_t LockLimit();                         // 0x663692: how many the Sim may have
    Slots SlotsOf(cITSWantInstance *want);       // 0x6636dc
    void AddLockedSlots(const Slots &slots);     // 0x665c16: at the end
    void RemoveLockedSlots(const Slots &slots);  // 0x665d21
    void UnlockOverLimit();                      // 0x662e83: the oldest go

    nRZSTD::cNotificationHelp1 mMessages;                       // +0x18: the interface's messages it listens for
    cRZAutoRefCount<cITSWinProcWantInfoPopup> mPopup;           // +0x24
    Thumbnails mWants[kLayoutCount];                            // +0x28
    Thumbnails mFears[kLayoutCount];                            // +0x7c
    // The pictures that open over the slots: the wants' first four, their fifth to seventh, and the fears'.
    cRZAutoRefCount<cITSWinAnimatedBMP> mWantsPicture;          // +0xd0
    cRZAutoRefCount<cITSWinAnimatedBMP> mFifthWantPicture;      // +0xd4
    cRZAutoRefCount<cITSWinAnimatedBMP> mSixthWantPicture;      // +0xd8
    cRZAutoRefCount<cITSWinAnimatedBMP> mFearsPicture;          // +0xdc
    cRZAutoRefCount<cITSWinAnimatedBMP> mSeventhWantPicture;    // +0xe0
    uint32_t mWantCount = 0;                                    // +0xe4: how many the Sim has slots for
    uint32_t mFearCount = 0;                                    // +0xe8
    uint32_t mLockLimit = 0;                                    // +0xec
    uint32_t mLayout = 0;                                       // +0xf0
    uint32_t mShownLayout = 0;                                  // +0xf4: the one before, until the change is shown
    int16_t mNeighborId = 0;                                    // +0xf8
    // +0xfa: the wants popup is placed beside the panel (child 0xd000); else beside the outing's score (0xe00f)
    bool mPopupBesidePanel = true;
    bool mScoreIsEmpty = false;   // +0xfb: the outing's score is empty, for the popup (0x664b92)
    bool mPopupForOuting = false; // +0xfc: the popup is the outing's: the other of two scripts (0x665345)
    State mState = kStill;                                      // +0x100
    Slots mLockedSlots;                                         // +0x104

private:
    cIGZWin *PanelWindow() { return static_cast<cIGZWin *>(GetSecond()); }
    cIGZWin *WindowOfLayout(uint32_t layout);
    cITSWantSimulator *WantsOfNeighbor(); // null without a Sim
    cITSWinProcWantThumbnail *ThumbnailAt(uint32_t slot);
    template <class Visit> void ForEachThumbnail(uint32_t layout, Visit visit);
    void ClearLayout(uint32_t layout);
    void SwitchLayout(bool doWantsGrow);
    void FillSlots(Thumbnails &thumbnails, const WantRefList &wants, uint32_t firstSlot, bool roll);
    void RefreshSlot(cITSWinProcWantThumbnail *thumbnail, const WantRefList &wants, uint32_t index, uint32_t slot);
    void OnSlotCountChanged();
    bool MakePopup();
    void OpenWantsPictures();
    void ShowSlots(uint32_t group);
};
static_assert(sizeof(cTSWinProcPanelWantsAndFears) == cTSWinProcPanelWantsAndFears::kSize, "size");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mMessages) == 0x18, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mPopup) == 0x24, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mWants) == 0x28, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mFears) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mWantsPicture) == 0xd0, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mWantCount) == 0xe4, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mLayout) == 0xf0, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mNeighborId) == 0xf8, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mPopupForOuting) == 0xfc, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mState) == 0x100, "layout");
static_assert(offsetof(cTSWinProcPanelWantsAndFears, mLockedSlots) == 0x104, "layout");

extern "C" const uint8_t cTSWinProcPanelWantsAndFears_Constructor; // 0x662950
extern "C" const uint8_t cTSWinProcPanelWantsAndFears_Destructor;  // 0x662b72

extern "C" const OwnedVTable ts2_cTSWinProcPanelWantsAndFears_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelWantsAndFears_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcPanelWantsAndFears_wants_vftable;
inline const void *cTSWinProcPanelWantsAndFears::OwnVTable() { return &ts2_cTSWinProcPanelWantsAndFears_vftable; }
inline const void *cTSWinProcPanelWantsAndFears::OwnFaceVTable() { return &ts2_cTSWinProcPanelWantsAndFears_face_vftable; }
inline const void *cTSWinProcPanelWantsAndFears::OwnWantsVTable() { return &ts2_cTSWinProcPanelWantsAndFears_wants_vftable; }

// What the panel has its slots' windows visited with (cIGZWin::ChildVisitor); each returns true, to go on.
struct WantSlotVisitors {
    static bool __cdecl SetFadeTimes(cIGZWin *window, uint32_t id, void *child, void *time); // 0x664acc: a uint32_t
    static bool __cdecl Hide(cIGZWin *window, uint32_t id, void *child, void *);             // 0x6637f3
    static bool __cdecl HideAtOnce(cIGZWin *window, uint32_t id, void *child, void *);       // 0x663806: without fading
    static bool __cdecl Show(cIGZWin *window, uint32_t id, void *child, void *);             // 0x6650e7
    static bool __cdecl ShowAtOnce(cIGZWin *window, uint32_t id, void *child, void *);       // 0x6650fc
};

// The game's slot RVAs (src/hook/tables/cTSWinProcPanelsRewardsWantsMotives.cpp).
struct cTSWinProcPanelWantsAndFearsAdapters {
    using Self = cTSWinProcPanelWantsAndFears;
    using Face = cITSWinProcPanelWantsAndFears;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall UnidentifiedPanel4(cITSWinProcUCPSubPanel *face);
    static cITSWinProcUCPSubPanel *__fastcall GetSubPanel(Face *face);
    static void __fastcall SetNeighbor(Face *face, void *, int16_t neighborId);
    static void __fastcall SetPopupBesidePanel(Face *face, void *, bool on);
    static void __fastcall SetScoreIsEmpty(Face *face, void *, bool on);
    static void __fastcall SetPopupForOuting(Face *face, void *, bool on);
    static void __fastcall Animate(Face *face, void *, bool canClear, bool canOpen);
};
