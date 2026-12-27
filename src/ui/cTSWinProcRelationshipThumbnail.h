#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"

#include <cstddef>
#include <cstdint>

// cITSWinProcRelationshipThumbnail (iid 0x6ba17dc8, 7 slots): the +8 face, through which the relationship panel fills
// its cells.
class cITSWinProcRelationshipThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6ba17dc8;

    // Slot 3: what to show, null to show nothing; `showLevel`: with the mark for the relationship's level of kind 1.
    virtual void SetRelationship(cITSUIBridgeRelationshipInfo *relationship, bool showLevel) = 0;
    virtual void SetSelected(bool selected) = 0; // slot 4
    virtual uint32_t GetId() = 0;                // slot 5: the other's person data id
    virtual cIGZWin *GetWindow() = 0;            // slot 6
};

// cTSWinProcRelationshipThumbnail (0x94 bytes; RVAs 1.18.0.187): one relationship of the selected Sim in the panel's
// grid: the other's portrait, the daily and the lifetime score as numbers and bars, and icons for what the two are to
// each other. With testing cheats on, the player can drag the bars.
//   +0x00 cRZWinProc4 (the game's vtable 0xde6348, 25 slots)
//   +0x08 cITSWinProcRelationshipThumbnail (0xde63b0, 7 slots)
class cTSWinProcRelationshipThumbnail : public cRZWinProc4, public cITSWinProcRelationshipThumbnail {
public:
    static constexpr uint32_t kSize = 0x94;
    static constexpr uint32_t kOriginalVTable = 0xde6348;
    static constexpr uint32_t kOriginalFaceVTable = 0xde63b0;

    enum Control : uint32_t {
        kDailyBar = 0xa1,
        kLifetimeBar = 0xa2,
        kPortrait = 0xa3, // its image has the shape the portrait is cut to
        kButton = 0xa4,
        kCrushIcon = 0xa5,
        kFriendIcon = 0xa6,
        kRomanceIcon = 0xa7,
        kBestFriendIcon = 0xa8,
        kDailyText = 0xa9,
        kLifetimeText = 0xaa,
        kFamilyMark = 0xab,
        kFirstLevelMark = 0xc0,
        kFirstPetMark = 0xc5,
        kRatioAClock = 0xf0,
        kRatioBClock = 0xfa,
    };
    static constexpr int kLevelMarks = 5;
    static constexpr int kPetMarks = 9;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcRelationshipThumbnail();                    // 0x65e501
    ~cTSWinProcRelationshipThumbnail() noexcept override; // 0x65e66e (deleting: 0x65eaee)
    cTSWinProcRelationshipThumbnail(const cTSWinProcRelationshipThumbnail &) = delete;
    cTSWinProcRelationshipThumbnail &operator=(const cTSWinProcRelationshipThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x65fbff
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x660f5c: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x6616c1: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x66147f

    // cITSWinProcRelationshipThumbnail
    void SetRelationship(cITSUIBridgeRelationshipInfo *relationship, bool showLevel) override; // slot 3, 0x65fd7e
    void SetSelected(bool selected) override;          // slot 4, 0x660088
    uint32_t GetId() override { return mId; }          // slot 5 (folded)
    cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 6 (folded)

    // The parts of the thumbnail, from the relationship.
    bool InvolvesPet();        // 0x65f40c: the other or the selected Sim
    void ShowName();           // 0x660e92: as the button's tooltip
    void ShowDailyScore();     // 0x660c9f: and the icons for a crush and a friend
    void ShowLifetimeScore();  // 0x6608bf: and the icons for a romance and a best friend or enemy
    void ShowFamilyMark();     // 0x6607b0
    void ShowLevelMark();      // 0x6605d8
    void ShowRatioA();         // 0x6607eb
    void ShowRatioB();         // 0x6606b4: only while ratio A is nothing
    void ShowPetMarks();       // 0x660a0f
    void ShowPortrait();       // 0x660d93

    uint32_t mId = 0;                                    // +0x0c: the other's person data id
    cRZAutoRefCount<cIGZWin> mWindow;                    // +0x10
    cRZAutoRefCount<cIGZWin> mFamilyMark;                // +0x14
    cRZAutoRefCount<cIGZWinBitmap> mCrushIcon;           // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mFriendIcon;          // +0x1c
    cRZAutoRefCount<cIGZWinBitmap> mRomanceIcon;         // +0x20
    cRZAutoRefCount<cIGZWinBitmap> mBestFriendIcon;      // +0x24
    cRZAutoRefCount<cIGZWinBitmap> mPortrait;            // +0x28
    cRZAutoRefCount<cIGZBuffer> mPortraitMask;           // +0x2c
    cRZAutoRefCount<cIGZWinBtn> mButton;                 // +0x30
    cRZAutoRefCount<cIGZWinText> mDailyText;             // +0x34
    cRZAutoRefCount<cIGZWinText> mLifetimeText;          // +0x38
    cRZAutoRefCount<cIGZWinBitmap> mLevelMarks[kLevelMarks]; // +0x3c
    cRZAutoRefCount<cIGZWinBitmap> mPetMarks[kPetMarks]; // +0x50
    cRZAutoRefCount<cIGZWinBitmap> mRatioAClock;         // +0x74
    cRZAutoRefCount<cIGZWinBitmap> mRatioBClock;         // +0x78
    int32_t mRatioAFrame = 0;                            // +0x7c: the frame the clock shows, from 1; 0 while hidden
    int32_t mRatioBFrame = 0;                            // +0x80
    bool mShowLevel = false;                             // +0x84
    cRZAutoRefCount<cITSWinProcFillBar> mDailyBar;       // +0x88
    cRZAutoRefCount<cITSWinProcFillBar> mLifetimeBar;    // +0x8c
    cRZAutoRefCount<cITSUIBridgeRelationshipInfo> mRelationship; // +0x90

private:
    void AttachBar(uint32_t control, cRZAutoRefCount<cITSWinProcFillBar> &bar);
    void StoreDraggedScores();
};
static_assert(sizeof(cTSWinProcRelationshipThumbnail) == cTSWinProcRelationshipThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mId) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mCrushIcon) == 0x18, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mPortrait) == 0x28, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mDailyText) == 0x34, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mLevelMarks) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mPetMarks) == 0x50, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mRatioAClock) == 0x74, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mRatioAFrame) == 0x7c, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mShowLevel) == 0x84, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mDailyBar) == 0x88, "layout");
static_assert(offsetof(cTSWinProcRelationshipThumbnail, mRelationship) == 0x90, "layout");

extern "C" const uint8_t cTSWinProcRelationshipThumbnail_Constructor; // 0x65e501
extern "C" const uint8_t cTSWinProcRelationshipThumbnail_Destructor;  // 0x65e66e

extern "C" const OwnedVTable ts2_cTSWinProcRelationshipThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRelationshipThumbnail_face_vftable;
inline const void *cTSWinProcRelationshipThumbnail::OwnVTable() { return &ts2_cTSWinProcRelationshipThumbnail_vftable; }
inline const void *cTSWinProcRelationshipThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcRelationshipThumbnail_face_vftable;
}

// 0x65fe1f (__stdcall): shows picture `icon` of the relationship icons in `bitmap`, with its name as the caption.
// Nothing without a bitmap; without an image in it, only the caption is set.
void __stdcall ShowRelationshipIcon(cIGZWinBitmap *bitmap, uint32_t icon);

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcRelationshipThumbnailAdapters {
    using Self = cTSWinProcRelationshipThumbnail;
    using Face = cITSWinProcRelationshipThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetRelationship(Face *face, void *, cITSUIBridgeRelationshipInfo *relationship, bool showLevel);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static bool __fastcall InvolvesPet(Self *self);
    static void __fastcall ShowName(Self *self);
    static void __fastcall ShowDailyScore(Self *self);
    static void __fastcall ShowLifetimeScore(Self *self);
    static void __fastcall ShowFamilyMark(Self *self);
    static void __fastcall ShowLevelMark(Self *self);
    static void __fastcall ShowRatioA(Self *self);
    static void __fastcall ShowRatioB(Self *self);
    static void __fastcall ShowPetMarks(Self *self);
    static void __fastcall ShowPortrait(Self *self);
};
