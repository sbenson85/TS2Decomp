#include "hook/hooks.h"
#include "gz/HTMLTags.h"
#include "gz/HTMLText.h"
#include "gz/cHTMLDocument.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0981512", 0x981512, 32, 0x2f9d3387, reinterpret_cast<void *>(&htmltags::FillTagTable)},
    {"FUN_a097e81d", 0x97e81d, 32, 0x81bc4891, reinterpret_cast<void *>(&htmltags::FillTagSets)},
    {"FUN_a097e7e9", 0x97e7e9, 32, 0x29507462, reinterpret_cast<void *>(&htmltags::AddTags)},
    {"FUN_a097e5ab", 0x97e5ab, 32, 0x768ce2e1, MemberAddress(static_cast<size_t (htmltags::NameHash::*)(const cRZString &) const>(&htmltags::NameHash::operator()))},
    {"FUN_a0987ec2", 0x987ec2, 32, 0x4909641c, reinterpret_cast<void *>(&htmltext::NextPosition)},
    {"FUN_a0987f1b", 0x987f1b, 32, 0xcd06d3a0, reinterpret_cast<void *>(&htmltext::IsSpaceAt)},
    {"FUN_a0987f42", 0x987f42, 32, 0x47a05cfb, reinterpret_cast<void *>(&htmltext::IsSpace)},
    {"FUN_a0981412", 0x981412, 31, 0x0eb07bfb, reinterpret_cast<void *>(&htmltext::IsLetter)},
    {"FUN_a0987fe4", 0x987fe4, 32, 0x64ddbaee, reinterpret_cast<void *>(&htmltext::IsHexDigit)},
    {"FUN_a098746c", 0x98746c, 32, 0x07cfe673, reinterpret_cast<void *>(&htmltext::TrimSpace)},
    {"FUN_a098736f", 0x98736f, 32, 0x749b5588, reinterpret_cast<void *>(&htmltext::SplitTag)},
    {"FUN_a098842c", 0x98842c, 32, 0xca556fd2, reinterpret_cast<void *>(&htmltext::EndsWith)},
    {"FUN_a098839f", 0x98839f, 32, 0xd1d3cb15, reinterpret_cast<void *>(&htmltext::ParseNumber)},
    {"FUN_a0988308", 0x988308, 32, 0x902de689, reinterpret_cast<void *>(&htmltext::ParseLength)},
    {"FUN_a0988008", 0x988008, 32, 0xacdeeb5a, reinterpret_cast<void *>(&htmltext::ParseColor)},
    {"FUN_a0983549", 0x983549, 32, 0xa216d83f, reinterpret_cast<void *>(&htmltext::ParseAlignment)},
    {"FUN_a09835c5", 0x9835c5, 32, 0x18bfa17a, reinterpret_cast<void *>(&htmltext::ParseHorizontalAlignment)},
    {"FUN_a0981218", 0x981218, 32, 0x8adf99ab, MemberAddress<&cHTMLDocument::NextToken>()},
    {"FUN_a0984272", 0x984272, 32, 0xd9e30c25, MemberAddress<&cHTMLDocument::ReadText>()},
    {"FUN_a09838eb", 0x9838eb, 32, 0xc2028ac9, MemberAddress<&cHTMLDocument::ParseAttributes>()},
    {"FUN_a098732c", 0x98732c, 32, 0xc13d0a1f, MemberAddress<&cHTMLDocument::SkipTo>()},
    {"FUN_a09872ef", 0x9872ef, 32, 0x871de076, MemberAddress<&cHTMLDocument::SkipSpace>()},
    {"FUN_a097f047", 0x97f047, 32, 0x42384af8, MemberAddress<&cHTMLDocument::TakeAttribute>()},
    {"FUN_a098713f", 0x98713f, 32, 0x63e735a5, MemberAddress<&cHTMLDocument::Shutdown>()},
};
REGISTER_HOOKS(kHooks);

} // namespace
