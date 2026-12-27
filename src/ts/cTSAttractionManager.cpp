#include "ts/cTSAttractionManager.h"

#include "app/AppInit.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "rz/Singleton_20ddfb.h"
#include "ts/cITSGlobals.h"

#include <new>

namespace {

constexpr AttractionData kTurnOnWords[] = {kTurnOns1, kTurnOns2, kTurnOns3};
constexpr AttractionData kTurnOffWords[] = {kTurnOffs1, kTurnOffs2, kTurnOffs3};

// The attractions' names on screen: strings 1 to 34 of this table.
constexpr uint16_t kNameTable = 0xe1;
constexpr uint32_t kNameGroup = 0x7fa7dc7c;
constexpr uint32_t kAllProducts = 0xffffffff;

struct AttractionSpec {
    uint32_t mIcon;
    const char *mDebugName;
};

// The attractions of one pair of data words, in the order of their bits.
constexpr AttractionSpec kAttractions1[] = {
    {0x30010001, "Cologne"},     {0x30010002, "Stink"},          {0x30010003, "Fatness"},     {0x30010004, "Fitness"},
    {0x30010005, "Formal Wear"}, {0x30010006, "Swim Wear"},      {0x30010007, "Underwear"},   {0x30010008, "Vampirism"},
    {0x30010009, "Facial Hair"}, {0x30010010, "Glasses"},        {0x30010011, "Makeup"},      {0x30010012, "Full Face Makeup"},
    {0x30010013, "Hats"},        {0x30010014, "Jewelry"},
};
constexpr AttractionSpec kAttractions2[] = {
    {0x30020001, "Blonde Hair"}, {0x30020002, "Red Hair"},   {0x30020003, "Brown Hair"},  {0x30020004, "Black Hair"},
    {0x30020005, "Custom Hair"}, {0x30020006, "Grey Hair"},  {0x30020007, "Good Job"},    {0x30020008, "Unemployed"},
    {0x30020009, "Logical"},     {0x30020010, "Charismatic"}, {0x30020011, "Great Cook"}, {0x30020012, "Mechanical"},
    {0x30020013, "Creative"},    {0x30020014, "Athletic"},   {0x30020015, "Cleaning"},    {0x30020016, "Zombie"},
};
constexpr AttractionSpec kAttractions3[] = {
    {0x30030001, "Robot"}, {0x30030002, "Plantsim"}, {0x30030003, "Werewolf"}, {0x30030004, "Witch"},
};

template <size_t N>
void AddAttractions(std::vector<cTSAttraction> &attractions, const AttractionSpec (&specs)[N], AttractionData turnOnData,
                    AttractionData turnOffData)
{
    for (size_t i = 0; i < N; ++i) {
        cTSAttraction attraction;
        attraction.mIndex = static_cast<uint32_t>(attractions.size());
        attraction.mFlag = static_cast<uint16_t>(i + 1);
        attraction.mTurnOnData = turnOnData;
        attraction.mTurnOffData = turnOffData;
        attraction.mNameTable = kNameTable;
        attraction.mNameString = static_cast<uint16_t>(attraction.mIndex + 1);
        attraction.mNameGroup = kNameGroup;
        attraction.mIcon = specs[i].mIcon;
        attraction.mOptionMask = kAllProducts;
        attraction.mDebugName = specs[i].mDebugName;
        attractions.push_back(attraction);
    }
}

// The neighbour `id`, null when there is none (or no neighbour manager yet).
ifaces::cITSNeighbor *FindNeighbor(int32_t id)
{
    if (!TSGlobals()->GetNeighborManager()) return nullptr;
    return TSGlobals()->GetNeighborManager()->GetNeighbor(id, true);
}

} // namespace

cTSAttractionManager *__cdecl cTSAttractionManager::Create() { return new (std::nothrow) cTSAttractionManager; }

cTSAttractionManager::~cTSAttractionManager() = default;

bool cTSAttractionManager::QueryInterface(uint32_t riid, void **out)
{
    if (riid == cITSAttractionManager::kIid) {
        *out = static_cast<cITSAttractionManager *>(this);
        AddRef();
        return true;
    }
    return cRZUnknown::QueryInterface(riid, out);
}

bool cTSAttractionManager::Init()
{
    mAttractions.clear();
    AddAttractions(mAttractions, kAttractions1, kTurnOns1, kTurnOffs1);
    AddAttractions(mAttractions, kAttractions2, kTurnOns2, kTurnOffs2);
    AddAttractions(mAttractions, kAttractions3, kTurnOns3, kTurnOffs3);
    return true;
}

bool cTSAttractionManager::Shutdown()
{
    mAttractions.clear();
    return true;
}

bool cTSAttractionManager::GetTurnOns(int32_t neighborId, cTSAttractionPtrVector *out)
{
    if (ifaces::cITSNeighbor *const neighbor = FindNeighbor(neighborId)) {
        for (const AttractionData data : kTurnOnWords)
            GetFlaggedAttractions(data, neighbor->GetAttribute(data), out);
    }
    return false;
}

bool cTSAttractionManager::GetTurnOffs(int32_t neighborId, cTSAttractionPtrVector *out)
{
    if (ifaces::cITSNeighbor *const neighbor = FindNeighbor(neighborId)) {
        for (const AttractionData data : kTurnOffWords)
            GetFlaggedAttractions(data, neighbor->GetAttribute(data), out);
    }
    return false;
}

void cTSAttractionManager::GetFlaggedAttractions(int32_t data, uint32_t flags, cTSAttractionPtrVector *out)
{
    const uint32_t installed = appinit::GetOptionMask();
    uint16_t left = static_cast<uint16_t>(flags);
    for (const cTSAttraction &attraction : mAttractions) {
        if (!(attraction.mOptionMask & installed)) continue;
        if (attraction.mTurnOnData != data && attraction.mTurnOffData != data) continue;
        const uint32_t bit = attraction.FlagBit();
        if (!(left & bit)) continue;
        left &= ~bit;
        out->push_back(&attraction);
    }
}

void cTSAttractionManager::GetAvailableAttractions(cTSAttractionPtrVector *out)
{
    const uint32_t installed = appinit::GetOptionMask();
    for (const cTSAttraction &attraction : mAttractions) {
        if (attraction.mOptionMask & installed) out->push_back(&attraction);
    }
}

const cTSAttraction *cTSAttractionManager::GetAttraction(uint32_t index)
{
    return index < mAttractions.size() ? &mAttractions[index] : nullptr;
}

void cTSAttractionManager::SetFlag(const cTSAttraction *attraction, bool turnOn, uint16_t *flags1, uint16_t *flags2,
                                   uint16_t *flags3)
{
    if (!attraction) return;
    const int16_t data = turnOn ? attraction->mTurnOnData : attraction->mTurnOffData;
    const AttractionData(&words)[3] = turnOn ? kTurnOnWords : kTurnOffWords;
    uint16_t *const flags[] = {flags1, flags2, flags3};
    for (int i = 0; i < 3; ++i) {
        if (words[i] == data) *flags[i] |= attraction->FlagBit();
    }
}
