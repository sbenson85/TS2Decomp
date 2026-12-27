#pragma once
// cTSUICASComponentArchetypes: Create-a-Sim's panel of ready-made faces and parts of faces ("archetypes"). A slider mixes
// one into the edited Sim's face; a button gives the Sim all of it, and the face springs into its new shape. RVAs are
// 1.18.0.187.
#include "ui/CASPanelParts.h"
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSCASCore {
class cITSBinInfo;
class cITSBodyPartData;
} // namespace nTSCASCore

namespace nTSUICAS {

// What an archetypes panel is asked for: which faces it lists and what of the face it changes.
class cITSUICASComponentArchetypes : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xecb8974a;

    // The regions the archetypes change, as the body part system names them ("nose", ...; null for all).
    virtual void SetRegionMask(const char *regions) = 0; // slot 3
    virtual void SetBin(const char *name) = 0;           // slot 4: null for every bin's
    virtual void SetCameraRegion(const char *region) = 0; // slot 5: what the pictures show
    virtual cITSUICASComponent *GetComponent() = 0;      // slot 6: this panel, not counted
};

// cTSUICASComponentArchetypes (0x370 bytes; vtables +0 0xdddb84, +0xf8 0xddde64, +0x168 0xddde7c, +0x16c 0xddded8, +0x290
// 0xdddeec). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentArchetypes : public cTSUICASComponent, public cITSUICASComponentArchetypes {
public:
    static constexpr uint32_t kSize = 0x370;
    static constexpr uint32_t kOriginalVTable = 0xdddb84;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddde64;
    static constexpr uint32_t kOriginalComponentVTable = 0xddde7c;
    static constexpr uint32_t kOriginalFilterVTable = 0xddded8;
    static constexpr uint32_t kOriginalArchetypesVTable = 0xdddeec;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnArchetypesVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5f561b: the director's factory

    // The ids of an item's window (with the item's index), of its slider and of its button.
    static constexpr uint32_t kFirstItemWindow = 0x77000000;
    static constexpr uint32_t kItemSlider = 0x20000;
    static constexpr uint32_t kItemButton = 0x100000;
    static constexpr uint32_t kClickedPicture = 0x40000; // set in what a click on a picture runs OnItemButton with

    // Where the change of a face is.
    enum Stage : int32_t {
        kIdle = 0,
        kMixing = 1,        // a slider was moved
        kStartingToSpring = 2,
        kReplacing = 3,     // a button was pressed
        kSpringing = 4,
        kSettling = 5,
    };

    cTSUICASComponentArchetypes();                    // 0x5f42ef
    ~cTSUICASComponentArchetypes() noexcept override; // 0x5f448e (deleting: slot 170, 0x5f4638)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5f67bc
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }
    bool DoMessage(cGZMessage *message) override; // slot 3, 0x5f55b0
    void RefreshItems() override { Open(); }      // slot 175 (folded 0x5ec867)

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5f6186
    bool Shutdown() override;                    // slot 4, 0x5f690a
    bool Update(uint32_t time) override;         // slot 5, 0x5f6794
    bool Open() override;                        // slot 6, 0x5f465a
    bool Close() override;                       // slot 7, 0x5f5580
    void NotifyPanels(uint32_t event) override;  // slot 8, 0x5f6bee

    // cITSUICASComponentArchetypes
    void SetRegionMask(const char *regions) override;                  // slot 3, 0x5f68ed
    void SetBin(const char *name) override;                            // slot 4, 0x5f6820
    void SetCameraRegion(const char *region) override;                 // slot 5, 0x5f68cd
    cITSUICASComponent *GetComponent() override { return this; }       // slot 6 (folded 0x5f2c13)

    // The buttons' handlers.
    void OnPageButton(uint32_t buttonId); // 0x5f5765
    void OnItemButton(uint32_t buttonId); // 0x5f5664: an item's button, or its picture

    cRZAutoRefCount<nTSCASCore::cITSBodyPartData> mOldShape;    // +0x294 the face before it is replaced
    cRZAutoRefCount<nTSCASCore::cITSBodyPartData> mNewShape;    // +0x298 and after
    cRZAutoRefCount<nTSCASCore::cITSBodyPartData> mSpringShape; // +0x29c as it is shown while it springs
    float mSpringOffset;                        // +0x2a0 how far past the new shape, of the way from the old one
    uint32_t mSpringTime;                       // +0x2a4 ms since it began
    uint32_t mLastTime;                         // +0x2a8 ms
    uint32_t mElapsedTime;                      // +0x2ac since the last step
    uint32_t mSelectedItem;                     // +0x2b0 its window's id
    float mMinimumWeight;                       // +0x2b4 of the last item touched
    float mMaximumWeight;                       // +0x2b8
    SliderPosition mSliderPosition;             // +0x2bc
    bool mIsStepping;                           // +0x2cc
    ItemWindows mItemWindows;                   // +0x2d0
    Stage mStage;                               // +0x2f0
    cRZAutoRefCount<cIGZWinGrid> mGrid;         // +0x2f4
    cRZAutoRefCount<cIGZWinSlider> mSlider;     // +0x2f8 the last one moved
    cRZString mRegionMask;                      // +0x2fc
    cRZString mCameraRegion;                    // +0x31c
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mBin;     // +0x33c
    nTSCASCore::CASItemVector mFound;                  // +0x340 the bins' archetypes
    std::unordered_map<uint32_t, nTSCASCore::CASItem> mItems; // +0x34c by index: the ones shown
    cRZAutoRefCount<nTSCASCore::cITSBinInfo> mPackBin; // +0x36c more of them

private:
    void OnSliderMoved(uint32_t sliderId);          // 0x5f604e
    void Step();                                    // 0x5f57a8: the stage's part of the change
    void ChangeWeight(uint32_t itemId, float change); // 0x5f5d7f
    void MixIn();
    bool Replace();
    void Spring();
    void Settle();
    void RecordOldShape();                          // 0x5f65bd
    void RecordNewShape();                          // 0x5f663a
    void OffsetSpringShape(float amount);           // 0x5f63e1
    void ShowSpringShape();                         // 0x5f6689
    void ApplyToBody();
    void BeginRegions();
    bool HasRegionsBegun() const;
    void SetEditorBusy(bool busy);

    void FindArchetypes();
    void ListItems();
    void ShowPage();
    void UpdateToggles(); // 0x5f698e
    void DescribeItem(const nTSCASCore::CASItem &item, const char *name, cRZString *out);
    // 0x5f50cc: the window of a new thumbnail in `out`.
    void MakeThumbnail(const cRZString &name, uint32_t id, float weight, void **out, cITSUIThumbnailFactoryCASContext *context,
                       const cRZString &tooltip);
};
static_assert(sizeof(cTSUICASComponentArchetypes) == cTSUICASComponentArchetypes::kSize, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mOldShape) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mSliderPosition) == 0x2bc, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mIsStepping) == 0x2cc, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mItemWindows) == 0x2d0, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mRegionMask) == 0x2fc, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mFound) == 0x340, "layout");
static_assert(offsetof(cTSUICASComponentArchetypes, mPackBin) == 0x36c, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentArchetypesAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentArchetypes *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
