#include "hook/hooks.h"
#include "gz/HTMLTableElements.h"
#include "gz/HTMLText.h"
#include "gz/StretchBlit.h"
#include "gz/cHTMLDocument.h"
#include "gz/cHTMLIMG.h"
#include "gz/cHTMLLayout.h"
#include "gz/cHTMLTextSegment.h"

namespace {

const HookSpec kHooks[] = {
    {"cHTMLDocument_GetEntity", 0x97f2d5, 32, 0x174f44ff, MemberAddress<&cHTMLDocument::GetEntity>()},
    {"FUN_a097f146", 0x97f146, 32, 0x222c4473, MemberAddress<&cHTMLDocument::GetFont>()},
    {"FUN_a097ed75", 0x97ed75, 32, 0x090fa567, MemberAddress<&cHTMLDocument::MakeBullet>()},
    {"FUN_a09883c4", 0x9883c4, 32, 0x3df6c84e, reinterpret_cast<void *>(static_cast<bool(__cdecl *)(const cRZString &, char)>(&htmltext::StartsWith))},
    {"FUN_a09883ea", 0x9883ea, 32, 0x543c56c9, reinterpret_cast<void *>(static_cast<bool(__cdecl *)(const cRZString &, uint32_t, const char *)>(&htmltext::StartsWith))},
    {"FUN_a0988f38", 0x988f38, 32, 0x2a301f62, reinterpret_cast<void *>(&htmltext::NormalizeSpace)},
    {"FUN_a0983806", 0x983806, 10, 0x7dfa7afa, MemberAddress<&cHTMLDocument::SkipAddress>()},
    {"FUN_a0983c6a", 0x983c6a, 10, 0x015d0f87, MemberAddress<&cHTMLDocument::SkipBDO>()},
    {"FUN_a098425b", 0x98425b, 10, 0x26a06137, MemberAddress<&cHTMLDocument::SkipButton>()},
    {"FUN_a0984265", 0x984265, 13, 0x404ac772, MemberAddress<&cHTMLDocument::SkipCaption>()},
    {"FUN_a0984471", 0x984471, 13, 0xbd30f592, MemberAddress<&cHTMLDocument::SkipDir>()},
    {"FUN_a09846fd", 0x9846fd, 10, 0x7df7aa8f, MemberAddress<&cHTMLDocument::SkipFieldSet>()},
    {"FUN_a09851fd", 0x9851fd, 10, 0xb2d7dca5, MemberAddress<&cHTMLDocument::SkipLabel>()},
    {"FUN_a0985598", 0x985598, 13, 0x7981efa6, MemberAddress<&cHTMLDocument::SkipMenu>()},
    {"FUN_a098566f", 0x98566f, 10, 0x6ad91618, MemberAddress<&cHTMLDocument::SkipNoScript>()},
    {"FUN_a0985679", 0x985679, 10, 0xcc3d7487, MemberAddress<&cHTMLDocument::SkipObject>()},
    {"FUN_a098577f", 0x98577f, 10, 0x92f338cd, MemberAddress<&cHTMLDocument::SkipOptGroup>()},
    {"FUN_a09859e2", 0x9859e2, 10, 0x1bee6ec2, MemberAddress<&cHTMLDocument::SkipQ>()},
    {"FUN_a09860e9", 0x9860e9, 10, 0x45ff1645, MemberAddress<&cHTMLDocument::SkipSub>()},
    {"FUN_a09860f3", 0x9860f3, 10, 0x66da1492, MemberAddress<&cHTMLDocument::SkipSup>()},
    {"FUN_a09866c9", 0x9866c9, 10, 0x3f3416f3, MemberAddress<&cHTMLDocument::SkipTextArea>()},
    {"FUN_a09893f0", 0x9893f0, 21, 0xa8f0e081, MemberAddress<&cHTMLTABLE::SetBorder>()},
    {"FUN_a098964f", 0x98964f, 21, 0xc75aa1db, MemberAddress<&cHTMLTABLE::SetWidth>()},
    {"FUN_a0989522", 0x989522, 32, 0x0302b24f, MemberAddress<&cHTMLTABLE::SetColor>()},
    {"FUN_a098939e", 0x98939e, 32, 0x02461845, MemberAddress<&cHTMLTD::SetBackgroundColor>()},
    {"FUN_a0988566", 0x988566, 32, 0x1aae2908, reinterpret_cast<void *>(&cHTMLIMGAdapters::Construct)},
    {"FUN_a0988715", 0x988715, 32, 0xd0d6e2dd, reinterpret_cast<void *>(&cHTMLTextSegmentAdapters::Construct)},
    {"FUN_a097d0b1", 0x97d0b1, 32, 0x4c50c87c, MemberAddress<&cHTMLLayout::Append>()},
    {"FUN_a097d4c7", 0x97d4c7, 32, 0x2180a5d0, MemberAddress<&cHTMLLayout::Flush>()},
    {"FUN_a097d17e", 0x97d17e, 32, 0xf94982c6, MemberAddress<&cHTMLLayout::MeasureLine>()},
    {"FUN_a097d2d0", 0x97d2d0, 32, 0xe548ebdc, MemberAddress<&cHTMLLayout::EndLine>()},
    {"FUN_a097d11a", 0x97d11a, 32, 0xbda7fab5, MemberAddress<&cHTMLLayout::PushLeft>()},
    {"FUN_a097d153", 0x97d153, 32, 0x35e015fd, MemberAddress<&cHTMLLayout::PushRight>()},
    {"FUN_a097d5ec", 0x97d5ec, 32, 0x9eef0d5b, MemberAddress<&cHTMLLayout::ToDocument>()},
    {"FUN_a097d26b", 0x97d26b, 32, 0xe2543c70, MemberAddress(static_cast<void (cHTMLLayout::*)(const cGZRect *, cGZRect *) const>(&cHTMLLayout::ToWindow))},
    {"FUN_a097d406", 0x97d406, 32, 0xf085e258, MemberAddress<&cHTMLLayout::IsVisible>()},
    {"FUN_a092c6b0", 0x92c6b0, 32, 0xab05569d, reinterpret_cast<void *>(&StretchBlit)},
};
REGISTER_HOOKS(kHooks);

} // namespace
