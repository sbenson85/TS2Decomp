// The HTML window's tag table, tag sets and the hash of the names (src/gz/HTMLTags.size.cpp).
//
// Each filler runs on empty statics, once and once more on what the first run left (the constructor of the first page,
// 0x97e22f, calls them once; a second run must change nothing), and what they hold is compared in the order the
// containers hold it.
#include "gz_html_fixture.h"

using namespace htmlfx;

namespace {

std::string DescribeTable()
{
    std::string out;
    for (const Tag &tag : Tags()) out += Quoted(tag.name.mString) + "=" + std::to_string(tag.id) + " ";
    return out + "| buckets " + std::to_string(Tags().bucket_count());
}

std::string DescribeSet(const TagSet &set)
{
    std::string out;
    for (const int32_t tag : set) out += std::to_string(tag) + " ";
    return out + "| ";
}

std::string DescribeSets()
{
    std::string out;
    for (TagSet *const *set = AllSets(); *set; ++set) out += DescribeSet(**set);
    return out;
}

void CompareFills(difftest::Context &ctx, void(__cdecl *original)(), void(__cdecl *ours)(), std::string (*describe)())
{
    std::string seen[2][2];
    long long blocks[2];
    for (int side = 0; side < 2; ++side) {
        difftest::AllocationCounter counter;
        {
            TagStatics statics(ctx);
            for (std::string &state : seen[side]) {
                (side ? ours : original)();
                difftest::NotCounted quiet;
                state = describe();
            }
        }
        blocks[side] = counter.Blocks();
    }
    ctx.cases = 2;
    for (int run = 0; run < 2; ++run) {
        if (seen[0][run] != seen[1][run]) ctx.Fail("run %d: original %.200s, ours %.200s", run, seen[0][run].c_str(), seen[1][run].c_str());
    }
    if (seen[0][0].size() < 200) ctx.Fail("the original filled nothing: %s", seen[0][0].c_str());
    if (blocks[0] != blocks[1]) ctx.Fail("blocks left: original %lld, ours %lld", blocks[0], blocks[1]);
}

} // namespace

DIFF_TEST(HTMLTags_FillTagTable, 0x981512)
{
    CompareFills(ctx, ctx.Original<void(__cdecl *)()>(0x981512), &FillTagTable, &DescribeTable);
}

DIFF_TEST(HTMLTags_FillTagSets, 0x97e81d)
{
    CompareFills(ctx, ctx.Original<void(__cdecl *)()>(0x97e81d), &FillTagSets, &DescribeSets);
}

DIFF_TEST(HTMLTags_AddTags, 0x97e7e9)
{
    const auto original = ctx.Original<void(__cdecl *)(TagSet &, const TagSet &)>(0x97e7e9);
    std::mt19937 rng(0x97e7e9);
    for (int i = 0; i < 2000; ++i) {
        TagSet to, from;
        for (uint32_t n = rng() % 6; n; --n) to.insert(static_cast<int32_t>(rng() % 12) - 2);
        for (uint32_t n = rng() % 6; n; --n) from.insert(static_cast<int32_t>(rng() % 12) - 2);
        TagSet to2 = to;
        const TagSet from2 = from;
        original(to, from);
        AddTags(to2, from2);
        ++ctx.cases;
        if (to != to2 || from != from2) ctx.Fail("case %d: %s vs %s", i, DescribeSet(to).c_str(), DescribeSet(to2).c_str());
    }
}

DIFF_TEST(HTMLTags_NameHash, 0x97e5ab)
{
    const auto original = ctx.Original<size_t(__thiscall *)(const void *, const cRZString &)>(0x97e5ab);
    std::mt19937 rng(0x97e5ab);
    for (int i = 0; i < 5000; ++i) {
        cRZString name;
        for (uint32_t n = rng() % 24; n; --n) name.mString += static_cast<char>(rng()); // any byte: they are added signed
        const size_t a = original(nullptr, name);
        const size_t b = NameHash()(name);
        ++ctx.cases;
        if (a != b) ctx.Fail("%s: %x vs %x", Quoted(name.mString).c_str(), a, b);
    }
}
