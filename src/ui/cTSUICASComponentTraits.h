#pragma once
// cTSUICASComponentTraits: Create-a-Pet's panel of the personality: the five traits and the star sign, of which each
// makes the other. RVAs are 1.18.0.187.
#include "ui/cTSUICASComponent.h"
#include "ui/cTSWinProcTraitsCtrl.h"
#include "ui/cTSWinProcZodiacCtrl.h"

#include <cstddef>
#include <cstdint>

namespace nTSUICAS {

// What a panel of traits is asked for: a face without functions or data of its own.
class cITSUICASComponentTraits {
public:
    static constexpr uint32_t kIid = 0xd19edeee;
};

// cTSUICASComponentTraits (0x298 bytes; vtables +0 0xde0a44, +0xf8 0xde0d24, +0x168 0xde0d3c, +0x16c 0xde0d98). The COM
// director makes the panel through Create (src/rz/COMDirectorData.cpp has the class id).
class cTSUICASComponentTraits : public cTSUICASComponent, public cITSUICASComponentTraits {
public:
    static constexpr uint32_t kSize = 0x298;
    static constexpr uint32_t kOriginalVTable = 0xde0a44;
    static constexpr uint32_t kOriginalHandlerVTable = 0xde0d24;
    static constexpr uint32_t kOriginalComponentVTable = 0xde0d3c;
    static constexpr uint32_t kOriginalFilterVTable = 0xde0d98;
    static const void *OwnVTable();
    static const void *OwnHandlerVTable();
    static const void *OwnComponentVTable();
    static const void *OwnFilterVTable();
    static cITSUICASComponent *__cdecl Create(); // 0x60647b: the director's factory

    // The windows of the panel's script.
    static constexpr uint32_t kTraitsWindow = 0xa1000;
    static constexpr uint32_t kFirstTraitWindow = 0x1000; // inside it
    static constexpr uint32_t kSignWindow = 0xb0000;

    cTSUICASComponentTraits();                    // 0x606333
    ~cTSUICASComponentTraits() noexcept override; // 0x60638a (deleting: slot 170, 0x60640b)

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x60665d
    bool DoMessage(cGZMessage *message) override;            // slot 3, 0x60644e

    // cITSUICASComponent
    bool Init(cITSUISimEditor *editor) override;  // slot 3, 0x6064c4
    bool Shutdown() override;                     // slot 4, 0x6066be
    bool Open() override;                         // slot 6, 0x60642d
    void NotifyPanels(uint32_t event) override;   // slot 8, 0x606715

    cRZAutoRefCount<cTSWinProcTraitsCtrl> mTraits; // +0x290
    cRZAutoRefCount<cTSWinProcZodiacCtrl> mSign;   // +0x294

private:
    // From the controls to the edited pet, and what the change makes of the other control.
    void TakeTraits(); // 0x6065d9
    void TakeSign();   // 0x60661c
    void ShowTraits(); // 0x6066e3
    void ShowSign();   // 0x606736
};
static_assert(sizeof(cTSUICASComponentTraits) == cTSUICASComponentTraits::kSize, "layout");
static_assert(offsetof(cTSUICASComponentTraits, mTraits) == 0x290, "layout");
static_assert(offsetof(cTSUICASComponentTraits, mSign) == 0x294, "layout");

} // namespace nTSUICAS
