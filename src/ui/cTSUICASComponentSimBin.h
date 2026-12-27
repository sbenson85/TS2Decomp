#pragma once
// cTSUICASComponentSimBin: Create-a-Sim's bin of ready-made Sims, with tabs for their gender and their age. RVAs are
// 1.18.0.187.
#include "ui/cTSUICASComponentBin.h"

#include <cstddef>
#include <cstdint>

namespace nTSUICAS {

// What a Sim bin is asked for: a face without functions or data of its own.
class cITSUICASComponentSimBin {
public:
    static constexpr uint32_t kIid = 0x4c6c9c85;
};

// cTSUICASComponentSimBin (0x3b8 bytes; vtables +0 0xddd34c, +0xf8 0xddd63c, +0x168 0xddd654, +0x16c 0xddd6b0, +0x290
// 0xddd6c4). The COM director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentSimBin : public cTSUICASComponentBin, public cITSUICASComponentSimBin {
public:
    static constexpr uint32_t kSize = 0x3b8;
    static constexpr uint32_t kOriginalVTable = 0xddd34c;
    static constexpr uint32_t kOriginalHandlerVTable = 0xddd63c;
    static constexpr uint32_t kOriginalComponentVTable = 0xddd654;
    static constexpr uint32_t kOriginalFilterVTable = 0xddd6b0;
    static constexpr uint32_t kOriginalBinVTable = 0xddd6c4;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static const void *OwnBinVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x5f1d5b: the director's factory

    // The tabs: gender code 1 then 0, and the ages from the toddler's (SimEditorAge) to the elder's.
    static constexpr uint32_t kFirstGenderTab = 0x4c6c0000;
    static constexpr uint32_t kGenderTabCount = 2;
    static constexpr uint32_t kFirstAgeTab = 0xcc6c0200;
    static constexpr uint32_t kAgeTabCount = 5;

    cTSUICASComponentSimBin();                    // 0x5f1b74
    ~cTSUICASComponentSimBin() noexcept override; // 0x5f1be5 (deleting: slot 170, 0x5f1c34)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x5f1f44

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override; // slot 3, 0x5f1e7f
    bool Open() override;                        // slot 6, 0x5f1c56: shows the window, on the edited Sim's tabs
    bool Close() override;                       // slot 7, 0x5f1d42: hides it

    // The tabs' handlers, entered and left: the edited Sim gets the gender or the age, and the panel its Sims.
    void OnGenderTab(uint32_t tabId); // 0x5f1e29
    void OnAgeTab(uint32_t tabId);    // 0x5f1da4

    cTSUITabGroup mGenderTabs; // +0x2c8
    cTSUITabGroup mAgeTabs;    // +0x340

private:
    void ShowOtherSims();
};
static_assert(sizeof(cTSUICASComponentSimBin) == cTSUICASComponentSimBin::kSize, "layout");
static_assert(offsetof(cTSUICASComponentSimBin, mGenderTabs) == 0x2c8, "layout");
static_assert(offsetof(cTSUICASComponentSimBin, mAgeTabs) == 0x340, "layout");

// The game's RVA of slot 0 (src/hook/tables/TSUICAS.cpp).
struct cTSUICASComponentSimBinAdapters {
    static bool __fastcall QueryInterface(cTSUICASComponentSimBin *self, void *, uint32_t riid, void **ppv);
};

} // namespace nTSUICAS
