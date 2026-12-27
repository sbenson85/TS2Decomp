#include "hook/hooks.h"
#include "gz/cHTMLDocument.h"

namespace {

// Only cGZWinHTML makes pages, and it is ours: its constructor and theirs bring in every virtual, and they the parser and the
// elements. ParseBlock and ParseInline, where every tag comes past, are here because the parser calls itself: tools/callers.py
// cannot see that a ring of functions is never entered, and these two cut every ring.
const HookSpec kHooks[] = {
    {"cHTMLDocument_ParseBlock", 0x983d2b, 32, 0xc06460a5, MemberAddress<&cHTMLDocument::ParseBlock>()},
    {"cHTMLDocument_ParseInline", 0x985103, 32, 0xfb481c61, MemberAddress<&cHTMLDocument::ParseInline>()},
};
REGISTER_HOOKS(kHooks);

} // namespace