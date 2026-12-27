// Differential tests for cTSMemoryDefinition and cTSMemoryInstance (src/ts/cTSMemoryDefinition.h, cTSMemoryInstance.h):
// constructors, destructors, every slot of both faces through both vtables, and Load, Init, SetDefinition and ExpandText
// called directly.
//
// The original side's objects are the original constructors' (0x557f30, 0x557520), ours our own classes'
// (docs/standalone-shape.md, "Tests"). Slots are called through the side's pristine table; for them the object carries copies
// whose AddRef and deleting destructor log, so a self-call that skips the vtable shows. The world is tests/ts_memory_fixture.h:
// every call on it, its arguments and the counts are compared in order, with the whole object afterwards.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x557f30 (0x557f4b goes on to the names) and 0x557520 (0x557537 likewise) leave the values that Load and Init set as the
//   heap had them, ours zeroes them: the tests write the same words over both before the first use.
// 0x557910 is given no catalog name with "$Subject" past its first character: 0x5579e6 looks again one character after the
//   start of what it put in, so such a name never ends on either side.
#include "ts_memory_fixture.h"

using namespace memfx;

namespace {
const vtpair::Entry kPairs[] = {
    {"cTSMemoryDefinition", Definition::kVTable, &OurTable<Definition, 0>},
    {"cTSMemoryDefinition +8", Definition::kDefinitionVTable, &OurTable<Definition, 1>},
    {"cTSMemoryInstance", Instance::kVTable, &OurTable<Instance, 0>},
    {"cTSMemoryInstance +8", Instance::kInstanceVTable, &OurTable<Instance, 1>},
};
REGISTER_VT_PAIRS(kPairs);

void *NewDefinition(difftest::Context &ctx, int side)
{
    if (side) return new Definition;
    void *const block = ::operator new(Definition::kSize);
    std::memset(block, 0x5a, Definition::kSize);
    return ctx.Original<void *(__thiscall *)(void *)>(0x557f30)(block);
}
// The words the constructor leaves for Load, and texts to replace: the same on both sides.
void SeedDefinition(void *d, std::mt19937 &r)
{
    const uint32_t number = r(), key[4] = {r(), r(), r(), r()};
    std::memcpy(At(d, 0x0c), &number, 4);
    *At(d, 0x10) = char(r() % 2);
    *At(d, 0x11) = char(r() % 2);
    for (const uint32_t offset : kDefinitionStrings) StringAt(d, offset).mString = DrawText(r).c_str();
    std::memcpy(At(d, 0xd4), key, sizeof key);
}

void *NewInstance(difftest::Context &ctx, int side)
{
    if (side) return new Instance;
    void *const block = ::operator new(Instance::kSize);
    std::memset(block, 0x5a, Instance::kSize);
    return ctx.Original<void *(__thiscall *)(void *)>(0x557520)(block);
}
void SeedInstance(void *t, std::mt19937 &r)
{
    for (int32_t offset = 0x0c; offset < 0x28; offset += 4) {
        const uint32_t word = r();
        std::memcpy(At(t, offset), &word, 4);
    }
    for (int32_t offset = 0x28; offset < 0x2b; ++offset) *At(t, offset) = char(r() % 2);
}
bool Init(difftest::Context &ctx, int side, void *t, const MoodEntry &record, cITSPerson *person)
{
    if (side) return static_cast<Instance *>(t)->Init(record, person);
    return ctx.Original<bool(__thiscall *)(void *, const MoodEntry &, cITSPerson *)>(0x557730)(t, record, person);
}
void SetDefinition(difftest::Context &ctx, int side, void *t, void *definition)
{
    if (side) static_cast<Instance *>(t)->SetDefinition(static_cast<cITSMemoryDefinition *>(definition));
    else ctx.Original<void(__thiscall *)(void *, void *)>(0x557e40)(t, definition);
}

// The fake definitions' texts (GetName 8, GetDescription 9: [female]). The argument is a bool: its low byte is logged.
struct DefinitionTexts {
    cRZString name[2], description[2];
} *gTexts;
uint64_t gFemaleAsked;
bool Female(uint32_t argument)
{
    Ev(argument & 0xff);
    gFemaleAsked += argument & 0xff;
    return (argument & 0xff) != 0;
}
uint32_t AnswerName(Obj *, uint32_t *a) { return P(&gTexts->name[Female(a[0])]); }
uint32_t AnswerDescription(Obj *, uint32_t *a) { return P(&gTexts->description[Female(a[0])]); }
void LayDefinitionTexts(DefinitionTexts &texts, std::mt19937 &r)
{
    gTexts = &texts;
    for (cRZString *s : {&texts.name[0], &texts.name[1], &texts.description[0], &texts.description[1]})
        s->mString = DrawTokenText(r).c_str();
    // Two definitions, so that one can replace the other.
    for (const unsigned f : {unsigned(fMemoryDefinition), unsigned(fList)}) {
        F(f).Set(8, "x", 0, &AnswerName);
        F(f).Set(9, "x", 0, &AnswerDescription);
    }
}

void CheckTables(difftest::Context &ctx, const ClassTables &c, void *object, int side)
{
    for (unsigned f = 0; f < 2; ++f)
        if (shape::VTableAt(object, kFaces[f]) != TableOf(c, side, f)) ctx.Fail("side %d face %u has another table", side, f);
}

struct Case {
    unsigned face, slot;
};
} // namespace

// 0x557f30: no texts, no key, a count of 0.
DIFF_TEST(MemoryDefinition_Constructor, 0x557f30)
{
    AllocatorScope allocator;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        ResetAll();
        void *const d = NewDefinition(ctx, side);
        CheckTables(ctx, kDefinition, d, side);
        CaptureDefinition(blobs[side], d, side, false);
        Free(kDefinition, d, side);
    }
    SameBlob(ctx, blobs[0], blobs[1], "Constructor", 0);
}

// 0x5582b0 (primary slot 3; the destructor 0x558090): the texts and the block freed.
DIFF_TEST(MemoryDefinition_DeletingDestructor, 0x5582b0)
{
    AllocatorScope allocator;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 3);
            ResetAll();
            void *const d = NewDefinition(ctx, side);
            SeedDefinition(d, r);
            const uint32_t flags = DrawFlags(r);
            difftest::FreeRecorder rec;
            void *const result = Call<void *>(kDefinition, side, d, 0, 3, flags);
            rec.Stop();
            blobs[side] = {result == d, rec.Freed(d)};
            AddFrees(blobs[side], rec);
            if (!rec.Freed(d)) ::operator delete(d);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

// Every slot of both faces.
DIFF_TEST(MemoryDefinition_Slots, 0x558650)
{
    AllocatorScope allocator;
    CheckSlots(ctx, kDefinition, 0, {0x558650, 0x146a50, 0x1f9aa0, 0x5582b0, 0x1b9538, 0x147a30});
    CheckSlots(ctx, kDefinition, 1,
               {0x55868f, 0x146a55, 0x1f9aa5, 0x147a30, 0x1480a0, 0x4e9cc0, 0x4e4420, 0x5582e0, 0x558310, 0x5582f0, 0x558330});
    static const Case cases[] = {{0, 0}, {0, 1}, {0, 2}, {0, 4}, {0, 5}, {1, 0}, {1, 1}, {1, 2}, {1, 3}, {1, 4},
                                 {1, 5}, {1, 6}, {1, 7}, {1, 8}, {1, 9}, {1, 10}};
    uint64_t faces = 0, deletes = 0;
    for (const uint32_t seed : fuzz::Seeds(3200)) {
        const Case c = cases[seed % std::size(cases)];
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 5);
            ResetAll();
            void *const d = NewDefinition(ctx, side);
            SeedDefinition(d, r);
            SetCount(d, DrawCount(r));
            Dress(kDefinition, d, side);
            AddRange(d, Definition::kSize, 0x22000000);
            Blob &b = blobs[side];
            if (c.slot == 0) {
                CallQueryInterface(b, kDefinition, side, d, c.face, DrawIid(r, Definition::kIid), r() % 8 == 0);
                if (!side) faces += b[1] == 8;
            } else if (c.face == 0 || c.slot < 4) {
                b.push_back(Call<uint32_t>(kDefinition, side, d, c.face, c.slot));
            } else if (c.slot < 6) {
                b.push_back(Call<bool>(kDefinition, side, d, 1, c.slot));
            } else if (c.slot == 8 || c.slot == 9) {
                b.push_back(Norm(Call<uint32_t>(kDefinition, side, d, 1, c.slot, fuzz::DirtyBool(r() % 2 != 0, seed))));
            } else {
                b.push_back(Norm(Call<uint32_t>(kDefinition, side, d, 1, c.slot)));
            }
            CaptureDefinition(b, d, side, true);
            b.insert(b.end(), gEv.begin(), gEv.end());
            if (!side && !gEv.empty()) deletes += gEv[0] == evDelete;
            Free(kDefinition, d, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Slots", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the definition's own face was given", faces, 20);
    fuzz::RequireOccurred(ctx, "a release to zero", deletes, 20);
}

// 0x558340.
DIFF_TEST(MemoryDefinition_Load, 0x558340)
{
    AllocatorScope allocator;
    uint64_t loaded = 0, filled = 0, withoutClass = 0;
    for (const uint32_t seed : fuzz::Seeds(4000)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 7);
            Globals globals;
            LayWorld(r);
            const uint32_t missing = r() % 40;
            globals.Set(0x10cc288, missing == 0 ? nullptr : &F(fGlobals));
            if (missing == 0) globals.Set(0x10c9378, nullptr); // no framework to ask for the globals either
            if (missing == 1) F(fGlobals).Set(24, "", nullptr);
            const uint32_t object = r() % (kObjects + 1);
            F(fCatalog).value[0] = object < kObjects ? F(fDefinitions + object).value[3] & 0xffff : 0;
            void *const d = NewDefinition(ctx, side);
            SeedDefinition(d, r);
            for (const uint32_t offset : kDefinitionStrings)
                if (offset < 0x94 && r() % 2) StringAt(d, offset).mString = "";
            const uint32_t guid = 0x100 + object;
            const bool result = side ? static_cast<Definition *>(d)->Load(guid)
                                     : ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x558340)(d, guid);
            Blob &b = blobs[side];
            b.push_back(result);
            CaptureDefinition(b, d, side, true);
            CaptureFakes(b);
            b.insert(b.end(), gEv.begin(), gEv.end());
            if (!side && result) {
                ++loaded, withoutClass += !gHasClass;
                filled += gHasClass && !gInitAnswer[0] && !gInitAnswer[1] && gResourceTexts[0][0].empty() != gResourceTexts[1][0].empty();
            }
            Free(kDefinition, d, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Load", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "a definition was loaded", loaded, 1000);
    fuzz::RequireOccurred(ctx, "a name stood in for the other", filled, 100);
    fuzz::RequireOccurred(ctx, "no catalog resource could be made", withoutClass, 50);
}

// 0x557520: no texts, no objects, a count of 0.
DIFF_TEST(MemoryInstance_Constructor, 0x557520)
{
    AllocatorScope allocator;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        ResetAll();
        void *const t = NewInstance(ctx, side);
        CheckTables(ctx, kInstance, t, side);
        CaptureInstance(blobs[side], t, side, false);
        Free(kInstance, t, side);
    }
    SameBlob(ctx, blobs[0], blobs[1], "Constructor", 0);
}

// 0x557730.
DIFF_TEST(MemoryInstance_Init, 0x557730)
{
    AllocatorScope allocator;
    uint64_t matches = 0, bothObjects = 0;
    for (const uint32_t seed : fuzz::Seeds(3000)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 9);
            Globals globals;
            LayWorld(r);
            LayPerson(r);
            const uint32_t missing = r() % 20;
            globals.Set(0x10cc288, missing == 0 ? nullptr : &F(fGlobals));
            if (missing == 0) globals.Set(0x10c9378, nullptr);
            if (missing == 1) F(fGlobals).Set(24, "", nullptr);
            void *const t = NewInstance(ctx, side);
            SeedInstance(t, r);
            // Twice: the second takes the objects of the first away again.
            Blob &b = blobs[side];
            for (int round = 0; round < 2; ++round) {
                MoodEntry record = DrawRecord(r);
                cITSPerson *const person = r() % 5 ? ThePerson() : nullptr;
                if (r() % 2) record.mMask = uint32_t(int32_t(int16_t(gPerson.data)));
                b.push_back(Init(ctx, side, t, record, person));
                CaptureInstance(b, t, side, true);
                if (!side) matches += *At(t, 0x2a), bothObjects += shape::Word(t, 0x70) && shape::Word(t, 0x74);
            }
            CaptureFakes(b);
            b.push_back(uint32_t(gPerson.refs));
            b.insert(b.end(), gEv.begin(), gEv.end());
            Free(kInstance, t, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Init", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the record matched the person's data", matches, 100);
    fuzz::RequireOccurred(ctx, "memory and subject found", bothObjects, 100);
}

// 0x557910, called directly on an instance with its objects.
DIFF_TEST(MemoryInstance_ExpandText, 0x557910)
{
    AllocatorScope allocator;
    uint64_t subjects = 0, constants = 0;
    for (const uint32_t seed : fuzz::Seeds(5000)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 11);
            Globals globals;
            LayWorld(r);
            LayPerson(r);
            globals.Set(0x10cc288, &F(fGlobals));
            void *const t = NewInstance(ctx, side);
            Init(ctx, side, t, DrawRecord(r), nullptr);
            gEv.clear();
            cRZString text;
            text.mString = DrawTokenText(r).c_str();
            if (side) static_cast<Instance *>(t)->ExpandText(text);
            else ctx.Original<void(__thiscall *)(void *, cRZString *)>(0x557910)(t, &text);
            Blob &b = blobs[side];
            AddText(b, text.mString.c_str());
            CaptureInstance(b, t, side, true);
            CaptureFakes(b);
            b.insert(b.end(), gEv.begin(), gEv.end());
            for (size_t i = 0; !side && i + 3 < gEv.size(); ++i) {
                if (gEv[i] != evCall) continue;
                subjects += gEv[i + 2] == 49;
                constants += gEv[i + 1] == 200 + fConstants && gEv[i + 2] == 11;
            }
            Free(kInstance, t, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "ExpandText", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "a subject was put in", subjects, 200);
    fuzz::RequireOccurred(ctx, "a constant was put in", constants, 200);
}

// 0x557e40.
DIFF_TEST(MemoryInstance_SetDefinition, 0x557e40)
{
    AllocatorScope allocator;
    uint64_t replaced = 0;
    gFemaleAsked = 0;
    for (const uint32_t seed : fuzz::Seeds(4000)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 15);
            Globals globals;
            LayWorld(r);
            LayPerson(r);
            globals.Set(0x10cc288, &F(fGlobals));
            DefinitionTexts texts;
            LayDefinitionTexts(texts, r);
            void *const t = NewInstance(ctx, side);
            Init(ctx, side, t, DrawRecord(r), nullptr);
            gEv.clear();
            Blob &b = blobs[side];
            for (int round = 0; round < 2; ++round) {
                const uint32_t pick = r() % 5;
                void *const definition = pick == 0 ? nullptr : &F(pick % 2 ? fMemoryDefinition : fList);
                if (!side) replaced += round && definition && shape::Word(t, 0x78) && shape::Word(t, 0x78) != P(definition);
                SetDefinition(ctx, side, t, definition);
                CaptureInstance(b, t, side, true);
            }
            CaptureFakes(b);
            b.insert(b.end(), gEv.begin(), gEv.end());
            Free(kInstance, t, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "SetDefinition", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the female texts were taken", gFemaleAsked, 100);
    fuzz::RequireOccurred(ctx, "another definition was replaced", replaced, 100);
}

// Every slot of both faces.
DIFF_TEST(MemoryInstance_Slots, 0x5578c0)
{
    AllocatorScope allocator;
    CheckSlots(ctx, kInstance, 0, {0x5578c0, 0x146a50, 0x1f9aa0, 0x557700, 0x1b9538, 0x147a30});
    CheckSlots(ctx, kInstance, 1,
               {0x5578ff, 0x146a55, 0x1f9aa5, 0x147a30, 0x46390, 0x145770, 0x149cf0, 0x149d00, 0x148ba0, 0x147d00, 0x46a260, 0x557720,
                0x41bfa0, 0x22fca0, 0x2441e0, 0x474200, 0x1d3db0, 0x255730});
    static const Case cases[] = {{0, 0}, {0, 1}, {0, 2},  {0, 4},  {0, 5},  {1, 0},  {1, 1},  {1, 2},  {1, 3},  {1, 4},  {1, 5}, {1, 6},
                                 {1, 7}, {1, 8}, {1, 9}, {1, 10}, {1, 11}, {1, 12}, {1, 13}, {1, 14}, {1, 15}, {1, 16}, {1, 17}};
    uint64_t faces = 0, deletes = 0;
    for (const uint32_t seed : fuzz::Seeds(4600)) {
        const Case c = cases[seed % std::size(cases)];
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 17);
            Globals globals;
            LayWorld(r);
            LayPerson(r);
            globals.Set(0x10cc288, &F(fGlobals));
            DefinitionTexts texts;
            LayDefinitionTexts(texts, r);
            void *const t = NewInstance(ctx, side);
            Init(ctx, side, t, DrawRecord(r), ThePerson());
            SetDefinition(ctx, side, t, &F(fMemoryDefinition));
            SeedInstance(t, r);
            SetCount(t, DrawCount(r));
            Dress(kInstance, t, side);
            AddRange(t, Instance::kSize, 0x22000000);
            gEv.clear();
            Blob &b = blobs[side];
            if (c.slot == 0) {
                CallQueryInterface(b, kInstance, side, t, c.face, DrawIid(r, Instance::kIid), r() % 8 == 0);
                if (!side) faces += b[1] == 8;
            } else if (c.face == 0 || c.slot < 10) {
                b.push_back(Call<uint32_t>(kInstance, side, t, c.face, c.slot));
            } else if (c.slot < 13) {
                b.push_back(Call<bool>(kInstance, side, t, 1, c.slot));
            } else {
                b.push_back(Norm(Call<uint32_t>(kInstance, side, t, 1, c.slot)));
            }
            CaptureInstance(b, t, side, true);
            b.insert(b.end(), gEv.begin(), gEv.end());
            if (!side && !gEv.empty()) deletes += gEv[0] == evDelete;
            Free(kInstance, t, side);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Slots", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "the memory's own face was given", faces, 20);
    fuzz::RequireOccurred(ctx, "a release to zero", deletes, 20);
}

// 0x557700 (primary slot 3; the destructor 0x5575d0): the four objects let go in order, the texts and the block freed.
DIFF_TEST(MemoryInstance_DeletingDestructor, 0x557700)
{
    AllocatorScope allocator;
    uint64_t released = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 21);
            Globals globals;
            LayWorld(r);
            LayPerson(r);
            globals.Set(0x10cc288, &F(fGlobals));
            DefinitionTexts texts;
            LayDefinitionTexts(texts, r);
            void *const t = NewInstance(ctx, side);
            Init(ctx, side, t, DrawRecord(r), r() % 4 ? ThePerson() : nullptr);
            if (r() % 4) SetDefinition(ctx, side, t, &F(fMemoryDefinition));
            const uint32_t flags = DrawFlags(r);
            gEv.clear();
            gEv.reserve(1024);
            difftest::FreeRecorder rec;
            void *const result = Call<void *>(kInstance, side, t, 0, 3, flags);
            rec.Stop();
            Blob &b = blobs[side];
            b = {result == t, rec.Freed(t)};
            AddFrees(b, rec);
            if (!rec.Freed(t)) ::operator delete(t);
            CaptureFakes(b);
            b.push_back(uint32_t(gPerson.refs));
            b.insert(b.end(), gEv.begin(), gEv.end());
            if (!side) released += gEv.size() >= 13; // the three fakes' releases and the person's
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "all four objects were let go", released, 20);
}
