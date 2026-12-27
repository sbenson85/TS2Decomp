#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cIGZWinText.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZWinProc4.h"
#include "ui/cIGZWinBitmap.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
struct cRZStringVector;
namespace ifaces {
class cIGZWin;
}

namespace TokenizeRZStringAdapters {
// 0x1ad41d (__thiscall on cRZString, ret 8): hook ABI adapter; splits `self` on any character in `delimiters`,
// clearing and populating `out`. Returns false if `delimiters` is null or `self` is empty.
bool __fastcall TokenizeRZString(const cIGZString *self, void *, const char *delimiters, cRZStringVector *out);
} // namespace TokenizeRZStringAdapters
using TokenizeRZStringAdapters::TokenizeRZString;

// cITSWinProcVacationCollection (iid 0xf35ec5ac, 4 slots): face at +8 of cTSWinProcVacationCollection
// (game vtable 0xdf1f20).
class cITSWinProcVacationCollection : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0xf35ec5ac;

    virtual bool ShowModal() = 0; // slot 3, 0x70c149
};

// cTSWinProcVacationCollection (0x58 bytes; RVAs 1.18.0.187): modal dialog displaying the selected Sim's
// 45 vacation mementos across two pages, progress meter, rating stars, and summary text.
//   +0x00 cRZWinProc4 (vtable 0xdf1ea0, 31 slots)
//   +0x08 cITSWinProcVacationCollection (vtable 0xdf1f20, 4 slots)
//
// Standalone shape: constructor, destructor, factory 0x70bd67, TokenizeRZString (0x1ad41d), and every own
// virtual slot body are hooked to ours. Caller factory cTSWinProcPanelMemories::vf13 (0x789476) is left
// unhooked; hooking the constructor ensures both factories produce objects with our vtables. Folded bodies
// shared_vf_6f6b44 (slot 3, DoWinProcMessage) and shared_vf_5d6cc9 (slot 13, OnCommand) are overridden
// cleanly without hooking the shared bodies.
class cTSWinProcVacationCollection : public cRZWinProc4, public cITSWinProcVacationCollection {
public:
    static constexpr uint32_t kSize = 0x58;
    static constexpr uint32_t kOriginalVTable = 0xdf1ea0;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf1f20;

    static constexpr uint32_t kDefaultScriptInstance = 0xacdc6300;
    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kKeyEscape = 0x1b;
    static constexpr uint32_t kMementoCount = 45; // 0x2d
    static constexpr uint32_t kStarCount = 5;

    static constexpr uint32_t kControlTitleText = 0x1000;
    static constexpr uint32_t kControlPrevBtn = 0x1004;
    static constexpr uint32_t kControlNextBtn = 0x1005;
    static constexpr uint32_t kControlStarBase = 0x1501;
    static constexpr uint32_t kControlSubtitleText = 0x2000;
    static constexpr uint32_t kControlDescText = 0x2001;
    static constexpr uint32_t kControlMeterHost = 0x3000;
    static constexpr uint32_t kControlPage1 = 0xa001;
    static constexpr uint32_t kControlPage2 = 0xa002;
    static constexpr uint32_t kControlCloseBtn = 0xaaaa;

    static constexpr uint32_t kMeterClassId = 0x4bdf049e;
    static constexpr uint32_t kMeterIid = 0x8cb60e2d;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcVacationCollection();                    // 0x70bbab
    ~cTSWinProcVacationCollection() noexcept override; // 0x70bc31 (deleting dtor 0x70bd48)

    cTSWinProcVacationCollection(const cTSWinProcVacationCollection &) = delete;
    cTSWinProcVacationCollection &operator=(const cTSWinProcVacationCollection &) = delete;

    // 0x70bd67 (__cdecl): allocates and constructs a cTSWinProcVacationCollection, returning its +8 face.
    static cITSWinProcVacationCollection *__cdecl Create();

    // cIGZUnknown (both faces; compiler emits +8 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x70bea4 (thunk 0x70bee1)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3 (folded 0x6f6b44)
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x70c279
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x70c7fa
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13 (folded 0x5d6cc9)

    // New primary-face virtuals (slots 25..30)
    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x70c730
    virtual bool Accept();                                                       // slot 26, 0x70be8c
    virtual bool Cancel();                                                       // slot 27, 0x70be74
    virtual bool LoadDialog();                                                   // slot 28, 0x70bdaa
    virtual void UpdateLabels();                                                 // slot 29, 0x70bfa2
    virtual void UpdateStars();                                                  // slot 30, 0x70bee9

    // cITSWinProcVacationCollection (face +8)
    bool ShowModal() override; // slot 3, 0x70c149

    cRZAutoRefCount<ifaces::cIGZWin> mWindow;                  // +0x0c
    cRZAutoRefCount<cIGZWinBtn> mCloseBtn;                     // +0x10
    cRZAutoRefCount<cIGZWinBtn> mPrevBtn;                      // +0x14
    cRZAutoRefCount<cIGZWinBtn> mNextBtn;                      // +0x18
    cRZAutoRefCount<cIGZWinText> mTitleText;                   // +0x1c
    cRZAutoRefCount<cIGZWinText> mSubtitleText;                // +0x20
    cRZAutoRefCount<cIGZWinText> mDescText;                    // +0x24
    uint32_t mScriptInstance = kDefaultScriptInstance;         // +0x28
    bool mShowing = false;                                     // +0x2c
    cRZAutoRefCount<cIGZWinBitmap> mStarImages[kStarCount];    // +0x30..+0x40
    cRZAutoRefCount<cIGZUnknown> mProgressBar;                 // +0x44
    cRZAutoRefCount<ifaces::cIGZWin> mPage1;                   // +0x48
    cRZAutoRefCount<ifaces::cIGZWin> mPage2;                   // +0x4c
    uint32_t mEarnedCount = 0;                                 // +0x50
    cRZAutoRefCount<cIGZUnknown> mPerson;                      // +0x54
};

static_assert(sizeof(cTSWinProcVacationCollection) == cTSWinProcVacationCollection::kSize,
              "cTSWinProcVacationCollection size");
static_assert(offsetof(cTSWinProcVacationCollection, mWindow) == 0x0c, "mWindow offset");
static_assert(offsetof(cTSWinProcVacationCollection, mCloseBtn) == 0x10, "mCloseBtn offset");
static_assert(offsetof(cTSWinProcVacationCollection, mPrevBtn) == 0x14, "mPrevBtn offset");
static_assert(offsetof(cTSWinProcVacationCollection, mNextBtn) == 0x18, "mNextBtn offset");
static_assert(offsetof(cTSWinProcVacationCollection, mTitleText) == 0x1c, "mTitleText offset");
static_assert(offsetof(cTSWinProcVacationCollection, mSubtitleText) == 0x20, "mSubtitleText offset");
static_assert(offsetof(cTSWinProcVacationCollection, mDescText) == 0x24, "mDescText offset");
static_assert(offsetof(cTSWinProcVacationCollection, mScriptInstance) == 0x28, "mScriptInstance offset");
static_assert(offsetof(cTSWinProcVacationCollection, mShowing) == 0x2c, "mShowing offset");
static_assert(offsetof(cTSWinProcVacationCollection, mStarImages) == 0x30, "mStarImages offset");
static_assert(offsetof(cTSWinProcVacationCollection, mProgressBar) == 0x44, "mProgressBar offset");
static_assert(offsetof(cTSWinProcVacationCollection, mPage1) == 0x48, "mPage1 offset");
static_assert(offsetof(cTSWinProcVacationCollection, mPage2) == 0x4c, "mPage2 offset");
static_assert(offsetof(cTSWinProcVacationCollection, mEarnedCount) == 0x50, "mEarnedCount offset");
static_assert(offsetof(cTSWinProcVacationCollection, mPerson) == 0x54, "mPerson offset");

extern "C" const uint8_t cTSWinProcVacationCollection_Constructor; // 0x70bbab
extern "C" const uint8_t cTSWinProcVacationCollection_Destructor;  // 0x70bc31

extern "C" const OwnedVTable ts2_cTSWinProcVacationCollection_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcVacationCollection_face_vftable;
inline const void *cTSWinProcVacationCollection::OwnVTable() { return &ts2_cTSWinProcVacationCollection_vftable; }
inline const void *cTSWinProcVacationCollection::OwnFaceVTable()
{
    return &ts2_cTSWinProcVacationCollection_face_vftable;
}

struct cTSWinProcVacationCollectionAdapters {
    using Self = cTSWinProcVacationCollection;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);            // 0x70bea4
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                  // 0x70bd48
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x70c279
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x70c7fa
    static bool __fastcall OnButtonClick(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                    // 0x70c730
    static bool __fastcall Accept(Self *self);                                                       // 0x70be8c
    static bool __fastcall Cancel(Self *self);                                                       // 0x70be74
    static bool __fastcall LoadDialog(Self *self);                                                   // 0x70bdaa
    static void __fastcall UpdateLabels(Self *self);                                                 // 0x70bfa2
    static void __fastcall UpdateStars(Self *self);                                                  // 0x70bee9
    static bool __fastcall ShowModal(cITSWinProcVacationCollection *face);                           // 0x70c149
};
