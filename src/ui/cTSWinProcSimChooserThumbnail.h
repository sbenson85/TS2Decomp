#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcCASSimChooser.h"
#include "ui/cTSWinProcThumbnail.h"

#include <cstddef>
#include <cstdint>

class cITSInventory;

// cTSWinProcSimChooserThumbnail (0x80 bytes, class id 0x6b943be0; RVAs are 1.18.0.187): a Sim in the live mode's column of
// the family (cTSWinProcSimChooser): the Sim's picture on a background with the colour of their mood. A click selects the
// Sim, or takes the camera to the one who is selected; a right click makes the camera follow the Sim, or stop. A Sim who isn't at
// home has an icon that says why, a button that looks unavailable, and the reason in the tooltip.
//   +0x00 cRZWinProc4 (game vtable 0xde4b18, 27 slots)
//   +0x08 cITSWinProcSimChooserThumbnail (game vtable 0xde4b88, 7 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xde4ba8, 4 slots)
class cTSWinProcSimChooserThumbnail : public cRZWinProc4,
                                      public cITSWinProcSimChooserThumbnail,
                                      public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x80;
    static constexpr uint32_t kClassId = 0x6b943be0;
    static constexpr uint32_t kOriginalVTable = 0xde4b18;
    static constexpr uint32_t kOriginalFaceVTable = 0xde4b88;
    static constexpr uint32_t kOriginalMessageVTable = 0xde4ba8;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMessageVTable();

    // The window message on which the mood is read again.
    static constexpr uint32_t kUpdateMoodMessage = 0x7ab56431;
    // A Sim's aspiration score has changed: the message's object is the person.
    static constexpr uint32_t kMsgAspirationChanged = 0x2d2fa4e7;

    // Why the Sim isn't here (person data 0x34, and two that UpdateStatus adds for a pet).
    enum Away : uint32_t {
        kAtWork = 0x1,
        kAtSchool = 0x2, // a young adult: at class
        kRanAway = 0x4,
        kSnuckOut = 0x8,
        kPetCoolingDown = 0x10, // a pet that has just learned something (cITSPerson::IsTargetCoolingDown)
        kOnTour = 0x20,
        kOnHike = 0x40,
        kOnJog = 0x80,
        kBanished = 0x100,
        kOnErrands = 0x200,
    };

    cTSWinProcSimChooserThumbnail();                    // 0x62f518
    ~cTSWinProcSimChooserThumbnail() noexcept override; // 0x62f692 (deleting destructor 0x62f7d3)
    cTSWinProcSimChooserThumbnail(const cTSWinProcSimChooserThumbnail &) = delete;
    cTSWinProcSimChooserThumbnail &operator=(const cTSWinProcSimChooserThumbnail &) = delete;

    static cITSWinProcSimChooserThumbnail *__cdecl Create(); // 0x62f9f9: the class factory; not counted

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x62fcb5
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x62f987
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x631a41
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x631e01
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x631d6e
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x631e6f
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message);       // slot 25, 0x631c47
    virtual bool OnButtonRightClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 26, 0x631cf4

    // cITSWinProcSimChooserThumbnail (+0x08)
    void SetSim(cITSPerson *person) override;                       // slot 3, 0x62fffc
    cITSPerson *GetSim() override { return mPerson.Get(); }         // slot 4 (folded 0x1e0950)
    ifaces::cIGZWin *GetWindow() override { return mWindow.Get(); } // slot 5 (folded 0x16e970)
    void SetSelected(bool selected) override;                       // slot 6, 0x63009e

    // cIGZMessageTarget2 (+0x0c)
    bool DoMessage(void *message) override; // slot 3, 0x62f84e

    void UpdateAspiration(bool force); // 0x630114: the look of a Sim with platinum aspiration, or else the mood
    void UpdateMood();                 // 0x63145b: the background's colour
    void UpdateSelected();             // 0x63163d
    void UpdateStatus(bool force);     // 0x6302c5: the icon and the tooltip, when why the Sim is away has changed

    // DEVIATION(init): 0x62f518 leaves mGuid and mAway unset.
    uint32_t mGuid = 0;                                 // +0x10: the Sim's
    uint32_t mAway = 0;                                 // +0x14: Away bits
    cRZString mName;                                    // +0x18: the Sim's
    bool mSelected = false;                             // +0x38
    bool mPlatinum = false;                             // +0x39: the background shows that, not the mood
    nRZSTD::cNotificationHelp1 mWindowMessages;         // +0x3c
    MessageIdSet mMessageIds;                           // +0x48
    bool mIsPet = false;                                // +0x50
    cRZAutoRefCount<cITSWinProcThumbnail> mThumbnail;   // +0x54
    cRZAutoRefCount<cITSPerson> mPerson;                // +0x58
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;           // +0x5c
    cRZAutoRefCount<cIGZBuffer> mMoodColors;            // +0x60: a column of colours, the best mood's at the top
    cRZAutoRefCount<cIGZWinBtn> mButton;                // +0x64
    cRZAutoRefCount<cIGZWinBtn> mAwayButton;            // +0x68: in the other's place while the Sim is away
    cRZAutoRefCount<ifaces::cIGZWin> mFollowedMark;     // +0x6c: shown while the camera follows the Sim
    cRZAutoRefCount<ifaces::cIGZWin> mPlatinumPicture;  // +0x70
    cRZAutoRefCount<cITSObjectSelector> mVacationBenefits; // +0x74: the object that has the vacation benefits' texts
    cRZAutoRefCount<cITSObjectSelector> mWitchController;  // +0x78: and the one with the niceness potion's
    // +0x7c. Never set: only the constructor (null) and the destructor touch it
    cRZAutoRefCount<cIGZUnknown> mUnidentified7C;

private:
    bool IsFollowed();
    void ShowAwayIcon();
    cRZString StatusText();
    void AppendVacationBenefits(cITSInventory &inventory, cRZString &text);
    void AppendNiceness(cITSInventory &inventory, cRZString &text);
};

static_assert(sizeof(cTSWinProcSimChooserThumbnail) == cTSWinProcSimChooserThumbnail::kSize, "size");
static_assert(offsetof(cTSWinProcSimChooserThumbnail, mGuid) == 0x10 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mAway) == 0x14 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mName) == 0x18 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mSelected) == 0x38 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mPlatinum) == 0x39 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mWindowMessages) == 0x3c &&
                  offsetof(cTSWinProcSimChooserThumbnail, mMessageIds) == 0x48 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mIsPet) == 0x50 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mThumbnail) == 0x54 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mPerson) == 0x58 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mWindow) == 0x5c &&
                  offsetof(cTSWinProcSimChooserThumbnail, mMoodColors) == 0x60 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mButton) == 0x64 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mAwayButton) == 0x68 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mFollowedMark) == 0x6c &&
                  offsetof(cTSWinProcSimChooserThumbnail, mPlatinumPicture) == 0x70 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mVacationBenefits) == 0x74 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mWitchController) == 0x78 &&
                  offsetof(cTSWinProcSimChooserThumbnail, mUnidentified7C) == 0x7c,
              "layout");

extern "C" const uint8_t cTSWinProcSimChooserThumbnail_Constructor; // 0x62f518
extern "C" const uint8_t cTSWinProcSimChooserThumbnail_Destructor;  // 0x62f692
extern "C" const OwnedVTable ts2_cTSWinProcSimChooserThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimChooserThumbnail_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcSimChooserThumbnail_msg_vftable;
inline const void *cTSWinProcSimChooserThumbnail::OwnVTable() { return &ts2_cTSWinProcSimChooserThumbnail_vftable; }
inline const void *cTSWinProcSimChooserThumbnail::OwnFaceVTable()
{
    return &ts2_cTSWinProcSimChooserThumbnail_face_vftable;
}
inline const void *cTSWinProcSimChooserThumbnail::OwnMessageVTable()
{
    return &ts2_cTSWinProcSimChooserThumbnail_msg_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcSimChooser.cpp).
struct cTSWinProcSimChooserThumbnailAdapters {
    using Self = cTSWinProcSimChooserThumbnail;
    using Face = cITSWinProcSimChooserThumbnail;
    using Window = ifaces::cIGZWin;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoWinProcMessage(Self *self, void *, Window *window, WindowMessage *message);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnCommand(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnTick(Self *self, void *, Window *window);
    static bool __fastcall OnButtonClick(Self *self, void *, Window *window, WindowMessage *message);
    static bool __fastcall OnButtonRightClick(Self *self, void *, Window *window, WindowMessage *message);
    static void __fastcall SetSim(Face *face, void *, cITSPerson *person);
    static void __fastcall SetSelected(Face *face, void *, bool selected);
    static bool __fastcall DoMessage(cIGZMessageTarget2 *face, void *, void *message);
    static void __fastcall UpdateAspiration(Self *self, void *, bool force);
    static void __fastcall UpdateMood(Self *self);
    static void __fastcall UpdateSelected(Self *self);
    static void __fastcall UpdateStatus(Self *self, void *, bool force);
};
