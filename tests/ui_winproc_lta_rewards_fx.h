#pragma once
// What the tests of the lifetime aspiration benefits' dialog (tests/ui_winproc_lta_rewards.cpp) and of the secondary
// aspiration's chooser (tests/ui_winproc_secondary_aspiration_chooser.cpp) have in common, on top of the business rewards'
// world (tests/ui_winproc_business_rewards_fx.h): a Sim with an inventory, and the benefits' object of the game's data.
#include "ui_winproc_business_rewards_fx.h"

#include "ifaces/cITSPerson.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ui/cTSWinProcLTARewardPopup.h"
#include "ui/cTSWinProcLTARewards.h"

#include <cstdint>
#include <initializer_list>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace vacdlg {

inline const ClassFacts kLtaRewardsFacts{0x108, 0x78607f, 0x786203, {{0, 0xdfd29c, 28}, {8, 0xdfd310, 4}}};
inline const ClassFacts kLtaPopupFacts{0xd8, 0x786029, 0x78617e, {{0, 0xdfd324, 31}, {8, 0xdfd3a4, 21}}};
template <> inline const ClassFacts &FactsOf<cTSWinProcLTARewards>() { return kLtaRewardsFacts; }
template <> inline const ClassFacts &FactsOf<cTSWinProcLTARewardPopup>() { return kLtaPopupFacts; }

} // namespace vacdlg

namespace ltafx {

using namespace rewfx;

constexpr uint32_t kBenefitsObject = 0x13e4861c, kLtaGroup = 0x55550001;
constexpr uint32_t kDataId = 0x1f, kDataAspirations = 0x2e, kDataEarned = 0xd9, kDataSpent = 0xda;
constexpr int32_t kSimId = 0x21; // the neighbour whose inventory World's neighbourhood has
constexpr uint32_t kSimHandle = 133;
constexpr uint32_t kBenefitsToken = 0x33e355c0, kSecondaryToken = 0x53d08989;

// fakes: cITSBehaviorConstants
struct Constants : Obj {
    std::vector<int16_t> values;
    Constants(const std::string &label, std::vector<int16_t> list) : Obj(label), values(std::move(list))
    {
        faces[0x5b267c89] = this;
        On<11, 1>([this](const uint32_t *a) { // only ax is the answer; 0 for one that is not there
            return 0x5a5a0000u | static_cast<uint16_t>(a[0] < values.size() ? values[a[0]] : 0);
        });
    }
};

// fakes: cITSPerson
struct Person : Obj {
    std::map<uint32_t, uint16_t> data;
    bool isToddler = false, isChild = false;
    cTSInventory *items = nullptr;
    explicit Person(const std::string &label) : Obj(label)
    {
        On<10, 2>([this](const uint32_t *a) {
            if (a[1] != 1) Log(name + ".GetPersonData flag " + X(a[1]));
            return 0x33330000u | Find(data, a[0]); // only ax is the answer
        });
        On<11, 3>([this](const uint32_t *a) {
            Log(name + ".SetPersonData(" + X(a[0]) + "," + X(a[1] & 0xffff) + "," + N(static_cast<int32_t>(a[2])) + ")");
            difftest::NotCounted quiet;
            data[a[0]] = static_cast<uint16_t>(a[1]);
            return 1u;
        });
        On<40, 0>([this](const uint32_t *) { return Junk(isToddler); });
        On<41, 0>([this](const uint32_t *) { return Junk(isChild); });
        On<146, 0>([this](const uint32_t *) { return U(items); });
    }
};

struct SimWorld : FxWorld {
    cTSInventory items;
    int32_t itemsAtFirst = 0;
    Person person{"sim"};
    Obj *selected = &person, *bridgeSelected = &person;
    Neighbor *neighbor;
    Record *benefits;
    std::map<uint32_t, Constants *> constants;
    std::map<int32_t, Obj *> pictures; // by benefit
    PopupParts popup{cTSWinProcLTARewardPopup::kPicture, cTSWinProcLTARewardPopup::kTitle,
                     cTSWinProcLTARewardPopup::kDescription};

    explicit SimWorld(difftest::Context &ctx) : FxWorld(ctx)
    {
        scripts[cTSWinProcLTARewardPopup::kScriptInstance] = &popup.window;
        popup.Watch(*this);

        // A teen or older with the aspirations 4 (index 2) and 0x20 (index 5).
        person.data = {{kDataId, static_cast<uint16_t>(kSimId)}, {kDataAspirations, uint16_t{0x24}},
                       {kDataEarned, uint16_t{20}}, {kDataSpent, uint16_t{8}}, {0x41, uint16_t{0}}, {0x54, uint16_t{0}}};
        person.items = &items;
        inventory = &items;
        AddToken(0x11112222, {9, 9, 9, 9, 9, 9, 9, 9});
        AddToken(kBenefitsToken, {0, 0, 0, 1, 0, 2, 1, 0}); // tracks 1, 3 and 4 have begun
        AddToken(kSecondaryToken, {0x20});
        for (uint32_t i = 0; i < 2; ++i) AddToken(0x33330000 + i, {1}); // and room for one more without a new block
        itemsAtFirst = items.TokenCount();
        neighbor = &AddNeighbor(static_cast<int16_t>(kSimId), kSimHandle, "Al", "Dee");
        objects.On<39, 0>([this](const uint32_t *) { return U(selected); });
        objects.On<43, 1>([this](const uint32_t *a) { return a[0] == kSimHandle ? U(selected) : 0u; });
        bridge.On<9, 0>([this](const uint32_t *) { return U(bridgeSelected); });
        for (const Obj *object : std::initializer_list<const Obj *>{&person, &bridge, &objects}) watched.push_back(object);

        // The numbers of the two general tracks, then of the nine aspirations'.
        benefits = &AddRecord(kBenefitsObject, "benefits", kLtaGroup);
        AddConstants(0x1019, {0, 1, 2, 3, 4, 8, 5, 6, 0, 7, 1});
        std::vector<int16_t> costs;
        for (int16_t i = 0; i < 50; ++i) costs.push_back(static_cast<int16_t>(1 + i % 3));
        AddConstants(0x101a, std::move(costs));
        benefits->behavior.On<29, 3>([this](const uint32_t *a) {
            Log("GetConstants(" + X(a[0]) + ")");
            const auto found = constants.find(a[0]);
            if (found != constants.end()) return found->second->Query(a[1], a[2]);
            Put(a[2], nullptr);
            return false;
        });
        for (int32_t index = 1; index < 50; ++index) {
            Text_(kLtaGroup, 0x95, static_cast<uint16_t>(index), "title " + N(index) + "|gives " + N(index) + "|more");
            // Of every size next to the icons' 32 x 32.
            static constexpr uint32_t kSizes[][2] = {{32, 32}, {64, 32}, {32, 64}, {16, 32}, {32, 16}, {33, 32}, {32, 33},
                                                     {31, 32}, {32, 31}};
            const auto &size = kSizes[index % std::size(kSizes)];
            pictures[index] = &Make<Buffer>("picture" + N(index), size[0], size[1]);
        }
        for (uint16_t entry = 0; entry < 12; ++entry) {
            Text_(kLtaGroup, 0x93, entry, "no aspiration " + N(entry));
            Text_(kLtaGroup, 0x94, entry, "aspiration " + N(entry));
        }
        picture = [this](uint32_t index) { return vacdlg::Find(pictures, static_cast<int32_t>(index)); };
    }
    void AddConstants(uint32_t id, std::vector<int16_t> values)
    {
        constants[id] = &Make<Constants>("constants" + X(id), std::move(values));
    }
    void AddToken(uint32_t guid, std::initializer_list<int16_t> properties)
    {
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->SetGuid(guid);
        for (int16_t property : properties) token->AddProperty(property);
        items.AddToken(token);
    }
    void DropToken(uint32_t guid)
    {
        items.RemoveTokensWithGuid(guid);
        itemsAtFirst = items.TokenCount();
    }
    cITSInventoryToken *TokenOf(uint32_t guid)
    {
        for (int32_t i = 0; i < items.TokenCount(); ++i)
            if (items.GetTokenAt(static_cast<int16_t>(i))->GetGuid() == guid) return items.GetTokenAt(static_cast<int16_t>(i));
        return nullptr;
    }
    // The secondary aspiration's token and the Sim's aspirations as the game leaves them; -1 for none.
    void SetSecondary(int16_t bit)
    {
        if (cITSInventoryToken *const token = TokenOf(kSecondaryToken)) token->SetProperty(0, bit);
        person.data[kDataAspirations] = static_cast<uint16_t>(bit > 0 ? 4 | bit : 4);
    }
    void SetPrimaryOnly(uint16_t aspirations)
    {
        SetSecondary(-1);
        person.data[kDataAspirations] = aspirations;
    }
    // Everything in the inventory; what was added since the beginning goes, for the count of blocks.
    void LogInventory()
    {
        for (int32_t i = 0; i < items.TokenCount(); ++i) {
            cITSInventoryToken *const token = items.GetTokenAt(static_cast<int16_t>(i));
            std::string line = "token " + X(token->GetGuid()) + " " + X(token->GetFlags()) + ":";
            for (int16_t p = 0; p < token->GetPropertyCount(); ++p)
                line += " " + N(static_cast<int16_t>(token->GetProperty(p)));
            Log(line);
        }
        while (items.TokenCount() > itemsAtFirst) items.RemoveTokenAt(static_cast<int16_t>(items.TokenCount() - 1));
    }
};

// The COM of World's stand-ins, which also says what it is asked for.
inline cIGZCOM *__cdecl StandLoggingCOM()
{
    static Obj com("com");
    com.On<3, 3>([](const uint32_t *a) {
        Log("com.GetClassObject(" + X(a[0]) + "," + X(a[1]) + ")");
        cITSInventoryToken *const token = cTSInventoryToken::Create();
        token->AddRef();
        Put(a[2], token);
        return 1u;
    });
    return com.As<cIGZCOM>();
}
struct SimStands : Stands {
    shape::StandIn loggingCom{0x1ae18d, &GZCOM, &StandLoggingCOM};
};

inline std::string PopupText(const cTSWinProcLTARewardPopup *popup)
{
    if (!popup) return "no popup";
    std::string text = "'" + popup->mTitle.mString + "' '" + popup->mDescription.mString + "' " + NameOf(U(popup->mImage.Get()));
    if (!popup->mUseAvoidRect) return text; // the rectangle is not set yet
    return text + " " + X(popup->mAlignFlags) + " " + N(popup->mAvoidRect.left) + "," + N(popup->mAvoidRect.top) + "," +
           N(popup->mAvoidRect.right) + "," + N(popup->mAvoidRect.bottom);
}

} // namespace ltafx
