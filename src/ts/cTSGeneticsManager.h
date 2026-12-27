#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZUnknown.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h"

#include <cstddef>
#include <cstdint>

class cITSNeighbor;

// nTSGenetics::cTSGeneticsManager: hands out the DNA of the neighbourhood's sims and pets, makes it up for those that have
// none, and breeds a child's DNA and personality from two parents. RTTI: one face, nTSGenetics::cITSGeneticsManager (+0,
// vtable 0xdce43c, 12 slots, interface id 0xac4761be). 0x20 bytes. RVAs 1.18.0.187.
//
// Where the data lives: the DNA proper is a property set per neighbour id in the neighbourhood's genetic data table
// (ts/cTSNeighborGeneticDataTable.h); a cTSSimDNA is the view of one set that reads and writes genes. The personality
// (star sign, aspiration, traits) is in the neighbour's Person Data and, while the sim is on the lot, in the person's.
//
// Creation: only Create 0x4f8f50 (rz/COMDirectorData.cpp registers it for class 0xac4761c4), hooked to ours, so every manager
// carries our vtable; the globals (cITSGlobals slot 27) hold the one the game uses. The hooks on the old slot functions are
// adapters (cTSGeneticsManagerAdapters).

namespace nTSGenetics {

// A gene's two alleles as cITSSimDNA::GetGene hands them out: two counted strings, released second, then first (the
// original's shared destructor 0x2cbb50).
class GenePair {
public:
    GenePair() = default;
    GenePair(cITSSimDNA *dna, uint32_t gene) { dna->GetGene(&mAlleles, gene); }
    GenePair(const GenePair &) = delete;
    GenePair &operator=(const GenePair &) = delete;
    ~GenePair();

    cIGZString *First() const { return mAlleles.first; }
    cIGZString *Second() const { return mAlleles.second; }
    void SetFirst(cIGZString *text) { Assign(mAlleles.first, text); }
    void SetSecond(cIGZString *text) { Assign(mAlleles.second, text); }
    void Set(const cRZString &first, const cRZString &second); // two copies
    void SetBoth(const cGZPersistResourceKey &key);            // the key's text, twice
    void StoreIn(cITSSimDNA *dna, uint32_t gene) const { dna->SetGene(gene, &mAlleles); }

private:
    static void Assign(cIGZString *&held, cIGZString *text);

    DNAStringPair mAlleles{};
};
static_assert(sizeof(GenePair) == sizeof(DNAStringPair), "GenePair is what the original passes as a DNAStringPair");

// The genes the manager itself reads or writes (1..15 are inherited one by one, InheritGene).
enum Gene : uint32_t {
    kHairToneGene = 1,        // hair tone family keys
    kSkinToneRangeGene = 2,   // the two skin tones a sim's own tone lies between
    kEyeColorGene = 3,        // eye colour overlay family keys
    kFacialFeaturesGene = 5,  // first allele: "nose,jaw,": the regions of the face that are passed on more readily
    kSkinToneGene = 6,        // skin tone family keys
    kMarkingCountGene = 10,   // pets: how many coat markings each allele has
    kFirstStringCountGene = 11, // pets: how many strings GetStringGenes has
    kMarkingNameGenes = 0x400, // + the marking's index: its name, value and weight
    kMarkingValueGenes = 0x800,
    kMarkingWeightGenes = 0xc00,
    kStringGenes = 0x1000, // + index: the string lists of GetStringGenes / GetAdditionalStringGenes
};

// The species masks Breed takes (cITSNeighbor::GetSpeciesMask).
enum Species : int32_t { kHuman = 1, kLargeDog = 2, kSmallDog = 4, kCat = 8 };

// Neighbour ids are the low 16 bits of what the callers push. Results are AL only.
class cITSGeneticsManager : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xac4761be;

    // A DNA object over a new, empty property set that is not filed under any neighbour.
    virtual bool CreateDNA(cITSSimDNA **out) = 0; // slot 3 (ret 4)
    // The neighbour's DNA. One that has none gets it: colours from the outfit of the character file, facial features at random.
    virtual bool GetDNA(int16_t id, cITSSimDNA **out) = 0; // slot 4 (ret 8)
    virtual bool RemoveDNA(int16_t id) = 0;                // slot 5 (ret 4)
    virtual bool SetDNA(int16_t id, cITSSimDNA *dna) = 0;  // slot 6 (ret 8): files the DNA's property set under the id
    // A random star sign, and the traits and aspiration that go with it.
    virtual bool RandomizePersonality(int16_t id) = 0; // slot 7 (ret 4)
    virtual bool RandomizeFacialFeatures(int16_t id) = 0; // slot 8 (ret 4)
    // The hair tone an adult of this gender shows: the first allele, unless only the second is one they can wear.
    virtual bool GetExpressedHairTone(uint8_t gender, cITSSimDNA *dna, cIGZString **out) = 0; // slot 9 (ret 0xc)
    // The child's DNA and personality from the parents'. `archetypeName`: what the blended face is called in the CAS system
    // (null: a default name). `strongGenes` (the only caller passes 1): parent B's marked facial features win two times in
    // three, and the traits are drawn from a larger pool of points.
    virtual bool Breed(int32_t species, int16_t parentA, int16_t parentB, int16_t child, const char *archetypeName,
                       uint8_t strongGenes) = 0; // slot 10 (ret 0x18)
};

class cTSGeneticsManager : public cITSGeneticsManager {
public:
    static constexpr uint32_t kOriginalVTable = 0xdce43c; // the game's, for tests
    static constexpr uint32_t kClassId = 0xac4761c4;

    cTSGeneticsManager(); // inline in Create
    virtual ~cTSGeneticsManager() = default; // slot 11, the scalar deleting destructor 0x4f5e10 (ret 4)
    cTSGeneticsManager(const cTSGeneticsManager &) = delete;
    cTSGeneticsManager &operator=(const cTSGeneticsManager &) = delete;
    static cTSGeneticsManager *__cdecl Create(); // 0x4f8f50

    // cIGZUnknown
    bool QueryInterface(uint32_t id, void **out) override; // slot 0, 0x4fb670
    uint32_t AddRef() override;                            // slot 1, folded 0x148fb0
    uint32_t Release() override;                           // slot 2, 0x4fb6d0
    // cITSGeneticsManager
    bool CreateDNA(cITSSimDNA **out) override;                                               // slot 3, 0x4f6f40
    bool GetDNA(int16_t id, cITSSimDNA **out) override;                                      // slot 4, 0x4f9f60
    bool RemoveDNA(int16_t id) override;                                                     // slot 5, 0x4fb710
    bool SetDNA(int16_t id, cITSSimDNA *dna) override;                                       // slot 6, 0x4fd580
    bool RandomizePersonality(int16_t id) override;                                          // slot 7, 0x4fda10
    bool RandomizeFacialFeatures(int16_t id) override;                                       // slot 8, 0x4fd5c0
    bool GetExpressedHairTone(uint8_t gender, cITSSimDNA *dna, cIGZString **out) override;   // slot 9, 0x4f90a0
    bool Breed(int32_t species, int16_t parentA, int16_t parentB, int16_t child, const char *archetypeName,
               uint8_t strongGenes) override;                                                // slot 10, 0x4f8640

    // The steps of Breed (src/ts/cTSGeneticsInheritance.cpp); public for the hook table and the tests.

    // 0x4f7b80 (ret 0x20): genes 1..15, then for a human the face, for a pet the coat markings and the two string lists.
    bool InheritGenes(int32_t species, cITSSimDNA *dnaA, cITSSimDNA *dnaB, int16_t parentA, int16_t parentB,
                      cITSSimDNA *child, const char *archetypeName, uint8_t strongGenes);
    // 0x4fa6f0 (ret 0x14): the child's alleles for one gene, the dominant one first; false for a gene that is not inherited
    // this way. The skin tone gene also stores the child's kSkinToneGene.
    bool InheritGene(uint32_t gene, cITSSimDNA *dnaA, cITSSimDNA *dnaB, GenePair *out, cITSSimDNA *child);
    // 0x4f5ea0 (ret 0x10): `out` emptied, then for each marking value either parent's markings of that value, in about their
    // old order.
    void MixMarkings(int32_t species, const DNAWeightedVector *markingsA, const DNAWeightedVector *markingsB,
                     DNAWeightedVector *out);
    // 0x4f7030 (ret 0x1c): the child's face blended by the CAS body part system from the parents' body part data, region by
    // region, and the child's facial features gene.
    bool InheritFace(cIGZUnknown *bodyA, cIGZUnknown *bodyB, cITSSimDNA *dnaA, cITSSimDNA *dnaB, cITSSimDNA *child,
                     const char *archetypeName, uint8_t strongGenes);
    // 0x4fa540 (ret 4): one of the pair's alleles at random, or the only one that is there.
    cIGZString *PickAllele(const GenePair *pair);

private:
    // True `percent` times in a hundred.
    bool Chance(uint32_t percent) { return mRandom.RandomUint32Uniform(100) < percent; }
    bool InheritSkinTone(cITSSimDNA *dnaA, cITSSimDNA *dnaB, cRZString &alleleA, cRZString &alleleB, GenePair *out,
                         cITSSimDNA *child);
    void InheritMarkings(int32_t species, cITSSimDNA *dnaA, cITSSimDNA *dnaB, cITSSimDNA *child);

    // +0x00: the vtable pointer
    uint32_t mRefCount = 0; // +0x04
    cRZRandom mRandom;      // +0x08
    uint32_t mUnidentified14[3]; // +0x14 // UNKNOWN: left alone by the creator 0x4f8f50; no slot or helper reads them

    static void CheckLayout();
};
static_assert(sizeof(cTSGeneticsManager) == 0x20, "cTSGeneticsManager layout");

inline void cTSGeneticsManager::CheckLayout()
{
    static_assert(offsetof(cTSGeneticsManager, mRefCount) == 0x04);
    static_assert(offsetof(cTSGeneticsManager, mRandom) == 0x08);
    static_assert(offsetof(cTSGeneticsManager, mUnidentified14) == 0x14);
}

// The resource of `type` (interface `iid`) in the character file of the neighbour's person data; false when there is no
// person data or no such resource.
bool LoadCharacterResource(cITSNeighbor *neighbor, uint32_t type, uint32_t iid, void **out);

// The key a GUID text names (hexparse::ParseGuidText).
cGZPersistResourceKey ParseKey(const char *text);

// 0x4f5de0 (__thiscall on the first key, ret 4; AL only): the four words are equal.
bool SameKey(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b);

// 0xb5f0f0 (__cdecl, the key through the hidden result pointer): the coat key a pet's marking uses to say "the coat's own
// colour": one for the dogs, one for cats, the zero key for humans and anything else.
cGZPersistResourceKey __cdecl BaseCoatKey(int32_t species);

// 0x4f5b00: a marking at full weight, its texts empty.
struct NewMarking : DNAWeightedGene {
    static constexpr int32_t kFullWeight = 0xff;
    NewMarking() { weight = kFullWeight; }
};
static_assert(sizeof(NewMarking) == sizeof(DNAWeightedGene));

// The star signs (1 Aries .. 12 Pisces; Person Data 0x46) and what they stand for. All __cdecl; the sim editor uses them too.
namespace zodiac {
constexpr int kSigns = 12;

uint16_t __cdecl AspirationOf(int16_t sign); // 0xc0c184: the aspiration bit; a sign out of range counts as the nearest one
uint32_t __cdecl PetTraitsOf(int16_t sign);  // 0xc0c280: the pet trait bits; 0 for a sign out of range
// 0xc0c31a: the sign whose traits are nearest (least squares) to the five in the Person Data block.
int16_t __cdecl NearestTo(const uint16_t *personData);
// 0xc0c56b: the sign's five traits stored in the Person Data block; nothing for a sign above 12, zeros for 0.
void __cdecl StoreTraits(uint16_t *personData, uint16_t sign);
} // namespace zodiac

// The RVA hooks' entry points (src/hook/tables/cTSGeneticsManager.cpp): the original calling convention (this in ecx), our
// functions called without virtual dispatch.
struct cTSGeneticsManagerAdapters {
    using Self = cTSGeneticsManager;
    static void *__fastcall DeletingDestructor(Self *self, void *, uint8_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t id, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall CreateDNA(Self *self, void *, cITSSimDNA **out);
    static bool __fastcall GetDNA(Self *self, void *, int16_t id, cITSSimDNA **out);
    static bool __fastcall RemoveDNA(Self *self, void *, int16_t id);
    static bool __fastcall SetDNA(Self *self, void *, int16_t id, cITSSimDNA *dna);
    static bool __fastcall RandomizePersonality(Self *self, void *, int16_t id);
    static bool __fastcall RandomizeFacialFeatures(Self *self, void *, int16_t id);
    static bool __fastcall GetExpressedHairTone(Self *self, void *, uint8_t gender, cITSSimDNA *dna, cIGZString **out);
    static bool __fastcall Breed(Self *self, void *, int32_t species, int16_t parentA, int16_t parentB, int16_t child,
                                 const char *archetypeName, uint8_t strongGenes);
    static bool __fastcall SameKey(const cGZPersistResourceKey *self, void *, const cGZPersistResourceKey *other);
    static DNAWeightedGene *__fastcall ConstructMarking(void *memory, void *);
};

} // namespace nTSGenetics
