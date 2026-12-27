// Differential tests for cTSProduct and cTSProduct32BitGUID, the base classes of the catalogue's products
// (src/ts/cTSProduct.h), and cITSProduct32BitGUID's constructor. The routes are described in tests/ts_product_bases.h.
//
// Covered, by table (CallProduct and CallGuid in tests/ts_product_bases.h make the calls):
//   primary       0xc1eacf 0xc1f0f0 0x62a1ef 0xc1ed50 0xc1f263, cTSProduct32BitGUID: 0xc1f9b8 0xc1f5de
//   cIGZUnknown   0xc1f04c 0xc1eaf9 0xc1f0be, cTSProduct32BitGUID: 0xc1faa2
//   cITSProduct   0xc1f273 0xc1f34f 0xc164c4 0xc1f361 0xc1f2a7 0x9e5290 0xc1f33d 0xc1f32b 0xc1f180 0xc1f119 0xc1f1fe
//                 0xa0c3f0 0xa0c330 0xc1eb0f 0xc1f31b 0x9d8f10 0x2b6da0 0x9529e5 0xc1ed45 0xc1effe 0xc1f39c 0xc1f3ac
//                 0xc1ecea 0xc1ec4e 0xc1ec72 0xc1ec85 0xc1f011 0xc1f021, and the getters under 5 bytes between them
//   cITSProduct32BitGUID   0xc1fb6c 0xc1fc0a and three getters under 5 bytes
// 0x9e5290, 0xa0c3f0, 0xa0c330, 0x9d8f10, 0x2b6da0 and 0x62a1ef are one body with unrelated classes' in the image, so no hook
// goes there: the route "Hooked" runs the image's body, the route "Ours" ours.
//
// Not compared:
// - BuildTipExists, SetVariantBuildTip, SetBuildTip and SetBuildTipFromTable (0xc1ec85, 0xc1f180, 0xc1f119, 0xc1f1fe) load
//   their text through cTSString (0x1d0e90), which has tests of its own; here a fake resource manager answers it and what it
//   was asked for is compared.
// - A null text is never given to a setter: each hands it to cRZString unchecked, and what a null does there is cRZString's
//   own. SetCatalogText 0xc1f282 and 0xc1f291, SetSubsort 0xc164c9, SetVariantCatalogText 0xc1f2bd and 0xc1f2cc, SetFileName
//   0xc1f320, SetKeyText 0xc1f268, SetBuildTipText 0x62a1f4, SetVariantBuildTipText 0xc1f112.
// - GetSortValue (0xc1f021) is never given a null out-pointer: it writes through it unchecked (0xc1f031), and its callers
//   pass the address of a local.
// - The original stores the virtual bases' pure tables first when it is the most derived (0xc1e897-0xc1e8b4 in 0xc1e86d,
//   0xc1f8a1-0xc1f8c0 in 0xc1f870); the class's own tables overwrite them before anything reads them, so only the finished
//   object is compared.
#include "ts_product_bases.h"

#include <memory>

using namespace prodfx;

namespace {

template <typename T, size_t FaceOffset> const void *OwnVTable()
{
    static T probe;
    const void *table = nullptr;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kProductPairs[] = {
    {"cTSProduct", cTSProduct::kPrimaryVTable, &OwnVTable<cTSProduct, 0>},
    {"cTSProduct cIGZUnknown", cTSProduct::kRootVTable, &OwnVTable<cTSProduct, cTSProduct::kRootFace>},
    {"cTSProduct cITSProduct", cTSProduct::kProductVTable, &OwnVTable<cTSProduct, cTSProduct::kProductFace>},
    {"cTSProduct32BitGUID", cTSProduct32BitGUID::kPrimaryVTable, &OwnVTable<cTSProduct32BitGUID, 0>},
    {"cTSProduct32BitGUID cIGZUnknown", cTSProduct32BitGUID::kRootVTable,
     &OwnVTable<cTSProduct32BitGUID, cTSProduct32BitGUID::kRootFace>},
    {"cTSProduct32BitGUID cITSProduct", cTSProduct32BitGUID::kProductVTable,
     &OwnVTable<cTSProduct32BitGUID, cTSProduct32BitGUID::kProductFace>},
    {"cTSProduct32BitGUID cITSProduct32BitGUID", cTSProduct32BitGUID::kGuidVTable,
     &OwnVTable<cTSProduct32BitGUID, cTSProduct32BitGUID::kGuidFace>},
};
REGISTER_VT_PAIRS(kProductPairs);

struct ClassUnderTest {
    const char *name;
    uint32_t constructor, destructor, deletingDestructor;
    const uint8_t *ourConstructor, *ourDestructor;
    size_t size;
    bool hasGuid;
};
const ClassUnderTest kProduct{"cTSProduct", 0xc1e86d, 0xc1ea12, 0xc1eacf, &AN_cTSProduct_Constructor, &AN_cTSProduct_Destructor,
                              cTSProduct::kSize, false};
const ClassUnderTest kGuidProduct{"cTSProduct32BitGUID", 0xc1f870, 0xc1f952, 0xc1f9b8, &AN_cTSProduct32BitGUID_Constructor,
                                  &AN_cTSProduct32BitGUID_Destructor, cTSProduct32BitGUID::kSize, true};

template <class Fn> Fn Code(const uint8_t *symbol) { return reinterpret_cast<Fn>(const_cast<uint8_t *>(symbol)); }

void DumpObject(Log &log, const ClassUnderTest &c, const void *object, vtpair::Side side)
{
    if (c.hasGuid) {
        DumpGuidTables(log, object, side);
        DumpGuidMembers(log, object);
    } else {
        DumpProductTables(log, object, side);
    }
    DumpProductMembers(log, object);
}

// A new object of the class on junk memory, as the most derived.
cTSProduct *Build(difftest::Context &ctx, const ClassUnderTest &c, bool original)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct = original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    void *const result = construct(memory, 1);
    if (result != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProduct *>(memory);
}

// The bytes of a constructed block, without the maps' head pointers.
std::vector<uint8_t> BytesOf(const uint8_t *block, size_t size)
{
    std::vector<uint8_t> bytes(block, block + size);
    for (size_t head : {0xdc, 0xe4, 0xec}) std::memset(&bytes[head], 0, 4);
    return bytes;
}

// ---- constructors and destructors ----

// As the most derived: every word of the object. As the base part of a bigger one: the tables and vtordisps go where the
// object's virtual base table says, and that table's pointer and the space in between are left alone.
void CheckConstruct(difftest::Context &ctx, const ClassUnderTest &c)
{
    Log logs[2];
    for (int side = 0; side < 2; ++side) {
        cTSProduct *const p = Build(ctx, c, side == 0);
        DumpObject(logs[side], c, p, side == 0 ? vtpair::Side::Original : vtpair::Side::Ours);
        delete p;
    }
    CompareLogs(ctx, c.name, 0, logs[0], logs[1]);

    static const int32_t kOffsets[] = {-4, 0x14c, 0x160, 0x178};
    constexpr size_t kBlock = 0x1c0;
    std::vector<uint8_t> bytes[2];
    int64_t freed[2];
    for (int side = 0; side < 2; ++side) {
        auto *const block = static_cast<uint8_t *>(::operator new(kBlock));
        std::memset(block, 0xb7, kBlock);
        const int32_t *const table = kOffsets;
        std::memcpy(block + 4, &table, 4);
        const Constructor construct = side == 0 ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
        const Destructor destroy = side == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor);
        difftest::AllocationCounter counter;
        construct(block, 0);
        {
            difftest::NotCounted ownBookkeeping;
            bytes[side] = BytesOf(block, kBlock);
        }
        destroy(block);
        counter.Stop();
        freed[side] = counter.Blocks();
        ::operator delete(block);
    }
    ++ctx.cases;
    const size_t at = vtpair::FirstDiffBytes(bytes[0].data(), bytes[1].data(), kBlock);
    if (at != kBlock) ctx.Fail("%s as a base part: byte %zx differs", c.name, at);
    if (freed[0] != 0 || freed[1] != 0) ctx.Fail("%s as a base part: %lld and %lld blocks left", c.name, freed[0], freed[1]);
}

// Texts and map entries whose blocks all have sizes of their own, so the order of the frees names the members.
void Fill(cTSProduct *p)
{
    std::string text(100, 'x');
    const auto next = [&text]() -> const char * {
        text += std::string(16, 'y');
        return text.c_str();
    };
    p->SetKeyText(next());
    p->SetCatalogText(next(), "a description long enough to be a block of its own", 5);
    p->SetBuildTipText(next());
    p->SetFileName(next());
    p->SetSubsort(next());
    p->SetThumbnailResource(1, 2, 3);
    p->SetVariantCatalogText(7, "another name that is long enough to be a block", next(), 9);
    p->SetVariantBuildTipText(3, next());
}

void CheckDestruct(difftest::Context &ctx, const ClassUnderTest &c, bool deleting, uint32_t flags)
{
    Log logs[3];
    for (int route = 0; route < 3; ++route) { // the third: our adapter of the deleting destructor on the image's object
        if (route == 2 && !deleting) break;
        cTSProduct *const p = Build(ctx, c, route != 1);
        Fill(p);
        std::unique_ptr<HookedImage> hooked;
        if (route == 2) hooked = std::make_unique<HookedImage>();
        void *result = p;
        difftest::FreeRecorder frees;
        if (deleting) {
            result = SlotOf<Deleting>(p, 0)(p, flags);
        } else {
            (route == 0 ? ctx.Original<Destructor>(c.destructor) : Code<Destructor>(c.ourDestructor))(p);
        }
        frees.Stop();
        Log &log = logs[route];
        for (size_t i = 0; i < frees.Count(); ++i) {
            log.push_back(Format("freed %zu%s", frees.Size(i), frees.Pointer(i) == p ? " (the object)" : ""));
        }
        log.push_back(Format("returned the object: %d, freed it: %d", result == p, frees.Freed(p)));
        if (frees.Count() < 10) ctx.Fail("%s destructor: only %zu frees", c.name, frees.Count());
        if (!frees.Freed(p)) ::operator delete(p);
    }
    CompareLogs(ctx, c.name, flags, logs[0], logs[1]);
    if (deleting) CompareLogs(ctx, "the hooked deleting destructor", flags, logs[0], logs[2]);
}

// ---- scripts of random calls ----

void RunCalls(Log &log, const ClassUnderTest &c, cTSProduct *p, vtpair::Side side, unsigned seed)
{
    Rng rng(seed);
    p->AddRef();
    for (int i = 0; i < 60; ++i) {
        const unsigned call = rng() % (kProductCalls + (c.hasGuid ? 2 * kGuidCalls : 0));
        if (call < kProductCalls) {
            CallProduct(log, p, call, rng);
        } else {
            CallGuid(log, static_cast<cTSProduct32BitGUID *>(p), (call - kProductCalls) % kGuidCalls, rng);
        }
        LogAsks(log);
        DumpObject(log, c, p, side);
    }
}

void CheckCalls(difftest::Context &ctx, const ClassUnderTest &c)
{
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    for (unsigned seed = 1; seed <= 250 && ctx.failures.empty(); ++seed) {
        Log logs[3];
        for (int route = 0; route < 3; ++route) {
            manager.Reset(tsfake::Mode::Present);
            cTSProduct *const p = Build(ctx, c, route != 1);
            std::unique_ptr<HookedImage> hooked;
            if (route == 2) {
                hooked = std::make_unique<HookedImage>();
                if (hooked->Count() != kGroupHooks) ctx.Fail("%zu hooks installed", hooked->Count());
            }
            RunCalls(logs[route], c, p, route == 1 ? vtpair::Side::Ours : vtpair::Side::Original, seed);
            delete p;
            if (tsfake::gResourcesCreated != tsfake::gResourcesReleased) ctx.Fail("%s: a string resource leaked", c.name);
        }
        CompareLogs(ctx, c.name, seed, logs[0], logs[1]);
        CompareLogs(ctx, "the hooks", seed, logs[0], logs[2]);
    }
}

// The last Release goes through the table's deleting destructor, and answers 0.
void CheckLastRelease(difftest::Context &ctx, const ClassUnderTest &c)
{
    for (int route = 0; route < 3; ++route) {
        cTSProduct *const p = Build(ctx, c, route != 1);
        std::unique_ptr<HookedImage> hooked;
        if (route == 2) hooked = std::make_unique<HookedImage>();
        p->AddRef();
        p->AddRef();
        const uint32_t kept = p->Release();
        difftest::FreeRecorder frees;
        const uint32_t last = p->Release();
        frees.Stop();
        ++ctx.cases;
        if (kept != 1 || last != 0 || !frees.Freed(p)) {
            ctx.Fail("%s, route %d: Release gave %u then %u, freed %d", c.name, route, kept, last, frees.Freed(p));
        }
    }
}

// ---- CopyTo ----

// Both sides copy between products of the same logging class: the order of every read and write shows.
template <class Product> void CheckCopy(difftest::Context &ctx, uint32_t rva, void(__fastcall *ours)(Product *, void *, Product *))
{
    using Copy = void(__thiscall *)(Product *, Product *);
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    size_t longest = 0;
    for (unsigned seed = 1; seed <= 200 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            manager.Reset(tsfake::Mode::Present);
            LoggingProduct source(1), target(2);
            Rng rng(seed);
            Log unused;
            for (int i = 0; i < 30; ++i) {
                CallProduct(unused, &source, rng() % 17, rng);
                CallProduct(unused, &source, 35 + rng() % 3, rng);
            }
            if (rng() % 2) source.SetGuid(RandomWord(rng));
            if (rng() % 2) source.SetDefaultGuid(RandomWord(rng));
            gCalls.clear();
            if (side == 0) {
                ctx.Original<Copy>(rva)(&source, &target);
            } else {
                ours(&source, nullptr, &target);
            }
            logs[side].swap(gCalls);
            DumpProductMembers(logs[side], &target);
            DumpGuidMembers(logs[side], &target);
            DumpProductMembers(logs[side], &source);
        }
        gCalls.clear();
        CompareLogs(ctx, "CopyTo", seed, logs[0], logs[1]);
        if (logs[0].size() > longest) longest = logs[0].size();
    }
    if (longest < 40) ctx.Fail("CopyTo: at most %zu lines, so no variants were copied", longest);
}

// ---- one of the game's own products ----

// cTSProductRoofPattern (constructor 0xc1655f, destructor 0xc1669d, the last virtual base at +0x1d0): the image's class on the
// image's base parts, and the same class with every hook installed from before its construction to after its destruction.
void CheckDerived(difftest::Context &ctx)
{
    constexpr size_t kBlock = 0x1d8;
    tsfake::ManagerFixture manager(ctx);
    tsfake::gAnswerer = AnswerString;
    for (unsigned seed = 1; seed <= 100 && ctx.failures.empty(); ++seed) {
        Log logs[2];
        for (int route = 0; route < 2; ++route) {
            manager.Reset(tsfake::Mode::Present);
            std::unique_ptr<HookedImage> hooked;
            if (route == 1) hooked = std::make_unique<HookedImage>();
            alignas(8) uint8_t block[kBlock];
            std::memset(block, 0xa5, kBlock);
            Log &log = logs[route];
            ctx.Original<Constructor>(0xc1655f)(block, 1);
            for (size_t at : {0x0, 0x1ac, 0x1b0, 0x1b4, 0x1b8, 0x1bc, 0x1c0, 0x1c4, 0x1c8, 0x1cc, 0x1d0, 0x1d4}) {
                log.push_back(Format("%zx: %x", at, vtpair::WordAt(block, at)));
            }
            auto *const product = reinterpret_cast<cTSProduct32BitGUID *>(block);
            product->AddRef();
            Rng rng(seed);
            for (int i = 0; i < 60; ++i) {
                const unsigned call = rng() % (kProductCalls + kGuidCalls);
                if (call < kProductCalls) {
                    CallProduct(log, product, call, rng);
                } else {
                    CallGuid(log, product, call - kProductCalls, rng);
                }
                LogAsks(log);
                DumpProductMembers(log, block);
                DumpGuidMembers(log, block);
            }
            difftest::FreeRecorder frees;
            ctx.Original<Destructor>(0xc1669d)(block);
            frees.Stop();
            for (size_t i = 0; i < frees.Count(); ++i) log.push_back(Format("freed %zu", frees.Size(i)));
        }
        CompareLogs(ctx, "cTSProductRoofPattern", seed, logs[0], logs[1]);
    }
}

} // namespace

DIFF_TEST(TSProduct_Construct, 0xc1e86d) { CheckConstruct(ctx, kProduct); }
DIFF_TEST(TSProduct32BitGUID_Construct, 0xc1f870) { CheckConstruct(ctx, kGuidProduct); }
DIFF_TEST(TSProduct_Destruct, 0xc1ea12) { CheckDestruct(ctx, kProduct, false, 0); }
DIFF_TEST(TSProduct32BitGUID_Destruct, 0xc1f952) { CheckDestruct(ctx, kGuidProduct, false, 0); }
DIFF_TEST(TSProduct_DeletingDestructor, 0xc1eacf)
{
    for (uint32_t flags : {0u, 1u, 3u, 0xfffffffeu}) CheckDestruct(ctx, kProduct, true, flags);
}
DIFF_TEST(TSProduct32BitGUID_DeletingDestructor, 0xc1f9b8)
{
    for (uint32_t flags : {0u, 1u, 3u, 0xfffffffeu}) CheckDestruct(ctx, kGuidProduct, true, flags);
}
DIFF_TEST(TSProduct_Calls, 0xc1f273) { CheckCalls(ctx, kProduct); }
DIFF_TEST(TSProduct32BitGUID_Calls, 0xc1fb6c) { CheckCalls(ctx, kGuidProduct); }
DIFF_TEST(TSProduct_LastRelease, 0xc1f0be)
{
    CheckLastRelease(ctx, kProduct);
    CheckLastRelease(ctx, kGuidProduct);
}
DIFF_TEST(TSProduct_CopyTo, 0xc1ed50) { CheckCopy<cTSProduct>(ctx, 0xc1ed50, &cTSProductAdapters::CopyTo); }
DIFF_TEST(TSProduct32BitGUID_CopyTo, 0xc1f5de)
{
    CheckCopy<cTSProduct32BitGUID>(ctx, 0xc1f5de, &cTSProduct32BitGUIDAdapters::CopyTo);
}
DIFF_TEST(TSProduct_GameDerivedClass, 0xc1f04c) { CheckDerived(ctx); }

// The words SetGuid hands SetKeyText, and that it does so through the table.
DIFF_TEST(TSProduct32BitGUID_SetGuidKeyText, 0xc1fb6c)
{
    using Set = void(__thiscall *)(void *, uint32_t);
    for (uint32_t guid : {0u, 1u, 0xau, 0x12345678u, 0xffffffffu}) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            // No members of its own: the body wants the face where a whole cTSProduct32BitGUID has it.
            struct Quiet : cTSProduct32BitGUID {
                void SetKeyText(const char *text) override { gCalls.push_back(Quoted(text)); }
            } product;
            static_assert(sizeof(Quiet) == cTSProduct32BitGUID::kSize);
            gCalls.clear();
            void *const face = reinterpret_cast<uint8_t *>(&product) + cTSProduct32BitGUID::kGuidFace;
            if (side == 0) {
                ctx.Original<Set>(0xc1fb6c)(face, guid);
            } else {
                cTSProduct32BitGUIDAdapters::SetGuid(face, nullptr, guid);
            }
            logs[side].swap(gCalls);
            DumpGuidMembers(logs[side], &product);
        }
        CompareLogs(ctx, "SetGuid", guid, logs[0], logs[1]);
        if (logs[0].size() != 2) ctx.Fail("SetGuid: %zu lines", logs[0].size());
    }
}

// The value's assignment (also the game's two other value types of the same shape call it).
DIFF_TEST(TSProduct_CatalogTextAssign, 0x5de4ae)
{
    using CatalogText = cTSProduct::CatalogText;
    using Assign = CatalogText *(__thiscall *)(CatalogText *, const CatalogText *);
    Rng rng(0x5de4ae);
    for (int i = 0; i < 300; ++i) {
        const std::string words[] = {RandomText(rng), RandomText(rng), RandomText(rng), RandomText(rng)};
        const uint32_t price = RandomWord(rng);
        const bool self = i % 10 == 0;
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            CatalogText from(words[0].c_str(), words[1].c_str(), price), to(words[2].c_str(), words[3].c_str(), 77);
            from.mName.mRefCount = 5;
            to.mName.mRefCount = 6;
            to.mDescription.mRefCount = 7;
            const CatalogText *const source = self ? &to : &from;
            CatalogText *const result = side == 0 ? ctx.Original<Assign>(0x5de4ae)(&to, source)
                                                  : cTSProductAdapters::AssignCatalogText(&to, nullptr, source);
            for (const CatalogText *text : {&from, &to}) {
                logs[side].push_back(TextOf(text->mName) + TextOf(text->mDescription) + Format("%x", text->mPrice));
            }
            logs[side].push_back(Format("itself %d", result == &to));
        }
        CompareLogs(ctx, "assign", static_cast<unsigned>(i), logs[0], logs[1]);
    }
}

// The interface's own constructor: its three tables (every slot _purecall) where the object's virtual base table says.
extern "C" int __cdecl _purecall();
DIFF_TEST(ITSProduct32BitGUID_Construct, 0xc15755)
{
    static const int32_t kOffsets[][3] = {{-4, 0x14, 0x20}, {-4, 0x30, 0x18}};
    for (const auto &offsets : kOffsets) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            uint8_t block[0x48];
            std::memset(block, 0x5c, sizeof(block));
            const int32_t *const table = offsets;
            std::memcpy(block + 4, &table, 4);
            const Constructor construct =
                side == 0 ? ctx.Original<Constructor>(0xc15755) : Code<Constructor>(&AN_cITSProduct32BitGUID_Constructor);
            const void *const pure = side == 0 ? GameAddress<void>(0x8261ba) : reinterpret_cast<const void *>(&_purecall);
            Log &log = logs[side];
            log.push_back(Format("itself %d", construct(block, 0) == block));
            const struct {
                size_t at;
                int slots;
            } faces[] = {{0, 5}, {4u + offsets[1], 3}, {4u + offsets[2], 35}};
            for (const auto &face : faces) {
                const void *const *stored;
                std::memcpy(&stored, block + face.at, 4);
                int slots = 0;
                while (slots < face.slots && stored[slots] == pure) ++slots;
                log.push_back(Format("%zx: %d of %d slots", face.at, slots, face.slots));
                if (slots != face.slots) ctx.Fail("side %d: slot %d of the table at %zx", side, slots, face.at);
                std::memset(block + face.at, 0, 4);
            }
            std::memset(block + 4, 0, 4);
            for (uint8_t byte : block) log.push_back(Format("%x", byte));
        }
        CompareLogs(ctx, "constructor", 0, logs[0], logs[1]);
    }
}
