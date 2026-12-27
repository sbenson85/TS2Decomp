// Differential tests of cTSObjectSelector (src/ts/cTSObjectSelector.cpp) through its real constructor and vtables
// (tests/ts_object_selector_shape.h): the original side's selector comes from the original factory 0x4d9870, ours from
// our Create; every slot of both faces is called through the object's own vtable on a selector whose members the test
// plants, with recording fakes (tests/ts_services_fixture.h) standing in for the definition, files, behaviour, tables,
// catalogue, persist system, resource manager, COM, sim service, message server and globals. Each case compares the
// slot's result, its out parameters, the selector's members (vtable words as codes, strings by contents, the slot loader
// map walked), the fakes' calls and reference counts, and what the destructor does afterwards.
//
// Narrowings (docs/verification.md):
// - slot 24 (GetDisplayName) is void here: the game leaves eax undefined after the copy and no caller reads it;
// - bool parameters are passed as 0 / 1 only, and bool results compared in the low byte;
// - the pad byte +0x75 is planted zero; strings stay within the small-string buffer (texts under 16 bytes: no caller's
//   name is longer than the buffer in any case the game relies on, and our CRT must not free the game's blocks);
// - the slot loader map's bucket vector and node addresses are walked (keys and loaders compared in list order), not
//   compared as words;
// - throws (allocation failure) cannot run in the harness.
#include "ts_object_selector_shape.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <random>

using namespace svcfx;

namespace {

using Sel = cTSObjectSelector;

enum : unsigned {
    fDef,
    fSource,
    fBehavior,
    fPrivate,
    fTree,
    fMaster,
    fMasterDef,
    fFuncTable,
    fCatalog,
    fPersist,
    fAnim,
    fManager,
    fLoader,
    fLoaderRes, // the slot loader's persist resource; also the definition's (Save)
    fCOM,
    fService,
    fServer,
    fGlobals,
    fDefTable,
    fObjects,
    fObject,
    fExtra,
    fString,
    fOther,
};

const char *const kTexts[] = {"", "a", "chair", "Lamp01", "xyzzy-12345"};

template <size_t N> uint32_t Pick(std::mt19937 &rng, const uint32_t (&v)[N]) { return v[rng() % N]; }
const char *Text(std::mt19937 &rng) { return kTexts[rng() % (sizeof(kTexts) / sizeof(kTexts[0]))]; }

uint32_t W(const void *p, uint32_t off) { return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(p) + off); }
void SetW(void *p, uint32_t off, uint32_t v) { *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(p) + off) = v; }

// ---- the plan: every answer the fakes give, drawn before the calls ----

struct Plan {
    int32_t field[256]; // the definition's fields
    int32_t masterField7;
    bool defAnswersPersist;
    uint32_t fileRefResult;
    bool animFound, managerHas;
    uint32_t serviceMask, serviceCalls;
    uint32_t tree[2], treeSize;
    uint32_t classifyA, classifyB;
    bool catalogNameGiven, catalogTextGiven;
    uint32_t group;
};
Plan gPlan;
char gStringText[16];

void DrawPlan(std::mt19937 &rng, unsigned face, unsigned slot)
{
    for (int32_t &f : gPlan.field) f = int32_t(rng());
    static const uint32_t k7[] = {uint32_t(-2), uint32_t(-1), 0, 1, 0xffff, 0x1ffff, 5, 0x8000};
    gPlan.field[7] = int32_t(Pick(rng, k7));
    gPlan.masterField7 = int32_t(Pick(rng, k7));
    static const uint32_t k9[] = {0x10, 2, 0x11, 0, 1, 3, 0xf, 0x12};
    gPlan.field[9] = int32_t(Pick(rng, k9));
    static const uint32_t k45[] = {1, 8, 0, 0x10001, 9, 7, 2};
    gPlan.field[0x45] = int32_t(Pick(rng, k45));
    static const uint32_t k4a[] = {0x100, 8, 0x20, 0x200, 1, 2, 4, 0x10, 0, 3, 0x10100};
    gPlan.field[0x4a] = int32_t(Pick(rng, k4a));
    static const uint32_t k4b[] = {0x92, 0x93, 0x94};
    gPlan.field[0x4b] = int32_t(Pick(rng, k4b));
    gPlan.field[0xcd] = rng() % 2 ? 0 : int32_t(rng());
    gPlan.defAnswersPersist = rng() % 4 != 0;
    static const uint32_t kResults[] = {0, Sel::kNotFound, 1, uint32_t(-0x61), 0x80004005};
    gPlan.fileRefResult = Pick(rng, kResults);
    // The tree checks read the function table without a null check: the game always has one there (a found or created one).
    if (face == 0 && (slot == 40 || slot == 42) && gPlan.fileRefResult != Sel::kNotFound) gPlan.fileRefResult = 0;
    gPlan.animFound = rng() % 3 != 0;
    gPlan.managerHas = rng() % 2 != 0;
    gPlan.serviceMask = rng() % 4;
    gPlan.serviceCalls = 0;
    gPlan.tree[0] = rng() % 3 ? rng() : 0;
    gPlan.tree[1] = rng() % 3 ? rng() : 0;
    gPlan.treeSize = rng();
    static const uint32_t kA[] = {0, 1, 2, 3, 4, 0x10001, 0xffff};
    static const uint32_t kB[] = {uint32_t(-1), 0, 1, 2, 3, 4, 14, 15, 16, 17, 18, 19, 20, 49, 50, 51, 52, 0x10013};
    gPlan.classifyA = Pick(rng, kA);
    gPlan.classifyB = Pick(rng, kB);
    gPlan.catalogNameGiven = rng() % 3 != 0;
    gPlan.catalogTextGiven = rng() % 3 != 0;
    gPlan.group = rng();
}

// ---- the fakes' custom slots ----

void Give(uint32_t outWord, unsigned fake)
{
    *reinterpret_cast<void **>(uintptr_t(outWord)) = &F(fake);
    ++F(fake).refs;
}
void LogKey(uint32_t word)
{
    const auto *key = reinterpret_cast<const uint32_t *>(uintptr_t(word));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
}

// definition slot 0 (iid, out): its persist resource
uint32_t DefQueryInterface(Obj *, uint32_t *a)
{
    if (a[0] != Sel::kPersistResourceId || !gPlan.defAnswersPersist) return 0;
    Give(a[1], fLoaderRes);
    return 1;
}
uint32_t DefGetField(Obj *, uint32_t *a) { return uint32_t(gPlan.field[a[0] & 0xff]); }
uint32_t DefSetField(Obj *, uint32_t *a)
{
    gPlan.field[a[0] & 0xff] = int32_t(a[1]);
    return 0;
}
// function table slot 8 (index): a tree id
uint32_t TreeId(Obj *, uint32_t *a) { return a[0] ? gPlan.tree[1] : gPlan.tree[0]; }
// behaviour slot 30 (tree id): a size
uint32_t TreeSize(Obj *, uint32_t *a) { return gPlan.treeSize ^ a[0]; }
// catalogue slot 3 (file, id, bool): the bool's low byte only (the rest of the word is not written)
uint32_t CatalogInit(Obj *, uint32_t *a)
{
    Ev(a[2] & 0xff);
    return 1;
}
uint32_t CatalogName(Obj *, uint32_t *a)
{
    if (gPlan.catalogNameGiven) Give(a[0], fString);
    return gPlan.catalogNameGiven;
}
uint32_t CatalogText(Obj *, uint32_t *a)
{
    if (gPlan.catalogTextGiven) Give(a[0], fString);
    return gPlan.catalogTextGiven;
}
// catalogue slot 11 (name): logged by its text
uint32_t CatalogSetName(Obj *, uint32_t *a)
{
    const char *text = reinterpret_cast<const cIGZString *>(uintptr_t(a[0]))->ToChar();
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; ++i) Ev(uint8_t(text[i]));
    return 1;
}
// persist slot 4 (type, file, instance, iid, out)
uint32_t PersistFromFileRef(Obj *, uint32_t *a)
{
    if (gPlan.fileRefResult == 0) Give(a[4], fFuncTable);
    return gPlan.fileRefResult;
}
// persist slot 74 (key, iid, out)
uint32_t PersistAnim(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (gPlan.animFound) Give(a[2], fAnim);
    return 1;
}
// resource manager slot 3 (key, iid, out, 0, 0)
uint32_t ManagerGet(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    if (!gPlan.managerHas) return 0;
    Give(a[2], fLoader);
    return 1;
}
// slot loader slot 0 (iid, out)
uint32_t LoaderQueryInterface(Obj *, uint32_t *a)
{
    if (a[0] != 1 && a[0] != Sel::kSlotLoaderId) return 0;
    Give(a[1], fLoader);
    return 1;
}
// the loader's persist resource slot 4 (key)
uint32_t ResourceSetKey(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return 1;
}
// COM slot 3 (class, iid, out)
uint32_t COMGet(Obj *, uint32_t *a)
{
    unsigned fake;
    if (a[0] == Sel::kSlotType) fake = fLoader;
    else if (a[0] == Sel::kFunctionTableType) fake = fFuncTable;
    else if (a[0] == Sel::kCatalogClassId) fake = fCatalog;
    else return 0;
    Give(a[2], fake);
    return 1;
}
// sim service slot 72 (key, iid, out): the n-th call finds the tree table when bit n of the mask is set
uint32_t ServiceGet(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    const unsigned call = gPlan.serviceCalls++;
    if (gPlan.serviceMask >> call & 1) Give(a[2], fTree);
    return 1;
}
// the classified object's slot 10 (attribute, 1)
uint32_t Classify(Obj *, uint32_t *a) { return a[0] == 0xba ? gPlan.classifyA : gPlan.classifyB; }

void SetFakes(std::mt19937 &rng)
{
    F(fDef).Set(0, "dp", 0u, &DefQueryInterface);
    F(fDef).Set(3, "d", 0u, &DefGetField);
    F(fDef).Set(6, "dd", 0u, &DefSetField);
    F(fDef).Set(8, 0, rng() & 1);
    F(fDef).Set(9, 0, rng() & 1);
    F(fDef).Set(15, "p");
    F(fSource).Set(9, 0, rng() & 1);
    F(fSource).Set(11, 0, rng());
    F(fSource).Set(14, "p");
    F(fBehavior).Set(16, 0, &F(fPrivate));
    F(fBehavior).Set(28, 0);
    F(fBehavior).Set(30, "d", 0u, &TreeSize);
    F(fPrivate).Set(11, 0, rng());
    F(fTree).Set(9, 0, rng() % 3);
    F(fTree).Set(17, 0);
    F(fMaster).Set(4, 0, rng() % 3 ? &F(fMasterDef) : nullptr);
    F(fMasterDef).Set(3, "d", uint32_t(gPlan.masterField7));
    F(fFuncTable).Set(6, "p");
    F(fFuncTable).Set(8, "d", 0u, &TreeId);
    F(fCatalog).Set(3, "pdx", 1u, &CatalogInit);
    F(fCatalog).Set(5, "p", rng() & 1);
    F(fCatalog).Set(6, "p", 0u, &CatalogName);
    F(fCatalog).Set(7, "p", rng() & 1);
    F(fCatalog).Set(8, "d", rng());
    F(fCatalog).Set(10, "p", 0u, &CatalogText);
    F(fCatalog).Set(11, "x", 0u, &CatalogSetName); // the name, logged by its text
    F(fPersist).Set(4, "dpddp", 0u, &PersistFromFileRef);
    F(fPersist).Set(16, "pd");
    F(fPersist).Set(72, "ppd");
    F(fPersist).Set(74, "xdp", 0u, &PersistAnim); // the key, logged by its words
    F(fAnim).Set(12, 0);
    F(fManager).Set(3, "xdpdd", 0u, &ManagerGet); // the key, logged by its words
    F(fManager).Set(8, "p");
    F(fLoader).Set(0, "dp", 0u, &LoaderQueryInterface);
    F(fLoader).Set(6, "pd", rng() & 1);
    F(fLoader).Set(9, "d");
    F(fLoader).Set(13, 0, &F(fLoaderRes));
    F(fLoaderRes).Set(4, "x", 0u, &ResourceSetKey); // the key, logged by its words
    F(fCOM).Set(3, "ddp", 0u, &COMGet);
    F(fService).Set(72, "xdp", 0u, &ServiceGet); // the key, logged by its words
    UseAsMessageServer(F(fServer));
    F(fGlobals).Set(24, 0, &F(fDefTable));
    F(fGlobals).Set(25, 0, &F(fObjects));
    F(fDefTable).Set(14, "d", rng() % 3 ? &F(fExtra) : nullptr);
    F(fDefTable).Set(22, "p", rng() % 3 ? &F(fMaster) : nullptr);
    F(fObjects).Set(7, "d", rng() % 3 ? &F(fObject) : nullptr);
    F(fObject).Set(4, 0, rng());
    F(fObject).Set(7, 0, rng());
    std::snprintf(gStringText, sizeof(gStringText), "%s", Text(rng));
    F(fString).Set(5, 0, gStringText);
    F(fString).Set(6, 0, gStringText);
    F(fString).Set(7, 0, rng() % 4 ? uint32_t(std::strlen(gStringText)) : 0u);
    F(fString).Set(10, "dd", 0u, &Classify);
    F(fOther).Set(66, 0, rng() % 2 ? gPlan.group : rng());
}

// ---- the selector's members ----

void Plant(uint8_t *o, std::mt19937 &rng, bool refCase)
{
    SetW(o, 0x08, refCase ? rng() % 4 : 1 + rng() % 3);
    SetW(o, 0x0c, P(&F(fSource)));
    SetW(o, 0x10, rng() % 2 ? P(&F(fPrivate)) : 0);
    SetW(o, 0x14, rng());
    SetW(o, 0x18, P(&F(fBehavior)));
    SetW(o, 0x1c, rng() % 2 ? P(&F(fExtra)) : 0);
    reinterpret_cast<cRZString *>(o + 0x20)->mString.assign(Text(rng));
    reinterpret_cast<cRZString *>(o + 0x40)->mString.assign(Text(rng));
    SetW(o, 0x60, rng() % 5 ? P(&F(fDef)) : 0);
    SetW(o, 0x64, rng() % 3 == 0 ? P(&F(fTree)) : 0);
    SetW(o, 0x68, rng() % 3 == 0 ? P(&F(fMaster)) : 0);
    SetW(o, 0x6c, rng() % 3 == 0 ? P(&F(fFuncTable)) : 0);
    static const uint32_t kLoads[] = {uint32_t(-1), 0, 1, 2};
    SetW(o, 0x70, Pick(rng, kLoads));
    SetW(o, 0x74, (rng() & 1) | (rng() & 0xffff) << 16); // keep loaded (pad byte zero), save index
    static const uint32_t kChecks[] = {uint32_t(-2), 0, 0x1234};
    SetW(o, 0x78, rng() % 2 ? uint32_t(-1) : Pick(rng, kChecks));
    SetW(o, 0x7c, rng() % 2 ? uint32_t(-1) : Pick(rng, kChecks));
    SetW(o, 0x80, rng() % 3 == 0 ? P(&F(fCatalog)) : 0);
    SetW(o, 0x84, rng());
    const uint32_t placement[] = {0, 1, 2, uint32_t(rng())};
    SetW(o, 0x88, Pick(rng, placement));
    SetW(o, 0x8c, rng());
    SetW(o, 0x90, gPlan.group);
    SetW(o, 0x94, rng());
    SetW(o, 0x98, rng());
    SetW(o, 0x9c, rng() % 3 ? rng() : 0);
    SetW(o, 0xa0, rng());
    SetW(o, 0xa4, rng());
}

void CaptureText(Blob &b, const uint8_t *s)
{
    const uint32_t size = W(s, 0x14), cap = W(s, 0x18);
    b.push_back(size);
    b.push_back(cap);
    const char *text = cap < 16 ? reinterpret_cast<const char *>(s + 4) : reinterpret_cast<const char *>(uintptr_t(W(s, 4)));
    for (uint32_t i = 0; i < size && i < 64; ++i) b.push_back(uint8_t(text[i]));
}

void CaptureString(Blob &b, const uint8_t *s)
{
    const uint32_t vt = W(s, 0);
    b.push_back(vt == P(GameAddress<void>(cRZString::kVTable)) || vt == P(cRZString::VTable()) ||
                vt == P(cRZString::OwnVTable()));
    CaptureText(b, s);
    b.push_back(W(s, 0x1c));
}

void CaptureSelector(Blob &b, const uint8_t *o)
{
    b.push_back(selshape::VtCode(W(o, 0)));
    b.push_back(selshape::VtCode(W(o, 4)));
    DumpWords(b, o + 0x08, 0x18, "dppdpp");
    CaptureString(b, o + 0x20);
    CaptureString(b, o + 0x40);
    DumpWords(b, o + 0x60, 0x14, "ppppd");
    b.push_back(o[0x74]);
    b.push_back(W(o, 0x74) >> 16);
    DumpWords(b, o + 0x78, 0x30, "ddpddddddddd");
    // the slot loaders: load factor, size, mask, max index, then the list's keys and loaders
    b.push_back(W(o, 0xa8));
    b.push_back(W(o, 0xb0));
    b.push_back(W(o, 0xc0));
    b.push_back(W(o, 0xc4));
    const uint32_t head = W(o, 0xac);
    unsigned guard = 0;
    for (uint32_t n = W(reinterpret_cast<const void *>(uintptr_t(head)), 0); n != head && guard++ < 64;
         n = W(reinterpret_cast<const void *>(uintptr_t(n)), 0)) {
        b.push_back(W(reinterpret_cast<const void *>(uintptr_t(n)), 8));
        b.push_back(Norm(W(reinterpret_cast<const void *>(uintptr_t(n)), 0xc)));
    }
}

// ---- the cases ----

// Argument letters: r u a random words; b 0 / 1; P {0, 1, 2, random}; k a catalogue flag index (0..0x18, half on the range boundaries); w a slot id
// (0..3); i an interface id; o O the out word (preset 0x5e5e5e5e; o a pointer, O data); s an input string; S the out string;
// t a text; f the case's fake or null; F the case's fake; c the string fake or null; g a group word; K a key; h a 16-byte
// buffer (a returned key); D the deleting destructor's flags (1: free).
// Results: v void, b bool (low byte), h 16 bits, d data, p a pointer.
struct Case {
    uint8_t face, slot;
    const char *args;
    char result;
    uint8_t calls = 1;
    uint8_t fake = 0;
};

const Case kCases[] = {
    {0, 0, "io", 'b'},       {0, 1, "", 'd'},         {0, 2, "", 'd'},         {0, 3, "", 'v'},
    {0, 4, "", 'p'},         {0, 5, "f", 'v', 1, fDef}, {0, 6, "u", 'v'},      {0, 7, "S", 'b'},
    {0, 8, "", 'p'},         {0, 9, "t", 'v'},        {0, 10, "s", 'v'},       {0, 11, "F", 'b', 1, fOther},
    {0, 12, "", 'v'},        {0, 13, "", 'b'},        {0, 14, "", 'd'},        {0, 15, "c", 'd'},
    {0, 16, "oa", 'v'},      {0, 17, "wio", 'b', 2},  {0, 18, "", 'p'},        {0, 19, "f", 'v', 1, fBehavior},
    {0, 20, "f", 'v', 1, fExtra}, {0, 21, "", 'p'},   {0, 22, "", 'p', 2},     {0, 23, "f", 'v', 1, fFuncTable},
    {0, 24, "S", 'v'},       {0, 25, "s", 'v'},       {0, 26, "", 'v'},        {0, 27, "", 'p'},
    {0, 28, "", 'd'},        {0, 29, "b", 'p', 2},    {0, 30, "", 'b'},        {0, 31, "f", 'v', 1, fTree},
    {0, 32, "", 'p'},        {0, 33, "O", 'd'},       {0, 34, "", 'd'},        {0, 35, "", 'h'},
    {0, 36, "", 'b'},        {0, 37, "", 'b'},        {0, 38, "", 'b'},        {0, 39, "", 'b'},
    {0, 40, "", 'd', 2},     {0, 41, "r", 'v'},       {0, 42, "", 'd', 2},     {0, 43, "r", 'v'},
    {0, 44, "", 'b'},        {0, 45, "", 'h'},        {0, 46, "", 'd'},        {0, 47, "", 'd'},
    {0, 48, "o", 'b'},       {0, 49, "S", 'b'},       {0, 50, "r", 'd'},       {0, 51, "S", 'b'},
    {0, 52, "o", 'b'},       {0, 53, "S", 'b'},       {0, 54, "", 'p', 2},     {0, 55, "f", 'v', 1, fCatalog},
    {0, 56, "k", 'd', 4},      {0, 57, "", 'h'},        {0, 58, "u", 'v'},       {0, 59, "b", 'v'},
    {0, 60, "", 'v'},        {0, 61, "", 'd'},        {0, 62, "b", 'v'},       {0, 63, "", 'b'},
    {0, 64, "P", 'v'},       {0, 65, "", 'b'},        {0, 66, "", 'd'},        {0, 67, "", 'p'},
    {0, 68, "gf", 'v', 1, fSource}, {0, 69, "", 'd'}, {0, 70, "", 'p'},        {0, 71, "gf", 'v', 1, fPrivate},
    {0, 72, "r", 'v'},       {0, 73, "", 'd'},        {0, 74, "", 'v'},        {0, 75, "", 'p'},
    {0, 76, "", 'd'},        {0, 77, "r", 'v'},       {0, 78, "D", 'v'},       {0, 79, "r", 'b'},
    {0, 80, "r", 'b'},
    {1, 0, "io", 'b'},       {1, 1, "", 'd'},         {1, 2, "", 'd'},         {1, 3, "h", 'p'},
    {1, 4, "K", 'b'},        {1, 5, "", 'd'},         {1, 6, "", 'd'},         {1, 7, "", 'd'},
    {1, 8, "r", 'b'},        {1, 9, "r", 'b'},        {1, 10, "r", 'b'},       {1, 11, "", 'd'},
};

// The class's own bodies in face 0 (slot, RVA): the test checks that the game's vtable holds each at its slot, so the
// cases above run these bodies on the original side. The destructor 0x4d9390 runs inside slot 78 (0x4d9670), which
// every case not deleting its selector reaches through selshape::Destroy.
struct OwnBody {
    uint8_t slot;
    uint32_t rva;
};
const OwnBody kOwnBodies[] = {
    {0, 0x4da7e0},  {2, 0x4da810},  {3, 0x4da840},  {5, 0x4da950},  {6, 0x4da940},  {9, 0x4daa70},
    {11, 0x4daae0}, {12, 0x4dab80}, {13, 0x4dabc0}, {14, 0x4da1f0}, {15, 0x4d98e0}, {16, 0x4da770},
    {17, 0x4da290}, {22, 0x4d9f30}, {23, 0x4da980}, {24, 0x4da210}, {25, 0x4daa60}, {26, 0x4dab60},
    {27, 0x4da1a0}, {28, 0x4da080}, {29, 0x4da4d0}, {31, 0x4daab0}, {32, 0x4da240}, {33, 0x4d96a0},
    {34, 0x4da1c0}, {35, 0x4d9ec0}, {36, 0x4da0a0}, {37, 0x4da100}, {38, 0x4da130}, {39, 0x4da730},
    {40, 0x4da0c0}, {42, 0x4da150}, {44, 0x4da1e0}, {46, 0x4d97e0}, {47, 0x4da6b0}, {48, 0x4d9ac0},
    {49, 0x4d9aa0}, {50, 0x4d9e90}, {51, 0x4d9e70}, {52, 0x4d9a80}, {53, 0x4d9a00}, {54, 0x4d9cb0},
    {56, 0x4d9ae0}, {57, 0x4da280}, {58, 0x4daaa0}, {59, 0x4daa30}, {60, 0x4da700}, {61, 0x4d9830},
    {62, 0x4da9b0}, {63, 0x4da710}, {65, 0x4d9860}, {68, 0x4da9e0}, {71, 0x4da900}, {74, 0x4dab10},
    {78, 0x4d9670},
};

// The test's own buffers (module statics: logged as module offsets, the same on both sides).
uint32_t gOut, gScratch, gGroup, gKey[4], gH[4];
char gText[16];
alignas(8) uint8_t gInString[sizeof(cRZString)], gOutString[sizeof(cRZString)];
cRZString *InString() { return reinterpret_cast<cRZString *>(gInString); }
cRZString *OutString() { return reinterpret_cast<cRZString *>(gOutString); }

uint32_t Arg(char kind, std::mt19937 &rng, unsigned fake)
{
    switch (kind) {
    case 'r':
    case 'u':
    case 'a': return rng();
    case 'b': return rng() & 1;
    case 'P': {
        const uint32_t v[] = {0, 1, 2, uint32_t(rng())};
        return Pick(rng, v);
    }
    case 'k': { // half the draws on the range boundaries (fields / 0x59 bits / 0x11 bits / bit 7 / none)
        const uint32_t v[] = {8, 9, 15, 16, 0x15, 0x16, 0x17};
        return rng() % 2 ? Pick(rng, v) : rng() % 0x19;
    }
    case 'w': return rng() % 4;
    case 'i': {
        const uint32_t v[] = {1, Sel::kInterfaceId, Sel::kSlotLoaderId, uint32_t(rng())};
        return Pick(rng, v);
    }
    case 'o':
    case 'O': return P(&gOut);
    case 's': return P(InString());
    case 'S': return P(OutString());
    case 't': return P(gText);
    case 'f': return rng() % 3 ? P(&F(fake)) : 0;
    case 'F': return P(&F(fake));
    case 'c': return rng() % 4 ? P(&F(fString)) : 0;
    case 'g': return P(&gGroup);
    case 'K': return P(gKey);
    case 'h': return P(gH);
    case 'D': return 1;
    default: std::abort(); // a test bug
    }
}

uint32_t Result(char kind, uint32_t r)
{
    switch (kind) {
    case 'v': return 0;
    case 'b': return r & 0xff;
    case 'h': return r & 0xffff;
    case 'd': return r;
    case 'p': return Norm(r);
    default: std::abort();
    }
}

Blob RunSide(difftest::Context &ctx, const Case &c, uint32_t seed, int side)
{
    ResetAll();
    std::mt19937 rng(seed * 7919u + 13);
    Globals g;
    g.Set(kAppCell, &F(fGlobals));
    g.Set(kPersistCell, &F(fPersist));
    g.Set(0x10cc2d8, &F(fManager));
    g.Set(0x10cc290, &F(fService));
    g.Set(kMessageServerCell, &F(fServer));
    gFrameworkIndex = fCOM;
    DeclareMessage(Sel::kTreeTableLoadedMessage, "----");
    DrawPlan(rng, c.face, c.slot);
    SetFakes(rng);

    gOut = gScratch = 0x5e5e5e5e;
    std::memset(gH, 0x5e, sizeof(gH));
    gGroup = rng();
    for (uint32_t &k : gKey) k = rng();
    std::snprintf(gText, sizeof(gText), "%s", Text(rng));
    InString()->Construct(Text(rng));
    OutString()->Construct(Text(rng));

    auto *obj = static_cast<uint8_t *>(selshape::MakeSide(ctx, side));
    AddRange(obj, Sel::kSize, 0x7e000000);
    const bool refCase = c.slot <= 2 || (c.face == 1 && c.slot == 11);
    Plant(obj, rng, refCase);
    const uint32_t plantedRefs = W(obj, 8);
    if (rng() % 4 == 0) { // a slot loader already in the map
        const uint32_t a[3] = {uint32_t(rng() % 4), 1, P(&gScratch)};
        selshape::CallSlotWords(obj, 0, 17, 3, a);
    }

    Blob b;
    for (unsigned k = 0; k < c.calls; ++k) {
        uint32_t a[3] = {};
        unsigned n = 0;
        gOut = 0x5e5e5e5e;
        for (const char *p = c.args; *p; ++p) a[n++] = Arg(*p, rng, c.fake);
        const uint32_t r = selshape::CallSlotWords(obj, c.face, c.slot, n, a);
        b.push_back(Result(c.result, r));
        for (const char *p = c.args; *p; ++p) {
            if (*p == 'o') b.push_back(NormOut(gOut));
            else if (*p == 'O') b.push_back(gOut);
            else if (*p == 'S') CaptureText(b, gOutString);
            else if (*p == 'h')
                for (uint32_t w : gH) b.push_back(w);
        }
    }
    const bool deleted = (c.slot == 2 && plantedRefs <= 1) || (c.face == 0 && c.slot == 78);
    if (!deleted) {
        CaptureSelector(b, obj);
        selshape::Destroy(obj);
    }
    InString()->Destruct();
    OutString()->Destruct();
    b.push_back(0xe0e0e0e0);
    b.insert(b.end(), gEv.begin(), gEv.end());
    CaptureFakes(b);
    CaptureAllocated(b);
    return b;
}

} // namespace

// Every own slot of both faces (and the folded ones written as the class's methods), through each side's own vtables.
DIFF_TEST(ObjectSelector_Slots, 0x4d9870)
{
    AllocatorScope allocator;
    selshape::Ours();
    {
        cTSObjectSelector *s = cTSObjectSelector::Create();
        if (!selshape::FacesWhereExpected(s)) ctx.Fail("the faces are not at +0 / +4");
        delete s;
    }
    for (const OwnBody &o : kOwnBodies) {
        if (selshape::SlotOf(0, o.rva) != o.slot) {
            char what[64];
            std::snprintf(what, sizeof(what), "0x%x is not at slot %u of the game's vtable", unsigned(o.rva),
                          unsigned(o.slot));
            ctx.Fail(what);
        }
    }
    for (const Case &c : kCases) {
        char what[48];
        std::snprintf(what, sizeof(what), "face %u slot %u", unsigned(c.face), unsigned(c.slot));
        for (uint32_t seed = 0; seed < 60; ++seed) {
            const uint32_t caseSeed = seed + 1000u * (c.face * 100u + c.slot);
            const Blob orig = RunSide(ctx, c, caseSeed, 0);
            const Blob ours = RunSide(ctx, c, caseSeed, 1);
            Same(ctx, orig, ours, what, caseSeed);
        }
    }
}

// The constructor's members as built (nothing planted), then destroyed: the destructor's Unload finds nothing to unload.
DIFF_TEST(ObjectSelector_Construct, 0x4d91e0)
{
    AllocatorScope allocator;
    selshape::Ours();
    Blob side[2];
    for (int s = 0; s < 2; ++s) {
        ResetAll();
        Globals g;
        g.Set(kAppCell, &F(fGlobals));
        g.Set(0x10cc290, &F(fService));
        auto *obj = static_cast<uint8_t *>(selshape::MakeSide(ctx, s));
        AddRange(obj, Sel::kSize, 0x7e000000);
        CaptureSelector(side[s], obj);
        selshape::Destroy(obj);
        side[s].insert(side[s].end(), gEv.begin(), gEv.end());
        CaptureFakes(side[s]);
        CaptureAllocated(side[s]);
    }
    Same(ctx, side[0], side[1], "construct", 0);
}

// Slot 65's RVA hook (the build-mode tools call it directly): the adapter on a selector built by the original factory,
// against the original body, with slot 65 of the object's vtables trapped (the adapter must not dispatch).
DIFF_TEST(ObjectSelector_IsPlacementFlagSetAdapter, 0x4d9860)
{
    AllocatorScope allocator;
    std::mt19937 rng(0x4d9860);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        void *obj = selshape::MakeSide(ctx, 0);
        const uint32_t placement[] = {0, 1, 2, uint32_t(rng())};
        SetW(obj, 0x88, placement[seed % 4]);
        const uint8_t orig = uint8_t(ctx.Original<uint32_t(__thiscall *)(void *)>(0x4d9860)(obj));
        selshape::InstallTrap(obj, 0x4d9860, 0);
        selshape::gTrapHits = 0;
        const uint8_t ours = cTSObjectSelectorAdapters::IsPlacementFlagSet(static_cast<cTSObjectSelector *>(obj), nullptr);
        ++ctx.cases;
        if (orig != ours || selshape::gTrapHits)
            ctx.Fail("seed %u: placement %08x orig %u ours %u traps %d", seed, W(obj, 0x88), orig, ours, selshape::gTrapHits);
        selshape::RestoreGameVTables(obj);
        selshape::Destroy(obj);
    }
}
