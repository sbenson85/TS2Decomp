// Differential tests for cTSWantInstance (src/ts/cTSWantInstance.h/.cpp), its 2-face MI vtables
// (0xdd405c +0 cITSWantInstance, 42 slots; 0xdd4108 +4 cIGZSerializable, 6 slots), its three constructors
// (0x54e490, 0x54e2b0, 0x54e3c0), pooled operator new/delete (0x54e570, 0x54e5a0), deleting destructor (0x54e6a0),
// and its four formatting/lookup helpers (0x550150, 0x5502e0, 0x5508f0, 0x496af0).
//
// Shared coverage note:
// - Original side objects are constructed by the original image constructors (0x54e490, 0x54e2b0, 0x54e3c0) and called
//   through the original vtables (0xdd405c, 0xdd4108) or RVAs.
// - Our side objects are constructed by our C++ constructors / adapters and every virtual slot is invoked through our
//   compiler-emitted vtables (via cITSWantInstance* / cIGZSerializable* / CallSlot); only the two vtable words (+0, +4)
//   are normalised via vtpair::ToGame.
// - Every image global overwritten by a test (TSGlobals 0x10cc288, LanguageService 0x10f51c8, PersistResourceManager
//   0x10faf6c, TSString resource manager 0x10f51a8, pool 0x1015d58) is restored via RAII on scope exit.
//
// Covered RVAs (all 28 non-folded virtuals, both +4 adjustor thunks, 3 constructors, operator new/delete, 4 helpers,
// and all 6 unhooked shared_vf_* folded bodies on our vtables):
//   0x54e2b0, 0x54e3c0, 0x54e490, 0x54e570, 0x54e5a0, 0x54e6a0, 0x54e790, 0x54faa0, 0x54fab0, 0x54fad0, 0x54fae0,
//   0x54fb00, 0x54fb90, 0x54fc20, 0x54fc30, 0x54fdf0, 0x54fe00, 0x54fe30, 0x54fe40, 0x54fed0, 0x54fee0, 0x54ff80,
//   0x54ff90, 0x550150, 0x5502e0, 0x5503a0, 0x5503c0, 0x550409, 0x550420, 0x550690, 0x5506aa, 0x5506c0, 0x5506f0,
//   0x550710, 0x550730, 0x550760, 0x550770, 0x550790, 0x550820, 0x550830, 0x5508f0, 0x496af0, 0x433660, 0x23e5c0,
//   0x435620.
#include "difftest.h"
#include "rz_fixed_pool.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "ts_string_fake.h"
#include "vt_pairs.h"

#include "game/game.h"
#include "gz/cGZPersistResourceManager.h"
#include "rz/cRZString.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ts/cTSWantNode.h"

#include <malloc.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace wantinst_test {

constexpr uint32_t kTSGlobalsCacheRva = 0x10cc288;
constexpr uint32_t kLangServiceCacheRva = 0x10f51c8;
constexpr uint32_t kPersistResMgrCacheRva = 0x10faf6c;
constexpr uint32_t kFrameworkRva = 0x10c9378;
constexpr uint32_t kPoolRva = 0x1015d58;

// RAII guard for a single pointer global in the mapped image.
struct SavedPtrGlobal {
    void **slot;
    void *saved;
    SavedPtrGlobal(const OriginalImage &img, uint32_t rva, void *value)
        : slot(img.At<void *>(rva)), saved(*slot)
    {
        *slot = value;
    }
    ~SavedPtrGlobal() { *slot = saved; }
    SavedPtrGlobal(const SavedPtrGlobal &) = delete;
    SavedPtrGlobal &operator=(const SavedPtrGlobal &) = delete;
};

// Read a vtable pointer at `offset` in a raw buffer without pointer-to-pointer reinterpret_cast.
inline void **ReadVTable(const void *buf, size_t offset = 0)
{
    void **vt = nullptr;
    std::memcpy(&vt, static_cast<const uint8_t *>(buf) + offset, sizeof(vt));
    return vt;
}

// Normalise a cTSWantInstance buffer (0x3c bytes) by mapping our two vtable words to the game's
// and zeroing unobservable struct padding bytes (+0x0e..0x0f, +0x1e..0x1f, +0x39..0x3b).
std::vector<uint8_t> SnapshotInstance(const void *obj)
{
    std::vector<uint8_t> out(cTSWantInstance::kSize);
    std::memcpy(out.data(), obj, cTSWantInstance::kSize);
    uint32_t vt0 = 0, vt4 = 0;
    std::memcpy(&vt0, out.data() + 0, 4);
    std::memcpy(&vt4, out.data() + 4, 4);
    vt0 = vtpair::ToGame(vt0);
    vt4 = vtpair::ToGame(vt4);
    std::memcpy(out.data() + 0, &vt0, 4);
    std::memcpy(out.data() + 4, &vt4, 4);
    // Padding bytes after mSimId (+0x0e..0x0f), mParam.extra (+0x1e..0x1f), and mFlags (+0x39..0x3b).
    out[0x0e] = out[0x0f] = 0;
    out[0x1e] = out[0x1f] = 0;
    out[0x39] = out[0x3a] = out[0x3b] = 0;
    return out;
}

// RAII initialiser for the original image's two function-local static cRZStrings in 0x550150 (0x1015d8c, guard
// 0x10db034) and 0x5502e0 (0x1015dac, guard 0x10db038), which the uninitialised mapped image leaves zeroed.
struct StaticFormatterStrings {
    const OriginalImage &img;
    uint32_t savedGuards[2];
    uint8_t savedCur[sizeof(cRZString)];
    uint8_t savedInt[sizeof(cRZString)];

    explicit StaticFormatterStrings(const OriginalImage &image) : img(image)
    {
        savedGuards[0] = *img.At<uint32_t>(0x10db034);
        savedGuards[1] = *img.At<uint32_t>(0x10db038);
        std::memcpy(savedCur, img.At<void>(0x1015d8c), sizeof(savedCur));
        std::memcpy(savedInt, img.At<void>(0x1015dac), sizeof(savedInt));
        *img.At<uint32_t>(0x10db034) = 0x80000000u;
        *img.At<uint32_t>(0x10db038) = 0x80000000u;
        reinterpret_cast<cRZString *>(img.At<void>(0x1015d8c))->Construct();
        reinterpret_cast<cRZString *>(img.At<void>(0x1015dac))->Construct();
    }
    ~StaticFormatterStrings()
    {
        reinterpret_cast<cRZString *>(img.At<void>(0x1015d8c))->Destruct();
        reinterpret_cast<cRZString *>(img.At<void>(0x1015dac))->Destruct();
        std::memcpy(img.At<void>(0x1015d8c), savedCur, sizeof(savedCur));
        std::memcpy(img.At<void>(0x1015dac), savedInt, sizeof(savedInt));
        *img.At<uint32_t>(0x10db034) = savedGuards[0];
        *img.At<uint32_t>(0x10db038) = savedGuards[1];
    }
    StaticFormatterStrings(const StaticFormatterStrings &) = delete;
    StaticFormatterStrings &operator=(const StaticFormatterStrings &) = delete;
};

// ---- Call log shared across all fakes ----
std::vector<uint32_t> gLog;
void Log(uint32_t tag, uint32_t a = 0, uint32_t b = 0)
{
    gLog.push_back(tag);
    gLog.push_back(a);
    gLog.push_back(b);
}

// ---- Fake counted want node (slots 1 AddRef, 2 Release, 23 GetScore, 24 GetInfluence) ----
struct FakeNode {
    void **vt;
    uint32_t id;
    int32_t score;
    int32_t influence;
    uint32_t refs;
};
uint32_t __fastcall NodeAddRef(FakeNode *n, void *)
{
    Log(101, n->id, ++n->refs);
    return n->refs;
}
uint32_t __fastcall NodeRelease(FakeNode *n, void *)
{
    Log(102, n->id, n->refs ? --n->refs : 0);
    return n->refs;
}
int32_t __fastcall NodeGetScore(FakeNode *n, void *)
{
    Log(123, n->id);
    return n->score;
}
int32_t __fastcall NodeGetInfluence(FakeNode *n, void *)
{
    Log(124, n->id);
    return n->influence;
}
void *gNodeVt[26] = {};

// ---- Fake parent / other want instance (slots 1 AddRef, 2 Release, 11 GetSimId, 13 GetGuid, 14 GetParam, 24 GetId) ----
struct FakeOtherWant {
    void **vt;
    uint32_t tag;
    int16_t simId;
    uint32_t guid;
    WantInstanceParam param;
    uint32_t wantId;
    uint32_t refs;
};
uint32_t __fastcall OtherAddRef(FakeOtherWant *w, void *)
{
    Log(201, w->tag, ++w->refs);
    return w->refs;
}
uint32_t __fastcall OtherRelease(FakeOtherWant *w, void *)
{
    Log(202, w->tag, w->refs ? --w->refs : 0);
    return w->refs;
}
int16_t __fastcall OtherGetSimId(FakeOtherWant *w, void *)
{
    Log(211, w->tag);
    return w->simId;
}
uint32_t __fastcall OtherGetGuid(FakeOtherWant *w, void *)
{
    Log(213, w->tag);
    return w->guid;
}
WantInstanceParam *__fastcall OtherGetParam(FakeOtherWant *w, void *)
{
    Log(214, w->tag);
    return &w->param;
}
uint32_t __fastcall OtherGetId(FakeOtherWant *w, void *)
{
    Log(224, w->tag);
    return w->wantId;
}
void *gOtherWantVt[26] = {};

// ---- Fake want definition (slots 6 GetScore, 7 GetInfluence, 10 GetPrimaryIcon, 11 GetSecondaryIcon,
//      12 GetString, 17 GetIntegerOperator, 18 GetIntegerMultiplier) ----
struct FakeDef {
    void **vt;
    int32_t score;
    int32_t influence;
    cGZPersistResourceKey primaryIcon;
    cGZPersistResourceKey secondaryIcon;
    std::string strings[5];
    uint32_t intOp;
    int32_t intMult;
};
int32_t __fastcall DefGetScore(FakeDef *d, void *)
{
    Log(306);
    return d->score;
}
int32_t __fastcall DefGetInfluence(FakeDef *d, void *)
{
    Log(307);
    return d->influence;
}
cGZPersistResourceKey *__fastcall DefGetPrimaryIcon(FakeDef *d, void *)
{
    Log(310);
    return &d->primaryIcon;
}
cGZPersistResourceKey *__fastcall DefGetSecondaryIcon(FakeDef *d, void *)
{
    Log(311);
    return &d->secondaryIcon;
}
void __fastcall DefGetString(FakeDef *d, void *, uint32_t index, cIGZString *out)
{
    Log(312, index);
    const std::string &s = index < 5 ? d->strings[index] : d->strings[0];
    out->FromChar(s.c_str(), static_cast<uint32_t>(s.size()));
}
uint32_t __fastcall DefGetIntOp(FakeDef *d, void *)
{
    Log(317);
    return d->intOp;
}
int32_t __fastcall DefGetIntMult(FakeDef *d, void *)
{
    Log(318);
    return d->intMult;
}
void *gDefVt[22] = {};

// ---- Fake BehaviorConstants, Behavior, ObjectDefinition, ObjectSelector, Object, DataTables, Neighbor,
//      NeighborManager, ObjectDefTable, ObjectTable, Person, WantSimulator, Globals, PersistResourceManager,
//      StringSet, LanguageService, Language ----
struct FakeBehaviorConstants {
    void **vt;
    int16_t constant15;
    uint32_t releases;
};
uint32_t __fastcall BConRelease(FakeBehaviorConstants *b, void *)
{
    Log(402, ++b->releases);
    return 0;
}
int16_t __fastcall BConGetConstant(FakeBehaviorConstants *b, void *, uint32_t idx)
{
    Log(411, idx);
    return idx == 0x0f ? b->constant15 : 0;
}
void *gBConVt[16] = {};

struct FakeBehavior {
    void **vt;
    FakeBehaviorConstants *bcon;
};
uint32_t __fastcall BehGetConstants(FakeBehavior *b, void *, uint32_t id, uint32_t iid, void **out)
{
    Log(429, id, iid);
    *out = b->bcon;
    return b->bcon ? 1 : 0;
}
void *gBehVt[32] = {};

struct FakeObjDef {
    void **vt;
    int32_t field2f;
};
int32_t __fastcall ObjDefGetField(FakeObjDef *d, void *, uint32_t idx)
{
    Log(503, idx);
    return idx == 0x2f ? d->field2f : -1;
}
void *gObjDefVt[8] = {};

struct FakeSelector {
    void **vt;
    uint32_t tag;
    FakeObjDef *def;
    FakeBehavior *beh;
    FakeSelector *master;
    std::string catalogName;
    uint32_t group;
};
FakeObjDef *__fastcall SelGetDef(FakeSelector *s, void *)
{
    Log(604, s->tag);
    return s->def;
}
FakeBehavior *__fastcall SelGetBeh(FakeSelector *s, void *)
{
    Log(618, s->tag);
    return s->beh;
}
FakeSelector *__fastcall SelGetMaster(FakeSelector *s, void *)
{
    Log(627, s->tag);
    return s->master;
}
bool __fastcall SelCopyCatalogName(FakeSelector *s, void *, cIGZString *out)
{
    Log(649, s->tag);
    out->FromChar(s->catalogName.c_str(), static_cast<uint32_t>(s->catalogName.size()));
    return true;
}
uint32_t __fastcall SelGetGroup(FakeSelector *s, void *)
{
    Log(666, s->tag);
    return s->group;
}
void *gSelVt[70] = {};

struct FakeSimObject {
    void **vt;
    FakeSelector *selector;
};
FakeSelector *__fastcall SimObjGetInfo(FakeSimObject *o, void *)
{
    Log(761);
    return o->selector;
}
void *gSimObjVt[64] = {};

struct FakeDataTables {
    void **vt;
    bool hasEntry;
    bool boolEntry;
};
bool __fastcall DTHasEntry(FakeDataTables *dt, void *, uint32_t tableId, const void * /*key*/)
{
    Log(829, tableId);
    return dt->hasEntry;
}
bool __fastcall DTGetBoolEntry(FakeDataTables *dt, void *, uint32_t tableId, const char *key)
{
    Log(835, tableId, key ? static_cast<uint32_t>(std::strlen(key)) : 0);
    return dt->boolEntry;
}
void *gDataTablesVt[38] = {};

struct FakeNeighbor {
    void **vt;
    FakeSelector *personData;
    FakeDataTables *dataTables;
    uint16_t genderAttr;
};
FakeSelector *__fastcall NbrGetPersonData(FakeNeighbor *n, void *)
{
    Log(910);
    return n->personData;
}
FakeDataTables *__fastcall NbrGetDataTables(FakeNeighbor *n, void *, uint8_t create)
{
    Log(914, create);
    return n->dataTables;
}
uint16_t __fastcall NbrGetAttribute(FakeNeighbor *n, void *, int32_t idx)
{
    Log(916, static_cast<uint32_t>(idx));
    return idx == 0x41 ? n->genderAttr : 0;
}
void *gNeighborVt[20] = {};

struct FakeNeighborMgr {
    void **vt;
    FakeNeighbor *nbr;
};
FakeNeighbor *__fastcall NbrMgrGetNeighbor(FakeNeighborMgr *m, void *, int32_t simId, uint8_t flag)
{
    Log(1016, static_cast<uint32_t>(simId & 0xffff), flag);
    return m->nbr;
}
void *gNeighborMgrVt[20] = {};

struct FakeObjDefTable {
    void **vt;
    FakeSelector *record;
};
FakeSelector *__fastcall DefTableFindRecord(FakeObjDefTable *t, void *, uint32_t guid)
{
    Log(1114, guid);
    return t->record;
}
void *gObjDefTableVt[16] = {};

struct FakePerson {
    void **vt;
    FakeSimObject *simObj;
    uint16_t simId;
};
FakeSimObject *__fastcall PersonGetSimObj(FakePerson *p, void *)
{
    Log(1208);
    return p->simObj;
}
uint16_t __fastcall PersonGetData(FakePerson *p, void *, uint32_t field, uint32_t flag)
{
    Log(1210, field, flag);
    return field == 0x1f ? p->simId : 0;
}
void *gPersonVt[14] = {};

struct FakeObjTable {
    void **vt;
    FakePerson *selected;
    FakeSimObject *careerObj;
};
FakePerson *__fastcall ObjTableGetSelected(FakeObjTable *t, void *)
{
    Log(1339);
    return t->selected;
}
FakeSimObject *__fastcall ObjTableFindGuid(FakeObjTable *t, void *, uint32_t guid)
{
    Log(1342, guid);
    return t->careerObj;
}
void *gObjTableVt[46] = {};

struct FakeWantSim {
    void **vt;
    FakeDef *def;
    std::string textSingular;
    std::string textPlural;
    WantResourceKey keyFirst;
    WantResourceKey keySecond;
};
void *__fastcall WantSimGetDef(FakeWantSim *s, void *, uint32_t guid)
{
    Log(1423, guid);
    return s->def;
}
void __fastcall WantSimGetWantText(FakeWantSim *s, void *, int16_t key, uint32_t index, cIGZString *out)
{
    Log(1427, static_cast<uint16_t>(key), index);
    const std::string &txt = (index == 2) ? s->textPlural : s->textSingular;
    out->FromChar(txt.c_str(), static_cast<uint32_t>(txt.size()));
}
WantResourceKey *__fastcall WantSimKeyFirst(FakeWantSim *s, void *, WantResourceKey *out, int16_t key)
{
    Log(1428, static_cast<uint16_t>(key));
    *out = s->keyFirst;
    return out;
}
WantResourceKey *__fastcall WantSimKeySecond(FakeWantSim *s, void *, WantResourceKey *out, int16_t key)
{
    Log(1429, static_cast<uint16_t>(key));
    *out = s->keySecond;
    return out;
}
void *gWantSimVt[32] = {};

struct FakeGlobals {
    void **vt;
    FakeWantSim *wantSim;
    FakeNeighborMgr *nbrMgr;
    FakeObjDefTable *defTable;
    FakeObjTable *objTable;
};
FakeWantSim *__fastcall GlobalsGetWantSim(FakeGlobals *g, void *) { return g->wantSim; }
FakeNeighborMgr *__fastcall GlobalsGetNbrMgr(FakeGlobals *g, void *) { return g->nbrMgr; }
FakeObjDefTable *__fastcall GlobalsGetDefTable(FakeGlobals *g, void *) { return g->defTable; }
FakeObjTable *__fastcall GlobalsGetObjTable(FakeGlobals *g, void *) { return g->objTable; }
void *gGlobalsVt[30] = {};

struct FakeStringSet {
    void **vt;
    std::string text;
    uint32_t releases;
};
uint32_t __fastcall StrSetRelease(FakeStringSet *s, void *)
{
    Log(1502, ++s->releases);
    return 0;
}
bool __fastcall StrSetGetInto(FakeStringSet *s, void *, cIGZString *out, uint32_t idx, int32_t lang)
{
    Log(1507, idx, static_cast<uint32_t>(lang));
    out->FromChar(s->text.c_str(), static_cast<uint32_t>(s->text.size()));
    return true;
}
void *gStrSetVt[10] = {};

struct FakePersistResMgr {
    void **vt;
    bool ok;
    FakeStringSet *strSet;
};
bool __fastcall ResMgrGetPrivate(FakePersistResMgr *m, void *, const cGZPersistResourceKey *key, uint32_t iid,
                                 void **out, uint32_t a, uint32_t b)
{
    Log(1605, key->type, key->group);
    Log(1606, key->instance, iid);
    Log(1607, a, b);
    *out = m->strSet;
    return m->ok;
}
void *gPersistResMgrVt[8] = {};

struct FakeLanguage {
    void **vt;
    bool currencyOk;
    bool intOk;
    bool intIncludesPlus;
};
bool __fastcall LangFormatCurrency(FakeLanguage *l, void *, int32_t low, int32_t high, cIGZString *out,
                                   cIGZString *symbol)
{
    Log(1716, static_cast<uint32_t>(low), static_cast<uint32_t>(high));
    if (!l->currencyOk) return false;
    std::string s = std::string(symbol ? symbol->ToChar() : "") + std::to_string(low);
    out->FromChar(s.c_str(), static_cast<uint32_t>(s.size()));
    return true;
}
bool __fastcall LangFormatInteger(FakeLanguage *l, void *, int32_t low, int32_t high, cIGZString *out)
{
    Log(1718, static_cast<uint32_t>(low), static_cast<uint32_t>(high));
    if (!l->intOk) return false;
    std::string s = (l->intIncludesPlus && low > 0 ? "+" : "") + std::to_string(low);
    out->FromChar(s.c_str(), static_cast<uint32_t>(s.size()));
    return true;
}
void *gLangVt[20] = {};

struct FakeLangService {
    void **vt;
    FakeLanguage *lang;
};
FakeLanguage *__fastcall LangSvcGetLang(FakeLangService *s, void *, uint32_t index)
{
    Log(1838, index);
    return s->lang;
}
void *gLangSvcVt[40] = {};

// ---- Fake IStream / OStream (slots 5 Uint8, 6 Sint16, 8 Sint32, 9 Uint32, 18 GetError) ----
struct FakeOStream {
    void **vt;
    std::vector<uint8_t> bytes;
    uint32_t error;
};
bool __fastcall OSetUint8(FakeOStream *s, void *, uint8_t v)
{
    s->bytes.push_back(v);
    return true;
}
bool __fastcall OSetSint16(FakeOStream *s, void *, int16_t v)
{
    uint8_t b[2];
    std::memcpy(b, &v, 2);
    s->bytes.insert(s->bytes.end(), b, b + 2);
    return true;
}
bool __fastcall OSetSint32(FakeOStream *s, void *, int32_t v)
{
    uint8_t b[4];
    std::memcpy(b, &v, 4);
    s->bytes.insert(s->bytes.end(), b, b + 4);
    return true;
}
bool __fastcall OSetUint32(FakeOStream *s, void *, uint32_t v)
{
    uint8_t b[4];
    std::memcpy(b, &v, 4);
    s->bytes.insert(s->bytes.end(), b, b + 4);
    return true;
}
uint32_t __fastcall OGetError(FakeOStream *s, void *) { return s->error; }
void *gOStreamVt[20] = {};

struct FakeIStream {
    void **vt;
    std::vector<uint8_t> bytes;
    size_t pos;
    uint32_t error;
};
bool __fastcall IGetUint8(FakeIStream *s, void *, uint8_t *out)
{
    if (s->pos + 1 > s->bytes.size()) {
        s->error = 1;
        return false;
    }
    *out = s->bytes[s->pos++];
    return true;
}
bool __fastcall IGetSint16(FakeIStream *s, void *, int16_t *out)
{
    if (s->pos + 2 > s->bytes.size()) {
        s->error = 1;
        return false;
    }
    std::memcpy(out, s->bytes.data() + s->pos, 2);
    s->pos += 2;
    return true;
}
bool __fastcall IGetSint32(FakeIStream *s, void *, int32_t *out)
{
    if (s->pos + 4 > s->bytes.size()) {
        s->error = 1;
        return false;
    }
    std::memcpy(out, s->bytes.data() + s->pos, 4);
    s->pos += 4;
    return true;
}
bool __fastcall IGetUint32(FakeIStream *s, void *, uint32_t *out)
{
    if (s->pos + 4 > s->bytes.size()) {
        s->error = 1;
        return false;
    }
    std::memcpy(out, s->bytes.data() + s->pos, 4);
    s->pos += 4;
    return true;
}
uint32_t __fastcall IGetError(FakeIStream *s, void *) { return s->error; }
void *gIStreamVt[20] = {};

void InitVTables()
{
    static bool done = false;
    if (done) return;
    done = true;

    gNodeVt[1] = reinterpret_cast<void *>(&NodeAddRef);
    gNodeVt[2] = reinterpret_cast<void *>(&NodeRelease);
    gNodeVt[23] = reinterpret_cast<void *>(&NodeGetScore);
    gNodeVt[24] = reinterpret_cast<void *>(&NodeGetInfluence);

    gOtherWantVt[1] = reinterpret_cast<void *>(&OtherAddRef);
    gOtherWantVt[2] = reinterpret_cast<void *>(&OtherRelease);
    gOtherWantVt[11] = reinterpret_cast<void *>(&OtherGetSimId);
    gOtherWantVt[13] = reinterpret_cast<void *>(&OtherGetGuid);
    gOtherWantVt[14] = reinterpret_cast<void *>(&OtherGetParam);
    gOtherWantVt[24] = reinterpret_cast<void *>(&OtherGetId);

    gDefVt[6] = reinterpret_cast<void *>(&DefGetScore);
    gDefVt[7] = reinterpret_cast<void *>(&DefGetInfluence);
    gDefVt[10] = reinterpret_cast<void *>(&DefGetPrimaryIcon);
    gDefVt[11] = reinterpret_cast<void *>(&DefGetSecondaryIcon);
    gDefVt[12] = reinterpret_cast<void *>(&DefGetString);
    gDefVt[17] = reinterpret_cast<void *>(&DefGetIntOp);
    gDefVt[18] = reinterpret_cast<void *>(&DefGetIntMult);

    gBConVt[2] = reinterpret_cast<void *>(&BConRelease);
    gBConVt[11] = reinterpret_cast<void *>(&BConGetConstant);

    gBehVt[29] = reinterpret_cast<void *>(&BehGetConstants);
    gObjDefVt[3] = reinterpret_cast<void *>(&ObjDefGetField);

    gSelVt[4] = reinterpret_cast<void *>(&SelGetDef);
    gSelVt[18] = reinterpret_cast<void *>(&SelGetBeh);
    gSelVt[27] = reinterpret_cast<void *>(&SelGetMaster);
    gSelVt[49] = reinterpret_cast<void *>(&SelCopyCatalogName);
    gSelVt[66] = reinterpret_cast<void *>(&SelGetGroup);

    gSimObjVt[61] = reinterpret_cast<void *>(&SimObjGetInfo);

    gDataTablesVt[29] = reinterpret_cast<void *>(&DTHasEntry);
    gDataTablesVt[35] = reinterpret_cast<void *>(&DTGetBoolEntry);

    gNeighborVt[10] = reinterpret_cast<void *>(&NbrGetPersonData);
    gNeighborVt[14] = reinterpret_cast<void *>(&NbrGetDataTables);
    gNeighborVt[16] = reinterpret_cast<void *>(&NbrGetAttribute);

    gNeighborMgrVt[16] = reinterpret_cast<void *>(&NbrMgrGetNeighbor);
    gObjDefTableVt[14] = reinterpret_cast<void *>(&DefTableFindRecord);

    gPersonVt[8] = reinterpret_cast<void *>(&PersonGetSimObj);
    gPersonVt[10] = reinterpret_cast<void *>(&PersonGetData);

    gObjTableVt[39] = reinterpret_cast<void *>(&ObjTableGetSelected);
    gObjTableVt[42] = reinterpret_cast<void *>(&ObjTableFindGuid);

    gWantSimVt[23] = reinterpret_cast<void *>(&WantSimGetDef);
    gWantSimVt[27] = reinterpret_cast<void *>(&WantSimGetWantText);
    gWantSimVt[28] = reinterpret_cast<void *>(&WantSimKeyFirst);
    gWantSimVt[29] = reinterpret_cast<void *>(&WantSimKeySecond);

    gGlobalsVt[4] = reinterpret_cast<void *>(&GlobalsGetWantSim);
    gGlobalsVt[10] = reinterpret_cast<void *>(&GlobalsGetNbrMgr);
    gGlobalsVt[24] = reinterpret_cast<void *>(&GlobalsGetDefTable);
    gGlobalsVt[26] = reinterpret_cast<void *>(&GlobalsGetObjTable);

    gStrSetVt[2] = reinterpret_cast<void *>(&StrSetRelease);
    gStrSetVt[7] = reinterpret_cast<void *>(&StrSetGetInto);
    gPersistResMgrVt[5] = reinterpret_cast<void *>(&ResMgrGetPrivate);

    gLangVt[16] = reinterpret_cast<void *>(&LangFormatCurrency);
    gLangVt[18] = reinterpret_cast<void *>(&LangFormatInteger);
    gLangSvcVt[38] = reinterpret_cast<void *>(&LangSvcGetLang);

    gOStreamVt[5] = reinterpret_cast<void *>(&OSetUint8);
    gOStreamVt[6] = reinterpret_cast<void *>(&OSetSint16);
    gOStreamVt[8] = reinterpret_cast<void *>(&OSetSint32);
    gOStreamVt[9] = reinterpret_cast<void *>(&OSetUint32);
    gOStreamVt[18] = reinterpret_cast<void *>(&OGetError);

    gIStreamVt[5] = reinterpret_cast<void *>(&IGetUint8);
    gIStreamVt[6] = reinterpret_cast<void *>(&IGetSint16);
    gIStreamVt[8] = reinterpret_cast<void *>(&IGetSint32);
    gIStreamVt[9] = reinterpret_cast<void *>(&IGetUint32);
    gIStreamVt[18] = reinterpret_cast<void *>(&IGetError);
}

// ---- Fake pool fixture for 0x1015d58 (4 KB pages, 0x3c-byte blocks) ----
struct PoolFixture {
    const OriginalImage &img;
    uint8_t savedPool[sizeof(GamePool)];
    uint8_t *pages[4];
    int nextPage = 0;
    std::vector<int> pageEvents;
    static PoolFixture *sActive;

    static void *__fastcall AllocBlock(void *pool, void *)
    {
        return reinterpret_cast<rz::cRZFastFixedAllocator2Common *>(pool)->cRZFastFixedAllocator2Common::Alloc();
    }
    static void __fastcall FreeBlock(void *pool, void *, void *block)
    {
        reinterpret_cast<rz::cRZFastFixedAllocator2<0x3c> *>(pool)->cRZFastFixedAllocator2<0x3c>::Free(block);
    }
    static RZFixedPage *__fastcall NewPage(void *, void *)
    {
        PoolFixture *f = sActive;
        int idx = f->nextPage++ % 4;
        uint8_t *base = f->pages[idx];
        auto *p = reinterpret_cast<RZFixedPage *>(base);
        p->next = p->prev = p;
        p->used = 0;
        // Chain 68 blocks of 0x3c bytes starting at +0x10.
        uint8_t *first = base + 0x10;
        p->freeList = first;
        for (int i = 0; i < 67; ++i) {
            void *nextBlock = first + (i + 1) * 0x3c;
            std::memcpy(first + i * 0x3c, &nextBlock, sizeof(void *));
        }
        void *nullBlock = nullptr;
        std::memcpy(first + 67 * 0x3c, &nullBlock, sizeof(void *));
        f->pageEvents.push_back(100 + idx);
        return p;
    }
    static void __fastcall FreePage(void *, void *, RZFixedPage *page)
    {
        PoolFixture *f = sActive;
        int idx = -1;
        for (int i = 0; i < 4; ++i)
            if (f->pages[i] == reinterpret_cast<uint8_t *>(page)) idx = i;
        f->pageEvents.push_back(200 + idx);
    }

    static void *sPoolVt[4];

    explicit PoolFixture(const OriginalImage &image) : img(image)
    {
        sPoolVt[0] = reinterpret_cast<void *>(&AllocBlock);
        sPoolVt[1] = reinterpret_cast<void *>(&FreeBlock);
        sPoolVt[2] = reinterpret_cast<void *>(&NewPage);
        sPoolVt[3] = reinterpret_cast<void *>(&FreePage);
        std::memcpy(savedPool, img.At<void>(kPoolRva), sizeof(savedPool));
        for (int i = 0; i < 4; ++i) pages[i] = static_cast<uint8_t *>(_aligned_malloc(0x1000, 0x1000));
        sActive = this;
        Reset();
    }
    void Reset()
    {
        nextPage = 0;
        pageEvents.clear();
        auto *pool = img.At<GamePool>(kPoolRva);
        pool->vtable = sPoolVt;
        RZFixedPage *p = NewPage(nullptr, nullptr);
        pool->mCurrent = p;
        pool->mFull = nullptr;
    }
    ~PoolFixture()
    {
        sActive = nullptr;
        std::memcpy(img.At<void>(kPoolRva), savedPool, sizeof(savedPool));
        for (int i = 0; i < 4; ++i) _aligned_free(pages[i]);
    }
    PoolFixture(const PoolFixture &) = delete;
    PoolFixture &operator=(const PoolFixture &) = delete;
};
PoolFixture *PoolFixture::sActive = nullptr;
void *PoolFixture::sPoolVt[4] = {};

template <typename Fn> inline Fn ImgFn(const OriginalImage &img, uint32_t rva)
{
    return reinterpret_cast<Fn>(img.At<void>(rva));
}

// Helpers to build an original or our instance in a 0x3c-byte buffer.
void *BuildOriginalDefault(const OriginalImage &img, void *buf)
{
    return ImgFn<void *(__thiscall *)(void *)>(img, 0x54e490)(buf);
}
cTSWantInstance *BuildOursDefault(void *buf)
{
    return cTSWantInstanceAdapters::ConstructDefault(buf, nullptr);
}

// ============================================================================
// 1. Constructors (0x54e490, 0x54e2b0, 0x54e3c0), Allocate (0x54e570),
//    operator delete (0x54e5a0), Release (0x550690), DeletingDtor (0x54e6a0)
// ============================================================================
DIFF_TEST(WantInstance_ConstructorsAndPool, 0x54e490)
{
    InitVTables();
    PoolFixture pool(ctx.image);
    FakeDef def{gDefVt, 750, -125, {1, 2, 3, 4}, {5, 6, 7, 8}, {"", "s1", "s2", "s3", "s4"}, 1, 1};
    FakeWantSim wantSim{gWantSimVt, &def, "sing", "plur", {0, 0, 0, 0}, {0, 0, 0, 0}};
    FakeGlobals globals{gGlobalsVt, &wantSim, nullptr, nullptr, nullptr};
    SavedPtrGlobal saveGlobals(ctx.image, kTSGlobalsCacheRva, &globals);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    std::mt19937 rng(0x26121801u);

    for (int trial = 0; trial < 40; ++trial) {
        uint8_t seedBuf[cTSWantInstance::kSize];
        for (auto &b : seedBuf) b = static_cast<uint8_t>(rng());

        // (a) Default constructor 0x54e490
        alignas(8) uint8_t origBuf[cTSWantInstance::kSize], ourBuf[cTSWantInstance::kSize];
        std::memcpy(origBuf, seedBuf, sizeof(seedBuf));
        std::memcpy(ourBuf, seedBuf, sizeof(seedBuf));
        void *origRet = BuildOriginalDefault(ctx.image, origBuf);
        cTSWantInstance *ourRet = BuildOursDefault(ourBuf);
        if (origRet != origBuf || ourRet != reinterpret_cast<cTSWantInstance *>(ourBuf)) {
            ctx.Fail("default ctor return pointer mismatch");
            return;
        }
        if (SnapshotInstance(origBuf) != SnapshotInstance(ourBuf)) {
            ctx.Fail("default ctor memory mismatch");
            return;
        }

        // (b) Parameterised constructor 0x54e2b0 across node/parent/globals/wantSim/def cases
        const int16_t simId = static_cast<int16_t>(rng());
        const uint32_t guid = rng();
        WantInstanceParam param{rng() % 7, rng(), static_cast<int16_t>(rng()), static_cast<uint16_t>(rng())};
        const bool hasNode = (trial % 5) == 0;
        const bool hasParent = (trial % 2) == 0;
        const int globalsMode = trial % 4; // 0 null globals, 1 null wantSim, 2 null def, 3 valid def
        *ctx.image.At<void *>(kTSGlobalsCacheRva) = (globalsMode == 0) ? nullptr : static_cast<void *>(&globals);
        globals.wantSim = (globalsMode == 1) ? nullptr : &wantSim;
        wantSim.def = (globalsMode == 2) ? nullptr : &def;
        def.score = static_cast<int32_t>(rng());
        def.influence = static_cast<int32_t>(rng());

        FakeNode origNode{gNodeVt, 1, static_cast<int32_t>(rng()), static_cast<int32_t>(rng()), 1};
        FakeNode ourNode = origNode;
        FakeOtherWant origParent{gOtherWantVt, 2, 11, 0x1234, param, 99, 1};
        FakeOtherWant ourParent = origParent;

        std::memcpy(origBuf, seedBuf, sizeof(seedBuf));
        std::memcpy(ourBuf, seedBuf, sizeof(seedBuf));
        gLog.clear();
        ImgFn<void *(__thiscall *)(void *, int32_t, uint32_t, const WantInstanceParam *, void *, void *)>(
            ctx.image, 0x54e2b0)(origBuf, simId, guid, &param, hasNode ? &origNode : nullptr,
                                 hasParent ? &origParent : nullptr);
        auto origLog = gLog;

        gLog.clear();
        cTSWantInstanceAdapters::ConstructParams(
            ourBuf, nullptr, simId, guid, &param, hasNode ? reinterpret_cast<cITSWantNode *>(&ourNode) : nullptr,
            hasParent ? reinterpret_cast<cITSWantInstance *>(&ourParent) : nullptr);
        auto snapNoPtrs = [](const void *obj) {
            auto s = SnapshotInstance(obj);
            std::memset(s.data() + 0x20, 0, 8);
            return s;
        };
        auto *origPtrs = reinterpret_cast<const cTSWantInstance *>(origBuf);
        auto *ourPtrs = reinterpret_cast<const cTSWantInstance *>(ourBuf);
        const bool ptrsOk =
            (origPtrs->mWantNode == (hasNode ? reinterpret_cast<cITSWantNode *>(&origNode) : nullptr)) &&
            (ourPtrs->mWantNode == (hasNode ? reinterpret_cast<cITSWantNode *>(&ourNode) : nullptr)) &&
            (origPtrs->mParentInstance == (hasParent ? reinterpret_cast<cITSWantInstance *>(&origParent) : nullptr)) &&
            (ourPtrs->mParentInstance == (hasParent ? reinterpret_cast<cITSWantInstance *>(&ourParent) : nullptr));
        if (origLog != gLog || !ptrsOk || snapNoPtrs(origBuf) != snapNoPtrs(ourBuf)) {
            ctx.Fail("params ctor mismatch");
            return;
        }

        // Destroy both non-deleting (flags=0) through slot 41 to test destructor release order.
        gLog.clear();
        auto **origVt = ReadVTable(origBuf);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(origVt[41])(origBuf, 0);
        origLog = gLog;

        gLog.clear();
        auto **ourVt = ReadVTable(ourBuf);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(ourVt[41])(ourBuf, 0);
        if (origLog != gLog || origNode.refs != ourNode.refs || origParent.refs != ourParent.refs) {
            ctx.Fail("non-deleting dtor mismatch");
            return;
        }

        // (c) Clone constructor 0x54e3c0
        FakeOtherWant otherSrc{gOtherWantVt, 3, static_cast<int16_t>(rng()), rng(), param, rng(), 1};
        std::memcpy(origBuf, seedBuf, sizeof(seedBuf));
        std::memcpy(ourBuf, seedBuf, sizeof(seedBuf));
        gLog.clear();
        ImgFn<void *(__thiscall *)(void *, void *, void *, void *)>(ctx.image, 0x54e3c0)(
            origBuf, &otherSrc, &origNode, hasParent ? &origParent : nullptr);
        origLog = gLog;

        gLog.clear();
        cTSWantInstanceAdapters::ConstructClone(ourBuf, nullptr, reinterpret_cast<cITSWantInstance *>(&otherSrc),
                                                reinterpret_cast<cITSWantNode *>(&ourNode),
                                                hasParent ? reinterpret_cast<cITSWantInstance *>(&ourParent) : nullptr);
        const bool clonePtrsOk =
            (origPtrs->mWantNode == reinterpret_cast<cITSWantNode *>(&origNode)) &&
            (ourPtrs->mWantNode == reinterpret_cast<cITSWantNode *>(&ourNode)) &&
            (origPtrs->mParentInstance == (hasParent ? reinterpret_cast<cITSWantInstance *>(&origParent) : nullptr)) &&
            (ourPtrs->mParentInstance == (hasParent ? reinterpret_cast<cITSWantInstance *>(&ourParent) : nullptr));
        if (origLog != gLog || !clonePtrsOk || snapNoPtrs(origBuf) != snapNoPtrs(ourBuf)) {
            ctx.Fail("clone ctor mismatch");
            return;
        }
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(origVt[41])(origBuf, 0);
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(ourVt[41])(ourBuf, 0);
    }

    // (d) Pool Allocate (0x54e570), Release -> deleting dtor (0x550690 -> 0x54e6a0), and operator delete (0x54e5a0).
    for (int mode = 0; mode < 2; ++mode) {
        pool.Reset();
        auto *origPool = ctx.image.At<GamePool>(kPoolRva);
        void *origBlock = ImgFn<void *(__cdecl *)(size_t)>(ctx.image, 0x54e570)(cTSWantInstance::kSize);
        const uint32_t origUsedAfterAlloc = origPool->mCurrent->used;
        BuildOriginalDefault(ctx.image, origBlock);
        auto **origVt = ReadVTable(origBlock);
        if (mode == 0) {
            // Release at refcount 0 -> deletes & returns to pool.
            uint32_t origRel = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt[2])(origBlock);
            const auto origPageEvents = pool.pageEvents;

            pool.Reset();
            void *ourBlock = cTSWantInstanceAdapters::Allocate(cTSWantInstance::kSize);
            const uint32_t ourUsedAfterAlloc = origPool->mCurrent->used;
            cTSWantInstance *ourInst = BuildOursDefault(ourBlock);
            uint32_t ourRel = static_cast<cITSWantInstance *>(ourInst)->Release();
            if (origUsedAfterAlloc != ourUsedAfterAlloc || origRel != ourRel || origPageEvents != pool.pageEvents) {
                ctx.Fail("pool alloc + Release deleting dtor mismatch");
                return;
            }
        } else {
            // Direct operator delete (0x54e5a0) on null and non-null block.
            ImgFn<void(__cdecl *)(void *)>(ctx.image, 0x54e5a0)(nullptr);
            ImgFn<void(__cdecl *)(void *)>(ctx.image, 0x54e5a0)(origBlock);
            const auto origPageEvents = pool.pageEvents;

            pool.Reset();
            void *ourBlock = cTSWantInstance::operator new(cTSWantInstance::kSize);
            cTSWantInstance::operator delete(nullptr);
            cTSWantInstance::operator delete(ourBlock);
            if (origPageEvents != pool.pageEvents) {
                ctx.Fail("operator delete mismatch");
                return;
            }
        }
    }
}

// ============================================================================
// 2. All slots on both faces (+0 cITSWantInstance, +4 cIGZSerializable):
//    QI, AddRef, Release (including +4 thunks), GetGZCLSID, getters/setters/flags.
// ============================================================================
DIFF_TEST(WantInstance_AllSlotsAndFaces, 0x5503c0)
{
    InitVTables();
    FakeDef def{gDefVt, 100, 200, {1, 2, 3, 4}, {5, 6, 7, 8}, {}, 1, 1};
    FakeWantSim wantSim{gWantSimVt, &def, "", "", {}, {}};
    FakeGlobals globals{gGlobalsVt, &wantSim, nullptr, nullptr, nullptr};
    SavedPtrGlobal saveGlobals(ctx.image, kTSGlobalsCacheRva, &globals);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    std::mt19937 rng(0x26121802u);

    alignas(8) uint8_t origBuf[cTSWantInstance::kSize], ourBuf[cTSWantInstance::kSize];
    std::memset(origBuf, 0x5a, sizeof(origBuf));
    std::memset(ourBuf, 0x5a, sizeof(ourBuf));
    BuildOriginalDefault(ctx.image, origBuf);
    cTSWantInstance *ourObj = BuildOursDefault(ourBuf);
    auto **origVt0 = ReadVTable(origBuf, 0);
    auto **origVt4 = ReadVTable(origBuf, 4);
    auto *ourFace0 = static_cast<cITSWantInstance *>(ourObj);
    auto *ourFace4 = static_cast<cIGZSerializable *>(ourObj);

    // QueryInterface on both faces (+0 and +4 thunk 0x550409) for all IIDs.
    const uint32_t iids[] = {0, 1, cTSWantInstance::kIid, cTSWantInstance::kSerializableIid, 0xdeadbeefu};
    for (uint32_t iid : iids) {
        for (int face = 0; face < 2; ++face) {
            void *origOut = reinterpret_cast<void *>(0x11111111u);
            void *ourOut = reinterpret_cast<void *>(0x11111111u);
            bool origOk = face == 0
                              ? reinterpret_cast<bool(__thiscall *)(void *, uint32_t, void **)>(origVt0[0])(origBuf, iid,
                                                                                                            &origOut)
                              : reinterpret_cast<bool(__thiscall *)(void *, uint32_t, void **)>(origVt4[0])(
                                    origBuf + 4, iid, &origOut);
            bool ourOk = face == 0 ? ourFace0->QueryInterface(iid, &ourOut) : ourFace4->QueryInterface(iid, &ourOut);
            ptrdiff_t origOff = origOk ? (static_cast<uint8_t *>(origOut) - origBuf) : -1;
            ptrdiff_t ourOff = ourOk ? (static_cast<uint8_t *>(ourOut) - ourBuf) : -1;
            if (origOk != ourOk || origOff != ourOff || SnapshotInstance(origBuf) != SnapshotInstance(ourBuf)) {
                ctx.Fail("QueryInterface mismatch");
                return;
            }
        }
    }

    // AddRef / Release through both faces (+4 thunks 0x1448e9, 0x5506aa) while refCount > 1.
    uint32_t oAr0 = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt0[1])(origBuf);
    uint32_t uAr0 = ourFace0->AddRef();
    uint32_t oAr4 = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt4[1])(origBuf + 4);
    uint32_t uAr4 = ourFace4->AddRef();
    uint32_t oRel0 = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt0[2])(origBuf);
    uint32_t uRel0 = ourFace0->Release();
    uint32_t oRel4 = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt4[2])(origBuf + 4);
    uint32_t uRel4 = ourFace4->Release();
    if (oAr0 != uAr0 || oAr4 != uAr4 || oRel0 != uRel0 || oRel4 != uRel4) {
        ctx.Fail("AddRef/Release across faces mismatch");
        return;
    }

    // GetGZCLSID (+4 slot 5, 0x54faa0).
    uint32_t oClsid = reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt4[5])(origBuf + 4);
    uint32_t uClsid = ourFace4->GetGZCLSID();
    if (oClsid != uClsid) {
        ctx.Fail("GetGZCLSID mismatch");
        return;
    }

    // Exercise getters/setters/flags across random states.
    FakeNode origNodeA{gNodeVt, 10, 1, 2, 1}, ourNodeA = origNodeA;
    FakeNode origNodeB{gNodeVt, 11, 3, 4, 1}, ourNodeB = origNodeB;
    FakeOtherWant origParent{gOtherWantVt, 20, 1, 2, {}, 3, 1}, ourParent = origParent;

    for (int i = 0; i < 40; ++i) {
        const uint32_t kind = i % 8;
        const uint32_t val = rng();
        const int16_t extra = static_cast<int16_t>(rng());
        const int16_t simId = static_cast<int16_t>(rng());
        const uint32_t guid = rng();
        const uint32_t id = (i % 3 == 0) ? 0u : rng();
        const int32_t score = static_cast<int32_t>(rng());
        const int32_t infl = static_cast<int32_t>(rng());
        const float weight = static_cast<float>(static_cast<int32_t>(rng() % 2000) - 1000) * 0.25f;

        // Set fields directly on param/guid, and via slots for setters.
        reinterpret_cast<cTSWantInstance *>(origBuf)->mGuid = guid;
        ourObj->mGuid = guid;
        reinterpret_cast<cTSWantInstance *>(origBuf)->mParam = {kind, val, extra, 0};
        ourObj->mParam = {kind, val, extra, 0};

        // Slot 31 SetSimId, 32 SetId, 33 SetWeight, 34 SetScore, 35 SetInfluence, 30 SetParamSimId
        reinterpret_cast<void(__thiscall *)(void *, int32_t)>(origVt0[31])(origBuf, simId);
        ourFace0->SetSimId(simId);
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(origVt0[32])(origBuf, id);
        ourFace0->SetId(id);
        reinterpret_cast<void(__thiscall *)(void *, float)>(origVt0[33])(origBuf, weight);
        ourFace0->SetWeight(weight);
        reinterpret_cast<void(__thiscall *)(void *, int32_t)>(origVt0[34])(origBuf, score);
        ourFace0->SetScore(score);
        reinterpret_cast<void(__thiscall *)(void *, int32_t)>(origVt0[35])(origBuf, infl);
        ourFace0->SetInfluence(infl);
        const int16_t newParamSim = static_cast<int16_t>(rng());
        reinterpret_cast<void(__thiscall *)(void *, int32_t)>(origVt0[30])(origBuf, newParamSim);
        ourFace0->SetParamSimId(newParamSim);

        // Slot 29 SetLocked, 38 SetCheckState, 39 SetFulfilled, 40 SetTransient (test junk upper bytes on bools)
        const bool locked = (rng() & 1) != 0;
        const int32_t checkState = static_cast<int32_t>(i % 4);
        const bool fulfilled = (rng() & 1) != 0;
        const bool transient = (rng() & 1) != 0;
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(origVt0[29])(origBuf, locked ? 0x123401u : 0x123400u);
        ourFace0->SetLocked(locked);
        reinterpret_cast<void(__thiscall *)(void *, int32_t)>(origVt0[38])(origBuf, checkState);
        ourFace0->SetCheckState(checkState);
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(origVt0[39])(origBuf, fulfilled ? 0xabcd01u : 0xabcd00u);
        ourFace0->SetFulfilled(fulfilled);
        reinterpret_cast<void(__thiscall *)(void *, uint32_t)>(origVt0[40])(origBuf, transient ? 0x555501u : 0x555500u);
        ourFace0->SetTransient(transient);

        // Slot 36 SetWantNode (null -> A -> A -> B -> null)
        FakeNode *oNode = (i % 4 == 0) ? nullptr : ((i % 2) ? &origNodeA : &origNodeB);
        FakeNode *uNode = (i % 4 == 0) ? nullptr : ((i % 2) ? &ourNodeA : &ourNodeB);
        gLog.clear();
        reinterpret_cast<void(__thiscall *)(void *, void *)>(origVt0[36])(origBuf, oNode);
        auto oLog = gLog;
        gLog.clear();
        ourFace0->SetWantNode(reinterpret_cast<cITSWantNode *>(uNode));
        if (oLog != gLog) {
            ctx.Fail("SetWantNode log mismatch");
            return;
        }

        // Slot 37 ClearParentInstance (both null and non-null)
        if (i % 2 == 0) {
            reinterpret_cast<cTSWantInstance *>(origBuf)->mParentInstance =
                reinterpret_cast<cITSWantInstance *>(&origParent);
            ourObj->mParentInstance = reinterpret_cast<cITSWantInstance *>(&ourParent);
        }
        gLog.clear();
        reinterpret_cast<void(__thiscall *)(void *)>(origVt0[37])(origBuf);
        oLog = gLog;
        gLog.clear();
        ourFace0->ClearParentInstance();
        if (oLog != gLog) {
            ctx.Fail("ClearParentInstance log mismatch");
            return;
        }

        // Slot 12 GetDefinition across null globals / null wantSim / valid def
        *ctx.image.At<void *>(kTSGlobalsCacheRva) = (i % 3 == 0) ? nullptr : static_cast<void *>(&globals);
        globals.wantSim = (i % 3 == 1) ? nullptr : &wantSim;
        void *oDef = reinterpret_cast<void *(__thiscall *)(void *)>(origVt0[12])(origBuf);
        void *uDef = ourFace0->GetDefinition();
        if (oDef != uDef) {
            ctx.Fail("GetDefinition mismatch");
            return;
        }

        // Compare all getters: slots 10, 11, 13, 14, 15, 16, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28
        const bool match =
            reinterpret_cast<int32_t(__thiscall *)(void *)>(origVt0[10])(origBuf) == ourFace0->GetLevel() &&
            reinterpret_cast<int16_t(__thiscall *)(void *)>(origVt0[11])(origBuf) == ourFace0->GetSimId() &&
            reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt0[13])(origBuf) == ourFace0->GetGuid() &&
            (reinterpret_cast<uint8_t *>(reinterpret_cast<void *(__thiscall *)(void *)>(origVt0[14])(origBuf)) -
             origBuf) == (reinterpret_cast<uint8_t *>(ourFace0->GetParam()) - ourBuf) &&
            reinterpret_cast<int16_t(__thiscall *)(void *)>(origVt0[15])(origBuf) == ourFace0->GetParamSimId() &&
            reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt0[16])(origBuf) == ourFace0->GetParamGuid() &&
            reinterpret_cast<int32_t(__thiscall *)(void *)>(origVt0[18])(origBuf) == ourFace0->GetScore() &&
            reinterpret_cast<int32_t(__thiscall *)(void *)>(origVt0[19])(origBuf) == ourFace0->GetInfluence() &&
            (reinterpret_cast<void *(__thiscall *)(void *)>(origVt0[20])(origBuf) == oNode) &&
            (ourFace0->GetWantNode() == reinterpret_cast<cITSWantNode *>(uNode)) &&
            (reinterpret_cast<void *(__thiscall *)(void *)>(origVt0[21])(origBuf) == nullptr) &&
            (ourFace0->GetParentInstance() == nullptr) &&
            reinterpret_cast<bool(__thiscall *)(void *)>(origVt0[22])(origBuf) == ourFace0->IsLocked() &&
            reinterpret_cast<bool(__thiscall *)(void *)>(origVt0[23])(origBuf) == ourFace0->HasId() &&
            reinterpret_cast<uint32_t(__thiscall *)(void *)>(origVt0[24])(origBuf) == ourFace0->GetId() &&
            reinterpret_cast<float(__thiscall *)(void *)>(origVt0[25])(origBuf) == ourFace0->GetWeight() &&
            reinterpret_cast<int32_t(__thiscall *)(void *)>(origVt0[26])(origBuf) == ourFace0->GetCheckState() &&
            reinterpret_cast<bool(__thiscall *)(void *)>(origVt0[27])(origBuf) == ourFace0->IsFulfilled() &&
            reinterpret_cast<bool(__thiscall *)(void *)>(origVt0[28])(origBuf) == ourFace0->IsTransient();
        if (!match) {
            ctx.Fail("getter mismatch");
            return;
        }
    }

    // Clean up any held node before exit.
    reinterpret_cast<void(__thiscall *)(void *, void *)>(origVt0[36])(origBuf, nullptr);
    ourFace0->SetWantNode(nullptr);

    // Final Release from mRefCount == 1 -> 0 through both faces (+0 and +4 thunk 0x5506aa),
    // verifying both child release and pool free on deletion.
    PoolFixture pool(ctx.image);
    for (int face = 0; face < 2; ++face) {
        pool.Reset();
        void *oBlk = ImgFn<void *(__cdecl *)(uint32_t)>(ctx.image, 0x54e570)(cTSWantInstance::kSize);
        BuildOriginalDefault(ctx.image, oBlk);
        auto **oVt0 = ReadVTable(oBlk);
        auto **oVt4 = ReadVTable(static_cast<uint8_t *>(oBlk) + 4);
        reinterpret_cast<void(__thiscall *)(void *, void *)>(oVt0[36])(oBlk, &origNodeA);
        reinterpret_cast<uint32_t(__thiscall *)(void *)>(oVt0[1])(oBlk); // mRefCount = 1
        gLog.clear();
        uint32_t oRel = face == 0 ? reinterpret_cast<uint32_t(__thiscall *)(void *)>(oVt0[2])(oBlk)
                                  : reinterpret_cast<uint32_t(__thiscall *)(void *)>(oVt4[2])(
                                        static_cast<uint8_t *>(oBlk) + 4);
        const auto oLog = gLog;
        const auto oEvents = pool.pageEvents;

        pool.Reset();
        void *uBlk = cTSWantInstanceAdapters::Allocate(cTSWantInstance::kSize);
        cTSWantInstance *uInst = BuildOursDefault(uBlk);
        static_cast<cITSWantInstance *>(uInst)->SetWantNode(reinterpret_cast<cITSWantNode *>(&ourNodeA));
        static_cast<cITSWantInstance *>(uInst)->AddRef(); // mRefCount = 1
        gLog.clear();
        uint32_t uRel = face == 0 ? static_cast<cITSWantInstance *>(uInst)->Release()
                                  : static_cast<cIGZSerializable *>(uInst)->Release();
        if (oRel != uRel || oLog != gLog || oEvents != pool.pageEvents) {
            ctx.Fail("final Release (refCount 1 -> 0) mismatch");
            return;
        }
    }
}

// ============================================================================
// 3. Equals (0x54fe40), MatchesEvent (0x54ff90), IsMoreGeneralThan (0x54fee0),
//    GetTooltipString (0x54fab0), GetPrimaryIcon (0x54fb90),
//    GetSecondaryIcon (0x54fc30), GetTargetSelector (0x54fb00)
// ============================================================================
DIFF_TEST(WantInstance_ComparisonAndTarget, 0x54ff90)
{
    InitVTables();
    FakeObjDef objDef{gObjDefVt, 0x42};
    FakeSelector masterSel{gSelVt, 2, &objDef, nullptr, nullptr, "Master", 0x100};
    FakeSelector childSel{gSelVt, 1, &objDef, nullptr, &masterSel, "Child", 0x200};
    FakeNeighbor nbr{gNeighborVt, &childSel, nullptr, 0};
    FakeNeighborMgr nbrMgr{gNeighborMgrVt, &nbr};
    FakeObjDefTable defTable{gObjDefTableVt, &childSel};
    FakeDef def{gDefVt, 100, 50, {0x11, 0x22, 0x33, 0}, {0x44, 0x55, 0x66, 0}, {"", "s1", "s2", "s3", "tip"}, 1, 1};
    FakeWantSim wantSim{gWantSimVt, &def, "", "", {0x856ddbacu, 0x499db772u, 0x1001u, 0},
                        {0x856ddbacu, 0x499db772u, 0x2002u, 0}};
    FakeGlobals globals{gGlobalsVt, &wantSim, &nbrMgr, &defTable, nullptr};
    SavedPtrGlobal saveGlobals(ctx.image, kTSGlobalsCacheRva, &globals);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    alignas(8) uint8_t origBuf[cTSWantInstance::kSize], ourBuf[cTSWantInstance::kSize];
    std::memset(origBuf, 0x5a, sizeof(origBuf));
    std::memset(ourBuf, 0x5a, sizeof(ourBuf));
    BuildOriginalDefault(ctx.image, origBuf);
    cTSWantInstance *ourObj = BuildOursDefault(ourBuf);
    auto **origVt = ReadVTable(origBuf);
    auto *ourFace = static_cast<cITSWantInstance *>(ourObj);
    auto *origObj = reinterpret_cast<cTSWantInstance *>(origBuf);

    // GetTooltipString (0x54fab0)
    {
        cRZString oTip, uTip;
        reinterpret_cast<void(__thiscall *)(void *, cIGZString *)>(origVt[7])(origBuf, &oTip);
        ourFace->GetTooltipString(&uTip);
        if (oTip.mString != uTip.mString) {
            ctx.Fail("GetTooltipString mismatch");
            return;
        }
    }

    // Equals (0x54fe40) and IsMoreGeneralThan (0x54fee0) across all kinds 0..7 + edge cases
    std::mt19937 rng(0x26121803u);
    for (int t = 0; t < 120; ++t) {
        const uint32_t kind = t % 8;
        const int16_t simId = (t % 5 == 0) ? 10 : 20;
        const uint32_t guid = (t % 7 == 0) ? 0xaaaau : 0xbbbbu;
        const uint32_t val = (t % 3 == 0) ? 0u : ((t % 3 == 1) ? 0x00010005u : 0x00020005u);
        const int16_t extra = (t % 4 == 0) ? 0 : static_cast<int16_t>(t % 5);

        origObj->mSimId = ourObj->mSimId = simId;
        origObj->mGuid = ourObj->mGuid = guid;
        origObj->mParam = ourObj->mParam = {kind, val, extra, 0};

        FakeOtherWant other{gOtherWantVt, 1, (t % 6 == 0) ? int16_t(simId + 1) : simId,
                            (t % 9 == 0) ? (guid ^ 1) : guid,
                            {(t % 11 == 0) ? (kind ^ 1) : kind, (t % 2) ? val : ((t % 4) ? 0x00030005u : 0u),
                             (t % 3 == 0) ? extra : int16_t(extra + 1), 0},
                            1, 1};

        bool oEq = reinterpret_cast<bool(__thiscall *)(void *, void *)>(origVt[3])(origBuf, &other);
        bool uEq = ourFace->Equals(reinterpret_cast<cITSWantInstance *>(&other));
        bool oGen = reinterpret_cast<bool(__thiscall *)(void *, void *)>(origVt[5])(origBuf, &other);
        bool uGen = ourFace->IsMoreGeneralThan(reinterpret_cast<cITSWantInstance *>(&other));
        if (oEq != uEq || oGen != uGen) {
            ctx.Fail("Equals/IsMoreGeneralThan mismatch");
            return;
        }
    }

    // MatchesEvent (0x54ff90) across all kinds 0..7, operators 0..5, category lookup & master resolution
    alignas(8) uint8_t evBuf[cTSWantInstance::kSize];
    cTSWantInstance *ev = BuildOursDefault(evBuf);
    for (int t = 0; t < 160; ++t) {
        const uint32_t kind = t % 8;
        origObj->mSimId = ourObj->mSimId = 7;
        origObj->mGuid = ourObj->mGuid = 0x12345678u;
        ev->mSimId = (t % 19 == 0) ? 8 : 7;
        ev->mGuid = (t % 23 == 0) ? 0x87654321u : 0x12345678u;
        def.intOp = t % 6;

        uint32_t wVal = (t % 3 == 0) ? 0u : ((t % 3 == 1) ? 0x42u : 0x00050042u);
        uint32_t eVal = (t % 4 == 0) ? 0u : ((t % 4 == 1) ? 0x42u : 0x99u);
        int16_t wExtra = (t % 5 == 0) ? 0 : static_cast<int16_t>((t % 5) - 2);
        int16_t eExtra = static_cast<int16_t>((t % 7) - 3);
        uint32_t eKind = (kind == 3) ? static_cast<uint32_t>(2 + ((t / 8) % 3)) : kind; // 2, 3, or 4 for kind 3

        defTable.record = ((t / 8) % 5 == 0) ? nullptr : &childSel;
        childSel.master = ((t / 8) % 2 == 0) ? &masterSel : nullptr;
        objDef.field2f = ((t / 16) % 2 == 0) ? static_cast<int32_t>(wVal) : 0x777;

        origObj->mParam = ourObj->mParam = {kind, wVal, wExtra, 0};
        ev->mParam = {eKind, eVal, eExtra, 0};

        bool oMatch = reinterpret_cast<bool(__thiscall *)(void *, const void *)>(origVt[4])(origBuf, ev);
        bool uMatch = ourFace->MatchesEvent(ev);
        if (oMatch != uMatch) {
            ctx.Fail("MatchesEvent mismatch");
            return;
        }
    }

    // Explicit edge cases for Equals (kind 1 low-16-bit comparison) and MatchesEvent
    // (kind 1 mismatch, kind 2 wildcard event value, kind 3 exact match bypassing extra).
    origObj->mSimId = ourObj->mSimId = ev->mSimId = 7;
    origObj->mGuid = ourObj->mGuid = ev->mGuid = 0x12345678u;
    {
        origObj->mParam = ourObj->mParam = {1, 0x00010005u, 3, 0};
        FakeOtherWant other1{gOtherWantVt, 1, 7, 0x12345678u, {1, 0x00020005u, 3, 0}, 1, 1};
        bool oEq = reinterpret_cast<bool(__thiscall *)(void *, void *)>(origVt[3])(origBuf, &other1);
        bool uEq = ourFace->Equals(reinterpret_cast<cITSWantInstance *>(&other1));
        if (oEq != uEq) {
            ctx.Fail("Equals kind 1 low-16 mismatch");
            return;
        }
    }
    def.intOp = 1;
    using Param = decltype(cTSWantInstance::mParam);
    struct MatchCase {
        Param want;
        Param ev;
    };
    const MatchCase edgeCases[] = {
        {{1, 0x00010042u, 0, 0}, {1, 0x00020099u, 0, 0}}, // kind 1 different sim id
        {{1, 0x00010042u, 0, 0}, {1, 0x00020042u, 0, 0}}, // kind 1 same low-16 sim id
        {{2, 0x42u, 0, 0}, {2, 0u, 0, 0}},                // kind 2 event value == 0 wildcard
        {{3, 0x42u, 5, 0}, {3, 0x42u, 1, 0}},             // kind 3 exact match returns true before extra check
    };
    for (const auto &mc : edgeCases) {
        origObj->mParam = ourObj->mParam = mc.want;
        ev->mParam = mc.ev;
        bool oMatch = reinterpret_cast<bool(__thiscall *)(void *, const void *)>(origVt[4])(origBuf, ev);
        bool uMatch = ourFace->MatchesEvent(ev);
        if (oMatch != uMatch) {
            ctx.Fail("MatchesEvent edge case mismatch");
            return;
        }
    }

    // Explicit kind-3 category lookup coverage (wVal != 0 with event.kind == 2/3/4, null/direct/master selector).
    origObj->mSimId = ourObj->mSimId = ev->mSimId = 7;
    origObj->mGuid = ourObj->mGuid = ev->mGuid = 0x12345678u;
    def.intOp = 1;
    for (uint32_t eKind : {2u, 3u, 4u}) {
        for (int rec = 0; rec < 3; ++rec) {
            defTable.record = (rec == 0) ? nullptr : &childSel;
            childSel.master = (rec == 2) ? &masterSel : nullptr;
            for (int32_t cat : {0x42, 0x777}) {
                objDef.field2f = cat;
                origObj->mParam = ourObj->mParam = {3, 0x42u, 5, 0};
                ev->mParam = {eKind, 0x42u, 5, 0};
                bool oMatch = reinterpret_cast<bool(__thiscall *)(void *, const void *)>(origVt[4])(origBuf, ev);
                bool uMatch = ourFace->MatchesEvent(ev);
                if (oMatch != uMatch) {
                    ctx.Fail("MatchesEvent kind 3 mismatch");
                    return;
                }
            }
        }
    }

    // GetTargetSelector (0x54fb00)
    for (int t = 0; t < 24; ++t) {
        const uint32_t kind = t % 8;
        origObj->mParam = ourObj->mParam = {kind, 0x5555u, 1, 0};
        nbrMgr.nbr = (t % 3 == 0) ? nullptr : &nbr;
        nbr.personData = (t % 4 == 0) ? nullptr : &childSel;
        defTable.record = (t % 3 == 0) ? nullptr : &childSel;
        childSel.master = (t % 2 == 0) ? &masterSel : nullptr;

        void *oSel = reinterpret_cast<void *(__thiscall *)(void *)>(origVt[17])(origBuf);
        void *uSel = ourFace->GetTargetSelector();
        if (oSel != uSel) {
            ctx.Fail("GetTargetSelector mismatch");
            return;
        }
    }

    // GetPrimaryIcon (0x54fb90) & GetSecondaryIcon (0x54fc30)
    const int16_t levels[] = {-1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 15, 20, 50, 99};
    for (uint32_t kind = 0; kind <= 7; ++kind) {
        for (int defPresent = 0; defPresent < 2; ++defPresent) {
            wantSim.def = defPresent ? &def : nullptr;
            for (int keyInst = 0; keyInst < 2; ++keyInst) {
                wantSim.keyFirst.instance = keyInst ? 0x1001u : 0u;
                wantSim.keySecond.instance = keyInst ? 0x2002u : 0u;
                for (uint32_t vCase = 0; vCase < 2; ++vCase) {
                    for (int16_t lvl : levels) {
                        origObj->mParam = ourObj->mParam = {kind, vCase ? 0x00010005u : 0u, lvl, 0};
                        cGZPersistResourceKey oK1{}, uK1{}, oK2{}, uK2{};
                        reinterpret_cast<cGZPersistResourceKey *(__thiscall *)(void *, cGZPersistResourceKey *)>(
                            origVt[8])(origBuf, &oK1);
                        uK1 = ourFace->GetPrimaryIcon();
                        reinterpret_cast<cGZPersistResourceKey *(__thiscall *)(void *, cGZPersistResourceKey *)>(
                            origVt[9])(origBuf, &oK2);
                        uK2 = ourFace->GetSecondaryIcon();
                        if (std::memcmp(&oK1, &uK1, sizeof(oK1)) != 0 || std::memcmp(&oK2, &uK2, sizeof(oK2)) != 0) {
                            ctx.Fail("GetPrimaryIcon/GetSecondaryIcon mismatch");
                            return;
                        }
                    }
                }
            }
        }
    }
}

// ============================================================================
// 4. Write (0x550830) and Read (0x550420) across all versions 0..11 & kinds 0..7
// ============================================================================
DIFF_TEST(WantInstance_SerializeRoundTrip, 0x550420)
{
    InitVTables();
    FakeDef def{gDefVt, 333, -77, {}, {}, {}, 1, 1};
    FakeWantSim wantSim{gWantSimVt, &def, "", "", {}, {}};
    FakeGlobals globals{gGlobalsVt, &wantSim, nullptr, nullptr, nullptr};
    SavedPtrGlobal saveGlobals(ctx.image, kTSGlobalsCacheRva, &globals);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    alignas(8) uint8_t origBuf[cTSWantInstance::kSize], ourBuf[cTSWantInstance::kSize];
    std::memset(origBuf, 0x5a, sizeof(origBuf));
    std::memset(ourBuf, 0x5a, sizeof(ourBuf));
    BuildOriginalDefault(ctx.image, origBuf);
    cTSWantInstance *ourObj = BuildOursDefault(ourBuf);
    auto **origVt4 = ReadVTable(origBuf, 4);
    auto *ourFace4 = static_cast<cIGZSerializable *>(ourObj);
    auto *origObj = reinterpret_cast<cTSWantInstance *>(origBuf);

    // (a) Write (0x550830) for all kinds 0..7 and stream error 0/1, then round-trip Read (0x550420).
    for (uint32_t kind = 0; kind <= 7; ++kind) {
        for (uint32_t err = 0; err < 2; ++err) {
            origObj->mSimId = ourObj->mSimId = static_cast<int16_t>(100 + kind);
            origObj->mGuid = ourObj->mGuid = 0x50000000u + kind;
            origObj->mParam = ourObj->mParam = {kind, 0x12345678u + kind, static_cast<int16_t>(kind * 3 - 5), 0};
            origObj->mId = ourObj->mId = 0x4444u + kind;
            origObj->mScore = ourObj->mScore = 250;
            origObj->mInfluence = ourObj->mInfluence = -50;
            origObj->mFlags = ourObj->mFlags = static_cast<uint8_t>(0x1f & (kind * 5));

            FakeOStream oOs{gOStreamVt, {}, err}, uOs{gOStreamVt, {}, err};
            bool oOk = reinterpret_cast<bool(__thiscall *)(void *, void *)>(origVt4[3])(origBuf + 4, &oOs);
            bool uOk = ourFace4->Write(reinterpret_cast<ifaces::cIGZOStream *>(&uOs));
            if (oOk != uOk || oOs.bytes != uOs.bytes) {
                ctx.Fail("Write mismatch");
                return;
            }

            // Round-trip Read back into fresh instances
            alignas(8) uint8_t origIn[cTSWantInstance::kSize], ourIn[cTSWantInstance::kSize];
            std::memset(origIn, 0x5a, sizeof(origIn));
            std::memset(ourIn, 0x5a, sizeof(ourIn));
            BuildOriginalDefault(ctx.image, origIn);
            cTSWantInstance *ourInObj = BuildOursDefault(ourIn);
            FakeIStream oIs{gIStreamVt, oOs.bytes, 0, err}, uIs{gIStreamVt, uOs.bytes, 0, err};
            bool oROk = reinterpret_cast<bool(__thiscall *)(void *, void *)>(ReadVTable(origIn, 4)[4])(origIn + 4, &oIs);
            bool uROk = static_cast<cIGZSerializable *>(ourInObj)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&uIs));
            if (oROk != uROk || oIs.pos != uIs.pos || SnapshotInstance(origIn) != SnapshotInstance(ourIn)) {
                ctx.Fail("Round-trip Read mismatch");
                return;
            }
        }
    }

    // (b) Read (0x550420) across ALL versions 0..11, ALL kinds 0..7, legacy kind-6 IDs 0..9, null & non-null def.
    auto appendU8 = [](std::vector<uint8_t> &v, uint8_t x) { v.push_back(x); };
    auto appendI16 = [](std::vector<uint8_t> &v, int16_t x) {
        uint8_t b[2];
        std::memcpy(b, &x, 2);
        v.insert(v.end(), b, b + 2);
    };
    auto appendU32 = [](std::vector<uint8_t> &v, uint32_t x) {
        uint8_t b[4];
        std::memcpy(b, &x, 4);
        v.insert(v.end(), b, b + 4);
    };

    for (uint32_t ver = 0; ver <= 11; ++ver) {
        for (uint32_t kind = 0; kind <= 7; ++kind) {
            const int legacyMax = (kind == 6 && ver >= 2 && ver < 10) ? 10 : 1;
            for (int legacyId = 0; legacyId < legacyMax; ++legacyId) {
                for (int defPresent = 0; defPresent < 2; ++defPresent) {
                    wantSim.def = defPresent ? &def : nullptr;
                    std::vector<uint8_t> payload;
                    appendU32(payload, ver);
                    appendI16(payload, 42);
                    appendU32(payload, 0xabcdef01u);
                    appendU8(payload, static_cast<uint8_t>(kind));
                    if (kind == 6 && ver >= 2 && ver < 10) {
                        appendI16(payload, static_cast<int16_t>(legacyId));
                        appendI16(payload, 7);
                    } else {
                        // Feed plenty of payload words so every version/kind reads deterministically.
                        appendU32(payload, 0x11223344u);
                        appendU32(payload, 0x55667788u);
                        appendU32(payload, 0x99aabbccu);
                    }
                    appendU32(payload, 0x00001000u);
                    appendU32(payload, 0x00002000u);
                    appendU32(payload, 0x00003000u);
                    appendU32(payload, 0x00004000u);
                    appendU8(payload, 0x15u);

                    alignas(8) uint8_t oBuf[cTSWantInstance::kSize], uBuf[cTSWantInstance::kSize];
                    std::memset(oBuf, 0x5a, sizeof(oBuf));
                    std::memset(uBuf, 0x5a, sizeof(uBuf));
                    BuildOriginalDefault(ctx.image, oBuf);
                    cTSWantInstance *uObj = BuildOursDefault(uBuf);
                    reinterpret_cast<cTSWantInstance *>(oBuf)->mParam.value = 0xaaaa0000u;
                    uObj->mParam.value = 0xaaaa0000u;

                    FakeIStream oIs{gIStreamVt, payload, 0, 0}, uIs{gIStreamVt, payload, 0, 0};
                    bool oOk = reinterpret_cast<bool(__thiscall *)(void *, void *)>(ReadVTable(oBuf, 4)[4])(oBuf + 4, &oIs);
                    bool uOk = static_cast<cIGZSerializable *>(uObj)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&uIs));
                    if (oOk != uOk || oIs.pos != uIs.pos || SnapshotInstance(oBuf) != SnapshotInstance(uBuf)) {
                        ctx.Fail("Read mismatch");
                        return;
                    }
                }
            }
        }
    }

    // (c) Truncated-stream Read across all kinds 0..6 and versions 4/7/10 (ver < 4 reads into an
    //     uninitialized stack local in the original) with non-zero pre-existing state, verifying
    //     exact return value and preserved prior fields on failed stream reads.
    wantSim.def = &def;
    for (uint32_t ver : {4u, 7u, 10u}) {
        for (uint32_t kind = 0; kind <= 6; ++kind) {
            // Stream has header (ver + simId + guid + kind = 11 bytes), then truncates before param value / id.
            for (size_t truncLen : {11u, 13u, 15u}) {
                std::vector<uint8_t> payload;
                appendU32(payload, ver);
                appendI16(payload, 42);
                appendU32(payload, 0xabcdef01u);
                appendU8(payload, static_cast<uint8_t>(kind));
                appendU32(payload, 0x11223344u);
                payload.resize(truncLen);

                alignas(8) uint8_t oBuf[cTSWantInstance::kSize], uBuf[cTSWantInstance::kSize];
                std::memset(oBuf, 0x5a, sizeof(oBuf));
                std::memset(uBuf, 0x5a, sizeof(uBuf));
                BuildOriginalDefault(ctx.image, oBuf);
                cTSWantInstance *uObj = BuildOursDefault(uBuf);
                auto *oObj = reinterpret_cast<cTSWantInstance *>(oBuf);
                oObj->mParam.value = uObj->mParam.value = 0xaaaa1234u;
                oObj->mId = uObj->mId = 0x77778888u;
                oObj->mScore = uObj->mScore = 999;
                oObj->mInfluence = uObj->mInfluence = -888;
                oObj->mFlags = uObj->mFlags = 0x1au;

                FakeIStream oIs{gIStreamVt, payload, 0, 0}, uIs{gIStreamVt, payload, 0, 0};
                bool oOk = reinterpret_cast<bool(__thiscall *)(void *, void *)>(ReadVTable(oBuf, 4)[4])(oBuf + 4, &oIs);
                bool uOk = static_cast<cIGZSerializable *>(uObj)->Read(reinterpret_cast<ifaces::cIGZIStream *>(&uIs));
                if (oOk != uOk || oIs.pos != uIs.pos || SnapshotInstance(oBuf) != SnapshotInstance(uBuf)) {
                    ctx.Fail("Truncated Read mismatch");
                    return;
                }
            }
        }
    }
}

// ============================================================================
// 5. Internal helpers: WantFormatCurrency (0x550150), WantFormatInteger (0x5502e0),
//    WantReplaceAll (0x5508f0), WantGetSkillDisplayName (0x496af0)
// ============================================================================
DIFF_TEST(WantInstance_Helpers, 0x550150)
{
    InitVTables();
    StaticFormatterStrings staticFmt(ctx.image);
    FakeLanguage lang{gLangVt, true, true, false};
    FakeLangService langSvc{gLangSvcVt, &lang};
    SavedPtrGlobal saveLang(ctx.image, kLangServiceCacheRva, &langSvc);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    // (a) WantFormatCurrency (0x550150) and WantFormatInteger (0x5502e0)
    const int32_t vals[] = {-5000, -1, 0, 1, 42, 123456};
    for (int mode = 0; mode < 4; ++mode) {
        // 0: null langSvc, 1: null lang, 2: ok=false (fallback), 3: ok=true
        *ctx.image.At<void *>(kLangServiceCacheRva) = (mode == 0) ? nullptr : static_cast<void *>(&langSvc);
        langSvc.lang = (mode == 1) ? nullptr : &lang;
        lang.currencyOk = (mode == 3);
        lang.intOk = (mode == 3);

        for (int32_t v : vals) {
            cRZString *oCur = ImgFn<cRZString *(__cdecl *)(int32_t)>(ctx.image, 0x550150)(v);
            cRZString *uCur = WantFormatCurrency(v);
            cRZString *oInt = ImgFn<cRZString *(__cdecl *)(int32_t)>(ctx.image, 0x5502e0)(v);
            cRZString *uInt = WantFormatInteger(v);
            if (oCur->mString != uCur->mString || oInt->mString != uInt->mString) {
                ctx.Fail("FormatCurrency/FormatInteger mismatch");
                return;
            }
        }
    }

    // (b) WantReplaceAll (0x5508f0)
    struct ReplCase {
        const char *target;
        const char *needle;
        const char *repl;
    };
    const ReplCase rCases[] = {
        {"hello world", "$Value", "42"},
        {"Buy $Value for $Money", "$Value", "100"},
        {"$Value and $value and $VALUE", "$Value", "7"},
        {"a $X b $X c", "$X", "longer_replacement_string_exceeding_sso"},
        {"remove $X here", "$X", ""},
    };
    for (const auto &rc : rCases) {
        cRZString oT(rc.target), uT(rc.target), needle(rc.needle), repl(rc.repl);
        bool oHit = ImgFn<bool(__cdecl *)(cRZString *, const cRZString *, const cRZString *)>(ctx.image, 0x5508f0)(
            &oT, &needle, &repl);
        bool uHit = WantReplaceAll(&uT, &needle, &repl);
        if (oHit != uHit || oT.mString != uT.mString) {
            ctx.Fail("WantReplaceAll mismatch");
            return;
        }
    }

    // (c) WantGetSkillDisplayName (0x496af0)
    tsfake::ManagerFixture tsStr(ctx);
    tsStr.InstallManagerOnly();
    tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
        if ((ask.instance & 0xffffu) == 7) return false; // test missing table entry too
        text = "Skill_" + std::to_string(ask.instance & 0xffffu);
        return true;
    };
    const int16_t skillIds[] = {-1, 0, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 100};
    for (int16_t sid : skillIds) {
        alignas(8) uint8_t oBuf[sizeof(cRZString)], uBuf[sizeof(cRZString)];
        auto *oStr = ImgFn<cRZString *(__cdecl *)(cRZString *, int32_t)>(ctx.image, 0x496af0)(
            reinterpret_cast<cRZString *>(oBuf), static_cast<uint16_t>(sid));
        auto *uStr = WantGetSkillDisplayName(reinterpret_cast<cRZString *>(uBuf), sid);
        const bool same = (oStr->mString == uStr->mString);
        oStr->Destruct();
        uStr->Destruct();
        if (!same) {
            ctx.Fail("WantGetSkillDisplayName mismatch");
            return;
        }
    }
}

// ---- Fake string pool for DataTableValue (0xb61fb0 / 0xb62340 -> 0xb62cf0 cache 0x10fc59c, guard 0x10fc5a0) ----
struct FakeDataTableStringPool {
    void **vt;
    uint32_t nextHandle;
};
uint32_t __fastcall PoolIntern(FakeDataTableStringPool *p, void *, const char *text)
{
    Log(1906, text ? static_cast<uint32_t>(std::strlen(text)) : 0);
    return ++p->nextHandle;
}
void __fastcall PoolRelease(FakeDataTableStringPool *, void *, uint32_t handle)
{
    Log(1907, handle);
}
void *gDataTablePoolVt[8] = {};
// The common system as DataTableValue reaches the pool: slot 20 (GetStringPool) answers the fake pool.
struct FakeDataTableCommon {
    void **vt;
    FakeDataTableStringPool *pool;
};
void *__fastcall CommonGetStringPool(FakeDataTableCommon *c, void *)
{
    return c->pool;
}
void *gDataTableCommonVt[24] = {};

struct SavedDataTablePool {
    const OriginalImage &img;
    void *savedPtr;
    uint32_t savedGuard;
    void *savedCommon;
    FakeDataTableCommon common;
    SavedDataTablePool(const OriginalImage &image, FakeDataTableStringPool *pool) : img(image), common{gDataTableCommonVt, pool}
    {
        gDataTableCommonVt[20] = reinterpret_cast<void *>(&CommonGetStringPool);
        savedCommon = *img.At<void *>(0x10faf64);
        *img.At<void *>(0x10faf64) = &common;
        gDataTablePoolVt[6] = reinterpret_cast<void *>(&PoolIntern);
        gDataTablePoolVt[7] = reinterpret_cast<void *>(&PoolRelease);
        savedPtr = *img.At<void *>(0x10fc59c);
        savedGuard = *img.At<uint32_t>(0x10fc5a0);
        *img.At<void *>(0x10fc59c) = pool;
        *img.At<uint32_t>(0x10fc5a0) = 0x80000000u;
    }
    ~SavedDataTablePool()
    {
        *img.At<void *>(0x10fc59c) = savedPtr;
        *img.At<uint32_t>(0x10fc5a0) = savedGuard;
        *img.At<void *>(0x10faf64) = savedCommon;
    }
    SavedDataTablePool(const SavedDataTablePool &) = delete;
    SavedDataTablePool &operator=(const SavedDataTablePool &) = delete;
};

// ============================================================================
// 6. FormatDescription (0x54e790) — all kinds 0..7, includeScore false/true,
//    score/influence combinations, and Boundless Influence path.
// ============================================================================
DIFF_TEST(WantInstance_FormatDescription, 0x54e790)
{
    InitVTables();
    StaticFormatterStrings staticFmt(ctx.image);
    FakeDataTableStringPool dtPool{gDataTablePoolVt, 0};
    SavedDataTablePool saveDtPool(ctx.image, &dtPool);
    svcfx::AllocatorScope allocScope;
    tsfake::ManagerFixture tsStr(ctx);
    tsStr.InstallManagerOnly();
    tsfake::gAnswerer = [](const tsfake::Ask &ask, std::string &text) {
        const uint16_t table = static_cast<uint16_t>(ask.instance >> 16);
        const uint16_t entry = static_cast<uint16_t>(ask.instance & 0xffffu);
        if (table == 0xd8 && entry == 0x3c) {
            text = "Bonus %s";
        } else {
            text = "T" + std::to_string(table) + "_E" + std::to_string(entry);
        }
        return true;
    };

    FakeBehaviorConstants bcon{gBConVt, 250, 0};
    FakeBehavior beh{gBehVt, &bcon};
    FakeObjDef objDef{gObjDefVt, 77};
    FakeSelector masterSel{gSelVt, 2, &objDef, &beh, nullptr, "MasterObj", 0x7777u};
    FakeSelector childSel{gSelVt, 1, &objDef, &beh, &masterSel, "ChildObj", 0x8888u};
    FakeSimObject simObj{gSimObjVt, &masterSel};
    FakeSimObject careerObj{gSimObjVt, &childSel};
    FakeDataTables dataTables{gDataTablesVt, false, false};
    FakeNeighbor nbr{gNeighborVt, &childSel, &dataTables, 0};
    FakeNeighborMgr nbrMgr{gNeighborMgrVt, &nbr};
    FakeObjDefTable defTable{gObjDefTableVt, &childSel};
    FakePerson selectedPerson{gPersonVt, &simObj, 9};
    FakeObjTable objTable{gObjTableVt, &selectedPerson, &careerObj};
    FakeDef def{gDefVt,
                500,
                100,
                {},
                {},
                {"", "S1 $Neighbor $Object $ObjectType $ObjectTypePlural $Value $Money $Skill $Level $CareerTrack $JobTitle",
                 "S2 $Neighbor $Value $Money", "S3 fallback", "S4 tip"},
                1,
                10};
    FakeWantSim wantSim{gWantSimVt, &def, "Chair", "Chairs", {}, {}};
    FakeGlobals globals{gGlobalsVt, &wantSim, &nbrMgr, &defTable, &objTable};
    FakeStringSet strSet{gStrSetVt, "BadgeText", 0};
    FakePersistResMgr persistMgr{gPersistResMgrVt, true, &strSet};
    FakeLanguage lang{gLangVt, true, true, false};
    FakeLangService langSvc{gLangSvcVt, &lang};

    SavedPtrGlobal saveGlobals(ctx.image, kTSGlobalsCacheRva, &globals);
    SavedPtrGlobal saveLang(ctx.image, kLangServiceCacheRva, &langSvc);
    SavedPtrGlobal savePersist(ctx.image, kPersistResMgrCacheRva, &persistMgr);
    SavedPtrGlobal saveFramework(ctx.image, kFrameworkRva, nullptr);

    alignas(8) uint8_t origBuf[cTSWantInstance::kSize], ourBuf[cTSWantInstance::kSize];
    std::memset(origBuf, 0x5a, sizeof(origBuf));
    std::memset(ourBuf, 0x5a, sizeof(ourBuf));
    BuildOriginalDefault(ctx.image, origBuf);
    cTSWantInstance *ourObj = BuildOursDefault(ourBuf);
    auto **origVt = ReadVTable(origBuf);
    auto *ourFace = static_cast<cITSWantInstance *>(ourObj);
    auto *origObj = reinterpret_cast<cTSWantInstance *>(origBuf);

    auto runCase = [&](const char *label, bool includeScore, char sep1, char sep2) -> bool {
        cRZString oOut, uOut;
        bcon.releases = 0;
        strSet.releases = 0;
        dtPool.nextHandle = 0;
        gLog.clear();
        reinterpret_cast<void(__thiscall *)(void *, cIGZString *, uint32_t, uint32_t, uint32_t)>(origVt[6])(
            origBuf, &oOut, includeScore ? 1u : 0u, static_cast<uint8_t>(sep1), static_cast<uint8_t>(sep2));
        auto oLog = gLog;
        uint32_t oBconRel = bcon.releases, oStrRel = strSet.releases;

        bcon.releases = 0;
        strSet.releases = 0;
        dtPool.nextHandle = 0;
        gLog.clear();
        ourFace->FormatDescription(&uOut, includeScore, sep1, sep2);
        if (oOut.mString != uOut.mString || oLog != gLog || oBconRel != bcon.releases || oStrRel != strSet.releases) {
            ctx.Fail("FormatDescription mismatch");
            return false;
        }
        return true;
    };

    // Null definition
    wantSim.def = nullptr;
    if (!runCase("null-def", false, '\n', ' ')) return;
    wantSim.def = &def;

    // Kind 0: neither replaced, $Value only, $Money only, both replaced
    origObj->mParam = ourObj->mParam = {0, 0, 5, 0};
    def.strings[1] = "No tokens here";
    if (!runCase("kind0-none", false, '\n', ' ')) return;
    def.strings[1] = "Earn $Value points";
    if (!runCase("kind0-val", false, '\n', ' ')) return;
    def.strings[1] = "Earn $Money simoleons";
    if (!runCase("kind0-money", false, '\n', ' ')) return;
    def.strings[1] = "Earn $Value ($Money)";
    if (!runCase("kind0-both", false, '\n', ' ')) return;

    // Restore full token template
    def.strings[1] =
        "S1 $Neighbor $Object $ObjectType $ObjectTypePlural $Value $Money $Skill $Level $CareerTrack $JobTitle";

    // Kind 1: null nbr, null personData, direct selector gender 0, master selector gender 1
    origObj->mParam = ourObj->mParam = {1, 3, 2, 0};
    nbrMgr.nbr = nullptr;
    if (!runCase("kind1-null-nbr", false, '\n', ' ')) return;
    nbrMgr.nbr = &nbr;
    nbr.personData = nullptr;
    if (!runCase("kind1-null-pd", false, '\n', ' ')) return;
    nbr.personData = &childSel;
    childSel.master = nullptr;
    nbr.genderAttr = 0;
    if (!runCase("kind1-direct-m", false, '\n', ' ')) return;
    childSel.master = &masterSel;
    nbr.genderAttr = 1;
    if (!runCase("kind1-master-f", false, '\n', ' ')) return;

    // Kind 2: null selector, direct selector, master selector
    origObj->mParam = ourObj->mParam = {2, 0x101u, 4, 0};
    defTable.record = nullptr;
    if (!runCase("kind2-null", false, '\n', ' ')) return;
    defTable.record = &childSel;
    childSel.master = nullptr;
    if (!runCase("kind2-direct", false, '\n', ' ')) return;
    childSel.master = &masterSel;
    if (!runCase("kind2-master", false, '\n', ' ')) return;

    // Kind 3: value == 0 vs value != 0
    origObj->mParam = ourObj->mParam = {3, 0, 3, 0};
    if (!runCase("kind3-zero", false, '\n', ' ')) return;
    origObj->mParam = ourObj->mParam = {3, 55, 3, 0};
    if (!runCase("kind3-nonzero", false, '\n', ' ')) return;

    // Kind 4: unknown skill (empty) vs valid skill (9)
    origObj->mParam = ourObj->mParam = {4, 99, 6, 0};
    if (!runCase("kind4-unknown", false, '\n', ' ')) return;
    origObj->mParam = ourObj->mParam = {4, 9, 6, 0};
    if (!runCase("kind4-valid", false, '\n', ' ')) return;

    // Kind 5: null nbr, null pd, null careerObj, valid male & female (entry + 20)
    origObj->mParam = ourObj->mParam = {5, 0x202u, 3, 0};
    nbrMgr.nbr = nullptr;
    if (!runCase("kind5-null-nbr", false, '\n', ' ')) return;
    nbrMgr.nbr = &nbr;
    nbr.personData = nullptr;
    if (!runCase("kind5-null-pd", false, '\n', ' ')) return;
    nbr.personData = &childSel;
    objTable.careerObj = nullptr;
    if (!runCase("kind5-null-career", false, '\n', ' ')) return;
    objTable.careerObj = &careerObj;
    nbr.genderAttr = 0;
    if (!runCase("kind5-male", false, '\n', ' ')) return;
    nbr.genderAttr = 1;
    if (!runCase("kind5-female", false, '\n', ' ')) return;

    // Kind 6: null selector, GetPrivateResource false (null & non-null strSet), true
    origObj->mParam = ourObj->mParam = {6, 0x303u, 2, 0};
    defTable.record = nullptr;
    if (!runCase("kind6-null-sel", false, '\n', ' ')) return;
    defTable.record = &childSel;
    persistMgr.ok = false;
    persistMgr.strSet = nullptr;
    if (!runCase("kind6-fail-null", false, '\n', ' ')) return;
    persistMgr.strSet = &strSet;
    if (!runCase("kind6-fail-nonnull", false, '\n', ' ')) return;
    persistMgr.ok = true;
    if (!runCase("kind6-ok", false, '\n', ' ')) return;

    // Kind 7 (default)
    origObj->mParam = ourObj->mParam = {7, 0, 0, 0};
    if (!runCase("kind7-default", false, '\n', ' ')) return;

    // includeScore == true: all 4 (mScore, mInfluence) zero/nonzero combos, positive/negative,
    // with/without '+' in formatted number, and Boundless Influence paths.
    origObj->mParam = ourObj->mParam = {7, 0, 0, 0};
    const int32_t scores[] = {0, 500, -250};
    const int32_t infls[] = {0, 150, -75};
    for (int32_t sc : scores) {
        for (int32_t inf : infls) {
            origObj->mScore = ourObj->mScore = sc;
            origObj->mInfluence = ourObj->mInfluence = inf;
            lang.intIncludesPlus = false;
            if (!runCase("score-combo", true, '|', '/')) return;
            if (sc > 0 || inf > 0) {
                lang.intIncludesPlus = true;
                if (!runCase("score-combo-plus", true, '|', '/')) return;
            }
        }
    }

    // Boundless Influence branches (mScore = 200, mInfluence = 300)
    origObj->mScore = ourObj->mScore = 200;
    origObj->mInfluence = ourObj->mInfluence = 300;
    lang.intIncludesPlus = false;

    objTable.selected = nullptr;
    if (!runCase("bi-null-selected", true, '\n', ' ')) return;
    objTable.selected = &selectedPerson;
    nbrMgr.nbr = nullptr;
    if (!runCase("bi-null-nbr", true, '\n', ' ')) return;
    nbrMgr.nbr = &nbr;
    nbr.dataTables = nullptr;
    if (!runCase("bi-null-dt", true, '\n', ' ')) return;
    nbr.dataTables = &dataTables;
    dataTables.hasEntry = false;
    dataTables.boolEntry = false;
    if (!runCase("bi-no-entry", true, '\n', ' ')) return;
    dataTables.hasEntry = true;
    dataTables.boolEntry = false;
    if (!runCase("bi-bool-false", true, '\n', ' ')) return;
    dataTables.hasEntry = true;
    dataTables.boolEntry = true;
    if (!runCase("bi-active", true, '\n', ' ')) return;
}

} // namespace wantinst_test
