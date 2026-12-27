#pragma once
#include "gz/cGZWWWSystem.h"
#include "gz/cIGZWinHTML.h"
#include "gz/cIGZWinScrollbar2.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcOptionsSubPanel.h"

#include <cstddef>
#include <cstdint>
#include <string>

// cITSWinProcOptionsPanelCredits (iid 0x8db77575, 3 slots): marker face at +0x28 of cTSWinProcOptionsPanelCredits
// (game vtable 0xde5bfc).
class cITSWinProcOptionsPanelCredits : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8db77575;
};

// cTSWinProcOptionsPanelCredits (0x70 bytes; RVAs 1.18.0.187): credits options sub-panel hosting a cGZWinHTML view
// populated from expansion/base credits STR# tables with auto-scrolling and looping credits_lp music playback.
//   +0x00 cTSWinProcOptionsSubPanel (vtable 0xde5b5c, 27 slots; +8 0xde5bcc; +12 0xde5be8)
//   +0x28 cITSWinProcOptionsPanelCredits (vtable 0xde5bfc, 3 slots)
//
// Standalone shape: constructor, destructor, factory, private helper AppendFormattedCreditsLine, and every own
// virtual slot body are hooked to ours. Folded cTSWinProcOptionsSubPanel::Update override on face +8 slot 3
// (0x140fe0, bare ret) is overridden on our vtable without hooking 0x140fe0.
class cTSWinProcOptionsPanelCredits : public cTSWinProcOptionsSubPanel, public cITSWinProcOptionsPanelCredits {
public:
    static constexpr uint32_t kSize = 0x70;
    static constexpr uint32_t kOriginalVTable = 0xde5b5c;
    static constexpr uint32_t kOriginalFaceVTable = 0xde5bcc;
    static constexpr uint32_t kOriginalMsgTargetVTable = 0xde5be8;
    static constexpr uint32_t kOriginalCreditsFaceVTable = 0xde5bfc;

    static constexpr uint32_t kMsgScrollbarValueChanged = 0x4b42dcc7;
    static constexpr uint32_t kWinFlagTick = 0x2000;
    static constexpr uint32_t kChildHtmlContainer = 0xa0;
    static constexpr uint32_t kChildScrollbar = 0x6dc84994;

    static constexpr uint32_t kStringTableResourceType = 0x2026960b;
    static constexpr uint32_t kExpansionCreditsGroup = 0x7fe10cb9;
    static constexpr uint32_t kBaseCreditsGroup = 0x7f52f7d1;
    // The option names the directory for the web system's cache, cookies and downloads (see cIGZWWWSystem::SetDirectory),
    // not a proxy server.
    static constexpr uint32_t kOptionProxyServer = 0xce02aeb0;

    static constexpr int32_t kStopwatchModeMs = 4;
    static constexpr uint32_t kPauseBeforeAutoScrollMs = 3000;
    static constexpr uint32_t kScrollSpeedPxPerSec = 40;

    static constexpr uint32_t kAudioParamTrack = 0xffaec905;
    static constexpr uint32_t kAudioParamCategory = 0xff0d6bf5;
    static constexpr uint32_t kAudioParamFadeInMs = 0xff595ffd;
    static constexpr uint32_t kAudioParamFadeOutMs = 0xffff4e79;
    static constexpr uint32_t kAudioParamLoop = 0xfff7b8df;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();
    static const void *OwnMsgTargetVTable();
    static const void *OwnCreditsFaceVTable();

    cTSWinProcOptionsPanelCredits();                    // 0x6532a4
    ~cTSWinProcOptionsPanelCredits() noexcept override; // 0x65331a (deleting dtor 0x6533a1)

    cTSWinProcOptionsPanelCredits(const cTSWinProcOptionsPanelCredits &) = delete;
    cTSWinProcOptionsPanelCredits &operator=(const cTSWinProcOptionsPanelCredits &) = delete;

    // 0x6533ea (__cdecl): allocates and constructs a cTSWinProcOptionsPanelCredits, returning its +0x28 face.
    static cITSWinProcOptionsPanelCredits *__cdecl Create();

    // cIGZUnknown (all four faces; compiler emits +8, +12, +40 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x65342d
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 / cTSWinProcOptionsSubPanel overrides
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x6533c0
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x653742
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x653c23
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x653c9a

    // New primary-face virtuals
    virtual void StartCreditsMusic(); // slot 25, 0x6534a8
    virtual void StopCreditsMusic();  // slot 26, 0x6535f8

    // cITSWinProcOptionsSubPanel overrides (face +8)
    void Update() override {}           // slot 3 (folded 0x140fe0: bare ret, differs from base Update)
    void SetShown(bool shown) override; // slot 4, 0x653482

    // 0x653668 (__thiscall, ret 0x10): appends `line` into `out`, expanding `$<digits>` tokens to STR# entry
    // `value + 1` in `(group, table)`.
    void AppendFormattedCreditsLine(cRZString *out, const cRZString *line, uint32_t group, uint32_t table);

    cRZAutoRefCount<ifaces::cIGZWin> mPanelWindow;     // +0x2c
    cRZAutoRefCount<cIGZWinHTML> mHtmlView;            // +0x30
    cRZAutoRefCount<cIGZWinScrollbar2> mScrollbar;     // +0x34
    cRZStopwatch mPauseTimer;                          // +0x38 (0x18 B, mode 4)
    cRZStopwatch mScrollTimer;                         // +0x50 (0x18 B, mode 4)
    // DEVIATION(init): 0x6532a4 leaves +0x68 uninitialized until OnGenMessage5 clears it to 0.
    int32_t mScrollPos = 0;                            // +0x68
    bool mMusicPlaying = false;                        // +0x6c
};

static_assert(sizeof(cTSWinProcOptionsPanelCredits) == cTSWinProcOptionsPanelCredits::kSize,
              "cTSWinProcOptionsPanelCredits size");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mPanelWindow) == 0x2c, "mPanelWindow offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mHtmlView) == 0x30, "mHtmlView offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mScrollbar) == 0x34, "mScrollbar offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mPauseTimer) == 0x38, "mPauseTimer offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mScrollTimer) == 0x50, "mScrollTimer offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mScrollPos) == 0x68, "mScrollPos offset");
static_assert(offsetof(cTSWinProcOptionsPanelCredits, mMusicPlaying) == 0x6c, "mMusicPlaying offset");

extern "C" const uint8_t cTSWinProcOptionsPanelCredits_Constructor; // 0x6532a4
extern "C" const uint8_t cTSWinProcOptionsPanelCredits_Destructor;  // 0x65331a

extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCredits_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCredits_face_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCredits_msg_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcOptionsPanelCredits_credits_vftable;
inline const void *cTSWinProcOptionsPanelCredits::OwnVTable() { return &ts2_cTSWinProcOptionsPanelCredits_vftable; }
inline const void *cTSWinProcOptionsPanelCredits::OwnFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelCredits_face_vftable;
}
inline const void *cTSWinProcOptionsPanelCredits::OwnMsgTargetVTable()
{
    return &ts2_cTSWinProcOptionsPanelCredits_msg_vftable;
}
inline const void *cTSWinProcOptionsPanelCredits::OwnCreditsFaceVTable()
{
    return &ts2_cTSWinProcOptionsPanelCredits_credits_vftable;
}

struct cTSWinProcOptionsPanelCreditsAdapters {
    using Self = cTSWinProcOptionsPanelCredits;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);              // 0x65342d
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                   // 0x6533c0
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                    // 0x6533a1
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x653742
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                      // 0x653c23
    static bool __fastcall OnTick(Self *self, void *, ifaces::cIGZWin *window);                        // 0x653c9a
    static void __fastcall StartCreditsMusic(Self *self);                                              // 0x6534a8
    static void __fastcall StopCreditsMusic(Self *self);                                               // 0x6535f8
    static void __fastcall SetShown(cITSWinProcOptionsSubPanel *face, void *, bool shown);             // 0x653482
    static void __fastcall AppendFormattedCreditsLine(Self *self, void *, cRZString *out,
                                                      const cRZString *line, uint32_t group,
                                                      uint32_t table);                                 // 0x653668
};
