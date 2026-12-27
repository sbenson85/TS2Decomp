// Differential tests for nTSSG::cSC4Importer (src/sg/cSC4Importer.cpp):
//   0x3a6a30 ctor, 0x3a6b10 dtor, 0x3a7500 Close, 0x3a7ac0 ReadSubfileCount, 0x3a8610 ResetTerrainSize,
//   0x3a8660 IsCurrent, 0x3a8690 Open, 0x3a8720 AcquireNeighborhoodRefs, 0x3a87f0 LoadFlora,
//   0x3a8950 ReadFloraRecord, 0x3a8a00 ReadHeader, 0x3a92c0 LoadTerrain, 0x3a9530 SkipRecordHeader,
//   0x3a96a0 ConvertPosition, 0x3a7c00 InitRoadPieces, 0x3a9310 LoadTerrainHeights, 0x3a95e0 SkipRecordEntry,
//   0x3a75a0 ScaleHeight, 0x3a75b0 ToTerrainVertex, 0x3a7540 DecodeConnections, 0x3a8a70 ReadNetworkTile,
//   0x3a8f90 ReadModelNetworkTile, 0x3a94c0 ReadPrebuiltNetworkTile, 0x3a90b0 LoadNetworkTiles,
//   0x3a7040 ReadModelNetworkTiles, 0x3a7360 ReadPrebuiltNetworkTiles, 0x3a87c0 LoadModelNetworkTiles,
//   0x3a7220 PlaceRoads, 0x3a71e0 PlaceModelRoads, 0x3a7950 PlaceRoadPieces, 0x3a8430 PlaceRoadPiece,
//   0x3a7260 PlaceRoadProp, 0x3a75d0 PlaceModelRoad, 0x3a6bf0 PlaceFlora, and the network tile's constructor
//   0x3a69a0, copy constructor 0x3a67f0 and destructor 0x3a6b00.
// Every interface the importer talks to is a logging fake: each call is logged with its arguments (floats as bits,
// pointed-to vectors and quads by value, objects by fake name), so both sides must make the same calls in the same
// order with the same values.
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSerialRecord.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "sg/cSC4Importer.h"
#include "ts/cITSGlobals.h"
#include "app/ReportText.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <map>
#include <new>
#include <string>
#include <utility>
#include <vector>

namespace {

using nTSSG::cSC4Importer;
using nTSSG::SC4FloraRecord;
using nTSSG::SC4Header;
using nTSSG::SC4ModelNetworkTile;
using nTSSG::SC4ModelNetworkTileList;
using nTSSG::SC4NetworkTile;
using nTSSG::SC4NetworkTileList;
using nTSSG::SC4RoadPiece;

std::vector<std::string> gLog;
void Log(const std::string &s) { gLog.push_back(s); }
void Check(difftest::Context &ctx, bool ok, const char *msg)
{
    ++ctx.cases;
    if (!ok) ctx.Fail("%s", msg);
}
std::string Hex(uint32_t v)
{
    char buf[12];
    std::snprintf(buf, sizeof(buf), "%x", v);
    return buf;
}
uint32_t Bits(float f)
{
    uint32_t u;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}
float FloatOf(uint32_t u)
{
    float f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}
// Compares two sides' call logs, naming the first line that differs.
void CheckLogs(difftest::Context &ctx, const std::vector<std::string> &a, const std::vector<std::string> &b,
               const char *msg)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s: line %u: orig '%s' ours '%s' (%u vs %u lines)", msg, static_cast<unsigned>(i),
             i < a.size() ? a[i].c_str() : "<end>", i < b.size() ? b[i].c_str() : "<end>",
             static_cast<unsigned>(a.size()), static_cast<unsigned>(b.size()));
}
// Compares two byte dumps, naming the first offset that differs.
void CheckBytes(difftest::Context &ctx, const std::string &a, const std::string &b, const char *msg)
{
    ++ctx.cases;
    if (a == b) return;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s: offset 0x%x: orig %02x ours %02x (%u vs %u bytes)", msg, static_cast<unsigned>(i),
             i < a.size() ? static_cast<uint8_t>(a[i]) : 0u, i < b.size() ? static_cast<uint8_t>(b[i]) : 0u,
             static_cast<unsigned>(a.size()), static_cast<unsigned>(b.size()));
}
std::string Bytes(const void *p, size_t n) { return std::string(static_cast<const char *>(p), n); }

// ---- Generic logging fake (occupants, terrain, neighborhood, catalog, globals, occupant manager) ----
// Each configured slot logs "name:slot(args)". Argument kinds: d dword, b byte (bools), f float bits, p object (by
// fake name), 3 / 4 / q pointer to 3, 4 or 20 floats (logged by value). Slots 1 and 2 count references.
std::map<uintptr_t, std::string> gNames;
std::string NameOf(uint32_t p)
{
    if (!p) return "null";
    auto it = gNames.find(p);
    return it == gNames.end() ? "?" + Hex(p) : it->second;
}

constexpr int kRecSlots = 80;
constexpr int kRecMaxArgs = 5;

struct Rec {
    void **vptr = vt;
    void *vt[kRecSlots]{};
    std::string name;
    int32_t refs = 0;
    std::string kinds[kRecSlots];
    uint32_t ret[kRecSlots]{};
    float fret[kRecSlots]{};

    explicit Rec(const char *n);
    ~Rec() { gNames.erase(reinterpret_cast<uintptr_t>(this)); }
    Rec(const Rec &) = delete;
    Rec &operator=(const Rec &) = delete;
    Rec &On(int slot, const char *k, uint32_t r = 0);
    Rec &OnP(int slot, const char *k, const void *p)
    {
        return On(slot, k, static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)));
    }
    Rec &OnF(int slot, const char *k, float r);

    std::string Format(int slot, const uint32_t *a, int n) const
    {
        std::string s = name + ":" + std::to_string(slot) + "(";
        for (int i = 0; i < n; ++i) {
            const char c = i < static_cast<int>(kinds[slot].size()) ? kinds[slot][i] : 'd';
            if (i) s += ",";
            switch (c) {
            case 'b': s += Hex(a[i] & 0xff); break;
            case 'p': s += NameOf(a[i]); break;
            case '3':
            case '4':
            case 'q': {
                const int count = c == '3' ? 3 : c == '4' ? 4 : 20;
                const auto *f = reinterpret_cast<const uint32_t *>(static_cast<uintptr_t>(a[i]));
                s += "[";
                for (int j = 0; j < count; ++j) s += (j ? " " : "") + Hex(f[j]);
                s += "]";
                break;
            }
            default: s += Hex(a[i]); break;
            }
        }
        return s + ")";
    }
    uint32_t Call(int slot, const uint32_t *a, int n)
    {
        Log(Format(slot, a, n));
        if (slot == 1) return static_cast<uint32_t>(++refs);
        if (slot == 2) return static_cast<uint32_t>(--refs);
        return ret[slot];
    }
    float FCall(int slot, const uint32_t *a, int n)
    {
        Log(Format(slot, a, n));
        float v = fret[slot];
        for (int i = 0; i < n; ++i) {
            const char c = i < static_cast<int>(kinds[slot].size()) ? kinds[slot][i] : 'd';
            v += (c == 'f' ? FloatOf(a[i]) : static_cast<float>(static_cast<int32_t>(a[i]))) * (0.5f + 0.25f * i);
        }
        return v;
    }
};

template <size_t> using U32 = uint32_t;
template <int S, class Seq> struct Thunk;
template <int S, size_t... I> struct Thunk<S, std::index_sequence<I...>> {
    static uint32_t __fastcall F(Rec *s, void *, U32<I>... a)
    {
        const uint32_t v[] = {0u, a...};
        return s->Call(S, v + 1, static_cast<int>(sizeof...(I)));
    }
    static float __fastcall G(Rec *s, void *, U32<I>... a)
    {
        const uint32_t v[] = {0u, a...};
        return s->FCall(S, v + 1, static_cast<int>(sizeof...(I)));
    }
};
using SlotThunks = void *[kRecMaxArgs + 1][2];
template <int S, size_t... N> void FillSlot(SlotThunks &t, std::index_sequence<N...>)
{
    ((t[N][0] = reinterpret_cast<void *>(&Thunk<S, std::make_index_sequence<N>>::F),
      t[N][1] = reinterpret_cast<void *>(&Thunk<S, std::make_index_sequence<N>>::G)),
     ...);
}
template <size_t... S> void FillAll(SlotThunks (&t)[kRecSlots], std::index_sequence<S...>)
{
    (FillSlot<static_cast<int>(S)>(t[S], std::make_index_sequence<kRecMaxArgs + 1>{}), ...);
}
const SlotThunks *Thunks()
{
    static SlotThunks table[kRecSlots]{};
    static const bool filled = (FillAll(table, std::make_index_sequence<kRecSlots>{}), true);
    (void)filled;
    return table;
}

Rec::Rec(const char *n) : name(n)
{
    gNames[reinterpret_cast<uintptr_t>(this)] = name;
    On(1, "");
    On(2, "");
}
Rec &Rec::On(int slot, const char *k, uint32_t r)
{
    kinds[slot] = k;
    ret[slot] = r;
    vt[slot] = Thunks()[slot][std::strlen(k)][0];
    return *this;
}
Rec &Rec::OnF(int slot, const char *k, float r)
{
    kinds[slot] = k;
    fret[slot] = r;
    vt[slot] = Thunks()[slot][std::strlen(k)][1];
    return *this;
}

// ---- Fake cIGZPersistDBSerialRecord ----
// Each field type reads from its own queue; floats past the queue's end are 0.25, 0.5, 0.75, ... (distinct per read).
struct FakeSerialRecord {
    void **vptr = vt;
    void *vt[62]{};
    int32_t refs = 0;
    std::vector<uint8_t> u8s;
    std::vector<uint16_t> u16s;
    std::vector<uint32_t> u32s;
    std::vector<float> f32s;
    std::vector<int8_t> s8s;
    size_t i8 = 0, i16 = 0, i32 = 0, if32 = 0, is8 = 0, fextra = 0;
    uint32_t pos = 0;
    Rec *variant = nullptr;

    static uint32_t __fastcall Release(FakeSerialRecord *s, void *)
    {
        --s->refs;
        Log("SerialRelease");
        return static_cast<uint32_t>(s->refs);
    }
    static bool __fastcall GetU8(FakeSerialRecord *s, void *, uint8_t *dst, uint32_t count)
    {
        *dst = s->i8 < s->u8s.size() ? s->u8s[s->i8++] : 0;
        Log("GetU8:" + std::to_string(count) + "=" + std::to_string(*dst));
        return true;
    }
    static bool __fastcall GetS8(FakeSerialRecord *s, void *, int8_t *dst, uint32_t count)
    {
        *dst = s->is8 < s->s8s.size() ? s->s8s[s->is8++] : 0;
        Log("GetS8:" + std::to_string(count) + "=" + std::to_string(*dst));
        return true;
    }
    static bool __fastcall GetU16(FakeSerialRecord *s, void *, uint16_t *dst, uint32_t count)
    {
        *dst = s->i16 < s->u16s.size() ? s->u16s[s->i16++] : 0;
        Log("GetU16:" + std::to_string(count) + "=" + std::to_string(*dst));
        return true;
    }
    static bool __fastcall GetU32(FakeSerialRecord *s, void *, uint32_t *dst, uint32_t count)
    {
        *dst = s->i32 < s->u32s.size() ? s->u32s[s->i32++] : 0;
        Log("GetU32:" + std::to_string(count) + "=" + std::to_string(*dst));
        return true;
    }
    static bool __fastcall GetF32(FakeSerialRecord *s, void *, float *dst, uint32_t count)
    {
        *dst = s->if32 < s->f32s.size() ? s->f32s[s->if32++] : 0.25f * static_cast<float>(++s->fextra);
        Log("GetF32:" + std::to_string(count));
        return true;
    }
    static bool __fastcall GetVariant(FakeSerialRecord *s, void *, void **out)
    {
        Log("GetVariant");
        *out = s->variant;
        return true;
    }
    static uint32_t __fastcall GetPos(FakeSerialRecord *s, void *)
    {
        Log("GetPos:" + std::to_string(s->pos));
        return s->pos;
    }
    static bool __fastcall SeekAbs(FakeSerialRecord *s, void *, uint32_t p)
    {
        s->pos = p;
        Log("SeekAbs:" + std::to_string(p));
        return true;
    }
    static bool __fastcall SeekRel(FakeSerialRecord *s, void *, int32_t d)
    {
        s->pos = static_cast<uint32_t>(static_cast<int32_t>(s->pos) + d);
        Log("SeekRel:" + std::to_string(d));
        return true;
    }

    FakeSerialRecord()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[4] = reinterpret_cast<void *>(&GetU8);
        vt[6] = reinterpret_cast<void *>(&GetS8);
        vt[8] = reinterpret_cast<void *>(&GetU16);
        vt[12] = reinterpret_cast<void *>(&GetU32);
        vt[20] = reinterpret_cast<void *>(&GetF32);
        vt[26] = reinterpret_cast<void *>(&GetVariant);
        vt[54] = reinterpret_cast<void *>(&GetPos);
        vt[55] = reinterpret_cast<void *>(&SeekAbs);
        vt[56] = reinterpret_cast<void *>(&SeekRel);
    }
};

// ---- Fake cIGZPersistDBRecord ----
struct FakeDBRecord {
    void **vptr = vt;
    void *vt[16]{};
    int32_t refs = 0;
    FakeSerialRecord *serial = nullptr;
    bool qiOk = true;

    static bool __fastcall QI(FakeDBRecord *s, void *, uint32_t iid, void **out)
    {
        Log("RecQI:" + std::to_string(iid));
        if (s->qiOk && s->serial) {
            ++s->serial->refs;
            *out = s->serial;
            return true;
        }
        *out = nullptr;
        return false;
    }
    static uint32_t __fastcall Release(FakeDBRecord *s, void *)
    {
        --s->refs;
        Log("RecRelease");
        return static_cast<uint32_t>(s->refs);
    }
    FakeDBRecord()
    {
        vt[0] = reinterpret_cast<void *>(&QI);
        vt[2] = reinterpret_cast<void *>(&Release);
    }
};

// ---- Fake cIGZPersistDBSegment ----
struct FakeSegment {
    void **vptr = vt;
    void *vt[33]{};
    int32_t refs = 0;
    bool initOk = true;
    uint8_t openRet = 1;
    bool isOpen = false;
    bool openRecordOk = true;
    FakeDBRecord *recordToReturn = nullptr;
    SC4Header headerToRead{};
    uint32_t readRetSize = sizeof(SC4Header);

    static std::string Key(const cGZPersistResourceKey *k)
    {
        return std::to_string(k->type) + ":" + std::to_string(k->group) + ":" + std::to_string(k->instance);
    }
    static uint32_t __fastcall Release(FakeSegment *s, void *)
    {
        --s->refs;
        Log("SegRelease");
        return static_cast<uint32_t>(s->refs);
    }
    static bool __fastcall Init(FakeSegment *s, void *)
    {
        Log("SegInit");
        return s->initOk;
    }
    static bool __fastcall Shutdown(FakeSegment *, void *)
    {
        Log("SegShutdown");
        return true;
    }
    static uint8_t __fastcall Open(FakeSegment *s, void *, bool read, bool write)
    {
        Log("SegOpen:" + std::to_string(read ? 1 : 0) + ":" + std::to_string(write ? 1 : 0));
        return s->openRet;
    }
    static bool __fastcall IsOpen(FakeSegment *s, void *)
    {
        Log("SegIsOpen:" + std::to_string(s->isOpen ? 1 : 0));
        return s->isOpen;
    }
    static uint8_t __fastcall Close(FakeSegment *, void *)
    {
        Log("SegClose");
        return 1;
    }
    static bool __fastcall SetPath(FakeSegment *, void *, const cIGZString *path)
    {
        Log("SegSetPath:" + std::string(path ? path->ToChar() : "<null>"));
        return true;
    }
    static uint32_t __fastcall GetRecordSize(FakeSegment *, void *, const cGZPersistResourceKey *k)
    {
        Log("SegRecSize:" + Key(k));
        return 0x100;
    }
    static bool __fastcall OpenRecord(FakeSegment *s, void *, const cGZPersistResourceKey *k, void **out, uint32_t mode)
    {
        Log("SegOpenRec:" + Key(k) + ":" + std::to_string(mode));
        if (s->openRecordOk && s->recordToReturn) {
            ++s->recordToReturn->refs;
            *out = s->recordToReturn;
            return true;
        }
        *out = nullptr;
        return false;
    }
    static bool __fastcall CloseRecord(FakeSegment *, void *, void *rec)
    {
        Log("SegCloseRec:" + std::string(rec ? "rec" : "null"));
        return true;
    }
    static uint32_t __fastcall ReadRecord(FakeSegment *s, void *, const cGZPersistResourceKey *k, void *data,
                                          uint32_t *size)
    {
        Log("SegReadRec:" + Key(k) + ":" + std::to_string(*size));
        std::memcpy(data, &s->headerToRead, sizeof(SC4Header));
        return s->readRetSize;
    }

    FakeSegment()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[3] = reinterpret_cast<void *>(&Init);
        vt[4] = reinterpret_cast<void *>(&Shutdown);
        vt[5] = reinterpret_cast<void *>(&Open);
        vt[7] = reinterpret_cast<void *>(&IsOpen);
        vt[9] = reinterpret_cast<void *>(&Close);
        vt[12] = reinterpret_cast<void *>(&SetPath);
        vt[21] = reinterpret_cast<void *>(&GetRecordSize);
        vt[22] = reinterpret_cast<void *>(&OpenRecord);
        vt[24] = reinterpret_cast<void *>(&CloseRecord);
        vt[27] = reinterpret_cast<void *>(&ReadRecord);
    }
};

// A segment whose every record is `serial` (the subfile directory and the subfile records share its queues).
struct FakeStore {
    FakeSerialRecord ser;
    FakeDBRecord rec;
    FakeSegment seg;
    FakeStore()
    {
        rec.serial = &ser;
        seg.recordToReturn = &rec;
    }
    cIGZPersistDBSegment *Segment() { return reinterpret_cast<cIGZPersistDBSegment *>(&seg); }
    cIGZPersistDBSerialRecord *Serial() { return reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser); }
    // The subfile directory naming one subfile, then each record's 12-byte prefix is pushed by Record().
    void Directory(uint32_t type, uint32_t count) { ser.u32s.insert(ser.u32s.end(), {1u, 1u, 0u, type, count}); }
    void Record() { ser.u32s.insert(ser.u32s.end(), {0x200u, 0u, 0u}); }
};

struct FakeCOM {
    void **vptr = vt;
    void *vt[8]{};
    FakeSegment *seg = nullptr;
    static bool __fastcall GetClassObject(FakeCOM *s, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        Log("COM:" + std::to_string(clsid) + ":" + std::to_string(iid));
        ++s->seg->refs;
        *out = s->seg;
        return true;
    }
    FakeCOM() { vt[3] = reinterpret_cast<void *>(&GetClassObject); }
};

FakeCOM *gCom = nullptr;
Rec *gGlobals = nullptr;
cIGZCOM *__cdecl StandCom() { return reinterpret_cast<cIGZCOM *>(gCom); }
cITSGlobals *__cdecl StandGlobals() { return reinterpret_cast<cITSGlobals *>(gGlobals); }

// The neighborhood, its terrain and occupant manager, the catalog and the occupants the importer creates.
struct World {
    Rec G{"G"}, N{"N"}, T{"T"}, OM{"OM"}, C{"C"}, R{"R"}, MR{"MR"}, P{"P"}, F{"F"}, Res{"Res"}, Root{"Root"};
    explicit World(bool catalog = true, bool extra = true)
    {
        G.OnP(6, "", &N).OnP(11, "", &T).OnP(12, "", &OM).OnP(16, "", catalog ? &C : nullptr);
        N.OnF(50, "", 10.0f).On(51, "dd").On(52, "", 64).On(53, "", 48);
        T.On(6, "", 1).On(7, "", 1).On(8, "ddfb").On(9, "d").OnF(10, "dd", 3.0f).OnF(11, "ff", 1.5f).On(15, "f");
        OM.On(3, "", 1).On(4, "", 1).On(6, "p").OnP(12, "", &F).OnP(14, "", &R).OnP(16, "", &MR).OnP(18, "", &P);
        C.OnP(72, "d", extra ? &Res : nullptr).OnP(73, "", &Root);
        R.OnP(3, "", &R).On(4, "q").On(5, "3").On(6, "d").On(8, "d").On(10, "bb").On(12, "b").On(17, "b");
        MR.OnP(3, "", &R).On(4, "3").On(7, "4");
        P.OnP(3, "", &P).On(4, "p").On(5, "3").On(6, "f");
        F.OnP(3, "", &F).On(4, "p").On(5, "3").On(6, "f");
        gGlobals = &G;
    }
    void Attach(cSC4Importer *imp, bool terrain = true, bool occupants = true)
    {
        imp->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&N);
        imp->mTerrain = terrain ? reinterpret_cast<cITSNHoodTerrain *>(&T) : nullptr;
        imp->mOccupantManager = occupants ? reinterpret_cast<cITSNHoodOccupantManager *>(&OM) : nullptr;
    }
};

void Detach(cSC4Importer *imp)
{
    imp->mNeighborhood = nullptr;
    imp->mTerrain = nullptr;
    imp->mOccupantManager = nullptr;
    imp->mSegment = nullptr;
}

std::string DumpPieces(const cSC4Importer *imp)
{
    std::string s;
    for (int m = 0; m < 16; ++m) {
        s += "|" + std::to_string(m) + ":";
        for (const SC4RoadPiece &p : imp->mRoadPieces[m])
            s += Hex(p.dx) + "," + Hex(p.dy) + "," + Hex(p.kind) + "," + Hex(p.rotation) + "," + Hex(p.mask) + ";";
    }
    return s;
}

// A tile's bytes, then its triangles. Left out: its triangle vector's pointers and the 3 padding bytes after
// orientation (which the image's copy constructor skips); for tiles in a loaded list (`listed`), also the fields no
// reader writes (unidentifiedA0, B0, B4), which the list's copy takes from the loader's uninitialised local tile, and a
// model tile's extra values when it has none.
constexpr size_t kTilePadAt = offsetof(SC4NetworkTile, orientation) + 1, kTilePadSize = 3;
std::string DumpTile(const SC4NetworkTile *t, size_t size, bool listed = false)
{
    std::vector<uint8_t> b(reinterpret_cast<const uint8_t *>(t), reinterpret_cast<const uint8_t *>(t) + size);
    auto blank = [&](size_t at, size_t n) { std::memset(b.data() + at, 0, n); };
    blank(kTilePadAt, kTilePadSize);
    blank(offsetof(SC4NetworkTile, triangles), sizeof(t->triangles));
    if (listed) {
        blank(offsetof(SC4NetworkTile, unidentifiedA0), 4);
        blank(offsetof(SC4NetworkTile, unidentifiedB0), 8);
        if (size == sizeof(SC4ModelNetworkTile) && !static_cast<const SC4ModelNetworkTile *>(t)->hasExtra)
            blank(offsetof(SC4ModelNetworkTile, extraValue), sizeof(float) * 4);
    }
    std::string s = Bytes(b.data(), b.size());
    s += "#" + std::to_string(t->triangles.size()) + "#";
    if (!t->triangles.empty()) s += Bytes(t->triangles.data(), t->triangles.size() * sizeof(t->triangles[0]));
    return s;
}

// The serial fields one network tile record holds (floats come from the float queue's distinct fallbacks).
struct TileSpec {
    uint16_t version = 5;
    uint8_t present = 7;
    bool headerOk = true;
    bool connectionsOk = true;
    uint8_t extras = 0;
    uint32_t triangles = 0;
    uint32_t roadType = 0x4b00;
    uint32_t connections = 0x00020002;
    uint8_t orientation = 0x83;
    bool Valid() const { return version >= 4 && version <= 8 && headerOk && connectionsOk; }
};
void FeedTile(FakeSerialRecord &s, const TileSpec &t)
{
    s.u16s.push_back(t.version);
    if (t.version < 4 || t.version > 8) return;
    if (!t.headerOk) {
        s.u16s.push_back(3);
        return;
    }
    s.u16s.insert(s.u16s.end(), {4, 2, 2});
    s.u32s.push_back(0); // no header sub-entries
    if (t.version >= 5) s.u8s.push_back(t.present);
    for (uint8_t i = 0; i < 16; ++i) s.u8s.push_back(static_cast<uint8_t>(0x10 + i));
    s.u32s.push_back(t.roadType);
    s.u32s.push_back(0x64);
    s.u8s.push_back(t.orientation);
    s.u16s.push_back(t.connectionsOk ? 2 : 1);
    if (!t.connectionsOk) return;
    s.u8s.push_back(t.extras);
    s.u8s.push_back(1);
    s.u32s.push_back(t.connections);
    for (uint8_t e = 0; e < t.extras; ++e) {
        s.u8s.push_back(static_cast<uint8_t>(2 + e));
        s.u32s.push_back(0x200u << (8 * e));
    }
    s.u32s.push_back(t.triangles);
    for (uint32_t i = 0; i < t.triangles; ++i) {
        s.u32s.push_back(0x700 + i);
        for (uint8_t c = 0; c < 12; ++c) s.u8s.push_back(static_cast<uint8_t>(0x40 + c + i));
    }
    s.u32s.insert(s.u32s.end(), {0xa1u, 0xa2u, 0xb8u, 0xbcu, 0xc0u});
}
void FeedModelTile(FakeSerialRecord &s, uint16_t version, const TileSpec &t, uint32_t hasExtra)
{
    s.u16s.push_back(version);
    if (version != 3 && version != 4) return;
    FeedTile(s, t);
    if (t.Valid()) s.u32s.push_back(hasExtra);
}
void FeedPrebuiltTile(FakeSerialRecord &s, uint16_t version, uint16_t modelVersion, const TileSpec &t)
{
    s.u16s.push_back(version);
    if (version != 2) return;
    FeedModelTile(s, modelVersion, t, 1);
    if ((modelVersion == 3 || modelVersion == 4) && t.Valid()) s.u8s.push_back(3);
}

// A tile in 0x5a-filled memory (so unwritten fields show), built by our constructor on both sides.
struct TileMem {
    alignas(8) uint8_t mem[sizeof(SC4ModelNetworkTile)];
    SC4ModelNetworkTile *tile;
    TileMem()
    {
        std::memset(mem, 0x5a, sizeof(mem));
        tile = ::new (mem) SC4ModelNetworkTile;
    }
    ~TileMem() { tile->~SC4ModelNetworkTile(); }
};

// A plain network tile on terrain tile (tx, ty) with the given type and connections.
SC4NetworkTile MakeTile(float tx, float ty, uint32_t roadType, uint32_t connections, uint8_t orientation = 1)
{
    SC4NetworkTile t;
    for (int i = 0; i < 4; ++i) {
        t.corners[i] = {};
        t.corners[i].pos[0] = tx * 10.0f + (i >= 2 ? 10.0f : 0.0f) + 0.3f;
        t.corners[i].pos[1] = ty * 10.0f + (i == 1 || i == 2 ? 10.0f : 0.0f) - 0.2f;
        t.corners[i].pos[2] = 1.0f + 0.5f * i;
        t.corners[i].uv[0] = 0.125f * i;
        t.corners[i].uv[1] = 1.0f - 0.125f * i;
    }
    t.roadType = roadType;
    t.unidentified64 = 0x64;
    t.orientation = orientation;
    t.connections = connections;
    t.position[0] = tx * 10.0f + 5.0f;
    t.position[1] = ty * 10.0f + 5.0f;
    t.position[2] = 2.5f;
    return t;
}
SC4ModelNetworkTile MakeModelTile(uint32_t connections, uint8_t orientation, int matrixKind)
{
    SC4ModelNetworkTile t;
    static_cast<SC4NetworkTile &>(t) = MakeTile(3.0f, 4.0f, 0x4b00, connections, orientation);
    static const float kMatrices[3][9] = {
        {1, 0, 0, 0, 1, 0, 0, 0, 1},
        {0, 0, -1, 0, 1, 0, 1, 0, 0},
        {0.6f, 0.8f, 0, -0.8f, 0.6f, 0, 0, 0, 1},
    };
    std::memcpy(t.matrix, kMatrices[matrixKind], sizeof(t.matrix));
    t.modelPos[0] = 31.0f;
    t.modelPos[1] = 42.5f;
    t.modelPos[2] = 3.25f;
    t.hasExtra = 0;
    t.extraValue = 0;
    t.extraPos[0] = t.extraPos[1] = t.extraPos[2] = 0;
    return t;
}

// PlaceFlora's clock read (cRZTime's constructor, inlined in the image): the image's localtime wrapper (0x82fb8c) ends
// in its CRT's time zone initialisation, which the harness leaves undone, so it runs our C runtime's instead, and the
// image's day epoch, time zone and daylight globals are set to ours (as in tests/report_write_filter.cpp).
int __cdecl StandLocalTime(struct tm *out, const __time64_t *value) { return _localtime64_s(out, value); }
struct ImageClock {
    static constexpr uint32_t kEpoch = 0x10cafe0, kTimeZone = 0x10dfc98, kDaylight = 0x10dfc9c;
    difftest::Context &ctx;
    uint32_t savedEpoch;
    int32_t savedZone, savedDaylight;
    shape::CodePatch localTime;
    explicit ImageClock(difftest::Context &c)
        : ctx(c), savedEpoch(*c.image.At<uint32_t>(kEpoch)), savedZone(*c.image.At<int32_t>(kTimeZone)),
          savedDaylight(*c.image.At<int32_t>(kDaylight)), localTime(0x82fb8c, shape::CodeOf(&StandLocalTime))
    {
        __time64_t zero = 0; // our C runtime's one-time time zone initialisation
        struct tm scratch;
        _localtime64_s(&scratch, &zero);
        *c.image.At<uint32_t>(kEpoch) = appbase::cRZDate::kEpochDay;
        long zone = 0;
        int daylight = 0;
        _get_timezone(&zone);
        _get_daylight(&daylight);
        *c.image.At<int32_t>(kTimeZone) = zone;
        *c.image.At<int32_t>(kDaylight) = daylight;
    }
    ~ImageClock()
    {
        *ctx.image.At<uint32_t>(kEpoch) = savedEpoch;
        *ctx.image.At<int32_t>(kTimeZone) = savedZone;
        *ctx.image.At<int32_t>(kDaylight) = savedDaylight;
    }
};

// PlaceFlora's generator: the seed (the clock reading, or gSeedOverride when set so that a case can walk chosen seeds)
// is logged, then the generator seeded as its constructor does.
bool gUseSeedOverride = false;
uint32_t gSeedOverride = 0;
cRZRandomSuper *__fastcall StandRngConstruct(cRZRandomSuper *self, void *, uint32_t seed)
{
    if (gUseSeedOverride) seed = gSeedOverride;
    Log("RngSeed:" + Hex(seed));
    self->mNext = nullptr;
    self->mLeft = cRZRandomSuper::kN;
    self->Seed(seed);
    return self;
}

// Runs both sides of a case within one wall-clock second (PlaceFlora seeds its random numbers from the time).
template <class Fn> void WithinOneSecond(Fn runBoth)
{
    for (int attempt = 0; attempt < 5; ++attempt) {
        const std::time_t before = std::time(nullptr);
        runBoth();
        if (std::time(nullptr) == before) return;
    }
}

} // namespace

DIFF_TEST(sg_tssg_system_sc4_ctor_dtor_close_open, 0x3a6a30)
{
    svcfx::AllocatorScope alloc;
    shape::StandIn pCom(0x1ae18d, &GZCOM, &StandCom);

    auto origCtor = ctx.Original<cSC4Importer *(__thiscall *)(void *)>(0x3a6a30);
    auto origDtor = ctx.Original<void(__thiscall *)(cSC4Importer *)>(0x3a6b10);
    auto origClose = ctx.Original<bool(__thiscall *)(cSC4Importer *)>(0x3a7500);
    auto origOpen = ctx.Original<bool(__thiscall *)(cSC4Importer *, const cIGZString *, bool)>(0x3a8690);
    auto origInit = ctx.Original<void(__thiscall *)(cSC4Importer *)>(0x3a7c00);

    // 1. Construct + Destruct (both with empty refs and populated refs, closed & open segment).
    for (int mask = 0; mask < 16; ++mask) {
        std::vector<std::string> logs[2];
        std::string pieces[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(8) uint8_t mem[sizeof(cSC4Importer)];
            std::memset(mem, 0xaa, sizeof(mem));
            cSC4Importer *imp = side == 0 ? origCtor(mem) : ::new (mem) cSC4Importer();
            Check(ctx, imp == reinterpret_cast<cSC4Importer *>(mem), "ctor returns this");
            Check(ctx, imp->mSegment == nullptr && imp->mNeighborhood == nullptr && imp->mTerrain == nullptr &&
                          imp->mOccupantManager == nullptr && imp->mUnidentified2C == 0 && imp->mUnidentified30 == 0,
                      "ctor zeroes fields");
            pieces[side] = DumpPieces(imp);
            FakeSegment seg;
            seg.isOpen = (mask & 8) != 0;
            Rec nh("N"), tr("T"), oc("O");
            if (mask & 1) { imp->mSegment = reinterpret_cast<cIGZPersistDBSegment *>(&seg); seg.refs = 1; }
            if (mask & 2) { imp->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&nh); nh.refs = 1; }
            if (mask & 4) { imp->mTerrain = reinterpret_cast<cITSNHoodTerrain *>(&tr); tr.refs = 1;
                            imp->mOccupantManager = reinterpret_cast<cITSNHoodOccupantManager *>(&oc); oc.refs = 1; }
            if (side == 0) origDtor(imp);
            else imp->~cSC4Importer();
            Check(ctx, seg.refs == 0 && nh.refs == 0 && tr.refs == 0 && oc.refs == 0, "dtor leaks ref");
            logs[side] = gLog;
        }
        CheckLogs(ctx, logs[0], logs[1], "ctor/dtor log mismatch");
        Check(ctx, pieces[0] == pieces[1], "ctor road pieces mismatch");
    }

    // 2. InitRoadPieces (0x3a7c00) on tables that already hold pieces: it clears them first.
    {
        std::string pieces[2];
        for (int side = 0; side < 2; ++side) {
            cSC4Importer imp;
            SC4RoadPiece junk{};
            junk.kind = 0x999;
            imp.mRoadPieces[0].push_back(junk);
            imp.mRoadPieces[5].push_back(junk);
            imp.mRoadPieces[15].push_back(junk);
            if (side == 0) origInit(&imp);
            else imp.InitRoadPieces();
            pieces[side] = DumpPieces(&imp);
        }
        Check(ctx, pieces[0] == pieces[1], "InitRoadPieces mismatch");
    }

    // 3. Close (0x3a7500): null segment, closed segment, open segment.
    for (int mode = 0; mode < 3; ++mode) {
        std::vector<std::string> logs[2];
        bool rets[2]{};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            FakeSegment seg;
            seg.isOpen = (mode == 2);
            if (mode > 0) { imp->mSegment = reinterpret_cast<cIGZPersistDBSegment *>(&seg); seg.refs = 1; }
            rets[side] = side == 0 ? origClose(imp) : imp->Close();
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "Close mismatch");
        CheckLogs(ctx, logs[0], logs[1], "Close mismatch");
    }

    // 4. Open (0x3a8690): writeMode false/true, initOk, openRet, pre-existing segment (open vs closed).
    const cRZString path("test.sc4");
    for (bool wm : {false, true}) {
        for (int cfg = 0; cfg < 6; ++cfg) {
            std::vector<std::string> logs[2];
            bool rets[2]{};
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                FakeSegment prevSeg, newSeg;
                prevSeg.isOpen = (cfg == 4);
                newSeg.initOk = (cfg != 0);
                newSeg.openRet = (cfg == 1) ? 0 : 1;
                FakeCOM com;
                com.seg = &newSeg;
                gCom = &com;
                alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
                auto *imp = reinterpret_cast<cSC4Importer *>(mem);
                if (cfg >= 3) { imp->mSegment = reinterpret_cast<cIGZPersistDBSegment *>(&prevSeg); prevSeg.refs = 1; }
                rets[side] = side == 0 ? origOpen(imp, path.AsInterface(), wm) : imp->Open(path.AsInterface(), wm);
                Check(ctx, prevSeg.refs == 0, "Open leaked prevSeg");
                Check(ctx, rets[side] ? (imp->mSegment != nullptr && newSeg.refs == 1)
                                     : (imp->mSegment == nullptr && newSeg.refs == 0),
                          "Open ref state");
                logs[side] = gLog;
            }
            Check(ctx, rets[0] == rets[1], "Open mismatch");
        CheckLogs(ctx, logs[0], logs[1], "Open mismatch");
        }
    }
}

DIFF_TEST(sg_tssg_system_sc4_header_terrain_refs, 0x3a8a00)
{
    shape::StandIn pGlob(0x20ddfb, &TSGlobals, &StandGlobals);

    auto origReadHeader = ctx.Original<bool(__stdcall *)(cIGZPersistDBSegment *, SC4Header *)>(0x3a8a00);
    auto origIsCurrent = ctx.Original<bool(__thiscall *)(cSC4Importer *)>(0x3a8660);
    auto origAcquire = ctx.Original<void(__thiscall *)(cSC4Importer *)>(0x3a8720);
    auto origReset = ctx.Original<void(__thiscall *)(cSC4Importer *, uint32_t, uint32_t)>(0x3a8610);
    auto origLoadTerrain = ctx.Original<bool(__thiscall *)(cSC4Importer *)>(0x3a92c0);
    auto origHeights = ctx.Original<bool(__thiscall *)(cSC4Importer *, cIGZPersistDBSegment *)>(0x3a9310);
    auto origScale = ctx.Original<float(__thiscall *)(cSC4Importer *, float)>(0x3a75a0);
    auto origVertex =
        ctx.Original<void(__thiscall *)(cSC4Importer *, int32_t, int32_t, int32_t *, int32_t *)>(0x3a75b0);

    // ReadHeader (0x3a8a00) & IsCurrent (0x3a8660)
    struct HC { bool nullSeg; uint32_t retSize; uint32_t w; uint32_t h; };
    const HC cases[] = {
        {true, 26, 0x41, 0x41}, {false, 25, 0x41, 0x41}, {false, 26, 0x41, 0x41},
        {false, 26, 0x40, 0x41}, {false, 26, 0x41, 0x42},
    };
    for (const HC &c : cases) {
        bool rh[2]{}, ic[2]{};
        SC4Header hdr[2]{};
        for (int side = 0; side < 2; ++side) {
            FakeSegment seg;
            seg.readRetSize = c.retSize;
            seg.headerToRead.version = 7;
            seg.headerToRead.width = c.w;
            seg.headerToRead.height = c.h;
            std::memset(&hdr[side], 0x55, sizeof(SC4Header));
            auto *sptr = c.nullSeg ? nullptr : reinterpret_cast<cIGZPersistDBSegment *>(&seg);
            rh[side] = side == 0 ? origReadHeader(sptr, &hdr[side]) : cSC4Importer::ReadHeader(sptr, &hdr[side]);

            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            imp->mSegment = sptr;
            ic[side] = side == 0 ? origIsCurrent(imp) : imp->IsCurrent();
        }
        Check(ctx, rh[0] == rh[1] && std::memcmp(&hdr[0], &hdr[1], sizeof(SC4Header)) == 0, "ReadHeader mismatch");
        Check(ctx, ic[0] == ic[1], "IsCurrent mismatch");
    }

    // AcquireNeighborhoodRefs (0x3a8720)
    for (int mask = 0; mask < 16; ++mask) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Rec n1("N1"), n2("N2"), t1("T1"), t2("T2"), o1("O1"), o2("O2"), gl("G");
            gl.OnP(6, "", (mask & 1) ? &n2 : ((mask & 8) ? &n1 : nullptr));
            gl.OnP(11, "", (mask & 2) ? &t2 : nullptr);
            gl.OnP(12, "", (mask & 4) ? &o2 : ((mask & 8) ? &o1 : nullptr));
            gGlobals = &gl;
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            imp->mNeighborhood = reinterpret_cast<cITSNeighborhood *>(&n1); n1.refs = 1;
            imp->mTerrain = reinterpret_cast<cITSNHoodTerrain *>(&t1); t1.refs = 1;
            imp->mOccupantManager = reinterpret_cast<cITSNHoodOccupantManager *>(&o1); o1.refs = 1;
            if (side == 0) origAcquire(imp);
            else imp->AcquireNeighborhoodRefs();
            logs[side] = gLog;
            logs[side].push_back(NameOf(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(imp->mNeighborhood))) +
                                 NameOf(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(imp->mTerrain))) +
                                 NameOf(static_cast<uint32_t>(reinterpret_cast<uintptr_t>(imp->mOccupantManager))));
        }
        CheckLogs(ctx, logs[0], logs[1], "AcquireNeighborhoodRefs mismatch");
    }

    // ResetTerrainSize (0x3a8610): a size that is not square (128 by 96), so width and height swapped would show.
    for (int mask = 0; mask < 4; ++mask) {
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w;
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            w.Attach(imp, (mask & 1) != 0, (mask & 2) != 0);
            if (side == 0) origReset(imp, 128, 96);
            else imp->ResetTerrainSize(128, 96);
            logs[side] = gLog;
        }
        CheckLogs(ctx, logs[0], logs[1], "ResetTerrainSize mismatch");
    }

    // ScaleHeight (0x3a75a0), ToTerrainVertex (0x3a75b0)
    {
        alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
        auto *imp = reinterpret_cast<cSC4Importer *>(mem);
        for (float h : {0.0f, 250.0f, -3.5f, 1234.567f}) {
            Check(ctx, Bits(origScale(imp, h)) == Bits(imp->ScaleHeight(h)), "ScaleHeight mismatch");
        }
        for (int32_t x : {0, 1, 64, -3}) {
            int32_t o[2][2]{};
            origVertex(imp, x, x + 7, &o[0][0], &o[0][1]);
            imp->ToTerrainVertex(x, x + 7, &o[1][0], &o[1][1]);
            Check(ctx, o[0][0] == o[1][0] && o[0][1] == o[1][1], "ToTerrainVertex mismatch");
        }
    }

    // LoadTerrainHeights (0x3a9310): null segment, open fail, QI fail, a 3x2 height map.
    for (int cfg = 0; cfg < 4; ++cfg) {
        std::vector<std::string> logs[2];
        bool rets[2]{};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w;
            FakeStore store;
            store.seg.openRecordOk = (cfg != 1);
            store.rec.qiOk = (cfg != 2);
            store.ser.u16s = {1};
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            w.Attach(imp);
            imp->mHeader.width = 3;
            imp->mHeader.height = 2;
            auto *seg = cfg == 0 ? nullptr : store.Segment();
            rets[side] = side == 0 ? origHeights(imp, seg) : imp->LoadTerrainHeights(seg);
            Check(ctx, store.ser.refs == 0 && store.rec.refs == 0, "LoadTerrainHeights ref leak");
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "LoadTerrainHeights mismatch");
        CheckLogs(ctx, logs[0], logs[1], "LoadTerrainHeights mismatch");
    }

    // LoadTerrain (0x3a92c0): short header, no terrain, heights fail, heights ok.
    for (int cfg = 0; cfg < 4; ++cfg) {
        std::vector<std::string> logs[2];
        bool rets[2]{};
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w;
            FakeStore store;
            store.seg.readRetSize = (cfg == 0) ? 10 : sizeof(SC4Header);
            store.seg.headerToRead.width = 3;
            store.seg.headerToRead.height = 2;
            store.seg.openRecordOk = (cfg == 3);
            store.ser.u16s = {1};
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            w.Attach(imp, cfg >= 2, true);
            imp->mSegment = store.Segment();
            rets[side] = side == 0 ? origLoadTerrain(imp) : imp->LoadTerrain();
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "LoadTerrain mismatch");
        CheckLogs(ctx, logs[0], logs[1], "LoadTerrain mismatch");
    }
}

DIFF_TEST(sg_tssg_system_sc4_flora_and_records, 0x3a87f0)
{
    shape::StandIn pGlob(0x20ddfb, &TSGlobals, &StandGlobals);
    ImageClock clock(ctx);
    shape::StandIn pRng(0x1b8bde, &cRZRandomSuper::Construct, &StandRngConstruct);

    auto origSubfile = ctx.Original<uint32_t(__thiscall *)(cSC4Importer *, uint32_t)>(0x3a7ac0);
    auto origSkip = ctx.Original<bool(__thiscall *)(cSC4Importer *, cIGZPersistDBSerialRecord *)>(0x3a9530);
    auto origSkipEntry = ctx.Original<bool(__thiscall *)(cSC4Importer *, cIGZPersistDBSerialRecord *)>(0x3a95e0);
    auto origConv = ctx.Original<void(__thiscall *)(cSC4Importer *, float *)>(0x3a96a0);
    auto origReadFlora =
        ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4FloraRecord *, cIGZPersistDBSerialRecord *)>(0x3a8950);
    auto origLoadFlora = ctx.Original<bool(__thiscall *)(cSC4Importer *)>(0x3a87f0);

    // 1. ConvertPosition (0x3a96a0)
    {
        alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
        auto *imp = reinterpret_cast<cSC4Importer *>(mem);
        origConv(imp, nullptr);
        imp->ConvertPosition(nullptr);
        float a[3] = {1.5f, -2.25f, 4.0f};
        float b[3] = {1.5f, -2.25f, 4.0f};
        origConv(imp, a);
        imp->ConvertPosition(b);
        Check(ctx, std::memcmp(a, b, sizeof(a)) == 0, "ConvertPosition mismatch");
    }

    // 2. ReadSubfileCount (0x3a7ac0): openFail, qiFail, badVer, 0 entries, found, missing (quirk).
    for (int cfg = 0; cfg < 6; ++cfg) {
        uint32_t rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeStore store;
            if (cfg == 2) store.ser.u32s = {2, 1, 0};
            else if (cfg == 3) store.ser.u32s = {1, 0, 0};
            else if (cfg == 4) store.ser.u32s = {1, 2, 0, 0x1111u, 5, 0xa9c05c85u, 42};
            else store.ser.u32s = {1, 2, 0, 0x1111u, 5, 0x2222u, 9};
            store.rec.qiOk = (cfg != 1);
            store.seg.openRecordOk = (cfg != 0);
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            imp->mSegment = store.Segment();
            rets[side] = side == 0 ? origSubfile(imp, 0xa9c05c85u) : imp->ReadSubfileCount(0xa9c05c85u);
            Check(ctx, store.ser.refs == 0 && store.rec.refs == 0, "ReadSubfileCount ref leak");
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "ReadSubfileCount mismatch");
        CheckLogs(ctx, logs[0], logs[1], "ReadSubfileCount mismatch");
    }

    // 3. SkipRecordEntry (0x3a95e0): count entry (count 0 / 2), variant entry (null / a variant).
    for (int cfg = 0; cfg < 4; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Rec variant("V");
            FakeSerialRecord ser;
            if (cfg == 0) ser.u32s = {1, 2, 0xa9bee9acu, 0, 0x55};
            else if (cfg == 1) ser.u32s = {1, 2, 0xa9bee9acu, 2, 0x55};
            else ser.u32s = {1, 2, 0x1234u};
            if (cfg == 3) ser.variant = &variant;
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origSkipEntry(imp, sp) : imp->SkipRecordEntry(sp);
            logs[side] = gLog;
            logs[side].push_back(std::to_string(ser.i32));
        }
        Check(ctx, rets[0] == rets[1], "SkipRecordEntry mismatch");
        CheckLogs(ctx, logs[0], logs[1], "SkipRecordEntry mismatch");
    }

    // 4. SkipRecordHeader (0x3a9530): bad tags, subCount 0, two sub-entries (a count and a variant). No case has a
    // sub-entry fail: the real SkipRecordEntry (0x3a95e0) answers true on both of its paths, so that branch cannot be
    // taken (before 261213r a stand-in made it fail; that case went with the stand-in).
    for (int cfg = 0; cfg < 5; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            Rec variant("V");
            FakeSerialRecord ser;
            ser.variant = &variant;
            if (cfg == 0) ser.u16s = {3};
            else if (cfg == 1) ser.u16s = {4, 1};
            else if (cfg == 2) ser.u16s = {4, 2, 1};
            else if (cfg == 3) { ser.u16s = {4, 2, 2}; ser.u32s = {0u}; }
            else { ser.u16s = {4, 2, 2}; ser.u32s = {2u, 1, 2, 0xa9bee9acu, 1, 9, 3, 4, 0x77u, 0xdead}; }
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origSkip(imp, sp) : imp->SkipRecordHeader(sp);
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "SkipRecordHeader mismatch");
        CheckLogs(ctx, logs[0], logs[1], "SkipRecordHeader mismatch");
    }

    // 5. ReadFloraRecord (0x3a8950): null out, null rec, bad ver, skip fail, ok.
    for (int cfg = 0; cfg < 5; ++cfg) {
        bool rets[2]{};
        SC4FloraRecord out[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeSerialRecord ser;
            if (cfg == 2) ser.u16s = {2};
            else if (cfg == 3) ser.u16s = {3, 9};
            else { ser.u16s = {3, 4, 2, 2}; ser.u32s = {0, 0x777u}; ser.f32s = {2.0f, 3.0f, 4.0f}; ser.s8s = {-5}; }
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            SC4FloraRecord *op = (cfg == 0) ? nullptr : &out[side];
            auto *sp = (cfg == 1) ? nullptr : reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origReadFlora(imp, op, sp) : imp->ReadFloraRecord(op, sp);
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1] && logs[0] == logs[1] &&
                      std::memcmp(&out[0], &out[1], sizeof(SC4FloraRecord)) == 0,
                  "ReadFloraRecord mismatch");
    }

    // 6. LoadFlora (0x3a87f0): null seg, count 0, openFail, qiFail, 2 records (1 valid + 1 invalid) without and with
    // an occupant manager (the valid record is placed by PlaceFlora).
    for (int cfg = 0; cfg < 6; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        WithinOneSecond([&] {
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                World w;
                FakeStore store;
                // First OpenRecord reads subfile directory (count), second reads flora entries.
                if (cfg == 1) store.ser.u32s = {1, 0, 0};
                else if (cfg >= 4) {
                    store.ser.u32s = {1, 1, 0, 0xa9c05c85u, 2,
                                      40, 0, 0, 0, 0x103u, // record 0: size=40, subCount=0, typeId=0x103
                                      32, 0, 0};           // record 1: size=32, bad version
                    store.ser.u16s = {3, 4, 2, 2, 99};
                    store.ser.f32s = {100.0f, 20.0f, 200.0f};
                    store.ser.s8s = {7};
                } else {
                    store.ser.u32s = {1, 1, 0, 0xa9c05c85u, 1};
                }
                store.rec.qiOk = (cfg != 3);
                store.seg.openRecordOk = (cfg != 2);
                alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
                auto *imp = reinterpret_cast<cSC4Importer *>(mem);
                if (cfg == 5) w.Attach(imp);
                if (cfg != 0) imp->mSegment = store.Segment();
                rets[side] = side == 0 ? origLoadFlora(imp) : imp->LoadFlora();
                Check(ctx, store.ser.refs == 0 && store.rec.refs == 0, "LoadFlora ref leak");
                logs[side] = gLog;
            }
        });
        Check(ctx, rets[0] == rets[1], "LoadFlora mismatch");
        CheckLogs(ctx, logs[0], logs[1], "LoadFlora mismatch");
    }
}

DIFF_TEST(sg_tssg_system_sc4_network_readers, 0x3a8a70)
{
    svcfx::AllocatorScope alloc;

    auto origDecode = ctx.Original<bool(__stdcall *)(uint32_t, uint8_t *)>(0x3a7540);
    auto origTile =
        ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4NetworkTile *, cIGZPersistDBSerialRecord *)>(0x3a8a70);
    auto origModel =
        ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4ModelNetworkTile *, cIGZPersistDBSerialRecord *)>(0x3a8f90);
    auto origPrebuilt =
        ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4ModelNetworkTile *, cIGZPersistDBSerialRecord *)>(0x3a94c0);
    auto origCtorTile = ctx.Original<SC4NetworkTile *(__thiscall *)(void *)>(0x3a69a0);
    auto origCopyTile = ctx.Original<SC4NetworkTile *(__thiscall *)(void *, const SC4NetworkTile *)>(0x3a67f0);
    auto origDtorTile = ctx.Original<void(__thiscall *)(SC4NetworkTile *)>(0x3a6b00);

    // 1. DecodeConnections (0x3a7540): every combination of the low two bits of each byte, plus high bits set.
    for (uint32_t combo = 0; combo < 256; ++combo) {
        for (uint32_t high : {0u, 0xfcfcfcfcu, 0x04080c10u}) {
            uint32_t value = high;
            for (int edge = 0; edge < 4; ++edge) value |= ((combo >> (edge * 2)) & 3) << (edge * 8);
            uint8_t masks[2] = {0xee, 0xee};
            const bool r0 = origDecode(value, &masks[0]);
            const bool r1 = cSC4Importer::DecodeConnections(value, &masks[1]);
            Check(ctx, r0 == r1 && masks[0] == masks[1], "DecodeConnections mismatch");
        }
    }

    alignas(8) uint8_t impMem[sizeof(cSC4Importer)]{};
    auto *imp = reinterpret_cast<cSC4Importer *>(impMem);

    // 2. ReadNetworkTile (0x3a8a70)
    std::vector<TileSpec> specs;
    for (int v = 3; v <= 9; ++v) {
        TileSpec t;
        t.version = static_cast<uint16_t>(v);
        specs.push_back(t);
    }
    for (uint8_t present : {uint8_t{0}, uint8_t{1}, uint8_t{2}, uint8_t{4}, uint8_t{5}}) {
        TileSpec t;
        t.version = 6;
        t.present = present;
        specs.push_back(t);
    }
    {
        TileSpec t;
        t.headerOk = false;
        specs.push_back(t);
        t = TileSpec();
        t.connectionsOk = false;
        specs.push_back(t);
        t = TileSpec();
        t.extras = 2;
        t.triangles = 2;
        specs.push_back(t);
        t.version = 4;
        t.extras = 1;
        t.triangles = 1;
        specs.push_back(t);
    }
    for (const TileSpec &spec : specs) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        std::string dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeSerialRecord ser;
            FeedTile(ser, spec);
            TileMem tm;
            auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origTile(imp, tm.tile, sp) : imp->ReadNetworkTile(tm.tile, sp);
            logs[side] = gLog;
            dumps[side] = DumpTile(tm.tile, sizeof(SC4NetworkTile));
        }
        Check(ctx, rets[0] == rets[1], "ReadNetworkTile mismatch");
        CheckBytes(ctx, dumps[0], dumps[1], "ReadNetworkTile mismatch");
        CheckLogs(ctx, logs[0], logs[1], "ReadNetworkTile mismatch");
    }
    {
        FakeSerialRecord ser;
        TileMem tm;
        auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
        Check(ctx, origTile(imp, nullptr, sp) == imp->ReadNetworkTile(nullptr, sp), "ReadNetworkTile null out");
        Check(ctx, origTile(imp, tm.tile, nullptr) == imp->ReadNetworkTile(tm.tile, nullptr),
              "ReadNetworkTile null rec");
    }

    // 3. ReadModelNetworkTile (0x3a8f90): versions 2/3/4/5, inner fail, extra values or not.
    struct MC { uint16_t version; bool innerOk; uint32_t hasExtra; };
    for (const MC &c : {MC{2, true, 0}, MC{3, true, 0}, MC{4, true, 0}, MC{3, true, 1}, MC{4, true, 1}, MC{5, true, 0},
                        MC{4, false, 0}}) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        std::string dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeSerialRecord ser;
            TileSpec t;
            t.triangles = 1;
            if (!c.innerOk) t.version = 9;
            FeedModelTile(ser, c.version, t, c.hasExtra);
            TileMem tm;
            auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origModel(imp, tm.tile, sp) : imp->ReadModelNetworkTile(tm.tile, sp);
            logs[side] = gLog;
            dumps[side] = DumpTile(tm.tile, sizeof(SC4ModelNetworkTile));
        }
        Check(ctx, rets[0] == rets[1], "ReadModelNetworkTile mismatch");
        CheckBytes(ctx, dumps[0], dumps[1], "ReadModelNetworkTile mismatch");
        CheckLogs(ctx, logs[0], logs[1], "ReadModelNetworkTile mismatch");
    }

    // 4. ReadPrebuiltNetworkTile (0x3a94c0): versions 1/2/3, inner fail, ok.
    struct PC { uint16_t version; uint16_t modelVersion; };
    for (const PC &c : {PC{1, 3}, PC{2, 3}, PC{2, 4}, PC{3, 3}, PC{2, 6}}) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        std::string dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeSerialRecord ser;
            FeedPrebuiltTile(ser, c.version, c.modelVersion, TileSpec());
            TileMem tm;
            auto *sp = reinterpret_cast<cIGZPersistDBSerialRecord *>(&ser);
            rets[side] = side == 0 ? origPrebuilt(imp, tm.tile, sp) : imp->ReadPrebuiltNetworkTile(tm.tile, sp);
            logs[side] = gLog;
            dumps[side] = DumpTile(tm.tile, sizeof(SC4ModelNetworkTile));
        }
        Check(ctx, rets[0] == rets[1], "ReadPrebuiltNetworkTile mismatch");
        CheckBytes(ctx, dumps[0], dumps[1], "ReadPrebuiltNetworkTile mismatch");
        CheckLogs(ctx, logs[0], logs[1], "ReadPrebuiltNetworkTile mismatch");
    }

    // 5. The tile's constructor (0x3a69a0), copy constructor (0x3a67f0) and destructor (0x3a6b00).
    {
        std::string built[2], copied[2], destroyed[2];
        SC4NetworkTile from = MakeTile(1.0f, 2.0f, 0x300, 2);
        from.triangles.resize(2);
        for (size_t i = 0; i < from.triangles.size(); ++i) from.triangles[i].id = 0x900 + static_cast<uint32_t>(i);
        for (int side = 0; side < 2; ++side) {
            alignas(8) uint8_t a[sizeof(SC4NetworkTile)], b[sizeof(SC4NetworkTile)];
            std::memset(a, 0x5a, sizeof(a));
            std::memset(b, 0x5a, sizeof(b));
            SC4NetworkTile *ta = side == 0 ? origCtorTile(a) : nTSSG::cSC4ImporterAdapters::ConstructTile(a, nullptr);
            Check(ctx, ta == reinterpret_cast<SC4NetworkTile *>(a), "tile ctor returns this");
            built[side] = Bytes(a, sizeof(a));
            SC4NetworkTile *tb =
                side == 0 ? origCopyTile(b, &from) : nTSSG::cSC4ImporterAdapters::CopyTile(b, nullptr, &from);
            Check(ctx, tb == reinterpret_cast<SC4NetworkTile *>(b), "tile copy returns this");
            Check(ctx, tb->triangles.data() != from.triangles.data(), "tile copy shares triangles");
            copied[side] = DumpTile(tb, sizeof(SC4NetworkTile));
            if (side == 0) {
                origDtorTile(tb);
                origDtorTile(ta);
            } else {
                nTSSG::cSC4ImporterAdapters::DestructTile(tb, nullptr);
                nTSSG::cSC4ImporterAdapters::DestructTile(ta, nullptr);
            }
            std::memset(b + kTilePadAt, 0, kTilePadSize);
            destroyed[side] = Bytes(b, sizeof(b));
        }
        CheckBytes(ctx, built[0], built[1], "tile ctor mismatch");
        CheckBytes(ctx, copied[0], copied[1], "tile copy mismatch");
        CheckBytes(ctx, copied[1], DumpTile(&from, sizeof(SC4NetworkTile)), "tile copy differs from source");
        CheckBytes(ctx, destroyed[0], destroyed[1], "tile dtor mismatch");
    }
}

DIFF_TEST(sg_tssg_system_sc4_network_lists, 0x3a90b0)
{
    svcfx::AllocatorScope alloc;

    auto origLoad = ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4NetworkTileList *)>(0x3a90b0);
    auto origModels = ctx.Original<bool(__thiscall *)(cSC4Importer *, uint32_t, SC4ModelNetworkTileList *)>(0x3a7040);
    auto origPrebuilts = ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4ModelNetworkTileList *)>(0x3a7360);
    auto origLoadModels = ctx.Original<bool(__thiscall *)(cSC4Importer *, SC4ModelNetworkTileList *)>(0x3a87c0);

    auto dumpList = [](const auto &list, size_t size) {
        std::string s = std::to_string(list.size()) + "/";
        for (const auto &t : list) s += DumpTile(&t, size, true) + "/";
        return s;
    };
    // cfg: 0 null segment, 1 count 0, 2 open fail, 3 two records (one valid, one not).
    auto prepare = [](FakeStore &store, int cfg, uint32_t type, auto feedValid, auto feedInvalid) {
        store.seg.openRecordOk = (cfg != 2);
        if (cfg == 1) {
            store.Directory(type, 0);
            return;
        }
        store.Directory(type, cfg == 3 ? 2 : 1);
        if (cfg != 3) return;
        store.Record();
        feedValid(store.ser);
        store.Record();
        feedInvalid(store.ser);
    };

    // LoadNetworkTiles (0x3a90b0)
    for (int cfg = 0; cfg < 4; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        std::string dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeStore store;
            TileSpec good;
            good.triangles = 2;
            TileSpec bad;
            bad.version = 9;
            prepare(store, cfg, 0xc9c05c6eu, [&](FakeSerialRecord &s) { FeedTile(s, good); },
                    [&](FakeSerialRecord &s) { FeedTile(s, bad); });
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            if (cfg != 0) imp->mSegment = store.Segment();
            SC4NetworkTileList list;
            rets[side] = side == 0 ? origLoad(imp, &list) : imp->LoadNetworkTiles(&list);
            Check(ctx, store.ser.refs == 0 && store.rec.refs == 0, "LoadNetworkTiles ref leak");
            logs[side] = gLog;
            dumps[side] = dumpList(list, sizeof(SC4NetworkTile));
        }
        Check(ctx, rets[0] == rets[1], "LoadNetworkTiles mismatch");
        CheckBytes(ctx, dumps[0], dumps[1], "LoadNetworkTiles mismatch");
        CheckLogs(ctx, logs[0], logs[1], "LoadNetworkTiles mismatch");
    }

    // ReadModelNetworkTiles (0x3a7040) for two subfile types, ReadPrebuiltNetworkTiles (0x3a7360).
    for (int which = 0; which < 3; ++which) {
        for (int cfg = 0; cfg < 4; ++cfg) {
            bool rets[2]{};
            std::vector<std::string> logs[2];
            std::string dumps[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                FakeStore store;
                TileSpec good;
                good.triangles = 1;
                const uint32_t type = which == 0 ? 0x49cc1bcdu : which == 1 ? 0x12345678u : 0x8a4bd52bu;
                if (which < 2)
                    prepare(store, cfg, type, [&](FakeSerialRecord &s) { FeedModelTile(s, 4, good, 1); },
                            [&](FakeSerialRecord &s) { FeedModelTile(s, 7, good, 0); });
                else
                    prepare(store, cfg, type, [&](FakeSerialRecord &s) { FeedPrebuiltTile(s, 2, 3, good); },
                            [&](FakeSerialRecord &s) { FeedPrebuiltTile(s, 1, 3, good); });
                alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
                auto *imp = reinterpret_cast<cSC4Importer *>(mem);
                if (cfg != 0) imp->mSegment = store.Segment();
                SC4ModelNetworkTileList list;
                if (which < 2)
                    rets[side] = side == 0 ? origModels(imp, type, &list) : imp->ReadModelNetworkTiles(type, &list);
                else rets[side] = side == 0 ? origPrebuilts(imp, &list) : imp->ReadPrebuiltNetworkTiles(&list);
                Check(ctx, store.ser.refs == 0 && store.rec.refs == 0, "model tile list ref leak");
                logs[side] = gLog;
                dumps[side] = dumpList(list, sizeof(SC4ModelNetworkTile));
            }
            Check(ctx, rets[0] == rets[1],
                  which < 2 ? "ReadModelNetworkTiles mismatch" : "ReadPrebuiltNetworkTiles mismatch");
            CheckBytes(ctx, dumps[0], dumps[1],
                       which < 2 ? "ReadModelNetworkTiles mismatch" : "ReadPrebuiltNetworkTiles mismatch");
            CheckLogs(ctx, logs[0], logs[1],
                      which < 2 ? "ReadModelNetworkTiles mismatch" : "ReadPrebuiltNetworkTiles mismatch");
        }
    }

    // LoadModelNetworkTiles (0x3a87c0): null segment; model tiles then prebuilt tiles into one list.
    for (int cfg = 0; cfg < 2; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        std::string dumps[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            FakeStore store;
            TileSpec good;
            store.Directory(0x49cc1bcdu, 1);
            store.Record();
            FeedModelTile(store.ser, 3, good, 0);
            store.Directory(0x8a4bd52bu, 1);
            store.Record();
            FeedPrebuiltTile(store.ser, 2, 4, good);
            alignas(8) uint8_t mem[sizeof(cSC4Importer)]{};
            auto *imp = reinterpret_cast<cSC4Importer *>(mem);
            if (cfg != 0) imp->mSegment = store.Segment();
            SC4ModelNetworkTileList list;
            rets[side] = side == 0 ? origLoadModels(imp, &list) : imp->LoadModelNetworkTiles(&list);
            logs[side] = gLog;
            dumps[side] = dumpList(list, sizeof(SC4ModelNetworkTile));
        }
        Check(ctx, rets[0] == rets[1], "LoadModelNetworkTiles mismatch");
        CheckBytes(ctx, dumps[0], dumps[1], "LoadModelNetworkTiles mismatch");
        CheckLogs(ctx, logs[0], logs[1], "LoadModelNetworkTiles mismatch");
    }
}

DIFF_TEST(sg_tssg_system_sc4_placement, 0x3a7950)
{
    svcfx::AllocatorScope alloc;
    shape::StandIn pGlob(0x20ddfb, &TSGlobals, &StandGlobals);
    ImageClock clock(ctx);
    shape::StandIn pRng(0x1b8bde, &cRZRandomSuper::Construct, &StandRngConstruct);

    auto origRoads = ctx.Original<bool(__thiscall *)(cSC4Importer *, const SC4NetworkTileList *)>(0x3a7220);
    auto origModelRoads = ctx.Original<bool(__thiscall *)(cSC4Importer *, const SC4ModelNetworkTileList *)>(0x3a71e0);
    auto origPieces = ctx.Original<void(__thiscall *)(cSC4Importer *, const SC4NetworkTile *)>(0x3a7950);
    auto origPiece = ctx.Original<void(__thiscall *)(cSC4Importer *, void *, int32_t, int32_t, const SC4RoadPiece *,
                                                     const SC4NetworkTile *)>(0x3a8430);
    auto origProp = ctx.Original<void(__thiscall *)(cSC4Importer *, const SC4RoadPiece *, const float *)>(0x3a7260);
    auto origModelRoad = ctx.Original<void(__thiscall *)(cSC4Importer *, const SC4ModelNetworkTile *)>(0x3a75d0);
    auto origFlora = ctx.Original<void(__thiscall *)(cSC4Importer *, const SC4FloraRecord *)>(0x3a6bf0);

    alignas(8) uint8_t impMem[sizeof(cSC4Importer)];
    auto *imp = ::new (impMem) cSC4Importer();

    // 1. PlaceRoadProp (0x3a7260): kinds without a prop, the two with one; no catalog; extra not found.
    for (uint32_t kind : {0x300u, 0x4b00u, 0x5700u, 0x20700u}) {
        for (int cfg = 0; cfg < 3; ++cfg) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                World w(cfg != 1, cfg != 2);
                w.Attach(imp);
                SC4RoadPiece piece{};
                piece.kind = kind;
                piece.rotation = static_cast<uint8_t>(cfg + 1);
                const float pos[3] = {12.5f, 33.25f, 4.0f};
                if (side == 0) origProp(imp, &piece, pos);
                else imp->PlaceRoadProp(&piece, pos);
                logs[side] = gLog;
            }
            CheckLogs(ctx, logs[0], logs[1], "PlaceRoadProp mismatch");
        }
    }

    // 2. PlaceRoadPiece (0x3a8430): every rotation, plain and prop-carrying kinds.
    for (uint8_t rotation = 0; rotation < 4; ++rotation) {
        for (uint32_t kind : {0x4b00u, 0x5700u}) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                World w;
                w.Attach(imp);
                SC4RoadPiece piece{};
                piece.dx = 1;
                piece.kind = kind;
                piece.rotation = rotation;
                piece.mask = static_cast<uint8_t>(5 + rotation);
                const SC4NetworkTile tile = MakeTile(2.0f, 3.0f, kind, 0x0202);
                if (side == 0) origPiece(imp, &w.R, 7 + rotation, 9, &piece, &tile);
                else
                    imp->PlaceRoadPiece(reinterpret_cast<ifaces::cITSNHoodRoadOccupant *>(&w.R), 7 + rotation, 9,
                                        &piece, &tile);
                logs[side] = gLog;
            }
            CheckLogs(ctx, logs[0], logs[1], "PlaceRoadPiece mismatch");
        }
    }

    // 3. PlaceRoadPieces (0x3a7950): each road type (and one that is not a road), connection sets, a non-road edge.
    for (uint32_t type : {0x4b00u, 0x300u, 0xf00u, 0x5700u, 0x20700u, 0x1234u}) {
        for (uint32_t conn : {0x00000002u, 0x00020002u, 0x02020202u, 0x00000202u, 0x02000000u, 0x00030002u, 0u}) {
            std::vector<std::string> logs[2];
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                World w;
                w.Attach(imp);
                const SC4NetworkTile tile = MakeTile(4.0f, 6.0f, type, conn);
                if (side == 0) origPieces(imp, &tile);
                else imp->PlaceRoadPieces(&tile);
                logs[side] = gLog;
            }
            CheckLogs(ctx, logs[0], logs[1], "PlaceRoadPieces mismatch");
        }
    }

    // 4. PlaceRoads (0x3a7220): no occupant manager, two tiles.
    for (int cfg = 0; cfg < 2; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w;
            w.Attach(imp, true, cfg != 0);
            SC4NetworkTileList tiles;
            tiles.push_back(MakeTile(1.0f, 1.0f, 0x5700, 0x00020202u));
            tiles.push_back(MakeTile(5.0f, 2.0f, 0x300, 0x00000002u));
            rets[side] = side == 0 ? origRoads(imp, &tiles) : imp->PlaceRoads(&tiles);
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "PlaceRoads mismatch");
        CheckLogs(ctx, logs[0], logs[1], "PlaceRoads mismatch");
    }

    // 5. PlaceModelRoad (0x3a75d0): masks 5 and 10, another mask, a non-road edge; turns and the flip bit; matrices.
    for (uint32_t conn : {0x00020002u, 0x02000200u, 0x00000202u, 0x00030002u}) {
        for (uint8_t orientation : {uint8_t{0}, uint8_t{1}, uint8_t{2}, uint8_t{3}, uint8_t{0x81}}) {
            for (int matrix = 0; matrix < 3; ++matrix) {
                std::vector<std::string> logs[2];
                for (int side = 0; side < 2; ++side) {
                    gLog.clear();
                    World w;
                    w.Attach(imp);
                    const SC4ModelNetworkTile tile = MakeModelTile(conn, orientation, matrix);
                    if (side == 0) origModelRoad(imp, &tile);
                    else imp->PlaceModelRoad(&tile);
                    logs[side] = gLog;
                }
                CheckLogs(ctx, logs[0], logs[1], "PlaceModelRoad mismatch");
            }
        }
    }

    // 6. PlaceModelRoads (0x3a71e0): no occupant manager, two tiles.
    for (int cfg = 0; cfg < 2; ++cfg) {
        bool rets[2]{};
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w;
            w.Attach(imp, true, cfg != 0);
            SC4ModelNetworkTileList tiles;
            tiles.push_back(MakeModelTile(0x00020002u, 1, 2));
            tiles.push_back(MakeModelTile(0x02000200u, 0x82, 1));
            rets[side] = side == 0 ? origModelRoads(imp, &tiles) : imp->PlaceModelRoads(&tiles);
            logs[side] = gLog;
        }
        Check(ctx, rets[0] == rets[1], "PlaceModelRoads mismatch");
        CheckLogs(ctx, logs[0], logs[1], "PlaceModelRoads mismatch");
    }

    // 7. PlaceFlora (0x3a6bf0): each density, positions inside and past each edge; no occupant manager, terrain or
    // catalog.
    struct FC { uint32_t typeId; float x, y; int missing; };
    const FC floraCases[] = {
        {0x102, 100, 200, 0}, {0x103, 100, 200, 0}, {0x104, 300, 50, 0}, {0x105, 300, 50, 0}, {0x106, 320, 240, 0},
        {0x101, 320, 240, 0}, {0x10f, 1, 1, 0},     {0x106, 639, 479, 0}, {0x104, -5, 900, 0}, {0x103, 100, 200, 1},
        {0x103, 100, 200, 2}, {0x103, 100, 200, 3},
    };
    for (const FC &c : floraCases) {
        std::vector<std::string> logs[2];
        WithinOneSecond([&] {
            for (int side = 0; side < 2; ++side) {
                gLog.clear();
                World w(c.missing != 3);
                w.Attach(imp, c.missing != 2, c.missing != 1);
                SC4FloraRecord flora{};
                flora.typeId = c.typeId;
                flora.pos[0] = c.x;
                flora.pos[1] = c.y;
                flora.pos[2] = 9.0f;
                if (side == 0) origFlora(imp, &flora);
                else imp->PlaceFlora(&flora);
                logs[side] = gLog;
            }
        });
        CheckLogs(ctx, logs[0], logs[1], "PlaceFlora mismatch");
    }
    // Nine trees over fixed seeds: the free-spot walk wraps from spot 8 to spot 0 (the last free spot is often 0).
    gUseSeedOverride = true;
    for (uint32_t seed = 1; seed <= 48; ++seed) {
        gSeedOverride = seed * 0x9e3779b9u;
        std::vector<std::string> logs[2];
        for (int side = 0; side < 2; ++side) {
            gLog.clear();
            World w(true);
            w.Attach(imp, true, true);
            SC4FloraRecord flora{};
            flora.typeId = 0x106;
            flora.pos[0] = 320;
            flora.pos[1] = 240;
            if (side == 0) origFlora(imp, &flora);
            else imp->PlaceFlora(&flora);
            logs[side] = gLog;
        }
        CheckLogs(ctx, logs[0], logs[1], "PlaceFlora seeded mismatch");
    }
    gUseSeedOverride = false;

    Detach(imp);
    imp->~cSC4Importer();
}
