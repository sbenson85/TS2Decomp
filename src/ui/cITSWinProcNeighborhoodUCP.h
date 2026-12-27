#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

// cITSWinProcNeighborhoodUCP (iid 0x8be70ba7, 7 slots): the neighbourhood view's control panel
// (cTSWinProcNeighborhoodUCP), as the toolbar hands it out (cITSMainToolbar::GetNeighborhoodPanel).
class cITSWinProcNeighborhoodUCP : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8be70ba7;

    // The modes: which page is open.
    static constexpr uint32_t kNoMode = 0;
    static constexpr uint32_t kFamiliesMode = 1;
    static constexpr uint32_t kLotsMode = 2;
    static constexpr uint32_t kOptionsMode = 3;
    static constexpr uint32_t kDecorationsMode = 5;
    static constexpr uint32_t kStorytellingMode = 6; // the album, which is no page of the panel

    virtual uint32_t GetMode() = 0;          // slot 3
    virtual void SetMode(uint32_t mode) = 0; // slot 4, 0x74b2bf
    virtual void Show() = 0;                 // slot 5, 0x74b8a6: its window, if there is one
    virtual void Hide() = 0;                 // slot 6, 0x74a545
};
