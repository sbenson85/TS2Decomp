// Differential tests for nTSSG::cTSSGSystem::PreloadConfigAssets (0x252490, src/sg/cTSSGSystemPreload.cpp).
//
// Narrowing note: the original's mHeldObjects is a std::vector<CountedRef> that does a temporary AddRef+Release pair
// on push_back and on vector reallocation, whereas our cTSSGSystem::mHeldObjects is std::vector<void *> and does a
// single AddRef. Both sides leave the exact same net refcount (+1 per retained resource) and the exact same retained
// pointers in mHeldObjects, so the test compares net refcounts and mHeldObjects contents rather than individual
// temporary AddRef/Release churn (docs/verification.md).
#include "code_patch.h"
#include "difftest.h"
#include "ts_services_fixture.h"

#include "game/game.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSSimOutfitData.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cConfigParserState.h"
#include "sg/cResourceNode.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTextureManager.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <string>
#include <vector>

namespace {

using nTSSG::cTSSGSystem;

struct Log {
    std::vector<std::string> lines;
    void Add(const std::string &s) { lines.push_back(s); }
    void Clear() { lines.clear(); }
};

Log gLog;

void Check(difftest::Context &ctx, bool ok, const char *msg)
{
    ++ctx.cases;
    if (!ok) ctx.Fail("%s", msg);
}

// ---- TextureHandle stand-ins ----
uint32_t gNextTexId = 100;
void __fastcall StandTexInit(nGZSceneGraph::cTextureHandle *self, void *, const char *name)
{
    const uint32_t id = gNextTexId++;
    std::memcpy(self, &id, sizeof(id));
    gLog.Add(std::string("TexInit:") + (name ? name : "<null>") + "=" + std::to_string(id));
}
void __fastcall StandTexCopy(nGZSceneGraph::cTextureHandle *self, void *, const nGZSceneGraph::cTextureHandle *other)
{
    uint32_t id = 0;
    std::memcpy(&id, other, sizeof(id));
    std::memcpy(self, &id, sizeof(id));
}
void __fastcall StandTexDestroy(nGZSceneGraph::cTextureHandle *self, void *)
{
    uint32_t zero = 0;
    std::memcpy(self, &zero, sizeof(zero));
}

// ---- Skin extension stand-ins ----
bool gAddSkinReturnsNull = false;
int gSkinToken = 0;
nGZSceneGraph::cISkinExtension *__cdecl StandAddSkin(nGZSceneGraph::cICompositionTreeNode *node, const char *name,
                                                     uint32_t word, int32_t filter)
{
    gLog.Add("AddSkin:" + std::string(name ? name : "<null>") + ":" + std::to_string(word) + ":" +
             std::to_string(filter) + ":" + (node ? "node" : "null"));
    return gAddSkinReturnsNull ? nullptr : reinterpret_cast<nGZSceneGraph::cISkinExtension *>(&gSkinToken);
}
void __cdecl StandRebindSkin(nGZSceneGraph::cISkinExtension *skin, const char *material, const char *subset)
{
    gLog.Add("RebindSkin:" + std::string(skin == reinterpret_cast<void *>(&gSkinToken) ? "ok" : "bad") + ":" +
             (material ? material : "<null>") + ":" + (subset ? subset : "<null>"));
}

// ---- Fake COM objects ----
struct FakeSGResource {
    struct Vt {
        bool(__thiscall *qi)(FakeSGResource *, uint32_t, void **);
        uint32_t(__thiscall *addRef)(FakeSGResource *);
        uint32_t(__thiscall *release)(FakeSGResource *);
    };
    const Vt *vt;
    int32_t refs = 0;
    uint32_t tag = 0;
    static bool __fastcall QI(FakeSGResource *, void *, uint32_t, void **) { return false; }
    static uint32_t __fastcall AddRef(FakeSGResource *self, void *) { return static_cast<uint32_t>(++self->refs); }
    static uint32_t __fastcall Release(FakeSGResource *self, void *) { return static_cast<uint32_t>(--self->refs); }
    static const Vt kVt;
    FakeSGResource() : vt(&kVt) {}
};
const FakeSGResource::Vt FakeSGResource::kVt = {
    reinterpret_cast<bool(__thiscall *)(FakeSGResource *, uint32_t, void **)>(FakeSGResource::QI),
    reinterpret_cast<uint32_t(__thiscall *)(FakeSGResource *)>(FakeSGResource::AddRef),
    reinterpret_cast<uint32_t(__thiscall *)(FakeSGResource *)>(FakeSGResource::Release),
};

struct FakeResourceNode {
    void **vptr = vt;
    void *vt[66]{};
    int32_t refs = 0;
    uint32_t slot64Word = 0;
    FakeResourceNode *cloneTarget = nullptr;
    FakeSGResource *resourceTarget = nullptr;
    std::string label;

    static uint32_t __fastcall Release(FakeResourceNode *self, void *)
    {
        --self->refs;
        gLog.Add("NodeRelease:" + self->label);
        return static_cast<uint32_t>(self->refs);
    }
    static void __fastcall Clone(FakeResourceNode *self, void *, uint32_t mode, uint32_t iid, void **out, void *ctx)
    {
        gLog.Add("NodeClone:" + self->label + ":" + std::to_string(mode) + ":" + std::to_string(iid) + ":" +
                 (ctx ? "ctx" : "null"));
        if (self->cloneTarget) ++self->cloneTarget->refs;
        *out = self->cloneTarget;
    }
    static void *__fastcall GetResource(FakeResourceNode *self, void *)
    {
        gLog.Add("NodeGetRes:" + self->label);
        return self->resourceTarget;
    }
    static uint32_t __fastcall Slot64(FakeResourceNode *self, void *) { return self->slot64Word; }

    FakeResourceNode()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[15] = reinterpret_cast<void *>(&Clone);
        vt[62] = reinterpret_cast<void *>(&GetResource);
        vt[64] = reinterpret_cast<void *>(&Slot64);
    }
};

struct FakeResMgr {
    void **vptr = vt;
    void *vt[10]{};
    std::vector<FakeResourceNode *> nodesToReturn;
    size_t idx = 0;

    static uint8_t __fastcall GetResource(FakeResMgr *self, void *, const StringKeyParser::Result *key, uint32_t iid,
                                          void **out, int32_t loadFlags, uint32_t reserved)
    {
        uint32_t w[4]{};
        std::memcpy(w, key, sizeof(w));
        gLog.Add("ResMgrGet:" + std::to_string(w[0]) + ":" + std::to_string(w[1]) + ":" +
                 std::to_string(w[2]) + ":" + std::to_string(w[3]) + ":" + std::to_string(iid) +
                 ":" + std::to_string(loadFlags) + ":" + std::to_string(reserved));
        if (self->idx < self->nodesToReturn.size() && self->nodesToReturn[self->idx]) {
            FakeResourceNode *n = self->nodesToReturn[self->idx++];
            ++n->refs;
            *out = n;
            return 1;
        }
        if (self->idx < self->nodesToReturn.size()) ++self->idx;
        *out = nullptr;
        return 0;
    }
    FakeResMgr() { vt[3] = reinterpret_cast<void *>(&GetResource); }
};

struct FakeFramework {
    void **vptr = vt;
    void *vt[24]{};
    static void *__fastcall CommandLine(FakeFramework *, void *)
    {
        gLog.Add("FrameworkCommandLine");
        return nullptr;
    }
    FakeFramework() { vt[21] = reinterpret_cast<void *>(&CommandLine); }
};

struct FakeFileRef {
    void **vptr = vt;
    void *vt[16]{};
    int32_t refs = 0;
    uint32_t groupId = 0;

    static uint32_t __fastcall Release(FakeFileRef *self, void *)
    {
        --self->refs;
        gLog.Add("FileRefRelease");
        return static_cast<uint32_t>(self->refs);
    }
    static int32_t __fastcall BindFile(FakeFileRef *, void *, cRZString *path, uint32_t flags)
    {
        gLog.Add("FileRefBind:" + std::string(path ? path->ToChar() : "<null>") + ":" + std::to_string(flags));
        return 0;
    }
    static uint32_t __fastcall Close(FakeFileRef *, void *, uint32_t flags)
    {
        gLog.Add("FileRefClose:" + std::to_string(flags));
        return 0;
    }
    static uint32_t __fastcall GetGroup(FakeFileRef *self, void *)
    {
        gLog.Add("FileRefGetGroup:" + std::to_string(self->groupId));
        return self->groupId;
    }
    FakeFileRef()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[6] = reinterpret_cast<void *>(&BindFile);
        vt[8] = reinterpret_cast<void *>(&Close);
        vt[11] = reinterpret_cast<void *>(&GetGroup);
    }
};

struct FakeCOM {
    void **vptr = vt;
    void *vt[8]{};
    FakeFileRef *fileRef = nullptr;
    static bool __fastcall GetClassObject(FakeCOM *self, void *, uint32_t clsid, uint32_t iid, void **out)
    {
        gLog.Add("COMGetClass:" + std::to_string(clsid) + ":" + std::to_string(iid));
        ++self->fileRef->refs;
        *out = self->fileRef;
        return true;
    }
    FakeCOM() { vt[3] = reinterpret_cast<void *>(&GetClassObject); }
};

struct FakeContext {
    void **vptr = vt;
    void *vt[4]{};
    int32_t refs = 0;
    static uint32_t __fastcall Release(FakeContext *self, void *)
    {
        --self->refs;
        gLog.Add("CtxRelease");
        return static_cast<uint32_t>(self->refs);
    }
    FakeContext() { vt[2] = reinterpret_cast<void *>(&Release); }
};

struct FakeOutfit {
    void **vptr = vt;
    void *vt[96]{};
    int32_t refs = 0;
    FakeContext *ctx = nullptr;

    static uint32_t __fastcall Release(FakeOutfit *self, void *)
    {
        --self->refs;
        gLog.Add("OutfitRelease");
        return static_cast<uint32_t>(self->refs);
    }
    static void __fastcall CreateCtx(FakeOutfit *self, void *, void **out)
    {
        gLog.Add("OutfitCreateCtx");
        if (self->ctx) ++self->ctx->refs;
        *out = self->ctx;
    }
    static void __fastcall Precomposite(FakeOutfit *self, void *, void *ctx, uint32_t bit, uint32_t a2, uint32_t a3,
                                        uint32_t a4)
    {
        gLog.Add("Precomp:" + std::string(ctx == self->ctx ? "ctx" : "other") + ":" + std::to_string(bit) + ":" +
                 std::to_string(a2) + ":" + std::to_string(a3) + ":" + std::to_string(a4));
    }
    FakeOutfit()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[88] = reinterpret_cast<void *>(&CreateCtx);
        vt[90] = reinterpret_cast<void *>(&Precomposite);
    }
};

struct FakePersistService {
    void **vptr = vt;
    void *vt[8]{};
    std::vector<FakeOutfit *> outfits;
    size_t idx = 0;

    static uint8_t __fastcall GetResource(FakePersistService *self, void *, const StringKeyParser::Result *key,
                                          uint32_t iid, void **out, uint32_t fA, uint32_t fB)
    {
        uint32_t w[4]{};
        std::memcpy(w, key, sizeof(w));
        gLog.Add("PersistGet:" + std::to_string(w[0]) + ":" + std::to_string(w[1]) + ":" +
                 std::to_string(w[2]) + ":" + std::to_string(w[3]) + ":" + std::to_string(iid) +
                 ":" + std::to_string(fA) + ":" + std::to_string(fB));
        if (self->idx < self->outfits.size() && self->outfits[self->idx]) {
            FakeOutfit *o = self->outfits[self->idx++];
            ++o->refs;
            *out = o;
            return 1;
        }
        if (self->idx < self->outfits.size()) ++self->idx;
        *out = nullptr;
        return 0;
    }
    FakePersistService() { vt[5] = reinterpret_cast<void *>(&GetResource); }
};

FakeFramework *gFramework = nullptr;
FakeResMgr *gResMgr = nullptr;
FakeCOM *gCom = nullptr;

void *__cdecl StandGetFramework() { return gFramework; }
void *__cdecl StandGetResMgr() { return gResMgr; }
cIGZCOM *__cdecl StandGetCom() { return reinterpret_cast<cIGZCOM *>(gCom); }

struct FakeParserTarget {
    uint8_t pad[0x1b8]{};
    cRZStringVector mPreloadTextures{};   // +0x1b8
    cRZStringVector mPreloadSkins{};      // +0x1c4
    cRZStringVector mPrecompositeUsers{}; // +0x1d0
};
static_assert(offsetof(FakeParserTarget, mPreloadTextures) == 0x1b8);
static_assert(offsetof(FakeParserTarget, mPreloadSkins) == 0x1c4);
static_assert(offsetof(FakeParserTarget, mPrecompositeUsers) == 0x1d0);

} // namespace

DIFF_TEST(sg_tssg_system_postload_preload_config_assets, 0x252490)
{
    svcfx::AllocatorScope alloc;
    shape::StandIn pFw(0x14323f, &RZFramework, &StandGetFramework);
    shape::StandIn pRm(0x20deb5, &GetCachedPersistResourceManager, &StandGetResMgr);
    shape::StandIn pCom(0x1ae18d, &GZCOM, &StandGetCom);
    shape::StandIn pTexInit(0xae8280, &nGZSceneGraph::cTextureHandle::InitFromName, &StandTexInit);
    shape::StandIn pTexCopy(0xae8240, &nGZSceneGraph::cTextureHandle::CopyFrom, &StandTexCopy);
    shape::StandIn pTexDestroy(0xae82b0, &nGZSceneGraph::cTextureHandle::Destroy, &StandTexDestroy);
    shape::StandIn pAddSkin(0xae9da0, &nGZSceneGraph::AddSkinExtension, &StandAddSkin);
    shape::StandIn pRebind(0xaea1f0, &nGZSceneGraph::RebindSkin, &StandRebindSkin);

    auto orig = ctx.Original<void(__thiscall *)(cTSSGSystem *)>(0x252490);

    // Case 0: null mParserTarget -> early return, no calls at all.
    {
        FakeFramework fw;
        gFramework = &fw;
        for (int side = 0; side < 2; ++side) {
            alignas(16) uint8_t buf[sizeof(cTSSGSystem)]{};
            auto *sys = reinterpret_cast<cTSSGSystem *>(buf);
            gLog.Clear();
            if (side == 0) orig(sys);
            else sys->PreloadConfigAssets();
            Check(ctx, gLog.lines.empty(), "null parserTarget should make no calls");
        }
    }

    // Cases 1..12: exercise textures, skins (with/without skin=, _cres, mat-, mat=, subset=, null skin, miss),
    // and precompositeUsers (hit/miss, null/non-null ctx, multiple users).
    struct Scenario {
        const char *name;
        std::vector<const char *> textures;
        std::vector<const char *> skins;
        std::vector<bool> skinHits;
        bool addSkinNull;
        std::vector<const char *> users;
        std::vector<bool> userHits;
        bool ctxNull;
    };

    const Scenario scenarios[] = {
        {"empty_lists", {}, {}, {}, false, {}, {}, false},
        {"textures_only", {"texA", "texB", "texC"}, {}, {}, false, {}, {}, false},
        {"skin_plain_no_comma", {}, {"mybody"}, {true}, false, {}, {}, false},
        {"skin_prefix_and_cres", {}, {"skin=myhead_cres"}, {true}, false, {}, {}, false},
        {"skin_mat_variants",
         {},
         {"skin=afbody,mat-body=clothRed,mat=hairBlack,MAT-face=skinLight,ignored=foo,mat=plainMat"},
         {true},
         false,
         {},
         {},
         false},
        {"skin_null_extension", {}, {"skin=afbody,mat-body=clothRed"}, {true}, true, {}, {}, false},
        {"skin_miss_then_hit_then_miss",
         {"t1"},
         {"missingSkin", "hitSkin_cres,mat-sub=m1", "missing2"},
         {false, true, false},
         false,
         {},
         {},
         false},
        {"two_skins_hit",
         {},
         {"skin=first,mat=m1", "second_cres,mat-s2=m2"},
         {true, true},
         false,
         {},
         {},
         false},
        {"users_hit_and_miss", {}, {}, {}, false, {"user001", "user002", "user003"}, {true, false, true}, false},
        {"users_null_ctx", {}, {}, {}, false, {"userNullCtx"}, {true}, true},
        {"full_combined",
         {"sky_txtr", "ground_txtr"},
         {"skin=bodyA,mat-top=shirt,mat=pants", "bodyB_cres"},
         {true, true},
         false,
         {"N001_User00001", "N001_User00002"},
         {true, true},
         false},
    };

    for (const Scenario &sc : scenarios) {
        std::vector<std::string> logs[2];
        std::vector<uint32_t> entryIds[2];
        std::vector<uint32_t> heldTags[2];
        std::vector<int32_t> resRefs[2];
        int32_t fileRefRefs[2]{};
        int32_t ctxRefs[2]{};
        int32_t outfitRefs[2]{};

        for (int side = 0; side < 2; ++side) {
            FakeFramework fw;
            FakeResMgr rm;
            FakeCOM com;
            FakeFileRef fileRef;
            FakeContext fctx;
            FakePersistService persist;
            fileRef.groupId = 0x12345678u;
            com.fileRef = &fileRef;
            gFramework = &fw;
            gResMgr = &rm;
            gCom = &com;
            gNextTexId = 100;
            gAddSkinReturnsNull = sc.addSkinNull;
            gLog.Clear();

            std::vector<FakeResourceNode> loadedNodes(sc.skins.size());
            std::vector<FakeResourceNode> clonedNodes(sc.skins.size());
            std::vector<FakeSGResource> sgResources(sc.skins.size());
            for (size_t i = 0; i < sc.skins.size(); ++i) {
                loadedNodes[i].label = "L" + std::to_string(i);
                clonedNodes[i].label = "C" + std::to_string(i);
                clonedNodes[i].slot64Word = static_cast<uint32_t>(0x50 + i);
                sgResources[i].tag = static_cast<uint32_t>(0x900 + i);
                clonedNodes[i].resourceTarget = &sgResources[i];
                loadedNodes[i].cloneTarget = &clonedNodes[i];
                rm.nodesToReturn.push_back(sc.skinHits[i] ? &loadedNodes[i] : nullptr);
            }

            std::vector<FakeOutfit> outfits(sc.users.size());
            for (size_t i = 0; i < sc.users.size(); ++i) {
                outfits[i].ctx = sc.ctxNull ? nullptr : &fctx;
                persist.outfits.push_back(sc.userHits[i] ? &outfits[i] : nullptr);
            }

            std::vector<cRZString> texVec, skinVec, userVec;
            for (const char *s : sc.textures) texVec.emplace_back(s);
            for (const char *s : sc.skins) skinVec.emplace_back(s);
            for (const char *s : sc.users) userVec.emplace_back(s);

            FakeParserTarget target;
            if (!texVec.empty()) {
                target.mPreloadTextures.mFirst = texVec.data();
                target.mPreloadTextures.mLast = texVec.data() + texVec.size();
                target.mPreloadTextures.mEnd = target.mPreloadTextures.mLast;
            }
            if (!skinVec.empty()) {
                target.mPreloadSkins.mFirst = skinVec.data();
                target.mPreloadSkins.mLast = skinVec.data() + skinVec.size();
                target.mPreloadSkins.mEnd = target.mPreloadSkins.mLast;
            }
            if (!userVec.empty()) {
                target.mPrecompositeUsers.mFirst = userVec.data();
                target.mPrecompositeUsers.mLast = userVec.data() + userVec.size();
                target.mPrecompositeUsers.mEnd = target.mPrecompositeUsers.mLast;
            }

            alignas(16) uint8_t buf[sizeof(cTSSGSystem)]{};
            auto *sys = reinterpret_cast<cTSSGSystem *>(buf);
            ::new (&sys->mHeldObjects) std::vector<void *>();
            ::new (&sys->mEntryHandles) std::vector<nGZSceneGraph::cTextureHandle>();
            sys->mParserTarget = reinterpret_cast<nTSSG::cConfigParserState *>(&target);
            sys->mPersistService.mObject = &persist;

            ctx.Mark(side ? "ours" : "original");
            if (side == 0) orig(sys);
            else sys->PreloadConfigAssets();

            logs[side] = gLog.lines;
            for (const auto &h : sys->mEntryHandles) {
                uint32_t id = 0;
                std::memcpy(&id, &h, sizeof(id));
                entryIds[side].push_back(id);
            }
            for (void *p : sys->mHeldObjects) {
                heldTags[side].push_back(p ? static_cast<FakeSGResource *>(p)->tag : 0u);
            }
            for (const auto &r : sgResources) resRefs[side].push_back(r.refs);
            for (const auto &n : loadedNodes) Check(ctx, n.refs == 0, "loadedNode ref leaked");
            for (const auto &n : clonedNodes) Check(ctx, n.refs == 0, "clonedNode ref leaked");
            fileRefRefs[side] = fileRef.refs;
            ctxRefs[side] = fctx.refs;
            for (const auto &o : outfits) outfitRefs[side] += o.refs;

            sys->mEntryHandles.~vector();
            sys->mHeldObjects.~vector();
        }

        Check(ctx, logs[0] == logs[1], (std::string("log mismatch in ") + sc.name).c_str());
        Check(ctx, entryIds[0] == entryIds[1], (std::string("entryHandles mismatch in ") + sc.name).c_str());
        Check(ctx, heldTags[0] == heldTags[1], (std::string("heldObjects mismatch in ") + sc.name).c_str());
        Check(ctx, resRefs[0] == resRefs[1], (std::string("sgResource net refs mismatch in ") + sc.name).c_str());
        Check(ctx, fileRefRefs[0] == 0 && fileRefRefs[1] == 0, "fileRef ref leaked");
        Check(ctx, ctxRefs[0] == 0 && ctxRefs[1] == 0, "ctx ref leaked");
        Check(ctx, outfitRefs[0] == 0 && outfitRefs[1] == 0, "outfit ref leaked");
    }
}
