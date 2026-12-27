#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/cRZString.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cITSUISimEditor.h"
#include "ui/cITSUIThumbnailFactoryCASContext.h"
#include "ui/cITSWinProcCollectionsCatalog.h"
#include "ui/cTSUIWinHandler.h"

#include <cstddef>
#include <cstdint>
#include <list>
#include <map>
#include <unordered_map>

class cIGZScriptableControlSet;
class cIGZWinGrid;
namespace nTSCASCore {
class cITSCASSystem;
class cITSSimOutfitData;
} // namespace nTSCASCore

// The base of the panels of Create-a-Sim and the other sim editors (RVAs 1.18.0.187): cTSUICASComponent, a window with
// pages of thumbnails, buttons that act on the selected item, and panels of its own inside it.
namespace nTSUICAS {

// ---- cTSUICASComponent ----------------------------------------------------------------------------------------------

// The face at +0x168 of a cTSUICASComponent: what the editor and a panel's parent tell it.
class cITSUICASComponent : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4bb92321;

    virtual bool Init(cITSUISimEditor *editor) = 0;                    // slot 3
    virtual bool Shutdown() = 0;                                       // slot 4
    virtual bool Update(uint32_t time) = 0;                            // slot 5: each frame
    virtual bool Open() = 0;                                           // slot 6
    virtual bool Close() = 0;                                          // slot 7
    virtual void NotifyPanels(uint32_t event) = 0;                     // slot 8
    virtual bool IsActive() = 0;                                       // slot 9: between Open and Close
    virtual ifaces::cIGZWin *GetWindow() = 0;                          // slot 10
    virtual void SetFlags(uint32_t mask, bool on) = 0;                 // slot 11
    virtual bool AreFlagsSet(uint32_t mask) = 0;                       // slot 12: all of them
    virtual bool GetSelectedKey(cGZPersistResourceKey *key) = 0;       // slot 13
    virtual bool SelectItem(const cGZPersistResourceKey *key) = 0;     // slot 14: false when it has no such item
    virtual bool GetText(uint32_t id, cIGZString *out) = 0;            // slot 15: false without one
    virtual void SetText(uint32_t id, const cIGZString *text) = 0;     // slot 16
    // UNKNOWN: what the object of slots 17 and 18 is; Shutdown lets it go.
    virtual void SetHeldObject(cIGZUnknown *object) = 0; // slot 17 (eax-ignored: left by the reference's Assign)
    virtual cIGZUnknown *GetHeldObject() = 0;
    // The flags (cITSSkinEntryBase::GetFlags) of the parts to list, as the skin catalog's searches take them.
    virtual void SetListedPartFlags(uint32_t flags) = 0;               // slot 19
    virtual void ChangeListedPartFlags(uint32_t mask, bool on) = 0;    // slot 20
    virtual uint32_t GetListedPartFlags() = 0;                         // slot 21: all for an editor that shows hidden content
};

// cTSUICASComponent (0x290 bytes; vtables +0 0xdf7b30, +0xf8 0xdf7e10, +0x168 0xdf7e28, +0x16c 0xdf7e84).
class cTSUICASComponent : public cTSUIWinHandler, public cITSUICASComponent, public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kSize = 0x290;
    static constexpr uint32_t kOriginalVTable = 0xdf7b30;
    static constexpr uint32_t kOriginalHandlerVTable = 0xdf7e10;
    static constexpr uint32_t kOriginalComponentVTable = 0xdf7e28;
    static constexpr uint32_t kOriginalFilterVTable = 0xdf7e84;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();

    // The tabs of a panel with a collections catalog.
    static constexpr uint32_t kAllItemsTab = 0x6cfd0000;
    static constexpr uint32_t kCollectionTab = 0x6cfd0001;
    // Its buttons.
    static constexpr uint32_t kDeleteButton = 0x2cfd6fdc;
    static constexpr uint32_t kAddToCollectionButton = 0xecfd6f92;
    static constexpr uint32_t kRemoveFromCollectionButton = 0xcdebbaec;
    // The windows of its script the tabs show: all items and the collections.
    static constexpr uint32_t kAllItemsWindow = 0x2cfd70de;
    static constexpr uint32_t kCatalogWindow = 0x0cfd6ec6;
    // The child whose captions hold the settings all panels share.
    static constexpr uint32_t kSharedProperties = 0x0bd726b1;
    // Commands to the window that handles the parent: param2 is the panel's id.
    static constexpr uint32_t kPanelOpened = 0x30873211;
    static constexpr uint32_t kPanelClosed = 0x3087321c;
    // Commands to the panel.
    static constexpr int32_t kThumbnailClicked = 0x287259f0;    // param2: the button
    static constexpr int32_t kCollectionSelected = 0x2cb0dc32;  // param2: the collection
    static constexpr uint32_t kScrollbarMoved = 0x4b42dcc7;     // a message of its own: param2 the scroll bar, param3 its value
    // The texts (GetText) of the box that asks before content is deleted.
    static constexpr uint32_t kDeleteTitleText = 0x50b279da;
    static constexpr uint32_t kDeleteQuestionText = 0x50b27cdf;

    // A thumbnail button waiting for its picture (0x14 bytes).
    struct PendingThumbnail {
        PendingThumbnail(cITSUIThumbnailFactoryCASContext *context, ifaces::cIGZWin *window, cIGZWinBtn *button,
                         cIGZWinBitmap *bitmap, cIGZBuffer *image);            // 0x5f43e0
        PendingThumbnail(const PendingThumbnail &other);                       // 0x7565bc
        ~PendingThumbnail() noexcept;                                          // 0x5f45b0
        PendingThumbnail &operator=(const PendingThumbnail &) = delete;

        cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> mContext; // what to draw; null: mImage alone
        cRZAutoRefCount<ifaces::cIGZWin> mWindow;
        cRZAutoRefCount<cIGZWinBtn> mButton;
        cRZAutoRefCount<cIGZWinBitmap> mBitmap;
        cRZAutoRefCount<cIGZBuffer> mImage; // a picture made already
    };
    static_assert(sizeof(PendingThumbnail) == 0x14, "layout");

    // The windows one run of a thumbnail's UI script made, kept to be used again once nothing holds them (0x18 bytes).
    struct ThumbnailWindows {
        cRZAutoRefCount<cIGZScriptableControlSet> mControls;
        cRZAutoRefCount<cIGZBuffer> mFrame; // the picture the script gave the bitmap
        cGZRect mArea{};                    // where the script put the window
    };
    static_assert(sizeof(ThumbnailWindows) == 0x18, "layout");

    // The bucket of a picture's key in mImages.
    // ORIGINAL-BUG: the hash is only whether any of the key's group, instance and resource is set, so every picture is in
    // one bucket and a lookup is a search of the list.
    struct ImageKeyHash {
        bool operator()(const cGZPersistResourceKey &key) const; // 0x75688d
    };
    struct ImageKeyEqual {
        bool operator()(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b) const;
    };

    cTSUICASComponent();                    // 0x756444
    ~cTSUICASComponent() noexcept override; // 0x756765 (deleting: slot 170, 0x7568d0)
    cTSUICASComponent(const cTSUICASComponent &) = delete;
    cTSUICASComponent &operator=(const cTSUICASComponent &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override;          // slot 0, 0x75907f
    uint32_t AddRef() override { return cTSUIWinHandler::AddRef(); }   // slot 1 (folded 0x15e520)
    uint32_t Release() override { return cTSUIWinHandler::Release(); } // slot 2 (0x932619)

    bool DoMessage(cGZMessage *message) override; // slot 3, 0x756fd2
    bool Teardown() override;                     // slot 5, 0x75931a

    virtual uint32_t GetCollectionTypes();                // slot 173, 0x757dfc: 0 without a catalog
    virtual bool IsCollectionTabSelected();               // slot 174, 0x756ac3
    virtual void RefreshItems() { UpdateButtons(); }      // slot 175 (folded 0x756fca)
    virtual void UpdateButtons();                         // slot 176, 0x7590e3
    virtual void OnTabEntered(uint32_t tabId);            // slot 177, 0x758472
    virtual void OnCollectionSelected(uint32_t catalogId); // slot 178, 0x75843e
    virtual void AddToCollection(uint32_t buttonId);      // slot 179, 0x757f12: asks for the collection
    virtual void RemoveFromCollection(uint32_t buttonId); // slot 180, 0x758281
    virtual void DeleteCustomContent(uint32_t buttonId);  // slot 181, 0x7580a7: the button's handler
    // slot 182, 0x756ae6: the window of a new thumbnail, made by the UI script `scriptId`, in `out` (cIGZWin); its button gets
    // `name`, `id` and `tooltip`, and its picture is drawn by a later Update. `toggles`: the button stays down (`isOn`:
    // already). `productVersion` picks the badge of the pack the item came with, `custom` the badge of custom content.
    virtual void AddThumbnail(const cIGZString *name, uint32_t id, bool toggles, bool isOn, uint32_t scriptId,
                              void **out, cITSUIThumbnailFactoryCASContext *context, const cIGZString *tooltip,
                              uint16_t productVersion, cIGZBuffer *image, bool custom);

    // cITSUIWinHandler and cITSUICASComponent
    ifaces::cIGZWin *GetWindow() override { return Self(); } // slots 3 and 10 (folded 0x756a83, 0x5ec828)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override;                            // slot 3, 0x75878d
    bool Shutdown() override;                                               // slot 4, 0x75935c
    bool Update(uint32_t time) override;                                    // slot 5, 0x7588f7
    bool Open() override;                                                   // slot 6, 0x7568f2
    bool Close() override;                                                  // slot 7, 0x756ed0
    void NotifyPanels(uint32_t event) override;                             // slot 8, 0x7594a3
    bool IsActive() override { return mIsActive; }                          // slot 9 (folded 0x758889)
    void SetFlags(uint32_t mask, bool on) override;                         // slot 11, 0x75928c
    bool AreFlagsSet(uint32_t mask) override;                               // slot 12, 0x756a9c
    bool GetSelectedKey(cGZPersistResourceKey *) override { return false; } // slot 13 (folded)
    bool SelectItem(const cGZPersistResourceKey *) override { return false; } // slot 14 (folded)
    bool GetText(uint32_t id, cIGZString *out) override;                    // slot 15, 0x757ee4
    void SetText(uint32_t id, const cIGZString *text) override;             // slot 16, 0x7592f1
    void SetHeldObject(cIGZUnknown *object) override; // slot 17, 0x7592aa (eax-ignored: left by the reference's Assign)
    cIGZUnknown *GetHeldObject() override { return mHeldObject.Get(); }     // slot 18 (folded 0x707832)
    void SetListedPartFlags(uint32_t flags) override { mListedPartFlags = flags; } // slot 19 (folded 0x1cdbb8)
    void ChangeListedPartFlags(uint32_t mask, bool on) override;            // slot 20, 0x7592cd
    uint32_t GetListedPartFlags() override;                                 // slot 21, 0x7576d8

    // cIGZWinMessageFilter, for grids inside the panel: no key and no wheel for them.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x75739a

    void SetItemsChanged(bool changed);                                           // 0x7592b5
    void SetContext(uint32_t buttonId, cITSUIThumbnailFactoryCASContext *context); // 0x75947a
    bool IsDeletable(const cGZPersistResourceKey *key);                           // 0x756a88: custom content
    cRZString GetConfirmationText(uint32_t id); // 0x757e0e: GetText's, or the string table's (kept from then on)

    // The windows of the UI script `scriptId`, asked for `riid`: ones not in use any more, or new ones.
    bool TakeThumbnailWindows(uint32_t scriptId, uint32_t riid, void **ppv); // 0x757420
    // 0x757836: for testers, what a thumbnail shows, appended or assigned to `out`.
    void DescribeContext(cITSUIThumbnailFactoryCASContext *context, cRZString *out);
    uint32_t GetEditedPartKind();    // 0x7573fc: PartKindBit's argument
    uint32_t GetEditedPartSubKind(); // 0x757407: PartSubKindCode's
    uint32_t GetEditedAgeIndex();    // 0x75782b: AgeIndexBit's
    const cGZPersistResourceKey *GetEditedSkinTone(); // 0x7576f7

    // For Init of a panel with a grid: the grid's cells and what is selected in it have no colour behind them, and keys and
    // the wheel do not reach it. False without a grid.
    bool SetUpGrid(cIGZWinGrid *grid); // 0x758817
    // For Init of a panel that can show collections: makes mCatalog for the script's window, with the tabs that choose
    // between it and all items and the buttons that add to and remove from a collection. False without that window.
    bool SetUpCatalog(); // 0x75855e

    // The page of `itemsPerStep` names from mFirstItem on, of `itemCount`, into mPageNames; the buttons that scroll and
    // the scroll bar (each 0 for none) show where that is.
    void UpdatePager(int32_t itemCount, int32_t itemsPerStep, uint32_t nextButtonId, uint32_t previousButtonId,
                     uint32_t scrollbarId); // 0x758e51
    // 0x7593d6: a step forward or back, then the items again.
    void Scroll(int32_t itemsPerStep, bool forward, uint32_t nextButtonId, uint32_t previousButtonId, uint32_t scrollbarId);
    void OnScrollbarMoved(uint32_t scrollbarId, int32_t page); // 0x756f75

    std::list<cRZString> mItemNames;                         // +0x170 of all items
    std::list<cRZString> mPageNames;                         // +0x178 of the items on the page shown
    nTSCASCore::cITSCASSystem *mCASSystem = nullptr;         // +0x180 not counted
    cITSUISimEditor *mSimEditor = nullptr;                   // +0x184 not counted
    std::list<PendingThumbnail> mPendingThumbnails;          // +0x188
    std::unordered_map<cGZPersistResourceKey, cRZAutoRefCount<cIGZBuffer>, ImageKeyHash, ImageKeyEqual> mImages; // +0x190
    cRZAutoRefCount<cITSWinProcCollectionsCatalog> mCatalog; // +0x1b0
    bool mItemsChanged = false;                              // +0x1b4 the item names are to be made again
    int32_t mFirstItem = 0;                                 // +0x1b8
    int32_t mItemsPerStep = 0;                              // +0x1bc
    int32_t mItemCount = 0;                                 // +0x1c0
    uint32_t mNextButtonId = 0;                              // +0x1c4
    uint32_t mPreviousButtonId = 0;                          // +0x1c8
    uint32_t mThumbnailsPerUpdate = 0xffffffffu;             // +0x1cc the pictures one Update may draw
    bool mIsActive = false;                                  // +0x1d0
    uint32_t mPanelFlags = 0;                                // +0x1d4
    std::list<cRZAutoRefCount<cITSUICASComponent>> mPanels;  // +0x1d8 inside this one
    std::unordered_map<uint32_t, cRZAutoRefCount<cITSUIThumbnailFactoryCASContext>> mContexts; // +0x1e0 by button id
    std::map<uint32_t, cRZString> mTexts;                    // +0x200
    std::map<uint32_t, std::list<ThumbnailWindows>> mThumbnailWindows; // +0x208 by script id
    cTSUITabGroup mTabs;                                     // +0x210 all items, one collection
    cRZAutoRefCount<cIGZUnknown> mHeldObject;                // +0x288
    uint32_t mListedPartFlags = 0xfffffffeu;                 // +0x28c all but the hidden parts'
};
static_assert(sizeof(cTSUICASComponent) == cTSUICASComponent::kSize, "layout");
static_assert(offsetof(cTSUICASComponent, mItemNames) == 0x170, "layout");
static_assert(offsetof(cTSUICASComponent, mPendingThumbnails) == 0x188, "layout");
static_assert(offsetof(cTSUICASComponent, mCatalog) == 0x1b0, "layout");
static_assert(offsetof(cTSUICASComponent, mPanels) == 0x1d8, "layout");
static_assert(offsetof(cTSUICASComponent, mTexts) == 0x200, "layout");
static_assert(offsetof(cTSUICASComponent, mTabs) == 0x210, "layout");
static_assert(offsetof(cTSUICASComponent, mListedPartFlags) == 0x28c, "layout");

// ---- free helpers of the panels --------------------------------------------------------------------------------------

// 0x54a380: the resource group of the lot being played, 0 without a game state controller.
uint32_t __cdecl CurrentLotGroup();
// 0x54d600: the key of an outfit saved with the lot being played, which is custom content.
bool __cdecl IsLotOutfitKey(const cGZPersistResourceKey *key);
// 0x74e919: the UI image of the badge of the pack `productVersion`, 0 for the base game's.
uint32_t __cdecl ProductBadgeImage(uint16_t productVersion);
// 0x74e78f: an outfit category bit's name, for testers; null for any other value.
const char *__cdecl CategoryName(uint32_t category);
// 0x74ca54: the same into a string.
void __cdecl CategoryNameToText(uint32_t category, cRZString *out);
// 0x74cb15: for testers, what an outfit is and what it has in the categories (a mask), appended to `out`; nothing without
// one.
void __cdecl DescribeOutfit(nTSCASCore::cITSSimOutfitData *outfit, uint32_t categories, cIGZString *out);
// 0x74cb2f: the same with only the parts of the mask.
void __cdecl DescribeOutfitParts(nTSCASCore::cITSSimOutfitData *outfit, uint32_t parts, uint32_t categories, cIGZString *out);

// The constructors and destructors as C names for their hook rows (cTSUICASComponent.cpp, /alternatename).
extern "C" const uint8_t cTSUICASComponent_Constructor; // 0x756444
extern "C" const uint8_t cTSUICASComponent_Destructor;  // 0x756765

extern "C" const OwnedVTable ts2_cTSUICASComponent_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponent_handler_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponent_component_vftable;
extern "C" const OwnedVTable ts2_cTSUICASComponent_filter_vftable;
inline const void *cTSUICASComponent::OwnVTable() { return &ts2_cTSUICASComponent_vftable; }
inline const void *cTSUICASComponent::OwnHandlerVTable() { return &ts2_cTSUICASComponent_handler_vftable; }
inline const void *cTSUICASComponent::OwnComponentVTable() { return &ts2_cTSUICASComponent_component_vftable; }
inline const void *cTSUICASComponent::OwnFilterVTable() { return &ts2_cTSUICASComponent_filter_vftable; }

// The game's RVAs (src/hook/tables/cTSUICASComponent.cpp): the panel, or the face the slot belongs to, in ecx.
struct cTSUICASComponentAdapters {
    using Self = cTSUICASComponent;
    using Face = cITSUICASComponent;
    using Context = cITSUIThumbnailFactoryCASContext;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);
    static bool __fastcall DoMessage(Self *self, void *, cGZMessage *message);
    static bool __fastcall Teardown(Self *self);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static uint32_t __fastcall GetCollectionTypes(Self *self);
    static bool __fastcall IsCollectionTabSelected(Self *self);
    static void __fastcall UpdateButtons(Self *self);
    static void __fastcall OnTabEntered(Self *self, void *, uint32_t tabId);
    static void __fastcall OnCollectionSelected(Self *self, void *, uint32_t catalogId);
    static void __fastcall AddToCollection(Self *self, void *, uint32_t buttonId);
    static void __fastcall RemoveFromCollection(Self *self, void *, uint32_t buttonId);
    static void __fastcall DeleteCustomContent(Self *self, void *, uint32_t buttonId);
    static void __fastcall AddThumbnail(Self *self, void *, const cIGZString *name, uint32_t id, bool toggles, bool isOn,
                                        uint32_t scriptId, void **out, Context *context,
                                        const cIGZString *tooltip, uint16_t productVersion, cIGZBuffer *image, bool custom);
    static bool __fastcall Init(Face *face, void *, cITSUISimEditor *editor);
    static bool __fastcall Shutdown(Face *face);
    static bool __fastcall Update(Face *face, void *, uint32_t time);
    static bool __fastcall Open(Face *face);
    static bool __fastcall Close(Face *face);
    static void __fastcall NotifyPanels(Face *face, void *, uint32_t event);
    static void __fastcall SetFlags(Face *face, void *, uint32_t mask, bool on);
    static bool __fastcall AreFlagsSet(Face *face, void *, uint32_t mask);
    static bool __fastcall GetText(Face *face, void *, uint32_t id, cIGZString *out);
    static void __fastcall SetText(Face *face, void *, uint32_t id, const cIGZString *text);
    static void __fastcall SetHeldObject(Face *face, void *, cIGZUnknown *object); // 0x7592aa (eax-ignored: as above)
    static void __fastcall ChangeListedPartFlags(Face *face, void *, uint32_t mask, bool on);
    static uint32_t __fastcall GetListedPartFlags(Face *face);
    static bool __fastcall FilterMessage(cIGZWinMessageFilter *face, void *, ifaces::cIGZWin *window, WindowMessage *message);
    static void __fastcall SetItemsChanged(Self *self, void *, bool changed);
    static void __fastcall SetContext(Self *self, void *, uint32_t buttonId, Context *context);
    static bool __fastcall IsDeletable(Self *self, void *, const cGZPersistResourceKey *key);
    static cRZString *__fastcall GetConfirmationText(Self *self, void *, cRZString *out, uint32_t id);
    static bool __fastcall TakeThumbnailWindows(Self *self, void *, uint32_t scriptId, uint32_t riid, void **ppv);
    static void __fastcall DescribeContext(Self *self, void *, Context *context, cRZString *out);
    static uint32_t __fastcall GetEditedPartKind(Self *self);
    static uint32_t __fastcall GetEditedPartSubKind(Self *self);
    static uint32_t __fastcall GetEditedAgeIndex(Self *self);
    static const cGZPersistResourceKey *__fastcall GetEditedSkinTone(Self *self);
    static bool __fastcall SetUpGrid(Self *self, void *, cIGZWinGrid *grid);
    static bool __fastcall SetUpCatalog(Self *self);
    static void __fastcall UpdatePager(Self *self, void *, int32_t itemCount, int32_t itemsPerStep, uint32_t nextButtonId,
                                       uint32_t previousButtonId, uint32_t scrollbarId);
    static void __fastcall Scroll(Self *self, void *, int32_t itemsPerStep, bool forward, uint32_t nextButtonId,
                                  uint32_t previousButtonId, uint32_t scrollbarId);
    static void __fastcall OnScrollbarMoved(Self *self, void *, uint32_t scrollbarId, int32_t page);
    static bool __fastcall HashImageKey(const cTSUICASComponent::ImageKeyHash *self, void *,
                                        const cGZPersistResourceKey *key);
    static cTSUICASComponent::PendingThumbnail *__fastcall ConstructPending(void *memory, void *, Context *context,
                                                                            ifaces::cIGZWin *window, cIGZWinBtn *button,
                                                                            cIGZWinBitmap *bitmap, cIGZBuffer *image);
    static cTSUICASComponent::PendingThumbnail *__fastcall CopyPending(void *memory, void *,
                                                                       const cTSUICASComponent::PendingThumbnail &other);
    static void __fastcall DestroyPending(cTSUICASComponent::PendingThumbnail *self);
};

} // namespace nTSUICAS
