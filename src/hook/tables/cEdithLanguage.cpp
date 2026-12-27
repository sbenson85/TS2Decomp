#include "hook/hooks.h"
#include "ts/cEdithLanguage.h"
#include "ts/cEdithLanguageFormattersL0.h"

// Standalone shape (docs/standalone-shape.md): the game makes every language through the factory 0x449d30, so that hook
// puts our vtables in every one of them; the other slots have no entry of their own ("in_effect": "callers"). The describers
// have one: the game's body of slot 5 still leads to them.
namespace {

const HookSpec kHooks[] = {
    {"cEdithLanguage_Create", 0x449d30, 32, 0x59abd998, reinterpret_cast<void *>(&cEdithLanguage::Create)},
    {"cEdithLanguage_DescribeOperand", 0x4453f0, 32, 0x009c5f7f, MemberAddress(&cEdithLanguage::DescribeOperand)},
    {"cEdithLanguage_DescribeGenericSimCall", 0x43f7b0, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeGenericSimCall)},
    {"cEdithLanguage_DescribeFindBestAction", 0x43eab0, 32, 0xa1480900, reinterpret_cast<void *>(&edith::DescribeFindBestAction)},
    {"cEdithLanguage_DescribeUpdate", 0x449100, 32, 0x8592686a, reinterpret_cast<void *>(&edith::DescribeUpdate)},
    {"cEdithLanguage_DescribeTutorial", 0x448780, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeTutorial)},
    {"cEdithLanguage_DescribeKillObject", 0x4400c0, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeKillObject)},
    {"cEdithLanguage_DescribeCallFunctionalTree", 0x43b130, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeCallFunctionalTree)},
    {"cEdithLanguage_DescribeTurnTowards", 0x448590, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeTurnTowards)},
    {"cEdithLanguage_DescribePlaySound", 0x445f60, 32, 0x68f48373, reinterpret_cast<void *>(&edith::DescribePlaySound)},
    {"cEdithLanguage_DescribeGotoRelative", 0x43fb30, 32, 0x8592686a, reinterpret_cast<void *>(&edith::DescribeGotoRelative)},
    {"cEdithLanguage_DescribeGosubAction", 0x43f970, 32, 0x3520f503, reinterpret_cast<void *>(&edith::DescribeGosubAction)},
    {"cEdithLanguage_DescribeFind5WorstMotives", 0x43e7f0, 32, 0x8592686a, reinterpret_cast<void *>(&edith::DescribeFind5WorstMotives)},
    {"cEdithLanguage_DescribeSnap", 0x4477d0, 32, 0xa72f6dac, reinterpret_cast<void *>(&edith::DescribeSnap)},
    {"cEdithLanguage_DescribeUserEvent", 0x4493b0, 32, 0x79128bc3, reinterpret_cast<void *>(&edith::DescribeUserEvent)},
    {"cEdithLanguage_DescribeLoco", 0x4402c0, 32, 0x79128bc3, reinterpret_cast<void *>(&edith::DescribeLoco)},
    {"cEdithLanguage_DescribeTokenFlags", 0x4412a0, 32, 0xac9691ed, reinterpret_cast<void *>(&edith::DescribeTokenFlags)},
};
REGISTER_HOOKS(kHooks);

} // namespace
