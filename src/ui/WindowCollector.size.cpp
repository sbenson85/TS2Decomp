// WindowCollector (ui/WindowCollector.h). Built /O1 as the game's.
#include "ui/WindowCollector.h"

#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"

void WindowCollector::CollectBelow(ifaces::cIGZWin *window)
{
    window->VisitChildren(::cIGZWin::kIid, reinterpret_cast<void *>(&Visit), this);
}

bool __cdecl WindowCollector::Visit(ifaces::cIGZWin *, uint32_t, void *child, void *context)
{
    auto *const collector = static_cast<WindowCollector *>(context);
    auto *const window = static_cast<ifaces::cIGZWin *>(child);
    if (!window->IsFlagSet(kWindowFlagVisible) || !window->IsFlagSet(kWindowFlagEnabled)) return true;
    void *face = nullptr;
    if (window->QueryInterface(collector->mIid, &face)) {
        window->Release();
        collector->mFound.push_back(window);
        if (window == collector->mWanted) collector->mWantedIndex = static_cast<int32_t>(collector->mFound.size()) - 1;
    }
    collector->CollectBelow(window);
    return true;
}
