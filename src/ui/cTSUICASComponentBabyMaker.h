#pragma once
// cTSUICASComponentBabyMaker: Create-a-Sim's panel that makes a child of two of the family's Sims. The parents are chosen in
// two grids of thumbnails, and three views show them and the child. RVAs are 1.18.0.187.
#include "cas/cTSBodyPartData.h"
#include "ui/ClothingDialogShared.h" // KeyLess
#include "ui/SimEditorPanels.h"      // cITSUICASBabyMaker
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <unordered_map>

class cITSPerson;
class cITSWinSceneDBShape;

namespace nTSUICAS {

// cTSUICASComponentBabyMaker (0x3e8 bytes; vtables +0 0xddd744, +0xf8 0xddda24, +0x168 0xddda3c, +0x16c 0xddda98, +0x290
// 0xdddaac). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentBabyMaker : public cTSUICASComponent, public cITSUICASBabyMaker {
public:
    using Key = cGZPersistResourceKey;
    static constexpr uint32_t kSize = 0x3e8;
    static constexpr uint32_t kOriginalVTable = 0xddd744;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddda24;
    static constexpr uint32_t kOriginalComponentVTable = 0xddda3c;
    static constexpr uint32_t kOriginalFilterVTable = 0xddda98;
    static constexpr uint32_t kOriginalMakerVTable = 0xdddaac;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnMakerVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5f2c59: the director's factory

    // The script's windows.
    static constexpr uint32_t kChildView = 0xacb91188;
    static constexpr uint32_t kFirstParentView = 0xccb911b8;
    static constexpr uint32_t kSecondParentView = 0xccb911a2;
    static constexpr uint32_t kFirstParentGrid = 0x4cd98490;
    static constexpr uint32_t kSecondParentGrid = 0x4cd98491;
    static constexpr uint32_t kMakeButton = 0x4c76bb8f; // another child of the same parents
    static constexpr uint32_t kCancelButton = 0x2c6ca64e;
    static constexpr uint32_t kAcceptButton = 0x4c6ca66d;
    static constexpr uint32_t kMaleTab = 0x4c6c0000;
    static constexpr uint32_t kFemaleTab = 0x4c6c0001;
    static constexpr uint32_t kFirstAgeTab = 0xcc6c0200; // the SimEditorAge codes from a toddler's on
    static constexpr uint32_t kAgeTabCount = 5;
    // The first ids of the buttons made for the grids.
    static constexpr uint32_t kFirstParentButtons = 0x4cd98100;
    static constexpr uint32_t kSecondParentButtons = 0x4cd98200;

    cTSUICASComponentBabyMaker();                    // 0x5f22b2
    ~cTSUICASComponentBabyMaker() noexcept override; // 0x5f23d5 (deleting: slot 170, 0x5f2526)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5f3570
    uint32_t AddRef() override { return cTSUICASComponent::AddRef(); }
    uint32_t Release() override { return cTSUICASComponent::Release(); }

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5f32ae
    bool Shutdown() override;                    // slot 4, 0x5f3cd1
    bool Open() override;                        // slot 6, 0x5f2548
    bool Close() override;                       // slot 7, 0x5f2c25

    // cITSUICASBabyMaker
    void SetFirstParent(uint32_t simId) override;                         // slot 3, 0x5f3603
    void SetSecondParent(uint32_t simId) override;                        // slot 4, 0x5f374d
    void SetChild(uint32_t simId, nTSGenetics::cITSSimDNA *dna) override; // slot 5, 0x5f35df
    void ShowFirstParent(uint32_t simId) override;                        // slot 6, 0x5f3734
    void ShowSecondParent(uint32_t simId) override;                       // slot 7, 0x5f387e
    cITSUICASComponent *GetComponent() override { return this; }          // slot 8 (folded 0x5f2c13)

    // The controls' handlers.
    void MakeChild(uint32_t buttonId);      // 0x5f2d89
    void OnCancel(uint32_t buttonId);       // 0x5f2ca2
    void OnAccept(uint32_t buttonId);       // 0x5f2d59
    void OnParentButton(uint32_t buttonId); // 0x5f30c3
    void OnGenderTab(uint32_t tabId);       // 0x5f324f: entered or left
    void OnAgeTab(uint32_t tabId);          // 0x5f31c2

    // The Sims by their CAS ids, 0 for none.
    uint32_t mChild = 0;                                                             // +0x294
    uint32_t mFirstParent = 0;                                                       // +0x298
    uint32_t mSecondParent = 0;                                                      // +0x29c
    nTSGenetics::cITSSimDNA *mChildDNA = nullptr;                                    // +0x2a0 not counted
    cRZAutoRefCount<cIGZWinGrid> mFirstParentGrid;                                   // +0x2a4 the family's men
    cRZAutoRefCount<cIGZWinGrid> mSecondParentGrid;                                  // +0x2a8 and women
    std::unordered_map<uint32_t, uint32_t> mSimOfButton;                             // +0x2ac
    std::map<Key, cRZAutoRefCount<nTSCASCore::cITSBodyPartData>, clothing::KeyLess> mParentFaces; // +0x2cc kept loaded
    cTSUITabGroup mGenderTabs;                                                       // +0x2d4
    cTSUITabGroup mAgeTabs;                                                          // +0x34c
    cRZString mFaceName;                                                             // +0x3c4 the body part system's for the child's
    bool mDrawsGender = true;                                                        // +0x3e4 at the next MakeChild

private:
    void SetUpView(uint32_t viewId);                                          // 0x5f3477
    void FillParentGrid(cIGZWinGrid *grid, bool men, uint32_t firstButton);   // 0x5f270a
    void MarkParent(cIGZWinGrid *grid, uint32_t firstButton, uint32_t simId);
    void KeepFaceLoaded(cITSPerson *parent);
    void ShowSim(uint32_t simId, uint32_t viewId, bool withFace);             // 0x5f3897
    void PutFaceOn(cITSPerson *sim, cITSWinSceneDBShape *view);
    void RefreshChild();
};
static_assert(sizeof(cTSUICASComponentBabyMaker) == cTSUICASComponentBabyMaker::kSize, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mChild) == 0x294, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mSimOfButton) == 0x2ac, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mParentFaces) == 0x2cc, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mGenderTabs) == 0x2d4, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mFaceName) == 0x3c4, "layout");
static_assert(offsetof(cTSUICASComponentBabyMaker, mDrawsGender) == 0x3e4, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentBabyMakerAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentBabyMaker *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
