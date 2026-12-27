// Differential tests for the material script's definition, attribute and program commands (lane 261129e;
// src/gz/MaterialDefinitionCommands.cpp): the Execute bodies of setDefinition, addParam, attribute, attributes, preCreate,
// shaderFragment and bindConstants, and the attributes block's SetContext, each run on the same world through the image's
// body and ours. Their other slots (both tables) are in gz_material_parser_commands.cpp (MaterialParserCommands_Slots).
// The world: tests/gz_material_commands.h.
//
// What the commands do is call the material definition (SetMaterialType, SetProperty), the attributes object (FindAttribute,
// AddAttribute, SetName and the group walk), the shader, the framework's GetClassObject, the shader programs manager
// (AddFragment) and the pass's constant binder (the binding's 0x20 bytes); the fakes log each call with its arguments, the
// order of the calls, the throws and their texts are compared, and so is the state after (the vectors preCreate fills are
// rebuilt before each side and read after). The argument list's switches are answered from queues by name (a name is
// hashed by its text: the original names a switch with the image's string, ours with its own literal).
//
// Narrowings (written down: a throw's path is run by both sides, but a state the game never reaches is not):
//  - preCreate's light type is checked by neither side (ORIGINAL-BUG in the source); the name table here holds types 0 to 12
//    only, the set's 13 words.
//  - A material attributes object is always present where the attribute and attributes lines run (the block makes it).
#include "gz_material_commands.h"

#include "gz/MaterialDefinitionCommands.h"
#include "sg/cMaterialAttributes.h"

#include <array>
#include <deque>
#include <memory>

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);
using SetContextFn = void(__thiscall *)(void *, void *, void *);

uint32_t TextHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

// ---- the argument list's switches, by name, from queues ---------------------------------------------------------------

struct SwitchItem {
    const char *const *values;
    uint32_t count;
    uint32_t flag;
};
struct SwitchQueue {
    uint32_t hash;
    std::vector<SwitchItem> items;
    size_t next = 0;
};
std::vector<SwitchQueue> gQueues;
std::deque<std::array<const char *, 8>> gPool;

SwitchQueue *FindQueue(const char *name)
{
    const uint32_t h = TextHash(name);
    for (auto &q : gQueues)
        if (q.hash == h) return &q;
    return nullptr;
}
void AddItem(const char *name, SwitchItem item)
{
    const uint32_t h = TextHash(name);
    for (auto &q : gQueues)
        if (q.hash == h) {
            q.items.push_back(item);
            return;
        }
    gQueues.push_back({h, {item}, 0});
}
const char *const *Values(std::initializer_list<const char *> texts)
{
    gPool.emplace_back();
    size_t i = 0;
    for (const char *t : texts) gPool.back()[i++] = t;
    return gPool.back().data();
}

// TakeSwitch (1): the next item's flag.
uint32_t __fastcall ArgsTakeSwitchQ(void *self, void *, const char *name)
{
    Record(self, 1, TextHash(name));
    SwitchQueue *q = FindQueue(name);
    if (q && q->next < q->items.size()) return q->items[q->next++].flag;
    return 0;
}
// TakeSwitchArguments (2): the next item's values and count.
const char *const *__fastcall ArgsTakeSwitchArgsQ(void *self, void *, const char *name, uint32_t *count, uint32_t least, uint32_t most)
{
    Record(self, 2, TextHash(name), Arg(count), least, most);
    SwitchQueue *q = FindQueue(name);
    if (q && q->next < q->items.size()) {
        const SwitchItem &it = q->items[q->next++];
        if (count) *count = it.count;
        return it.values;
    }
    if (count) *count = 0;
    return nullptr;
}
// TakeSwitchArgumentsExactly (3): the next item's values.
const char *const *__fastcall ArgsTakeSwitchExactlyQ(void *self, void *, const char *name, uint32_t n)
{
    Record(self, 3, TextHash(name), n);
    SwitchQueue *q = FindQueue(name);
    if (q && q->next < q->items.size()) return q->items[q->next++].values;
    return nullptr;
}
// HasSwitch (12): an item remains.
uint32_t __fastcall ArgsHasSwitchQ(void *self, void *, const char *name)
{
    Record(self, 12, TextHash(name));
    SwitchQueue *q = FindQueue(name);
    return q && q->next < q->items.size() ? 1u : 0u;
}

// ---- the parser face: the evaluations -----------------------------------------------------------------------------------

alignas(8) uint8_t gTable[0x20];
void *__fastcall FaceGetFunctions(void *self, void *)
{
    Record(self, 23);
    return gTable;
}

std::vector<uint32_t> gUints;
size_t gUintIndex;
std::vector<float> gFloats;
size_t gFloatIndex;
uint32_t __fastcall FaceEvalUint(void *self, void *, const char *text)
{
    Record(self, 33, TextHash(text));
    return gUints.empty() ? 0 : gUints[gUintIndex++ % gUints.size()];
}
float NextFloat() { return gFloats.empty() ? 0.0f : gFloats[gFloatIndex++ % gFloats.size()]; }
float __fastcall FaceEvalFloat(void *self, void *, const char *text)
{
    Record(self, 31, TextHash(text));
    return NextFloat();
}
template <int S, int N> float *__fastcall FaceEvalVector(void *self, void *, float *out, const char *text, uint32_t least)
{
    Record(self, S, Arg(out), TextHash(text), least);
    for (int i = 0; i < N; ++i) out[i] = NextFloat();
    return out;
}

// ---- the material attributes object (kOther) --------------------------------------------------------------------------

struct Attr {
    const char *name;
    uint32_t width;
    uint32_t position;
};
struct Group {
    uint32_t key;
    std::vector<Attr> attrs;
};
std::vector<Group> gGroups;
const char *gFindName = nullptr; // what FindAttribute finds (null: nothing)

const Group *GroupOf(uint32_t key)
{
    for (const auto &g : gGroups)
        if (g.key == key) return &g;
    return nullptr;
}
uint32_t __fastcall AttrsGroupCount(void *self, void *)
{
    Record(self, 7);
    return static_cast<uint32_t>(gGroups.size());
}
uint32_t __fastcall AttrsGroupKey(void *self, void *, uint32_t n)
{
    Record(self, 8, n);
    return n < gGroups.size() ? gGroups[n].key : 0;
}
uint32_t __fastcall AttrsCount(void *self, void *, uint32_t key)
{
    Record(self, 9, key);
    const Group *g = GroupOf(key);
    return g ? static_cast<uint32_t>(g->attrs.size()) : 0;
}
sg::AttributeRef *__fastcall AttrsFind(void *self, void *, sg::AttributeRef *out, const char *name, uint32_t key)
{
    Record(self, 12, Arg(out), TextHash(name), key);
    out->mName = gFindName;
    out->mIndex = 3;
    out->mWidth = 4;
    out->mPosition = 5;
    return out;
}
sg::AttributeRef *__fastcall AttrsGet(void *self, void *, sg::AttributeRef *out, uint32_t index, uint32_t key)
{
    Record(self, 13, Arg(out), index, key);
    const Group *g = GroupOf(key);
    if (g && index < g->attrs.size()) {
        out->mName = g->attrs[index].name;
        out->mIndex = index;
        out->mWidth = g->attrs[index].width;
        out->mPosition = g->attrs[index].position;
    } else {
        *out = {};
    }
    return out;
}
// AddAttribute (4: name, source): what the source says (its slots 3 to 6: group key, size, width, the data).
uint32_t __fastcall AttrsAdd(void *self, void *, const char *name, void *source)
{
    const uint32_t r = Record(self, 4, TextHash(name));
    void **vt = *static_cast<void ***>(source);
    const uint32_t key = reinterpret_cast<uint32_t(__thiscall *)(void *)>(vt[3])(source);
    const uint32_t size = reinterpret_cast<uint32_t(__thiscall *)(void *)>(vt[4])(source);
    const uint32_t width = reinterpret_cast<uint32_t(__thiscall *)(void *)>(vt[5])(source);
    uint8_t data[64] = {};
    if (size <= sizeof(data)) reinterpret_cast<void(__thiscall *)(void *, void *)>(vt[6])(source, data);
    // The copy is an event (its vtable word first): ours builds our class's table, a vtable pair (tests/vt_pairs.cpp).
    if (size >= 4 && size <= sizeof(data)) {
        uint32_t table;
        std::memcpy(&table, data, 4);
        table = vtpair::ToGame(table);
        std::memcpy(data, &table, 4);
    }
    ExtraWord(key);
    ExtraWord(size);
    ExtraWord(width);
    ExtraBytes(data, size <= sizeof(data) ? size : 0);
    return r;
}

// The binder's AddConstant (slot 14): the binding's 0x20 bytes.
uint32_t __fastcall BinderAdd(void *self, void *, const void *binding)
{
    const uint32_t r = Record(self, 14, Arg(binding));
    ExtraBytes(binding, 0x20);
    return r;
}

// ---- the name tables -----------------------------------------------------------------------------------------------------

// The three tables these commands look names up in (light types 0x10f69d8, binding sources 0x10f6b1c, constant types
// 0x10f6b28; unset in the harness's image), each with the same names (of increasing length: the table order) and its own
// values. Put back after.
const char *const kHits[] = {"x", "17", "100%", "alpha", "set up", "ThE end", "gSampler"};
const char *const kMisses[] = {"", "3", "a\\b"};
struct DefinitionTables {
    difftest::Context &ctx;
    static constexpr int kCount = 3;
    uint8_t saved[kCount][sizeof(std::vector<cp::EnumEntry>)];
    static uint32_t Table(int k)
    {
        static const uint32_t kRvas[kCount] = {0x10f69d8, 0x10f6b1c, 0x10f6b28};
        return kRvas[k];
    }
    explicit DefinitionTables(difftest::Context &c) : ctx(c)
    {
        // The light types: 0 to 12, three below the first "other" type (4), one on each side of it, and the last.
        static const int32_t kValues[kCount][7] = {
            {0, 3, 4, 7, 12, 5, 1},
            {0x18, 0xe, 0x19, 0x100, -1, 0x17, 2}, // 0x100 and -1 only fit the byte by truncation
            {0, 1, 2, 3, -1, 0, 2},
        };
        for (int k = 0; k < kCount; ++k) {
            std::vector<cp::EnumEntry> entries;
            for (size_t i = 0; i < std::size(kHits); ++i) entries.push_back({kHits[i], kValues[k][i]});
            std::memcpy(saved[k], ctx.image.At(Table(k)), sizeof(saved[k]));
            new (ctx.image.At(Table(k))) std::vector<cp::EnumEntry>(std::move(entries));
        }
    }
    ~DefinitionTables()
    {
        for (int k = 0; k < kCount; ++k) {
            using V = std::vector<cp::EnumEntry>;
            ctx.image.At<V>(Table(k))->~V();
            std::memcpy(ctx.image.At(Table(k)), saved[k], sizeof(saved[k]));
        }
    }
    DefinitionTables(const DefinitionTables &) = delete;
    DefinitionTables &operator=(const DefinitionTables &) = delete;
};

const char *Name(std::mt19937 &gen) { return gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kHits[gen() % std::size(kHits)]; }

// ---- the common world ----------------------------------------------------------------------------------------------------

struct Case {
    World &w;
    std::mt19937 &gen;
};

// A block depth: `usual` mostly; the edges around the depths the commands test, 0, -1, and a word.
int32_t Depth(std::mt19937 &gen, std::initializer_list<int32_t> usual)
{
    switch (gen() % 8) {
    case 0: return 0;
    case 1: return 1 + int32_t(gen() % 5);
    case 2: return gen() % 2 ? -1 : int32_t(gen());
    default: return *(usual.begin() + gen() % usual.size());
    }
}

// A plain std::vector<uint32_t> in the state (first, last, end), rebuilt with `init` of `capacity` before each side's run
// and read after (size, capacity, the block kept or not when the capacity is the same, the elements).
struct RawVec {
    size_t offset;
    std::vector<uint32_t> init;
    size_t capacity = 0;
    uint32_t *block = nullptr;
};
void Plant(World &w, RawVec &v)
{
    v.block = v.capacity ? std::allocator<uint32_t>().allocate(v.capacity) : nullptr;
    for (size_t i = 0; i < v.init.size(); ++i) v.block[i] = v.init[i];
    w.Put(v.offset, reinterpret_cast<uint32_t>(v.block));
    w.Put(v.offset + 4, reinterpret_cast<uint32_t>(v.block + v.init.size()));
    w.Put(v.offset + 8, reinterpret_cast<uint32_t>(v.block + v.capacity));
}
void Capture(World &w, RawVec &v)
{
    auto *b = *reinterpret_cast<uint32_t **>(w.state + v.offset);
    auto *e = *reinterpret_cast<uint32_t **>(w.state + v.offset + 4);
    auto *c = *reinterpret_cast<uint32_t **>(w.state + v.offset + 8);
    ExtraWord(static_cast<uint32_t>(e - b));
    ExtraWord(static_cast<uint32_t>(c - b));
    ExtraWord(static_cast<size_t>(c - b) == v.capacity ? b == v.block : 2); // another capacity: the address says nothing
    ExtraBytes(b, static_cast<size_t>(e - b) * 4);
    if (b) std::allocator<uint32_t>().deallocate(b, static_cast<size_t>(c - b));
    std::memset(w.state + v.offset, 0, 12);
}

// Runs one Execute of `C` (a plain command, or a block when `block`) on a fresh world per case.
template <class C, class Setup> void DefinitionTest(difftest::Context &ctx, uint32_t rva, int cases, bool block, Setup setup)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    Stands stands;
    ProgramStands programStands;
    DefinitionTables tables(ctx);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        if (block)
            w.AsBlock();
        else
            *reinterpret_cast<void **>(w.cmd + 0xc) = w.state;
        w.SaneFields();
        w.PutObject(0x1d8, kDefinition, false);
        w.PutObject(0x1fc, kShader, false);
        w.PutObject(0x1dc, kOther, false);
        w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitchQ);
        w.argsVt.slots[2] = reinterpret_cast<void *>(&ArgsTakeSwitchArgsQ);
        w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsTakeSwitchExactlyQ);
        w.argsVt.slots[12] = reinterpret_cast<void *>(&ArgsHasSwitchQ);
        w.faceVt.slots[23] = reinterpret_cast<void *>(&FaceGetFunctions);
        w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.faceVt.slots[34] = reinterpret_cast<void *>(&FaceEvalVector<34, 2>);
        w.faceVt.slots[35] = reinterpret_cast<void *>(&FaceEvalVector<35, 3>);
        w.faceVt.slots[36] = reinterpret_cast<void *>(&FaceEvalVector<36, 4>);
        FakeVTable &attributes = w.kindVt[kOther];
        attributes.Set<3>(1);
        attributes.slots[4] = reinterpret_cast<void *>(&AttrsAdd);
        attributes.slots[7] = reinterpret_cast<void *>(&AttrsGroupCount);
        attributes.slots[8] = reinterpret_cast<void *>(&AttrsGroupKey);
        attributes.slots[9] = reinterpret_cast<void *>(&AttrsCount);
        attributes.slots[12] = reinterpret_cast<void *>(&AttrsFind);
        attributes.slots[13] = reinterpret_cast<void *>(&AttrsGet);
        w.kindVt[kBinder].slots[14] = reinterpret_cast<void *>(&BinderAdd);
        w.compilerVt.Set<8>(1); // AddFragment(name)
        gQueues.clear();
        gPool.clear();
        gGroups.clear();
        gFindName = nullptr;
        gUints.assign({0, 1, 2});
        gFloats.assign({0.0f, 1.5f});
        gFoundOut = &w.objects[kBinder][0];
        gClassObject = &w.objects[kBinder][1];
        gClassObjectResult = w.RandomResult();
        gPositionalCount = 0;
        w.argsVt.ret[7] = 0;
        w.argsVt.ret[8] = 0;
        Case c{w, gen};
        setup(c);
        auto base = w.before;
        w.before = [base] {
            if (base) base();
            for (auto &q : gQueues) q.next = 0;
            gUintIndex = 0;
            gFloatIndex = 0;
            std::memset(gTable, 0, sizeof(gTable));
        };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); });
    }
    gQueues.clear();
    gPool.clear();
    gGroups.clear();
    gClassObject = nullptr;
    gFoundOut = nullptr;
}

// A count of positional words: `right` mostly, the edges around it and a word.
int32_t PositionalNear(std::mt19937 &gen, int32_t right)
{
    switch (gen() % 8) {
    case 0: return right + 1;
    case 1: return right - 1;
    case 2: return gen() % 2 ? -1 : int32_t(gen());
    default: return right;
    }
}

// Groups of attributes for the walk (the names the texts after '@' look for, in other case too).
void RandomGroups(Case &c)
{
    static const char *const kNames[] = {"alpha", "Alpha", "x", "ThE end", "gSampler", "3", "", "ALPHA"};
    static const uint32_t kWidths[] = {0, 3, 4, 8, 12, 16, 0x13, 0x100, 0x400, 0x80000000u};
    const uint32_t groups = c.gen() % 4;
    uint32_t position = 0;
    for (uint32_t g = 0; g < groups; ++g) {
        Group group{0x100 + g * 7, {}};
        const uint32_t members = c.gen() % 4;
        for (uint32_t m = 0; m < members; ++m) {
            const uint32_t width = kWidths[c.gen() % std::size(kWidths)];
            group.attrs.push_back({kNames[c.gen() % std::size(kNames)], width, position});
            position += width + c.gen() % 3;
        }
        gGroups.push_back(group);
    }
}

} // namespace

// ---- setDefinition -----------------------------------------------------------------------------------------------------

DIFF_TEST(SetDefinitionCommand_Execute, 0xad5a00)
{
    DefinitionTest<sg::cSetDefinitionCommand>(ctx, 0xad5a00, 200, false, [](Case &c) {
        // The definition's material type: none (zero) or one (a word, a byte-clean one and a word with a zero low byte).
        c.w.kindVt[kDefinition].ret[20] = c.gen() % 2 ? 0 : c.w.RandomResult();
    });
}

// ---- addParam ----------------------------------------------------------------------------------------------------------

DIFF_TEST(AddParamCommand_Execute, 0xad1420)
{
    DefinitionTest<sg::cAddParamCommand>(ctx, 0xad1420, 100, false, [](Case &) {});
}

// ---- attribute ---------------------------------------------------------------------------------------------------------

DIFF_TEST(MaterialAttributeCommand_Execute, 0xad41a0)
{
    DefinitionTest<sg::cMaterialAttributeCommand>(ctx, 0xad41a0, 900, false, [](Case &c) {
        static const char *const kTypes[] = {"float1", "float2", "float3", "float4", "float1", "float2", "float3", "float4",
                                             "Float1", "float5", "float",  "",       "float1 ", "float10"};
        static const char *const kTexts[] = {"1", "1,2", "1,2,3", "1,2,3,4", "0.5", "-3", "", "x"};
        c.w.Put(0x1d0, uint32_t(Depth(c.gen, {1, 2, 1, 2})));
        c.w.argv[0] = Name(c.gen);
        c.w.argv[1] = kTypes[c.gen() % std::size(kTypes)];
        c.w.argv[2] = kTexts[c.gen() % std::size(kTexts)];
        // The count the positional call gives: 2 or 3 (the values given or not), the edges and a word.
        gPositionalCount = c.gen() % 2 ? 3 : PositionalNear(c.gen, 2);
        gFindName = c.gen() % 4 == 0 ? "found" : nullptr;
        static const float kFloats[] = {0.0f, 1.5f, -2.0f, 1e10f, -0.0f, 3.25f, 255.0f, 0.1f};
        gFloats.clear();
        for (int n = 0; n < 6; ++n) gFloats.push_back(kFloats[c.gen() % std::size(kFloats)]);
        c.w.PutObject(0x1dc, kOther, false);
    });
}

// ---- attributes (the block) ----------------------------------------------------------------------------------------------

DIFF_TEST(MaterialAttributesCommand_Execute, 0xad44e0)
{
    DefinitionTest<sg::cMaterialAttributesCommand>(ctx, 0xad44e0, 300, true, [](Case &c) {
        // The argument count: one (the name), and the edges around it.
        c.w.argsVt.ret[7] = c.gen() % 4 ? 1 : uint32_t(PositionalNear(c.gen, 1));
        // What the state held before (released) and what the framework makes (never null: narrowed).
        if (c.gen() % 3 == 0)
            c.w.Put(0x1dc, 0);
        else
            c.w.PutObject(0x1dc, kOther, false);
        gClassObject = &c.w.objects[kOther][1];
    });
}

// ---- preCreate ---------------------------------------------------------------------------------------------------------

DIFF_TEST(PreCreateCommand_Execute, 0xad4e60)
{
    DefinitionTest<sg::cPreCreateCommand>(ctx, 0xad4e60, 1200, true, [](Case &c) {
        static const uint32_t kCounts[] = {0, 1, 2, 3, 4, 5, 8, 9, 0xf, 0x10, 0x11, 0xffffffffu};
        static const char *const kTypeNames[] = {"x", "17", "gSampler", "100%", "alpha", "set up", "ThE end"}; // the first three: below 4
        c.w.Put(0x1d0, c.gen() % 8 == 0 ? uint32_t(Depth(c.gen, {1})) : 1u);
        c.w.argsVt.ret[8] = c.gen() % 10 == 0 ? uint32_t(PositionalNear(c.gen, 0)) : 0u; // the positional count
        const bool directed = c.gen() % 3 == 0; // the lights' sums planted at their limits (8 and 4) and a step either side
        const uint32_t viewer = directed ? 0 : c.gen() % 4 == 0 ? 1 + c.gen() % 3 : 0;
        for (uint32_t k = 0; k < viewer; ++k) AddItem("viewerRenderType", {Values({Name(c.gen)}), 1, 0});
        gUints.clear();
        if (directed) {
            static const int kSteps[] = {-1, 0, 1};
            const uint32_t a = 8 + kSteps[c.gen() % 3], b = 4 + kSteps[c.gen() % 3];
            // One pair of each kind, or each kind split in two pairs.
            const bool split = c.gen() % 2;
            const char *nameA = kTypeNames[c.gen() % 3], *nameB = kTypeNames[3 + c.gen() % 4];
            if (split) {
                const uint32_t a1 = c.gen() % (a + 1), b1 = c.gen() % (b + 1);
                AddItem("lights", {Values({nameA, "1", nameB, "2", kTypeNames[c.gen() % 3], "3", kTypeNames[3 + c.gen() % 4], "4"}), 8, 0});
                gUints = {a1, b1, a - a1, b - b1};
            } else {
                AddItem("lights", {Values({nameA, "1", nameB, "2"}), 4, 0});
                gUints = {a, b};
            }
        } else {
            for (int n = 0; n < 8; ++n) gUints.push_back(kCounts[c.gen() % std::size(kCounts)]);
            if (c.gen() % 2) {
                const uint32_t count = c.gen() % 6 == 0 ? c.gen() % 8 : 2 * (c.gen() % 4); // odd counts throw
                gPool.emplace_back();
                for (uint32_t k = 0; k < count; ++k) gPool.back()[k] = k % 2 ? "1" : Name(c.gen);
                AddItem("lights", {gPool.back().data(), count, 0});
            }
        }
        if (c.gen() % 3 == 0) {
            static const uint32_t kFlags[] = {0, 1, 0x80, 0x100, 0xffffff00u, 0x12345601u};
            AddItem("deformations", {nullptr, 0, kFlags[c.gen() % std::size(kFlags)]});
        }
        // The vectors preCreate appends to: sizes 0 to 3 (the lights' a multiple of 13), the capacity at the size or past it.
        auto vecs = std::make_shared<std::array<RawVec, 2>>();
        (*vecs)[0].offset = 0x1e0;
        (*vecs)[1].offset = 0x1ec;
        const uint32_t sizeA = c.gen() % 4, sizeB = 13 * (c.gen() % 3);
        for (uint32_t k = 0; k < sizeA; ++k) (*vecs)[0].init.push_back(0xa0 + k);
        for (uint32_t k = 0; k < sizeB; ++k) (*vecs)[1].init.push_back(0xb0 + k);
        (*vecs)[0].capacity = sizeA + (c.gen() % 2 ? 0 : c.gen() % 4);
        // Whole 13-word records (mLights is a vector of 0x34-byte sets, sg/cMaterialParser.h): no other capacity exists.
        (*vecs)[1].capacity = sizeB + (c.gen() % 2 ? 0 : 13 * (c.gen() % 3));
        c.w.Put(0x1f8, c.gen() % 2 ? 0u : 0x7fu); // mDeformations before
        World &w = c.w;
        w.before = [&w, vecs] {
            for (auto &v : *vecs) Plant(w, v);
        };
        w.after = [&w, vecs] {
            for (auto &v : *vecs) Capture(w, v);
        };
    });
}

// ---- shaderFragment --------------------------------------------------------------------------------------------------------

DIFF_TEST(ShaderFragmentCommand_Execute, 0xad5c20)
{
    DefinitionTest<sg::cShaderFragmentCommand>(ctx, 0xad5c20, 300, false, [](Case &c) {
        static const uint32_t kMethods[] = {3, 3, 3, 2, 4, 0, 1, 0x103, 0x3000000, 0xffffffffu};
        c.w.Put(0x1d0, uint32_t(Depth(c.gen, {4, 4, 4, 3, 5})));
        c.w.Put(0x278, kMethods[c.gen() % std::size(kMethods)]);
    });
}

// ---- bindConstants ---------------------------------------------------------------------------------------------------------

DIFF_TEST(BindShaderProgramConstantsCommand_Execute, 0xad1990)
{
    DefinitionTest<sg::cBindShaderProgramConstantsCommand>(ctx, 0xad1990, 3000, false, [](Case &c) {
        static const char *const kChannels[] = {"0", "1", "2", "3", "x", "X", "y", "Y", "z", "Z", "w", "W", "4", "a", "", "xyz", "3abc", "@", "-1", " x"};
        static const char *const kData[] = {"1",   "1,2", "1,2,3", "1,2,3,4", "1,2,3,4,5", "1,2,3,4,5,6", "0.5", "-1,2", "@alpha", "@Alpha",
                                            "@x", "@zz", "@",     "@3",      "@gSampler", "@ALPHA",      "",    "@ThE end"};
        static const uint32_t kPrograms[] = {0, 0, 1, 2, 2, 1, 3, 0x80000000u};
        static const uint32_t kBytes[] = {0, 0, 1, 0x80, 0xff};
        static const uint32_t kUints[] = {0, 1, 2, 3, 4, 5, 0x10, 0xff, 0x100, 0xffffffffu};
        c.w.Put(0x1d0, c.gen() % 8 == 0 ? uint32_t(Depth(c.gen, {4})) : 4u);
        c.w.Put(0x274, kPrograms[c.gen() % std::size(kPrograms)]);
        c.w.state[0x26d] = uint8_t(kBytes[c.gen() % std::size(kBytes)]);
        c.w.Put(0x27c, c.gen() % 5 == 0 ? c.gen() : c.gen() % 4);
        c.w.kindVt[kShader].ret[22] = c.w.RandomResult();
        c.w.kindVt[kShader].ret[23] = c.w.RandomResult();
        // The positional count: one or two words mostly; none (the missing-register throw), the edges and a word.
        c.w.argsVt.ret[8] = c.gen() % 8 == 0 ? uint32_t(PositionalNear(c.gen, 2)) : c.gen() % 10 == 0 ? 0 : 1 + c.gen() % 2;
        c.w.argv[0] = "7";
        c.w.argv[1] = kData[c.gen() % std::size(kData)];
        gUints.clear();
        for (int n = 0; n < 4; ++n) gUints.push_back(kUints[c.gen() % std::size(kUints)]);
        // One case in four: literal data wider than the room left after a nonzero start channel (the count is clipped to
        // 4 - channel), as -data or as the second word, on the plain values source.
        static const char *const kStarts[] = {"1", "2", "3", "y", "z", "w", "Y", "Z", "W"};
        static const char *const kWide[] = {"1,2", "1,2,3", "1,2,3,4", "5,6,7,8", "1,2,3,4,5"};
        const bool clip = c.gen() % 4 == 0;
        if (clip) {
            c.w.argv[1] = kWide[c.gen() % std::size(kWide)];
            c.w.argsVt.ret[8] = 2;
            AddItem("startChannel", {Values({kStarts[c.gen() % std::size(kStarts)]}), 1, 0});
        } else if (c.gen() % 2) {
            AddItem("startChannel", {Values({kChannels[c.gen() % std::size(kChannels)]}), 1, 0});
        }
        if (c.gen() % 3 == 0) AddItem("constantCount", {Values({"5"}), 1, 0});
        if (c.gen() % 2 && !clip) AddItem("bindingID", {Values({Name(c.gen)}), 1, 0});
        if (c.gen() % 2) AddItem("constantType", {Values({Name(c.gen)}), 1, 0});
        if (c.gen() % 2) AddItem("data", {Values({clip ? kWide[c.gen() % std::size(kWide)] : kData[c.gen() % std::size(kData)]}), 1, 0});
        RandomGroups(c);
        if (c.gen() % 6 == 0)
            c.w.Put(0x1dc, 0);
        else
            c.w.PutObject(0x1dc, kOther, false);
        gClassObject = c.gen() % 2 ? &c.w.objects[kBinder][1] : &c.w.objects[kBinder][2];
        gFoundOut = &c.w.objects[kBinder][0];
    });
}

// ---- the attributes block's SetContext ------------------------------------------------------------------------------

DIFF_TEST(MaterialAttributesCommand_SetContext, 0xadafe0)
{
    auto orig = ctx.Original<SetContextFn>(0xadafe0);
    Stands stands;
    std::mt19937 gen(0xadafe0);
    for (int i = 0; i < 30; ++i) {
        World w(gen);
        w.AsBlock();
        // The state arrives as its interface, 4 bytes in (null stays null).
        void *iface = i % 5 == 4 ? nullptr : w.state + 4;
        char what[64];
        std::snprintf(what, sizeof(what), "attributes SetContext case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.parser, iface); },
            [&] { reinterpret_cast<sg::cMaterialAttributesCommand *>(w.cmd)->sg::cMaterialAttributesCommand::SetContext(reinterpret_cast<nGZCommandParser::cIBaseParser *>(w.parser), iface); });
    }
}

// ---- the names ---------------------------------------------------------------------------------------------------------

namespace {

// The GetName slots (5): the image's body (when it has its own; "attribute"'s 0x2df270 is shared with other classes, so
// only ours is run) and ours on a zeroed object, the text compared with each other and with the expected name.
template <class C> void DefinitionNameTest(difftest::Context &ctx, uint32_t rva, const char *expected)
{
    alignas(4) uint8_t object[0x50] = {};
    const char *b = reinterpret_cast<C *>(object)->C::GetName();
    const char *a = b;
    if (rva) a = ctx.Original<const char *(__thiscall *)(void *)>(rva)(object);
    ++ctx.cases;
    if (!a || !b || std::strcmp(a, expected) != 0 || std::strcmp(b, expected) != 0)
        ctx.Fail("GetName %08x: '%s' vs '%s' (expected '%s')", rva, a ? a : "(null)", b ? b : "(null)", expected);
}

} // namespace

DIFF_TEST(DefinitionCommands_Names, 0xad98c0)
{
    DefinitionNameTest<sg::cSetDefinitionCommand>(ctx, 0xad98c0, "setDefinition");
    DefinitionNameTest<sg::cAddParamCommand>(ctx, 0xad9520, "addParam");
    DefinitionNameTest<sg::cMaterialAttributeCommand>(ctx, 0, "attribute");
    DefinitionNameTest<sg::cMaterialAttributesCommand>(ctx, 0xad9700, "attributes");
    DefinitionNameTest<sg::cPreCreateCommand>(ctx, 0xad9790, "preCreate");
    DefinitionNameTest<sg::cShaderFragmentCommand>(ctx, 0xad98e0, "shaderFragment");
    DefinitionNameTest<sg::cBindShaderProgramConstantsCommand>(ctx, 0xad9590, "bindConstants");
}
