#pragma once
#include "gz/cRZAutoRefCount.h"
#include "ts/cITSInteractionContainer.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSInteractionContainer (0x14 bytes, the game's vtable 0xdc846c): the interactions the user interface offers for an
// object. The bridge fills one (cTSUIBridge::CreateInteractions), and the pie menu sorts it and shows it. COM class
// 0xdacfb8d6, made only by the factory Create. Lane 261226q. RVAs are 1.18.0.187.
class cTSInteractionContainer : public cITSInteractionContainer {
public:
    static constexpr uint32_t kVTable = 0xdc846c; // the game's

    static cTSInteractionContainer *__cdecl Create(); // 0x450b00: the COM factory, a new one, not counted

    cTSInteractionContainer() = default;
    cTSInteractionContainer(const cTSInteractionContainer &) = delete;
    cTSInteractionContainer &operator=(const cTSInteractionContainer &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x4515a0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x1a84c0

    void Add(cITSInteraction *interaction) override;                                     // slot 3, 0x44f6e0
    cITSInteraction *Get(uint32_t index) override;                                       // slot 4, 0x4514b0
    uint32_t GetCount() override { return static_cast<uint32_t>(mInteractions.size()); } // slot 5, folded 0x153ad0
    void Sort(SortKey key) override;                                                     // slot 6, 0x451da0

    virtual ~cTSInteractionContainer() = default; // slot 7, 0x44f6b0 (the scalar deleting destructor)

    uint32_t mRefCount = 0;                                      // +0x04
    std::vector<cRZAutoRefCount<cITSInteraction>> mInteractions; // +0x08
};
static_assert(offsetof(cTSInteractionContainer, mInteractions) == 0x08);
static_assert(sizeof(cTSInteractionContainer) == 0x14);
