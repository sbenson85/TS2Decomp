#include "hook/hooks.h"
#include "ts/cEdithLanguageFormattersL1B.h"

// The game's body of slot 5 of cEdithLanguage (0x44a280, through 0x444450) still leads to these describers.
namespace {

template <edith::NodeDescriber &Describe> void *Address()
{
    return reinterpret_cast<void *>(&edith::DescriberAdapters::Call<Describe>);
}

const HookSpec kHooks[] = {
    {"cEdithLanguage_DescribeExpression", 0x43e3d0, 32, 0x5c41d7dd, Address<edith::DescribeExpression>()},
    {"cEdithLanguage_DescribeDirectionTo", 0x43e0d0, 32, 0xa1480900, Address<edith::DescribeDirectionTo>()},
    {"cEdithLanguage_DescribeFindFunctionalObject", 0x43edd0, 32, 0xae2ad2c7, Address<edith::DescribeFindFunctionalObject>()},
    {"cEdithLanguage_DescribeFindGoodLocation", 0x43f060, 32, 0x9a9f8585, Address<edith::DescribeFindGoodLocation>()},
    {"cEdithLanguage_DescribeMakeNewCharacter", 0x440f30, 32, 0x8645c952, Address<edith::DescribeMakeNewCharacter>()},
    {"cEdithLanguage_DescribeCallNamedTree", 0x43b340, 32, 0x9b0f9264, Address<edith::DescribeCallNamedTree>()},
    {"cEdithLanguage_DescribeUIEffect", 0x448940, 32, 0xc9af9716, Address<edith::DescribeUIEffect>()},
    {"cEdithLanguage_DescribeDialog", 0x43d2d0, 32, 0xef115505, Address<edith::DescribeDialog>()},
    {"cEdithLanguage_DescribeCreateObject", 0x43ca60, 32, 0x77d9889f, Address<edith::DescribeCreateObject>()},
    {"cEdithLanguage_DescribeGotoRoutingSlot", 0x43fe10, 32, 0x9f8e7564, Address<edith::DescribeGotoRoutingSlot>()},
    {"cEdithLanguage_DescribeAnimateObject", 0x438500, 32, 0x971b6d36, Address<edith::DescribeAnimateObject>()},
    {"cEdithLanguage_DescribeAnimateOverlay", 0x438b70, 32, 0xe40a4b18, Address<edith::DescribeAnimateOverlay>()},
    {"cEdithLanguage_DescribeAnimateStop", 0x439fc0, 32, 0x94033098, Address<edith::DescribeAnimateStop>()},
    {"cEdithLanguage_DescribeMaterialChange", 0x4428e0, 32, 0xfcaab247, Address<edith::DescribeMaterialChange>()},
    {"cEdithLanguage_DescribeSnapInto", 0x4475a0, 32, 0x8645c952, Address<edith::DescribeSnapInto>()},
    {"cEdithLanguage_DescribeDebug", 0x43ceb0, 32, 0x5fd3b13f, Address<edith::DescribeDebug>()},
    {"cEdithLanguage_DescribeArrayOperation", 0x43a780, 32, 0x3ecb9c45, Address<edith::DescribeArrayOperation>()},
    {"cEdithLanguage_DescribeRayTrace", 0x4467f0, 32, 0x3add1171, Address<edith::DescribeRayTrace>()},
    {"cEdithLanguage_DescribeOnTimer", 0x445c20, 32, 0x2f9d9271, Address<edith::DescribeOnTimer>()},
    {"cEdithLanguage_DescribeTreeCall", 0x447ac0, 32, 0xfbd8f9d5, reinterpret_cast<void *>(&edith::DescriberAdapters::TreeCall)},
};
REGISTER_HOOKS(kHooks);

} // namespace
