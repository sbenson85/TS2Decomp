// The hover proxies of a window's children (src/ui/HoverProxies.h). Built /O1 as the game's.
#include "ui/HoverProxies.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "ui/cTSHoverProxyFilter.h"

namespace hover_proxies {

namespace {

void HangFilter(cIGZWin *window, void *filter)
{
    window->AddMessageHook(As<ifaces::cIGZWinMessageFilter>(filter));
    window->VisitChildren(cIGZWin::kIid, &AddFilter, filter);
}

} // namespace

bool __cdecl Install(cIGZWin *window)
{
    window->VisitChildren(cIGZWin::kIid, &InstallOnProxy, nullptr);
    return true;
}

bool __cdecl InstallOnProxy(cIGZWin *, uint32_t, void *child, void *)
{
    cIGZWin *const window = static_cast<cIGZWin *>(child);
    cRZAutoRefCount<ifaces::cIGZVariant> property;
    if (window->GetProperty(kProxyProperty, property.AsOut())) {
        const cRZAutoRefCount<cTSHoverProxyFilter> filter(new cTSHoverProxyFilter(window));
        HangFilter(window, filter.Get());
    } else {
        window->VisitChildren(cIGZWin::kIid, &InstallOnProxy, nullptr);
    }
    return true;
}

bool __cdecl AddFilter(cIGZWin *, uint32_t, void *child, void *context)
{
    HangFilter(static_cast<cIGZWin *>(child), context);
    return true;
}

} // namespace hover_proxies
