#pragma once
#include "ts/cTSGameTipService.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSWinProcGameTipsGrid.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <map>

// cITSWinProcOptionsPanelGameTips (iid 0x11807f8b, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelGameTips
// (game vtable 0xde5d24).
class cITSWinProcOptionsPanelGameTips : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x11807f8b;
};

// cTSWinProcOptionsPanelGameTips (0x54 bytes; RVAs 1.18.0.187): game-tips options sub-panel displaying categorized
// tips in a cTSWinProcGameTipsGrid with preview bitmap, title, body text edit, category tabs (0xe000 | cat), and
// reset-game-tips button (0xaabbccdd).
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5c8c, 25 slots; +8 0xde5cf4; +12 0xde5d10)
//   +0x28 cITSWinProcOptionsPanelGameTips (vtable 0xde5d24, 3 slots)
//
// Standalone shape: constructor, destructor, factory, ResetGameTips, private helpers, and every own virtual slot body
// are hooked to ours.
class cTSWinProcOptionsPanelGameTips : public cTSWinProcOptionsSubPanel, public cITSWinProcOptionsPanelGameTips {
public:
    static constexpr uint32_t kSize = 0x54;
    static constexpr uint32_t kOriginalVTable = 0xde5c8c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5cf4;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5d10;
    static constexpr uint32_t kOriginalGameTipsFaceVTable = 0xde5d24;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kMsgTipSelectionChanged = 0xd1118d30;

    static constexpr uint32_t kCategoryTabBaseId = 0xe000;
    static constexpr uint32_t kCategoryTabMask = 0xffff1fff;
    static constexpr uint32_t kUnsetCategory = 1000;
    static constexpr uint32_t kBtnResetGameTips = 0xaabbccdd;

    static constexpr uint32_t kChildTipImage = 0xa9000003;
    static constexpr uint32_t kChildTipTitle = 0xa900000b;
    static constexpr uint32_t kChildTipBody = 0xa9000004;
    static constexpr uint32_t kChildTipsGrid = 0xd001;
    static constexpr uint32_t kIidGZWin = 0x22ba0121;
    static constexpr uint32_t kIidGZWinGen = 0x5386d516;
    static constexpr uint32_t kIidGZBuffer = 0x20732180;
    static constexpr uint32_t kTipsImageGroup = 0x499db772;

    static constexpr uint32_t kResetTreeEvent = 0x35;
    static constexpr uint32_t kResetDialogGroup = 0x7f3a262a;
    static constexpr uint16_t kResetDialogTable = 0xcb;
    static constexpr uint16_t kResetDialogTitleEntry = 1;
    static constexpr uint16_t kResetDialogBodyEntry = 2;
    static constexpr uint32_t kStringTableResourceType = 0x2026960b;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnGameTipsFaceVTable();

    cTSWinProcOptionsPanelGameTips();                    // 0x654716
    ~cTSWinProcOptionsPanelGameTips() noexcept override; // 0x6547c0 (deleting dtor 0x654866)

    cTSWinProcOptionsPanelGameTips(const cTSWinProcOptionsPanelGameTips &) = delete;
    cTSWinProcOptionsPanelGameTips &operator=(const cTSWinProcOptionsPanelGameTips &) = delete;

    // 0x6548c3 (__cdecl): allocates and constructs a cTSWinProcOptionsPanelGameTips, returning its +0x28 face.
    static cITSWinProcOptionsPanelGameTips *__cdecl Create();

    // 0x654b14 (__cdecl): triggers simulator tree event 0x35, broadcasts NS_GameTipsReset, and shows confirmation dialog.
    static void __cdecl ResetGameTips();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x654aa1
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6548a1
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x654e0e
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x65503c
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x655018

    // cITSWinProcOptionsSubPanel override (face +8)
    void Update() override; // slot 3, 0x654af6

    // Private panel helpers (hooked at their original RVAs).
    bool IsTipsLoaded() const;                 // 0x654a1f
    bool IsCategoryAvailable(uint32_t cat);    // 0x654a27
    bool HandleButtonClick(uint32_t id);       // 0x654a47
    void SelectCategory(uint32_t cat);         // 0x654a81
    void LoadTips();                           // 0x654906
    void UpdateCategoryButtons();              // 0x654c19
    void ApplySelectedCategory();              // 0x654c6a
    void RefreshSelectedTip();                 // 0x654ca8

    cRZAutoRefCount<cIGZWinBitmap> mTipImage;            // +0x2c
    cRZAutoRefCount<ifaces::cIGZWin> mTipTitle;          // +0x30
    cRZAutoRefCount<cIGZWinTextEdit> mTipBody;           // +0x34
    cRZAutoRefCount<cTSWinProcGameTipsGrid> mTipsGrid;   // +0x38
    cRZAutoRefCount<cITSGameTipService> mTipService;     // +0x3c
    uint32_t mSelectedCategory = 1;                      // +0x40
    uint32_t mAvailableCategoriesMask = 0;               // +0x44
    uint32_t mUnidentified48 = 0xffffffffu;              // +0x48
    std::map<uint32_t, GameTipList> mTipsByCategory;     // +0x4c (0x08 B, CRT map nodes; GZServiceAllocator vectors)
};

static_assert(sizeof(cTSWinProcOptionsPanelGameTips) == cTSWinProcOptionsPanelGameTips::kSize,
              "cTSWinProcOptionsPanelGameTips size");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipImage) == 0x2c, "mTipImage offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipTitle) == 0x30, "mTipTitle offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipBody) == 0x34, "mTipBody offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipsGrid) == 0x38, "mTipsGrid offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipService) == 0x3c, "mTipService offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mSelectedCategory) == 0x40, "mSelectedCategory offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mAvailableCategoriesMask) == 0x44,
              "mAvailableCategoriesMask offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mUnidentified48) == 0x48, "mUnidentified48 offset");
static_assert(offsetof(cTSWinProcOptionsPanelGameTips, mTipsByCategory) == 0x4c, "mTipsByCategory offset");

extern "C" const uint8_t cTSWinProcOptionsPanelGameTips_Constructor; // 0x654716
extern "C" const uint8_t cTSWinProcOptionsPanelGameTips_Destructor;  // 0x6547c0

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameTips_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameTips_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameTips_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelGameTips_gametips_vftable;
inline const void *cTSWinProcOptionsPanelGameTips::OwnVTable() { return &ts2_cTSWinProcOptionsPanelGameTips_vftable; }
inline const void *cTSWinProcOptionsPanelGameTips::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameTips_face_vftable;
}
inline const void *cTSWinProcOptionsPanelGameTips::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameTips_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelGameTips::OwnGameTipsFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelGameTips_gametips_vftable;
}

struct cTSWinProcOptionsPanelGameTipsAdapters {
    using Self = cTSWinProcOptionsPanelGameTips;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x654aa1
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x6548a1
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x654866
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x654e0e
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x65503c
    static bool __fastcall OnCommand(Self *self, void *, ifaces::cIGZWin *window,
                                     WindowMessage *message);                                          // 0x655018
    static void __fastcall Update(cITSWinProcOptionsSubPanel *face);                                   // 0x654af6
    static bool __fastcall IsTipsLoaded(const Self *self);                                             // 0x654a1f
    static bool __fastcall IsCategoryAvailable(Self *self, void *, uint32_t cat);                      // 0x654a27
    static bool __fastcall HandleButtonClick(Self *self, void *, uint32_t id);                         // 0x654a47
    static void __fastcall SelectCategory(Self *self, void *, uint32_t cat);                           // 0x654a81
    static void __fastcall LoadTips(Self *self);                                                       // 0x654906
    static void __fastcall UpdateCategoryButtons(Self *self);                                          // 0x654c19
    static void __fastcall ApplySelectedCategory(Self *self);                                          // 0x654c6a
    static void __fastcall RefreshSelectedTip(Self *self);                                             // 0x654ca8
};
