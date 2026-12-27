// Differential tests for RegisterPropCommands (0xb3bc40), nGZCommandParser::cExpressionFunction::~cExpressionFunction
// (0xaf79a0), and all 14 property-set command/function classes (src/gz/PropCommands.{h,cpp}, lane 261214k):
//   Commands (0x14 bytes each, deleting dtor 0xb3b490, SetContext 0x369510):
//     cBoolPropCommand (0xb3b560, 0xb3bb40, 0xb3b4d0)
//     cUintPropCommand (0xb3ba70, 0xb3bbc0, 0xb3b550)
//     cIntPropCommand  (inherits 0xb3ba70/0xb3b550, 0xb3bb60)
//     cSintPropCommand (0xb3b870, 0xb3bba0, 0xb3b530)
//     cFloatPropCommand (0xb3b600, 0xb3bb50, 0xb3b4f0)
//     cStringPropCommand (0xb3b930, 0xb3bbb0, 0xb3b540)
//     cListPropsCommand (0xb3b750, 0xb3bb80, 0xb3b510)
//     cListPropNamesCommand (0xb3b6b0, 0xb3bb70, 0xb3b500)
//   Functions (0x14 bytes each, GetHelp 0xb3b4e0 / 0xb3b520; SetContext 0x24c840 and deleting dtor 0xb3b4b0 are
//   cross-family folded with unreplaced classes, so those 2 + the 5 folded GetName RVAs remain mapped in status while
//   still exercised through our vtables here):
//     cBoolPropFunction (0xb3acf0, 0xb3bb40, 0xb3b4e0)
//     cIntPropFunction  (0xb3b030, 0xb3bb60, 0xb3b4e0)
//     cUintPropFunction (0xb3b030, 0xb3bbc0, 0xb3b4e0)
//     cSintPropFunction (0xb3b2f0, 0xb3bba0, 0xb3b4e0)
//     cFloatPropFunction (0xb3ae90, 0xb3bb50, 0xb3b4e0)
//     cPropExistsFunction (0xb3b1e0, 0xb3bb90, 0xb3b520)
//
// Both sides run against identical fake parsers, fake arguments, fake property sets, and a counting allocator service
// (must end each run with 0 blocks live). Vtables are normalized via tests/vt_pairs.h; all virtual calls go through
// each side's real vtable.
#define NOMINMAX
#include "code_patch.h"
#include "command_parser.h"
#include "difftest.h"
#include "slot_call.h"
#include "vt_pairs.h"

#include "gz/CommandParser.h"
#include "gz/ExpressionEvaluator.h"
#include "gz/ExpressionFunctionBase.h"
#include "gz/ParserFunctions.h"
#include "gz/PropCommands.h"
#include "gz/cGZAny.h"
#include "gz/cIGZAny.h"
#include "gz/cIGZString.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace cp = nGZCommandParser;
using namespace cptest;

namespace {

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Allocators {
    shape::CodePatch gameNew{0x824632u, shape::CodeOf(&GameNew)};
    shape::CodePatch gameDelete{0x824624u, shape::CodeOf(&GameDelete)};
};

int gServiceLive = 0;
uint32_t __fastcall ServiceNop(void *, void *) { return 0; }
void *__fastcall ServiceAlloc(void *, void *, uint32_t n)
{
    ++gServiceLive;
    return std::malloc(n ? n : 1);
}
void __fastcall ServiceFree(void *, void *, void *p)
{
    if (p) --gServiceLive;
    std::free(p);
}
void *gServiceVTable[5] = {reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceNop),
                           reinterpret_cast<void *>(&ServiceNop), reinterpret_cast<void *>(&ServiceAlloc),
                           reinterpret_cast<void *>(&ServiceFree)};
void *gServiceObject = gServiceVTable;

struct ServiceFake {
    void **cache;
    int32_t *guard;
    void *savedCache;
    int32_t savedGuard;
    explicit ServiceFake(difftest::Context &ctx)
        : cache(ctx.image.At<void *>(0x10c95d4)), guard(ctx.image.At<int32_t>(0x10c95d8)), savedCache(*cache),
          savedGuard(*guard)
    {
        *cache = &gServiceObject;
        *guard = INT32_MIN;
    }
    ~ServiceFake()
    {
        *cache = savedCache;
        *guard = savedGuard;
    }
};

void PushU32(std::vector<uint32_t> &b, uint32_t w) { b.push_back(w); }

void PushStr(std::vector<uint32_t> &b, const char *s)
{
    if (!s) {
        b.push_back(0xdead0000u);
        return;
    }
    const size_t n = std::strlen(s);
    b.push_back(0x7e470000u | uint32_t(n));
    for (size_t i = 0; i < n; ++i) b.push_back(static_cast<uint8_t>(s[i]));
}

// A help text's syntax prefix (a leading '*', then up to the last '>' or ']') and whether it has any words at all: the
// sentence after the syntax is ours (DEVIATION(prose)).
void PushHelp(std::vector<uint32_t> &b, const char *s)
{
    if (!s) return PushStr(b, nullptr);
    const std::string text(s);
    const size_t end = text.find_last_of(">]");
    const std::string syntax = end == std::string::npos ? text.substr(0, text.compare(0, 1, "*") == 0 ? 1 : 0) : text.substr(0, end + 1);
    PushStr(b, syntax.c_str());
    b.push_back(text.size() > syntax.size() ? 1u : 0u);
}

void PushSvcKey(std::vector<uint32_t> &b, const GZServiceString *key)
{
    const char *text = key->c_str();
    const uint32_t size = static_cast<uint32_t>(key->size());
    b.push_back(0x4b455900u | size);
    for (uint32_t i = 0; i < size; ++i) b.push_back(static_cast<uint8_t>(text[i]));
}

uint32_t NormVt(difftest::Context &, uint32_t v) { return vtpair::ToGame(v); }

// ---- Test 1: cExpressionFunction::~cExpressionFunction (0xaf79a0) -----------------------------------------------------

// ---- Test 2: RegisterPropCommands (0xb3bc40) & all 14 classes' slot dispatch ------------------------------------------

struct RegRecord {
    int kind; // 4 = command, 7 = function (face ptr)
    void *obj;
};

std::vector<RegRecord> *gRegRecords = nullptr;

void __fastcall FakeParserRegCmd(void *, void *, void *cmd)
{
    difftest::NotCounted nc;
    gRegRecords->push_back({4, cmd});
}

void __fastcall FakeParserRegFn(void *, void *, void *fn)
{
    difftest::NotCounted nc;
    gRegRecords->push_back({7, fn});
}

void *gRegParserVTable[52];

void ExerciseCommand(difftest::Context &ctx, std::vector<uint32_t> &b, void *obj, void *fakeParser, void *fakeState,
                     void *expectedPropSet, shape::DeleteRecorder &deletes)
{
    using slotcall::Slot;
    auto word = [&](uint32_t off) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(obj) + off); };
    const uint32_t self = reinterpret_cast<uint32_t>(obj);
    slotcall::gStackSkew = 0;

    // Initial state after construction: vtable, mParser==0, mRefCount==0, mPropertySet==expectedPropSet.
    // Note: original leaves +0xc (mState) uninitialised before SetContext; check it only after SetContext.
    PushU32(b, NormVt(ctx, word(0)));
    PushU32(b, word(4));
    PushU32(b, word(8));
    PushU32(b, word(0x10) == reinterpret_cast<uint32_t>(expectedPropSet) ? 0x900d0010u : word(0x10));

    // Slot 5 GetName, 6 GetHelp(0 / 1) (PushHelp), 7 ChecksSwitches, 8 GetLevelOffset.
    PushStr(b, reinterpret_cast<const char *>(Slot(obj, 5)));
    PushHelp(b, reinterpret_cast<const char *>(Slot(obj, 6, 0u)));
    PushHelp(b, reinterpret_cast<const char *>(Slot(obj, 6, 1u)));
    PushU32(b, Slot(obj, 7) & 0xffu);
    PushU32(b, Slot(obj, 8));

    // Slot 3 SetContext (0x369510): stores parser at +4 and state as given at +0xc.
    Slot(obj, 3, fakeParser, fakeState);
    PushU32(b, word(4) == reinterpret_cast<uint32_t>(fakeParser) ? 0x9a500004u : word(4));
    PushU32(b, word(0xc) == reinterpret_cast<uint32_t>(fakeState) ? 0x57a7000cu : word(0xc));

    // Slot 0 QueryInterface (unknown, cICommand, bogus, null out).
    for (uint32_t iid : {1u, cp::cICommand::kIid, 0x12345678u}) {
        uint32_t out = 0x5e5e5e5eu;
        PushU32(b, Slot(obj, 0, iid, &out) & 0xffu);
        PushU32(b, out == self ? 0x0b1e0000u : out);
        PushU32(b, word(8));
    }
    PushU32(b, Slot(obj, 0, cp::cICommand::kIid, nullptr) & 0xffu);

    // Slot 1 AddRef, 2 Release until 0 (triggers deleting destructor 0xb3b490).
    PushU32(b, Slot(obj, 1));
    deletes.Begin();
    uint32_t rc = 1;
    for (int i = 0; i < 16 && rc != 0; ++i) {
        rc = Slot(obj, 2);
        PushU32(b, rc);
    }
    deletes.End();
    PushU32(b, uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const auto &d = deletes.At(i);
        PushU32(b, d.block == obj ? (0x5e1f0000u | (d.size == 0 || d.size == 0x14 ? 1u : d.size)) : 0u);
    }
    deletes.Release();
    PushU32(b, uint32_t(slotcall::gStackSkew));
}

void ExerciseFunction(difftest::Context &ctx, std::vector<uint32_t> &b, void *face, void *fakeParser, void *fakeState,
                      void *expectedPropSet, shape::DeleteRecorder &deletes)
{
    using slotcall::Slot;
    void *const obj = static_cast<uint8_t *>(face) - 4;
    auto word = [&](uint32_t off) { return *reinterpret_cast<uint32_t *>(static_cast<uint8_t *>(obj) + off); };
    const uint32_t self = reinterpret_cast<uint32_t>(obj);
    slotcall::gStackSkew = 0;

    // Both vtables, mRefCount==0, mPropertySet==expectedPropSet.
    PushU32(b, NormVt(ctx, word(0)));
    PushU32(b, NormVt(ctx, word(4)));
    PushU32(b, word(8));
    PushU32(b, word(0x10) == reinterpret_cast<uint32_t>(expectedPropSet) ? 0x900d0010u : word(0x10));

    // Face slot 4 GetFunction, 5 GetName, 6 GetHelp(0 / 1).
    PushU32(b, Slot(face, 4) == self ? 0x0b1e0000u : 0u);
    PushStr(b, reinterpret_cast<const char *>(Slot(face, 5)));
    PushHelp(b, reinterpret_cast<const char *>(Slot(face, 6, 0u)));
    PushHelp(b, reinterpret_cast<const char *>(Slot(face, 6, 1u)));

    // Face slot 3 SetContext (0x24c840): stores state as given at +0xc.
    Slot(face, 3, fakeParser, fakeState);
    PushU32(b, word(0xc) == reinterpret_cast<uint32_t>(fakeState) ? 0x57a7000cu : word(0xc));

    // Face slot 0 QueryInterface.
    for (uint32_t iid : {1u, gzexpr::cIExpressionFunction::kIid, 0x12345678u}) {
        uint32_t out = 0x5e5e5e5eu;
        PushU32(b, Slot(face, 0, iid, &out) & 0xffu);
        PushU32(b, out == reinterpret_cast<uint32_t>(face) ? 0x0b1e0004u : out);
        PushU32(b, word(8));
    }

    // Face slot 1 AddRef, 2 Release until 0 (triggers deleting destructor 0xb3b4b0 -> ~cExpressionFunction 0xaf79a0).
    PushU32(b, Slot(face, 1));
    deletes.Begin();
    uint32_t rc = 1;
    for (int i = 0; i < 16 && rc != 0; ++i) {
        rc = Slot(face, 2);
        PushU32(b, rc);
    }
    deletes.End();
    PushU32(b, uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const auto &d = deletes.At(i);
        PushU32(b, d.block == obj ? (0x5e1f0000u | (d.size == 0 || d.size == 0x14 ? 1u : d.size)) : 0u);
    }
    deletes.Release();
    PushU32(b, uint32_t(slotcall::gStackSkew));
}

// ---- Test 3: Command Execute fakes ------------------------------------------------------------------------------------

struct CmdEnv {
    std::vector<uint32_t> trace;
    difftest::Context *ctx = nullptr;

    // Positional args config
    const char *args[2] = {"propKey", "propVal"};
    uint32_t posCount = 2;
    bool throwPositional = false;

    // Eval results
    uint32_t evalBoolRet = 0;
    float evalFloatRet = 0.0f;
    int32_t evalIntRet = 0;
    uint32_t evalUintRet = 0;
    bool throwEval = false;

    // Enumeration entries for listProps / listPropNames
    struct Entry {
        std::string key;
        uint32_t typeId;
    };
    std::vector<Entry> entries;
    size_t enumIdx = 0;
};

CmdEnv *gCmdEnv = nullptr;

struct FakeAnyItem {
    void **vt;
    uint32_t typeId;
};

uint32_t __fastcall FakeAnyGetType(FakeAnyItem *self, void *)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0xA004u);
    PushU32(gCmdEnv->trace, self->typeId);
    return self->typeId;
}

void *gFakeAnyVTable[6] = {nullptr, nullptr, nullptr, nullptr, reinterpret_cast<void *>(&FakeAnyGetType), nullptr};
FakeAnyItem gFakeAnyObj{gFakeAnyVTable, 0};

bool __fastcall FakeArgsTakeSwitch(void *, void *, const char *name)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x1001u);
    PushStr(gCmdEnv->trace, name);
    return false;
}

const char *const *__fastcall FakeArgsPositional(void *, void *, uint32_t *outCount, uint32_t least, uint32_t most)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x100Au);
    PushU32(gCmdEnv->trace, least);
    PushU32(gCmdEnv->trace, most);
    if (gCmdEnv->throwPositional) throw cp::cError("bad args");
    if (outCount) *outCount = gCmdEnv->posCount;
    return gCmdEnv->posCount > 0 ? gCmdEnv->args : nullptr;
}

const char *const *__fastcall FakeArgsPositionalExactly(void *, void *, uint32_t count)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x100Bu);
    PushU32(gCmdEnv->trace, count);
    if (gCmdEnv->throwPositional) throw cp::cError("bad exact args");
    return gCmdEnv->args;
}

void *gFakeArgsVTable[17];

uint32_t __fastcall FakeParserEvalBool(void *, void *, const char *text)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x201Eu);
    PushStr(gCmdEnv->trace, text);
    if (gCmdEnv->throwEval) throw cp::cError("eval bool err");
    return gCmdEnv->evalBoolRet;
}

float __fastcall FakeParserEvalFloat(void *, void *, const char *text)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x201Fu);
    PushStr(gCmdEnv->trace, text);
    if (gCmdEnv->throwEval) throw cp::cError("eval float err");
    return gCmdEnv->evalFloatRet;
}

int32_t __fastcall FakeParserEvalInt(void *, void *, const char *text)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x2020u);
    PushStr(gCmdEnv->trace, text);
    return gCmdEnv->evalIntRet;
}

uint32_t __fastcall FakeParserEvalUint(void *, void *, const char *text)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x2021u);
    PushStr(gCmdEnv->trace, text);
    return gCmdEnv->evalUintRet;
}

void *gFakeEvalParserVTable[52];

bool __fastcall FakeSetSetProperty(void *, void *, const GZServiceString *key, cIGZAny *any)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x3003u);
    PushSvcKey(gCmdEnv->trace, key);
    const uint32_t vt = NormVt(*gCmdEnv->ctx, *reinterpret_cast<const uint32_t *>(any));
    PushU32(gCmdEnv->trace, vt);
    const uint32_t typeId = any->GetType();
    PushU32(gCmdEnv->trace, typeId);
    if (typeId == gzany::kTypeBoolean) {
        PushU32(gCmdEnv->trace, static_cast<const gz::AnyBoolean *>(any)->mValue);
    } else if (typeId == gzany::kTypeUint32) {
        PushU32(gCmdEnv->trace, static_cast<const gz::AnyUint32 *>(any)->mValue);
    } else if (typeId == gzany::kTypeSint32) {
        PushU32(gCmdEnv->trace, static_cast<uint32_t>(static_cast<const gz::AnySint32 *>(any)->mValue));
    } else if (typeId == gzany::kTypeFloat32) {
        uint32_t bits = 0;
        const float f = static_cast<const gz::AnyFloat32 *>(any)->mValue;
        std::memcpy(&bits, &f, 4);
        PushU32(gCmdEnv->trace, bits);
    } else if (typeId == gzany::kTypeString) {
        auto *str = static_cast<const gz::AnyString *>(any)->mString;
        PushU32(gCmdEnv->trace, str ? 1u : 0u);
        if (str) PushStr(gCmdEnv->trace, str->ToChar());
    }
    return true;
}

bool __fastcall FakeSetGetFirst(void *, void *, GZServiceString *key, void **outVal)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x3006u);
    gCmdEnv->enumIdx = 0;
    if (gCmdEnv->entries.empty()) return false;
    const auto &e = gCmdEnv->entries[0];
    key->assign(e.key.data(), e.key.size());
    gFakeAnyObj.typeId = e.typeId;
    *outVal = &gFakeAnyObj;
    gCmdEnv->enumIdx = 1;
    return true;
}

bool __fastcall FakeSetGetNext(void *, void *, GZServiceString *key, void **outVal)
{
    difftest::NotCounted nc;
    PushU32(gCmdEnv->trace, 0x3007u);
    if (gCmdEnv->enumIdx >= gCmdEnv->entries.size()) return false;
    const auto &e = gCmdEnv->entries[gCmdEnv->enumIdx++];
    key->assign(e.key.data(), e.key.size());
    gFakeAnyObj.typeId = e.typeId;
    *outVal = &gFakeAnyObj;
    return true;
}

void *gFakeCmdSetVTable[16];

// ---- Test 4: Function Evaluate fakes ----------------------------------------------------------------------------------

struct FnEnv {
    std::vector<uint32_t> trace;
    difftest::Context *ctx = nullptr;
    uint32_t hasPropRet = 0;
    uint32_t getValRet = 0;
    uint32_t rawValue = 0;
};

FnEnv *gFnEnv = nullptr;

uint32_t __fastcall FakeFnHasProperty(void *, void *, const GZServiceString *key)
{
    difftest::NotCounted nc;
    PushU32(gFnEnv->trace, 0x400Au);
    PushSvcKey(gFnEnv->trace, key);
    return gFnEnv->hasPropRet;
}

uint32_t __fastcall FakeFnGetPropertyValue(void *, void *, const GZServiceString *key, cIGZAny *outAny)
{
    difftest::NotCounted nc;
    PushU32(gFnEnv->trace, 0x4009u);
    PushSvcKey(gFnEnv->trace, key);
    PushU32(gFnEnv->trace, NormVt(*gFnEnv->ctx, *reinterpret_cast<const uint32_t *>(outAny)));
    const uint32_t typeId = outAny->GetType();
    PushU32(gFnEnv->trace, typeId);
    if (gFnEnv->getValRet & 0xffu) {
        if (typeId == gzany::kTypeBoolean) {
            static_cast<gz::AnyBoolean *>(outAny)->mValue = static_cast<uint8_t>(gFnEnv->rawValue);
        } else if (typeId == gzany::kTypeUint32) {
            static_cast<gz::AnyUint32 *>(outAny)->mValue = gFnEnv->rawValue;
        } else if (typeId == gzany::kTypeSint32) {
            static_cast<gz::AnySint32 *>(outAny)->mValue = static_cast<int32_t>(gFnEnv->rawValue);
        } else if (typeId == gzany::kTypeFloat32) {
            float f = 0.0f;
            std::memcpy(&f, &gFnEnv->rawValue, 4);
            static_cast<gz::AnyFloat32 *>(outAny)->mValue = f;
        }
    }
    return gFnEnv->getValRet;
}

void *gFakeFnSetVTable[16];

} // namespace

// -----------------------------------------------------------------------------------------------------------------------
// 1. nGZCommandParser::cExpressionFunction::~cExpressionFunction (0xaf79a0)
// -----------------------------------------------------------------------------------------------------------------------

DIFF_TEST(PropCommands_cExpressionFunction_Destruct, 0xaf79a0)
{
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0xaf79a0);
    std::mt19937 g(0xaf79a0);
    for (int i = 0; i < 100; ++i) {
        alignas(8) uint8_t bufA[0x10], bufB[0x10];
        for (size_t j = 0; j < sizeof(bufA); ++j) bufA[j] = bufB[j] = static_cast<uint8_t>(g());
        orig(bufA);
        gzexpr::cExpressionFunctionAdapters::Destruct(reinterpret_cast<gzexpr::cExpressionFunction *>(bufB), nullptr);
        // Normalize both vtables (+0 and +4) so game vs ours match.
        auto *wA = reinterpret_cast<uint32_t *>(bufA);
        auto *wB = reinterpret_cast<uint32_t *>(bufB);
        wA[0] = NormVt(ctx, wA[0]);
        wA[1] = NormVt(ctx, wA[1]);
        wB[0] = NormVt(ctx, wB[0]);
        wB[1] = NormVt(ctx, wB[1]);
        ++ctx.cases;
        if (std::memcmp(bufA, bufB, sizeof(bufA)) != 0) {
            ctx.Fail("0xaf79a0 case %d: orig (%08x,%08x,%08x,%08x) vs ours (%08x,%08x,%08x,%08x)", i, wA[0], wA[1], wA[2],
                     wA[3], wB[0], wB[1], wB[2], wB[3]);
            return;
        }
    }
}

// -----------------------------------------------------------------------------------------------------------------------
// 2. RegisterPropCommands (0xb3bc40) + all 14 classes' vtable slots (single-family verified slots plus our vtable
//    implementations of the 7 cross-family folded mapped RVAs: 0xb3b4b0, 0x24c840, 0xb3bb40/50/60/a0/c0)
// -----------------------------------------------------------------------------------------------------------------------

DIFF_TEST(PropCommands_RegisterPropCommands, 0xb3bc40)
{
    Allocators allocs;
    shape::DeleteRecorder deletes;
    for (auto &s : gRegParserVTable) s = nullptr;
    gRegParserVTable[4] = reinterpret_cast<void *>(&FakeParserRegCmd);
    gRegParserVTable[7] = reinterpret_cast<void *>(&FakeParserRegFn);

    auto orig = ctx.Original<void(__cdecl *)(cp::cIBaseParser *, cIGZPropertySetString *)>(0xb3bc40);

    void *parserObj = gRegParserVTable;
    alignas(8) uint8_t dummyPropSet[16] = {};
    alignas(8) uint8_t dummyState[16] = {};

    for (int mask = 0; mask < 4; ++mask) {
        auto *parser = (mask & 1) ? reinterpret_cast<cp::cIBaseParser *>(&parserObj) : nullptr;
        auto *propSet = (mask & 2) ? reinterpret_cast<cIGZPropertySetString *>(dummyPropSet) : nullptr;

        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            std::vector<RegRecord> recs;
            gRegRecords = &recs;
            if (side == 0) orig(parser, propSet);
            else cp::RegisterPropCommands(parser, propSet);

            PushU32(out[side], static_cast<uint32_t>(recs.size()));
            for (const auto &r : recs) {
                PushU32(out[side], static_cast<uint32_t>(r.kind));
                if (r.kind == 4) {
                    ExerciseCommand(ctx, out[side], r.obj, parser, dummyState, propSet, deletes);
                } else {
                    ExerciseFunction(ctx, out[side], r.obj, parser, dummyState, propSet, deletes);
                }
            }
        }
        ++ctx.cases;
        if (out[0] != out[1]) {
            size_t i = 0;
            while (i < out[0].size() && i < out[1].size() && out[0][i] == out[1][i]) ++i;
            ctx.Fail("RegisterPropCommands mask %d: word %u differs (orig %08x, ours %08x; sizes %u / %u)", mask,
                     unsigned(i), i < out[0].size() ? out[0][i] : 0u, i < out[1].size() ? out[1][i] : 0u,
                     unsigned(out[0].size()), unsigned(out[1].size()));
            return;
        }
    }
}

// -----------------------------------------------------------------------------------------------------------------------
// 3. Command Execute differential tests (0xb3b560, 0xb3ba70, 0xb3b870, 0xb3b600, 0xb3b930, 0xb3b750, 0xb3b6b0)
// -----------------------------------------------------------------------------------------------------------------------

namespace {

template <class Cmd>
void RunCommandCase(difftest::Context &ctx, uint32_t gameVtRva, const char *label, const CmdEnv &cfg, bool nullPropSet,
                    std::mt19937 &g)
{
    void *argsObj = gFakeArgsVTable;
    void *parserObj = gFakeEvalParserVTable;
    void *setObj = gFakeCmdSetVTable;

    std::vector<uint32_t> traces[2];
    Outcome outcomes[2];
    int live[2] = {};

    for (int side = 0; side < 2; ++side) {
        CmdEnv env = cfg;
        env.ctx = &ctx;
        gCmdEnv = &env;
        gServiceLive = 0;

        auto *propSet = nullPropSet ? nullptr : reinterpret_cast<cIGZPropertySetString *>(&setObj);
        auto *parser = reinterpret_cast<cp::cIBaseParser *>(&parserObj);

        void *cmdObj = nullptr;
        alignas(8) uint8_t gameBuf[0x14];
        Cmd ourCmd(propSet);

        if (side == 0) {
            for (auto &b : gameBuf) b = static_cast<uint8_t>(g());
            auto *w = reinterpret_cast<uint32_t *>(gameBuf);
            w[0] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(gameVtRva));
            w[1] = reinterpret_cast<uint32_t>(parser);
            w[2] = 1;
            w[3] = 0;
            w[4] = reinterpret_cast<uint32_t>(propSet);
            cmdObj = gameBuf;
        } else {
            ourCmd.SetContext(parser, nullptr);
            cmdObj = &ourCmd;
        }

        slotcall::gStackSkew = 0;
        outcomes[side] = RunGuarded([&] {
            slotcall::Slot(cmdObj, 4, &argsObj);
            return uint32_t(slotcall::gStackSkew);
        });
        traces[side] = std::move(env.trace);
        live[side] = gServiceLive;
    }

    ++ctx.cases;
    if (live[0] != 0 || live[1] != 0) {
        ctx.Fail("%s: service allocator leak (%d vs %d)", label, live[0], live[1]);
        return;
    }
    if (!(outcomes[0] == outcomes[1]) || traces[0] != traces[1]) {
        ctx.Fail("%s: mismatch (threw %d/%d, skew %u/%u, detail '%s'/'%s', trace %u/%u)", label, outcomes[0].threw,
                 outcomes[1].threw, outcomes[0].ret, outcomes[1].ret, outcomes[0].detail.c_str(),
                 outcomes[1].detail.c_str(), unsigned(traces[0].size()), unsigned(traces[1].size()));
    }
}

void InitCmdVTables()
{
    for (auto &s : gFakeArgsVTable) s = nullptr;
    gFakeArgsVTable[1] = reinterpret_cast<void *>(&FakeArgsTakeSwitch);
    gFakeArgsVTable[10] = reinterpret_cast<void *>(&FakeArgsPositional);
    gFakeArgsVTable[11] = reinterpret_cast<void *>(&FakeArgsPositionalExactly);

    for (auto &s : gFakeEvalParserVTable) s = nullptr;
    gFakeEvalParserVTable[30] = reinterpret_cast<void *>(&FakeParserEvalBool);
    gFakeEvalParserVTable[31] = reinterpret_cast<void *>(&FakeParserEvalFloat);
    gFakeEvalParserVTable[32] = reinterpret_cast<void *>(&FakeParserEvalInt);
    gFakeEvalParserVTable[33] = reinterpret_cast<void *>(&FakeParserEvalUint);

    for (auto &s : gFakeCmdSetVTable) s = nullptr;
    gFakeCmdSetVTable[3] = reinterpret_cast<void *>(&FakeSetSetProperty);
    gFakeCmdSetVTable[6] = reinterpret_cast<void *>(&FakeSetGetFirst);
    gFakeCmdSetVTable[7] = reinterpret_cast<void *>(&FakeSetGetNext);
}

} // namespace

DIFF_TEST(PropCommands_Execute_Typed, 0xb3b560)
{
    Allocators allocs;
    ServiceFake service(ctx);
    InitCmdVTables();
    std::mt19937 g(0xb3b560);

    static const char *const kKeys[] = {"k", "shortKey", "a_very_long_property_key_over_16_bytes"};
    static const char *const kVals[] = {"", "true", "0", "42", "a_very_long_string_value_over_16_bytes"};

    // cBoolPropCommand (0xb3b560, vtable 0xe83ce4)
    for (const char *key : kKeys) {
        for (uint32_t ret : {0u, 1u, 0x12345600u, 0x12345601u, 0x12345602u}) {
            CmdEnv cfg;
            cfg.args[0] = key;
            cfg.args[1] = "expr";
            cfg.evalBoolRet = ret;
            RunCommandCase<cp::cBoolPropCommand>(ctx, 0xe83ce4, "boolProp", cfg, false, g);
        }
        CmdEnv cfg;
        cfg.args[0] = key;
        cfg.args[1] = "expr";
        RunCommandCase<cp::cBoolPropCommand>(ctx, 0xe83ce4, "boolProp_nullSet", cfg, true, g);
        cfg.throwPositional = true;
        RunCommandCase<cp::cBoolPropCommand>(ctx, 0xe83ce4, "boolProp_throwPos", cfg, true, g);
        cfg.throwPositional = false;
        cfg.throwEval = true;
        RunCommandCase<cp::cBoolPropCommand>(ctx, 0xe83ce4, "boolProp_throwEval", cfg, false, g);
    }

    // cUintPropCommand (0xb3ba70, vtable 0xe83d8c) & cIntPropCommand (0xb3ba70, vtable 0xe83de0)
    // Includes negative floats (valid in-range signed 32-bit truncation matching _ftol3) and [2^31, 2^32) values.
    const float uintFloats[] = {0.0f,  1.0f,   42.9f,          100000.0f,     2147483648.0f,
                                3000000000.0f, -1.0f, -42.9f, -2147483648.0f};
    for (const char *key : kKeys) {
        for (float fv : uintFloats) {
            const uint32_t trunc = static_cast<uint32_t>(static_cast<int64_t>(fv));
            for (int match : {0, 1}) {
                CmdEnv cfg;
                cfg.args[0] = key;
                cfg.args[1] = "uexpr";
                cfg.evalFloatRet = fv;
                cfg.evalUintRet = match ? trunc : trunc + 7u;
                RunCommandCase<cp::cUintPropCommand>(ctx, 0xe83d8c, "uintProp", cfg, false, g);
                RunCommandCase<cp::cIntPropCommand>(ctx, 0xe83de0, "intProp", cfg, false, g);
            }
        }
        CmdEnv cfg;
        cfg.args[0] = key;
        cfg.args[1] = "uexpr";
        RunCommandCase<cp::cUintPropCommand>(ctx, 0xe83d8c, "uintProp_nullSet", cfg, true, g);
        cfg.throwPositional = true;
        RunCommandCase<cp::cUintPropCommand>(ctx, 0xe83d8c, "uintProp_throwPos", cfg, true, g);
        cfg.throwPositional = false;
        cfg.throwEval = true;
        RunCommandCase<cp::cUintPropCommand>(ctx, 0xe83d8c, "uintProp_throwEval", cfg, false, g);
    }

    // cSintPropCommand (0xb3b870, vtable 0xe83d38)
    // Includes exact int32 edges (-2^31, 2^31-128) and out-of-range floats (cvttss2si -> INT32_MIN).
    const float sintFloats[] = {0.0f,          1.0f,          -1.0f,         -42.9f,         123456.0f,
                                -1000000.0f,   -2147483648.0f, 2147483520.0f, 2147483648.0f, -3000000000.0f,
                                3000000000.0f};
    for (const char *key : kKeys) {
        for (float fv : sintFloats) {
            const int32_t trunc = (fv >= -2147483648.0f && fv < 2147483648.0f) ? static_cast<int32_t>(fv) : INT32_MIN;
            for (int match : {0, 1}) {
                CmdEnv cfg;
                cfg.args[0] = key;
                cfg.args[1] = "sexpr";
                cfg.evalFloatRet = fv;
                cfg.evalIntRet = match ? trunc : (trunc > INT32_MIN + 5 ? trunc - 5 : trunc + 5);
                RunCommandCase<cp::cSintPropCommand>(ctx, 0xe83d38, "sintProp", cfg, false, g);
            }
        }
        CmdEnv cfg;
        cfg.args[0] = key;
        cfg.args[1] = "sexpr";
        RunCommandCase<cp::cSintPropCommand>(ctx, 0xe83d38, "sintProp_nullSet", cfg, true, g);
        cfg.throwPositional = true;
        RunCommandCase<cp::cSintPropCommand>(ctx, 0xe83d38, "sintProp_throwPos", cfg, true, g);
        cfg.throwPositional = false;
        cfg.throwEval = true;
        RunCommandCase<cp::cSintPropCommand>(ctx, 0xe83d38, "sintProp_throwEval", cfg, false, g);
    }

    // cFloatPropCommand (0xb3b600, vtable 0xe83e14)
    const float floats[] = {0.0f, -0.0f, 1.5f, -3.25f, 1e10f};
    for (const char *key : kKeys) {
        for (float fv : floats) {
            CmdEnv cfg;
            cfg.args[0] = key;
            cfg.args[1] = "fexpr";
            cfg.evalFloatRet = fv;
            RunCommandCase<cp::cFloatPropCommand>(ctx, 0xe83e14, "floatProp", cfg, false, g);
        }
        CmdEnv cfg;
        cfg.args[0] = key;
        cfg.args[1] = "fexpr";
        RunCommandCase<cp::cFloatPropCommand>(ctx, 0xe83e14, "floatProp_nullSet", cfg, true, g);
        cfg.throwPositional = true;
        RunCommandCase<cp::cFloatPropCommand>(ctx, 0xe83e14, "floatProp_throwPos", cfg, true, g);
        cfg.throwPositional = false;
        cfg.throwEval = true;
        RunCommandCase<cp::cFloatPropCommand>(ctx, 0xe83e14, "floatProp_throwEval", cfg, false, g);
    }

    // cStringPropCommand (0xb3b930, vtable 0xe83c8c)
    for (const char *key : kKeys) {
        for (const char *val : kVals) {
            CmdEnv cfg;
            cfg.args[0] = key;
            cfg.args[1] = val;
            RunCommandCase<cp::cStringPropCommand>(ctx, 0xe83c8c, "stringProp", cfg, false, g);
        }
        CmdEnv cfg;
        cfg.args[0] = key;
        cfg.args[1] = "v";
        RunCommandCase<cp::cStringPropCommand>(ctx, 0xe83c8c, "stringProp_nullSet", cfg, true, g);
        cfg.throwPositional = true;
        RunCommandCase<cp::cStringPropCommand>(ctx, 0xe83c8c, "stringProp_throwPos", cfg, true, g);
    }
}

DIFF_TEST(PropCommands_Execute_List, 0xb3b750)
{
    Allocators allocs;
    ServiceFake service(ctx);
    InitCmdVTables();
    std::mt19937 g(0xb3b750);

    const std::vector<CmdEnv::Entry> sets[] = {
        {},
        {{"alpha", 0x1111u}},
        {{"alpha", 0x1111u}, {"BetaLongPropertyNameOver16", 0x2222u}, {"gamma_prop", 0x3333u}},
    };

    // cListPropsCommand (0xb3b750, vtable 0xe83bcc)
    {
        CmdEnv cfg;
        cfg.throwPositional = true;
        RunCommandCase<cp::cListPropsCommand>(ctx, 0xe83bcc, "listProps_nullSet", cfg, true, g);
        RunCommandCase<cp::cListPropsCommand>(ctx, 0xe83bcc, "listProps_throwPos", cfg, false, g);
    }
    for (const auto &entries : sets) {
        // No pattern (count == 0)
        {
            CmdEnv cfg;
            cfg.posCount = 0;
            cfg.entries = entries;
            RunCommandCase<cp::cListPropsCommand>(ctx, 0xe83bcc, "listProps_noPattern", cfg, false, g);
        }
        // With patterns (match all, prefix, case-insensitive, none)
        for (const char *pat : {"*", "alpha", "BETA*", "*long*", "nomatch"}) {
            CmdEnv cfg;
            cfg.posCount = 1;
            cfg.args[0] = pat;
            cfg.entries = entries;
            RunCommandCase<cp::cListPropsCommand>(ctx, 0xe83bcc, "listProps_pattern", cfg, false, g);
        }
    }

    // cListPropNamesCommand (0xb3b6b0, vtable 0xe83b6c)
    {
        CmdEnv cfg;
        RunCommandCase<cp::cListPropNamesCommand>(ctx, 0xe83b6c, "listPropNames_nullSet", cfg, true, g);
    }
    for (const auto &entries : sets) {
        CmdEnv cfg;
        cfg.entries = entries;
        RunCommandCase<cp::cListPropNamesCommand>(ctx, 0xe83b6c, "listPropNames", cfg, false, g);
    }
}

// -----------------------------------------------------------------------------------------------------------------------
// 4. Function Evaluate differential tests (0xb3acf0, 0xb3b030, 0xb3b2f0, 0xb3ae90)
// -----------------------------------------------------------------------------------------------------------------------

namespace {

template <class Fn>
void RunPropFunctionSuite(difftest::Context &ctx, uint32_t gameVt0, uint32_t gameVt4, const char *label,
                          const std::vector<uint32_t> &rawValues)
{
    Allocators allocs;
    ServiceFake service(ctx);
    for (auto &s : gFakeFnSetVTable) s = nullptr;
    gFakeFnSetVTable[9] = reinterpret_cast<void *>(&FakeFnGetPropertyValue);
    gFakeFnSetVTable[10] = reinterpret_cast<void *>(&FakeFnHasProperty);

    void *setObj = gFakeFnSetVTable;
    alignas(8) uint8_t evaluator[16] = {};
    std::mt19937 g(gameVt0);

    static const char *const kInputs[] = {
        "(x)",
        " ( propName123 ) + 1",
        "(averyveryverylongpropertyname012345)",
        "()",
        "x)",
        "(x",
        "(a_b)",
    };

    for (const char *input : kInputs) {
        for (int mode = 0; mode < 4; ++mode) {
            // mode 0: null property set
            // mode 1: HasProperty -> false (0 or high-byte garbage)
            // mode 2: HasProperty -> true, GetPropertyValue -> false
            // mode 3: HasProperty -> true, GetPropertyValue -> true (over all rawValues)
            const size_t valCount = (mode == 3) ? rawValues.size() : 1;
            for (size_t vi = 0; vi < valCount; ++vi) {
                alignas(8) uint8_t outInit[sizeof(cp::Value)];
                for (auto &b : outInit) b = static_cast<uint8_t>(g());

                alignas(8) uint8_t outBuf[2][sizeof(cp::Value)];
                std::vector<uint32_t> traces[2];
                Outcome outcomes[2];
                uint32_t cursOff[2] = {};
                int live[2] = {};

                for (int side = 0; side < 2; ++side) {
                    std::memcpy(outBuf[side], outInit, sizeof(outInit));
                    FnEnv env;
                    env.ctx = &ctx;
                    env.hasPropRet = (mode == 1) ? ((vi & 1) ? 0x12345600u : 0u) : 0x12345601u;
                    env.getValRet = (mode == 2) ? 0xabcd0000u : 0xabcd0001u;
                    env.rawValue = rawValues[vi];
                    gFnEnv = &env;
                    gServiceLive = 0;

                    auto *propSet = (mode == 0) ? nullptr : reinterpret_cast<cIGZPropertySetString *>(&setObj);
                    alignas(8) uint8_t gameBuf[0x14];
                    Fn ourFn(propSet);
                    void *fnObj = nullptr;
                    if (side == 0) {
                        for (auto &b : gameBuf) b = static_cast<uint8_t>(g());
                        auto *w = reinterpret_cast<uint32_t *>(gameBuf);
                        w[0] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(gameVt0));
                        w[1] = reinterpret_cast<uint32_t>(ctx.image.At<uint8_t>(gameVt4));
                        w[2] = 1;
                        w[3] = 0;
                        w[4] = reinterpret_cast<uint32_t>(propSet);
                        fnObj = gameBuf;
                    } else {
                        fnObj = &ourFn;
                    }

                    const char *cursor = input;
                    slotcall::gStackSkew = 0;
                    outcomes[side] = RunGuarded([&] {
                        const uint32_t r = slotcall::Slot(fnObj, 0, outBuf[side], &cursor, evaluator);
                        return (r - reinterpret_cast<uint32_t>(outBuf[side])) | (uint32_t(slotcall::gStackSkew) << 16);
                    });
                    cursOff[side] = static_cast<uint32_t>(cursor - input);
                    traces[side] = std::move(env.trace);
                    live[side] = gServiceLive;
                }

                ++ctx.cases;
                if (live[0] != 0 || live[1] != 0) {
                    ctx.Fail("%s '%s' mode %d: service leak %d/%d", label, input, mode, live[0], live[1]);
                    return;
                }
                if (!(outcomes[0] == outcomes[1]) || cursOff[0] != cursOff[1] ||
                    std::memcmp(outBuf[0], outBuf[1], sizeof(cp::Value)) != 0 || traces[0] != traces[1]) {
                    ctx.Fail("%s '%s' mode %d val %08x: threw %d/%d, ret %08x/%08x, cur %u/%u, detail '%s'/'%s', trace %u/%u",
                             label, input, mode, rawValues[vi], outcomes[0].threw, outcomes[1].threw, outcomes[0].ret,
                             outcomes[1].ret, cursOff[0], cursOff[1], outcomes[0].detail.c_str(),
                             outcomes[1].detail.c_str(), unsigned(traces[0].size()), unsigned(traces[1].size()));
                    return;
                }
            }
        }
    }
}

uint32_t FloatBits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    return b;
}

} // namespace

DIFF_TEST(PropCommands_cBoolPropFunction_Evaluate, 0xb3acf0)
{
    RunPropFunctionSuite<cp::cBoolPropFunction>(ctx, 0xe83e6c, 0xe83e78, "boolPropFn", {0u, 1u, 2u, 0xffu});
}

DIFF_TEST(PropCommands_cIntUintPropFunction_Evaluate, 0xb3b030)
{
    const std::vector<uint32_t> vals = {0u, 1u, 42u, 0x7fffffffu, 0x80000000u, 0xdeadbeefu, 0xffffffffu};
    RunPropFunctionSuite<cp::cIntPropFunction>(ctx, 0xe83f0c, 0xe83f18, "intPropFn", vals);
    RunPropFunctionSuite<cp::cUintPropFunction>(ctx, 0xe83f54, 0xe83f60, "uintPropFn", vals);
}

DIFF_TEST(PropCommands_cSintPropFunction_Evaluate, 0xb3b2f0)
{
    const std::vector<uint32_t> vals = {0u, 1u, 42u, 0xffffffffu, 0xffffffd6u, 0x80000000u, 0x7fffffffu};
    RunPropFunctionSuite<cp::cSintPropFunction>(ctx, 0xe83f80, 0xe83f8c, "sintPropFn", vals);
}

DIFF_TEST(PropCommands_cFloatPropFunction_Evaluate, 0xb3ae90)
{
    const std::vector<uint32_t> vals = {FloatBits(0.0f), FloatBits(-0.0f), FloatBits(1.5f), FloatBits(-42.25f),
                                        FloatBits(1e20f)};
    RunPropFunctionSuite<cp::cFloatPropFunction>(ctx, 0xe83fac, 0xe83fb8, "floatPropFn", vals);
}
