#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cNotificationHelp1.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ts/cTSPerson.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cITSWinProcMotiveBar.h"

#include <cstddef>
#include <cstdint>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4324) // padded for the stopwatch, which the game keeps on 8 bytes

// cTSWinProcMotiveBar (COM class 0xcb983199, 0xd0 bytes; RVAs 1.18.0.187): the window procedure of one bar of the motives
// panel: a fill bar with the need's level, its name and description as caption and tooltip, and up to three arrows on
// either side that say which way the level is going and how fast. With the testing cheats on the player can drag the bar.
//   +0x00 cRZWinProc4 (the game's vtable 0xde22cc, 25 slots)
//   +0x08 cITSWinProcMotiveBar (0xde2334, 6 slots)
//   +0x0c cIGZMessageTarget2 (0xde2350, 4 slots)
//
// A real class. Its constructor and factory are hooked, so nothing reaches the game's own tables.
class cTSWinProcMotiveBar : public cRZWinProc4, public cITSWinProcMotiveBar, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0xd0;
    static constexpr uint32_t kOriginalVTable = 0xde22cc;
    static constexpr uint32_t kOriginalMotiveVTable = 0xde2334;
    static constexpr uint32_t kOriginalMessageVTable = 0xde2350;

    static constexpr uint32_t kScript = 0x4906500b;

    // The windows of the bar's script.
    enum Control : uint32_t {
        kRisingArrow3 = 1,
        kRisingArrow2 = 2,
        kRisingArrow1 = 3, // the first to be shown
        kFallingArrow1 = 4,
        kFallingArrow2 = 5,
        kFallingArrow3 = 6,
        kFillBar = 7,
        kNameButton = 8,
    };

    // What the bars show: the motives (cTSMotives), then the person data of the needs that are no motives.
    enum Need : uint32_t {
        kScratch = 1, // for dogs, to chew
        kEnergy = 5,
        kComfort = 6,
        kHunger = 7,
        kHygiene = 8, // the PlantSims' water
        kBladder = 9,
        kEnvironment = 0xd,
        kSocial = 0xe, // the PlantSims' love
        kFun = 0xf,
        kServoPowerData = 0x68,
        kSunlightData = 0x6f,
    };

    static const void *OwnVTable();
    static const void *OwnMotiveVTable();
    static const void *OwnMessageVTable();

    static cITSWinProcMotiveBar *__cdecl Create(); // 0x622bae, the COM factory

    cTSWinProcMotiveBar();                    // 0x6225f6
    ~cTSWinProcMotiveBar() noexcept override; // 0x622794 (deleting: 0x62287a)

    // cIGZUnknown (every face)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x622da1
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x622b36
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x6237d4: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x623ec1: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;        // slot 13, 0x623e49
    bool OnTick(ifaces::cIGZWin *window) override;                                   // slot 24, 0x623f37

    // cITSWinProcMotiveBar
    void SetMotive(uint32_t motive, bool isSim) override; // slot 3, 0x62326f
    void SetPersonData(uint32_t index) override;          // slot 4, 0x623471
    void Refresh() override;                              // slot 5, 0x622e4a

    // cIGZMessageTarget2: the person the bar shows is deleted.
    bool DoMessage(void *message) override; // slot 3, 0x622a6a

private:
    static constexpr uint32_t kArrows = 3;

    // Where the need's name and description are in the game's texts.
    struct TextEntries {
        uint16_t mTable, mName, mDescription;
    };
    static TextEntries TextsOf(uint32_t need, bool isSim, cITSPerson *person);

    int16_t CurrentLevel() const; // the person's
    int32_t Trend() const;        // 0x622c37: how many arrows, negative when the level is falling

    void ShowSelectedPerson();                 // 0x622d19
    void UpdateLevel();                        // 0x622cd1
    void UpdateTexts();                        // 0x623483: those that depend on the person
    void SetTexts(const TextEntries &entries);
    void ShowTexts();                          // 0x62318c
    void RecordLevel();                        // 0x623096
    void UpdateArrows();                       // 0x623647
    void HideArrows();                         // 0x622cad

    nRZSTD::cNotificationHelp1 mWindowMessages; // +0x10: what the window is told of
    MessageIdSet mMessageIds;                   // +0x1c: what the bar itself is
    bool mIsMotive = true;                      // +0x24: else mNeed is an index into the person data
    uint32_t mNeed;                             // +0x28: set by SetMotive or SetPersonData
    cRZString mName;                            // +0x2c
    cRZString mDescription;                     // +0x4c
    cRZAutoRefCount<cIGZWin> mWindow;           // +0x6c
    cRZAutoRefCount<cITSPerson> mPerson;        // +0x70
    cRZAutoRefCount<cITSWinProcFillBar> mBar;   // +0x74
    std::vector<int32_t> mLevels;               // +0x78: the last ten recorded
    std::vector<int32_t> mAverages;             // +0x84: of the levels, as each was recorded
    int32_t mLevelSum;                          // +0x90: set with the person
    alignas(8) cRZStopwatch mRecordWatch;       // +0x98: in milliseconds, since a level was recorded
    int32_t mShownTrend;                        // +0xb0: set with the person
    cIGZWin *mFallingArrows[kArrows] = {};      // +0xb4: not counted, as the rising ones
    cIGZWin *mRisingArrows[kArrows] = {};       // +0xc0

    friend struct cTSWinProcMotiveBarLayout;
    friend struct cTSWinProcMotiveBarTestAccess; // the differential tests read the members
};
#pragma warning(pop)
static_assert(sizeof(cTSWinProcMotiveBar) == cTSWinProcMotiveBar::kSize, "size");
struct cTSWinProcMotiveBarLayout {
    static_assert(offsetof(cTSWinProcMotiveBar, mMessageIds) == 0x1c, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mName) == 0x2c, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mWindow) == 0x6c, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mLevels) == 0x78, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mLevelSum) == 0x90, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mRecordWatch) == 0x98, "layout");
    static_assert(offsetof(cTSWinProcMotiveBar, mFallingArrows) == 0xb4, "layout");
};

extern "C" const uint8_t cTSWinProcMotiveBar_Constructor; // 0x6225f6
extern "C" const uint8_t cTSWinProcMotiveBar_Destructor;  // 0x622794

extern "C" const OwnedVTable ts2_cTSWinProcMotiveBar_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMotiveBar_motive_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcMotiveBar_message_vftable;
inline const void *cTSWinProcMotiveBar::OwnVTable() { return &ts2_cTSWinProcMotiveBar_vftable; }
inline const void *cTSWinProcMotiveBar::OwnMotiveVTable() { return &ts2_cTSWinProcMotiveBar_motive_vftable; }
inline const void *cTSWinProcMotiveBar::OwnMessageVTable() { return &ts2_cTSWinProcMotiveBar_message_vftable; }
