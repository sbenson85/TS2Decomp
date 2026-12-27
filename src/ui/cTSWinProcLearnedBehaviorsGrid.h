#pragma once
#include "game/owned.h"
#include "misc/SmallVirtuals.h" // cTSUISimCtrl
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ui/cTSWinProcGrid2.h"
#include "ui/cTSWinProcGridThumbnail.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZWinText;
class cITSLearnedBehavior;
class cITSWinProcFillBar;

// cTSWinProcLearnedBehaviorThumbnail (iid 0x5171c6dc, 0x28 bytes, game vtable 0xe02a24, 30 slots; RVAs 1.18.0.187): one
// thing a pet can learn in a cTSWinProcLearnedBehaviorsGrid: its picture, its name as the tooltip and how far it is.
class cTSWinProcLearnedBehaviorThumbnail : public cTSWinProcGridThumbnail {
public:
    static constexpr uint32_t kIID = 0x5171c6dc;
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kOriginalVTable = 0xe02a24;

    enum Control : uint32_t { kMask = 1, kLabel = 4, kProgress = 0xaa };

    static const void *OwnVTable();

    explicit cTSWinProcLearnedBehaviorThumbnail(bool describes); // 0x7d4f63
    ~cTSWinProcLearnedBehaviorThumbnail() noexcept override;     // 0x7d4fa4 (deleting: 0x7d5027)

    bool QueryInterface(uint32_t riid, void **ppv) override;                      // slot 0, 0x7d5055
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d5318
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d5468
    uint32_t GetItemId() override;                                                // slot 25, 0x7d5046

    void SetBehavior(cITSLearnedBehavior *behavior, bool refresh); // 0x7d52d1
    void Refresh();                                                // 0x7d507f
    void ShowProgress();                                           // 0x7d52f2

    cRZAutoRefCount<cITSWinProcFillBar> mProgress;  // +0x14
    cRZAutoRefCount<cIGZBuffer> mMask;              // +0x18: the script's picture, the shape of ours
    bool mDescribes;                                // +0x1c: the tooltips have the description, too
    cRZAutoRefCount<cITSLearnedBehavior> mBehavior; // +0x20
    cRZAutoRefCount<cIGZWinBtn> mLabel;             // +0x24
};

static_assert(sizeof(cTSWinProcLearnedBehaviorThumbnail) == cTSWinProcLearnedBehaviorThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcLearnedBehaviorThumbnail, mProgress) == 0x14, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorThumbnail, mMask) == 0x18, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorThumbnail, mDescribes) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorThumbnail, mBehavior) == 0x20, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorThumbnail, mLabel) == 0x24, "layout");

// cTSWinProcLearnedBehaviorPopup (0xa0 bytes; game vtables 0xdfcb10, 30 slots, and +0x08 0xdfcb8c, 21 slots): what the
// selected behaviour is, next to the grid.
class cTSWinProcLearnedBehaviorPopup : public cTSWinProcPopup {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xdfcb10;
    static constexpr uint32_t kOriginalFaceVTable = 0xdfcb8c;
    static constexpr uint32_t kScriptInstance = 0x49065011; // the badge popup's

    enum Control : uint32_t { kName = 0xa1, kDescription = 0xa2, kPicture = 0xa4 };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcLearnedBehaviorPopup();                    // 0x77f6a4
    ~cTSWinProcLearnedBehaviorPopup() noexcept override; // 0x77f7b8 (deleting: 0x77f927)

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7d5796
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7d58ab
    uint32_t GetScriptInstance() override { return kScriptInstance; }             // slot 25, folded 0x77e8f5

    void SetBehavior(cITSLearnedBehavior *behavior); // 0x7d54a6: nothing for null or before the script is loaded

    cRZAutoRefCount<cIGZBuffer> mMask;         // +0x90: the picture the script puts in the popup
    cRZAutoRefCount<cIGZWinBitmap> mPicture;   // +0x94
    cRZAutoRefCount<ifaces::cIGZWin> mName;    // +0x98
    cRZAutoRefCount<cIGZWinText> mDescription; // +0x9c
};

static_assert(sizeof(cTSWinProcLearnedBehaviorPopup) == cTSWinProcLearnedBehaviorPopup::kSize, "size");
static_assert(offsetof(cTSWinProcLearnedBehaviorPopup, mMask) == 0x90, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorPopup, mDescription) == 0x9c, "layout");

// What a pet has learned, as the simulator collects it (the storage is the allocator service's).
class LearnedBehaviorVector : public ServiceRefVector {
public:
    LearnedBehaviorVector() : ServiceRefVector{} {}
    ~LearnedBehaviorVector() { ReleaseAndFree(); }
    LearnedBehaviorVector(const LearnedBehaviorVector &) = delete;
    LearnedBehaviorVector &operator=(const LearnedBehaviorVector &) = delete;
    cITSLearnedBehavior *operator[](uint32_t index) const { return static_cast<cITSLearnedBehavior *>(mFirst[index]); }
};
static_assert(sizeof(LearnedBehaviorVector) == 12, "size");

// cTSWinProcLearnedBehaviorsGrid (iid 0x5171c0e8, 0x1a4 bytes; game vtables 0xdfca14, +0x08 0xdfcad4, +0x0c 0xdfcae8 and
// +0x160 0xdfcafc): what the pet that the cTSUISimCtrl holds has learned, of the kinds the script asks for.
class cTSWinProcLearnedBehaviorsGrid : public cTSWinProcGrid2, public cTSUISimCtrl {
public:
    static constexpr uint32_t kIID = 0x5171c0e8;
    static constexpr uint32_t kSize = 0x1a4;
    static constexpr uint32_t kOriginalVTable = 0xdfca14;
    static constexpr uint32_t kOriginalGridVTable = 0xdfcad4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xdfcae8;
    static constexpr uint32_t kOriginalSimCtrlVTable = 0xdfcafc;

    enum Control : uint32_t { kHeader = 0x1007, kProperties = 0x3000, kNothingText = 0x3151e9e4 };

    static const void *OwnVTable();
    static const void *OwnGridVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnSimCtrlVTable();

    cTSWinProcLearnedBehaviorsGrid();                    // 0x77f6f0
    ~cTSWinProcLearnedBehaviorsGrid() noexcept override; // 0x77f841 (deleting: 0x77f949)

    bool QueryInterface(uint32_t riid, void **ppv) override;                             // slot 0, 0x77fb04
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 6, 0x77fe99
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 7, 0x77ff81
    uint32_t GetItemCount() override { return mBehaviors.Size(); }                       // slot 25, folded 0x77f9e3
    bool PopulateCell(GridCell *cell, uint32_t index) override;                          // slot 27, 0x77fd6b
    uint32_t GetItemIndex(uint32_t itemId) override;                                     // slot 31, 0x77f99f
    bool OnItemSelected(ifaces::cIGZWin *window, const WindowMessage *message) override; // slot 40, 0x77ffc1
    cTSWinProcGridThumbnail *CreateThumbnail() override;                                 // slot 46, 0x77f96b

    void UpdateLayout() override; // +0x08 slot 3, 0x77fb42
    void Refresh() override;      // +0x160 slot 3, 0x77fc98: UpdateLayout

    void CollectBehaviors();                    // 0x77fca3
    cITSLearnedBehavior *GetSelectedBehavior(); // 0x77f9f3: null without a selection
    bool LoadPopup();                           // 0x77fa83: whether there is one
    void ShowPopup(ifaces::cIGZWin *window);    // 0x77fdea: clear of `window`, or of the grid's for null

    cRZAutoRefCount<ifaces::cIGZWin> mNothingText;          // +0x168: shown when there is nothing to show
    cRZAutoRefCount<cIGZWinText> mHeader;                   // +0x16c: what the popup points at
    cRZAutoRefCount<cTSWinProcLearnedBehaviorPopup> mPopup; // +0x170
    LearnedBehaviorVector mBehaviors;                       // +0x174
    uint32_t mKinds = 0xffffffff;                           // +0x180: a bit for each cITSLearnedBehavior::GetKind
    cRZString mNothingFormat;                               // +0x184: mNothingText as the script has it
};

static_assert(sizeof(cTSWinProcLearnedBehaviorsGrid) == cTSWinProcLearnedBehaviorsGrid::kSize, "size");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mNothingText) == 0x168, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mHeader) == 0x16c, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mPopup) == 0x170, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mBehaviors) == 0x174, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mKinds) == 0x180, "layout");
static_assert(offsetof(cTSWinProcLearnedBehaviorsGrid, mNothingFormat) == 0x184, "layout");

extern "C" const uint8_t cTSWinProcLearnedBehaviorThumbnail_Constructor; // 0x7d4f63
extern "C" const uint8_t cTSWinProcLearnedBehaviorThumbnail_Destructor;  // 0x7d4fa4
extern "C" const uint8_t cTSWinProcLearnedBehaviorPopup_Constructor;     // 0x77f6a4
extern "C" const uint8_t cTSWinProcLearnedBehaviorPopup_Destructor;      // 0x77f7b8
extern "C" const uint8_t cTSWinProcLearnedBehaviorsGrid_Constructor;     // 0x77f6f0
extern "C" const uint8_t cTSWinProcLearnedBehaviorsGrid_Destructor;      // 0x77f841

extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorPopup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorPopup_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorsGrid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorsGrid_grid_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorsGrid_msgtarget_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcLearnedBehaviorsGrid_simctrl_vftable;
inline const void *cTSWinProcLearnedBehaviorThumbnail::OwnVTable()
{
    return &ts2_cTSWinProcLearnedBehaviorThumbnail_vftable;
}
inline const void *cTSWinProcLearnedBehaviorPopup::OwnVTable() { return &ts2_cTSWinProcLearnedBehaviorPopup_vftable; }
inline const void *cTSWinProcLearnedBehaviorPopup::OwnFaceVTable()
{
    return &ts2_cTSWinProcLearnedBehaviorPopup_face_vftable;
}
inline const void *cTSWinProcLearnedBehaviorsGrid::OwnVTable() { return &ts2_cTSWinProcLearnedBehaviorsGrid_vftable; }
inline const void *cTSWinProcLearnedBehaviorsGrid::OwnGridVTable()
{
    return &ts2_cTSWinProcLearnedBehaviorsGrid_grid_vftable;
}
inline const void *cTSWinProcLearnedBehaviorsGrid::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcLearnedBehaviorsGrid_msgtarget_vftable;
}
inline const void *cTSWinProcLearnedBehaviorsGrid::OwnSimCtrlVTable()
{
    return &ts2_cTSWinProcLearnedBehaviorsGrid_simctrl_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPetDialogs.cpp): each runs the member qualified; the calls inside stay
// virtual, as the original's.
struct cTSWinProcLearnedBehaviorThumbnailAdapters {
    using Self = cTSWinProcLearnedBehaviorThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetItemId(Self *self);
    static void __fastcall SetBehavior(Self *self, void *, cITSLearnedBehavior *behavior, bool refresh);
    static void __fastcall Refresh(Self *self);
    static void __fastcall ShowProgress(Self *self);
};

struct cTSWinProcLearnedBehaviorPopupAdapters {
    using Self = cTSWinProcLearnedBehaviorPopup;
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetBehavior(Self *self, void *, cITSLearnedBehavior *behavior);
};

struct cTSWinProcLearnedBehaviorsGridAdapters {
    using Self = cTSWinProcLearnedBehaviorsGrid;
    using GridCell = cTSWinProcGrid::GridCell;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall PopulateCell(Self *self, void *, GridCell *cell, uint32_t index);
    static uint32_t __fastcall GetItemIndex(Self *self, void *, uint32_t itemId);
    static bool __fastcall OnItemSelected(Self *self, void *, ifaces::cIGZWin *window, const WindowMessage *message);
    static cTSWinProcGridThumbnail *__fastcall CreateThumbnail(Self *self);
    static void __fastcall UpdateLayout(cITSWinProcGrid *face);
    static void __fastcall RefreshSim(cTSUISimCtrl *face);
    static void __fastcall CollectBehaviors(Self *self);
    static cITSLearnedBehavior *__fastcall GetSelectedBehavior(Self *self);
    static bool __fastcall LoadPopup(Self *self);
    static void __fastcall ShowPopup(Self *self, void *, ifaces::cIGZWin *window);
};
