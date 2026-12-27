#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cTSUIBridgeRelationshipInfo.h"
#include "ui/cTSWinProcPopup.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;
class cIGZWinText;

// cITSWinProcRelationshipDescription (iid 0x6d599599, 5 slots): the +0x90 face, through which the relationship panel
// describes one of the selected Sim's relationships.
class cITSWinProcRelationshipDescription : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x6d599599;

    virtual cITSWinProcPopup *AsPopup() = 0;                                         // slot 3
    // Slot 4: shown when the popup is next.
    virtual void SetRelationship(cITSUIBridgeRelationshipInfo *relationship) = 0; // eax-ignored: the assignment's
};

// cTSWinProcRelationshipDescription (0xa0 bytes; RVAs 1.18.0.187): the popup with the other's name, a title for the
// relationship and a text about it. The window grows with the text.
//   +0x00 cRZWinProc4 (the game's vtable 0xde63e8, 30 slots)
//   +0x08 cITSWinProcPopup (0xde6464, 21 slots)
//   +0x90 cITSWinProcRelationshipDescription (0xde64bc, 5 slots)
class cTSWinProcRelationshipDescription : public cTSWinProcPopup, public cITSWinProcRelationshipDescription {
public:
    static constexpr uint32_t kSize = 0xa0;
    static constexpr uint32_t kOriginalVTable = 0xde63e8;
    static constexpr uint32_t kOriginalPopupVTable = 0xde6464;
    static constexpr uint32_t kOriginalFaceVTable = 0xde64bc;

    static constexpr uint32_t kScript = 0x4906502b;
    enum Control : uint32_t {
        kName = 0xa1,
        kTitle = 0xa2,
        kText = 0xa3,
        kRatioText = 0xa4, // that the other Sim is furious (its caption); shown for a value ratio A above nothing
    };

    static const void *OwnVTable();
    static const void *OwnPopupVTable();
    static const void *OwnFaceVTable();

    cTSWinProcRelationshipDescription();                    // 0x65e4b4
    ~cTSWinProcRelationshipDescription() noexcept override; // 0x65e61e (deleting: 0x65eacc)
    cTSWinProcRelationshipDescription(const cTSWinProcRelationshipDescription &) = delete;
    cTSWinProcRelationshipDescription &operator=(const cTSWinProcRelationshipDescription &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0x65fbac
    uint32_t AddRef() override { return cTSWinProcPopup::AddRef(); }
    uint32_t Release() override { return cTSWinProcPopup::Release(); }

    // cRZWinProc4
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6 (folded 0x660f2d): attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x66169e: detached

    // cTSWinProcPopup
    uint32_t GetScriptInstance() override { return kScript; }     // slot 25, 0x65f312
    void OnBeforeShow() override;                                 // slot 26, 0x65f80c: the texts, and the window's height
    void OnBeforeHide() override { mRelationship = nullptr; }     // slot 27 (folded 0x5da4c4)

    // cITSWinProcRelationshipDescription
    cITSWinProcPopup *AsPopup() override { return this; }         // slot 3 (folded 0x5d723b)
    // Slot 4 (folded 0x1aa15e).
    void SetRelationship(cITSUIBridgeRelationshipInfo *relationship) override { mRelationship = relationship; }

    cRZString GetTitle();       // 0x65eca6
    cRZString GetText();        // 0x65f012
    int32_t GetOtherSpecies();  // 0x65efff: kNoSpecies without a relationship

    cRZAutoRefCount<cITSUIBridgeRelationshipInfo> mRelationship; // +0x94: while shown
    uint32_t mLeastHeight = 0; // +0x98: the script's. DEVIATION(init): not set by 0x65e4b4, but before it is read

private:
    // The entries of a relationship in the string tables; none (0, 0) for one without a name.
    struct Entries {
        uint16_t mTitle = 0;
        uint16_t mText = 0;
    };
    Entries DescribeHumans();
    Entries DescribePetToHuman(bool cat);
    Entries DescribeHumanToPet(int32_t pet);
    Entries DescribePets(bool cat);
    Entries Describe(int32_t species, int32_t otherSpecies);
    cRZString DescriptionText(uint16_t Entries::*entry);

    cIGZWin *PopupWindow() { return static_cast<cIGZWin *>(mWindow.mObject); }
    // The text control `id` into `text`, what it held let go first.
    bool FindText(uint32_t id, cRZAutoRefCount<cIGZWinText> &text);
};
static_assert(sizeof(cTSWinProcRelationshipDescription) == cTSWinProcRelationshipDescription::kSize, "size");
static_assert(offsetof(cTSWinProcRelationshipDescription, mRelationship) == 0x94, "layout");
static_assert(offsetof(cTSWinProcRelationshipDescription, mLeastHeight) == 0x98, "layout");

extern "C" const uint8_t cTSWinProcRelationshipDescription_Constructor; // 0x65e4b4
extern "C" const uint8_t cTSWinProcRelationshipDescription_Destructor;  // 0x65e61e

extern "C" const OwnedVTable ts2_cTSWinProcRelationshipDescription_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRelationshipDescription_popup_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcRelationshipDescription_face_vftable;
inline const void *cTSWinProcRelationshipDescription::OwnVTable()
{
    return &ts2_cTSWinProcRelationshipDescription_vftable;
}
inline const void *cTSWinProcRelationshipDescription::OwnPopupVTable()
{
    return &ts2_cTSWinProcRelationshipDescription_popup_vftable;
}
inline const void *cTSWinProcRelationshipDescription::OwnFaceVTable()
{
    return &ts2_cTSWinProcRelationshipDescription_face_vftable;
}

// The game's RVAs (src/hook/tables/cTSWinProcPanelsPersonalityRelationships.cpp): each runs the member qualified.
struct cTSWinProcRelationshipDescriptionAdapters {
    using Self = cTSWinProcRelationshipDescription;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static uint32_t __fastcall GetScriptInstance(Self *self);
    static void __fastcall OnBeforeShow(Self *self);
    static cRZString *__fastcall GetTitle(Self *self, void *, cRZString *result);
    static cRZString *__fastcall GetText(Self *self, void *, cRZString *result);
    static int32_t __fastcall GetOtherSpecies(Self *self);
};
