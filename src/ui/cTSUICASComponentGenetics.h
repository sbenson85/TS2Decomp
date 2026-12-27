#pragma once
// cTSUICASComponentGenetics: Create-a-Sim's panel of the head, with a tab for the hair and one for each part of the
// face, in which other panels do the work. RVAs are 1.18.0.187.
#include "ui/cTSUICASComponent.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

namespace nTSUICAS {

// What a panel of the head is asked for: a face without functions or data of its own.
class cITSUICASComponentGenetics {
public:
    static constexpr uint32_t kIid = 0x8c6c07d7;
};

// cTSUICASComponentGenetics (0x328 bytes; vtables +0 0xddcbdc, +0xf8 0xddcebc, +0x168 0xddced4, +0x16c 0xddcf30). The
// COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentGenetics : public cTSUICASComponent, public cITSUICASComponentGenetics {
public:
    static constexpr uint32_t kSize = 0x328;
    static constexpr uint32_t kOriginalVTable = 0xddcbdc;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddcebc;
    static constexpr uint32_t kOriginalComponentVTable = 0xddced4;
    static constexpr uint32_t kOriginalFilterVTable = 0xddcf30;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5ef45e: the director's factory

    static constexpr uint32_t kHairTab = 0x4cb80000; // and the face's after it
    static constexpr uint32_t kTabCount = 7;
    static constexpr uint32_t kHairPanel = 0x2ced6a8d;
    static constexpr uint32_t kPanelsPerFaceTab = 3;

    // The panels in a face tab's window, null for those it does not have. Not counted: the base's mPanels does that.
    struct FacePanels {
        cITSUICASComponent *mPanels[kPanelsPerFaceTab] = {};
    };

    cTSUICASComponentGenetics();                    // 0x5ef2a2
    ~cTSUICASComponentGenetics() noexcept override; // 0x5ef32e (deleting: slot 170, 0x5ef37e)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5efa4c
    bool DoMessage(cGZMessage *message) override;            // slot 3 (folded 0x5ef431)
    void RefreshItems() override;                            // slot 175, 0x5ef415: of the tab's panels

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5ef64f
    bool Shutdown() override;                    // slot 4, 0x5efaa5
    bool Update(uint32_t time) override;         // slot 5 (folded 0x5efa3e)
    bool Open() override;                        // slot 6, 0x5ef3a0: on the hair's tab
    bool Close() override;                       // slot 7 (folded 0x5ef3e1)

    // The tabs' handlers, entered and left: the tab's panels are opened, or closed when it is not the selected one.
    void OnHairTab(uint32_t tabId); // 0x5ef5b8
    void OnFaceTab(uint32_t tabId); // 0x5ef4ac (0x5ef4a7 a jump to it)

    std::unordered_map<uint32_t, FacePanels> mFacePanels; // +0x290 by tab
    cTSUITabGroup mPartTabs;                              // +0x2b0

private:
    void TakeFacePanels(uint32_t windowId, uint32_t tabId); // 0x5ef8c4
};
static_assert(sizeof(cTSUICASComponentGenetics) == cTSUICASComponentGenetics::kSize, "layout");
static_assert(offsetof(cTSUICASComponentGenetics, mFacePanels) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentGenetics, mPartTabs) == 0x2b0, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentGeneticsAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentGenetics *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
