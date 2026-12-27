// Differential test of cGZExpatTester (src/gz/cGZExpatTester.h): made by either side's factory, asked for its interfaces
// through each of its six faces, called back in every way, released. The callbacks have no effect to compare but the strings
// they copy: seen as allocations, for texts too long for a string's own room.
// Covers: 0x1ab28e, 0x1ab1d0, 0x1ac1d1, 0x1ac25a, 0x1ac165, 0x1ac0ad, 0x1ac085, 0x1ac115, 0x1ac0d7, 0x1ab200,
//   0x1ab24c (deleting).
#include "difftest.h"
#include "free_recorder.h"
#include "gz/cGZExpatTester.h"
#include "vt_pairs.h"

#include <new>

namespace {

const vtpair::Entry kPairs[] = {
    {"cGZExpatTester", cGZExpatTester::kVTable, &cGZExpatTester::OwnVTable},
    {"cGZExpatTester comment", cGZExpatTester::kCommentVTable, &cGZExpatTester::OwnCommentVTable},
    {"cGZExpatTester default", cGZExpatTester::kDefaultVTable, &cGZExpatTester::OwnDefaultVTable},
    {"cGZExpatTester DTD", cGZExpatTester::kDtdVTable, &cGZExpatTester::OwnDtdVTable},
    {"cGZExpatTester external entity", cGZExpatTester::kExternalEntityVTable, &cGZExpatTester::OwnExternalEntityVTable},
    {"cGZExpatTester processing instruction", cGZExpatTester::kProcessingInstructionVTable,
     &cGZExpatTester::OwnProcessingInstructionVTable},
};
REGISTER_VT_PAIRS(kPairs);

struct Face {
    uint32_t offset, table;
};
constexpr Face kFaces[] = {
    {0, cGZExpatTester::kVTable},          {4, cGZExpatTester::kCommentVTable},           {8, cGZExpatTester::kDefaultVTable},
    {0xc, cGZExpatTester::kDtdVTable},     {0x10, cGZExpatTester::kExternalEntityVTable}, {0x14, cGZExpatTester::kProcessingInstructionVTable},
};
struct Known {
    uint32_t iid, offset;
};
constexpr Known kKnown[] = {
    {1, 0}, {0x4b6b9c9b, 0}, {0x6b6b9ca9, 4}, {0x6b6b9ca6, 8}, {0x4b6b9ca3, 0xc}, {0x4b6b9c9f, 0x10}, {0x6b6b9cad, 0x14},
};
constexpr uint32_t kUnknown[] = {0, 2, 0x4b6b9c9a, 0x6b6b9cac, 0x6b6b9cae, 0x6b6b01cd, 0xffffffff};

// A tester of one side, called through its tables.
struct Tester {
    uint8_t *object;

    template <class R, class... Args> R Call(uint32_t face, unsigned slot, Args... args) const
    {
        void *const self = object + face;
        return reinterpret_cast<R(__thiscall *)(void *, Args...)>((*static_cast<void ***>(self))[slot])(self, args...);
    }
    uint32_t Count() const { return vtpair::WordAt(object, 0x18); }
};

} // namespace

DIFF_TEST(ExpatTester_Run, 0x1ac165)
{
    using Create = cIGZExpatContentHandler *(__cdecl *)();
    const char *const text = "a text that is longer than sixteen characters";
    const char *attributes[] = {text, text, "second", text, "third", "", nullptr};
    const char *noAttributes[] = {nullptr};

    for (const bool ours : {false, true}) {
        ++ctx.cases;
        const auto expect = [&](bool good, const char *what) {
            if (!good) ctx.Fail("%s: %s", ours ? "ours" : "the original", what);
        };
        difftest::AllocationCounter heap;
        const auto make = [&] {
            return Tester{reinterpret_cast<uint8_t *>(ours ? cGZExpatTester::Create() : ctx.Original<Create>(0x1ab28e)())};
        };
        const Tester tester = make();
        expect(tester.Count() == 0, "a new tester is counted");
        for (const Face &face : kFaces)
            expect(vtpair::IsTableOf(vtpair::WordAt(tester.object, face.offset),
                                     ours ? vtpair::Side::Ours : vtpair::Side::Original, face.table),
                   "a face has another table");

        uint32_t references = 0;
        for (const Face &face : kFaces) {
            for (const Known &known : kKnown) {
                void *out = nullptr;
                expect(tester.Call<bool>(face.offset, 0, known.iid, &out), "an interface is not known");
                expect(out == tester.object + known.offset, "an interface is another face");
                expect(tester.Count() == ++references, "a found interface is not counted");
            }
            for (const uint32_t iid : kUnknown) {
                void *out = &references;
                expect(!tester.Call<bool>(face.offset, 0, iid, &out), "an unknown interface was found");
                expect(out == &references && tester.Count() == references, "an unknown interface left a trace");
            }
            expect(tester.Call<uint32_t>(face.offset, 1) == ++references, "AddRef's answer");
            expect(tester.Call<uint32_t>(face.offset, 2) == --references, "Release's answer");
            expect(tester.Count() == references, "Release's count");
        }

        // The callbacks: all true, nothing left behind.
        const auto copies = [&](const char *what, size_t expected, auto &&call) {
            const size_t before = heap.Allocations();
            expect(call(), what);
            if (heap.Allocations() - before != expected)
                ctx.Fail("%s: %s allocates %zu times, not %zu", ours ? "ours" : "the original", what,
                         heap.Allocations() - before, expected);
        };
        copies("StartElement", 3, [&] { return tester.Call<bool>(0, 3, text, &attributes[0], 3u, 1u); });
        copies("StartElement without attributes", 0, [&] { return tester.Call<bool>(0, 3, text, &noAttributes[0], 0u, 0u); });
        copies("StartElement with null", 0,
               [&] { return tester.Call<bool>(0, 3, text, static_cast<const char **>(nullptr), 0u, 0u); });
        copies("EndElement", 1, [&] { return tester.Call<bool>(0, 4, text); });
        copies("CharacterData", 0, [&] { return tester.Call<bool>(0, 5, " a\xe9 1", 5u); });
        copies("CharacterData of nothing", 0, [&] { return tester.Call<bool>(0, 5, static_cast<const char *>(nullptr), 0u); });
        copies("StartCdataSection", 0, [&] { return tester.Call<bool>(0, 6); });
        copies("EndCdataSection", 0, [&] { return tester.Call<bool>(0, 7); });
        copies("slot 8", 0, [&] { return tester.Call<bool>(0, 8, 1u, 2u); });
        copies("slot 9", 0, [&] { return tester.Call<bool>(0, 9, 1u); });
        copies("InternalParsedEntityDecl", 2, [&] { return tester.Call<bool>(0, 10, text, text); });
        copies("InternalParsedEntityDecl's name", 1, [&] { return tester.Call<bool>(0, 10, text, ""); });
        copies("InternalParsedEntityDecl's text", 1, [&] { return tester.Call<bool>(0, 10, "", text); });
        copies("NotationDecl", 0, [&] { return tester.Call<bool>(0, 11, text, text, text, text); });
        copies("slot 13", 0, [&] { return tester.Call<bool>(0, 13, 1u, 2u, 3u); });
        copies("Comment", 1, [&] { return tester.Call<bool>(4, 3, text); });
        copies("Default", 1, [&] { return tester.Call<bool>(8, 3, text, 30u); });
        copies("Default of a few", 0, [&] { return tester.Call<bool>(8, 3, text, 3u); });
        copies("UnparsedEntityDecl", 0, [&] { return tester.Call<bool>(0xc, 3, text, text, text, text, text); });
        copies("the external entity reference", 0, [&] { return tester.Call<bool>(0x10, 3, 1u, 2u, 3u, 4u, 5u); });
        copies("ProcessingInstruction", 0, [&] { return tester.Call<bool>(0x14, 3, text, text); });
        expect(heap.Blocks() == 1, "a callback leaked");
        expect(tester.Count() == references, "a callback counted");

        while (references > 1) expect(tester.Call<uint32_t>(0, 2) == --references, "Release's answer");
        expect(heap.Blocks() == 1, "gone too early");
        expect(tester.Call<uint32_t>(0x14, 2) == 0, "the last Release's answer");
        expect(heap.Blocks() == 0, "the last Release does not delete it");

        // Never counted: the first Release deletes it. And the destructor, with and without the delete.
        expect(make().Call<uint32_t>(0, 2) == 0 && heap.Blocks() == 0, "an uncounted one's Release");
        const Tester destroyed = make();
        expect(destroyed.Call<void *>(0, 12, 0u) == destroyed.object && heap.Blocks() == 1, "the destructor alone deletes");
        ::operator delete(static_cast<void *>(destroyed.object));
        make().Call<void *>(0, 12, 1u);
        expect(heap.Blocks() == 0, "the deleting destructor does not delete");
    }
}
