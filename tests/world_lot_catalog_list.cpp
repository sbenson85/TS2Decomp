// cTSLotCatalog differential tests. Side 0 is a catalogue carrying the game's vtables, side 1 our class (virtual calls),
// side 2 the hook adapter on a game-vtable catalogue. The entries, the persist system and the message server are fakes
// that log every call; the option store, the path tests and our DeleteLotData (0x4c73b0, tested in world_lot_catalog_ops.cpp) are stand-ins.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "gz/cGZMessageServer2.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

using Catalog = cTSLotCatalog;
using CA = cTSLotCatalogAdapters;
using Face = cITSLotCatalog;

std::vector<uint32_t> gLog;
std::string gText;

void Log(uint32_t a, uint32_t b = 0)
{
    gLog.push_back(a);
    gLog.push_back(b);
}

struct FakeEntry : cITSLotCatalogEntry {
    uint32_t tag = 0, lotId = 0, refs = 0;
    int32_t index = 0;
    uint16_t rank = 0;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { Log(0x10000 + tag); return ++refs; }
    uint32_t Release() override { Log(0x20000 + tag); return --refs; }
    void SetIndex(int32_t i) override { Log(0x30000 + tag, uint32_t(i)); index = i; }
    void SetBaseLotInfo(cITSBaseLotInfo *) override {}
    void SetFamily(cITSFamily *) override {}
    void SetPicture(cIGZUnknown *) override {}
    void SetValue(int32_t) override {}
    void SetThumbnail(cIGZUnknown *) override {}
    void SetSortRank(uint16_t) override {}
    int32_t GetIndex() override { return index; }
    cITSBaseLotInfo *GetBaseLotInfo() override { return nullptr; }
    cITSFamily *GetFamily() override { return nullptr; }
    cIGZUnknown *GetPicture() override { return nullptr; }
    cIGZString *GetName() override { return nullptr; }
    int32_t GetValue() override { return 0; }
    cIGZUnknown *GetThumbnail() override { return nullptr; }
    uint16_t GetSortRank() override { return rank; }
    void SetLotId(uint32_t id) override { lotId = id; }
    uint32_t GetLotId() override { Log(0x40000 + tag); return lotId; }
};

// The class with its unwritten slots filled, so that it can be built.
struct Built : Catalog {
};

struct Side {
    Built *catalog;
    std::vector<FakeEntry> entries;
    Side(difftest::Context &ctx, int side) : catalog(new Built)
    {
        if (side != 1) {
            const void *base = ctx.image.At<void>(Catalog::kOriginalVTable);
            const void *face = ctx.image.At<void>(Catalog::kOriginalCatalogVTable);
            std::memcpy(static_cast<void *>(catalog), &base, 4);
            std::memcpy(reinterpret_cast<uint8_t *>(catalog) + 8, &face, 4);
        }
        entries.reserve(512);
    }
    FakeEntry *Add(Catalog::EntryList &list, uint32_t lotId, uint16_t rank, int32_t index)
    {
        FakeEntry &e = entries.emplace_back();
        e.tag = uint32_t(entries.size());
        e.lotId = lotId, e.rank = rank, e.index = index;
        list.emplace_back(&e);
        return &e;
    }
    // Random lists, with holes when `holes`.
    void Fill(std::mt19937 &r, uint32_t first, uint32_t second, bool holes)
    {
        const uint16_t ranks[] = {0, 1, 5, 0xfffe, 0xffff};
        for (int which = 0; which < 2; ++which) {
            Catalog::EntryList &list = which ? catalog->mSecondLots : catalog->mLots;
            const uint32_t count = which ? second : first;
            for (uint32_t i = 0; i < count; ++i) {
                const uint32_t lot = r() % 12;
                const uint16_t rank = ranks[r() % 5];
                const int32_t index = int32_t(r() % 9) - 2;
                if (holes && r() % 7 == 0)
                    list.emplace_back();
                else
                    Add(list, lot, rank, index);
            }
        }
    }
    void Dump(std::vector<uint32_t> &out)
    {
        for (const Catalog::EntryList *list : {&catalog->mLots, &catalog->mSecondLots}) {
            out.push_back(0xaaaa0000 + uint32_t(list->size()));
            for (const auto &e : *list) out.push_back(e ? static_cast<FakeEntry *>(e.Get())->tag : 0);
        }
        for (const FakeEntry &e : entries) out.insert(out.end(), {e.refs, uint32_t(e.index)});
    }
    void Destroy()
    {
        catalog->mLots.clear();
        catalog->mSecondLots.clear();
        delete catalog;
    }
};

template <class Fn> void Compare(difftest::Context &ctx, const char *what, Fn run)
{
    std::vector<uint32_t> results[3];
    std::string texts[3];
    for (int side = 0; side < 3; ++side) {
        gLog.clear();
        gText.clear();
        run(side, results[side]);
        results[side].insert(results[side].end(), gLog.begin(), gLog.end());
        texts[side] = gText;
    }
    ++ctx.cases;
    for (int side = 1; side < 3; ++side)
        if (results[side] != results[0] || texts[side] != texts[0])
            ctx.Fail("%s: side %d differs (%s | %s)", what, side, texts[0].c_str(), texts[side].c_str());
}

// ---- stand-ins ----

uint8_t __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Log(id, a * 100 + b * 10 + uint32_t(mask + 1));
    out->FromChar("Q:\\lots\\");
    return 1;
}
uint8_t __cdecl StandEnsure(cRZString *path)
{
    gText += "ensure " + path->mString + ";";
    return 0;
}
uint32_t gExisting;
bool __cdecl StandPathExists(const cIGZString &path)
{
    gText += std::string("exists ") + path.ToChar() + ";";
    if (gExisting == 0) return false;
    --gExisting;
    return true;
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    self->mString = text;
    return self;
}
void __fastcall StandDeleteData(void *, void *, uint32_t lotId) { Log(0x50000, lotId); }
uint8_t __fastcall StandRelease(void *, void *, cIGZString *path, uint32_t flag)
{
    Log(0x60000, flag);
    gText += std::string("release ") + path->ToChar() + ";";
    return 1;
}

// The persist system in its cell: only slot 25 is there.
struct PersistCell {
    void *vtable[48] = {};
    void **object = vtable;
    void *saved = ts2_rva_10faf6c;
    PersistCell()
    {
        vtable[25] = reinterpret_cast<void *>(&StandRelease);
        ts2_rva_10faf6c = &object;
    }
    ~PersistCell() { ts2_rva_10faf6c = saved; }
};

// The constant prefix string the image's static initialiser builds at 0x10134e4.
struct PrefixString {
    uint8_t saved[sizeof(cRZString)];
    cRZString *at;
    explicit PrefixString(difftest::Context &ctx) : at(ctx.image.At<cRZString>(0x10134e4))
    {
        std::memcpy(saved, at, sizeof(saved));
        ::new (at) cRZString("cx_");
    }
    ~PrefixString()
    {
        at->~cRZString();
        std::memcpy(static_cast<void *>(at), saved, sizeof(saved));
    }
};

} // namespace

DIFF_TEST(LotCatalog_QueryInterface, 0x4c66a0)
{
    const uint32_t ids[] = {Catalog::kInterfaceId, 1u, Catalog::kInterfaceId + 1, 0u};
    for (uint32_t riid : ids)
        for (int null = 0; null < 2; ++null)
            Compare(ctx, "QueryInterface", [&](int side, std::vector<uint32_t> &out) {
                Side s(ctx, side);
                void *got = reinterpret_cast<void *>(uintptr_t(0x55));
                void **p = null ? nullptr : &got;
                bool result;
                if (side == 0)
                    result = ctx.Original<bool(__thiscall *)(void *, uint32_t, void **)>(0x4c66a0)(s.catalog, riid, p);
                else if (side == 1)
                    result = s.catalog->QueryInterface(riid, p);
                else
                    result = CA::QueryInterface(s.catalog, nullptr, riid, p);
                uint32_t which = 3;
                if (got == static_cast<void *>(s.catalog)) which = 1;
                if (got == static_cast<void *>(static_cast<Face *>(s.catalog))) which = 2;
                if (!got) which = 0;
                out = {uint32_t(result), which, s.catalog->mRefCount};
                s.Destroy();
            });
}

DIFF_TEST(LotCatalog_ClassID, 0x4c3720)
{
    Compare(ctx, "GetClassID", [&](int side, std::vector<uint32_t> &out) {
        Side s(ctx, side);
        if (side == 0)
            out = {ctx.Original<uint32_t(__thiscall *)(void *)>(0x4c3720)(s.catalog)};
        else
            out = {side == 1 ? s.catalog->GetClassID() : CA::GetClassID(s.catalog, nullptr)};
        s.Destroy();
    });
}

DIFF_TEST(LotCatalog_Destroy, 0x4c1150)
{
    for (uint32_t seed = 0; seed < 40; ++seed)
        for (uint32_t flags = 0; flags < 2; ++flags)
            Compare(ctx, "Destroy", [&](int side, std::vector<uint32_t> &out) {
                std::mt19937 r(seed);
                Side s(ctx, side);
                s.Fill(r, seed % 5, seed % 7, true);
                gLog.clear();
                void *memory = s.catalog;
                size_t sizes[8] = {};
                size_t count;
                bool self;
                {
                    difftest::FreeRecorder frees;
                    if (side == 0)
                        ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4c1150)(memory, flags);
                    else if (side == 1) {
                        if (flags)
                            delete s.catalog;
                        else
                            s.catalog->~Built();
                    } else
                        CA::DeletingDestructor(s.catalog, nullptr, flags);
                    frees.Stop();
                    count = frees.SortedSizes(sizes, 8);
                    self = frees.Freed(memory);
                }
                if (!flags) ::operator delete(memory);
                out = {uint32_t(count), uint32_t(self)};
                for (size_t i = 0; i < count; ++i) out.push_back(uint32_t(sizes[i]));
            });
}

DIFF_TEST(LotCatalog_Init, 0x4c4520)
{
    shape::StandIn option(0x1d0c00, &appinit::GetAppOptionText, &StandOption);
    shape::StandIn ensure(0x1c5031, &folders::EnsureDirectory, &StandEnsure);
    Compare(ctx, "Init", [&](int side, std::vector<uint32_t> &out) {
        Side s(ctx, side);
        Face *face = s.catalog;
        bool result;
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *)>(0x4c4520)(face);
        else
            result = side == 1 ? face->Init() : CA::Init(face, nullptr);
        out = {uint32_t(result)};
        s.Destroy();
    });
}

DIFF_TEST(LotCatalog_Lists, 0x4c3cf0)
{
    for (uint32_t seed = 0; seed < 150; ++seed)
        Compare(ctx, "Lists", [&](int side, std::vector<uint32_t> &out) {
            std::mt19937 r(seed);
            Side s(ctx, side);
            Face *face = s.catalog;
            s.Fill(r, r() % 8, r() % 8, true);
            gLog.clear();
            for (uint32_t second = 0; second < 2; ++second) {
                const bool b = second != 0;
                if (side == 0)
                    out.push_back(ctx.Original<uint32_t(__thiscall *)(void *, bool)>(0x4c3cd0)(face, b));
                else
                    out.push_back(side == 1 ? face->GetLotCount(b) : CA::GetLotCount(face, nullptr, b));
                for (uint32_t index : {0u, 1u, 3u, 6u, 7u, 8u, 0x80000000u, 0xffffffffu}) {
                    cITSLotCatalogEntry *e;
                    if (side == 0)
                        e = ctx.Original<cITSLotCatalogEntry *(__thiscall *)(void *, bool, uint32_t)>(0x4c3cf0)(face, b, index);
                    else
                        e = side == 1 ? face->GetLot(b, index) : CA::GetLot(face, nullptr, b, index);
                    out.push_back(e ? static_cast<FakeEntry *>(e)->tag : 0);
                }
            }
            for (uint32_t id = 0; id < 13; ++id) {
                bool has;
                if (side == 0)
                    has = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x4c45e0)(s.catalog, id);
                else
                    has = side == 1 ? s.catalog->HasLot(id) : CA::HasLot(s.catalog, nullptr, id);
                out.push_back(has);
            }
            bool result;
            if (side == 0)
                result = ctx.Original<bool(__thiscall *)(void *)>(0x4c7e60)(face);
            else
                result = side == 1 ? face->Shutdown() : CA::Shutdown(face, nullptr);
            out.push_back(result);
            s.Dump(out);
            s.Destroy();
        });
}

DIFF_TEST(LotCatalog_Sort, 0x4c7e80)
{
    // Short lists take the insertion sort, long ones partition first.
    for (uint32_t seed = 0; seed < 300; ++seed)
        Compare(ctx, "SortLists", [&](int side, std::vector<uint32_t> &out) {
            std::mt19937 r(seed);
            Side s(ctx, side);
            const uint32_t first = seed % 3 ? r() % 40 : 30 + r() % 200;
            s.Fill(r, first, r() % 36, false);
            gLog.clear();
            if (side == 0)
                ctx.Original<void(__thiscall *)(void *)>(0x4c7e80)(s.catalog);
            else if (side == 1)
                s.catalog->SortLists();
            else
                CA::SortLists(s.catalog, nullptr);
            s.Dump(out);
            s.Destroy();
        });
}

DIFF_TEST(LotCatalog_Remove, 0x4c71f0)
{
    PrefixString prefix(ctx);
    PersistCell persist;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn deleteData(0x4c73b0, &Catalog::DeleteLotData, &StandDeleteData);
    for (uint32_t seed = 0; seed < 300; ++seed)
        Compare(ctx, "RemoveLot", [&](int side, std::vector<uint32_t> &out) {
            std::mt19937 r(seed);
            Side s(ctx, side);
            // A null entry after the match would be renumbered through a null pointer, so no holes here but in front.
            if (seed % 4 == 0) s.catalog->mLots.emplace_back();
            s.Fill(r, r() % 9, r() % 4, false);
            const uint32_t lot = r() % 12;
            const bool deleteIt = r() % 2 != 0;
            FakeEntry probe;
            probe.tag = 999, probe.lotId = lot;
            gLog.clear();
            Face *face = s.catalog;
            if (seed % 5 == 0) { // through slot 10, which always deletes the data
                if (side == 0)
                    ctx.Original<void(__thiscall *)(void *, cITSLotCatalogEntry *)>(0x4c71d0)(face, &probe);
                else if (side == 1)
                    face->RemoveEntry(&probe);
                else
                    CA::RemoveEntry(face, nullptr, &probe);
            } else if (side == 0)
                ctx.Original<void(__thiscall *)(void *, uint32_t, bool)>(0x4c71f0)(s.catalog, lot, deleteIt);
            else if (side == 1)
                s.catalog->RemoveLot(lot, deleteIt);
            else
                CA::RemoveLot(s.catalog, nullptr, lot, deleteIt);
            s.Dump(out);
            s.Destroy();
        });
}

DIFF_TEST(LotCatalog_PackageName, 0x4c3d50)
{
    PrefixString prefix(ctx);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn option(0x1d0c00, &appinit::GetAppOptionText, &StandOption);
    shape::StandIn exists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    for (uint32_t used = 0; used < 14; ++used)
        for (int slot = 0; slot < 2; ++slot)
            Compare(ctx, "FindFreePackageName", [&](int side, std::vector<uint32_t> &out) {
                Side s(ctx, side);
                Face *face = s.catalog;
                cRZString name("previous");
                int32_t number = -7;
                gExisting = used;
                if (!slot) { // the search itself, a static __cdecl
                    if (side == 0)
                        ctx.Original<void(__cdecl *)(cIGZString *, int32_t *)>(0x4c3d50)(&name, &number);
                    else
                        Catalog::FindFreePackageName(&name, &number);
                } else {
                    if (side == 0)
                        ctx.Original<void(__thiscall *)(void *, cIGZString *, int32_t *)>(0x4c3d30)(face, &name, &number);
                    else if (side == 1)
                        face->GetFreePackageName(&name, &number);
                    else
                        CA::GetFreePackageName(face, nullptr, &name, &number);
                }
                gText += name.mString;
                out = {uint32_t(number)};
                s.Destroy();
            });
}

DIFF_TEST(LotCatalog_CharacterName, 0x4c3c60)
{
    PrefixString prefix(ctx);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    for (const char *character : {"", "Sim", "a longer character name of some forty characters"})
        for (uint32_t id : {0u, 1u, 0xabcdef01u, 0xffffffffu})
            Compare(ctx, "GetCharacterName", [&](int side, std::vector<uint32_t> &) {
                Side s(ctx, side);
                Face *face = s.catalog;
                cRZString in(character), out("old");
                if (side == 0)
                    ctx.Original<void(__thiscall *)(void *, cIGZString *, uint32_t, cIGZString *)>(0x4c3c60)(face, &in, id, &out);
                else if (side == 1)
                    face->GetCharacterName(&in, id, &out);
                else
                    CA::GetCharacterName(face, nullptr, &in, id, &out);
                gText = out.mString;
                s.Destroy();
            });
}

namespace {
bool __fastcall StandPost(void *, void *, cIGZMessage2 *message, bool urgent)
{
    message->AddRef();
    const uint32_t refs = message->Release();
    Log(message->GetType(), refs * 2 + urgent);
    return true;
}
void *__cdecl StandNoMemory(uint32_t bytes)
{
    Log(0x50000, bytes);
    return nullptr;
}
} // namespace

DIFF_TEST(LotCatalog_PostMessage, 0x4c6600)
{
    svcfx::AllocatorScope allocator;
    void *vtable[14] = {};
    vtable[4] = reinterpret_cast<void *>(&StandPost);
    void **server = vtable;
    void *const saved = ts2_rva_10f519c;
    ts2_rva_10f519c = &server;
    for (uint32_t type : {0u, 0xec06fdd1u, 0xffffffffu})
        Compare(ctx, "PostCatalogMessage", [&](int side, std::vector<uint32_t> &) {
            if (side == 0)
                ctx.Original<void(__cdecl *)(uint32_t)>(0x4c6600)(type);
            else
                Catalog::PostCatalogMessage(type);
        });
    // The allocation fails: the request is made, nothing is posted.
    {
        shape::StandIn noMemory(0x1be3b0, &RZMemory::Malloc, &StandNoMemory);
        Compare(ctx, "PostCatalogMessage without memory", [&](int side, std::vector<uint32_t> &) {
            if (side == 0)
                ctx.Original<void(__cdecl *)(uint32_t)>(0x4c6600)(0xec06fdd1u);
            else
                Catalog::PostCatalogMessage(0xec06fdd1u);
        });
    }
    ts2_rva_10f519c = saved;
}
