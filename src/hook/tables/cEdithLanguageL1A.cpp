#include "hook/hooks.h"
#include "ts/cEdithLanguageFormattersL1A.h"

namespace {

// The game's body of slot 5 (0x44a280) leads to these through 0x444450: the language in ecx, the rest on the stack.
struct DescriberAdapters {
    template <edith::OperandDescriber *Describe>
    static void __fastcall Call(cEdithLanguage *language, void *, const XPrimParam *param, cITSObjectSelector *object, cIGZString *out,
                                uint32_t treeId)
    {
        Describe(*language, param, object, out, treeId);
    }
};

const HookSpec kHooks[] = {
    {"cEdithLanguage_DescribeDistanceTo", 0x43e250, 32, 0xa1480900, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeDistanceTo>)},
    {"cEdithLanguage_DescribePushInteraction", 0x4462e0, 32, 0x7ddfdf14, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribePushInteraction>)},
    {"cEdithLanguage_DescribeAlterBudget", 0x43acf0, 32, 0x93d75488, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeAlterBudget>)},
    {"cEdithLanguage_DescribeNewRelationship", 0x443da0, 32, 0x9b6e069d, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeNewRelationship>)},
    {"cEdithLanguage_DescribeSetMotiveDelta", 0x446ed0, 32, 0xa1480900, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeSetMotiveDelta>)},
    {"cEdithLanguage_DescribeSetToNext", 0x447080, 32, 0x48abcc19, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeSetToNext>)},
    {"cEdithLanguage_DescribeTestObjectType", 0x4482f0, 32, 0x53559294, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeTestObjectType>)},
    {"cEdithLanguage_DescribeMakeActionString", 0x440910, 32, 0xc784bd46, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeMakeActionString>)},
    {"cEdithLanguage_DescribeManageInventory", 0x441480, 32, 0x90d6fcf9, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeManageInventory>)},
    {"cEdithLanguage_DescribeAnimateSim", 0x4395a0, 32, 0xe40a4b18, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeAnimateSim>)},
    {"cEdithLanguage_DescribeLookAt", 0x440470, 32, 0xac1a4a4e, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeLookAt>)},
    {"cEdithLanguage_DescribeChangeLight", 0x43c070, 32, 0xa72f6dac, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeChangeLight>)},
    {"cEdithLanguage_DescribeEffect", 0x43b820, 32, 0xf38dd196, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeEffect>)},
    {"cEdithLanguage_DescribeNewReach", 0x4435d0, 32, 0x792bd7d9, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeNewReach>)},
    {"cEdithLanguage_DescribeMessage", 0x443290, 32, 0x05efb8b2, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeMessage>)},
    {"cEdithLanguage_DescribeChangeOutfit", 0x43c3c0, 32, 0xeb4cbc30, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeChangeOutfit>)},
    {"cEdithLanguage_DescribeCinematic", 0x43c7c0, 32, 0xf26d0ffc, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeCinematic>)},
    {"cEdithLanguage_DescribeSatisfyWant", 0x4495b0, 32, 0x8b1236ad, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeSatisfyWant>)},
    {"cEdithLanguage_DescribeFollowSim", 0x43f580, 32, 0x671c0269, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeFollowSim>)},
    {"cEdithLanguage_DescribeLuaScript", 0x446ae0, 32, 0x44667698, reinterpret_cast<void *>(&DescriberAdapters::Call<&edith::DescribeLuaScript>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
