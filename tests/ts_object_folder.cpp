// Differential tests for cTSObjectFolder (src/ts/cTSObjectFolder.*), the lot's and the neighbourhood's object folder. Lane IK.
//
// Standalone shape (docs/standalone-shape.md): the original side's folder is built by the original factory 0x4d3280 (game
// vtables) and every slot is called through the game's vtables; ours is built by cTSObjectFolder::Create (the factory hook's
// entry) and called through our vtables, the same face and slot on both. Calls between slots go through the object's own
// vtables, so a run on the original side is the original code end to end and ours is ours end to end.
//
// The world (built from a seed) is a set of fakes, each with one vtable whose slots log their calls (fake id, slot, arguments
// with pointers mapped to ids, the 16-byte keys a slot takes) and answer from the seed: game objects (lot objects, loose
// objects, the lot object, portals) with their data, behaviour, framework parts, link and resource objects; the framework
// objects the director makes (GZCOM through the COM director at 0x10c9390); the resource catalogue (cache
// 0x10faf6c) and its persist database, records, packages and segments; the service object 0x10c9378 with its settings and
// options; the cached singletons 0x10cc288 / 0x10cc290; lot scripts; message fakes (incoming messages and their sources, the
// standard message and its server); streams; the tag list. AddRef and Release are logged like every other call.
//
// Stand-ins on both sides for the folder's own loaders (tested in tests/ts_object_folder_load.cpp): 0x4d76a0 LoadObject, which
// here files the object in the folder's containers through the shared layout; 0x4d5d00, 0x4cfc20, 0x4d8850. 0x4d3980 (the
// skip interval, 0 on every path; tested in tests/ts_object_folder_load.cpp) runs as is on the original side and ours leaves
// out the skip loop it feeds. Narrowing (lane 261219c): main patched it with a stand-in returning 1..3, a stride the game never
// produces; it only drove the original's dead skip branch. Stand-ins
// on the image (both sides reach them: ours calls them through OriginalFunction): the directory functions of the
// neighbourhood scan (0xc0b150, 0x1c48da, 0x1c63d4, 0x1c5047, 0x1c509f, 0x1c49eb, 0x1c5031, 0x1c1931, 0x1c5fa0, 0x1c2e25),
// the message server 0x9c5a89 and constructor 0x1c033d. Stand-ins on both sides: the message allocation (the image's RZMalloc
// 0x1be3b0 behind 0x1c03b7, our RZMemory::Malloc), cTSAppCommonImpl slot 4 (0x1d0c00), the message-id walks 0x1c0458 /
// 0x1c081e, the GUID translation reader 0xc0b669, cRZVersion's constructor, destructor and GetMemory (0x1c98d6, 0x1c9901, 0x1c9c01), the product mask 0xb39360.
//
// A run applies one random sequence of operations (face 4 slots 3-57, face 0 slots 3-9, DoMessage on face 8 with every message
// type, QueryInterface on each face, AddRef/Release down to the deleting destructor, and direct changes through the shared
// layout: portals, lot scripts, cached resource ids, package descriptions, the import flags) and compares after every one: the
// result, the call log, the folder's whole state (flags, every container with sizes, capacities, keys and elements in
// iteration order, the current neighbourhood's entries) and the reference count of every fake and name string.
//
// Operations whose preconditions the original does not test are skipped on both sides when the state would make them fault
// (the decision reads the shared state, so a divergence shows in the comparison first): GetSelectedGlobalValue (0x4d3690),
// ReadSaveTable / WriteSaveTable (0x4d46d0 / 0x4d49a0), ClearSaveIndices (0x4d4670) and RemoveObject (0x4d5680) read the
// current neighbourhood's objects without a null test; message 0xc5 looks its name up without an end test (0x4d2a4f /
// 0x4d2a6b); message 0xc4 on the current neighbourhood would leave the folder pointing at a freed entry; an object whose
// portal index (slot 73) is past the portal list is never filed (DetachObjectFully 0x4d2210 indexes the list unchecked).

#include "ts_object_folder_world.h"
#include "ts/cTSObjectFolderParts.h"

#include <windows.h>

#include <cstdio>
#include <cstring>
#include <vector>

namespace {
namespace ik {

// ---- operations ----

struct Op {
    int code;
    uint32_t a = 0, b = 0, c = 0, d = 0;
};

enum : int {
    oFace4 = 0,       // + slot
    oFace0 = 100,     // + slot
    oQi = 200, oAddRef = 201, oRelease = 202, oMessage = 300,
    oPortals = 400, oScripts = 401, oCached = 402, oInfos = 403, oFlags = 404, oSaveIdx = 405,
};

std::vector<Op> MakeOps(uint32_t seed, int count)
{
    std::mt19937 r(seed * 1103515245u + 12345);
    std::vector<Op> ops;
    ops.push_back({oPortals, 2});
    // Before Init: queries on the empty folder, sometimes neighbourhood messages first.
    for (int s : {10, 11, 12, 13, 14, 18, 19, 35, 56}) ops.push_back({oFace4 + s, r() % 4});
    for (int i = int(r() % 3); i > 0; --i) ops.push_back({oMessage, 0xc3, r() % 4, 1});
    if (r() % 2) ops.push_back({oMessage, 0xc5, r() % 4, 1});
    if (r() % 2) { // FindObject while only the globals are loading (not loaded, not importing)
        ops.push_back({oFlags, 2});
        for (int i = 0; i < 3; ++i) ops.push_back({oFace4 + 14, gW.obj[r() % kLoadable].ret[28]});
        ops.push_back({oFlags, 0});
    }
    ops.push_back({oFace4 + 4});
    for (int i = 0; i < count; ++i) {
        Op op{};
        const uint32_t obj = r() % 6 == 0 ? kLoadable + r() % 4 : r() % kLoadable;
        switch (r() % 30) {
        case 0: op = {oFace4 + int(10 + r() % 3)}; break;
        case 1: op = {oFace4 + 13, r() % 30}; break;
        case 2: op = {oFace4 + int(14 + r() % 4), r() % 3 ? gW.obj[r() % kObjects].ret[28] : r() % 8, r() % 8};
            if (op.code == oFace4 + 17 && r() % 2) { // by save index: a small one, sometimes after a save table
                op.a = r() % 4;
                if (r() % 2) ops.push_back({oSaveIdx, r(), r()});
            }
            break;
        case 3: op = {oFace4 + int(r() % 2 ? 18 : 19), r() % 3}; break;
        case 4: op = {oFace4 + int(20 + r() % 4), r() % kLoadable, r() % 3, r() % 3, r() % 3}; break;
        case 5: op = {oFace4 + 24}; break;
        case 6: op = {oFace4 + 25, r() % 5, r() % 2, r() % 2}; break;
        case 7: op = {oFace4 + 26, r() % 6, r() % 2}; break;
        case 8: op = {oFace4 + 27, obj}; break;
        case 9: op = {oFace4 + int(28 + r() % 4), r() % 5 == 0 ? 99u : obj}; break;
        case 10: op = {oFace4 + int(32 + r() % 3), r() % kSrcPkgs}; break;
        case 11: op = {oFace4 + int(35 + r() % 2), r() % 5}; break;
        case 12: op = {oFace4 + int(37 + r() % 15), obj}; break;
        case 13: op = {oFace4 + 52, r(), r(), r(), r()}; break;
        case 14: { // copy an object's record; again under another name half the time (a name already used stops it)
            const uint32_t which = r() % 5 == 0 ? 99u : obj, name = r() % kNames;
            if (r() % 2) ops.push_back({oFace4 + 53, which, (name + 1 + r() % (kNames - 1)) % kNames});
            op = {oFace4 + 53, which, name};
            break;
        }
        case 15: op = {oFace4 + int(54 + r() % 4), r() % 4, r() % 2}; break;
        case 16: op = {oFace4 + int(r() % 3 ? 7 : 6)}; break;
        case 17:
            if (r() % 3 == 0) ops.push_back(r() % 2 ? Op{oFace4 + 33, r() % kSrcPkgs} : Op{oSaveIdx, r(), r()}); // numbers the objects: save indices to read back
            op = {oFace4 + int(r() % 2 ? 8 : 9), r() % 3 ? obj : 99u, r(), r()};
            break;
        case 18: op = {oFace0 + int(6 + r() % 4), obj}; break;
        case 19:
            if (r() % 3 == 0) ops.push_back(r() % 2 ? Op{oFace4 + 33, r() % kSrcPkgs} : Op{oSaveIdx, r(), r()});
            op = {oFace0 + int(3 + r() % 2), r() % 3 ? obj : 99u, r(), r()};
            break;
        case 20: case 21: case 22: {
            const uint32_t types[] = {0xc3, 0xc4, 0xc5, 0xa2, 0x7c26430f, 0xb5, 0x8ecc1b6d, 0x1234, 0xc3, 0xc5};
            op = {oMessage, types[r() % 10], r() % 5, r(), r()};
            break;
        }
        case 23: op = {oQi, r() % 3, r() % 4}; break;
        case 24: op = {int(r() % 2 ? oAddRef : oRelease)}; break;
        case 25: op = r() % 4 == 0 ? Op{oFace4 + 5} : Op{oFace4 + 4}; break;
        case 26: op = {oScripts, r() % 5}; break;
        case 27: op = {oCached, r() % 4, r()}; break;
        case 28: op = {oInfos, r() % 3}; break;
        default: op = {oFlags, r() % 4}; break;
        }
        ops.push_back(op);
    }
    return ops;
}

Fake *Obj(uint32_t i) { return i < kObjects ? &gW.obj[i] : nullptr; }

template <class M> bool NameIsIn(const M &m, const char *text)
{
    for (const auto &e : m)
        if (_stricmp(e.first.s.Data(), text) == 0) return true;
    return false;
}
bool NameIsCurrent(const cTSObjectFolder *f, const char *text)
{
    for (const auto &e : f->mGroupObjects)
        if (&e.second == f->mGlobals && _stricmp(e.first.s.Data(), text) == 0) return true;
    return false;
}
bool PortalsCover(const cTSObjectFolder *f, const FolderObjects &v)
{
    for (const auto &ref : v) {
        const int32_t portal = int32_t(static_cast<Fake *>(ref.Get())->ret[73]);
        if (portal >= 0 && uint32_t(portal) >= f->mPortals.size()) return false;
    }
    return true;
}

constexpr uint32_t kSkipped = 0x5C1Bu;

uint32_t SetToWord(const FolderObjectSet &s, Blob &step)
{
    step.push_back(uint32_t(s.size()));
    for (void *p : s) step.push_back(Map(P(p)));
    return uint32_t(s.size());
}

uint32_t RunOp(void *face4, const Op &op, int &refs, Blob &step)
{
    cTSObjectFolder *f = static_cast<cTSObjectFolder *>(static_cast<cITSObjectFolder *>(face4));
    void *face0 = static_cast<cITSBehaviorFinder *>(f);
    void *face8 = static_cast<cIGZMessageTarget2 *>(f);
    const bool anyFlag = f->mLoaded || f->mImporting || f->mLoadingGlobals;
    switch (op.code) {
    case oQi: { // QueryInterface 0x4d4bd0 and its adjustor thunks: folder face 0x4d4c19, message face 0x4d4c21
        void *const faces[] = {face0, face4, face8};
        const uint32_t iids[] = {1, 0x9b14358e, 0x1b26949e, 0x12345};
        void *out = reinterpret_cast<void *>(0x1234);
        const uint8_t ok = CallSlot<uint8_t>(faces[op.a % 3], 0, iids[op.b % 4], &out);
        if (ok) ++refs;
        return ok | (Map(P(out)) << 8);
    }
    case oAddRef: ++refs; return CallSlot(face4, 1);
    case oRelease: // Release through the folder face's thunk 0x4d55f5 or the message face's 0x4d55fd
        if (refs <= 1) return kSkipped;
        --refs;
        return CallSlot(refs % 2 ? face8 : face4, 2);
    case oPortals:
        for (uint32_t i = 0; i < op.a; ++i) f->mPortals.push_back(FolderRef(&gW.obj[26 + i % 2]));
        return 0;
    case oScripts:
        for (uint32_t i = 0; i < op.a; ++i) f->mLotScripts.push_back(FolderRef(i % 5 == 4 ? nullptr : &gW.script[i % 4]));
        return 0;
    case oSaveIdx: {
        // A save table as ReadSaveTable leaves it (index 0 always 0, see 0x4d46d0), after filing the id-0 object through
        // the LoadObject stand-in (so a save index of 0 has something to wrongly find).
        if (!f->mLoaded) return kSkipped;
        if (gW.zeroId < kLoadable) {
            const uint32_t group = gW.zeroId % 2 ? 1 : 0, instance = gW.zeroId % 2 ? (gW.zeroId + 15) % 20 : gW.zeroId;
            StandLoadObject(face0, nullptr, group, instance, nullptr, 1, gW.objName[0]);
        }
        f->mSaveIndex.assign(1, 0u);
        for (uint32_t i = 0; i < 1 + op.a % 5; ++i) f->mSaveIndex.push_back(gW.obj[(op.b >> (i * 3)) % kLoadable].ret[28]);
        return 0;
    }
    case oCached:
        for (uint32_t i = 0; i < op.a; ++i)
            f->mCachedResources.insert(FolderRef(i == 0 && op.b % 3 == 0 ? nullptr : &gW.res[(op.b >> (i * 4)) % kObjects]));
        return 0;
    case oInfos:
        for (uint32_t i = 0; i < op.a; ++i) {
            FolderPackageInfo info;
            info.mName = i % 2 ? "Second" : "First";
            info.mFlag = i % 2 == 0;
            info.mLists[i % 4].push_back(FolderString("x"));
            info.mEntries.resize(i);
            f->mPackageInfos.push_back(info);
        }
        return 0;
    case oFlags:
        f->mImporting = (op.a & 1) != 0;
        f->mLoadingGlobals = (op.a & 2) != 0;
        return 0;
    case oMessage: {
        const uint32_t type = op.a;
        gW.msgType = type;
        gW.msgQi = op.c % 7 != 0;
        gW.msgString = op.c % 11 == 0 ? -1 : int32_t(op.b % 4);
        gW.msg8 = (op.d & 3) ? 1 : 0x100;
        gW.msg9 = (op.d >> 2) % 3 == 0 ? 1 : 0;
        gW.sourceQi = (op.d >> 4) % 4 != 0;
        gW.sourceTarget = (op.d >> 6) % 7;
        if (gW.msgQi && gW.msgString >= 0) {
            const char *text = kNameText[gW.msgString];
            if (type == 0xc5 && (!NameIsIn(f->mGroupObjects, text) || !NameIsIn(f->mGroupIds, text))) return kSkipped;
            if (type == 0xc4 && NameIsCurrent(f, text)) return kSkipped;
        }
        if (type == 0xb5 && f->mGlobals && !PortalsCover(f, *f->mGlobals)) return kSkipped;
        const bool nullMessage = op.c % 13 == 0;
        return CallSlot<uint8_t>(face8, 3, nullMessage ? nullptr : static_cast<void *>(&gW.inMsg));
    }
    default: break;
    }
    if (op.code >= oFace0 && op.code < oQi) {
        const int slot = op.code - oFace0;
        Fake *o = Obj(op.a);
        switch (slot) {
        case 3: {
            void *object = o;
            return CallSlot(face0, 3, static_cast<void *>(&gW.wstream), &object), 0;
        }
        case 4: {
            gW.streamIndex = int16_t(op.b % 10 == 9 ? -1 : op.b % 10);
            gW.streamId = op.c % 2 ? gW.obj[op.c % kObjects].ret[28] : op.c;
            void *out = reinterpret_cast<void *>(0x4321);
            CallSlot(face0, 4, static_cast<void *>(&gW.rstream), &out);
            return Map(P(out));
        }
        case 7:
            if (!o || o->ret[67] == 0) return kSkipped; // AttachObjectResource reads the part's slot 10 untested (0x4d5531)
            return CallSlot(face0, 7, static_cast<void *>(o)), 0;
        default:
            if (!o) return kSkipped;
            return CallSlot(face0, slot, static_cast<void *>(o)), 0;
        }
    }
    const int slot = op.code - oFace4;
    Fake *o = Obj(op.a);
    switch (slot) {
    case 3: case 6: case 18: return Map(CallSlot(face4, slot)); // 18: GetLotObject 0x4d3360
    case 4:
    case 5:
        // Shutdown: ClearObjects detaches the lot object untested (0x4d2067) and indexes the portals (0x4d2210).
        if (slot == 5 && (!PortalsCover(f, f->mObjects) || !f->mLotObject.Get())) return kSkipped;
        CallSlot(face4, slot);
        if (slot == 4 && f->mPortals.empty()) // the portals come back with the lot
            for (int i = 0; i < 2; ++i) f->mPortals.push_back(FolderRef(&gW.obj[26 + i]));
        return 0;
    case 7:
        if (f->mLoaded && !f->mGlobals) return kSkipped;
        return CallSlot(face4, 7);
    case 8: { // WriteObjectRef through the folder face's thunk 0x4d716c
        void *object = o;
        return CallSlot(face4, 8, static_cast<void *>(&gW.wstream), &object), 0;
    }
    case 9: { // ReadObjectRef through the folder face's thunk 0x4d5356
        gW.streamIndex = int16_t(op.b % 10 == 9 ? -1 : op.b % 10);
        gW.streamId = op.c % 2 ? gW.obj[op.c % kObjects].ret[28] : op.c;
        void *out = reinterpret_cast<void *>(0x4321);
        CallSlot(face4, 9, static_cast<void *>(&gW.rstream), &out);
        return Map(P(out));
    }
    case 35: return CallSlot<uint8_t>(face4, 35); // AnyLotScriptBusy 0x4d3c80
    case 24: case 30: case 31: return CallSlot(face4, slot), 0;
    // GetObjectCount 0x4d09c0, GetAllObjectCount 0x4d09e0, GetPortalCount 0x4d0a10
    case 10: case 11: case 12: case 56: return Map(CallSlot(face4, slot));
    // GetObjectAt 0x4d3570, FindObjectBySaveIndex 0x4d3910, GetPortalAt 0x4d3b30
    case 13: case 17: case 19: return Map(CallSlot(face4, slot, op.a));
    case 14: return Map(CallSlot(face4, 14, op.a)); // FindObject 0x4d37c0
    case 15: return Map(CallSlot(face4, 15, op.b % 2 ? P(&gW.beh[op.b % kObjects]) : op.a)); // FindObjectByObjectId 0x4d3710
    case 16: return Map(CallSlot(face4, 16, gW.objName[op.b % kObjects])); // FindObjectByName 0x4d3870
    case 20: return Map(CallSlot(face4, 20, static_cast<void *>(o), int32_t(op.b) - 1, int32_t(op.c), int32_t(op.d)));
    case 21: case 22: return Map(CallSlot(face4, slot, static_cast<void *>(o)));
    case 23: return Map(CallSlot(face4, 23, static_cast<void *>(o), int32_t(op.b)));
    case 25: {
        FolderObjectSet set;
        const uint32_t ok = CallSlot<uint8_t>(face4, 25, op.a, op.b ? &set : nullptr, uint32_t(op.c));
        SetToWord(set, step);
        for (void *p : set) static_cast<Fake *>(p)->refs += 0; // the set holds plain pointers
        return ok;
    }
    case 26: {
        FolderObjectSet set;
        void *package = op.a < kSrcPkgs ? &gW.srcPkg[op.a] : nullptr;
        const uint32_t ok = CallSlot<uint8_t>(face4, 26, package, op.b ? &set : nullptr);
        SetToWord(set, step);
        return ok;
    }
    case 27:
        if (!o) return kSkipped;
        if (anyFlag && !Contains(f->mObjects, o) && !f->mGlobals) return kSkipped;
        if (int32_t(o->ret[73]) >= 0 && uint32_t(int32_t(o->ret[73])) >= f->mPortals.size()) return kSkipped;
        return CallSlot<uint8_t>(face4, 27, static_cast<void *>(o));
    case 28: case 29: return CallSlot(face4, slot, static_cast<void *>(o)), 0;
    case 32: case 33:
        if (f->mLoaded && !f->mGlobals) return kSkipped;
        return CallSlot(face4, slot, static_cast<void *>(&gW.srcPkg[op.a % kSrcPkgs])), 0;
    case 34:
        if (!f->mGlobals) return kSkipped;
        return CallSlot(face4, 34), 0;
    case 36: return Map(CallSlot(face4, 36, int32_t(op.a) - 1)); // FindLotScript 0x4d3530
    // IsObject39To41 0x4d40f0, IsObject44Or45 0x4d4130, IsObject46 0x4d4180, IsObject48 0x4d4160
    case 43: case 49: case 50: case 51: {
        // an object or one of the special objects
        void *arg = o;
        if (op.a % 3 == 0) arg = CallSlot<void *>(face4, slot == 43 ? 39 + int(op.a / 3) % 3 : slot == 49 ? 44 + int(op.a / 3) % 2 : slot == 50 ? 46 : 48);
        return CallSlot<uint8_t>(face4, slot, arg);
    }
    // FindObject37 0x4d3b80, FindObject38 0x4d36e0 (slots 38 and 42), FindObject39 0x4d3b60, FindObject40 0x4d3340,
    // FindObject41 0x4d3330, FindObject44 0x4d3b70, FindObject45 0x4d3700, FindObject46 0x4d36f0, FindObject47 0x4d32f0,
    // FindObject48 0x4d3370
    case 37: case 38: case 39: case 40: case 41: case 42: case 44: case 45: case 46: case 47: case 48:
        return Map(CallSlot(face4, slot));
    case 52: {
        void *out = nullptr;
        const uint32_t iids[] = {0x3b2271bb, 0xabcd};
        const uint32_t ok = CallSlot<uint8_t>(face4, 52, iids[op.a % 2], &out, op.b % 5, static_cast<void *>(op.b % 3 ? &gW.obj[24] : &gW.obj[op.b % kLoadable]),
                                              gNames[5].s.AsInterface(), gNames[4].s.AsInterface(),
                                              op.c % 3 ? nullptr : gNames[op.c % 4].s.AsInterface(), uint32_t(op.d & 1),
                                              uint32_t((op.d >> 1) & 1), (op.d >> 2) % 3 == 0 ? 0u : gW.owner + 7);
        const uint32_t word = ok | (Map(P(out)) << 8);
        if (out) CallSlot(out, 2);
        return word;
    }
    case 53: return CallSlot<uint8_t>(face4, 53, static_cast<void *>(o), gNames[op.b % kNames].s.AsInterface());
    case 54: return CallSlot(face4, 54, static_cast<void *>(&gW.list)), 0;
    case 55: {
        FolderObjectSet set;
        set.insert(&gW.edit); // cleared first
        CallSlot(face4, 55, int32_t(op.a), &set);
        return SetToWord(set, step);
    }
    case 57: {
        FolderPackageInfos out;
        if (op.b) {
            FolderPackageInfo stale;
            stale.mName = "stale";
            out.push_back(stale);
        }
        CallSlot(face4, 57, &out);
        step.push_back(uint32_t(out.size()));
        for (const auto &info : out) {
            step.insert(step.end(), {TextHash(info.mName.c_str()), info.mFlag, uint32_t(info.mEntries.size())});
            for (const auto &list : info.mLists) step.push_back(uint32_t(list.size()));
        }
        return 0;
    }
    default: return Map(CallSlot(face4, slot, static_cast<void *>(o)));
    }
}

void *MakeSide(difftest::Context &ctx, int side)
{
    return side == 0 ? ctx.Original<void *(__cdecl *)()>(0x4d3280)() : static_cast<void *>(cTSObjectFolder::Create());
}

struct RunResult {
    std::vector<Blob> steps;
};

RunResult Run(difftest::Context &ctx, int side, uint32_t seed, const std::vector<Op> &ops)
{
    BuildWorld(seed);
    gLog.clear();
    gFailedSlot = false;
    RunResult out;
    void *face4 = MakeSide(ctx, side);
    auto *folder = static_cast<cTSObjectFolder *>(static_cast<cITSObjectFolder *>(face4));
    gFolder = folder;
    int refs = 1;
    {
        Blob first;
        first.push_back(CallSlot(face4, 1));
        Dump(first, folder);
        out.steps.push_back(std::move(first));
    }
    for (const Op &op : ops) {
        char mark[96];
        std::snprintf(mark, sizeof mark, "%s seed %u step %u op %d (%u %u)", side ? "ours" : "original", seed,
                      unsigned(out.steps.size()), op.code, op.a, op.b);
        ctx.Mark(mark);
        static const bool trace = GetEnvironmentVariableA("FOLDER_TRACE", nullptr, 0) != 0;
        if (trace) std::fprintf(stderr, "%s\n", mark);
        gLog.clear();
        Blob step;
        step.insert(step.end(), {0x0Fu, uint32_t(op.code), op.a, op.b, op.c, op.d});
        const uint32_t result = RunOp(face4, op, refs, step);
        step.push_back(result);
        step.insert(step.end(), gLog.begin(), gLog.end());
        Dump(step, folder);
        DumpCounts(step);
        out.steps.push_back(std::move(step));
        if (gFailedSlot) break;
    }
    // Release down to zero: the deleting destructor frees the folder and releases every reference.
    gLog.clear();
    Blob last;
    while (refs > 0) {
        last.push_back(CallSlot(face4, 2));
        --refs;
    }
    last.insert(last.end(), gLog.begin(), gLog.end());
    DumpCounts(last);
    out.steps.push_back(std::move(last));
    gFolder = nullptr;
    return out;
}

void Compare(difftest::Context &ctx, const RunResult &a, const RunResult &b, uint32_t seed, const std::vector<Op> &ops)
{
    ++ctx.cases;
    for (size_t i = 0; i < a.steps.size() && i < b.steps.size(); ++i) {
        if (a.steps[i] == b.steps[i]) continue;
        size_t at = 0;
        while (at < a.steps[i].size() && at < b.steps[i].size() && a.steps[i][at] == b.steps[i][at]) ++at;
        if (GetEnvironmentVariableA("FOLDER_DIFF", nullptr, 0)) {
            for (int s = 0; s < 2; ++s) {
                const Blob &x = s ? b.steps[i] : a.steps[i];
                std::fprintf(stderr, "seed %u step %u %s:", seed, unsigned(i), s ? "ours" : "orig");
                for (size_t k = at > 30 ? at - 30 : 0; k < at + 30 && k < x.size(); ++k)
                    std::fprintf(stderr, k == at ? " [%08x]" : " %08x", x[k]);
                std::fprintf(stderr, "\n");
            }
        }
        const int code = i >= 1 && i - 1 < ops.size() ? ops[i - 1].code : -1;
        ctx.Fail("seed %u step %u (op %d): differ at word %u (sizes %u/%u): %08x vs %08x", seed, unsigned(i), code,
                 unsigned(at), unsigned(a.steps[i].size()), unsigned(b.steps[i].size()),
                 at < a.steps[i].size() ? a.steps[i][at] : 0, at < b.steps[i].size() ? b.steps[i][at] : 0);
        return;
    }
    if (a.steps.size() != b.steps.size()) ctx.Fail("seed %u: step counts differ", seed);
}

void RunSeeds(difftest::Context &ctx, uint32_t first, uint32_t count, int ops)
{
    Fixture fixture(ctx);
    for (uint32_t seed = first; seed < first + count; ++seed) {
        BuildWorld(seed);
        const std::vector<Op> list = MakeOps(seed, ops);
        char mark[64];
        std::snprintf(mark, sizeof(mark), "original: seed %u", seed);
        ctx.Mark(mark);
        const RunResult original = Run(ctx, 0, seed, list);
        std::snprintf(mark, sizeof(mark), "ours: seed %u", seed);
        ctx.Mark(mark);
        const RunResult ours = Run(ctx, 1, seed, list);
        Compare(ctx, original, ours, seed, list);
        if (ctx.failures.size() > 8) return;
    }
}

} // namespace ik
} // namespace

// Construction and the start/stop cycle: the factory 0x4d3280, the constructor 0x4cef20, QueryInterface 0x4d4bd0, Release
// 0x4d55e0 and the destructor 0x4cf710 / 0x4cfbf0, Init 0x4d3cb0 (LoadGlobals 0x4d64f0 and the message registration),
// Shutdown 0x4d1ea0 (ReleaseLotScripts 0x4d5610, ClearObjects 0x4d1f90, DetachObjectFully 0x4d2210), the neighbourhood
// messages (DoMessage 0x4d22b0) and the queries around them.
DIFF_TEST(ObjectFolder_Cycle, 0x4d3cb0)
{
    if (GUIDTranslation *t = NewGuidTranslation()) {
        ++ctx.cases;
        if (t->mRefCount != 1 || !t->mPairs.empty())
            ctx.Fail("NewGuidTranslation: mRefCount=%u pairs=%zu (expected 1, 0)", t->mRefCount, t->mPairs.size());
        t->Release();
    } else {
        ctx.Fail("NewGuidTranslation returned null");
    }
    ik::RunSeeds(ctx, 1, 120, 12);
}

// Random sequences of every slot of the three faces after Init: the finders and counters, the multi-tile finders 0x4d3b90 /
// 0x4d3380 / 0x4d3450 / 0x4d35c0, the loaders 0x4d41a0 / 0x4d43a0, RemoveObject 0x4d5680, the resource passes 0x4d6ee0 /
// 0x4d5b70 / 0x4d6d40 / 0x4d5930, the save table 0x4d46d0 / 0x4d49a0 / 0x4d4670, the import 0x4d0a20, AddLotObjectCopy
// 0x4d18d0, CollectTagged 0x4d4560, CollectByAttribute 0x4d3a00, GetPackageInfos 0x4d3300, the behaviour finder's slots
// (0x4d7130, 0x4d5240, 0x4d21e0, 0x4d5430, 0x4d5360, 0x4d6c70) and every message type.
DIFF_TEST(ObjectFolder_Slots, 0x4d22b0) { ik::RunSeeds(ctx, 1000, 200, 70); }

// The folder's internal text tokens are C++ literals (src/ts/cTSObjectFolderParts.h); each must equal the image's text at the
// address the original reads. This pins every literal whether or not a random world reaches it; the import's tile and
// lead suffixes (0x4d0a20), for one, reach only SetName, whose text the fakes log (object slots 10/25, record slot 15)
// and ObjectFolder_Import compares.
DIFF_TEST(ObjectFolder_Texts, 0x4d0a20)
{
    using namespace objectfolder;
    struct Text { uint32_t rva; const char *ours; };
    const Text kTexts[] = {
        {0xda6340, kGlobalText},       {0xdcd090, kPreloadSettingText}, {0xdcd0a4, kCustomSettingText},
        {0xdcd0dc, kScanSettingText},  {0xdcbc50, kPackagePatternText}, {0xd9f880, kSuffixSeparatorText},
        {0xdcd0f4, kCopyNumberFormat}, {0xdcd0f8, kTileFormat},         {0xdcd104, kLeadText},
    };
    for (const Text &t : kTexts) {
        ++ctx.cases;
        const char *image = GameAddress<const char>(t.rva);
        if (std::strcmp(image, t.ours) != 0) ctx.Fail("text at 0x%x: \"%s\" vs ours \"%s\"", t.rva, image, t.ours);
    }
}
