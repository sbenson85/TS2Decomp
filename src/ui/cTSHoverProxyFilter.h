#pragma once
// cTSHoverProxyFilter: the message filter the window action queue icon hangs on a window (and, through the visitor
// 0x74226b, on its button children) so that hovering the window shows the tooltip of the button face behind it.
// 0x14 bytes (the game's vtable 0xdf63a8: QueryInterface, AddRef, Release, FilterMessage).
#include "ui/cIGZWinMessageFilter.h"

#include <cstddef>
#include <cstdint>

class cIGZWin;

class cTSHoverProxyFilter : public cIGZWinMessageFilter {
public:
    static constexpr uint32_t kVTable = 0xdf63a8;
    static constexpr uint32_t kSize = 0x14;
    static constexpr uint32_t kShowTooltipMessage = 0x22c010d0; // to the message server; the request's address in mData1
    static constexpr uint32_t kHideTooltipMessage = 0x22c010d8; // the tooltip's id in mData1

    // 0x7417fb: watching `window`, nothing shown, not yet counted.
    explicit cTSHoverProxyFilter(cIGZWin *window) : mWindow(window) {}
    cTSHoverProxyFilter(const cTSHoverProxyFilter &) = delete;
    cTSHoverProxyFilter &operator=(const cTSHoverProxyFilter &) = delete;

    // 0x743f16 (slot 0): only the filter's own id, handing out this, counted.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1 (folded 0x146a40)
    // 0x743f8d (slot 2): the object frees itself when the count falls to 0 (the filter has no destructor of its own).
    uint32_t Release() override;
    // 0x7429b6 (slot 3, 450 bytes): never consumes the message. Mouse enter: asks the window's button face (or, failing
    // that, the window's caption) for a tooltip and shows it; mouse exit toward a window that is not a descendant of
    // ours: hides it.
    bool FilterMessage(ifaces::cIGZWin *window, WindowMessage *message) override;

private:
    cIGZWin *mWindow;       // +0x04 the window whose tooltip is shown (not counted)
    bool mShown = false;    // +0x08
    uint32_t mTooltipId = 0; // +0x0c the id the tooltip service gave the request
    uint32_t mRefCount = 0; // +0x10
};
static_assert(sizeof(cTSHoverProxyFilter) == cTSHoverProxyFilter::kSize, "the size the game frees");

struct cTSHoverProxyFilterAdapters {
    static cTSHoverProxyFilter *__fastcall Construct(void *memory, void *edx, cIGZWin *window);
};
