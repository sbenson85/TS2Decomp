// Differential tests for Lane 261220t (Wave 2 U10c):
//   - cTSUICollegeMajorInfo (0x6c B, vtables 0xdf3454/+0, 0xdf3470/+8)
//   - cTSUIPhoneBookEntryNeighbor (0xa0 B, vtables 0xe00d34/+0, 0xe00d50/+8)
//   - cTSScriptedProgressDialog (0x10c B, vtables 0xe00710/+0, 0xe009cc/+0xf8)
//   - cTSWinZoomConePyramid (0x114 B, vtable 0xdffae4/+0)
//
// Each class is checked for:
//   - constructor on random-filled memory (narrowing only uninitialized mMajorId/mGuid in cTSUICollegeMajorInfo)
//   - destructor + deleting destructor (flags=0 and flags=1) against both original and adapter/vtable routes
//   - populated 4-way lifetime tests verifying AllocationCounter::Blocks() == 0 (matching Release logs where applicable: SPD)
//   - QueryInterface on every face (null out, own IID, base IIDs, unknown IID)
//   - every own and folded slot called through both vtables
//   - adapter route on original-built objects with trap vtables (proving qualified calls, no virtual recursion)
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cGZWin.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "ui/cTSScriptedProgressDialog.h"
#include "ui/cTSUICollegeMajorInfo.h"
#include "ui/cTSUIPhoneBookEntryNeighbor.h"
#include "ui/cTSWinZoomConePyramid.h"
#include "vt_pairs.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

// ---- local call helpers ----

template <class Fn> Fn GameFunction(uint32_t rva)
{
    return reinterpret_cast<Fn>(GameAddress<void>(rva));
}

template <class Fn> Fn CallSlot(void *obj, uint32_t faceOffset, uint32_t slot)
{
    void *vtPtr = nullptr;
    std::memcpy(&vtPtr, static_cast<const uint8_t *>(obj) + faceOffset, sizeof(vtPtr));
    auto *const vt = static_cast<void *const *>(vtPtr);
    return reinterpret_cast<Fn>(vt[slot]);
}

template <class Face, class Self> Face *FacePtr(void *buf)
{
    return static_cast<Face *>(static_cast<Self *>(buf));
}

void RestoreOwnVTable(void *buf, const void *ownVt)
{
    std::memcpy(buf, &ownVt, sizeof(ownVt));
}

template <class T> void SetFieldPtr(void *base, uint32_t offset, T *ptr)
{
    void *raw = ptr;
    std::memcpy(static_cast<uint8_t *>(base) + offset, &raw, sizeof(raw));
}

inline void *GetFieldPtr(const void *base, uint32_t offset)
{
    void *raw = nullptr;
    std::memcpy(&raw, static_cast<const uint8_t *>(base) + offset, sizeof(raw));
    return raw;
}

// ---- vtable pairs registration ----

template <class T, uint32_t Offset> const void *OwnVtAt()
{
    static const void *vt = [] {
        if constexpr (Offset == 0) {
            return T::OwnVTable();
        } else {
            return T::OwnFaceVTable();
        }
    }();
    return vt;
}

const vtpair::Entry kU10cVtPairs[] = {
    {"cTSUICollegeMajorInfo", cTSUICollegeMajorInfo::kOriginalVTable, &OwnVtAt<cTSUICollegeMajorInfo, 0>},
    {"cTSUICollegeMajorInfo+8", cTSUICollegeMajorInfo::kOriginalFaceVTable, &OwnVtAt<cTSUICollegeMajorInfo, 8>},
    {"cTSUIPhoneBookEntryNeighbor", cTSUIPhoneBookEntryNeighbor::kOriginalVTable,
     &OwnVtAt<cTSUIPhoneBookEntryNeighbor, 0>},
    {"cTSUIPhoneBookEntryNeighbor+8", cTSUIPhoneBookEntryNeighbor::kOriginalFaceVTable,
     &OwnVtAt<cTSUIPhoneBookEntryNeighbor, 8>},
    {"cTSScriptedProgressDialog", cTSScriptedProgressDialog::kOriginalVTable, &OwnVtAt<cTSScriptedProgressDialog, 0>},
    {"cTSScriptedProgressDialog+248", cTSScriptedProgressDialog::kOriginalFaceVTable,
     &OwnVtAt<cTSScriptedProgressDialog, 248>},
    {"cTSWinZoomConePyramid", cTSWinZoomConePyramid::kOriginalVTable, &OwnVtAt<cTSWinZoomConePyramid, 0>},
};
REGISTER_VT_PAIRS(kU10cVtPairs);

// ---- common helpers ----

constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kWinMgrCell = 0x10f51ac;
constexpr uint32_t kToolbarCell = 0x10cc28c;

constexpr uint32_t kIidUnknown = 0x00000001u;
constexpr uint32_t kIidMessageTarget = 0xe98b2f57u;
constexpr uint32_t kIidWin = 0x22ba0121u;

std::vector<std::string> gLog;
bool gLogEnabled = true;
void Log(const std::string &s)
{
    if (gLogEnabled) gLog.push_back(s);
}

std::string Hex(uint32_t v)
{
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%x", v);
    return buf;
}

std::string Flt(float v)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.6g", static_cast<double>(v));
    return buf;
}

struct CellGuard {
    void **slot;
    void *saved;
    explicit CellGuard(uint32_t rva, void *value) : slot(GameAddress<void *>(rva)), saved(*slot) { *slot = value; }
    ~CellGuard() { *slot = saved; }
};

void FillRandom(void *ptr, size_t size, std::mt19937 &rng)
{
    auto *bytes = static_cast<uint8_t *>(ptr);
    for (size_t i = 0; i < size; ++i) bytes[i] = static_cast<uint8_t>(rng());
}

void CheckLogs(difftest::Context &ctx, const char *label, const std::vector<std::string> &orig,
               const std::vector<std::string> &ours)
{
    if (orig != ours) {
        std::string msg = std::string(label) + ": log mismatch (orig=" + std::to_string(orig.size()) +
                          ", ours=" + std::to_string(ours.size()) + ")";
        size_t n = orig.size() < ours.size() ? orig.size() : ours.size();
        for (size_t i = 0; i < n; ++i) {
            if (orig[i] != ours[i]) {
                msg += " first@" + std::to_string(i) + " orig=[" + orig[i] + "] ours=[" + ours[i] + "]";
                break;
            }
        }
        ctx.Fail(msg.c_str());
    }
}

void CheckEqU32(difftest::Context &ctx, const char *label, uint32_t orig, uint32_t ours)
{
    if (orig != ours) {
        ctx.Fail((std::string(label) + ": orig=" + Hex(orig) + " ours=" + Hex(ours)).c_str());
    }
}

void CheckEqI32(difftest::Context &ctx, const char *label, int32_t orig, int32_t ours)
{
    if (orig != ours) {
        ctx.Fail((std::string(label) + ": orig=" + std::to_string(orig) + " ours=" + std::to_string(ours)).c_str());
    }
}

void CheckEqBool(difftest::Context &ctx, const char *label, bool orig, bool ours)
{
    if (orig != ours) {
        ctx.Fail((std::string(label) + ": orig=" + std::to_string(orig) + " ours=" + std::to_string(ours)).c_str());
    }
}

void CheckEqStr(difftest::Context &ctx, const char *label, const char *orig, const char *ours)
{
    if (std::strcmp(orig, ours) != 0) {
        ctx.Fail((std::string(label) + ": orig=[" + orig + "] ours=[" + ours + "]").c_str());
    }
}

// Trap table for adapter verification (proves adapters do not dispatch virtually).
constexpr uint32_t kTrapSlotCount = 176;
uint32_t gTrapHits = 0;

template <int RetBytes> void *__fastcall TrapStub(void *, void *);
void *__fastcall Trap0(void *, void *) { ++gTrapHits; return nullptr; }
void *__fastcall Trap4(void *, void *, uint32_t) { ++gTrapHits; return nullptr; }
void *__fastcall Trap8(void *, void *, uint32_t, uint32_t) { ++gTrapHits; return nullptr; }
void *__fastcall Trap12(void *, void *, uint32_t, uint32_t, uint32_t) { ++gTrapHits; return nullptr; }
void *__fastcall Trap16(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t) { ++gTrapHits; return nullptr; }

struct TrapTable {
    void *slots[kTrapSlotCount];
    explicit TrapTable(void *origVt)
    {
        std::memcpy(slots, origVt, sizeof(slots));
    }
    void Trap(uint32_t slot, void *fn) { slots[slot] = fn; }
};

void ResetTrapHits() { gTrapHits = 0; }

// Dummy fake object base with a mutable vtable.
struct FakeVObj {
    void **vt;
    void *slots[128]{};
    FakeVObj() : vt(slots) {}
};

// Null framework returning false for any service query.
bool __fastcall NullFwGetService(void *, void *, uint32_t, uint32_t, void **) { return false; }
FakeVObj &NullFramework()
{
    static FakeVObj fw;
    fw.slots[5] = reinterpret_cast<void *>(&NullFwGetService);
    return fw;
}

// ---- Fakes for cTSUICollegeMajorInfo ----

struct FakeFileRef : FakeVObj {
    uint32_t group = 0;
    FakeFileRef()
    {
        slots[11] = reinterpret_cast<void *>(&GetGroup);
    }
    static uint32_t __fastcall GetGroup(FakeFileRef *self, void *)
    {
        Log("FileRef.GetGroup()=" + Hex(self->group));
        return self->group;
    }
};

struct FakeObjectInfo : FakeVObj {
    uint32_t dataId = 0;
    std::string name;
    std::string desc;
    FakeFileRef *fileRef = nullptr;
    FakeObjectInfo()
    {
        slots[28] = reinterpret_cast<void *>(&GetDataId);
        slots[49] = reinterpret_cast<void *>(&GetNameInto);
        slots[53] = reinterpret_cast<void *>(&GetDescriptionInto);
        slots[67] = reinterpret_cast<void *>(&GetFileRef);
    }
    static uint32_t __fastcall GetDataId(FakeObjectInfo *self, void *)
    {
        Log("Info.GetDataId()=" + Hex(self->dataId));
        return self->dataId;
    }
    static void __fastcall GetNameInto(FakeObjectInfo *self, void *, cIGZString *out)
    {
        Log("Info.GetNameInto([" + self->name + "])");
        out->FromChar(self->name.c_str());
    }
    static void __fastcall GetDescriptionInto(FakeObjectInfo *self, void *, cIGZString *out)
    {
        Log("Info.GetDescriptionInto([" + self->desc + "])");
        out->FromChar(self->desc.c_str());
    }
    static FakeFileRef *__fastcall GetFileRef(FakeObjectInfo *self, void *)
    {
        Log(std::string("Info.GetFileRef()=") + (self->fileRef ? "nonnull" : "null"));
        return self->fileRef;
    }
};

struct FakeTSObject : FakeVObj {
    FakeObjectInfo *info = nullptr;
    int16_t word0 = 0;
    int16_t word3 = 0;
    int infoCalls = 0;
    bool dropInfoOnNth = false;
    FakeTSObject()
    {
        slots[17] = reinterpret_cast<void *>(&GetOwner2Word);
        slots[61] = reinterpret_cast<void *>(&GetObjectInfo);
    }
    static int16_t __fastcall GetOwner2Word(FakeTSObject *self, void *, uint32_t index)
    {
        int16_t val = (index == 0) ? self->word0 : (index == 3 ? self->word3 : int16_t(-99));
        Log("Obj.GetOwner2Word(" + std::to_string(index) + ")=" + std::to_string(val));
        return val;
    }
    static FakeObjectInfo *__fastcall GetObjectInfo(FakeTSObject *self, void *)
    {
        ++self->infoCalls;
        FakeObjectInfo *ret = (self->dropInfoOnNth && self->infoCalls == 99) ? nullptr : self->info;
        Log(std::string("Obj.GetObjectInfo()=") + (ret ? "nonnull" : "null"));
        return ret;
    }
};

// ---- Fakes for cTSUIPhoneBookEntryNeighbor ----

struct FakePhoneEntry : FakeVObj {
    cRZString firstName;
    cRZString lastName;
    bool flag8E = false;
    bool flag8F = false;
    int32_t relScore = 0;
    int32_t relScore2 = 0;
    bool varyRelScore = false;
    int relCalls = 0;
    int32_t sortVal = 0;
    int32_t sortVal2 = 0;
    bool varySortVal = false;
    int sortCalls = 0;

    FakePhoneEntry()
    {
        slots[5] = reinterpret_cast<void *>(&GetFirstName);
        slots[6] = reinterpret_cast<void *>(&GetLastName);
        slots[11] = reinterpret_cast<void *>(&GetFlag8E);
        slots[12] = reinterpret_cast<void *>(&GetFlag8F);
        slots[13] = reinterpret_cast<void *>(&GetRelationshipScore);
        slots[14] = reinterpret_cast<void *>(&GetSortValue);
    }
    static const cIGZString *__fastcall GetFirstName(FakePhoneEntry *self, void *)
    {
        Log("Other.GetFirstName()");
        return &self->firstName;
    }
    static const cIGZString *__fastcall GetLastName(FakePhoneEntry *self, void *)
    {
        Log("Other.GetLastName()");
        return &self->lastName;
    }
    static bool __fastcall GetFlag8E(FakePhoneEntry *self, void *)
    {
        Log("Other.GetFlag8E()=" + std::to_string(self->flag8E));
        return self->flag8E;
    }
    static bool __fastcall GetFlag8F(FakePhoneEntry *self, void *)
    {
        Log("Other.GetFlag8F()=" + std::to_string(self->flag8F));
        return self->flag8F;
    }
    static int32_t __fastcall GetRelationshipScore(FakePhoneEntry *self, void *)
    {
        int32_t v = (self->varyRelScore && self->relCalls > 0) ? self->relScore2 : self->relScore;
        ++self->relCalls;
        Log("Other.GetRelationshipScore()=" + std::to_string(v));
        return v;
    }
    static int32_t __fastcall GetSortValue(FakePhoneEntry *self, void *)
    {
        int32_t v = (self->varySortVal && self->sortCalls > 0) ? self->sortVal2 : self->sortVal;
        ++self->sortCalls;
        Log("Other.GetSortValue()=" + std::to_string(v));
        return v;
    }
};

// ---- Fakes for cTSScriptedProgressDialog ----

struct FakeRefObj : FakeVObj {
    std::string label;
    uint32_t refs = 1;
    explicit FakeRefObj(const char *lbl) : label(lbl)
    {
        slots[1] = reinterpret_cast<void *>(&AddRef);
        slots[2] = reinterpret_cast<void *>(&Release);
    }
    static uint32_t __fastcall AddRef(FakeRefObj *self, void *)
    {
        ++self->refs;
        Log(self->label + ".AddRef()->" + std::to_string(self->refs));
        return self->refs;
    }
    static uint32_t __fastcall Release(FakeRefObj *self, void *)
    {
        --self->refs;
        Log(self->label + ".Release()->" + std::to_string(self->refs));
        return self->refs;
    }
};

struct FakeToolbar : FakeVObj {
    FakeToolbar()
    {
        slots[18] = reinterpret_cast<void *>(&PushPause);
        slots[19] = reinterpret_cast<void *>(&PopPause);
    }
    static void __fastcall PushPause(FakeToolbar *, void *) { Log("Toolbar.PushPause()"); }
    static void __fastcall PopPause(FakeToolbar *, void *) { Log("Toolbar.PopPause()"); }
};

struct FakeDlgWin : FakeVObj {
    std::string label;
    void *expectedChild = nullptr;
    FakeDlgWin(const char *lbl) : label(lbl)
    {
        slots[19] = reinterpret_cast<void *>(&InsertChild);
        slots[20] = reinterpret_cast<void *>(&RemoveChild);
    }
    static bool __fastcall InsertChild(FakeDlgWin *self, void *, void *child)
    {
        Log(self->label + ".InsertChild(" + (child == self->expectedChild ? "self" : "other") + ")");
        return true;
    }
    static bool __fastcall RemoveChild(FakeDlgWin *self, void *, void *child)
    {
        Log(self->label + ".RemoveChild(" + (child == self->expectedChild ? "self" : "other") + ")");
        return true;
    }
};

struct FakeProgressWinState {
    FakeDlgWin *mainWin = nullptr;
    FakeDlgWin *parentWin = nullptr;
    FakeDlgWin *parentWin2 = nullptr;
    bool varyParent = false;
    int parentCalls = 0;
    FakeProgressWinState *selfPtr = nullptr;
};
FakeProgressWinState *gProgState = nullptr;
void *gProgExpectedSelf = nullptr;

FakeDlgWin *__fastcall FakeProgGetMainWin(void *, void *)
{
    Log(std::string("Win.GetMainWindow()=") + (gProgState->mainWin ? gProgState->mainWin->label : "null"));
    return gProgState->mainWin;
}
FakeDlgWin *__fastcall FakeProgGetParent(void *, void *)
{
    FakeDlgWin *p = (gProgState->varyParent && gProgState->parentCalls > 0) ? gProgState->parentWin2 : gProgState->parentWin;
    ++gProgState->parentCalls;
    Log(std::string("Win.GetParent()=") + (p ? p->label : "null"));
    return p;
}
void __fastcall FakeProgPlaceRelativeTo(void *, void *, void *other, uint32_t placement, int32_t dx, int32_t dy)
{
    Log("Win.PlaceRelativeTo(" + std::string(other == gProgState->mainWin ? "main" : "other") + "," + Hex(placement) +
        "," + std::to_string(dx) + "," + std::to_string(dy) + ")");
}
void __fastcall FakeProgSetVisible(void *, void *, uint32_t vis)
{
    Log("Win.SetVisible(" + std::to_string(vis) + ")");
}
void __fastcall FakeProgHide(void *, void *) { Log("Win.Hide()"); }
void __fastcall FakeProgFitToChildren(void *, void *, bool recurse, bool allowShrink)
{
    Log("Win.FitToChildren(" + std::to_string(recurse) + "," + std::to_string(allowShrink) + ")");
}

bool gStandLoadResult = true;
FakeRefObj *gStandLoadOutObj = nullptr;
bool __cdecl StandLoadUIScript(uint32_t instance, cIGZUnknown *scriptArg, cIGZWinProc *proc,
                               cIGZScriptableControlSet **out, bool screenSized)
{
    Log("LoadUIScript(" + Hex(instance) + "," +
        (reinterpret_cast<uintptr_t>(scriptArg) == reinterpret_cast<uintptr_t>(gProgExpectedSelf) ? "self" : "other") +
        "," + (proc ? "proc" : "null") + "," + (out ? "out" : "null") + "," + std::to_string(screenSized) + ")=" +
        std::to_string(gStandLoadResult));
    if (out && gStandLoadOutObj) {
        *out = reinterpret_cast<cIGZScriptableControlSet *>(gStandLoadOutObj);
    }
    return gStandLoadResult;
}

bool __cdecl StandSetChildFlagNotify(ifaces::cIGZWin *win, uint32_t key, uint32_t value, uint32_t notify)
{
    Log(std::string("SetChildFlagNotify(") + (win == gProgExpectedSelf ? "self" : "other") + "," + Hex(key) + "," +
        Hex(value) + "," + Hex(notify) + ")");
    return value != 0;
}

// ---- Fakes for cTSWinZoomConePyramid ----

struct DrawPrimRecord {
    uint32_t kind;
    int32_t count;
    std::vector<float> coords;
};
struct SetGradRecord {
    float coeffs[4];
    float x;
    float y;
};
struct DrawLog {
    std::vector<DrawPrimRecord> prims;
    std::vector<SetGradRecord> grads;
    void Clear()
    {
        prims.clear();
        grads.clear();
    }
};
DrawLog *gActiveDrawLog = nullptr;

struct FakeDrawContext : FakeVObj {
    FakeDrawContext()
    {
        slots[28] = reinterpret_cast<void *>(&SetGradient);
        slots[45] = reinterpret_cast<void *>(&DrawPrimitives);
    }
    static void __fastcall SetGradient(FakeDrawContext *, void *, const float *coeffs, float x, float y)
    {
        SetGradRecord r{};
        std::memcpy(r.coeffs, coeffs, sizeof(r.coeffs));
        r.x = x;
        r.y = y;
        gActiveDrawLog->grads.push_back(r);
    }
    static void __fastcall DrawPrimitives(FakeDrawContext *, void *, uint32_t kind, const float *pts, int32_t count)
    {
        DrawPrimRecord r{};
        r.kind = kind;
        r.count = count;
        if (count > 0) {
            r.coords.assign(pts, pts + static_cast<size_t>(count) * 2);
        }
        gActiveDrawLog->prims.push_back(std::move(r));
    }
};

uint32_t gFakePyramidTag = 0xff000000u;
void __fastcall FakePyramidGetTag(void *, void *, uint32_t *out)
{
    *out = gFakePyramidTag;
}

bool NearFloat(float a, float b, float tol = 1e-3f)
{
    if (std::isnan(a) && std::isnan(b)) return true;
    return std::fabs(a - b) <= tol;
}

void CompareDrawLogs(difftest::Context &ctx, const char *label, const DrawLog &orig, const DrawLog &ours)
{
    if (orig.prims.size() != ours.prims.size()) {
        ctx.Fail((std::string(label) + ": prims count orig=" + std::to_string(orig.prims.size()) +
                  " ours=" + std::to_string(ours.prims.size()))
                     .c_str());
        return;
    }
    if (orig.grads.size() != ours.grads.size()) {
        ctx.Fail((std::string(label) + ": grads count orig=" + std::to_string(orig.grads.size()) +
                  " ours=" + std::to_string(ours.grads.size()))
                     .c_str());
        return;
    }
    for (size_t i = 0; i < orig.prims.size(); ++i) {
        const auto &a = orig.prims[i];
        const auto &b = ours.prims[i];
        if (a.kind != b.kind || a.count != b.count || a.coords.size() != b.coords.size()) {
            ctx.Fail((std::string(label) + ": prim[" + std::to_string(i) + "] shape mismatch orig=(" +
                      std::to_string(a.kind) + "," + std::to_string(a.count) + ") ours=(" + std::to_string(b.kind) +
                      "," + std::to_string(b.count) + ")")
                         .c_str());
            return;
        }
        for (size_t j = 0; j < a.coords.size(); ++j) {
            if (!NearFloat(a.coords[j], b.coords[j], 1e-3f)) {
                ctx.Fail((std::string(label) + ": prim[" + std::to_string(i) + "].coord[" + std::to_string(j) +
                          "] orig=" + Flt(a.coords[j]) + " ours=" + Flt(b.coords[j]))
                             .c_str());
                return;
            }
        }
    }
    for (size_t i = 0; i < orig.grads.size(); ++i) {
        const auto &a = orig.grads[i];
        const auto &b = ours.grads[i];
        for (int k = 0; k < 4; ++k) {
            if (!NearFloat(a.coeffs[k], b.coeffs[k], 1e-3f)) {
                ctx.Fail((std::string(label) + ": grad[" + std::to_string(i) + "].c[" + std::to_string(k) +
                          "] orig=" + Flt(a.coeffs[k]) + " ours=" + Flt(b.coeffs[k]))
                             .c_str());
                return;
            }
        }
        if (!NearFloat(a.x, b.x, 1e-3f) || !NearFloat(a.y, b.y, 1e-3f)) {
            ctx.Fail((std::string(label) + ": grad[" + std::to_string(i) + "].xy mismatch").c_str());
            return;
        }
    }
}

// ---- Test 1: cTSUICollegeMajorInfo ----

DIFF_TEST(ui_u10c_CollegeMajorInfo, 0x72265b)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using LoadFn = bool(__thiscall *)(void *, void *);
    using AddCourseFn = void(__thiscall *)(void *, void *);
    using CountFn = uint32_t(__thiscall *)(void *);
    using GetCourseFn = bool(__thiscall *)(void *, uint32_t, cIGZString *, cGZPersistResourceKey *);
    using GetSkillFn = bool(__thiscall *)(void *, uint32_t, uint32_t *);
    using GetIntFn = uint32_t(__thiscall *)(void *);
    using GetStrFn = const cIGZString *(__thiscall *)(void *);

    auto origCtor = GameFunction<CtorFn>(0x7221d0);
    auto origDtor = GameFunction<DtorFn>(0x72229a);
    auto origDel = GameFunction<DelDtorFn>(0x722331);
    auto origQi = GameFunction<QiFn>(0x722a3e);
    auto origQiThunk = GameFunction<QiFn>(0x722a7b);
    auto origLoad = GameFunction<LoadFn>(0x72265b);
    auto origAddCourse = GameFunction<AddCourseFn>(0x72236f);
    auto origCourseCount = GameFunction<CountFn>(0x7225d1);
    auto origGetCourse = GameFunction<GetCourseFn>(0x72258c);
    auto origGetSkill = GameFunction<GetSkillFn>(0x7225de);

    // 1. Constructor on random-filled memory (narrow: skip uninitialized mMajorId/mGuid at +0x0c..+0x13).
    {
        std::mt19937 rng(0x10c01);
        alignas(8) uint8_t bufOrig[cTSUICollegeMajorInfo::kSize];
        alignas(8) uint8_t bufOurs[cTSUICollegeMajorInfo::kSize];
        FillRandom(bufOrig, sizeof(bufOrig), rng);
        std::memcpy(bufOurs, bufOrig, sizeof(bufOrig));

        origCtor(bufOrig);
        ::new (bufOurs) cTSUICollegeMajorInfo();

        CheckEqU32(ctx, "major.ctor.ref", shape::Word(bufOrig, 4), shape::Word(bufOurs, 4));
        CheckEqU32(ctx, "major.ctor.vt0", shape::Word(bufOrig, 0) != 0, shape::Word(bufOurs, 0) != 0);
        CheckEqU32(ctx, "major.ctor.vt8", shape::Word(bufOrig, 8) != 0, shape::Word(bufOurs, 8) != 0);
        for (uint32_t off = 0x54; off < cTSUICollegeMajorInfo::kSize; off += 4) {
            CheckEqU32(ctx, "major.ctor.vec", shape::Word(bufOrig, off), shape::Word(bufOurs, off));
        }
        auto *oursObj = reinterpret_cast<cTSUICollegeMajorInfo *>(bufOurs);
        CheckEqStr(ctx, "major.ctor.name", reinterpret_cast<cRZString *>(bufOrig + 0x14)->ToChar(),
                   oursObj->mName.ToChar());
        CheckEqStr(ctx, "major.ctor.desc", reinterpret_cast<cRZString *>(bufOrig + 0x34)->ToChar(),
                   oursObj->mDescription.ToChar());

        origDtor(bufOrig);
        oursObj->~cTSUICollegeMajorInfo();
    }

    // 2. QueryInterface on both faces (+0 and +8).
    {
        const uint32_t riids[] = {cITSUICollegeMajorInfo::kIid, kIidUnknown, 0xdeadbeefu};
        for (uint32_t riid : riids) {
            for (int nullOut = 0; nullOut < 2; ++nullOut) {
                for (int face = 0; face < 2; ++face) {
                    alignas(8) uint8_t bufOrig[cTSUICollegeMajorInfo::kSize]{};
                    alignas(8) uint8_t bufOurs[cTSUICollegeMajorInfo::kSize]{};
                    origCtor(bufOrig);
                    auto *ours = ::new (bufOurs) cTSUICollegeMajorInfo();
                    void *sentinel = reinterpret_cast<void *>(0x12345678u);
                    void *outOrig = sentinel, *outOurs = sentinel;
                    bool rOrig = (face == 0 ? origQi : origQiThunk)(bufOrig + (face ? 8 : 0), riid,
                                                                    nullOut ? nullptr : &outOrig);
                    bool rOurs = CallSlot<QiFn>(ours, face ? 8 : 0, 0)(
                        bufOurs + (face ? 8 : 0), riid, nullOut ? nullptr : &outOurs);
                    CheckEqBool(ctx, "major.qi.ret", rOrig, rOurs);
                    CheckEqU32(ctx, "major.qi.ref", shape::Word(bufOrig, 4), shape::Word(bufOurs, 4));
                    if (!nullOut) {
                        uint32_t offOrig = rOrig ? (shape::P(outOrig) - shape::P(bufOrig)) : 0xdead;
                        uint32_t offOurs = rOurs ? (shape::P(outOurs) - shape::P(bufOurs)) : 0xdead;
                        CheckEqU32(ctx, "major.qi.off", offOrig, offOurs);
                        if (!rOrig) CheckEqU32(ctx, "major.qi.untouched", shape::P(outOrig), shape::P(outOurs));
                    }
                    origDtor(bufOrig);
                    ours->~cTSUICollegeMajorInfo();
                }
            }
        }
    }

    // 3. LoadFromObject + AddCourse + all getters/folded slots (including SSO + heap + vector growth).
    auto runFull = [&](bool oursSide, uint16_t skillMask, int16_t majorId, bool addNullCourse, bool nullFileRef,
                       int courseCount, const char *majorName, const char *majorDesc, bool &okLoad,
                       std::vector<uint32_t> &skills,
                       std::vector<std::pair<std::string, cGZPersistResourceKey>> &courses, int32_t &outId,
                       uint32_t &outGuid, std::string &outName, std::string &outDesc) {
        gLog.clear();
        alignas(8) uint8_t buf[cTSUICollegeMajorInfo::kSize]{};
        if (oursSide) {
            ::new (buf) cTSUICollegeMajorInfo();
        } else {
            origCtor(buf);
        }
        void *face = FacePtr<cITSUICollegeMajorInfo, cTSUICollegeMajorInfo>(buf);

        // Null object and null ObjectInfo checks.
        FakeTSObject nullInfoObj;
        bool r0 = oursSide ? CallSlot<LoadFn>(buf, 8, 3)(face, nullptr) : origLoad(face, nullptr);
        bool r1 = oursSide ? CallSlot<LoadFn>(buf, 8, 3)(face, &nullInfoObj) : origLoad(face, &nullInfoObj);
        CheckEqBool(ctx, "major.load.null", false, r0);
        CheckEqBool(ctx, "major.load.nullInfo", false, r1);
        if (oursSide) {
            CallSlot<AddCourseFn>(buf, 8, 4)(face, nullptr);
            CallSlot<AddCourseFn>(buf, 8, 4)(face, &nullInfoObj);
        } else {
            origAddCourse(face, nullptr);
            origAddCourse(face, &nullInfoObj);
        }

        FakeObjectInfo info;
        info.dataId = 0xaabbccdd;
        info.name = majorName;
        info.desc = majorDesc;
        FakeTSObject obj;
        obj.info = &info;
        obj.word0 = majorId;
        obj.word3 = static_cast<int16_t>(skillMask);

        okLoad = oursSide ? CallSlot<LoadFn>(buf, 8, 3)(face, &obj) : origLoad(face, &obj);

        for (int i = 0; i < courseCount; ++i) {
            FakeFileRef fref;
            fref.group = 0x1000u + static_cast<uint32_t>(i) * 0x11u;
            FakeObjectInfo cinfo;
            cinfo.name = (i % 2 == 0) ? ("C" + std::to_string(i))
                                      : ("LongCourseTitleThatForcesHeapAlloc_" + std::to_string(i));
            cinfo.fileRef = (nullFileRef && i == 1) ? nullptr : &fref;
            FakeTSObject cobj;
            cobj.info = &cinfo;
            if (oursSide) {
                CallSlot<AddCourseFn>(buf, 8, 4)(face, &cobj);
            } else {
                origAddCourse(face, &cobj);
            }
        }
        if (addNullCourse) {
            FakeTSObject cobj;
            if (oursSide) {
                CallSlot<AddCourseFn>(buf, 8, 4)(face, &cobj);
            } else {
                origAddCourse(face, &cobj);
            }
        }

        outId = static_cast<int32_t>(oursSide ? CallSlot<GetIntFn>(buf, 8, 5)(face)
                                              : GameFunction<GetIntFn>(0x147a30)(face));
        outGuid = oursSide ? CallSlot<GetIntFn>(buf, 8, 6)(face) : GameFunction<GetIntFn>(0x46390)(face);
        const cIGZString *nm =
            oursSide ? CallSlot<GetStrFn>(buf, 8, 7)(face) : GameFunction<GetStrFn>(0x57ea10)(face);
        const cIGZString *ds =
            oursSide ? CallSlot<GetStrFn>(buf, 8, 8)(face) : GameFunction<GetStrFn>(0x4e42d0)(face);
        outName = nm->ToChar();
        outDesc = ds->ToChar();

        uint32_t cCount = oursSide ? CallSlot<CountFn>(buf, 8, 9)(face) : origCourseCount(face);
        courses.clear();
        for (uint32_t i = 0; i < cCount + 1; ++i) {
            cRZString cname;
            cGZPersistResourceKey key{0x11111111u, 0x22222222u, 0x33333333u, 0x44444444u};
            bool ok = oursSide ? CallSlot<GetCourseFn>(buf, 8, 10)(face, i, &cname, &key)
                               : origGetCourse(face, i, &cname, &key);
            if (i < cCount) {
                CheckEqBool(ctx, "major.getCourse.in", true, ok);
                courses.push_back({cname.ToChar(), key});
            } else {
                CheckEqBool(ctx, "major.getCourse.oob", false, ok);
                CheckEqU32(ctx, "major.getCourse.oobKey", 0x11111111u, key.type);
            }
        }

        uint32_t sCount = oursSide ? CallSlot<CountFn>(buf, 8, 11)(face)
                                   : GameFunction<CountFn>(0x6bd993)(face);
        skills.clear();
        for (uint32_t i = 0; i < sCount + 1; ++i) {
            uint32_t sk = 0xdeadbeefu;
            bool ok = oursSide ? CallSlot<GetSkillFn>(buf, 8, 12)(face, i, &sk) : origGetSkill(face, i, &sk);
            if (i < sCount) {
                CheckEqBool(ctx, "major.getSkill.in", true, ok);
                skills.push_back(sk);
            } else {
                CheckEqBool(ctx, "major.getSkill.oob", false, ok);
                CheckEqU32(ctx, "major.getSkill.oobVal", 0xdeadbeefu, sk);
            }
        }

        if (oursSide) {
            reinterpret_cast<cTSUICollegeMajorInfo *>(buf)->~cTSUICollegeMajorInfo();
        } else {
            origDtor(buf);
        }
        return gLog;
    };

    const uint16_t skillMasks[] = {0x0000, 0x007f, 0x0041, 0x0014, 0x002a, 0x0010, 0x0008, 0xff80};
    for (size_t i = 0; i < sizeof(skillMasks) / sizeof(skillMasks[0]); ++i) {
        bool ok0 = false, ok1 = false;
        std::vector<uint32_t> sk0, sk1;
        std::vector<std::pair<std::string, cGZPersistResourceKey>> c0, c1;
        int32_t id0 = 0, id1 = 0;
        uint32_t g0 = 0, g1 = 0;
        std::string n0, n1, d0, d1;
        int courses = (i == 0) ? 0 : (i == 1 ? 5 : 2);
        const char *nm = (i % 2 == 0) ? "Art" : "VeryLongMajorNameExceedingSSOBuffer123";
        const char *ds = (i % 2 == 0) ? "Desc" : "VeryLongMajorDescriptionExceedingSSOBuffer456789";
        auto l0 = runFull(false, skillMasks[i], static_cast<int16_t>(-5 + static_cast<int>(i) * 3), true, true,
                          courses, nm, ds, ok0, sk0, c0, id0, g0, n0, d0);
        auto l1 = runFull(true, skillMasks[i], static_cast<int16_t>(-5 + static_cast<int>(i) * 3), true, true,
                          courses, nm, ds, ok1, sk1, c1, id1, g1, n1, d1);
        CheckLogs(ctx, "major.full.logs", l0, l1);
        CheckEqBool(ctx, "major.full.ok", ok0, ok1);
        CheckEqI32(ctx, "major.full.id", id0, id1);
        CheckEqU32(ctx, "major.full.guid", g0, g1);
        CheckEqStr(ctx, "major.full.name", n0.c_str(), n1.c_str());
        CheckEqStr(ctx, "major.full.desc", d0.c_str(), d1.c_str());
        if (sk0 != sk1) ctx.Fail("major.full.skills mismatch");
        if (c0.size() != c1.size()) {
            ctx.Fail("major.full.courses size mismatch");
        } else {
            for (size_t j = 0; j < c0.size(); ++j) {
                CheckEqStr(ctx, "major.course.name", c0[j].first.c_str(), c1[j].first.c_str());
                if (std::memcmp(&c0[j].second, &c1[j].second, sizeof(cGZPersistResourceKey)) != 0) {
                    ctx.Fail("major.course.key mismatch");
                }
            }
        }
    }

    // 4. Populated 4-way lifetime test (flags=0 and flags=1, orig vs adapter vs vtable).
    for (int flags = 0; flags <= 1; ++flags) {
        auto populate = [](uint8_t *buf, bool useOurs) {
            if (useOurs) {
                ::new (buf) cTSUICollegeMajorInfo();
            } else {
                GameFunction<CtorFn>(0x7221d0)(buf);
            }
            FakeFileRef fref;
            fref.group = 0x4242;
            FakeObjectInfo info;
            info.dataId = 7;
            info.name = "HeapMajorNameThatExceedsSmallStringBuffer";
            info.desc = "HeapMajorDescThatExceedsSmallStringBuffer";
            info.fileRef = &fref;
            FakeTSObject obj;
            obj.info = &info;
            obj.word3 = 0x7f;
            if (useOurs) {
                auto *face = FacePtr<cITSUICollegeMajorInfo, cTSUICollegeMajorInfo>(buf);
                CallSlot<LoadFn>(buf, 8, 3)(face, &obj);
                for (int k = 0; k < 4; ++k) CallSlot<AddCourseFn>(buf, 8, 4)(face, &obj);
            } else {
                auto *face = FacePtr<cITSUICollegeMajorInfo, cTSUICollegeMajorInfo>(buf);
                GameFunction<LoadFn>(0x72265b)(face, &obj);
                for (int k = 0; k < 4; ++k) GameFunction<AddCourseFn>(0x72236f)(face, &obj);
            }
        };

        // 4 routes: 0=orig->orig, 1=orig->adapter, 2=ours->ours vtable, 3=ours->orig.
        for (int route = 0; route < 4; ++route) {
            gLog.clear();
            gLogEnabled = false;
            difftest::AllocationCounter ac;
            difftest::FreeRecorder fr;
            uint8_t *p = nullptr;
            alignas(8) uint8_t stackBuf[cTSUICollegeMajorInfo::kSize]{};
            if (flags == 1) {
                p = static_cast<uint8_t *>(::operator new(cTSUICollegeMajorInfo::kSize));
            } else {
                p = stackBuf;
            }
            populate(p, route == 2 || route == 3);
            void *ret = nullptr;
            if (route == 0 || route == 3) {
                ret = origDel(p, static_cast<uint32_t>(flags));
            } else if (route == 1) {
                ret = cTSUICollegeMajorInfoAdapters::DeletingDestruct(
                    reinterpret_cast<cTSUICollegeMajorInfo *>(p), nullptr, static_cast<uint32_t>(flags));
            } else {
                ret = CallSlot<DelDtorFn>(p, 0, 3)(p, static_cast<uint32_t>(flags));
            }
            CheckEqU32(ctx, "major.del.ret", shape::P(p), shape::P(ret));
            CheckEqBool(ctx, "major.del.freed", flags == 1, fr.Freed(p));
            CheckEqU32(ctx, "major.del.leaks", 0, static_cast<uint32_t>(ac.Blocks()));
            gLogEnabled = true;
        }
    }

    // 5. Adapter trap test on original-built object (no virtual dispatch inside adapters).
    {
        alignas(8) uint8_t buf[cTSUICollegeMajorInfo::kSize]{};
        origCtor(buf);
        TrapTable t0(shape::GameVTable(cTSUICollegeMajorInfo::kOriginalVTable));
        TrapTable t8(shape::GameVTable(cTSUICollegeMajorInfo::kOriginalFaceVTable));
        t0.Trap(0, reinterpret_cast<void *>(&Trap8));
        t0.Trap(3, reinterpret_cast<void *>(&Trap4));
        t8.Trap(3, reinterpret_cast<void *>(&Trap4));
        t8.Trap(4, reinterpret_cast<void *>(&Trap4));
        t8.Trap(9, reinterpret_cast<void *>(&Trap0));
        t8.Trap(10, reinterpret_cast<void *>(&Trap12));
        t8.Trap(12, reinterpret_cast<void *>(&Trap8));
        shape::VTableAt(buf, 0) = t0.slots;
        shape::VTableAt(buf, 8) = t8.slots;

        auto *self = reinterpret_cast<cTSUICollegeMajorInfo *>(buf);
        auto *face = static_cast<cITSUICollegeMajorInfo *>(self);
        ResetTrapHits();
        CallSlot<CountFn>(buf, 8, 9)(face);
        CheckEqU32(ctx, "major.adapter.trapControl", 1, gTrapHits);
        ResetTrapHits();
        void *out = nullptr;
        cTSUICollegeMajorInfoAdapters::QueryInterface(self, nullptr, kIidUnknown, &out);
        cTSUICollegeMajorInfoAdapters::LoadFromObject(face, nullptr, nullptr);
        cTSUICollegeMajorInfoAdapters::AddCourse(face, nullptr, nullptr);
        cTSUICollegeMajorInfoAdapters::GetCourseCount(face, nullptr);
        cRZString tmp;
        cGZPersistResourceKey k{};
        cTSUICollegeMajorInfoAdapters::GetCourse(face, nullptr, 0, &tmp, &k);
        uint32_t sk = 0;
        cTSUICollegeMajorInfoAdapters::GetSkill(face, nullptr, 0, &sk);
        CheckEqU32(ctx, "major.adapter.traps", 0, gTrapHits);
        cTSUICollegeMajorInfoAdapters::DeletingDestruct(self, nullptr, 0);
        CheckEqU32(ctx, "major.adapter.trapsAfterDel", 0, gTrapHits);
    }
}

// ---- Test 2: cTSUIPhoneBookEntryNeighbor ----

DIFF_TEST(ui_u10c_PhoneBookEntryNeighbor, 0x7c10f0)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using GetU32Fn = uint32_t(__thiscall *)(void *);
    using GetI32Fn = int32_t(__thiscall *)(void *);
    using GetBoolFn = bool(__thiscall *)(void *);
    using GetStrFn = const cIGZString *(__thiscall *)(void *);
    using SetU32Fn = void(__thiscall *)(void *, uint32_t);
    using SetI32Fn = void(__thiscall *)(void *, int32_t);
    using SetBoolFn = void(__thiscall *)(void *, uint32_t);
    using SetStrFn = cIGZString *(__thiscall *)(void *, const cIGZString *);
    using CmpFn = int8_t(__thiscall *)(void *, void *);

    auto origCtor = GameFunction<CtorFn>(0x7c0c6a);
    auto origDtor = GameFunction<DtorFn>(0x7c0e82);
    auto origDel = GameFunction<DelDtorFn>(0x7c1052);
    auto origQi = GameFunction<QiFn>(0x7c174f);
    auto origQiThunk = GameFunction<QiFn>(0x7c178c);

    // 1. Constructor on random-filled memory (every byte must match after normalizing vtables).
    {
        std::mt19937 rng(0x10c02);
        alignas(8) uint8_t bufOrig[cTSUIPhoneBookEntryNeighbor::kSize];
        alignas(8) uint8_t bufOurs[cTSUIPhoneBookEntryNeighbor::kSize];
        FillRandom(bufOrig, sizeof(bufOrig), rng);
        std::memcpy(bufOurs, bufOrig, sizeof(bufOrig));

        origCtor(bufOrig);
        auto *ours = ::new (bufOurs) cTSUIPhoneBookEntryNeighbor();
        CheckEqU32(ctx, "phone.ctor.ref", shape::Word(bufOrig, 4), shape::Word(bufOurs, 4));
        for (uint32_t off = 0x8c; off < cTSUIPhoneBookEntryNeighbor::kSize; off += 4) {
            CheckEqU32(ctx, "phone.ctor.tail", shape::Word(bufOrig, off), shape::Word(bufOurs, off));
        }
        origDtor(bufOrig);
        ours->~cTSUIPhoneBookEntryNeighbor();
    }

    // 2. QueryInterface on both faces (+0 and +8).
    {
        const uint32_t riids[] = {cITSUIPhoneBookEntryNeighbor::kIid, kIidUnknown, 0x11223344u};
        for (uint32_t riid : riids) {
            for (int nullOut = 0; nullOut < 2; ++nullOut) {
                for (int face = 0; face < 2; ++face) {
                    alignas(8) uint8_t bufOrig[cTSUIPhoneBookEntryNeighbor::kSize]{};
                    alignas(8) uint8_t bufOurs[cTSUIPhoneBookEntryNeighbor::kSize]{};
                    origCtor(bufOrig);
                    auto *ours = ::new (bufOurs) cTSUIPhoneBookEntryNeighbor();
                    void *sentinel = reinterpret_cast<void *>(0x87654321u);
                    void *outOrig = sentinel, *outOurs = sentinel;
                    bool rOrig = (face == 0 ? origQi : origQiThunk)(bufOrig + (face ? 8 : 0), riid,
                                                                    nullOut ? nullptr : &outOrig);
                    bool rOurs = CallSlot<QiFn>(ours, face ? 8 : 0, 0)(
                        bufOurs + (face ? 8 : 0), riid, nullOut ? nullptr : &outOurs);
                    CheckEqBool(ctx, "phone.qi.ret", rOrig, rOurs);
                    CheckEqU32(ctx, "phone.qi.ref", shape::Word(bufOrig, 4), shape::Word(bufOurs, 4));
                    if (!nullOut) {
                        uint32_t offOrig = rOrig ? (shape::P(outOrig) - shape::P(bufOrig)) : 0xdead;
                        uint32_t offOurs = rOurs ? (shape::P(outOurs) - shape::P(bufOurs)) : 0xdead;
                        CheckEqU32(ctx, "phone.qi.off", offOrig, offOurs);
                        if (!rOrig) CheckEqU32(ctx, "phone.qi.untouched", shape::P(outOrig), shape::P(outOurs));
                    }
                    origDtor(bufOrig);
                    ours->~cTSUIPhoneBookEntryNeighbor();
                }
            }
        }
    }

    // 3. Every getter/setter slot (strings: SSO + heap; bools: 0/1/junk upper bits; signed ints).
    {
        alignas(8) uint8_t bufOrig[cTSUIPhoneBookEntryNeighbor::kSize]{};
        alignas(8) uint8_t bufOurs[cTSUIPhoneBookEntryNeighbor::kSize]{};
        origCtor(bufOrig);
        ::new (bufOurs) cTSUIPhoneBookEntryNeighbor();

        const uint32_t origSlotRva[] = {
            0,        0,        0,        0x231570, 0x22fa70, 0x18ea60, 0x2441e0, 0x474200, 0x475c90, 0x6208de,
            0x7c16f3, 0x7c16fa, 0x7c16ec, 0x24bda0, 0x24bde0, 0x230ed0, 0x230b00, 0x6f741a, 0x7bedde, 0x7bedd6,
            0x7c181c, 0x7c1bd0, 0x7c1bc3, 0x7c1bdd, 0x7c1bb6, 0x479930, 0x7c180f, 0x7be33f, 0x7c10f0, 0x7c10ad,
        };

        auto checkU32Pair = [&](unsigned getSlot, unsigned setSlot, uint32_t val) {
            GameFunction<SetU32Fn>(origSlotRva[setSlot])(bufOrig + 8, val);
            CallSlot<SetU32Fn>(bufOurs, 8, setSlot)(bufOurs + 8, val);
            uint32_t r0 = GameFunction<GetU32Fn>(origSlotRva[getSlot])(bufOrig + 8);
            uint32_t r1 = CallSlot<GetU32Fn>(bufOurs, 8, getSlot)(bufOurs + 8);
            CheckEqU32(ctx, "phone.u32", r0, r1);
        };
        checkU32Pair(3, 15, 0x12345678u);
        checkU32Pair(4, 16, 0x9abcdef0u);

        auto checkI32Pair = [&](unsigned getSlot, unsigned setSlot, int32_t val) {
            GameFunction<SetI32Fn>(origSlotRva[setSlot])(bufOrig + 8, val);
            CallSlot<SetI32Fn>(bufOurs, 8, setSlot)(bufOurs + 8, val);
            int32_t r0 = GameFunction<GetI32Fn>(origSlotRva[getSlot])(bufOrig + 8);
            int32_t r1 = CallSlot<GetI32Fn>(bufOurs, 8, getSlot)(bufOurs + 8);
            CheckEqI32(ctx, "phone.i32", r0, r1);
        };
        checkI32Pair(13, 25, -42);
        checkI32Pair(14, 26, (std::numeric_limits<int32_t>::min)());
        checkI32Pair(13, 25, (std::numeric_limits<int32_t>::max)());

        const uint32_t boolVals[] = {0x00000000u, 0x00000001u, 0xdead0001u, 0xdead0000u};
        for (uint32_t bv : boolVals) {
            for (unsigned i = 0; i < 4; ++i) {
                GameFunction<SetBoolFn>(origSlotRva[21 + i])(bufOrig + 8, bv);
                CallSlot<SetBoolFn>(bufOurs, 8, 21 + i)(bufOurs + 8, bv);
                bool r0 = GameFunction<GetBoolFn>(origSlotRva[9 + i])(bufOrig + 8);
                bool r1 = CallSlot<GetBoolFn>(bufOurs, 8, 9 + i)(bufOurs + 8);
                CheckEqBool(ctx, "phone.bool", r0, r1);
            }
        }

        const char *strs[] = {"A", "LongStringThatExceedsSmallStringOptimizationThreshold_999"};
        for (const char *s : strs) {
            cRZString val(s);
            for (unsigned i = 0; i < 4; ++i) {
                cIGZString *r0 = GameFunction<SetStrFn>(origSlotRva[17 + i])(bufOrig + 8, &val);
                cIGZString *r1 = CallSlot<SetStrFn>(bufOurs, 8, 17 + i)(bufOurs + 8, &val);
                CheckEqU32(ctx, "phone.str.retOff", shape::P(r0) - shape::P(bufOrig), shape::P(r1) - shape::P(bufOurs));
                const cIGZString *g0 = GameFunction<GetStrFn>(origSlotRva[5 + i])(bufOrig + 8);
                const cIGZString *g1 = CallSlot<GetStrFn>(bufOurs, 8, 5 + i)(bufOurs + 8);
                CheckEqStr(ctx, "phone.str.val", g0->ToChar(), g1->ToChar());
            }
        }

        origDtor(bufOrig);
        reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(bufOurs)->~cTSUIPhoneBookEntryNeighbor();
    }

    // 4. Comparators (slots 27, 28, 29): null, all flag combos, score ordering, varying repeated reads, tie-breaks.
    {
        auto runCmp = [&](bool oursSide, unsigned slot, bool nullOther, bool eSelf, bool fSelf, bool eOther,
                          bool fOther, int32_t relSelf, int32_t relOther, bool varyRel, int32_t sortSelf,
                          int32_t sortOther, bool varySort, const char *myLast, const char *myFirst,
                          const char *otLast, const char *otFirst, int8_t &outRet) {
            gLog.clear();
            alignas(8) uint8_t buf[cTSUIPhoneBookEntryNeighbor::kSize]{};
            if (oursSide) {
                auto *o = ::new (buf) cTSUIPhoneBookEntryNeighbor();
                o->mFirstName = myFirst;
                o->mLastName = myLast;
                o->mUnidentified8E = eSelf;
                o->mUnidentified8F = fSelf;
                o->mRelationshipScore = relSelf;
                o->mSortValue = sortSelf;
            } else {
                origCtor(buf);
                auto *origObj = reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(buf);
                origObj->mFirstName = myFirst;
                origObj->mLastName = myLast;
                origObj->mUnidentified8E = eSelf;
                origObj->mUnidentified8F = fSelf;
                origObj->mRelationshipScore = relSelf;
                origObj->mSortValue = sortSelf;
            }

            FakePhoneEntry other;
            other.firstName = otFirst;
            other.lastName = otLast;
            other.flag8E = eOther;
            other.flag8F = fOther;
            other.relScore = relOther;
            other.relScore2 = relSelf + 100;
            other.varyRelScore = varyRel;
            other.sortVal = sortOther;
            other.sortVal2 = sortSelf + 100;
            other.varySortVal = varySort;

            void *arg = nullOther ? nullptr : &other;
            auto *face = FacePtr<cITSUIPhoneBookEntryNeighbor, cTSUIPhoneBookEntryNeighbor>(buf);
            if (oursSide) {
                outRet = CallSlot<CmpFn>(buf, 8, slot)(face, arg);
                reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(buf)->~cTSUIPhoneBookEntryNeighbor();
            } else {
                uint32_t rva = (slot == 27) ? 0x7be33f : (slot == 28 ? 0x7c10f0 : 0x7c10ad);
                outRet = GameFunction<CmpFn>(rva)(face, arg);
                origDtor(buf);
            }
            return gLog;
        };

        // Null checks for all 3 comparators.
        for (unsigned slot : {27u, 28u, 29u}) {
            int8_t r0 = 0, r1 = 0;
            auto l0 = runCmp(false, slot, true, false, false, false, false, 0, 0, false, 0, 0, false, "B", "A", "B", "A", r0);
            auto l1 = runCmp(true, slot, true, false, false, false, false, 0, 0, false, 0, 0, false, "B", "A", "B", "A", r1);
            CheckEqI32(ctx, "phone.cmp.null", r0, r1);
            CheckLogs(ctx, "phone.cmp.null.log", l0, l1);
        }

        // CompareByName: last <, last >, last== (case-insensitive) + first < / > / ==.
        const struct {
            const char *ml, *mf, *ol, *of;
        } names[] = {
            {"Alpha", "Bob", "Beta", "Bob"},
            {"Beta", "Bob", "Alpha", "Bob"},
            {"alpha", "Aaron", "ALPHA", "Zed"},
            {"alpha", "Zed", "ALPHA", "Aaron"},
            {"alpha", "bob", "ALPHA", "BOB"},
        };
        for (const auto &tc : names) {
            int8_t r0 = 0, r1 = 0;
            auto l0 = runCmp(false, 27, false, false, false, false, false, 0, 0, false, 0, 0, false, tc.ml, tc.mf,
                             tc.ol, tc.of, r0);
            auto l1 = runCmp(true, 27, false, false, false, false, false, 0, 0, false, 0, 0, false, tc.ml, tc.mf,
                             tc.ol, tc.of, r1);
            CheckEqI32(ctx, "phone.cmpName", r0, r1);
            CheckLogs(ctx, "phone.cmpName.log", l0, l1);
        }

        // CompareByRelationship: all flag combos (e, f) x (oe, of) + score <, >, == + varying 2nd read.
        for (int selfMask = 0; selfMask < 4; ++selfMask) {
            for (int othMask = 0; othMask < 4; ++othMask) {
                int8_t r0 = 0, r1 = 0;
                auto l0 = runCmp(false, 28, false, (selfMask & 1) != 0, (selfMask & 2) != 0, (othMask & 1) != 0,
                                 (othMask & 2) != 0, 10, 10, false, 0, 0, false, "Smith", "Amy", "Smith", "Ben", r0);
                auto l1 = runCmp(true, 28, false, (selfMask & 1) != 0, (selfMask & 2) != 0, (othMask & 1) != 0,
                                 (othMask & 2) != 0, 10, 10, false, 0, 0, false, "Smith", "Amy", "Smith", "Ben", r1);
                CheckEqI32(ctx, "phone.cmpRel.flags", r0, r1);
                CheckLogs(ctx, "phone.cmpRel.flags.log", l0, l1);
            }
        }
        const int32_t scores[][2] = {{-5, 10}, {10, -5}, {7, 7}};
        for (const auto &sc : scores) {
            for (int vary = 0; vary < 2; ++vary) {
                int8_t r0 = 0, r1 = 0;
                auto l0 = runCmp(false, 28, false, false, false, false, false, sc[0], sc[1], vary != 0, 0, 0, false,
                                 "Doe", "Jane", "Doe", "John", r0);
                auto l1 = runCmp(true, 28, false, false, false, false, false, sc[0], sc[1], vary != 0, 0, 0, false,
                                 "Doe", "Jane", "Doe", "John", r1);
                CheckEqI32(ctx, "phone.cmpRel.score", r0, r1);
                CheckLogs(ctx, "phone.cmpRel.score.log", l0, l1);

                auto l2 = runCmp(false, 29, false, false, false, false, false, 0, 0, false, sc[0], sc[1], vary != 0,
                                 "Doe", "Jane", "Doe", "John", r0);
                auto l3 = runCmp(true, 29, false, false, false, false, false, 0, 0, false, sc[0], sc[1], vary != 0,
                                 "Doe", "Jane", "Doe", "John", r1);
                CheckEqI32(ctx, "phone.cmpSort.score", r0, r1);
                CheckLogs(ctx, "phone.cmpSort.score.log", l2, l3);
            }
        }
    }

    // 5. Populated 4-way lifetime test (flags=0 and flags=1): 0=orig->orig, 1=orig->adapter, 2=ours->ours, 3=ours->orig.
    for (int flags = 0; flags <= 1; ++flags) {
        for (int route = 0; route < 4; ++route) {
            difftest::AllocationCounter ac;
            difftest::FreeRecorder fr;
            alignas(8) uint8_t stackBuf[cTSUIPhoneBookEntryNeighbor::kSize]{};
            uint8_t *p = flags ? static_cast<uint8_t *>(::operator new(cTSUIPhoneBookEntryNeighbor::kSize)) : stackBuf;
            cTSUIPhoneBookEntryNeighbor *o = nullptr;
            if (route == 2 || route == 3) {
                o = ::new (p) cTSUIPhoneBookEntryNeighbor();
            } else {
                origCtor(p);
                o = reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(p);
            }
            o->mFirstName = "FirstNameLongHeapAllocationTest_01234";
            o->mLastName = "LastNameLongHeapAllocationTest_012345";
            o->mHouseholdName = "HouseholdLongHeapAllocationTest_01234";
            o->mExtraText = "ExtraTextLongHeapAllocationTest_01234";
            void *ret = nullptr;
            if (route == 0 || route == 3) {
                ret = origDel(p, static_cast<uint32_t>(flags));
            } else if (route == 1) {
                ret = cTSUIPhoneBookEntryNeighborAdapters::DeletingDestruct(
                    reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(p), nullptr, static_cast<uint32_t>(flags));
            } else {
                ret = CallSlot<DelDtorFn>(p, 0, 3)(p, static_cast<uint32_t>(flags));
            }
            CheckEqU32(ctx, "phone.del.ret", shape::P(p), shape::P(ret));
            CheckEqBool(ctx, "phone.del.freed", flags == 1, fr.Freed(p));
            CheckEqU32(ctx, "phone.del.leaks", 0, static_cast<uint32_t>(ac.Blocks()));
        }
    }

    // 6. Adapter trap test on original-built object.
    {
        alignas(8) uint8_t buf[cTSUIPhoneBookEntryNeighbor::kSize]{};
        origCtor(buf);
        TrapTable t0(shape::GameVTable(cTSUIPhoneBookEntryNeighbor::kOriginalVTable));
        TrapTable t8(shape::GameVTable(cTSUIPhoneBookEntryNeighbor::kOriginalFaceVTable));
        t0.Trap(0, reinterpret_cast<void *>(&Trap8));
        t0.Trap(3, reinterpret_cast<void *>(&Trap4));
        for (uint32_t s : {10u, 11u, 12u, 20u, 21u, 22u, 23u, 24u, 26u, 28u, 29u}) {
            t8.Trap(s, reinterpret_cast<void *>(&Trap4));
        }
        shape::VTableAt(buf, 0) = t0.slots;
        shape::VTableAt(buf, 8) = t8.slots;
        auto *self = reinterpret_cast<cTSUIPhoneBookEntryNeighbor *>(buf);
        auto *face = static_cast<cITSUIPhoneBookEntryNeighbor *>(self);
        cRZString tmp("abc");
        void *out = nullptr;
        ResetTrapHits();
        CallSlot<SetU32Fn>(buf, 8, 26)(face, 1u);
        CheckEqU32(ctx, "phone.adapter.trapControl", 1, gTrapHits);
        ResetTrapHits();
        cTSUIPhoneBookEntryNeighborAdapters::QueryInterface(self, nullptr, kIidUnknown, &out);
        cTSUIPhoneBookEntryNeighborAdapters::GetFlag8D(face, nullptr);
        cTSUIPhoneBookEntryNeighborAdapters::GetFlag8E(face, nullptr);
        cTSUIPhoneBookEntryNeighborAdapters::GetFlag8F(face, nullptr);
        cTSUIPhoneBookEntryNeighborAdapters::SetExtraText(face, nullptr, tmp);
        cTSUIPhoneBookEntryNeighborAdapters::SetFlag8C(face, nullptr, true);
        cTSUIPhoneBookEntryNeighborAdapters::SetFlag8D(face, nullptr, true);
        cTSUIPhoneBookEntryNeighborAdapters::SetFlag8E(face, nullptr, true);
        cTSUIPhoneBookEntryNeighborAdapters::SetFlag8F(face, nullptr, true);
        CheckEqU32(ctx, "phone.adapter.set8C", 1, self->mUnidentified8C ? 1u : 0u);
        CheckEqU32(ctx, "phone.adapter.set8D", 1, self->mUnidentified8D ? 1u : 0u);
        CheckEqU32(ctx, "phone.adapter.set8E", 1, self->mUnidentified8E ? 1u : 0u);
        CheckEqU32(ctx, "phone.adapter.set8F", 1, self->mUnidentified8F ? 1u : 0u);
        cTSUIPhoneBookEntryNeighborAdapters::SetSortValue(face, nullptr, 5);
        cTSUIPhoneBookEntryNeighborAdapters::CompareByRelationship(face, nullptr, nullptr);
        cTSUIPhoneBookEntryNeighborAdapters::CompareBySortValue(face, nullptr, nullptr);
        CheckEqU32(ctx, "phone.adapter.traps", 0, gTrapHits);
        cTSUIPhoneBookEntryNeighborAdapters::DeletingDestruct(self, nullptr, 0);
        CheckEqU32(ctx, "phone.adapter.trapsAfterDel", 0, gTrapHits);
    }
}

// ---- Test 3: cTSScriptedProgressDialog ----

DIFF_TEST(ui_u10c_ScriptedProgressDialog, 0x7c0268)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using LoadFn = bool(__thiscall *)(void *, uint32_t);
    using ShowFn = bool(__thiscall *)(void *, bool);
    using HideFn = bool(__thiscall *)(void *);
    using SetPropFn = bool(__thiscall *)(void *, uint32_t, uint32_t);
    using GetU32Fn = uint32_t(__thiscall *)(void *);

    auto origCtor = GameFunction<CtorFn>(0x7c00bc);
    auto origDtor = GameFunction<DtorFn>(0x7c0115);
    auto origDel = GameFunction<DelDtorFn>(0x7c0171);
    auto origQi = GameFunction<QiFn>(0x7c02f1);
    auto origQiThunk = GameFunction<QiFn>(0x7c0331);
    auto origLoad = GameFunction<LoadFn>(0x7c01fc);
    auto origShow = GameFunction<ShowFn>(0x7c0268);
    auto origHide = GameFunction<HideFn>(0x7c0193);
    auto origSetProp = GameFunction<SetPropFn>(0x7c033c);

    CellGuard fwGuard(kFrameworkCell, &NullFramework());
    CellGuard wmGuard(kWinMgrCell, nullptr);
    CellGuard tbGuard(kToolbarCell, nullptr);

    shape::StandIn loadStand(0xb41b50, &LoadUIScript, &StandLoadUIScript);
    shape::StandIn flagStand(0x9352d8, &SetChildFlagNotify, &StandSetChildFlagNotify);

    // 1. Constructor + getters (face +248 slots 3, 4 and primary +0 slot 173).
    {
        std::mt19937 rng(0x10c03);
        alignas(8) uint8_t bufOrig[cTSScriptedProgressDialog::kSize];
        alignas(8) uint8_t bufOurs[cTSScriptedProgressDialog::kSize];
        FillRandom(bufOrig, sizeof(bufOrig), rng);
        std::memcpy(bufOurs, bufOrig, sizeof(bufOrig));

        origCtor(bufOrig);
        auto *ours = ::new (bufOurs) cTSScriptedProgressDialog();
        for (uint32_t off = 0xfc; off < cTSScriptedProgressDialog::kSize; off += 4) {
            CheckEqU32(ctx, "prog.ctor.tail", shape::Word(bufOrig, off), shape::Word(bufOurs, off));
        }

        // Verify folded getters on both faces.
        shape::Word(bufOrig, 0);
        *reinterpret_cast<uint32_t *>(bufOrig + 0xfc) = 0x55aa1234u;
        *reinterpret_cast<uint32_t *>(bufOrig + 0x100) = 2u;
        ours->mScriptResId = 0x55aa1234u;
        ours->mStatus = 2u;
        CheckEqU32(ctx, "prog.getStatus", GameFunction<GetU32Fn>(0x46390)(bufOrig + 248),
                   CallSlot<GetU32Fn>(ours, 248, 3)(bufOurs + 248));
        CheckEqU32(ctx, "prog.getResId.face", GameFunction<GetU32Fn>(0x147a30)(bufOrig + 248),
                   CallSlot<GetU32Fn>(ours, 248, 4)(bufOurs + 248));
        CheckEqU32(ctx, "prog.getResId.pri", GameFunction<GetU32Fn>(0x255140)(bufOrig),
                   CallSlot<GetU32Fn>(ours, 0, 173)(bufOurs));

        origDtor(bufOrig);
        ours->~cTSScriptedProgressDialog();
    }

    // 2. QueryInterface on both faces (+0 and +248).
    {
        const uint32_t riids[] = {cITSScriptedProgressDialog::kIid, kIidWin, kIidMessageTarget, kIidUnknown, 0xbad0001u};
        for (uint32_t riid : riids) {
            for (int nullOut = 0; nullOut < 2; ++nullOut) {
                for (int face = 0; face < 2; ++face) {
                    alignas(8) uint8_t bufOrig[cTSScriptedProgressDialog::kSize]{};
                    alignas(8) uint8_t bufOurs[cTSScriptedProgressDialog::kSize]{};
                    origCtor(bufOrig);
                    auto *ours = ::new (bufOurs) cTSScriptedProgressDialog();
                    void *sentinel = reinterpret_cast<void *>(0x44445555u);
                    void *outOrig = sentinel, *outOurs = sentinel;
                    bool rOrig = (face == 0 ? origQi : origQiThunk)(bufOrig + (face ? 248 : 0), riid,
                                                                    nullOut ? nullptr : &outOrig);
                    bool rOurs = CallSlot<QiFn>(ours, face ? 248 : 0, 0)(
                        bufOurs + (face ? 248 : 0), riid, nullOut ? nullptr : &outOurs);
                    CheckEqBool(ctx, "prog.qi.ret", rOrig, rOurs);
                    CheckEqU32(ctx, "prog.qi.ref", shape::Word(bufOrig, 0x0c), shape::Word(bufOurs, 0x0c));
                    if (!nullOut) {
                        uint32_t offOrig = rOrig ? (shape::P(outOrig) - shape::P(bufOrig)) : 0xdead;
                        uint32_t offOurs = rOurs ? (shape::P(outOurs) - shape::P(bufOurs)) : 0xdead;
                        CheckEqU32(ctx, "prog.qi.off", offOrig, offOurs);
                        if (!rOrig) CheckEqU32(ctx, "prog.qi.untouched", shape::P(outOrig), shape::P(outOurs));
                    }
                    origDtor(bufOrig);
                    ours->~cTSScriptedProgressDialog();
                }
            }
        }
    }

    // 3. Load: with and without existing control set, success vs failure.
    for (int hadCtrl = 0; hadCtrl < 2; ++hadCtrl) {
        for (int loadOk = 0; loadOk < 2; ++loadOk) {
            auto runLoad = [&](bool oursSide, bool &retOut, uint32_t &statusOut, uint32_t &resIdOut, bool &ctrlSetOut) {
                gLog.clear();
                alignas(8) uint8_t buf[cTSScriptedProgressDialog::kSize]{};
                if (oursSide) {
                    ::new (buf) cTSScriptedProgressDialog();
                } else {
                    origCtor(buf);
                }
                void *origVtCopy[174];
                std::memcpy(origVtCopy, shape::VTableAt(buf, 0), sizeof(origVtCopy));
                origVtCopy[73] = reinterpret_cast<void *>(&FakeProgFitToChildren);
                origVtCopy[85] = reinterpret_cast<void *>(&FakeProgHide);
                shape::VTableAt(buf, 0) = origVtCopy;

                FakeRefObj oldCtrl("oldCtrl");
                FakeRefObj newCtrl("newCtrl");
                auto *dlg = reinterpret_cast<cTSScriptedProgressDialog *>(buf);
                if (hadCtrl) SetFieldPtr(dlg, offsetof(cTSScriptedProgressDialog, mControlSet), &oldCtrl);
                gProgExpectedSelf = buf;
                gStandLoadResult = (loadOk != 0);
                gStandLoadOutObj = loadOk ? &newCtrl : nullptr;

                retOut = oursSide ? dlg->Load(0x1234abcd) : origLoad(buf, 0x1234abcd);
                statusOut = dlg->mStatus;
                resIdOut = dlg->mScriptResId;
                ctrlSetOut = (dlg->mControlSet != nullptr);

                // Restore real vtable before teardown so deleting works cleanly.
                if (oursSide) {
                    RestoreOwnVTable(buf, cTSScriptedProgressDialog::OwnVTable());
                    dlg->~cTSScriptedProgressDialog();
                } else {
                    shape::VTableAt(buf, 0) = shape::GameVTable(cTSScriptedProgressDialog::kOriginalVTable);
                    origDtor(buf);
                }
                return gLog;
            };
            bool r0 = false, r1 = false, c0 = false, c1 = false;
            uint32_t s0 = 0, s1 = 0, id0 = 0, id1 = 0;
            auto l0 = runLoad(false, r0, s0, id0, c0);
            auto l1 = runLoad(true, r1, s1, id1, c1);
            CheckEqBool(ctx, "prog.load.ret", r0, r1);
            CheckEqU32(ctx, "prog.load.status", s0, s1);
            CheckEqU32(ctx, "prog.load.resId", id0, id1);
            CheckEqBool(ctx, "prog.load.ctrl", c0, c1);
            CheckLogs(ctx, "prog.load.log", l0, l1);
        }
    }

    // 4. Show + HideDialog + SetChildProperty matrix.
    for (uint32_t initStatus = 0; initStatus <= 2; ++initStatus) {
        for (int pauseArg = 0; pauseArg < 2; ++pauseArg) {
            for (int hasTb = 0; hasTb < 2; ++hasTb) {
                for (int hasMain = 0; hasMain < 2; ++hasMain) {
                    for (int hasParent = 0; hasParent < 2; ++hasParent) {
                        auto runShowHide = [&](bool oursSide, bool &showRet, bool &hideRet, uint32_t &stAfterShow,
                                               uint32_t &stAfterHide, uint8_t &pausedAfterShow,
                                               uint8_t &pausedAfterHide) {
                            gLog.clear();
                            FakeToolbar tb;
                            CellGuard tbg(kToolbarCell, hasTb ? &tb : nullptr);
                            alignas(8) uint8_t buf[cTSScriptedProgressDialog::kSize]{};
                            if (oursSide) {
                                ::new (buf) cTSScriptedProgressDialog();
                            } else {
                                origCtor(buf);
                            }
                            void *vt0Copy[174];
                            std::memcpy(vt0Copy, shape::VTableAt(buf, 0), sizeof(vt0Copy));
                            vt0Copy[10] = reinterpret_cast<void *>(&FakeProgGetMainWin);
                            vt0Copy[11] = reinterpret_cast<void *>(&FakeProgGetParent);
                            vt0Copy[70] = reinterpret_cast<void *>(&FakeProgPlaceRelativeTo);
                            vt0Copy[84] = reinterpret_cast<void *>(&FakeProgSetVisible);
                            vt0Copy[85] = reinterpret_cast<void *>(&FakeProgHide);
                            shape::VTableAt(buf, 0) = vt0Copy;

                            FakeDlgWin mainWin("main");
                            FakeDlgWin parentWin("parent");
                            mainWin.expectedChild = buf;
                            parentWin.expectedChild = buf;
                            FakeProgressWinState st{};
                            st.mainWin = hasMain ? &mainWin : nullptr;
                            st.parentWin = hasParent ? &parentWin : nullptr;
                            gProgState = &st;
                            gProgExpectedSelf = buf;
                            auto *dlg = reinterpret_cast<cTSScriptedProgressDialog *>(buf);
                            auto *face = static_cast<cITSScriptedProgressDialog *>(dlg);
                            dlg->mStatus = initStatus;

                            showRet = oursSide ? CallSlot<ShowFn>(buf, 248, 5)(face, pauseArg != 0)
                                               : origShow(face, pauseArg != 0);
                            stAfterShow = dlg->mStatus;
                            pausedAfterShow = dlg->mPausedGame ? 1 : 0;

                            hideRet = oursSide ? CallSlot<HideFn>(buf, 248, 6)(face) : origHide(face);
                            stAfterHide = dlg->mStatus;
                            pausedAfterHide = dlg->mPausedGame ? 1 : 0;

                            if (oursSide) {
                                for (const uint32_t value : {0x77u, 0u})
                                    Log(CallSlot<SetPropFn>(buf, 248, 7)(face, 0x33u, value) ? "set" : "no such child");
                                RestoreOwnVTable(buf, cTSScriptedProgressDialog::OwnVTable());
                                dlg->~cTSScriptedProgressDialog();
                            } else {
                                for (const uint32_t value : {0x77u, 0u}) Log(origSetProp(face, 0x33u, value) ? "set" : "no such child");
                                shape::VTableAt(buf, 0) = shape::GameVTable(cTSScriptedProgressDialog::kOriginalVTable);
                                origDtor(buf);
                            }
                            return gLog;
                        };
                        bool sr0 = false, sr1 = false, hr0 = false, hr1 = false;
                        uint32_t sas0 = 0, sas1 = 0, sah0 = 0, sah1 = 0;
                        uint8_t pas0 = 0, pas1 = 0, pah0 = 0, pah1 = 0;
                        auto l0 = runShowHide(false, sr0, hr0, sas0, sah0, pas0, pah0);
                        auto l1 = runShowHide(true, sr1, hr1, sas1, sah1, pas1, pah1);
                        CheckEqBool(ctx, "prog.show.ret", sr0, sr1);
                        CheckEqBool(ctx, "prog.hide.ret", hr0, hr1);
                        CheckEqU32(ctx, "prog.show.status", sas0, sas1);
                        CheckEqU32(ctx, "prog.hide.status", sah0, sah1);
                        CheckEqU32(ctx, "prog.show.paused", pas0, pas1);
                        CheckEqU32(ctx, "prog.hide.paused", pah0, pah1);
                        CheckLogs(ctx, "prog.showHide.log", l0, l1);
                    }
                }
            }
        }
    }

    // 5. Populated 4-way deleting destructor (flags=0 and flags=1, populated mControlSet): Release log + leak check.
    //    0=orig->orig, 1=orig->adapter, 2=ours->ours vtable, 3=ours->orig.
    for (int flags = 0; flags <= 1; ++flags) {
        std::vector<std::string> logs[4];
        for (int route = 0; route < 4; ++route) {
            gLog.clear();
            gLogEnabled = true;
            FakeRefObj ctrl("ctrl");
            difftest::FreeRecorder fr;
            alignas(8) uint8_t stackBuf[cTSScriptedProgressDialog::kSize]{};
            uint8_t *p = flags ? static_cast<uint8_t *>(::operator new(cTSScriptedProgressDialog::kSize)) : stackBuf;
            if (route == 2 || route == 3) {
                ::new (p) cTSScriptedProgressDialog();
            } else {
                origCtor(p);
            }
            SetFieldPtr(p, offsetof(cTSScriptedProgressDialog, mControlSet), &ctrl);
            void *ret = nullptr;
            if (route == 0 || route == 3) {
                ret = origDel(p, static_cast<uint32_t>(flags));
            } else if (route == 1) {
                ret = cTSScriptedProgressDialogAdapters::DeletingDestruct(
                    reinterpret_cast<cTSScriptedProgressDialog *>(p), nullptr, static_cast<uint32_t>(flags));
            } else {
                ret = CallSlot<DelDtorFn>(p, 0, 170)(p, static_cast<uint32_t>(flags));
            }
            CheckEqU32(ctx, "prog.del.ret", shape::P(p), shape::P(ret));
            CheckEqBool(ctx, "prog.del.freed", flags == 1, fr.Freed(p));
            CheckEqU32(ctx, "prog.del.ctrlRefs", 0, ctrl.refs);
            logs[route] = gLog;
        }
        CheckLogs(ctx, "prog.del.origVsAdapter", logs[0], logs[1]);
        CheckLogs(ctx, "prog.del.origVsVtable", logs[0], logs[2]);
        CheckLogs(ctx, "prog.del.origVsOursToOrig", logs[0], logs[3]);

        for (int route = 0; route < 4; ++route) {
            gLogEnabled = false;
            FakeRefObj ctrl("ctrl");
            difftest::AllocationCounter ac;
            difftest::FreeRecorder fr;
            alignas(8) uint8_t stackBuf[cTSScriptedProgressDialog::kSize]{};
            uint8_t *p = flags ? static_cast<uint8_t *>(::operator new(cTSScriptedProgressDialog::kSize)) : stackBuf;
            if (route == 2 || route == 3) {
                ::new (p) cTSScriptedProgressDialog();
            } else {
                origCtor(p);
            }
            SetFieldPtr(p, offsetof(cTSScriptedProgressDialog, mControlSet), &ctrl);
            void *ret = nullptr;
            if (route == 0 || route == 3) {
                ret = origDel(p, static_cast<uint32_t>(flags));
            } else if (route == 1) {
                ret = cTSScriptedProgressDialogAdapters::DeletingDestruct(
                    reinterpret_cast<cTSScriptedProgressDialog *>(p), nullptr, static_cast<uint32_t>(flags));
            } else {
                ret = CallSlot<DelDtorFn>(p, 0, 170)(p, static_cast<uint32_t>(flags));
            }
            CheckEqU32(ctx, "prog.del.leak.ret", shape::P(p), shape::P(ret));
            CheckEqBool(ctx, "prog.del.leak.freed", flags == 1, fr.Freed(p));
            CheckEqU32(ctx, "prog.del.leaks", 0, static_cast<uint32_t>(ac.Blocks()));
            gLogEnabled = true;
        }
    }

    // 6. Adapter trap test on original-built object.
    {
        alignas(8) uint8_t buf[cTSScriptedProgressDialog::kSize]{};
        origCtor(buf);
        TrapTable t0(shape::GameVTable(cTSScriptedProgressDialog::kOriginalVTable));
        TrapTable t248(shape::GameVTable(cTSScriptedProgressDialog::kOriginalFaceVTable));
        t0.Trap(0, reinterpret_cast<void *>(&Trap8));
        t0.Trap(170, reinterpret_cast<void *>(&Trap4));
        t248.Trap(5, reinterpret_cast<void *>(&Trap4));
        t248.Trap(6, reinterpret_cast<void *>(&Trap0));
        t248.Trap(7, reinterpret_cast<void *>(&Trap8));
        shape::VTableAt(buf, 0) = t0.slots;
        shape::VTableAt(buf, 248) = t248.slots;
        auto *self = reinterpret_cast<cTSScriptedProgressDialog *>(buf);
        auto *face = static_cast<cITSScriptedProgressDialog *>(self);
        void *out = nullptr;
        gProgExpectedSelf = buf;
        gStandLoadResult = false;
        gStandLoadOutObj = nullptr;
        ResetTrapHits();
        CallSlot<HideFn>(buf, 248, 6)(face);
        CheckEqU32(ctx, "prog.adapter.trapControl", 1, gTrapHits);
        ResetTrapHits();
        cTSScriptedProgressDialogAdapters::QueryInterface(self, nullptr, kIidUnknown, &out);
        cTSScriptedProgressDialogAdapters::Load(self, nullptr, 1);
        cTSScriptedProgressDialogAdapters::Show(face, nullptr, false);
        cTSScriptedProgressDialogAdapters::HideDialog(face, nullptr);
        cTSScriptedProgressDialogAdapters::SetChildProperty(face, nullptr, 1, 2);
        CheckEqU32(ctx, "prog.adapter.traps", 0, gTrapHits);
        cTSScriptedProgressDialogAdapters::DeletingDestruct(self, nullptr, 0);
        CheckEqU32(ctx, "prog.adapter.trapsAfterDel", 0, gTrapHits);
    }
}

// ---- Test 4: cTSWinZoomConePyramid ----

DIFF_TEST(ui_u10c_ZoomConePyramid, 0x7b5d76)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DtorFn = void(__thiscall *)(void *);
    using DelDtorFn = void *(__thiscall *)(void *, uint32_t);
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using DrawFn = bool(__thiscall *)(void *);

    auto origCtor = GameFunction<CtorFn>(0x7b29ae);
    auto origDtor = GameFunction<DtorFn>(0x7b2b7e);
    auto origDel = GameFunction<DelDtorFn>(0x7b2bca);
    auto origQi = GameFunction<QiFn>(0x7b6f3b);
    auto origDraw = GameFunction<DrawFn>(0x7b5d76);

    CellGuard fwGuard(kFrameworkCell, &NullFramework());
    CellGuard wmGuard(kWinMgrCell, nullptr);

    // 1. Constructor on random-filled memory.
    {
        std::mt19937 rng(0x10c04);
        alignas(8) uint8_t bufOrig[cTSWinZoomConePyramid::kSize];
        alignas(8) uint8_t bufOurs[cTSWinZoomConePyramid::kSize];
        FillRandom(bufOrig, sizeof(bufOrig), rng);
        std::memcpy(bufOurs, bufOrig, sizeof(bufOrig));

        origCtor(bufOrig);
        auto *ours = ::new (bufOurs) cTSWinZoomConePyramid();
        for (uint32_t off = 0xf8; off < cTSWinZoomConePyramid::kSize; off += 4) {
            CheckEqU32(ctx, "cone.ctor.tail", shape::Word(bufOrig, off), shape::Word(bufOurs, off));
        }
        origDtor(bufOrig);
        ours->~cTSWinZoomConePyramid();
    }

    // 2. QueryInterface (own IID, base IIDs, unknown IID; skip null out for own IID since 0x7b6f3b dereferences it).
    {
        const uint32_t riids[] = {cTSWinZoomConePyramid::kIid, kIidUnknown, kIidWin, kIidMessageTarget, 0x99887766u};
        for (uint32_t riid : riids) {
            alignas(8) uint8_t bufOrig[cTSWinZoomConePyramid::kSize]{};
            alignas(8) uint8_t bufOurs[cTSWinZoomConePyramid::kSize]{};
            origCtor(bufOrig);
            auto *ours = ::new (bufOurs) cTSWinZoomConePyramid();
            void *sentinel = reinterpret_cast<void *>(0x55667788u);
            void *outOrig = sentinel, *outOurs = sentinel;
            bool rOrig = origQi(bufOrig, riid, &outOrig);
            bool rOurs = CallSlot<QiFn>(ours, 0, 0)(bufOurs, riid, &outOurs);
            CheckEqBool(ctx, "cone.qi.ret", rOrig, rOurs);
            CheckEqU32(ctx, "cone.qi.ref", shape::Word(bufOrig, 0x0c), shape::Word(bufOurs, 0x0c));
            uint32_t offOrig = rOrig ? (shape::P(outOrig) - shape::P(bufOrig)) : 0xdead;
            uint32_t offOurs = rOurs ? (shape::P(outOurs) - shape::P(bufOurs)) : 0xdead;
            CheckEqU32(ctx, "cone.qi.off", offOrig, offOurs);
            if (!rOrig) CheckEqU32(ctx, "cone.qi.untouched", shape::P(outOrig), shape::P(outOurs));
            origDtor(bufOrig);
            ours->~cTSWinZoomConePyramid();
        }
    }

    // 3. Draw (vf101): cover width<height, height<width, halfDim<radius, halfDim>=radius, apex in all quadrants,
    // wrap-around hull transitions, degenerate zero-radius rect, and custom tag colors.
    struct Case {
        const char *name;
        float ax, ay, l, t, r, b, rad;
        uint32_t tag;
    };
    const Case cases[] = {
        {"wide_top", 200.0f, -50.0f, 100.0f, 100.0f, 300.0f, 180.0f, 12.0f, 0xcc112233u},
        {"tall_left", -40.0f, 160.0f, 50.0f, 60.0f, 130.0f, 260.0f, 60.0f, 0xff445566u},
        {"diag_br", 420.0f, 340.0f, 100.0f, 100.0f, 220.0f, 200.0f, 8.0f, 0x80aabbccu},
        {"diag_bl", 20.0f, 310.0f, 100.0f, 100.0f, 240.0f, 240.0f, 20.0f, 0x7fffffffu},
        {"inside", 150.0f, 150.0f, 100.0f, 100.0f, 200.0f, 200.0f, 10.0f, 0xff010203u},
        {"degenerate", 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 10.0f, 0.0f, 0xff000000u},
        {"zero_rad_wrap", 250.0f, 150.0f, 100.0f, 100.0f, 200.0f, 200.0f, 0.0f, 0xffe0d0c0u},
    };
    for (const auto &tc : cases) {
        auto runDraw = [&](bool oursSide, bool &retOut) {
            DrawLog log;
            gActiveDrawLog = &log;
            gFakePyramidTag = tc.tag;
            FakeDrawContext dc;

            alignas(8) uint8_t buf[cTSWinZoomConePyramid::kSize]{};
            if (oursSide) {
                ::new (buf) cTSWinZoomConePyramid();
            } else {
                origCtor(buf);
            }
            void *vtCopy[173];
            std::memcpy(vtCopy, shape::VTableAt(buf, 0), sizeof(vtCopy));
            vtCopy[125] = reinterpret_cast<void *>(&FakePyramidGetTag);
            shape::VTableAt(buf, 0) = vtCopy;

            auto *cone = reinterpret_cast<cTSWinZoomConePyramid *>(buf);
            SetFieldPtr(cone, offsetof(cGZWin, mDrawContext), &dc);
            cone->mApexX = tc.ax;
            cone->mApexY = tc.ay;
            cone->mRectLeft = tc.l;
            cone->mRectTop = tc.t;
            cone->mRectRight = tc.r;
            cone->mRectBottom = tc.b;
            cone->mCornerRadius = tc.rad;

            retOut = oursSide ? CallSlot<DrawFn>(buf, 0, 101)(buf) : origDraw(buf);

            if (oursSide) {
                RestoreOwnVTable(buf, cTSWinZoomConePyramid::OwnVTable());
                cone->~cTSWinZoomConePyramid();
            } else {
                shape::VTableAt(buf, 0) = shape::GameVTable(cTSWinZoomConePyramid::kOriginalVTable);
                origDtor(buf);
            }
            gActiveDrawLog = nullptr;
            return log;
        };
        bool r0 = false, r1 = false;
        DrawLog l0 = runDraw(false, r0);
        DrawLog l1 = runDraw(true, r1);
        CheckEqBool(ctx, tc.name, r0, r1);
        CompareDrawLogs(ctx, tc.name, l0, l1);
    }

    // 4. 4-way deleting destructor (flags=0 and flags=1): 0=orig->orig, 1=orig->adapter, 2=ours->ours, 3=ours->orig.
    for (int flags = 0; flags <= 1; ++flags) {
        for (int route = 0; route < 4; ++route) {
            difftest::AllocationCounter ac;
            difftest::FreeRecorder fr;
            alignas(8) uint8_t stackBuf[cTSWinZoomConePyramid::kSize]{};
            uint8_t *p = flags ? static_cast<uint8_t *>(::operator new(cTSWinZoomConePyramid::kSize)) : stackBuf;
            if (route == 2 || route == 3) {
                ::new (p) cTSWinZoomConePyramid();
            } else {
                origCtor(p);
            }
            void *ret = nullptr;
            if (route == 0 || route == 3) {
                ret = origDel(p, static_cast<uint32_t>(flags));
            } else if (route == 1) {
                ret = cTSWinZoomConePyramidAdapters::DeletingDestruct(
                    reinterpret_cast<cTSWinZoomConePyramid *>(p), nullptr, static_cast<uint32_t>(flags));
            } else {
                ret = CallSlot<DelDtorFn>(p, 0, 170)(p, static_cast<uint32_t>(flags));
            }
            CheckEqU32(ctx, "cone.del.ret", shape::P(p), shape::P(ret));
            CheckEqBool(ctx, "cone.del.freed", flags == 1, fr.Freed(p));
            CheckEqU32(ctx, "cone.del.leaks", 0, static_cast<uint32_t>(ac.Blocks()));
        }
    }

    // 5. Adapter trap test on original-built object.
    {
        alignas(8) uint8_t buf[cTSWinZoomConePyramid::kSize]{};
        origCtor(buf);
        TrapTable t0(shape::GameVTable(cTSWinZoomConePyramid::kOriginalVTable));
        t0.Trap(0, reinterpret_cast<void *>(&Trap8));
        t0.Trap(101, reinterpret_cast<void *>(&Trap0));
        t0.Trap(170, reinterpret_cast<void *>(&Trap4));
        shape::VTableAt(buf, 0) = t0.slots;
        auto *self = reinterpret_cast<cTSWinZoomConePyramid *>(buf);
        void *out = nullptr;
        ResetTrapHits();
        CallSlot<DrawFn>(buf, 0, 101)(self);
        CheckEqU32(ctx, "cone.adapter.trapControl", 1, gTrapHits);
        ResetTrapHits();
        cTSWinZoomConePyramidAdapters::QueryInterface(self, nullptr, 0x99887766u, &out);
        {
            DrawLog log;
            gActiveDrawLog = &log;
            gFakePyramidTag = 0xff112233u;
            FakeDrawContext dc;
            t0.Trap(125, reinterpret_cast<void *>(&FakePyramidGetTag));
            SetFieldPtr(self, offsetof(cGZWin, mDrawContext), &dc);
            self->mRectRight = 40.0f;
            self->mRectBottom = 40.0f;
            cTSWinZoomConePyramidAdapters::Draw(self, nullptr);
            gActiveDrawLog = nullptr;
        }
        CheckEqU32(ctx, "cone.adapter.traps", 0, gTrapHits);
        cTSWinZoomConePyramidAdapters::DeletingDestruct(self, nullptr, 0);
        CheckEqU32(ctx, "cone.adapter.trapsAfterDel", 0, gTrapHits);
    }
}

} // namespace
