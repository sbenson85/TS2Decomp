#pragma once
#include <cstdint>

class cIGZWin;
namespace ifaces {
class cIGZWinMessageFilter;
}

// Tooltips that work over a control's children too: a window with the hover proxy property gets a cTSHoverProxyFilter,
// and so does everything below it, so hovering any of them shows the window's tooltip. RVAs are 1.18.0.187.
namespace hover_proxies {

constexpr uint32_t kProxyProperty = 0x030092ac; // on the windows of a UI script; its value does not matter

// 0x744829: installs the filters below `window`. Always true.
bool __cdecl Install(cIGZWin *window);

// 0x74226b (a cIGZWin::ChildVisitor): a filter for `child` and its descendants when it has the property, else the search
// goes on below it.
bool __cdecl InstallOnProxy(cIGZWin *parent, uint32_t id, void *child, void *context);

// 0x741ed0 (a cIGZWin::ChildVisitor): hangs the filter that is `context` on `child` and its descendants.
bool __cdecl AddFilter(cIGZWin *parent, uint32_t id, void *child, void *context);

} // namespace hover_proxies
