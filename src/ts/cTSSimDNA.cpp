#include "ts/cTSSimDNA.h"
#include "cas/cTSSkinCatalog.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/DNAInputAppearance.h"
#include "ifaces/DNAOutputAppearance.h"
#include "ifaces/DNASelectionPolicy.h"
#include "ifaces/DNASelectionSingleton.h"
#include "ifaces/DNASkinToneEntry.h"
#include "ifaces/DNASkinToneProperties.h"
#include "ifaces/cIGZPropertySetString.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cGZAllocatorService.h"
#include "app/AppDebugger.h"
#include "std/StdInstances.h"
#include "misc/HexParse.h"
#include "rz/RZTextParse.h"
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <new>
#include <vector>

namespace nTSGenetics {
namespace {
constexpr uint32_t kFirstGene = 1, kGeneEnd = 16, kExcludedGene = 4;
constexpr uint32_t kWeightedCount = 10, kFirstStringCount = 11, kSecondStringCount = 15;
constexpr uint32_t kWeightedNameBase = 0x400, kWeightedValueBase = 0x800, kWeightBase = 0xc00;
constexpr uint32_t kFirstStringBase = 0x1000, kSecondStringBase = 0x1400;
constexpr const char *kIntFormat = "%d";   // 0xd9b648 (.rdata)
constexpr const char *kFloatFormat = "%f"; // 0xdce3c8 (.rdata)
constexpr const char *kEmptyText = "";     // 0xd9b9d0 (.rdata)
uint32_t ReadCount(cIGZString *text);

struct RetainedPair {
    DNAStringPair strings;
    // Construct this guard only after GetGene returns: a throwing getter does not
    // transfer ownership to the caller in the original's EH state table.
    explicit RetainedPair(DNAStringPair value) : strings(value) {}
    ~RetainedPair() noexcept {
        if (strings.second) strings.second->Release();
        if (strings.first) strings.first->Release();
    }
};
DNAStringPair FetchPair(cITSSimDNA *dna, uint32_t gene)
{
    DNAStringPair result;
    dna->GetGene(&result, gene);
    return result;
}
struct TemporaryString {
    cRZString text;
};
// The resource formatter writes a 24-byte string whose heap storage is owned by
// the allocator service. Keep the STL layout, but release through that service.
struct ResourceText {
    GZServiceString text;
};
struct PropertyKey : ResourceText {
    explicit PropertyKey(const char *value) {
        reinterpret_cast<ServiceStringObject *>(&text)->ConstructFromText(value); // 0x1773e0 (src/std/StdInstances.h)
    }
};
void FormatResource(const DNAResourceKey &key, ResourceText &out)
{
    nTSCASCore::SkinKeyToText(key.words, &out.text);
}
void ReplaceString(cIGZString *&target, cRZString *replacement)
{
    auto *text = static_cast<cIGZString *>(replacement);
    if (target == text) return;
    if (text) text->AddRef();
    auto *old = target;
    target = text;
    if (old) old->Release();
}
cRZString *AllocateText(const char *text)
{
    auto *copy = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
    if (!copy) return nullptr;
    std::memset(&copy->mString, 0, sizeof(copy->mString));
    try { return copy->Construct(text); }
    catch (...) { ::operator delete(copy, sizeof(*copy)); throw; }
}
cRZString *AllocateCopy(const cRZString &text)
{
    auto *copy = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
    if (!copy) return nullptr;
    std::memset(&copy->mString, 0, sizeof(copy->mString));
    try { return copy->Construct(text, 0, UINT32_MAX); }
    catch (...) { ::operator delete(copy, sizeof(*copy)); throw; }
}
void ReplaceBoth(RetainedPair &pair, const char *text)
{
    ReplaceString(pair.strings.first, AllocateText(text));
    ReplaceString(pair.strings.second, AllocateText(text));
}
void ReplaceBoth(RetainedPair &pair, const cRZString &text)
{
    ReplaceString(pair.strings.first, AllocateCopy(text));
    ReplaceString(pair.strings.second, AllocateCopy(text));
}
struct ScopedStringFloat {
    alignas(DNAStringFloat) uint8_t storage[sizeof(DNAStringFloat)];
    DNAStringFloat *Get() { return reinterpret_cast<DNAStringFloat *>(storage); }
    ScopedStringFloat() {
        std::memset(storage, 0, sizeof(storage));
        Get()->text.Construct();
        Get()->value = 0;
    }
    explicit ScopedStringFloat(const DNAStringFloat &source) {
        std::memset(storage, 0, sizeof(storage));
        Get()->text.Construct(source.text, 0, UINT32_MAX);
        Get()->value = source.value;
    }
    ~ScopedStringFloat() noexcept {
        Get()->text.Destruct();
    }
};
struct ScopedReference {
    cIGZString *text = nullptr;
    ~ScopedReference() noexcept { if (text) text->Release(); }
};
struct ScopedWeightedVector {
    DNAWeightedVector values{};
    ~ScopedWeightedVector() noexcept {
        values.Clear();
    }
};
void CopyWeighted(DNAWeightedGene *out, const DNAWeightedGene *value)
{
    out->ConstructCopy(value);
}
// Same semantics as ConstructCopy (0x4f5a10), inlined on the second-channel spare-capacity path
// where the original inlines the two cRZString copy-constructions rather than calling 0x4f5a10.
void CopyWeightedInline(DNAWeightedGene *out, const DNAWeightedGene &value)
{
    std::memset(&out->name.mString, 0, 24);
    out->name.Construct(value.name, 0, UINT32_MAX);
    try {
        std::memset(&out->value.mString, 0, 24);
        out->value.Construct(value.value, 0, UINT32_MAX);
    } catch (...) { out->name.Destruct(); throw; }
    out->weight = value.weight;
}
struct ScopedWeightedGene {
    alignas(DNAWeightedGene) uint8_t storage[sizeof(DNAWeightedGene)];
    DNAWeightedGene *Get() { return reinterpret_cast<DNAWeightedGene *>(storage); }
    ScopedWeightedGene() {
        std::memset(storage, 0, sizeof(storage));
        Get()->name.Construct(); Get()->value.Construct(); Get()->weight = 255;
    }
    ~ScopedWeightedGene() noexcept { Get()->~DNAWeightedGene(); }
};
void CopyWeightedRange(DNAWeightedGene *first, DNAWeightedGene *last, DNAWeightedGene *out)
{
    auto *end = out;
    try { for (; first != last; ++first, ++end) CopyWeighted(end, first); }
    catch (...) { for (auto *value = out; value != end; ++value) value->~DNAWeightedGene(); throw; }
}
struct PairFailureGuard {
    DNAStringPair *out;
    bool returned = false;
    ~PairFailureGuard() noexcept {
        if (returned) return;
        if (out->second) out->second->Release();
        if (out->first) out->first->Release();
    }
};
cRZString *AllocateString(const cIGZString *value)
{
    if (!value) return AllocateText("");
    auto *out = static_cast<cRZString *>(::operator new(sizeof(cRZString)));
    if (!out) return nullptr;
    std::memset(&out->mString, 0, 24);
    try { return out->Construct(*value); }
    catch (...) { ::operator delete(out, sizeof(*out)); throw; }
}
uint8_t ReadStrings(cITSSimDNA *dna, DNAStringVector *out, uint32_t countGene, uint32_t base)
{
    out->clear();
    if (!dna->HasGene(countGene)) return 0;
    RetainedPair count(FetchPair(dna, countGene));
    const int32_t size = int32_t(ReadCount(count.strings.first));
    for (int32_t index = 0; index < size; ++index) {
        RetainedPair pair(FetchPair(dna, base + uint32_t(index)));
        if (!pair.strings.first) continue;
        TemporaryString text;
        text.text.Copy(*pair.strings.first);
        out->push_back(text.text);
    }
    return 1;
}
void WriteStrings(cITSSimDNA *dna, const DNAStringVector *values, uint8_t both, uint32_t countGene, uint32_t base)
{
    const uint32_t size = uint32_t(values->size());
    RetainedPair count(FetchPair(dna, countGene));
    {
        TemporaryString number;
        number.text.Sprintf(kIntFormat, size);
        count.strings.first->Copy(*number.text.AsInterface());
        if (both) count.strings.second->Copy(*number.text.AsInterface());
        dna->SetGene(countGene, &count.strings);
        for (uint32_t index = 0; index < size; ++index) {
            const cRZString &value = (*values)[index];
            RetainedPair pair(FetchPair(dna, base + index));
            pair.strings.first->Copy(*value.AsInterface());
            if (both) pair.strings.second->Copy(*value.AsInterface());
            dna->SetGene(base + index, &pair.strings);
        }
    }
}
uint32_t ReadCount(cIGZString *text)
{
    if (!text || !text->Strlen()) return 0;
    // RVA 0x830972 is atoi (byte-identical to _wtoi's wrapper, but it parses chars); the receiver is cIGZString (char).
    return static_cast<uint32_t>(std::atoi(text->ToChar()));
}
}

// ---- construction and destruction ----

// 0x4f9020: operator new(12) + constructor inline (vtable, count 0, no store); throws on OOM (null only if new is redirected).
cTSSimDNA *cTSSimDNA::Create()
{
    return new cTSSimDNA;
}

// The scalar deleting destructor (slot 17, 0x4f5e40) is the compiler's: this destructor, then operator delete(this, 12) on bit 0
// of the flags; returns this. The store is released but not cleared.
cTSSimDNA::~cTSSimDNA()
{
    if (mPropertyStore) static_cast<cIGZUnknown *>(mPropertyStore)->Release();
}

// ---- cIGZUnknown ----

// 0x4fb6a0: this for id 1 and the DNA interface, a reference added through slot 1.
bool cTSSimDNA::QueryInterface(uint32_t id, void **out)
{
    if (!out) return false;
    switch (id) {
    case 1:
    case kInterfaceId:
        *out = static_cast<cITSSimDNA *>(this);
        AddRef();
        return true;
    }
    return false;
}
// slot 1 (folded 0x148fb0)
uint32_t cTSSimDNA::AddRef()
{
    return ++mRefCount;
}
// 0x4fb6f0: at one or below, delete this (slot 17 with 1).
uint32_t cTSSimDNA::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// ---- the property store ----

// slot 7 (folded 0x4043a0): the same store again changes nothing; otherwise the new one is retained first, the old released last.
void cTSSimDNA::SetPropertyStore(void *store)
{
    void *old = mPropertyStore;
    if (store == old) return;
    if (store) static_cast<cIGZUnknown *>(store)->AddRef();
    mPropertyStore = store;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}
// slot 8 (folded 0x46390): not retained
void *cTSSimDNA::GetPropertyStore()
{
    return mPropertyStore;
}

// ---- genes ----

uint8_t cTSSimDNA::CopyFrom(cITSSimDNA *source)
{
    if (!source) return 0;
    cITSSimDNA *from = source;
    auto copyGene = [&](uint32_t gene) {
        if (!from->HasGene(gene)) return;
        DNAStringPair result;
        from->GetGene(&result, gene);
        RetainedPair retained(result);
        SetGene(gene, &retained.strings);
    };
    for (uint32_t gene = kFirstGene; gene < kGeneEnd; ++gene)
        if (gene != kExcludedGene) copyGene(gene);

    auto copyFamily = [&](uint32_t countGene, uint32_t base, bool weighted) {
        if (!from->HasGene(countGene)) return;
        DNAStringPair result;
        from->GetGene(&result, countGene);
        RetainedPair retained(result);
        const uint32_t first = ReadCount(retained.strings.first);
        const uint32_t second = ReadCount(retained.strings.second);
        // ORIGINAL-BUG: negative parsed counts become unsigned and can cause
        // billions of iterations. Preserve the unsigned maximum and loop bound.
        const uint32_t count = first < second ? second : first;
        for (uint32_t index = 0; index < count; ++index) {
            if (weighted) {
                copyGene(kWeightedNameBase + index);
                copyGene(kWeightedValueBase + index);
                copyGene(kWeightBase + index);
            } else copyGene(base + index);
        }
    };
    copyFamily(kWeightedCount, kWeightedNameBase, true);
    copyFamily(kFirstStringCount, kFirstStringBase, false);
    copyFamily(kSecondStringCount, kSecondStringBase, false);
    return 1;
}

void cTSSimDNA::CaptureAppearance(void *appearance, uint32_t mask)
{
    auto *source = As<ifaces::DNAInputAppearance>(appearance);
    if (source->GetType() == 1) {
        ResourceText text;
        auto *defaultKey = static_cast<DNAResourceKey *>(source->GetDefaultIdentifier());
        const uint32_t selection = source->GetSelectionIndex();
        DNAResourceKey selected;
        ValidateOrPickSkinKey(&selected, 8, selection, defaultKey);
        const DNAResourceKey first = *static_cast<DNAResourceKey *>(source->GetPrimaryIdentifier());
        const DNAResourceKey third = *static_cast<DNAResourceKey *>(source->GetSecondaryIdentifier());
        RetainedPair gene6(FetchPair(this, 6));
        FormatResource(first, text);
        ReplaceBoth(gene6, text.text.c_str());
        SetGene(6, &gene6.strings);
        SetGene(2, &gene6.strings);
        RetainedPair gene1(FetchPair(this, 1));
        FormatResource(selected, text);
        ReplaceBoth(gene1, text.text.c_str());
        SetGene(1, &gene1.strings);
        RetainedPair gene3(FetchPair(this, 3));
        FormatResource(third, text);
        ReplaceBoth(gene3, text.text.c_str());
        SetGene(3, &gene3.strings);
    }
    // The second type query is deliberate: a receiver can change its answer.
    if (source->GetType() == 1) return;
    ResourceText text;
    auto captureKey = [&](uint32_t gene, const DNAResourceKey &key, RetainedPair &pair) {
        FormatResource(key, text);
        ReplaceBoth(pair, text.text.c_str());
        SetGene(gene, &pair.strings);
    };
    if (mask & 1) {
        RetainedPair pair(FetchPair(this, 3));
        const auto key = *static_cast<DNAResourceKey *>(source->GetSecondaryIdentifier());
        captureKey(3, key, pair);
    }
    if (mask & 2) {
        RetainedPair pair(FetchPair(this, 14));
        const auto key = *static_cast<DNAResourceKey *>(source->GetAlternateIdentifier());
        captureKey(14, key, pair);
    }
    if (mask & 4) {
        RetainedPair pair(FetchPair(this, 7));
        const auto key = *static_cast<DNAResourceKey *>(source->GetPairedIdentifier(1));
        captureKey(7, key, pair);
    }
    if (mask & 8) {
        RetainedPair pair(FetchPair(this, 8));
        const auto key = *static_cast<DNAResourceKey *>(source->GetPairedIdentifier(0));
        captureKey(8, key, pair);
    }
    if (mask & 0x10) {
        ScopedStringFloat value(*static_cast<DNAStringFloat *>(source->GetStringFloat()));
        RetainedPair gene12(FetchPair(this, 12));
        ReplaceBoth(gene12, value.Get()->text);
        SetGene(12, &gene12.strings);
        RetainedPair gene13(FetchPair(this, 13));
        {
            TemporaryString number;
            number.text.Sprintf(kFloatFormat, double(value.Get()->value));
            ReplaceBoth(gene13, number.text);
            SetGene(13, &gene13.strings);
        }
    }
    if (mask & 0x20) {
        RetainedPair pair(FetchPair(this, 9));
        const uint32_t value = source->GetNumericValue();
        {
            TemporaryString number;
            number.text.Sprintf(kIntFormat, value);
            ReplaceBoth(pair, number.text);
            SetGene(9, &pair.strings);
        }
    }
    if (mask & 0x40) SetWeightedGenes(static_cast<const DNAWeightedVector *>(source->GetWeightedGenes()), 1);
    if (mask & 0x80) SetStringGenes(static_cast<const DNAStringVector *>(source->GetStringGenes()), 1);
    if (mask & 0x100) SetAdditionalStringGenes(static_cast<const DNAStringVector *>(source->GetAdditionalStringGenes()), 1);
}

void cTSSimDNA::ApplyAppearance(void *appearance)
{
    if (!appearance) return;
    auto *target = As<ifaces::DNAOutputAppearance>(appearance);
    RetainedPair gene1(FetchPair(this, 1));
    RetainedPair gene6(FetchPair(this, 6));
    RetainedPair gene3(FetchPair(this, 3));
    auto parse = [](cIGZString *text) {
        DNAResourceKey key;
        const char *data = text->ToChar();
        hexparse::ParseGuidText(&key, data);
        return key;
    };
    auto key6 = parse(gene6.strings.first);
    auto key3 = parse(gene3.strings.first);
    auto key1 = parse(gene1.strings.first);
    ScopedReference selected;
    auto *policy = As<ifaces::DNASelectionPolicy>(As<ifaces::DNASelectionSingleton>(TSGlobals())->GetPolicy());
    const int32_t result = target->SelectIdentifier(this, &selected.text);
    if (policy->ShouldOverride(uint32_t(result == 2))) key1 = parse(selected.text);
    target->SetPrimaryIdentifier(&key6);
    target->SetSelectedIdentifier(&key1);
    target->SetSecondaryIdentifier(&key3);
    if (target->GetType() == 1) return;
    RetainedPair gene14(FetchPair(this, 14));
    if (gene14.strings.first) {
        parse(gene14.strings.first);
        // ORIGINAL-BUG: gene 14 is parsed, but the gene 3 key is passed instead.
        target->SetAlternateIdentifier(&key3);
    }
    RetainedPair gene7(FetchPair(this, 7));
    if (gene7.strings.first) { auto key = parse(gene7.strings.first); target->SetPairedIdentifier(1, &key); }
    RetainedPair gene8(FetchPair(this, 8));
    if (gene8.strings.first) { auto key = parse(gene8.strings.first); target->SetPairedIdentifier(0, &key); }
    RetainedPair gene12(FetchPair(this, 12));
    RetainedPair gene13(FetchPair(this, 13));
    if (gene12.strings.first && gene13.strings.first) {
        auto key = parse(gene12.strings.first);
        const char *number = gene13.strings.first->ToChar();
        const float value = float(rztext::ParseStrtod(number));
        ScopedStringFloat combined;
        nTSCASCore::SkinKeyToGZString(key.words, combined.Get()->text.AsInterface());
        combined.Get()->value = value;
        target->SetStringFloat(combined.Get());
    }
    RetainedPair gene9(FetchPair(this, 9));
    if (gene9.strings.first) {
        const char *number = gene9.strings.first->ToChar();
        target->SetNumericValue(uint32_t(std::atoi(number)));
    }
    ScopedWeightedVector weighted;
    if (GetWeightedGenes(&weighted.values, 0)) target->SetWeightedGenes(&weighted.values);
    DNAStringVector strings;
    if (GetStringGenes(&strings)) target->SetStringGenes(&strings);
    DNAStringVector additional;
    if (GetAdditionalStringGenes(&additional)) target->SetAdditionalStringGenes(&additional);
}

DNAStringPair *cTSSimDNA::GetGene(DNAStringPair *out, uint32_t gene)
{
    *out = {};
    PairFailureGuard result{out};
    if (!mPropertyStore) {
        ReplaceString(out->first, AllocateText(""));
        ReplaceString(out->second, AllocateText(""));
    } else {
        gz::AnyString value;
        TemporaryString number;
        for (unsigned channel = 0; channel < 2; ++channel) {
            number.text.Sprintf(kIntFormat, gene | (channel ? 0x10000000u : 0));
            uint8_t found;
            {
                PropertyKey key(number.text.mString.c_str());
                found = As<ifaces::cIGZPropertySetString>(mPropertyStore)->GetPropertyValue(&key.text, &value);
            }
            ReplaceString(channel ? out->second : out->first, AllocateString(found ? value.mString : nullptr));
        }
    }
    result.returned = true;
    return out;
}
uint8_t cTSSimDNA::SetGene(uint32_t gene, const DNAStringPair *values)
{
    if (!mPropertyStore) return 0;
    TemporaryString number;
    for (unsigned channel = 0; channel < 2; ++channel) {
        number.text.Sprintf(kIntFormat, gene | (channel ? 0x10000000u : 0));
        auto *text = channel ? values->second : values->first;
        PropertyKey key(number.text.mString.c_str());
        void *store = mPropertyStore; // Captured before ToChar(), which may mutate mPropertyStore.
        const char *data = text ? text->ToChar() : kEmptyText;
        gz::AnyString value(data);
        As<ifaces::cIGZPropertySetString>(store)->SetProperty(&key.text, &value);
    }
    return 0;
}
uint8_t cTSSimDNA::HasGene(uint32_t gene)
{
    if (!mPropertyStore) return 0;
    gz::AnyString unused;
    TemporaryString number;
    for (unsigned channel = 0; channel < 2; ++channel) {
        number.text.Sprintf(kIntFormat, gene | (channel ? 0x10000000u : 0));
        uint8_t found;
        { PropertyKey key(number.text.mString.c_str()); found = As<ifaces::cIGZPropertySetString>(mPropertyStore)->HasProperty(&key.text); }
        if (found) return 1;
    }
    return 0;
}
uint8_t cTSSimDNA::GetWeightedGenes(DNAWeightedVector *out, uint8_t second)
{
    for (auto *value = out->begin; value != out->end; ++value) value->~DNAWeightedGene();
    out->end = out->begin;
    if (!HasGene(10)) return 0;
    RetainedPair count(FetchPair(this, 10));
    const int32_t size = int32_t(ReadCount(second ? count.strings.second : count.strings.first));
    for (int32_t index = 0; index < size; ++index) {
        RetainedPair name(FetchPair(this, 0x400u + uint32_t(index)));
        RetainedPair value(FetchPair(this, 0x800u + uint32_t(index)));
        RetainedPair weight(FetchPair(this, 0xc00u + uint32_t(index)));
        ScopedWeightedGene result;
        auto *nameText = second ? name.strings.second : name.strings.first;
        auto *valueText = second ? value.strings.second : value.strings.first;
        auto *weightText = second ? weight.strings.second : weight.strings.first;
        if (nameText) result.Get()->name.Copy(*nameText);
        if (valueText) result.Get()->value.Copy(*valueText);
        if (weightText) {
            const int32_t number = std::atoi(weightText->ToChar());
            result.Get()->weight = number < 0 ? 0 : number > 255 ? 255 : number;
        }
        if (out->end == out->capacity) out->InsertReallocate(out->end, result.Get());
        else {
            if (second) CopyWeightedInline(out->end, *result.Get());
            else CopyWeighted(out->end, result.Get());
            ++out->end;
        }
    }
    return 1;
}
uint8_t cTSSimDNA::GetStringGenes(DNAStringVector *out) { return ReadStrings(this, out, 11, 0x1000); }
uint8_t cTSSimDNA::GetAdditionalStringGenes(DNAStringVector *out) { return ReadStrings(this, out, 15, 0x1400); }
uint8_t cTSSimDNA::SetStringGenes(const DNAStringVector *values, uint8_t both)
{
    if (!mPropertyStore) return 0;
    WriteStrings(this, values, both, 11, 0x1000);
    return 1;
}
uint8_t cTSSimDNA::SetAdditionalStringGenes(const DNAStringVector *values, uint8_t both)
{
    if (!mPropertyStore) return 0;
    WriteStrings(this, values, both, 15, 0x1400);
    return 1;
}
uint8_t cTSSimDNA::SetWeightedGenes(const DNAWeightedVector *values, uint8_t both)
{
    if (!mPropertyStore) return 0;
    RetainedPair count(FetchPair(this, 10));
    {
        TemporaryString number;
        number.text.Sprintf(kIntFormat, values->Size());
        count.strings.first->Copy(*number.text.AsInterface());
        if (both) count.strings.second->Copy(*number.text.AsInterface());
        SetGene(10, &count.strings);
        for (uint32_t index = 0; index < values->Size(); ++index) {
            const auto &gene = values->begin[index];
            RetainedPair name(FetchPair(this, 0x400 + index));
            RetainedPair value(FetchPair(this, 0x800 + index));
            RetainedPair weight(FetchPair(this, 0xc00 + index));
            name.strings.first->Copy(*gene.name.AsInterface());
            value.strings.first->Copy(*gene.value.AsInterface());
            weight.strings.first->Sprintf(kIntFormat, gene.weight);
            if (both) {
                name.strings.second->Copy(*gene.name.AsInterface());
                value.strings.second->Copy(*gene.value.AsInterface());
                weight.strings.second->Sprintf(kIntFormat, gene.weight);
            }
            SetGene(0x400 + index, &name.strings);
            SetGene(0x800 + index, &value.strings);
            SetGene(0xc00 + index, &weight.strings);
        }
    }
    return 1;
}

DNAWeightedGene::DNAWeightedGene(const DNAWeightedGene &other)
    : name(other.name, 0, UINT32_MAX), value(other.value, 0, UINT32_MAX), weight(other.weight)
{
}

DNAWeightedGene *DNAWeightedGene::ConstructCopy(const DNAWeightedGene *other)
{
    return ::new (this) DNAWeightedGene(*other);
}

template<> void DNAVector<DNAWeightedGene>::Clear() noexcept
{
    if (!begin) return;
    for (auto *element = begin; element != end; ++element) element->~DNAWeightedGene();
    FreeThroughAllocatorService(begin, static_cast<uint32_t>(capacity - begin));
    begin = nullptr;
    end = nullptr;
    capacity = nullptr;
}

cRZRandom *&GeneticsRandomSlot()
{
    static cRZRandom *sRandom = nullptr;
    return sRandom;
}

cRZRandom *__cdecl GetGeneticsRandom()
{
    cRZRandom *&slot = GeneticsRandomSlot();
    if (!slot) {
        auto *rng = static_cast<cRZRandom *>(::operator new(0x18));
        try {
            // 0xb5e953 / 0xb5e974 are the original's return-address site tags for cRZRandom's
            // deterministic-seed / clock-seed hooks (src/rz/cRZRandom.h).
            rng->ConstructAt(UINT32_MAX, 0xb5e953);
        } catch (...) {
            ::operator delete(rng, 0x18);
            throw;
        }
        slot = rng;
        slot->Seed(ClockSeedAt(0xb5e974));
    }
    return slot;
}

namespace {
bool SameResourceKey(const DNAResourceKey &a, const DNAResourceKey &b)
{
    return a.words[0] == b.words[0] && a.words[1] == b.words[1] &&
           a.words[2] == b.words[2] && a.words[3] == b.words[3];
}
DNAResourceKey ParseResourceKey(const char *text)
{
    DNAResourceKey key{};
    hexparse::ParseGuidText(&key, text);
    return key;
}
} // namespace

DNAResourceKey *__cdecl ValidateOrPickSkinKey(DNAResourceKey *out, uint32_t ages, uint32_t genders,
                                              const DNAResourceKey *key)
{
    constexpr uint8_t kAllAges = 0xff, kAllGenders = 0xff, kAllFlags = 0xff;
    constexpr uint32_t kAllMasks = 0xffffffffu;
    auto *catalog = CachedService<nTSCASCore::cITSSkinCatalog, ts2_rva_10faf74,
                                  nTSCASCore::cTSSkinCatalog::kServiceId, nTSCASCore::cTSSkinCatalog::kIid>();
    nTSCASCore::SkinPtrVector entries;
    // ORIGINAL-BUG: the original ANDs whole flag bytes (and byte ptr [ebp-0xd], al at 0xb5e61a)
    // starting from 1 and gates the retry loop on `== 0`, rather than testing bit 0 explicitly.
    // Preserved verbatim (since 1 & x retains only bit 0, the predicate matches the original).
    uint8_t flagByteAnd = 1;
    catalog->FindType3(&entries, static_cast<uint8_t>(ages), static_cast<uint8_t>(genders), kAllFlags, kAllMasks, nullptr);
    const DNAResourceKey fallback = *key;
    for (void *rawEntry : entries) {
        auto *entry = As<ifaces::DNASkinToneEntry>(rawEntry);
        flagByteAnd &= As<ifaces::DNASkinToneProperties>(entry->GetProperties())->GetFlags();
        if ((As<ifaces::DNASkinToneProperties>(entry->GetProperties())->GetFlags() & 1) == 0) {
            const auto *entryKey = static_cast<const DNAResourceKey *>(entry->GetSkinKey());
            if (SameResourceKey(*entryKey, *key)) {
                *out = *static_cast<const DNAResourceKey *>(entry->GetSkinKey());
                return out;
            }
        }
    }
    // Elders (ages 0x10) have grey hair, and grey is no hair tone to inherit: anyone else gets a random one of the
    // catalogue's, black when there is none (the hair tones of cas/cTSCASBodyPartSystemPartMaterials.cpp; .rdata
    // 0xe46fc4 / 0xe46fe8).
    static const DNAResourceKey kGreyHair = ParseResourceKey("00000005-0000-0000-0000-000000000000");
    if (ages == 0x10) {
        *out = kGreyHair;
        return out;
    }
    if (SameResourceKey(*key, kGreyHair)) {
        if (entries.empty()) {
            hexparse::ParseGuidText(out, "00000001-0000-0000-0000-000000000000");
            return out;
        }
        const auto count = static_cast<uint32_t>(entries.size());
        void *pickedRaw = entries[GetGeneticsRandom()->RandomUint32Uniform(count)];
        if (flagByteAnd == 0) {
            while ((As<ifaces::DNASkinToneProperties>(
                        As<ifaces::DNASkinToneEntry>(pickedRaw)->GetProperties())->GetFlags() & 1) != 0) {
                pickedRaw = entries[GetGeneticsRandom()->RandomUint32Uniform(count)];
            }
        }
        *out = *static_cast<const DNAResourceKey *>(As<ifaces::DNASkinToneEntry>(pickedRaw)->GetBaseSkinKey());
        return out;
    }
    catalog->FindType3(&entries, kAllAges, kAllGenders, kAllFlags, kAllMasks, nullptr);
    for (void *rawEntry : entries) {
        auto *entry = As<ifaces::DNASkinToneEntry>(rawEntry);
        const auto *entryKey = static_cast<const DNAResourceKey *>(entry->GetSkinKey());
        if (SameResourceKey(*entryKey, *key)) {
            *out = *static_cast<const DNAResourceKey *>(entry->GetBaseSkinKey());
            return out;
        }
    }
    *out = fallback;
    return out;
}

template<> DNAWeightedGene *DNAVector<DNAWeightedGene>::InsertReallocate(DNAWeightedGene *position, const DNAWeightedGene *value)
{
    constexpr uint32_t kMaximum = 0x3c3c3c3;
    const uint32_t size = Size();
    if (size == kMaximum) std::_Xlength_error("vector too long");
    const uint32_t oldCapacity = begin ? uint32_t(capacity - begin) : 0;
    uint32_t newCapacity = oldCapacity > kMaximum - oldCapacity / 2 ? kMaximum : oldCapacity + oldCapacity / 2;
    if (newCapacity < size + 1) newCapacity = size + 1;
    const uint32_t offset = begin ? uint32_t(position - begin) : 0;
    auto *storage = static_cast<DNAWeightedGene *>(AllocateThroughAllocatorService(newCapacity * sizeof(DNAWeightedGene)));
    auto *inserted = storage + offset;
    auto *cleanupFirst = inserted + 1;
    try {
        CopyWeighted(inserted, value);
        cleanupFirst = inserted;
        if (position == end) CopyWeightedRange(begin, end, storage);
        else {
            CopyWeightedRange(begin, position, storage);
            cleanupFirst = storage;
            CopyWeightedRange(position, end, inserted + 1);
        }
    } catch (...) {
        for (auto *element = cleanupFirst; element != inserted + 1; ++element) element->~DNAWeightedGene();
        FreeThroughAllocatorService(storage, newCapacity);
        throw;
    }
    if (begin) {
        for (auto *element = begin; element != end; ++element) element->~DNAWeightedGene();
        FreeThroughAllocatorService(begin, oldCapacity);
    }
    begin = storage; end = storage + size + 1; capacity = storage + newCapacity;
    return inserted;
}

// ---- the RVA hooks' entry points ----

using Adapters = cTSSimDNAAdapters;

// No name reaches the deleting destructor without dispatch: the two steps by hand (stores our vtable in a game-built object
// before freeing it; only visible with flags 0).
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}
uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}
void __fastcall DNAWeightedGeneAdapters::Destruct(DNAWeightedGene *self, void *)
{
    [[msvc::forceinline_calls]] self->~DNAWeightedGene();
}
}

namespace nTSCASCore {
void SkinKeyToText(const void *key, GZServiceString *out)
{
    uint32_t words[4];
    std::memcpy(words, key, sizeof(words));
    char buffer[37];
    std::snprintf(buffer, sizeof(buffer), "%08x-%04x-%04x-%04x-%04x%08x",
                  words[0], words[1] >> 16, words[1] & 0xffffu,
                  words[2] >> 16, words[2] & 0xffffu, words[3]);
    out->assign(buffer, 36);
}
void SkinKeyToGZString(const uint32_t *words, cIGZString *out)
{
    out->Sprintf("%08x-%04x-%04x-%04x-%04x%08x",
                 words[0], words[1] >> 16, words[1] & 0xffffu,
                 words[2] >> 16, words[2] & 0xffffu, words[3]);
}
void __fastcall SkinKeyFormatAdapters::ToText(const void *key, void *, GZServiceString *out)
{
    SkinKeyToText(key, out);
}
void __fastcall SkinKeyFormatAdapters::ToGZString(const uint32_t *words, void *, cIGZString *out)
{
    SkinKeyToGZString(words, out);
}
}
