#pragma once
#include <cstdint>
#include <vector>

namespace ifaces {
class cIGZWin;
}

// Collects the windows below another that are shown, enabled and have an interface, in the order of the tree: the fields the
// Tab key goes through. RVAs are 1.18.0.187.
struct WindowCollector {
    static constexpr uint32_t kWindowFlagVisible = 1;
    static constexpr uint32_t kWindowFlagEnabled = 2;

    int32_t mWantedIndex = -1;            // +0x00: the wanted window's place in the list
    uint32_t mIid = 0;                    // +0x04
    ifaces::cIGZWin *mWanted = nullptr;   // +0x08
    std::vector<ifaces::cIGZWin *> mFound; // +0x0c, not counted

    // The windows below `window`, any number of levels down.
    void CollectBelow(ifaces::cIGZWin *window);

    // 0x5dff9c (__cdecl): cIGZWin::VisitChildren's callback, with the collector for its context. A window that is hidden
    // or disabled is left out with all that is below it. Always true.
    static bool __cdecl Visit(ifaces::cIGZWin *parent, uint32_t id, void *child, void *context);
};
