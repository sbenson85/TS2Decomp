#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSWantInstance.h"
#include "ui/cITSWinAnimatedBMP.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cIGZWinBitmap;

// cITSWinProcWantThumbnail (iid 0x4d925c60, 9 slots): one want or fear in the wants and fears panel.
class cITSWinProcWantThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x4d925c60;

    // What it tells its window's parent; the first parameter is the want.
    enum Message : uint32_t {
        kSelectWant = 0x2dd55ce1,
        kUnlockWant = 0x2ea8b9be,
        kLockWant = 0x4dc314af,
    };

    virtual void SetNeighbor(int16_t neighborId) = 0; // slot 3: whose want it is
    // slot 4: shows `want`, or nothing. `isReplaced`: it takes the place of the one before, which goes with an animation;
    // otherwise `isRolled` rolls it in, unless it is locked. `show`: the window is shown with a want and hidden without.
    virtual void SetWant(cITSWantInstance *want, bool isReplaced, bool isRolled, bool show) = 0;
    virtual cITSWantInstance *GetWant() = 0;    // slot 5
    virtual void SetLocked(bool locked) = 0;    // slot 6: the want itself
    virtual void SetSelected(bool selected) = 0; // slot 7
    virtual bool IsSelected() = 0;              // slot 8
};

// cTSWinProcWantThumbnail (0x38 bytes; RVAs 1.18.0.187): the window procedure of one want or fear in the wants and fears
// panel: its picture with the marks for its level, its influence and its lock, and the animations it comes and goes with.
//
// Faces: cRZWinProc4 (the game's vtable 0xde6810) and cITSWinProcWantThumbnail (0xde6878 at +8).
class cTSWinProcWantThumbnail : public cRZWinProc4, public cITSWinProcWantThumbnail {
public:
    static constexpr uint32_t kSize = 0x38;
    static constexpr uint32_t kOriginalVTable = 0xde6810;
    static constexpr uint32_t kOriginalFaceVTable = 0xde6878;

    // The children.
    enum Control : uint32_t {
        kFrame = 0x1000,
        kWantBack = 0x2000,
        kFearBack = 0x3000,
        kFulfilledAnimation = 0x4000,
        kReplacedAnimation = 0x5000,
        kNewWantAnimation = 0x6000,
        kNewFearAnimation = 0x7000,
        kRolledWantAnimation = 0x8000,
        kRolledFearAnimation = 0x9000,
        kPicture = 0xa000,
        // of kPicture
        kLevel2Mark = 0xa,
        kPrimaryIcon = 0xb,
        kSecondaryIcon = 0xc,
        kLockMark = 0xd,
        kButton = 0xe,
        kInfluenceMark = 0xf,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcWantThumbnail();                    // 0x662af4
    ~cTSWinProcWantThumbnail() noexcept override; // 0x662cef (deleting: 0x662e58)
    cTSWinProcWantThumbnail(const cTSWinProcWantThumbnail &) = delete;
    cTSWinProcWantThumbnail &operator=(const cTSWinProcWantThumbnail &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x6646f3
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x663462: animations ending
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x666ff5: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x6673b3: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x667162: its button

    // cITSWinProcWantThumbnail
    void SetNeighbor(int16_t neighborId) override { mNeighborId = neighborId; } // slot 3 (folded)
    void SetWant(cITSWantInstance *want, bool isReplaced, bool isRolled, bool show) override; // slot 4, 0x664bb9
    cITSWantInstance *GetWant() override { return mWant.Get(); }                // slot 5 (folded)
    void SetLocked(bool locked) override;                                       // slot 6, 0x664aeb
    void SetSelected(bool selected) override;                                   // slot 7, 0x664b4c
    bool IsSelected() override { return mIsSelected; }                          // slot 8 (folded)

    void ShowPicture(cITSWantInstance *want); // 0x664cf7: with its marks and tooltip; hidden without a want
    void ShowButton(uint32_t shown);          // 0x663507
    void RedrawFrame();                       // 0x664796
    void StopAnimations();                    // 0x665553: and hides them

    bool mIsSelected = false;                              // +0xc
    int16_t mNeighborId = 0;                               // +0xe
    cRZAutoRefCount<cIGZWin> mWindow;                      // +0x10
    cRZAutoRefCount<cIGZWin> mFrame;                       // +0x14
    cRZAutoRefCount<cIGZWin> mPicture;                     // +0x18
    cRZAutoRefCount<cITSWantInstance> mWant;               // +0x1c
    cRZAutoRefCount<cITSWinAnimatedBMP> mRolledWant;       // +0x20
    cRZAutoRefCount<cITSWinAnimatedBMP> mRolledFear;       // +0x24
    cRZAutoRefCount<cITSWinAnimatedBMP> mFulfilled;        // +0x28: a glow over the want that goes
    cRZAutoRefCount<cITSWinAnimatedBMP> mReplaced;         // +0x2c: the want that goes was not fulfilled
    cRZAutoRefCount<cITSWinAnimatedBMP> mNewWant;          // +0x30: after either, the one that comes
    cRZAutoRefCount<cITSWinAnimatedBMP> mNewFear;          // +0x34

private:
    void StartAnimation(cITSWinAnimatedBMP *animation, cITSWantInstance *want);
    void TellParent(uint32_t message);
    void RecordWant();
    void ShowPrimaryIcon(cITSWantInstance *want);
    void ShowSecondaryIcon(cITSWantInstance *want);
};
static_assert(sizeof(cTSWinProcWantThumbnail) == cTSWinProcWantThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcWantThumbnail, mIsSelected) == 0xc, "layout");
static_assert(offsetof(cTSWinProcWantThumbnail, mNeighborId) == 0xe, "layout");
static_assert(offsetof(cTSWinProcWantThumbnail, mWindow) == 0x10, "layout");
static_assert(offsetof(cTSWinProcWantThumbnail, mWant) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcWantThumbnail, mFulfilled) == 0x28, "layout");
static_assert(offsetof(cTSWinProcWantThumbnail, mNewFear) == 0x34, "layout");

extern "C" const uint8_t cTSWinProcWantThumbnail_Constructor; // 0x662af4
extern "C" const uint8_t cTSWinProcWantThumbnail_Destructor;  // 0x662cef

extern "C" const OwnedVTable ts2_cTSWinProcWantThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcWantThumbnail_face_vftable;
inline const void *cTSWinProcWantThumbnail::OwnVTable() { return &ts2_cTSWinProcWantThumbnail_vftable; }
inline const void *cTSWinProcWantThumbnail::OwnFaceVTable() { return &ts2_cTSWinProcWantThumbnail_face_vftable; }

// The game's slot RVAs (src/hook/tables/cTSWinProcPanelsRewardsWantsMotives.cpp).
struct cTSWinProcWantThumbnailAdapters {
    using Self = cTSWinProcWantThumbnail;
    using Face = cITSWinProcWantThumbnail;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetWant(Face *face, void *, cITSWantInstance *want, bool isReplaced, bool isRolled, bool show);
    static void __fastcall SetLocked(Face *face, void *, bool locked);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
};
