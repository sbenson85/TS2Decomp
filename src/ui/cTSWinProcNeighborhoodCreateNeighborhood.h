#pragma once
#include "game/owned.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "rz/cRZWinProc4.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinTextEdit.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSWinListBox.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cIGZWin;
}

// cITSWinProcNeighborhoodCreateNeighborhood (iid 0x2e9d120f, 4 slots): asks which neighbourhood to add.
class cITSWinProcNeighborhoodCreateNeighborhood : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2e9d120f;

    // slot 3: runs the dialog, modally, for neighbourhoods of this kind and category. *specifications gets what to make
    // them from and *count how many there are; false when the player cancelled.
    virtual bool Run(uint32_t kind, uint32_t category, nhood_ui::SpecificationList *specifications, uint32_t *count) = 0;
};

// cTSWinProcNeighborhoodCreateNeighborhood (0xc0 bytes; RVAs 1.18.0.187): the dialog that adds a neighbourhood to the
// current one: a list of the templates that are not in use yet, with the picture and the description, which can be
// edited, of the one selected. Another button imports a terrain instead (cTSWinProcNeighborhoodImport). With
// kOptionAllTemplates one more row takes every template of the list.
//   +0x00 cRZWinProc4 (vtable 0xe00434, 27 slots)
//   +0x08 cITSWinProcNeighborhoodCreateNeighborhood (0xe004a4, 4 slots)
class cTSWinProcNeighborhoodCreateNeighborhood : public cRZWinProc4, public cITSWinProcNeighborhoodCreateNeighborhood {
public:
    static constexpr uint32_t kSize = 0xc0;
    static constexpr uint32_t kOriginalVTable = 0xe00434;
    static constexpr uint32_t kOriginalFaceVTable = 0xe004a4;

    static constexpr uint32_t kCommandButtonClick = 0x287259f6;
    static constexpr uint32_t kCommandSelectionChanged = 0x1949781a; // from a list box
    static constexpr uint32_t kOptionAllTemplates = 0x400;           // of the command line (HasOptionBits)

    enum Control : uint32_t {
        kAcceptButton = 0xc2,
        kCancelButton = 0xc3,
        kPicture = 0xc4,
        kNothingSelected = 0xc5, // shown while no template is selected
        kTemplateList = 0x4000,
        kProperties = 0xcccc,
        kImportButton = 0x0ea85d7d,
        kListToggle = 0x2fb4389c,
        kNothingLeftLabel = 0x8eb0383a, // these two are shown when the list is empty
        kNothingLeftPicture = 0x8eb0383b,
        kImportFirstVacationButton = 0xacdc1000,
        kImportSecondVacationButton = 0xacdc1001,
        kImportThirdVacationButton = 0xacdc1002,
        kDescription = 0xae9f3bce,
    };

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSWinProcNeighborhoodCreateNeighborhood();                    // 0x7bc082
    ~cTSWinProcNeighborhoodCreateNeighborhood() noexcept override; // 0x7bc140 (deleting: 0x7bc24f)

    cTSWinProcNeighborhoodCreateNeighborhood(const cTSWinProcNeighborhoodCreateNeighborhood &) = delete;
    cTSWinProcNeighborhoodCreateNeighborhood &operator=(const cTSWinProcNeighborhoodCreateNeighborhood &) = delete;

    // 0x6c9bcb: a new one, without a reference (the UI's dialog manager's slot 21, which does not use its `this`).
    static cITSWinProcNeighborhoodCreateNeighborhood *__fastcall Create(void *dialogManager);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x7bccf3
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 6, 0x7bd078: attached
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 7, 0x7bdb4b: detached
    bool OnCommand(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 13, 0x7bd5d9
    bool OnKeyDown(ifaces::cIGZWin *window, WindowMessage *message) override;     // slot 15, 0x7bdbb1: Escape

    virtual bool OnButtonClick(ifaces::cIGZWin *window, WindowMessage *message); // slot 25, 0x7bd510
    // slot 26, 0x7bc4d4: gives the list box `id` the dialog's style; `iid` of it into *out.
    virtual bool SetUpListBox(uint32_t id, uint32_t iid, void **out);

    bool Run(uint32_t kind, uint32_t category, nhood_ui::SpecificationList *specifications,
             uint32_t *count) override; // slot 3, 0x7bcd38

    void ListTemplates(nhood_ui::NeighborhoodList *templates); // 0x7bc638: of the dialog's kinds, not in use yet
    void FillList();                                           // 0x7bcac8
    void AcceptSelection();                                    // 0x7bc9ce
    void AddTemplate(uint32_t index, bool editedDescription);  // 0x7bc7c5: a specification made from that row's
    bool RunImport(uint32_t kind);                             // 0x7bc271: a specification made by the import dialog

    cRZAutoRefCount<ifaces::cIGZWin> mWindow; // +0x0c
    // The description's text box, once for each row up to the furthest one selected.
    std::vector<cRZAutoRefCount<cIGZWinTextEdit>, GZServiceAllocator<cRZAutoRefCount<cIGZWinTextEdit>>>
        mDescriptions;                                        // +0x10
    // DEVIATION(init): 0x7bc082 leaves mSpecifications and mCategory unset.
    nhood_ui::SpecificationList *mSpecifications = nullptr;   // +0x1c: Run's
    std::vector<uint32_t> mKinds;                             // +0x20: the first is the one asked for
    uint32_t mCategory = 0;                                   // +0x2c
    cRZString mNoDescription;                                 // +0x30: the text while no template is selected
    cRZAutoRefCount<cITSWinListBox> mList;                    // +0x50
    cRZAutoRefCount<cIGZUnknown> mFont;                       // +0x54
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarContainer;     // +0x58
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarArrows;        // +0x5c
    cRZAutoRefCount<cIGZLegacyImage> mScrollbarThumb;         // +0x60
    cRZAutoRefCount<cIGZBuffer> mDefaultPicture;              // +0x64
    // Never set: a reference that is only made null (0x7bc082) and let go (0x7bc140, 0x7bdb4b).
    cRZAutoRefCount<cIGZUnknown> mUnidentified68;             // +0x68
    cRZAutoRefCount<cIGZWinBitmap> mPicture;                  // +0x6c
    vacation_ui::ListColors mColors;                          // +0x70
    uint32_t mHighlightedRowColor = vacation_ui::ListColors::kBlack; // +0x84
    uint32_t mNormalRowColor = vacation_ui::ListColors::kBlack;      // +0x88
    uint32_t mDisabledRowColor = vacation_ui::ListColors::kBlack;    // +0x8c
    uint32_t mCount = 0;                                      // +0x90: how many specifications the player asked for
    uint32_t mRowHeight = 0;                                  // +0x94
    bool mHasListToggle = false;                              // +0x98: a button shows the list, which starts hidden
    cTSUIPropertyTable mProperties;                           // +0x9c

private:
    bool OffersAllTemplates() const;
    void AddRow(const cIGZString *text, uint32_t key);
    void AddSpecification(cITSNewNeighborhoodSpecification *specification);
    void ShowTemplate(cITSNeighborhoodInfo *info, uint32_t row);
    void ShowDescription(uint16_t entry);
    void ShowNoTemplate();
};

static_assert(sizeof(cTSWinProcNeighborhoodCreateNeighborhood) == cTSWinProcNeighborhoodCreateNeighborhood::kSize, "size");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mWindow) == 0x0c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mDescriptions) == 0x10, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mSpecifications) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mKinds) == 0x20, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mCategory) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mNoDescription) == 0x30, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mList) == 0x50, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mScrollbarContainer) == 0x58, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mDefaultPicture) == 0x64, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mPicture) == 0x6c, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mColors) == 0x70, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mHighlightedRowColor) == 0x84, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mCount) == 0x90, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mHasListToggle) == 0x98, "layout");
static_assert(offsetof(cTSWinProcNeighborhoodCreateNeighborhood, mProperties) == 0x9c, "layout");

extern "C" const uint8_t cTSWinProcNeighborhoodCreateNeighborhood_Constructor; // 0x7bc082
extern "C" const uint8_t cTSWinProcNeighborhoodCreateNeighborhood_Destructor;  // 0x7bc140

extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodCreateNeighborhood_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcNeighborhoodCreateNeighborhood_face_vftable;
inline const void *cTSWinProcNeighborhoodCreateNeighborhood::OwnVTable()
{
    return &ts2_cTSWinProcNeighborhoodCreateNeighborhood_vftable;
}
inline const void *cTSWinProcNeighborhoodCreateNeighborhood::OwnFaceVTable()
{
    return &ts2_cTSWinProcNeighborhoodCreateNeighborhood_face_vftable;
}
