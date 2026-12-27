#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ui/cTSWinProcPopup.h"
#include "ui/cTSWinProcWantsCatalog.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cITSPerson;

// cITSWinProcAspirationDescription (iid 0x8ce6d9a3): the +0x90 face, by which Create-a-Sim's panel of the personality
// knows the callout.
class cITSWinProcAspirationDescription : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8ce6d9a3;

    virtual cITSWinProcPopup *AsPopup() = 0;                   // slot 3, folded 0x5d723b
    virtual void SetAspiration(uint32_t aspiration) = 0;       // slot 4: aspiration::Bits, 0 for the selected Sim's own
    virtual void SetDescribesAspiration(bool describes) = 0;   // slot 5: the aspiration alone, not how the Sim does by it
};

// cTSWinProcAspirationDescription (0xb0 bytes; RVAs 1.18.0.187): the callout about an aspiration, with the wants that go
// with it.
//   +0x00 cTSWinProcPopup (the game's vtable 0xdf7fa0, 30 slots; +0x08 0xdf801c)
//   +0x90 cITSWinProcAspirationDescription (0xdf8074, 6 slots)
class cTSWinProcAspirationDescription : public cTSWinProcPopup, public cITSWinProcAspirationDescription {
public:
    static constexpr uint32_t kSize = 0xb0;
    static constexpr uint32_t kDefaultScript = 0x4906502a;
    static constexpr uint32_t kOriginalVTable = 0xdf7fa0;
    static constexpr uint32_t kOriginalPopupVTable = 0xdf801c;
    static constexpr uint32_t kOriginalFaceVTable = 0xdf8074;
    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    // The windows of the script, from top to bottom: two texts, of which it has either pair, and the wants.
    enum Control : uint32_t {
        kLevelText = 0xa1,
        kNameText = 0xa2, // names the Sim and the aspiration
        kWants = 0xa3,
        kAspirationName = 0xa4,
        kAspirationText = 0xa5,
    };

    explicit cTSWinProcAspirationDescription(uint32_t scriptInstance); // 0x759806
    ~cTSWinProcAspirationDescription() noexcept override;              // 0x7599c7 (deleting: slot 5, 0x759b73)

    // cIGZUnknown (all three faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x75c26c
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cTSWinProcPopup
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x75cad8: attached
    uint32_t GetScriptInstance() override;                                        // slot 25, 0x759c1d
    void OnBeforeShow() override;                                                 // slot 26, 0x759c72: fills it

    // cITSWinProcAspirationDescription
    cITSWinProcPopup *AsPopup() override { return this; }
    void SetAspiration(uint32_t aspiration) override { mAspiration = aspiration; }              // folded 0x1eeb80
    void SetDescribesAspiration(bool describes) override { mDescribesAspiration = describes; } // folded 0x44cfb0

    uint32_t mScriptInstance; // +0x94: 0 for kDefaultScript
    // DEVIATION(init): 0x759806 leaves it unset until the window is there.
    int32_t mMinHeight = 0;                          // +0x98: the script's own
    int32_t mBottomMargin = 0;                       // +0x9c: below the wants
    uint32_t mAspiration = 0;                        // +0xa0
    bool mDescribesAspiration = false;               // +0xa4
    cRZAutoRefCount<cITSWinProcWantsCatalog> mWants; // +0xa8

private:
    uint32_t ShownAspiration(cITSPerson *person) const;
    // Fill the texts and return the bottom of the last.
    int32_t ShowDescription(cIGZWin *window, uint32_t aspiration);
    int32_t ShowLevel(cIGZWin *window, cITSPerson *person, uint32_t aspiration);
};
static_assert(sizeof(cTSWinProcAspirationDescription) == cTSWinProcAspirationDescription::kSize, "size");
static_assert(offsetof(cTSWinProcAspirationDescription, mScriptInstance) == 0x94, "layout");
static_assert(offsetof(cTSWinProcAspirationDescription, mMinHeight) == 0x98, "layout");
static_assert(offsetof(cTSWinProcAspirationDescription, mAspiration) == 0xa0, "layout");
static_assert(offsetof(cTSWinProcAspirationDescription, mWants) == 0xa8, "layout");
