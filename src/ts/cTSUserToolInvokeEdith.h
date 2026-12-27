#pragma once
// The tool that opens an object in Edith, the object editor. RVAs are 1.18.0.187.
#include "ts/UserTools.h"

#include <cstdint>

// cTSUserToolInvokeEdith (vtable 0xde8ebc, 38 slots; 0x1c bytes): a click asks for the editor of the object under it.
class cTSUserToolInvokeEdith : public cTSUserToolBase {
public:
    static constexpr uint32_t kVTable = 0xde8ebc;
    static constexpr uint32_t kClassId = 0x692ee271;

    cTSUserToolInvokeEdith();                    // 0x685f0e
    ~cTSUserToolInvokeEdith() noexcept override; // 0x685f26 (deleting 0x685f31)

    static cIGZUnknown *__cdecl Create(); // 0x685f50: the COM director's factory: new, uncounted

    uint32_t UnidentifiedSlot15() override; // 15: 0x685f82: the class id
    uint32_t OnMouseEventInternal(uint32_t flags, uint32_t eventType, const int32_t *pos) override; // 17: 0x685f88

    // 0x68604f (ret 0xc): the object at that place of the window; false when there is none.
    bool FindObjectAt(int32_t x, int32_t y, nTSSG::cIObject **object);
};
static_assert(sizeof(cTSUserToolInvokeEdith) == 0x1c, "cTSUserToolInvokeEdith size");
