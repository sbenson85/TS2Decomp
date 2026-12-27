// Two small classes of the COM directors (lane 261226i), whole, from their class factories:
//
// cPropertySetUint32XmlReader (src/gz/cPropertySetUint32XmlReader.h, class 0xaba06ef4): PropertySetXmlReader_Run.
//   Factory 0xb2a2d5, constructor 0xb29f03, destructor 0xb29fd8 (deleting 0xb2a04c), QueryInterface 0xb2a606 (+4: 0xb2a664),
//   Release 0xb2a6c9 (+4: 0xb2a6e0), StartElement 0xb2f7c3, EndElement 0xb2f4a3, CharacterData 0xb2f463, and the folded slots.
//   A reader of each side, made by its factory and called through its own tables, is given a property set of its own (the
//   word at +0xc: nothing in the image sets it) and the same random events: elements of every kind, known and not, nested
//   or not, attributes in any order, unknown and repeated ones, text in pieces, values that are numbers, nearly, or not at
//   all. After each one the answer, the attributes and the text kept and the whole set are compared.
//
// cTSDataImporterExporter (src/ts/cTSDataImporterExporter.h, class 0x4db5c310): DataImporterExporter_*.
//   Factory 0xcd7740, constructor 0xcd7590, destructor 0xcd75a0 (deleting 0xcd75b0), QueryInterface 0xcd79e0, ReadRecord
//   0xcd7870, Import 0xcd7770, Export 0xcd75d0, and the folded AddRef 0x148fb0 and Release 0x1be540. The segment, the persist
//   system, the class registry, the contexts and the containers are recording fakes (drawfx): every call with its arguments
//   and every reference count is compared.
//
// Narrowings (each also in the function's status row):
// - 0xb2f4a3 with a property element while the reader has no set crashes (0xb2f5c3 and 0xb2f695 call through it): it has one.
// - 0xb2a606 stores through a null out unchecked (0xb2a636, 0xb2a644): it always gets one.
#include "code_patch.h"
#include "difftest.h"
#include "fake_iface.h"
#include "fuzz_helpers.h"
#include "shape.h"
#include "ts_services_fixture.h" // AllocatorScope
#include "vt_pairs.h"

#include "gz/cGZPropertySet.h"
#include "gz/cPropertySetUint32XmlReader.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cITSDataContainer.h"
#include "ts/cTSDataImporterExporter.h"
#include "ts/cTSFamilyDataImportExportContext.h"

#include <array>
#include <cstring>
#include <iterator>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace {

using drawfx::Fake;
using drawfx::Note;
using drawfx::P;
using drawfx::Ret;
using Reader = cPropertySetUint32XmlReader;
using Exporter = cTSDataImporterExporter;

template <class T, uint32_t Offset> const void *OurTable()
{
    static T object;
    return reinterpret_cast<const void *>(uintptr_t(shape::Word(&object, Offset)));
}
const vtpair::Entry kPairs[] = {
    {"cPropertySetUint32XmlReader", Reader::kVTable, &OurTable<Reader, 0>},
    {"cPropertySetUint32XmlReader+4", Reader::kReaderVTable, &OurTable<Reader, 4>},
    {"cTSDataImporterExporter", Exporter::kVTable, &OurTable<Exporter, 0>},
};
REGISTER_VT_PAIRS(kPairs);

// The image's operator new and delete, for blocks either side may free. The class under test finds its block filled: what
// its constructor leaves out shows.
uint32_t gMadeSize; // of the first block asked for
void *__cdecl GameNew(size_t size)
{
    if (!gMadeSize) gMadeSize = uint32_t(size);
    return std::memset(::operator new(size), 0xc5, size);
}
void __cdecl GameDelete(void *block) { ::operator delete(block); }
void __cdecl GameDeleteSized(void *block, size_t) { ::operator delete(block); }
// The image's runtime is not initialised here. A char above 127 reaches its isdigit as a negative number: no digit.
int __cdecl GameIsdigit(int c) { return c >= '0' && c <= '9'; }
void *__cdecl GameMalloc(size_t size) { return std::malloc(size); }
void __cdecl GameFree(void *block) { std::free(block); }
struct GameHeap {
    shape::CodePatch make{0x824632, shape::CodeOf(&GameNew)};
    shape::CodePatch free{0x82540f, shape::CodeOf(&GameDelete)};
    shape::CodePatch freeSized{0x824624, shape::CodeOf(&GameDeleteSized)};
    shape::CodePatch cMalloc{0x8252b1, shape::CodeOf(&GameMalloc)}; // cRZVariant's arrays
    shape::CodePatch cFree{0x6c4b50, shape::CodeOf(&GameFree)};
    shape::CodePatch digit{0x8314c0, shape::CodeOf(&GameIsdigit)};
};

template <class R, class... A> R Slot(void *object, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(object))[slot]);
    return fn(object, a...);
}

// The side's factory: `size` is what it asked the image's operator new for (ours: the class's own size, checked by the
// compiler's sized delete below).
template <class F> F *Make(difftest::Context &ctx, bool ours, uint32_t rva, F *(__cdecl *create)(), uint32_t size)
{
    gMadeSize = 0;
    F *const made = ours ? create() : ctx.Original<F *(__cdecl *)()>(rva)();
    if (!made) ctx.Fail("0x%x: no object (ours %d)", rva, ours);
    if (!ours && gMadeSize != size) ctx.Fail("0x%x: the original allocates 0x%x bytes", rva, gMadeSize);
    return made;
}

// ==== cPropertySetUint32XmlReader ====

struct ByText {
    bool operator()(const cRZString &a, const cRZString &b) const { return a.mString < b.mString; }
};
using Attributes = std::map<cRZString, cRZString, ByText>;

using Lines = std::vector<std::string>;
std::string Text(const std::string &text)
{
    std::string out;
    for (const char c : text) {
        if (c >= ' ' && c < 0x7f) {
            out += c;
            continue;
        }
        char code[8];
        std::snprintf(code, sizeof code, "\\%02x", uint8_t(c));
        out += code;
    }
    return out;
}
template <class... A> std::string Format(const char *format, A... a)
{
    char line[256];
    std::snprintf(line, sizeof line, format, a...);
    return line;
}

std::string DumpValue(void *value)
{
    const uint32_t type = Slot<uint32_t>(value, 4), word = shape::Word(value, 4);
    if (type != gzany::kTypeString) return Format("%08x:%08x", type, word);
    return "'" + Text(reinterpret_cast<cIGZString *>(uintptr_t(word))->ToChar()) + "'";
}
std::string DumpReader(void *object, cGZPropertySetUint32 *set, bool ours)
{
    std::string out = Format("tables %d %d count %u set %d;",
                             vtpair::IsTableOf(shape::Word(object, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original, Reader::kVTable),
                             vtpair::IsTableOf(shape::Word(object, 4), ours ? vtpair::Side::Ours : vtpair::Side::Original, Reader::kReaderVTable),
                             shape::Word(object, 8), shape::Word(object, 0xc) == shape::P(set));
    const auto *const attributes = reinterpret_cast<const Attributes *>(static_cast<uint8_t *>(object) + 0x10);
    for (const auto &[name, value] : *attributes)
        out += Format(" %s(%u)=%s(%u)", Text(name.mString).c_str(), name.mRefCount, Text(value.mString).c_str(), value.mRefCount);
    const auto *const text = reinterpret_cast<const cRZString *>(static_cast<uint8_t *>(object) + 0x18);
    out += Format("; text '%s' (%u);", Text(text->mString).c_str(), text->mRefCount);
    if (!set) return out;
    uint32_t key = 0;
    void *value = nullptr;
    for (bool more = set->GetFirst(&key, &value); more; more = set->GetNext(&key, &value))
        out += Format(" %08x=", key) + DumpValue(value);
    return out;
}

const char *const kElements[] = {"PropertyStringString", "PropertyUint32String",  "PropertyUint32Uint32", "PropertyUint32Float32",
                                 "PropertyUint32String", "PropertyUint32Uint32",  "PropertyUint32Float32", "PropertyUint32",
                                 "PropertyUint32Uint32x", "propertyuint32uint32", "Properties", ""};
const char *const kNames[] = {"Name", "Value", "Name", "Value", "name", "value", "Type", "Names", "", "Valu"};
const char *const kValues[] = {"", "0", "7", "12", "4294967295", "4294967296", "0x1f", "0X20", "0x", "9abc", "1.5", "0.25", "3e2", "100000",
                               "-5", "+4", " 3", "abc", ".5", "Tuning", "tuning", "a longer text than fits in place", "\x80\x39", "\xb2", "x\xff"};
template <size_t N> const char *Pick(const char *const (&from)[N], std::mt19937 &rng) { return from[rng() % N]; }

} // namespace

// Covers 0xb2a2d5 0xb29f03 0xb29fd8 0xb2a04c 0xb2a606 0xb2a664 0xb2a6c9 0xb2a6e0 0xb2f7c3 0xb2f4a3 0xb2f463
DIFF_TEST(PropertySetXmlReader_Run, 0xb2a2d5)
{
    const GameHeap heap;
    uint32_t stored = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        ++ctx.cases;
        Lines lines[2];
        for (const bool ours : {false, true}) {
            Lines &out = lines[ours];
            std::mt19937 rng(seed * 2654435761u + 3);
            auto *const face = Make(ctx, ours, 0xb2a2d5, &Reader::Create, sizeof(Reader));
            if (!face) return;
            auto *const object = reinterpret_cast<uint8_t *>(face) - 4;
            out.push_back("made " + DumpReader(object, nullptr, ours));
            face->AddRef(); // the test's reference

            void *asked = nullptr;
            for (const uint32_t iid : {Reader::kContentHandlerIid, 1u, cIGZPropertySetUint32XmlReader::kIid, 0u, 0x4b6b9c9cu}) {
                void *const from = rng() % 2 ? static_cast<void *>(face) : object; // either face
                void *got = reinterpret_cast<void *>(uintptr_t(0x1234));
                const bool answered = Slot<bool>(from, 0, iid, &got);
                out.push_back(Format("query %08x: %d at %d", iid, answered, answered ? int(shape::P(got) - shape::P(object)) : int(shape::P(got))));
                if (!answered) continue;
                if (iid == Reader::kContentHandlerIid) asked = got;
                out.push_back(Format("release %u", Slot<uint32_t>(got, 2)));
            }
            auto *const handler = static_cast<cIGZExpatContentHandler *>(asked);

            auto *const set = new cGZPropertySetUint32;
            set->AddRef();
            set->AddRef(); // the reader's
            std::memcpy(object + 0xc, &set, sizeof set);

            for (unsigned event = 3 + rng() % 20; event; --event) {
                const char *const element = Pick(kElements, rng);
                switch (rng() % 8) {
                case 0:
                case 1:
                case 2: { // the attributes as expat gives them: a null-terminated list, its entries counted
                    const char *attributes[9] = {};
                    const uint32_t count = rng() % 5;
                    for (uint32_t i = 0; i < count; ++i) attributes[2 * i] = Pick(kNames, rng), attributes[2 * i + 1] = Pick(kValues, rng);
                    out.push_back(Format("start %d", handler->StartElement(element, attributes, 2 * count, 2 * count)));
                    break;
                }
                case 3:
                case 4: {
                    const char *const text = Pick(kValues, rng);
                    // 0xb2f473: the text to its end, whatever the length says.
                    out.push_back(Format("text %d", handler->CharacterData(text, rng() % (uint32_t(std::strlen(text)) + 1))));
                    break;
                }
                case 5:
                    out.push_back(Format("others %d %d %d %d %d %d %d", handler->StartCdataSection(), handler->EndCdataSection(),
                                         handler->UnidentifiedSlot8(1, 2), handler->UnidentifiedSlot9(1),
                                         handler->InternalParsedEntityDecl("a", "b"), handler->NotationDecl("a", "b", "c", "d"),
                                         face->UnidentifiedSlot3(1, 2)));
                    break;
                default: {
                    const bool answer = handler->EndElement(element);
                    refused += !answer;
                    out.push_back(Format("end %s: %d", element, answer));
                }
                }
                out.push_back(DumpReader(object, set, ours));
            }
            uint32_t key;
            void *value;
            stored += set->GetFirst(&key, &value);

            // The ends: the last reference's, from either face, and the deleting destructor's two.
            Slot<uint32_t>(object, 1);
            const uint32_t left = Slot<uint32_t>(face, 2);
            out.push_back(Format("release %u, %u left", left, shape::Word(object, 8)));
            const uint32_t end = rng() % 4;
            const uint32_t count = std::array{1u, 1u, 0u, 2u, 0xffffffffu}[rng() % 5]; // the reader goes at 1 only
            std::memcpy(object + 8, &count, sizeof count);
            shape::DeleteRecorder deletes;
            deletes.Begin();
            uint32_t answer = 0;
            if (end < 2) {
                answer = Slot<uint32_t>(end ? static_cast<void *>(face) : object, 2);
            } else {
                answer = Slot<uint32_t>(object, 12, end - 2) - shape::P(object);
            }
            deletes.End();
            const int last = deletes.Count() - 1;
            const bool freed = last >= 0 && deletes.Is(last, object, sizeof(Reader));
            out.push_back(Format("end %u with %08x: %u, freed %d, %u blocks, count %08x", end, count, answer, freed, unsigned(deletes.Count()), shape::Word(object, 8)));
            deletes.Release();
            if (end < 2 && !freed) Slot<void *>(object, 12, 0u); // still alive
            if (!freed) ::operator delete(object);
            out.push_back(Format("the set's count: %u", set->Release())); // the reader dropped its reference
        }
        for (size_t i = 0; i < lines[0].size() || i < lines[1].size(); ++i) {
            const std::string a = i < lines[0].size() ? lines[0][i] : "(nothing)", b = i < lines[1].size() ? lines[1][i] : "(nothing)";
            if (a != b) return ctx.Fail("seed %u, line %u:\n  original %s\n  ours     %s", seed, unsigned(i), a.c_str(), b.c_str());
        }
    }
    fuzz::RequireOccurred(ctx, "a set got a property", stored);
    fuzz::RequireOccurred(ctx, "a value was refused", refused);
}

// ==== cTSDataImporterExporter ====

namespace {

FAKE_IFACE(kSegment, 3);
FAKE_IFACE(kPackage, 5, {3, "GetPersistDBSegment", ""}, {4, "GetSegmentGroup", ""});
FAKE_IFACE(kDatabase, 21, {20, "TestForRecord", "W4", Ret::Byte});
FAKE_IFACE(kPersist, 17, {5, "GetResource", "W4uauu", Ret::Byte}, {16, "SaveResource", "aa", Ret::Byte});
FAKE_IFACE(kRegistry, 4, {3, "GetClassObject", "uua", Ret::Byte});
FAKE_IFACE(kContext, 22, {12, "QueryHeld", "ua", Ret::Byte}, {13, "SetHeld", "a"}, {15, "SetContextGroup", "u"},
           {19, "CopyObjects", "a"}, {20, "GetClassId", ""}, {21, "AsPersistResource", ""});
FAKE_IFACE(kResource, 5, {3, "GetKey", "a"}, {4, "SetKey", "W4", Ret::Byte});
FAKE_IFACE(kContainer, 6, {3, "CollectReferenced", "a", Ret::Byte}, {4, "Export", "a", Ret::Byte}, {5, "Import", "a", Ret::Byte});

constexpr uint32_t kPersistCell = 0x10faf6c;
constexpr uint32_t kSegmentIid = 0x3b2271bb, kContextIid = 0x6db5bf2e;
constexpr unsigned kContainers = 4;

struct World {
    Fake segment, package, database, persist, registry, context[2], resource[2], container[kContainers];
    std::vector<void *> objects; // the context's
    cGZPersistResourceKey key;
};
World gW;

cIGZCOM *__cdecl StandGZCOM()
{
    Note("GZCOM", 0u);
    return reinterpret_cast<cIGZCOM *>(&gW.registry);
}

// Hands out one of the contexts (value[0] - 1), or none.
uint32_t GiveContext(Fake &self, uint32_t out)
{
    if (!self.value[0]) return self.value[1];
    Fake &context = gW.context[self.value[0] - 1];
    ++context.refs;
    GiveOut(out, context);
    return self.value[1];
}

void Build(drawfx::Cells &cells, uint32_t seed)
{
    std::mt19937 rng(seed * 6007 + 11);
    const auto chance = [&](unsigned percent) { return rng() % 100 < percent; };
    gW.segment.Reset<kSegment>(1);
    gW.package.Reset<kPackage>(2);
    gW.database.Reset<kDatabase>(3);
    gW.persist.Reset<kPersist>(4);
    gW.registry.Reset<kRegistry>(5);
    if (chance(90)) gW.segment.AddFace(kSegmentIid, gW.package);
    gW.package.Returns(3, &gW.database);
    gW.package.Returns(4, rng());
    gW.database.Returns(20, chance(85));

    // What GetResource and GetClassObject answer, and what they hand out: the class registry's answer is not looked at, and
    // a refusal may leave an object behind.
    gW.persist.value[1] = chance(50);
    gW.persist.value[0] = gW.persist.value[1] || chance(25);
    gW.persist.On(5, [](Fake &self, const uint32_t *a) { return GiveContext(self, a[2]); });
    gW.persist.Returns(16, chance(60));
    gW.registry.value[1] = chance(50);
    gW.registry.value[0] = chance(75) ? 2 : 0;
    gW.registry.On(3, [](Fake &self, const uint32_t *a) { return GiveContext(self, a[2]); });

    gW.key = {rng(), rng(), rng(), rng()};
    for (unsigned i = 0; i < 2; ++i) {
        Fake &context = gW.context[i];
        context.Reset<kContext>(10 + i);
        gW.resource[i].Reset<kResource>(20 + i);
        gW.resource[i].On(3, [](Fake &, const uint32_t *a) {
            std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &gW.key, sizeof gW.key);
            return a[0];
        });
        gW.resource[i].Returns(4, chance(50));
        if (chance(80)) context.AddFace(0x77, gW.package);
        context.value[0] = chance(75); // whether it holds a segment
        context.On(12, [](Fake &self, const uint32_t *a) {
            if (!self.value[0] || a[0] != kSegmentIid) return 0u;
            ++gW.package.refs;
            GiveOut(a[1], gW.package);
            return 1u;
        });
        context.On(19, [](Fake &, const uint32_t *a) {
            auto *const out = reinterpret_cast<ServicePointerVector *>(uintptr_t(a[0]));
            Note("empty", uint32_t(out->empty()));
            for (void *const object : gW.objects) out->push_back(object);
            return 0u;
        });
        context.Returns(20, rng());
        context.Returns(21, &gW.resource[i]);
    }
    const bool allSucceed = chance(50);
    for (unsigned i = 0; i < kContainers; ++i) {
        Fake &container = gW.container[i];
        container.Reset<kContainer>(30 + i);
        container.value[0] = rng() % 3; // how often it collects something
        container.On(3, [](Fake &self, const uint32_t *) { return self.value[0] ? uint32_t(self.value[0]-- != 0) : 0u; });
        container.Returns(4, allSucceed || chance(60));
        container.Returns(5, allSucceed || chance(60));
    }
    {
        difftest::NotCounted bookkeeping;
        gW.objects.clear();
        for (unsigned n = rng() % 6; n; --n) gW.objects.push_back(chance(20) ? nullptr : &gW.container[rng() % kContainers]);
    }
    cells.Set(kPersistCell, chance(85) ? static_cast<const void *>(&gW.persist) : nullptr);
    cells.Set(0x10c9378, 0u); // no framework to ask for the service
}

void NoteCounts()
{
    for (const Fake *const fake : {&gW.segment, &gW.package, &gW.database, &gW.persist, &gW.registry, &gW.context[0], &gW.context[1],
                                   &gW.resource[0], &gW.resource[1]})
        Note("references", {fake->id, uint32_t(fake->refs)});
}

template <class Run> void Compare(difftest::Context &ctx, const char *what, uint32_t seeds, Run &&run)
{
    const GameHeap heap;
    const svcfx::AllocatorScope allocator;
    const shape::StandIn registry{0x1ae18d, &GZCOM, &StandGZCOM};
    drawfx::Cells cells;
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        const auto side = [&](bool ours) {
            return drawfx::Side([&] { Build(cells, seed); }, [&] {
                std::mt19937 rng(seed);
                cITSDataImporterExporter *const object = Make(ctx, ours, 0xcd7740, &Exporter::Create, sizeof(Exporter));
                if (!object) return;
                Note("made", {uint32_t(vtpair::IsTableOf(shape::Word(object, 0), ours ? vtpair::Side::Ours : vtpair::Side::Original,
                                                         Exporter::kVTable)),
                              shape::Word(object, 4)});
                run(object, rng);
                NoteCounts();
            });
        };
        const auto original = side(false), ours = side(true);
        std::vector<std::string> errors = original.second;
        errors.insert(errors.end(), ours.second.begin(), ours.second.end());
        drawfx::Same(ctx, original.first, ours.first, what, seed, errors);
        if (!ctx.failures.empty()) return;
    }
}

cITSDataImportExportContext *Context(unsigned i) { return reinterpret_cast<cITSDataImportExportContext *>(&gW.context[i]); }

} // namespace

// Covers 0xcd7740 0xcd7590 0xcd75a0 0xcd75b0 0xcd79e0 0x148fb0 0x1be540
DIFF_TEST(DataImporterExporter_Lifetime, 0xcd7740)
{
    Compare(ctx, "lifetime", 200, [&](cITSDataImporterExporter *object, std::mt19937 &rng) {
        for (const uint32_t iid : {1u, Exporter::kIid, 0u, 2u, kContextIid}) {
            void *out = reinterpret_cast<void *>(uintptr_t(0x1234));
            const bool answered = object->QueryInterface(iid, &out);
            Note("query", {iid, answered, answered ? uint32_t(out == object) : P(out), shape::Word(object, 4)});
            Note("query for nothing", {iid, object->QueryInterface(iid, nullptr), shape::Word(object, 4)});
        }
        Note("counted", {object->AddRef(), object->Release(), object->Release()});
        // Any count: at 1 and 0 the object goes, its count left alone.
        const int32_t counts[] = {1, 2, 0, -1, 3, INT32_MIN};
        const int32_t count = counts[rng() % std::size(counts)];
        std::memcpy(reinterpret_cast<uint8_t *>(object) + 4, &count, sizeof count);
        shape::DeleteRecorder deletes;
        deletes.Begin();
        const uint32_t end = rng() % 4;
        const uint32_t answer = end < 2 ? object->Release() : Slot<uint32_t>(object, 6, end - 2) - P(object);
        deletes.End();
        const bool freed = deletes.Is(0, object, sizeof(Exporter));
        Note("end", {end, uint32_t(count), answer, freed, uint32_t(deletes.Count()), shape::Word(object, 4)});
        deletes.Release();
        if (!freed) ::operator delete(object);
    });
}

DIFF_TEST(DataImporterExporter_ReadRecord, 0xcd7870)
{
    uint32_t read = 0;
    Compare(ctx, "ReadRecord", 2000, [&](cITSDataImporterExporter *object, std::mt19937 &rng) {
        auto *const segment = rng() % 12 ? reinterpret_cast<cIGZUnknown *>(&gW.segment) : nullptr;
        void *out = nullptr;
        const uint32_t classId = rng();
        const bool answer = object->ReadRecord(segment, classId, rng() % 8 ? 0x77 : 0x78, &out);
        Note("read", {answer, drawfx::Ptr(out)});
        read += answer;
        ::operator delete(object);
    });
    fuzz::RequireOccurred(ctx, "a context was read", read);
}

DIFF_TEST(DataImporterExporter_Import, 0xcd7770)
{
    uint32_t succeeded = 0;
    Compare(ctx, "Import", 1000, [&](cITSDataImporterExporter *object, std::mt19937 &rng) {
        const bool answer = object->Import(rng() % 12 ? Context(rng() % 2) : nullptr);
        Note("imported", answer);
        succeeded += answer;
        ::operator delete(object);
    });
    fuzz::RequireOccurred(ctx, "an import succeeded", succeeded);
}

DIFF_TEST(DataImporterExporter_Export, 0xcd75d0)
{
    uint32_t succeeded = 0;
    Compare(ctx, "Export", 3000, [&](cITSDataImporterExporter *object, std::mt19937 &rng) {
        const bool answer = object->Export(rng() % 12 ? Context(rng() % 2) : nullptr);
        Note("exported", answer);
        succeeded += answer;
        ::operator delete(object);
    });
    fuzz::RequireOccurred(ctx, "an export succeeded", succeeded);
}
