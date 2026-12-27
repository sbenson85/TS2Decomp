// 0x257860: the destructor of a record that starts with two cRZStrings (nTSGenetics::DNAWeightedGene's, the compiler's;
// the image folds every such record onto it). Ours: DNAWeightedGeneAdapters::Destruct (the hook) and the destructor
// itself, run on a record built by our constructors.
//
// Original side: the strings built by the original constructor 0x14116d in a 0x44-byte block of junk (the gene's weight
// and the bytes past the strings stay junk). Our side: the same texts through our constructor. Compared: the frees in
// order (which string's buffer, and the size passed) and every byte of the record left behind (vtable words as a pair,
// tests/vt_pairs.h), except bytes 1-3 of a destroyed long string's union: the destructor writes only its first byte, so
// the rest of the freed buffer's address stays, and each side has its own buffer.
#include "difftest.h"
#include "vt_pairs.h"
#include "free_recorder.h"
#include "rz/cRZString.h"
#include "ts/cTSSimDNA.h"

#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSGenetics::DNAWeightedGene;
constexpr uint32_t kCtorChar = 0x14116d, kDestruct = 0x257860;
constexpr uint8_t kJunk = 0xcd;

std::string Text(std::mt19937 &rng)
{
    static const char alphabet[] = "abAB_z09";
    size_t len = rng() % 4 == 0 ? 14 + rng() % 4 : rng() % 40;
    std::string s;
    for (size_t i = 0; i < len; ++i) s += alphabet[rng() % 8];
    return s;
}

struct Run {
    std::vector<uint8_t> bytes;
    std::vector<int> frees; // 0: the first string's buffer, 1: the second's, -1 anything else
    std::vector<size_t> sizes;
};

template <typename Build, typename Destroy>
Run RunDestroy(const std::string &first, const std::string &second, uint32_t counts, Build build, Destroy destroy)
{
    alignas(DNAWeightedGene) uint8_t block[sizeof(DNAWeightedGene)];
    std::memset(block, kJunk, sizeof block);
    auto *gene = reinterpret_cast<DNAWeightedGene *>(block);
    build(&gene->name, first.c_str());
    build(&gene->value, second.c_str());
    gene->name.mRefCount = counts;
    gene->value.mRefCount = counts ^ 0x5a5a;
    const void *buffers[2] = {gene->name.mString.capacity() > 15 ? gene->name.mString.data() : nullptr,
                              gene->value.mString.capacity() > 15 ? gene->value.mString.data() : nullptr};
    Run r;
    difftest::FreeRecorder rec;
    destroy(gene);
    rec.Stop();
    for (size_t k = 0; k < rec.Count(); ++k) {
        const void *p = rec.Pointer(k);
        r.frees.push_back(p == buffers[0] ? 0 : p == buffers[1] ? 1 : -1);
        r.sizes.push_back(rec.Size(k));
    }
    r.bytes.assign(block, block + sizeof block);
    for (int i = 0; i < 2; ++i)
        if (buffers[i]) std::memset(r.bytes.data() + i * sizeof(cRZString) + 5, 0, 3);
    return r;
}

} // namespace

// Short, long and 15/16-character texts in either string: the frees (the second string's buffer first, then the
// first's) and the record left behind, for the hooked adapter and for the destructor called directly.
DIFF_TEST(DNAWeightedGene_Destruct, 0x257860)
{
    using Ctor = void *(__thiscall *)(void *, const char *);
    using Dtor = void(__thiscall *)(void *);
    auto originalCtor = ctx.Original<Ctor>(kCtorChar);
    auto original = ctx.Original<Dtor>(kDestruct);
    std::mt19937 rng(0x257860);
    for (int i = 0; i < 4000; ++i) {
        const std::string first = Text(rng), second = Text(rng);
        const uint32_t counts = rng();
        Run a = RunDestroy(first, second, counts, [&](cRZString *s, const char *t) { originalCtor(s, t); },
                           [&](DNAWeightedGene *g) { original(g); });
        const bool viaAdapter = i % 2 == 0;
        Run b = RunDestroy(first, second, counts, [](cRZString *s, const char *t) { ::new (s) cRZString(t); },
                           [viaAdapter](DNAWeightedGene *g) {
                               if (viaAdapter) nTSGenetics::DNAWeightedGeneAdapters::Destruct(g, nullptr);
                               else g->~DNAWeightedGene();
                           });
        const char *which = viaAdapter ? "the adapter" : "the destructor";
        ++ctx.cases;
        if (a.frees != b.frees || a.sizes != b.sizes)
            ctx.Fail("'%s' / '%s': %u frees by the original, %u by %s, or different buffers/order/sizes", first.c_str(),
                     second.c_str(), static_cast<unsigned>(a.frees.size()), static_cast<unsigned>(b.frees.size()), which);
        if (!vtpair::SameBytes(a.bytes.data(), b.bytes.data(), a.bytes.size()))
            ctx.Fail("'%s' / '%s': the record left behind differs (%s)", first.c_str(), second.c_str(), which);
    }
}
