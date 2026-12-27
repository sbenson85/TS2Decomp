// nTSGenetics::cTSGeneticsManager: what a child inherits from its parents' DNA (the steps of Breed, cTSGeneticsManager.cpp):
// the single genes, a human's face, a pet's coat markings.
#include "ts/cTSGeneticsManager.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSNeighborManager.h"
#include "misc/HexParse.h"
#include "rz/cGZAllocatorService.h" // FreeThroughAllocatorService
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cTSNeighbor.h"

#include <algorithm>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace nTSGenetics {
namespace {

using nTSCASCore::cITSCASBodyPartSystem;
using nTSCASCore::cITSHairToneEntry;
using nTSCASCore::cITSSkinCatalog;
using nTSCASCore::cITSSkinToneEntry;
using nTSCASCore::cITSTextureOverlayEntry;
using nTSCASCore::ServiceStringVector;
using nTSCASCore::SkinPtrVector;

// ---- lists of genes ----

// The lists a DNA hands out are the caller's to free (allocator service storage).
struct MarkingList : DNAWeightedVector {
    MarkingList() : DNAWeightedVector{} {}
    MarkingList(const MarkingList &) = delete;
    MarkingList &operator=(const MarkingList &) = delete;
    ~MarkingList() { Clear(); }
};

void Append(DNAWeightedVector &list, const DNAWeightedGene &marking)
{
    if (list.end == list.capacity)
        list.InsertReallocate(list.end, &marking);
    else
        ::new (list.end++) DNAWeightedGene(marking);
}

void Assign(DNAWeightedGene &to, const DNAWeightedGene &from)
{
    to.name.mString = from.name.mString;
    to.value.mString = from.value.mString;
    to.weight = from.weight;
}

void Erase(DNAWeightedVector &list, uint32_t index)
{
    for (DNAWeightedGene *marking = list.begin + index; marking + 1 != list.end; ++marking) Assign(*marking, marking[1]);
    std::destroy_at(--list.end);
}

// ---- the skin catalog ----

constexpr uint8_t kAnyAge = 0xff, kAnyGender = 0xff, kAnySpecies = 0xff;
constexpr uint32_t kAnyFlags = 0xffffffff;
constexpr uint16_t kAnyPart = 0xffff, kAnyCategory = 0xffff;
constexpr uint32_t kEyeColorOverlay = 3;

cITSSkinCatalog *SkinCatalog() { return CachedService<cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>(); }

template <class Entry> float GeneticValue(Entry *entry) { return entry->GetSkinEntryBase()->GetGenetic(); }

// The catalog's entries for the parents' alleles (family keys).
template <class Entry> struct ParentEntries {
    Entry *a = nullptr;
    Entry *b = nullptr;

    ParentEntries(const SkinPtrVector &entries, const cRZString &alleleA, const cRZString &alleleB)
    {
        const cGZPersistResourceKey familyA = ParseKey(alleleA.ToChar());
        const cGZPersistResourceKey familyB = ParseKey(alleleB.ToChar());
        for (void *const item : entries) {
            if (Found()) break;
            auto *const entry = static_cast<Entry *>(item);
            if (SameKey(*entry->GetFamily(), familyA)) a = entry;
            if (SameKey(*entry->GetFamily(), familyB)) b = entry;
        }
    }
    bool Found() const { return a && b; }
};

// Which parent's allele a child shows.
enum class Dominant { kEither, kA, kB };

// The allele of the lower genetic value is the dominant one; alleles the catalog does not have are alike.
template <class Entry>
Dominant CompareAlleles(const SkinPtrVector &entries, const cRZString &alleleA, const cRZString &alleleB)
{
    const ParentEntries<Entry> parents(entries, alleleA, alleleB);
    if (!parents.Found()) return Dominant::kEither;
    const float a = GeneticValue(parents.a), b = GeneticValue(parents.b);
    if (a < b) return Dominant::kA;
    return b < a ? Dominant::kB : Dominant::kEither;
}

Dominant CompareHairTones(const cRZString &alleleA, const cRZString &alleleB)
{
    SkinPtrVector entries;
    SkinCatalog()->FindType3(&entries, kAnyAge, kAnyGender, kAnySpecies, kAnyFlags, nullptr);
    return CompareAlleles<cITSHairToneEntry>(entries, alleleA, alleleB);
}

Dominant CompareEyeColors(const cRZString &alleleA, const cRZString &alleleB)
{
    SkinPtrVector entries;
    SkinCatalog()->FindType4(&entries, kAnyAge, kAnyGender, kAnySpecies, nullptr, nullptr, nullptr, kAnyPart, kAnyCategory);
    std::erase_if(entries, [](void *entry) {
        return static_cast<cITSTextureOverlayEntry *>(entry)->GetSubtype() != kEyeColorOverlay;
    });
    return CompareAlleles<cITSTextureOverlayEntry>(entries, alleleA, alleleB);
}

// ---- faces ----

// The body part data in a sim's character file, and the class of the object that holds it.
constexpr uint32_t kBodyDataType = 0xcccef852, kBodyDataIid = 0xaccef84c;

// The regions the CAS system blends a face by; the second region of a pair always comes from the same parent.
struct FaceRegion {
    const char *name;
    const char *companion;
};
constexpr FaceRegion kFaceRegions[] = {
    {"nose", nullptr}, {"brow", nullptr}, {"mouth", "cheek"}, {"eyes", "cheekbones"}, {"jaw", nullptr}, {"ears", nullptr},
};
constexpr const char *kDefaultArchetypeName = "descendantArchetypeName";

cRZString FacialFeaturesOf(cITSSimDNA *dna)
{
    return dna ? cRZString(GenePair(dna, kFacialFeaturesGene).First()->ToChar()) : cRZString();
}

} // namespace

cGZPersistResourceKey ParseKey(const char *text)
{
    cGZPersistResourceKey key;
    hexparse::ParseGuidText(&key, text);
    return key;
}

cGZPersistResourceKey __cdecl BaseCoatKey(int32_t species)
{
    switch (species) {
    case kLargeDog:
    case kSmallDog: return ParseKey("f2007fbf-8615-455b-af0c-1ba00faed85b");
    case kCat: return ParseKey("304f2db9-7e31-4acb-ad7b-a20183a970f0");
    default: return {};
    }
}

// ---- single genes ----

cIGZString *cTSGeneticsManager::PickAllele(const GenePair *pair)
{
    cIGZString *const first = pair->First(), *const second = pair->Second();
    if (!first || first->Strlen() == 0) return second;
    if (!second || second->Strlen() == 0) return first;
    return Chance(50) ? first : second;
}

bool cTSGeneticsManager::InheritGene(uint32_t gene, cITSSimDNA *dnaA, cITSSimDNA *dnaB, GenePair *out, cITSSimDNA *child)
{
    if (!dnaA || !dnaB || !child) return false;
    const GenePair pairA(dnaA, gene), pairB(dnaB, gene);
    cRZString alleleA((Chance(50) ? pairA.First() : pairA.Second())->ToChar());
    cRZString alleleB((Chance(50) ? pairB.First() : pairB.Second())->ToChar());

    Dominant dominant = Dominant::kEither;
    switch (gene) {
    case kHairToneGene: dominant = CompareHairTones(alleleA, alleleB); break;
    case kEyeColorGene: dominant = CompareEyeColors(alleleA, alleleB); break;
    case kSkinToneRangeGene:
        if (InheritSkinTone(dnaA, dnaB, alleleA, alleleB, out, child)) return true;
        break;
    case 4:
    case kFacialFeaturesGene: // InheritFace
    case kSkinToneGene:       // with the range gene
    case kFirstStringCountGene: return false; // InheritGenes: a whole list from one parent
    default:
        if (gene >= kStringGenes) return false;
        if (gene >= kMarkingNameGenes) {
            // A parent without the gene does not count, unless neither has it.
            const cIGZString *const pickedA = PickAllele(&pairA), *const pickedB = PickAllele(&pairB);
            const bool hasA = pickedA->Strlen() != 0, hasB = pickedB->Strlen() != 0;
            if (hasA || hasB) {
                // ORIGINAL-BUG: A's allele stands in for a missing one of B's, but B's does not for one of A's: that stays
                // empty (0x4fa6f0).
                alleleA = pickedA->ToChar();
                alleleB = (hasB ? pickedB : pickedA)->ToChar();
            }
        }
        break;
    }

    if (dominant == Dominant::kEither) dominant = Chance(50) ? Dominant::kA : Dominant::kB;
    if (dominant == Dominant::kA)
        out->Set(alleleA, alleleB);
    else
        out->Set(alleleB, alleleA);
    return true;
}

// The skin tone genes. A sim's range gene is the two tones of its parents, its skin tone gene the tone it has (twice the same
// key), drawn from the tones between the two: here from the tones between one tone of each parent. A tone of genetic value 0
// does not mix: the child has a parent's. False, with the alleles redrawn from the parents' own tones, when the catalog lacks
// one of them.
bool cTSGeneticsManager::InheritSkinTone(cITSSimDNA *dnaA, cITSSimDNA *dnaB, cRZString &alleleA, cRZString &alleleB,
                                         GenePair *out, cITSSimDNA *child)
{
    GenePair tonesA(dnaA, kSkinToneGene), tonesB(dnaB, kSkinToneGene);
    const GenePair rangeA(dnaA, kSkinToneRangeGene), rangeB(dnaB, kSkinToneRangeGene);
    if (tonesA.First()->Strlen() == 0) tonesA.SetFirst(rangeA.First());
    if (tonesA.Second()->Strlen() == 0) tonesA.SetSecond(rangeA.Second());
    if (tonesB.First()->Strlen() == 0) tonesB.SetFirst(rangeB.First());
    if (tonesB.Second()->Strlen() == 0) tonesB.SetSecond(rangeB.Second());
    alleleA = (Chance(50) ? tonesA.First() : tonesA.Second())->ToChar();
    alleleB = (Chance(50) ? tonesB.First() : tonesB.Second())->ToChar();

    SkinPtrVector entries;
    SkinCatalog()->FindType2(&entries, kAnyAge, kAnyGender, kAnySpecies, kAnyFlags, nullptr);
    const ParentEntries<cITSSkinToneEntry> parents(entries, alleleA, alleleB);
    if (!parents.Found()) return false;
    const float geneticA = GeneticValue(parents.a), geneticB = GeneticValue(parents.b);

    if (geneticA == 0 || geneticB == 0) {
        const bool pureA = tonesA.First()->IsEqual(tonesA.Second(), true) && geneticA == 0;
        const bool pureB = tonesB.First()->IsEqual(tonesB.Second(), true) && geneticB == 0;
        const bool takeA = pureA == pureB ? Chance(50) : pureA;
        if (takeA)
            out->Set(alleleA, alleleB);
        else
            out->Set(alleleB, alleleA);
        out->StoreIn(child, kSkinToneGene);
        return true;
    }

    const auto [lowest, highest] = std::minmax(geneticA, geneticB);
    std::vector<cITSSkinToneEntry *> between;
    for (void *const item : entries) {
        auto *const entry = static_cast<cITSSkinToneEntry *>(item);
        const float genetic = GeneticValue(entry);
        if (lowest <= genetic && genetic <= highest) between.push_back(entry);
    }
    cITSSkinToneEntry *const tone = between[mRandom.RandomUint32Uniform(static_cast<uint32_t>(between.size()))];
    GenePair childTone(child, kSkinToneGene);
    childTone.SetBoth(*tone->GetFamily());
    childTone.StoreIn(child, kSkinToneGene);
    out->Set(alleleA, alleleB);
    return true;
}

// ---- everything ----

bool cTSGeneticsManager::InheritGenes(int32_t species, cITSSimDNA *dnaA, cITSSimDNA *dnaB, int16_t parentA, int16_t parentB,
                                      cITSSimDNA *child, const char *archetypeName, uint8_t strongGenes)
{
    if (!dnaA || !dnaB || !child) return false;
    constexpr uint32_t kFirstGene = 1, kLastGene = 15;
    for (uint32_t gene = kFirstGene; gene <= kLastGene; ++gene) {
        if (!dnaA->HasGene(gene) && !dnaB->HasGene(gene)) continue;
        GenePair alleles;
        if (InheritGene(gene, dnaA, dnaB, &alleles, child)) alleles.StoreIn(child, gene);
    }

    if (species == kHuman) {
        ifaces::cITSNeighborManager *const neighbors = TSGlobals()->GetNeighborManager();
        cRZAutoRefCount<cIGZUnknown> bodyA, bodyB;
        if (auto *const neighbor = As<cITSNeighbor>(neighbors->GetNeighbor(parentA, 1)))
            LoadCharacterResource(neighbor, kBodyDataType, kBodyDataIid, bodyA.AsPPVoid());
        if (auto *const neighbor = As<cITSNeighbor>(neighbors->GetNeighbor(parentB, 1)))
            LoadCharacterResource(neighbor, kBodyDataType, kBodyDataIid, bodyB.AsPPVoid());
        return InheritFace(bodyA.Get(), bodyB.Get(), dnaA, dnaB, child, archetypeName, strongGenes);
    }

    InheritMarkings(species, dnaA, dnaB, child);
    {
        DNAStringVector strings;
        (Chance(51) ? dnaB : dnaA)->GetStringGenes(&strings);
        child->SetStringGenes(&strings, 1);
    }
    DNAStringVector strings;
    (Chance(51) ? dnaB : dnaA)->GetAdditionalStringGenes(&strings);
    child->SetAdditionalStringGenes(&strings, 1);
    return true;
}

// ---- a human's face ----

bool cTSGeneticsManager::InheritFace(cIGZUnknown *bodyA, cIGZUnknown *bodyB, cITSSimDNA *dnaA, cITSSimDNA *dnaB,
                                     cITSSimDNA *child, const char *archetypeName, uint8_t strongGenes)
{
    if (!bodyA || !bodyB) return false;
    const cRZString featuresA = FacialFeaturesOf(dnaA), featuresB = FacialFeaturesOf(dnaB);

    // Each region from one parent, and with it that parent's mark that it is passed on.
    ServiceStringVector regions; // "nose,1": parent A's, "nose,0": B's
    std::string features;
    for (const FaceRegion &region : kFaceRegions) {
        const bool inA = featuresA.Find(region.name, 0, false) >= 0;
        const bool inB = featuresB.Find(region.name, 0, false) >= 0;
        const bool fromA = strongGenes && inB && !inA ? !Chance(67) : Chance(50);
        if (fromA ? inA : inB) features.append(region.name).append(",");
        const char *const parent = fromA ? ",1" : ",0";
        regions.emplace_back(region.name).append(parent);
        if (region.companion) regions.emplace_back(region.companion).append(parent);
    }
    if (child) {
        GenePair childFeatures(child, kFacialFeaturesGene);
        childFeatures.SetFirst(new cRZString(features));
        childFeatures.StoreIn(child, kFacialFeaturesGene);
    }

    auto *const parts = CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
    const std::string archetype = archetypeName ? archetypeName : kDefaultArchetypeName;
    if (!archetype.empty()) parts->EraseAgeName(archetype.c_str());
    parts->ClearStacks();
    ServiceStringVector unused;
    parts->CheckRegionPairs(bodyA, bodyB, &regions, &unused);
    cRZAutoRefCount<cIGZUnknown> body;
    GZCOM()->GetClassObject(kBodyDataType, kBodyDataIid, body.AsPPVoid());
    parts->ApplyToAllParts(body.Get());
    parts->ImportPartData(body.Get(), archetype.c_str());
    return true;
}

// ---- a pet's coat markings ----

// The parents' markings share out by marking value (the colour), one parent's for each. A marking in the coat's own colour goes
// with its parent's first marking.
void cTSGeneticsManager::MixMarkings(int32_t species, const DNAWeightedVector *markingsA, const DNAWeightedVector *markingsB,
                                     DNAWeightedVector *out)
{
    const cGZPersistResourceKey baseCoat = BaseCoatKey(species);
    GZServiceString baseCoatText;
    nTSCASCore::SkinKeyToText(&baseCoat, &baseCoatText);

    struct Candidates {
        std::vector<std::pair<const DNAWeightedGene *, float>> fromA, fromB; // with their places in the parent's list
    };
    std::map<std::string, Candidates> byValue;
    const auto collect = [&](const DNAWeightedVector &markings, auto Candidates::*side) {
        for (uint32_t i = 0; i < markings.Size(); ++i) {
            const DNAWeightedGene &marking = markings.begin[i];
            const bool inBaseCoat = std::string_view(marking.value.mString) == std::string_view(baseCoatText);
            const std::string &value = inBaseCoat ? markings.begin[0].value.mString : marking.value.mString;
            (byValue[value].*side).emplace_back(&marking, static_cast<float>(i));
        }
    };
    collect(*markingsA, &Candidates::fromA);
    collect(*markingsB, &Candidates::fromB);

    // About the old order: each moves back by less than one place.
    std::map<float, const DNAWeightedGene *> inherited;
    for (const auto &[value, candidates] : byValue) {
        for (const auto &[marking, place] : Chance(50) ? candidates.fromA : candidates.fromB)
            inherited[static_cast<float>(mRandom.RandomDoubleUniform()) + place] = marking;
    }

    std::destroy(out->begin, out->end);
    out->end = out->begin;
    for (const auto &[place, marking] : inherited) Append(*out, *marking);
}

// The child's two alleles, each a list of markings mixed from one allele of each parent; the shown one (first) then marks some
// of the other.
void cTSGeneticsManager::InheritMarkings(int32_t species, cITSSimDNA *dnaA, cITSSimDNA *dnaB, cITSSimDNA *child)
{
    MarkingList firstOfA, secondOfA, firstOfB, secondOfB;
    const bool swapA = Chance(33);
    dnaA->GetWeightedGenes(&firstOfA, swapA);
    dnaA->GetWeightedGenes(&secondOfA, !swapA);
    const bool swapB = Chance(33);
    dnaB->GetWeightedGenes(&firstOfB, swapB);
    dnaB->GetWeightedGenes(&secondOfB, !swapB);
    MarkingList first, second;
    MixMarkings(species, &firstOfA, &firstOfB, &first);
    MixMarkings(species, &secondOfA, &secondOfB, &second);

    if (Chance(33) && second.Size() > first.Size())
        Erase(second, first.Size() + mRandom.RandomUint32Uniform(second.Size() - first.Size()));
    const uint32_t copies = std::min(first.Size(), mRandom.RandomUint32Uniform(3) + 1);
    for (uint32_t n = 0; n < copies; ++n) {
        const uint32_t i = mRandom.RandomUint32Uniform(first.Size());
        if (i < second.Size())
            Assign(second.begin[i], first.begin[i]);
        else
            Append(second, first.begin[i]);
    }

    const GenePair counts(child, kMarkingCountGene);
    counts.First()->Sprintf("%d", first.Size());
    counts.Second()->Sprintf("%d", second.Size());
    counts.StoreIn(child, kMarkingCountGene);
    for (uint32_t i = 0; i < std::max(first.Size(), second.Size()); ++i) {
        const GenePair names(child, kMarkingNameGenes + i), values(child, kMarkingValueGenes + i),
            weights(child, kMarkingWeightGenes + i);
        const auto write = [&](const DNAWeightedGene &marking, cIGZString *(GenePair::*allele)() const) {
            (names.*allele)()->Copy(marking.name);
            (values.*allele)()->Copy(marking.value);
            (weights.*allele)()->Sprintf("%d", marking.weight);
        };
        if (i < first.Size()) write(first.begin[i], &GenePair::First);
        if (i < second.Size()) write(second.begin[i], &GenePair::Second);
        names.StoreIn(child, kMarkingNameGenes + i);
        values.StoreIn(child, kMarkingValueGenes + i);
        weights.StoreIn(child, kMarkingWeightGenes + i);
    }
}

} // namespace nTSGenetics
