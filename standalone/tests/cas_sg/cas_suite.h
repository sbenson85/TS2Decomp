#pragma once
// golden_cas_sg: Create-a-Sim's data. Genes and what a child gets of its parents', the star signs, the entries that
// describe clothes, tones and face modifiers, the catalogue that finds them and the filters.
//
// Inheritance draws random numbers (from a fixed seed here), so the tests ask for what must hold for any draw: parents
// with two equal alleles leave one possible answer, and for the rest every answer must come up in enough children.
#include "cas_sg/engine.h"

#include "cas/AgeBits.h"
#include "cas/BodyPartIds.h"
#include "cas/ModifierText.h"
#include "cas/cTSBodyPartData.h"
#include "cas/cTSHairToneEntry.h"
#include "cas/cTSPartModifierEntry.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "cas/cTSSkinFilters.h"
#include "cas/cTSSkinToneEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cGZPropertySet.h"
#include "ts/cTSGeneticsManager.h"
#include "ts/cTSSimDNA.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <iterator>
#include <set>
#include <string>
#include <vector>

namespace golden::cas {

using namespace nTSCASCore;
using namespace nTSGenetics;

// A counted object of the engine's, let go at the end of the scope.
template <class T> class Held {
public:
    explicit Held(T *object) : mObject(object) { mObject->AddRef(); }
    ~Held() { mObject->Release(); }
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    T *operator->() const { return mObject; }
    T &operator*() const { return *mObject; }
    T *Get() const { return mObject; }

private:
    T *const mObject;
};

cGZPersistResourceKey Key(uint32_t number)
{
    return ParseKey((Word(number).substr(2) + "-1111-2222-3333-444455556666").c_str());
}
std::string KeyText(const cGZPersistResourceKey &key)
{
    GZServiceString text;
    SkinKeyToText(&key, &text);
    return text.c_str();
}
std::string KeyText(uint32_t number) { return KeyText(Key(number)); }
SkinKey CatalogKey(uint32_t number)
{
    SkinKey key;
    const cGZPersistResourceKey from = Key(number);
    static_assert(sizeof key == sizeof from);
    std::memcpy(&key, &from, sizeof key);
    return key;
}

std::string Text(const GenePair &pair) { return std::string(pair.First()->ToChar()) + " | " + pair.Second()->ToChar(); }

// A sim's DNA over a property set of its own.
class Genome {
public:
    Genome() : mStore(new cGZPropertySetString), mDNA(cTSSimDNA::Create())
    {
        mDNA->SetPropertyStore(static_cast<cIGZPropertySetString *>(mStore.Get()));
    }
    Genome &Set(uint32_t gene, const std::string &first, const std::string &second)
    {
        GenePair pair;
        pair.Set(cRZString(first.c_str()), cRZString(second.c_str()));
        pair.StoreIn(DNA(), gene);
        return *this;
    }
    Genome &Set(uint32_t gene, const std::string &both) { return Set(gene, both, both); }
    std::string Get(uint32_t gene) const { return Text(GenePair(DNA(), gene)); }
    bool Has(uint32_t gene) const { return mDNA->HasGene(gene) != 0; }
    cITSSimDNA *DNA() const { return mDNA.Get(); }
    cGZPropertySetString &Store() const { return *mStore; }

private:
    Held<cGZPropertySetString> mStore;
    Held<cTSSimDNA> mDNA;
};

// A coat marking list.
class Markings {
public:
    Markings() = default;
    Markings(std::initializer_list<std::array<const char *, 2>> namesAndValues, int32_t weight = 200)
    {
        for (const auto &[name, value] : namesAndValues) Add(name, value, weight);
    }
    ~Markings() { mList.Clear(); }
    Markings(const Markings &) = delete;
    Markings &operator=(const Markings &) = delete;

    void Add(const char *name, const char *value, int32_t weight)
    {
        NewMarking marking;
        marking.name.FromChar(name);
        marking.value.FromChar(value);
        marking.weight = weight;
        mList.InsertReallocate(mList.end, &marking);
    }
    DNAWeightedVector *Get() { return &mList; }
    std::string Text() const
    {
        std::string text;
        for (const DNAWeightedGene *marking = mList.begin; marking != mList.end; ++marking)
            text += std::string(text.empty() ? "" : ", ") + marking->name.ToChar() + "=" + marking->value.ToChar() +
                    "*" + std::to_string(marking->weight);
        return text;
    }

private:
    DNAWeightedVector mList{};
};

// The catalogue's entries for one test; every one is gone at the end.
class Shelf {
public:
    Shelf() { Empty(); }
    ~Shelf() { Catalog().ClearAll(); }

    // An emptied catalogue would look for the game's packages at the next question.
    static void Empty()
    {
        Catalog().ClearAll();
        Catalog().mLoaded = true;
    }
    static cTSSkinCatalog &Catalog() { return Engine::Get().GetFramework().Catalog(); }

    // An entry for everyone, filed under a key of its own; family and key are told apart by `number`.
    template <class Entry> static Entry *New(uint32_t number, uint32_t ages = 0x7f, uint32_t genders = 3)
    {
        auto *const entry = new Entry;
        entry->SetKey(Key(0xf000 + number));
        entry->SetFamily(Key(number));
        entry->SetAge(ages);
        entry->SetGender(genders);
        entry->SetSpecies(1);
        return entry;
    }
    cTSHairToneEntry *AddHairTone(uint32_t number, float genetic, uint32_t genders = 3)
    {
        auto *const entry = New<cTSHairToneEntry>(number, 0x7f, genders);
        entry->SetGenetic(genetic);
        Catalog().InsertType3(entry);
        return entry;
    }
    cTSSkinToneEntry *AddSkinTone(uint32_t number, float genetic)
    {
        auto *const entry = New<cTSSkinToneEntry>(number);
        entry->SetGenetic(genetic);
        Catalog().InsertType2(entry);
        return entry;
    }
    cTSTextureOverlayEntry *AddOverlay(uint32_t number, float genetic, uint32_t subtype)
    {
        auto *const entry = New<cTSTextureOverlayEntry>(number);
        entry->SetGenetic(genetic);
        entry->SetSubtype(subtype);
        Catalog().InsertType4(entry);
        return entry;
    }
    cTSSkinEntry *AddOutfit(uint32_t number, uint32_t ages, uint32_t genders, uint32_t parts, uint16_t category)
    {
        auto *const entry = New<cTSSkinEntry>(number, ages, genders);
        entry->SetParts(parts);
        entry->SetCategory(category);
        Catalog().InsertType1(entry);
        return entry;
    }
};

// ---- DNA ----

void DnaStoresPairs(Test &t)
{
    Genome genome;
    t.Equal("a gene that is not there", genome.Has(kHairToneGene), false);
    t.Equal("its alleles", genome.Get(kHairToneGene), " | ");
    genome.Set(kHairToneGene, "black", "red").Set(kEyeColorGene, "green");
    t.Equal("hair", genome.Get(kHairToneGene), "black | red");
    t.Equal("eyes", genome.Get(kEyeColorGene), "green | green");
    genome.Set(kHairToneGene, "blond", "red");
    t.Equal("hair, changed", genome.Get(kHairToneGene), "blond | red");
    t.Equal("the skin tone is still missing", genome.Has(kSkinToneGene), false);

    // The decimal gene numbers are the property names, the second allele's with bit 28.
    t.Equal("properties", genome.Store().GetCount(), 4u);
    for (const char *name : {"1", "268435457", "3", "268435459"}) {
        const GZServiceString key(name);
        t.True(std::string("property ") + name, genome.Store().HasProperty(&key));
    }
}

void DnaCopies(Test &t)
{
    Genome from, to;
    from.Set(1, "a", "b").Set(4, "left behind").Set(15, "2").Set(0x1400, "x", "y").Set(0x1401, "z");
    to.Set(2, "kept");
    to.DNA()->CopyFrom(from.DNA());
    t.Equal("gene 1", to.Get(1), "a | b");
    t.Equal("gene 4 is no part of a copy", to.Has(4), false);
    t.Equal("gene 15", to.Get(15), "2 | 2");
    t.Equal("its first string", to.Get(0x1400), "x | y");
    t.Equal("its second string", to.Get(0x1401), "z | z");
    t.Equal("a gene the source lacks stays", to.Get(2), "kept | kept");
}

void DnaLists(Test &t)
{
    Genome genome;
    Markings none;
    t.Equal("no markings", genome.DNA()->GetWeightedGenes(none.Get(), 0), 0);

    Markings markings;
    markings.Add("spots", "white", 128);
    markings.Add("socks", "black", 300);
    markings.Add("mask", "tan", -5);
    t.Equal("markings stored", genome.DNA()->SetWeightedGenes(markings.Get(), 1), 1);
    t.Equal("how many", genome.Get(kMarkingCountGene), "3 | 3");
    for (const uint8_t second : {uint8_t{0}, uint8_t{1}}) {
        Markings read;
        t.Equal("markings read", genome.DNA()->GetWeightedGenes(read.Get(), second), 1);
        // Weights stay between 0 and 255.
        t.Equal("allele " + std::to_string(second), read.Text(), "spots=white*128, socks=black*255, mask=tan*0");
    }

    DNAStringVector strings, read, more;
    strings.push_back(cRZString("long fur"));
    strings.push_back(cRZString("curled tail"));
    genome.DNA()->SetStringGenes(&strings, 1);
    genome.DNA()->GetStringGenes(&read);
    if (t.Equal("strings", read.size(), 2u)) {
        t.Equal("string 0", std::string(read[0].ToChar()), "long fur");
        t.Equal("string 1", std::string(read[1].ToChar()), "curled tail");
    }
    t.Equal("their count's gene", genome.Get(kFirstStringCountGene), "2 | 2");
    genome.DNA()->GetAdditionalStringGenes(&more);
    t.Equal("the other list is another", more.size(), 0u);
}

// ---- inheritance ----

// The child's alleles for one gene.
std::string Inherit(cTSGeneticsManager &genetics, uint32_t gene, const Genome &a, const Genome &b, const Genome &child)
{
    GenePair out;
    return genetics.InheritGene(gene, a.DNA(), b.DNA(), &out, child.DNA()) ? Text(out) : "none";
}

void HairAndEyes(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    Shelf shelf;
    shelf.AddHairTone(1, 1.0f); // the lower the value, the more dominant
    shelf.AddHairTone(2, 2.0f);
    shelf.AddOverlay(1, 5.0f, 3); // eye colours: here the first is the recessive one
    shelf.AddOverlay(2, 4.0f, 3);
    shelf.AddOverlay(3, 0.5f, 1); // no eye colour

    const std::string one = KeyText(1), two = KeyText(2), three = KeyText(3);
    Genome a, b, child;
    a.Set(kHairToneGene, one).Set(kEyeColorGene, one);
    b.Set(kHairToneGene, two).Set(kEyeColorGene, two);
    for (int i = 0; i < 8; ++i) {
        t.Equal("hair", Inherit(*genetics, kHairToneGene, a, b, child), one + " | " + two);
        t.Equal("hair, parents changed", Inherit(*genetics, kHairToneGene, b, a, child), one + " | " + two);
        t.Equal("eyes", Inherit(*genetics, kEyeColorGene, a, b, child), two + " | " + one);
        t.Equal("eyes, parents changed", Inherit(*genetics, kEyeColorGene, b, a, child), two + " | " + one);
    }

    // A tone the catalogue does not know dominates or not by chance.
    b.Set(kEyeColorGene, three);
    std::set<std::string> seen;
    for (int i = 0; i < 64; ++i) seen.insert(Inherit(*genetics, kEyeColorGene, a, b, child));
    t.True("an unknown eye colour can come first", seen.count(three + " | " + one) == 1);
    t.True("and second", seen.count(one + " | " + three) == 1);
    t.Equal("nothing else", seen.size(), 2u);
}

// Two parents with two alleles each: the four pairs of a Punnett square, a recessive tone shows only when it meets
// itself.
void Punnett(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    Shelf shelf;
    shelf.AddHairTone(1, 1.0f);
    shelf.AddHairTone(2, 2.0f);
    const std::string dominant = KeyText(1), recessive = KeyText(2);
    Genome a, b, child;
    a.Set(kHairToneGene, dominant, recessive);
    b.Set(kHairToneGene, dominant, recessive);
    int both = 0, mixed = 0, neither = 0, other = 0;
    constexpr int kChildren = 4000;
    for (int i = 0; i < kChildren; ++i) {
        const std::string pair = Inherit(*genetics, kHairToneGene, a, b, child);
        if (pair == dominant + " | " + dominant) ++both;
        else if (pair == dominant + " | " + recessive) ++mixed;
        else if (pair == recessive + " | " + recessive) ++neither;
        else ++other;
    }
    t.Equal("a recessive allele never comes before a dominant one", other, 0);
    // A quarter, a half, a quarter, within five standard deviations.
    t.True("a quarter dominant only", both > 860 && both < 1140);
    t.True("half mixed", mixed > 1840 && mixed < 2160);
    t.True("a quarter recessive only", neither > 860 && neither < 1140);
}

void SkinTones(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    Shelf shelf;
    for (uint32_t i = 1; i <= 5; ++i) shelf.AddSkinTone(i, float(i));
    shelf.AddSkinTone(9, 0.0f); // a tone that does not mix
    Genome a, b, child;
    a.Set(kSkinToneGene, KeyText(2));
    b.Set(kSkinToneGene, KeyText(4));
    std::set<std::string> tones;
    for (int i = 0; i < 200; ++i) {
        const std::string range = Inherit(*genetics, kSkinToneRangeGene, a, b, child);
        if (range != KeyText(2) + " | " + KeyText(4)) t.Fail("the child's range is " + range);
        tones.insert(child.Get(kSkinToneGene));
    }
    const auto twice = [](uint32_t tone) { return KeyText(tone) + " | " + KeyText(tone); };
    t.Equal("tones seen: the parents' and the one between", tones.size(), 3u);
    for (const uint32_t tone : {2, 3, 4}) t.Equal("tone " + std::to_string(tone), tones.count(twice(tone)), 1u);

    // One pure parent of a tone that does not mix: its allele is the first.
    b.Set(kSkinToneGene, KeyText(9));
    const std::string unmixed = KeyText(9) + " | " + KeyText(2);
    t.Equal("with a tone that does not mix", Inherit(*genetics, kSkinToneRangeGene, a, b, child), unmixed);
    t.Equal("the child's tone gene is the pair", child.Get(kSkinToneGene), unmixed);
    t.Equal("the other parent's", Inherit(*genetics, kSkinToneRangeGene, b, a, child), unmixed);

    // A parent without a tone of its own has its range instead.
    Genome old;
    old.Set(kSkinToneRangeGene, KeyText(1));
    Genome same;
    same.Set(kSkinToneGene, KeyText(1));
    t.Equal("the range stands in", Inherit(*genetics, kSkinToneRangeGene, old, same, child), twice(1));
    t.Equal("one tone between the two", child.Get(kSkinToneGene), twice(1));
}

void OtherGenes(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    Genome a, b, child;
    for (const uint32_t gene : {4u, 5u, 6u, 7u, 11u, 0x401u, 0x1000u}) {
        a.Set(gene, "a");
        b.Set(gene, "b");
    }
    for (const uint32_t gene : {4u, 5u, 6u, 11u, 0x1000u})
        t.Equal("gene " + std::to_string(gene) + " is not inherited by itself", Inherit(*genetics, gene, a, b, child),
                "none");
    std::set<std::string> seen;
    for (int i = 0; i < 64; ++i) seen.insert(Inherit(*genetics, 7, a, b, child));
    t.True("gene 7: one allele of each parent, in either order",
           seen == std::set<std::string>{"a | b", "b | a"});
    t.Equal("no child", genetics->InheritGene(7, a.DNA(), b.DNA(), nullptr, nullptr), false);

    // ORIGINAL-BUG: a marking gene only A has is doubled, one only B has leaves an empty allele.
    Genome empty;
    t.Equal("a marking gene of A's alone", Inherit(*genetics, 0x401, a, empty, child), "a | a");
    seen.clear();
    for (int i = 0; i < 64; ++i) seen.insert(Inherit(*genetics, 0x401, empty, b, child));
    t.True("a marking gene of B's alone", seen == std::set<std::string>{" | b", "b | "});

    GenePair onlySecond;
    onlySecond.Set(cRZString(""), cRZString("there"));
    t.Equal("the allele that is there is picked", std::string(genetics->PickAllele(&onlySecond)->ToChar()), "there");
}

void Pets(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    // Both parents have the same markings, so whichever is drawn from, the child has them, in the parents' order.
    Markings markings({{"spots", "white"}, {"socks", "black"}, {"mask", "tan"}});
    Genome a, b, child;
    DNAStringVector shapes, tails;
    shapes.push_back(cRZString("pointed ears"));
    tails.push_back(cRZString("long tail"));
    tails.push_back(cRZString("brush"));
    for (Genome *parent : {&a, &b}) {
        parent->Set(8, "coat").Set(kFacialFeaturesGene, "nose,");
        parent->DNA()->SetWeightedGenes(markings.Get(), 1);
        parent->DNA()->SetStringGenes(&shapes, 1);
        parent->DNA()->SetAdditionalStringGenes(&tails, 1);
    }
    t.Equal("bred", genetics->InheritGenes(kCat, a.DNA(), b.DNA(), 1, 2, child.DNA(), nullptr, 1), true);
    t.Equal("a plain gene", child.Get(8), "coat | coat");
    t.Equal("a gene neither has", child.Has(9), false);
    t.Equal("the face is a human's gene", child.Has(kFacialFeaturesGene), false);
    t.Equal("markings", child.Get(kMarkingCountGene), "3 | 3");
    for (const uint8_t second : {uint8_t{0}, uint8_t{1}}) {
        Markings read;
        child.DNA()->GetWeightedGenes(read.Get(), second);
        t.Equal("markings of allele " + std::to_string(second), read.Text(),
                "spots=white*200, socks=black*200, mask=tan*200");
    }
    DNAStringVector read;
    child.DNA()->GetAdditionalStringGenes(&read);
    if (t.Equal("strings", read.size(), 2u)) t.Equal("the last string", std::string(read[1].ToChar()), "brush");

    // For each value one parent's markings: never both, never none.
    Markings white({{"spots", "white"}}), whiteToo({{"stripes", "white"}, {"tip", "grey"}});
    std::set<std::string> seen;
    for (int i = 0; i < 100; ++i) {
        Markings mixed;
        genetics->MixMarkings(kCat, white.Get(), whiteToo.Get(), mixed.Get());
        seen.insert(mixed.Text());
    }
    t.True("spots, the tip or not; stripes, the tip or not",
           seen == std::set<std::string>{"spots=white*200", "spots=white*200, tip=grey*200", "stripes=white*200",
                                         "stripes=white*200, tip=grey*200"});
}

void ShownHair(Test &t)
{
    const Held genetics(cTSGeneticsManager::Create());
    Shelf shelf;
    constexpr uint8_t kFirstGender = 0, kSecondGender = 1; // the catalogue's gender bits 1 and 2
    cTSHairToneEntry *const first = shelf.AddHairTone(1, 1.0f, 1);
    first->SetProxy(Key(3));
    shelf.AddHairTone(2, 2.0f, 3);
    const auto shown = [&](uint8_t gender, uint32_t alleleOne, uint32_t alleleTwo) {
        Genome sim;
        sim.Set(kHairToneGene, KeyText(alleleOne), KeyText(alleleTwo));
        cIGZString *text = nullptr;
        if (!genetics->GetExpressedHairTone(gender, sim.DNA(), &text)) return std::string("none");
        const std::string answer = text->ToChar();
        text->Release();
        return answer;
    };
    t.Equal("the first allele", shown(kFirstGender, 1, 2), KeyText(1));
    t.Equal("the first allele, the other way", shown(kFirstGender, 2, 1), KeyText(2));
    t.Equal("a tone this gender has no hair in: the second allele", shown(kSecondGender, 1, 2), KeyText(2));
    t.Equal("no other either: the tone's stand-in", shown(kSecondGender, 1, 1), KeyText(3));
    t.Equal("no DNA", genetics->GetExpressedHairTone(0, nullptr, nullptr), false);
}

// ---- personality ----

void StarSigns(Test &t)
{
    struct Sign {
        const char *name;
        std::array<uint16_t, 5> points; // outgoing, nice, playful, neat, active: 25 in all
        uint16_t aspiration;
        uint32_t petTraits;
    };
    static constexpr Sign kSigns[] = {
        {"Aries", {8, 3, 3, 5, 6}, 0x10, 0x061},       {"Taurus", {5, 4, 8, 5, 3}, 0x01, 0x21a},
        {"Gemini", {7, 3, 3, 4, 8}, 0x04, 0x144},      {"Cancer", {3, 6, 4, 6, 6}, 0x02, 0x090},
        {"Leo", {10, 3, 4, 4, 4}, 0x10, 0x168},        {"Virgo", {2, 5, 3, 9, 6}, 0x20, 0x211},
        {"Libra", {8, 7, 6, 2, 2}, 0x01, 0x12a},       {"Scorpio", {5, 3, 3, 6, 8}, 0x04, 0x055},
        {"Sagittarius", {3, 4, 7, 2, 9}, 0x20, 0x186}, {"Capricorn", {4, 5, 8, 7, 1}, 0x04, 0x209},
        {"Aquarius", {4, 6, 7, 4, 4}, 0x02, 0x0a2},    {"Pisces", {3, 7, 3, 5, 7}, 0x20, 0x284},
    };
    static constexpr std::array<int, 5> kPersonData = {6, 2, 5, 7, 3}; // where the points are, in hundredths
    int16_t number = 0;
    for (const Sign &sign : kSigns) {
        const std::string name = sign.name;
        ++number;
        std::array<uint16_t, 0x80> person{};
        zodiac::StoreTraits(person.data(), static_cast<uint16_t>(number));
        for (size_t i = 0; i < sign.points.size(); ++i)
            t.Equal(name + ": trait " + std::to_string(i), person[kPersonData[i]], sign.points[i] * 100);
        t.Equal(name + ": aspiration", zodiac::AspirationOf(number), sign.aspiration);
        t.Equal(name + ": pet traits", Word(zodiac::PetTraitsOf(number)), Word(sign.petTraits));
        t.Equal(name + ": the sign of its own traits", zodiac::NearestTo(person.data()), number);
        // A point moved between two traits does not change the sign.
        person[kPersonData[0]] -= 100;
        person[kPersonData[1]] += 100;
        t.Equal(name + ": the sign of nearly its traits", zodiac::NearestTo(person.data()), number);
    }
    t.Equal("no sign counts as the first for the aspiration", zodiac::AspirationOf(0), 0x10);
    t.Equal("a sign past the last as the last", zodiac::AspirationOf(13), 0x20);
    t.Equal("but has no pet traits", zodiac::PetTraitsOf(13), 0u);
    std::array<uint16_t, 0x80> person;
    person.fill(7);
    zodiac::StoreTraits(person.data(), 13);
    t.Equal("nothing is stored for it", person[6], 7);
    zodiac::StoreTraits(person.data(), 0);
    t.Equal("no sign clears the traits", person[6], 0);
    t.Equal("and nothing else", person[4], 7);
}

// ---- codes ----

void Codes(Test &t)
{
    const std::array<uint32_t, 5> indexBits = {1, 2, 4, 8, 1};
    for (uint32_t i = 0; i < indexBits.size(); ++i)
        t.Equal("bit of age index " + std::to_string(i), AgeIndexBit(i), indexBits[i]);
    const std::array<std::array<uint32_t, 2>, 8> ages = {
        {{0x20, 5}, {1, 0}, {2, 1}, {4, 2}, {0x40, 7}, {8, 3}, {0x10, 4}, {0, 3}}};
    for (const auto &[flags, code] : ages) t.Equal("code of age flags " + Word(flags), AgeFlagsToCode(flags), code);
    t.Equal("gender 1", GenderFlagsToCode(1), 1u);
    t.Equal("gender 2", GenderFlagsToCode(2), 0u);
    const std::array<std::array<uint32_t, 2>, 5> species = {{{1, 0}, {2, 1}, {4, 2}, {8, 3}, {0x10, 0}}};
    for (const auto &[flags, code] : species)
        t.Equal("code of species flags " + Word(flags), SpeciesFlagsToCode(flags), code);

    t.Equal("a human has one body part", BodyPartOf(1, kPartBody), kBodyPartFace);
    t.Equal("a cat's body", BodyPartOf(8, kPartBody), kBodyPartPetBody);
    t.Equal("a cat's face", BodyPartOf(8, kPartFace), kBodyPartPetFace);
    t.Equal("a cat's ears", BodyPartOf(8, kPartEarsUp), kBodyPartPetEars);
    t.Equal("a cat's tail", BodyPartOf(8, kPartTailLong), kBodyPartPetTail);
    static constexpr struct {
        uint32_t part, word;
        const char *name;
    } kParts[] = {{0, 9, "face"}, {1, 3, "body"}, {2, 9, "face"}, {3, 15, "ears"}, {4, 14, "tail"}, {5, 0, ""}};
    for (const auto &part : kParts) {
        t.Equal("skin word of part " + std::to_string(part.part), SkinWordOf(part.part), part.word);
        t.Equal("skin name of part " + std::to_string(part.part), std::string(SkinNameOf(part.part)), part.name);
    }

    const cGZPersistResourceKey key = ParseKey("{12345678-9abc-def0-1122-334455667788}");
    t.Equal("a key's text", KeyText(key), "12345678-9abc-def0-1122-334455667788");
    t.True("the same key", SameKey(key, ParseKey("123456789abcdef01122334455667788")));
    t.Equal("another", SameKey(key, ParseKey("12345678-9abc-def0-1122-334455667789")), false);
    t.True("the dogs share a base coat", SameKey(BaseCoatKey(kLargeDog), BaseCoatKey(kSmallDog)));
    t.Equal("the cats have their own", SameKey(BaseCoatKey(kLargeDog), BaseCoatKey(kCat)), false);
    t.True("a human has none", SameKey(BaseCoatKey(kHuman), {}));
}

// ---- entries ----

void OutfitEntry(Test &t)
{
    const Held entry(new cTSSkinEntry);
    entry->SetName("golden outfit");
    entry->SetAge(0x48);
    entry->SetGender(2);
    entry->SetSpecies(1);
    entry->SetParts(kPartTop | kPartBottom);
    entry->SetFlags(0x8);
    entry->SetPriority(-3);
    entry->SetGenetic(0.375f);
    entry->SetFamily(Key(21));
    entry->SetCreator(Key(22));
    entry->SetProduct(4); // which only the game's own entries have: one with a creator is of no product
    entry->SetSkinTone(Key(23));
    entry->SetHairTone(Key(24));
    entry->SetCategory(0x21);
    entry->SetShoe(3);
    entry->SetFitness(2);
    entry->SetResourceKey(Key(25));
    entry->SetShapeKey(Key(26));
    auto *const material = new cTSSkinMaterialOverride;
    material->SetShape(1);
    material->SetSubset("top");
    material->SetResourceKey(Key(25)); // the resource's again: filed once
    entry->AddMaterialOverride(material);

    const Held properties(new cGZPropertySetString);
    ResourceKeyVector keys;
    entry->WriteToPropertySet(properties.Get(), &keys);
    t.Equal("resource keys filed", keys.size(), 2u);
    const auto number = [&](const char *name) {
        const GZServiceString key(name);
        gz::AnyUint32 value(0xdead);
        properties->GetPropertyValue(&key, &value);
        return value.mValue;
    };
    t.Equal("property version", number("version"), 6u);
    t.Equal("property age", number("age"), 0x48u);
    t.Equal("property parts", number("parts"), uint32_t(kPartTop | kPartBottom));
    t.Equal("property outfit, the same", number("outfit"), uint32_t(kPartTop | kPartBottom));
    t.Equal("property override0resourcekeyidx", number("override0resourcekeyidx"), number("resourcekeyidx"));

    const Held read(new cTSSkinEntry), copy(new cTSSkinEntry);
    read->ReadFromPropertySet(properties.Get(), &keys, nullptr);
    copy->CopyFrom(entry.Get());
    const auto compare = [&](const std::string &what, cTSSkinEntry &other) {
        t.Equal(what + ": name", std::string(other.GetName()), "golden outfit");
        t.Equal(what + ": age", other.GetAge(), 0x48u);
        t.Equal(what + ": gender", other.GetGender(), 2u);
        t.Equal(what + ": species", other.GetSpecies(), 1u);
        t.Equal(what + ": parts", other.GetParts(), 0x14u);
        t.Equal(what + ": flags", other.GetFlags(), 8u);
        t.Equal(what + ": product", other.GetProduct(), 0);
        t.Equal(what + ": priority", other.GetPriority(), -3);
        t.Equal(what + ": genetic value", other.GetGenetic(), 0.375f);
        t.Equal(what + ": family", KeyWords(*other.GetFamily()), KeyWords(Key(21)));
        t.Equal(what + ": creator", KeyWords(*other.GetCreator()), KeyWords(Key(22)));
        t.Equal(what + ": skin tone", KeyWords(*other.GetSkinTone()), KeyWords(Key(23)));
        t.Equal(what + ": hair tone", KeyWords(*other.GetHairTone()), KeyWords(Key(24)));
        t.Equal(what + ": category", other.GetCategory(), 0x21);
        t.Equal(what + ": shoe", other.GetShoe(), 3u);
        t.Equal(what + ": fitness", other.GetFitness(), 2u);
        t.Equal(what + ": resource", KeyWords(other.GetResourceKey()), KeyWords(Key(25)));
        t.Equal(what + ": shape", KeyWords(other.GetShapeKey()), KeyWords(Key(26)));
        MaterialOverrideList overrides;
        other.GetMaterialOverrides(overrides);
        if (!t.Equal(what + ": material overrides", std::distance(overrides.begin(), overrides.end()), 1)) return;
        cITSSkinMaterialOverride *const override = *overrides.begin();
        t.Equal(what + ": override shape", override->GetShape(), 1u);
        t.Equal(what + ": override subset", std::string(override->GetSubset()), "top");
        t.Equal(what + ": override material", KeyWords(override->GetResourceKey()), KeyWords(Key(25)));
    };
    compare("read", *read);
    compare("copied", *copy);
}

void ModifierEntry(Test &t)
{
    const Held entry(new cTSPartModifierEntry), read(new cTSPartModifierEntry);
    t.Equal("the valid range at first", entry->GetValidRange(), 3);
    entry->SetName("jaw width");
    entry->SetProduct(4);
    entry->SetShapeKey(Key(31));
    entry->SetSkelKey(Key(32));
    entry->SetGroupIndex(7);
    entry->SetCompareAge(8);
    entry->SetCompareGender(2);
    entry->SetValidRange(1);
    entry->SetImageId(0, 0x1001);
    entry->SetImageId(1, 0x1002);
    entry->SetPositiveScale(1.5f);
    entry->SetNegativeScale(-0.5f);
    entry->SetPositiveLimit(0.75f);
    entry->SetNegativeLimit(-0.25f);
    const Held properties(new cGZPropertySetString);
    ResourceKeyVector keys;
    entry->WriteToPropertySet(properties.Get(), &keys);
    read->ReadFromPropertySet(properties.Get(), &keys, nullptr);
    t.Equal("name", std::string(read->GetName()), "jaw width");
    t.Equal("shape", KeyWords(*read->GetShapeKey()), KeyWords(Key(31)));
    t.Equal("skeleton", KeyWords(*read->GetSkelKey()), KeyWords(Key(32)));
    t.Equal("product", read->GetProduct(), 4);
    t.Equal("group", read->GetGroupIndex(), 7u);
    t.Equal("age to compare with", read->GetCompareAge(), 8);
    t.Equal("gender to compare with", read->GetCompareGender(), 2);
    t.Equal("valid range", read->GetValidRange(), 1);
    if (t.Equal("images", read->GetImageIdCount(), 2u)) t.Equal("image 1", read->GetImageId(1), 0x1002u);
    t.Equal("scale up", read->GetPositiveScale(), 1.5f);
    t.Equal("scale down", read->GetNegativeScale(), -0.5f);
    t.Equal("limit up", read->GetPositiveLimit(), 0.75f);
    t.Equal("limit down", read->GetNegativeLimit(), -0.25f);
}

void ModifierWeights(Test &t)
{
    const cRZString name("jaw");
    const int32_t kind = 4;
    const float weight = -0.625f;
    cRZString text;
    FormatModifierText(&name, &kind, &weight, &text);
    t.Equal("a modifier's text", std::string(text.ToChar()), "jaw:4:-0.625000");
    const auto parse = [&](const char *from, bool good, const char *wantedName, int32_t wantedKind,
                           float wantedWeight) {
        const cRZString source(from);
        cRZString readName;
        int32_t readKind = -1;
        float readWeight = -1;
        t.Equal(std::string(from) + ": good", ParseModifierText(&source, &readName, &readKind, &readWeight), good);
        t.Equal(std::string(from) + ": name", std::string(readName.ToChar()), wantedName);
        t.Equal(std::string(from) + ": kind", readKind, wantedKind);
        t.Equal(std::string(from) + ": weight", readWeight, wantedWeight);
    };
    parse(text.ToChar(), true, "jaw", 4, -0.625f);
    parse("brow;2;0.5", true, "brow", 2, 0.5f);
    parse("nose:3", false, "nose", -1, -1.0f); // the numbers are left alone
}

void BodyPartPoints(Test &t)
{
    const Held data(cTSBodyPartData::Create()), copy(cTSBodyPartData::Create());
    const uint32_t id = data->MakeId(7, 0x12, 3, kBodyPartPetTail, true);
    t.Equal("a young adult's id is an adult's", Word(id), Word(0x04031203));
    t.Equal("unless asked for", Word(data->MakeId(7, 0x12, 3, kBodyPartPetTail, false)), Word(0x04031207));
    uint32_t kind = 0, key = 0, level = 0, part = 0;
    data->SplitId(0x04031207, &kind, &key, &level, &part);
    t.Equal("kind", kind, 7u);
    t.Equal("key", key, 0x12u);
    t.Equal("level", level, 3u);
    t.Equal("part", part, 4u);

    PartPointVector points(2);
    points[0] = {{1.0f, 2.0f, 3.0f}};
    points[1] = {{-0.5f, 0.25f, 8.0f}};
    data->SetPoints(9, &points);
    data->SetPoints(id, &points);
    points.resize(1);
    data->SetPoints(9, &points); // again: now the last one
    copy->CopyFrom(data.Get());
    if (t.Equal("ids", copy->GetIds()->size(), 2u)) {
        t.Equal("the first id", Word((*copy->GetIds())[0]), Word(id));
        t.Equal("the last id", (*copy->GetIds())[1], 9u);
    }
    const PartPointVector *const found = copy->GetPoints(id);
    if (t.True("points found", found != nullptr) && t.Equal("points", found->size(), 2u)) {
        t.Equal("a coordinate", (*found)[1].mXyz[0], -0.5f);
        t.Equal("another", (*found)[0].mXyz[2], 3.0f);
    }
    t.Equal("points set again", copy->GetPoints(9) ? copy->GetPoints(9)->size() : 0, 1u);
    copy->RemovePoints(id);
    t.True("points removed", copy->GetPoints(id) == nullptr);
    t.True("only from the copy", data->GetPoints(id) != nullptr);
}

// ---- the catalogue and the filters ----

std::string Names(const SkinPtrVector &found)
{
    std::set<std::string> names;
    for (void *const face : found) names.insert(static_cast<cITSSkinEntry *>(face)->GetSkinEntryBase()->GetName());
    std::string text;
    for (const std::string &name : names) text += (text.empty() ? "" : " ") + name;
    return text;
}

void Catalogue(Test &t)
{
    Shelf shelf;
    cTSSkinCatalog &catalog = Shelf::Catalog();
    t.Equal("empty", catalog.TotalCount(), 0u);
    constexpr uint32_t kChild = 2, kAdult = 8;
    cTSSkinEntry *const shirt = shelf.AddOutfit(1, kAdult, 3, kPartTop, 1);
    cTSSkinEntry *const dress = shelf.AddOutfit(2, kAdult, 1, kPartBody, 2);
    cTSSkinEntry *const shorts = shelf.AddOutfit(3, kChild, 3, kPartBottom, 1);
    cTSSkinEntry *const hair = shelf.AddOutfit(4, kAdult | kChild, 3, kPartHair, 0);
    shirt->SetName("shirt");
    dress->SetName("dress");
    shorts->SetName("shorts");
    hair->SetName("hair");
    hair->SetHairTone(Key(50));
    shelf.AddHairTone(50, 1.0f);
    t.Equal("outfits", catalog.CountOfType(1), 4u);
    t.Equal("hair tones", catalog.CountOfType(3), 1u);
    t.Equal("no such type", catalog.CountOfType(11), 0u);
    t.Equal("all", catalog.TotalCount(), 5u);
    const SkinKey tone = CatalogKey(50), other = CatalogKey(51);
    t.Equal("a family that is there", catalog.HasType3(&tone), true);
    t.Equal("one that is not", catalog.HasType3(&other), false);

    const auto find = [&](uint8_t ages, uint8_t genders, uint32_t parts, uint16_t category,
                          const SkinKey *hairTone = nullptr) {
        SkinPtrVector found;
        catalog.FindType1(&found, ages, genders, nullptr, hairTone, 1, parts, category, nullptr);
        return Names(found);
    };
    t.Equal("adults, either gender", find(kAdult, 3, 0, 0), "dress hair shirt");
    t.Equal("adults of the second gender", find(kAdult, 2, 0, 0), "hair shirt");
    t.Equal("children", find(kChild, 3, 0, 0), "hair shorts");
    t.Equal("tops and bodies", find(0xff, 3, kPartTop | kPartBody, 0), "dress shirt");
    t.Equal("a category: what has none fits all", find(0xff, 3, 0, 1), "hair shirt shorts");

    // The same key again takes the old one's place.
    cTSSkinEntry *const coat = shelf.AddOutfit(1, kAdult, 3, kPartTop, 1);
    coat->SetName("coat");
    t.Equal("still as many", catalog.CountOfType(1), 4u);
    t.Equal("the new one is found", find(kAdult, 3, kPartTop, 0), "coat");

    cTSSkinFilter *const filter = new cTSSkinFilter(kPartTop | kPartBottom);
    const Held held(filter);
    filter->SetAges(kAdult | kChild);
    SkinPtrVector found;
    catalog.FindType1Matching(&found, static_cast<cITSSkinFilter *>(filter), false, -1);
    t.Equal("by a filter", Names(found), "coat shorts");
    catalog.FindType1Matching(&found, static_cast<cITSSkinFilter *>(filter), false, 1);
    t.Equal("at most one", found.size(), 1u);
    Shelf::Empty();
    t.Equal("cleared", catalog.TotalCount(), 0u);
}

void Filters(Test &t)
{
    const Held outfit(Shelf::New<cTSSkinEntry>(1, 0x8, 1));
    outfit->SetName("Red Dress");
    outfit->SetParts(kPartBody);
    outfit->SetFlags(0x6);
    outfit->SetCategory(0x4);
    outfit->SetSkinTone(Key(60));
    const Held filter(new cTSSkinFilter(kPartBody));
    const auto accepts = [&] {
        return filter->Accept(reinterpret_cast<cISkinPartFull *>(static_cast<cITSSkinEntry *>(outfit.Get())));
    };
    t.Equal("the part", accepts(), true);
    filter->SetAges(0x2);
    t.Equal("another age", accepts(), false);
    filter->SetAges(0xa);
    t.Equal("one of two ages", accepts(), true);
    filter->SetRequiredFlags(0x6);
    t.Equal("both flags", accepts(), true);
    filter->SetRequiredFlags(0x7);
    t.Equal("one flag missing", accepts(), false);
    filter->SetRequiredFlags(0);
    filter->SetExcludedFlags(0x2);
    t.Equal("a flag it must not have", accepts(), false);
    filter->SetExcludedFlags(0x1);
    t.Equal("a flag it does not have", accepts(), true);
    filter->SetName("RED dress");
    t.Equal("the name in another case", accepts(), true);
    filter->SetName("blue dress");
    t.Equal("another name", accepts(), false);
    filter->SetName("");
    filter->SetCategory(0x3);
    t.Equal("another category", accepts(), false);
    filter->SetCategory(0x5);
    t.Equal("one of two categories", accepts(), true);
    filter->SetSkinTone(Key(61));
    t.Equal("another skin tone", accepts(), false);
    filter->SetSkinTone(Key(60));
    filter->SetFamily(Key(1));
    t.Equal("its tone and family", accepts(), true);
    filter->SetFamily(Key(2));
    t.Equal("another family", accepts(), false);
    filter->Reset();
    t.Equal("nothing asked for", accepts(), true);

    const Held overlay(Shelf::New<cTSTextureOverlayEntry>(2));
    overlay->SetSkinType(cTSTextureOverlayEntry::kSkinTypeTextureOverlay);
    overlay->SetHairTone(Key(70));
    const Held tones(new cTSOverlayFilter);
    t.Equal("an overlay, any tone", tones->Accept(overlay.Get()), true);
    tones->SetHairTone(Key(71));
    t.Equal("another hair tone", tones->Accept(overlay.Get()), false);
    tones->SetHairTone(Key(70));
    t.Equal("its hair tone", tones->Accept(overlay.Get()), true);
}

} // namespace golden::cas

namespace golden {

Area CasTests()
{
    return {"Create-a-Sim data",
            {
                {"DNA keeps two alleles a gene", cas::DnaStoresPairs},
                {"DNA copies everything but gene 4", cas::DnaCopies},
                {"DNA keeps markings and string lists", cas::DnaLists},
                {"the dominant hair tone and eye colour come first", cas::HairAndEyes},
                {"two mixed parents have children by Punnett's square", cas::Punnett},
                {"a child's skin tone lies between its parents'", cas::SkinTones},
                {"genes without a rule of their own", cas::OtherGenes},
                {"a kitten has its parents' markings and shapes", cas::Pets},
                {"the hair tone a sim shows", cas::ShownHair},
                {"star signs, their traits and aspirations", cas::StarSigns},
                {"codes, body parts and key texts", cas::Codes},
                {"an outfit entry survives its properties and a copy", cas::OutfitEntry},
                {"a face modifier entry survives its properties", cas::ModifierEntry},
                {"a modifier's weight as text", cas::ModifierWeights},
                {"body part points", cas::BodyPartPoints},
                {"the catalogue finds entries by what they fit", cas::Catalogue},
                {"filters accept and refuse entries", cas::Filters},
            }};
}

} // namespace golden
