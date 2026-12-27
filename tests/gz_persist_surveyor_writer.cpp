// Differential tests for cGZPersistSurveyorWriter (COM class 0xbb194c78, vtable 0xe60e84).
// Covers creation, construction, deleting destruction, QueryInterface, AddRef/Release, WriteRoot, WriteSerialized,
// WriteObjectRef, WriteFlaggedObject, AddObject, GetCurrent, Clear, object/resource getters and index lookups,
// plus all folded Nop/getter vtable slots (including shared_vf_44c3b0).
#include "difftest.h"
#include "free_recorder.h"
#include "gz/cGZPersistSurveyorWriter.h"
#include "gz/cIGZOStream.h"
#include "rz/cRZNullStreams.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cSGResource.h"
#include "vt_pairs.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

enum EventKind : int64_t {
    kAddRef = 1,
    kRelease = 2,
    kQI = 3,
    kWrite = 4,
    kGetOwner = 5,
};

struct Event {
    int64_t kind;
    int64_t id;
    int64_t arg;
    bool operator==(const Event &) const = default;
};

std::vector<Event> gLog;

struct FakeNode : cIGZPersistResource2 {
    int id = 0;
    uint32_t refs = 10;
    void *owner = nullptr;
    bool qiMatch = true;
    std::vector<cIGZPersistSerializableReferent *> children;

    bool QueryInterface(uint32_t riid, void **ppvObj) override
    {
        gLog.push_back({kQI, id, static_cast<int64_t>(riid)});
        if (qiMatch && riid == cGZPersistBinaryReader::kSerializableIid && ppvObj != nullptr) {
            *ppvObj = static_cast<cIGZPersistSerializableReferent *>(this);
            AddRef();
            return true;
        }
        return false;
    }

    uint32_t AddRef() override
    {
        gLog.push_back({kAddRef, id, static_cast<int64_t>(refs + 1)});
        return ++refs;
    }

    uint32_t Release() override
    {
        gLog.push_back({kRelease, id, static_cast<int64_t>(refs - 1)});
        return --refs;
    }

    void Read(ifaces::cIGZPersistReader *) override {}
    cPersistTypeInfo GetTypeInfo() override { return {}; }

    void Write(ifaces::cIGZPersistWriter *writer) override
    {
        gLog.push_back({kWrite, id, static_cast<int64_t>(children.size())});
        auto *w = reinterpret_cast<cIGZPersistWriter *>(writer);
        for (auto *child : children) w->WriteFlaggedObject(child);
    }

    void *GetOwnerInfo() override
    {
        gLog.push_back({kGetOwner, id, 0});
        return owner;
    }

    cIGZPersistResource *GetPersistResourceConst() override { return nullptr; }
    cIGZPersistResource *GetPersistResource() override { return nullptr; }
};

struct FakeStream : cIGZUnknown {
    int id = 0;
    uint32_t refs = 10;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        gLog.push_back({kAddRef, id, static_cast<int64_t>(refs + 1)});
        return ++refs;
    }
    uint32_t Release() override
    {
        gLog.push_back({kRelease, id, static_cast<int64_t>(refs - 1)});
        return --refs;
    }
};

struct WriterSnap {
    uint32_t refCount = 0;
    void *stream = nullptr;
    void *root = nullptr;
    std::vector<void *> objects;
    std::vector<std::pair<void *, uint32_t>> objectIndex;
    std::vector<void *> resources;
    std::vector<std::pair<void *, uint32_t>> resourceIndex;
    std::vector<Event> log;

    bool operator==(const WriterSnap &) const = default;
};

WriterSnap Capture(const cGZPersistSurveyorWriter *w)
{
    WriterSnap s;
    s.refCount = w->mRefCount;
    s.stream = w->mStream.Get();
    s.root = w->mRoot.Get();
    for (const auto &r : w->mObjects) s.objects.push_back(r.Get());
    for (const auto &kv : w->mObjectIndex) s.objectIndex.emplace_back(kv.first, kv.second);
    for (const auto &r : w->mResources) s.resources.push_back(r.Get());
    for (const auto &kv : w->mResourceIndex) s.resourceIndex.emplace_back(kv.first, kv.second);
    s.log = gLog;
    return s;
}

template <typename Fn>
void CheckSame(difftest::Context &ctx, const char *label, const WriterSnap &a, const WriterSnap &b, Fn extra)
{
    if (!(a == b)) {
        ctx.Fail("%s: state/log mismatch (orig objs=%zu res=%zu log=%zu vs ours objs=%zu res=%zu log=%zu)", label,
                 a.objects.size(), a.resources.size(), a.log.size(), b.objects.size(), b.resources.size(),
                 b.log.size());
    }
    extra();
}

const void *ReadVptr(const void *obj)
{
    const void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

void WriteVptr(void *obj, const void *vt)
{
    std::memcpy(obj, &vt, sizeof(vt));
}

} // namespace

DIFF_TEST(cGZPersistSurveyorWriter_CreateConstructDestruct, 0x9b3170)
{
    using CreateFn = cGZPersistSurveyorWriter *(__cdecl *)();
    using CtorFn = cGZPersistSurveyorWriter *(__thiscall *)(void *);
    using DtorFn = cGZPersistSurveyorWriter *(__thiscall *)(void *, uint32_t);
    auto origCreate = ctx.Original<CreateFn>(0x9b3170);
    auto origCtor = ctx.Original<CtorFn>(0x9bf180);
    auto origDtor = ctx.Original<DtorFn>(0x9bf310);

    // 1. Create() factory
    cGZPersistSurveyorWriter *origObj = origCreate();
    cGZPersistSurveyorWriter *ourObj = cGZPersistSurveyorWriterAdapters::Create();
    if (origObj == nullptr || ourObj == nullptr) ctx.Fail("Create returned null");
    if (ReadVptr(origObj) != ctx.image.At<void>(cGZPersistSurveyorWriter::kVTable))
        ctx.Fail("orig Create vtable mismatch");
    if (ReadVptr(ourObj) != cGZPersistSurveyorWriter::OwnVTable())
        ctx.Fail("our Create vtable mismatch");
    gLog.clear();
    WriterSnap sa = Capture(origObj);
    WriterSnap sb = Capture(ourObj);
    CheckSame(ctx, "Create", sa, sb, [] {});
    origDtor(origObj, 1);
    cGZPersistSurveyorWriterAdapters::DeletingDestruct(ourObj, nullptr, 1);

    // 2. Construct + DeletingDestruct (flags=0 and flags=1) with populated members to verify destruction order.
    for (uint32_t flags : {0u, 1u}) {
        FakeNode root, n1, res1;
        FakeStream st;
        root.id = 1;
        n1.id = 2;
        res1.id = 3;
        st.id = 4;
        auto run = [&](bool useOrig) {
            root.refs = 10;
            n1.refs = 10;
            res1.refs = 10;
            st.refs = 10;
            gLog.clear();
            void *mem = ::operator new(sizeof(cGZPersistSurveyorWriter));
            std::memset(mem, 0xcd, sizeof(cGZPersistSurveyorWriter));
            auto *w = useOrig ? origCtor(mem)
                              : cGZPersistSurveyorWriterAdapters::Construct(
                                    static_cast<cGZPersistSurveyorWriter *>(mem), nullptr);
            *w->mStream.Out() = &st;
            st.AddRef();
            *w->mRoot.Out() = &root;
            root.AddRef();
            w->mObjects.push_back(cGZPersistSurveyorWriter::Ref(&n1));
            w->mObjectIndex[&n1] = 0;
            w->mResources.push_back(cGZPersistSurveyorWriter::Ref(&res1));
            w->mResourceIndex[&res1] = 0;
            gLog.clear();
            auto *ret = useOrig ? origDtor(w, flags)
                                : cGZPersistSurveyorWriterAdapters::DeletingDestruct(w, nullptr, flags);
            if (ret != w) ctx.Fail("DeletingDestruct returned wrong pointer");
            if ((flags & 1u) == 0) ::operator delete(mem, sizeof(cGZPersistSurveyorWriter));
            return gLog;
        };
        auto la = run(true);
        auto lb = run(false);
        if (la != lb) ctx.Fail("DeletingDestruct(flags=%u) release order mismatch", flags);
        if (la.size() != 4) ctx.Fail("DeletingDestruct expected 4 releases, got %zu", la.size());
    }
}

DIFF_TEST(cGZPersistSurveyorWriter_QIAddRefReleaseAndSlots, 0x9bf640)
{
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using RelFn = uint32_t(__thiscall *)(void *);
    using CountFn = uint32_t(__thiscall *)(void *);
    using OwnerFn = void *(__thiscall *)(void *);
    using GetObjFn = cIGZPersistSerializableReferent *(__thiscall *)(void *, uint32_t);
    auto origQi = ctx.Original<QiFn>(0x9bf640);
    auto origRel = ctx.Original<RelFn>(0x9bf670);
    auto origGetOwner = ctx.Original<OwnerFn>(0x145770);
    auto origObjCount = ctx.Original<CountFn>(0x806c60);
    auto origGetObj = ctx.Original<GetObjFn>(0x808d30);
    auto origResCount = ctx.Original<CountFn>(0x44c3b0);

    static const uint32_t kIids[] = {0, 1, 0x1b0aab0e, 0x9b194c66, 0x12345678, 0xffffffffu};
    for (uint32_t iid : kIids) {
        for (bool nullOut : {false, true}) {
            auto run = [&](int mode) {
                cGZPersistSurveyorWriter w;
                w.mRefCount = 5;
                void *out = reinterpret_cast<void *>(0xdeadbeef);
                void **pout = nullOut ? nullptr : &out;
                bool r = false;
                if (mode == 0) {
                    WriteVptr(&w, ctx.image.At<void>(cGZPersistSurveyorWriter::kVTable));
                    r = origQi(&w, iid, pout);
                    WriteVptr(&w, cGZPersistSurveyorWriter::OwnVTable());
                } else if (mode == 1) {
                    r = cGZPersistSurveyorWriterAdapters::QueryInterface(&w, nullptr, iid, pout);
                } else {
                    cIGZPersistSurveyorWriter *iface = &w;
                    r = iface->QueryInterface(iid, pout);
                }
                return std::tuple<bool, uint32_t, bool>(r, w.mRefCount, out == &w);
            };
            auto a = run(0), b = run(1), c = run(2);
            if (a != b || a != c) ctx.Fail("QueryInterface mismatch for iid=0x%x nullOut=%d", iid, nullOut);
        }
    }

    // Release: count 2 -> 1 (alive), count 1 -> 0 (deletes).
    for (uint32_t startCount : {1u, 2u, 5u}) {
        auto run = [&](int mode) {
            auto *w = new cGZPersistSurveyorWriter();
            w->mRefCount = startCount;
            uint32_t r = 0;
            if (mode == 0) {
                WriteVptr(w, ctx.image.At<void>(cGZPersistSurveyorWriter::kVTable));
                r = origRel(w);
                if (r != 0) {
                    WriteVptr(w, cGZPersistSurveyorWriter::OwnVTable());
                    delete w;
                }
            } else if (mode == 1) {
                r = cGZPersistSurveyorWriterAdapters::Release(w, nullptr);
                if (r != 0) delete w;
            } else {
                cIGZPersistSurveyorWriter *iface = w;
                r = iface->Release();
                if (r != 0) delete w;
            }
            return r;
        };
        uint32_t a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("Release mismatch for count=%u", startCount);
    }

    // Exercise ALL remaining vtable slots through our compiler-emitted vtable (including folded shared_vf_44c3b0).
    cGZPersistSurveyorWriter w;
    cIGZPersistSurveyorWriter *iface = &w;
    if (iface->AddRef() != 1 || iface->AddRef() != 2) ctx.Fail("AddRef slot 1 mismatch");
    if (iface->SetUint8(1) != 0 || iface->SetSint8(-1) != 0 || iface->SetByte(2) != 0 || iface->SetSint16(-2) != 0 ||
        iface->SetUint16(3) != 0 || iface->SetSint32(-3) != 0 || iface->SetUint32(4) != 0 ||
        iface->SetFloat32(1.5f) != 0 || iface->SetFloat64(2.5) != 0 || iface->SetUint8Array(nullptr, 0) != 0 ||
        iface->SetBytesA(nullptr, 0) != 0 || iface->SetBytesB(nullptr, 0) != 0 ||
        iface->SetSint16Array(nullptr, 0) != 0 || iface->SetUint16Array(nullptr, 0) != 0 ||
        iface->SetSint32Array(nullptr, 0) != 0 || iface->SetUint32Array(nullptr, 0) != 0 ||
        iface->SetFloat32Array(nullptr, 0) != 0 || iface->SetFloat64Array(nullptr, 0) != 0 ||
        iface->SetVoid(nullptr, 0) != 0 || iface->WriteRZCharStr("x") != 0 || iface->WriteGZStr(nullptr) != 0 ||
        iface->WriteTypeInfo(nullptr) != 0) {
        ctx.Fail("Nop write slot returned nonzero");
    }
    if (iface->GetGroup() != 0) ctx.Fail("GetGroup slot 30 mismatch");
    if (iface->GetOwner() != nullptr || origGetOwner(&w) != nullptr) ctx.Fail("GetOwner slot 32 null mismatch");
    if (iface->GetObjectCount() != 0 || origObjCount(&w) != 0) ctx.Fail("GetObjectCount slot 33 empty mismatch");

    // Verify GetOwner (slot 32, folded 0x145770) with a non-null root, plus GetObjectCount / GetObject (slots 33/34,
    // folded 0x806c60 / 0x808d30) and GetResourceCount (slot 36, folded 0x44c3b0) differentially against original.
    FakeNode r1, r2, r3;
    r1.id = 1;
    r2.id = 2;
    r3.id = 3;
    for (int n : {0, 1, 3}) {
        w.Clear();
        if (n >= 1) {
            *w.mRoot.Out() = &r1;
            r1.AddRef();
            w.mObjects.push_back(cGZPersistSurveyorWriter::Ref(&r1));
            w.mResources.push_back(cGZPersistSurveyorWriter::Ref(&r1));
        }
        if (n >= 2) {
            w.mObjects.push_back(cGZPersistSurveyorWriter::Ref(&r2));
            w.mResources.push_back(cGZPersistSurveyorWriter::Ref(&r2));
        }
        if (n >= 3) {
            w.mObjects.push_back(cGZPersistSurveyorWriter::Ref(&r3));
            w.mResources.push_back(cGZPersistSurveyorWriter::Ref(&r3));
        }
        void *origOwner = origGetOwner(&w);
        void *ourOwner = iface->GetOwner();
        void *expectedOwner = (n >= 1) ? static_cast<void *>(&r1) : nullptr;
        if (origOwner != ourOwner || ourOwner != expectedOwner)
            ctx.Fail("GetOwner mismatch: orig=%p ours=%p expected=%p", origOwner, ourOwner, expectedOwner);

        uint32_t origObjC = origObjCount(&w);
        uint32_t ourObjC = iface->GetObjectCount();
        if (origObjC != ourObjC || ourObjC != static_cast<uint32_t>(n))
            ctx.Fail("GetObjectCount mismatch: orig=%u ours=%u expected=%d", origObjC, ourObjC, n);
        for (uint32_t i = 0; i < ourObjC; ++i) {
            auto *origO = origGetObj(&w, i);
            auto *ourO = iface->GetObject(i);
            if (origO != ourO) ctx.Fail("GetObject(%u) mismatch: orig=%p ours=%p", i, origO, ourO);
        }

        uint32_t origC = origResCount(&w);
        uint32_t ourC = iface->GetResourceCount();
        if (origC != ourC || ourC != static_cast<uint32_t>(n))
            ctx.Fail("GetResourceCount mismatch: orig=%u ours=%u expected=%d", origC, ourC, n);
    }

    // Exercise WriteObjectRef (slot 26) through our vtable.
    FakeNode obj;
    obj.id = 77;
    obj.owner = &r1;
    obj.qiMatch = true;
    w.Clear();
    *w.mRoot.Out() = &r1;
    r1.AddRef();
    iface->WriteObjectRef(&obj);
    if (iface->GetObjectCount() != 1 || iface->GetObject(0) != &obj) ctx.Fail("WriteObjectRef slot 26 failed");
    obj.qiMatch = false;
    iface->WriteObjectRef(&obj);
    iface->WriteObjectRef(nullptr);
    if (iface->GetObjectCount() != 1) ctx.Fail("WriteObjectRef should ignore null/non-QI objects");
}

DIFF_TEST(cGZPersistSurveyorWriter_WriteAndQueryOps, 0x9bf7c0)
{
    using WriteRootFn = void(__thiscall *)(void *, cIGZPersistResource2 *, cIGZOStream *, cIGZUnknown *);
    using WriteSerFn = void(__thiscall *)(void *, cIGZPersistSerializableReferent *);
    using WriteFlagFn = void(__thiscall *)(void *, cIGZPersistSerializableReferent *);
    using AddObjFn = void(__thiscall *)(void *, cIGZPersistSerializableReferent *);
    using ClearFn = void(__thiscall *)(void *);
    using GetIdxFn = uint32_t(__thiscall *)(void *, void *);
    using GetResFn = void *(__thiscall *)(void *, uint32_t);
    using GetCurFn = cIGZOStream *(__thiscall *)(void *);

    auto origWriteRoot = ctx.Original<WriteRootFn>(0x9bf7c0);
    auto origWriteSer = ctx.Original<WriteSerFn>(0x9bf690);
    auto origWriteFlag = ctx.Original<WriteFlagFn>(0x9bf6b0);
    auto origAddObj = ctx.Original<AddObjFn>(0x9bf370);
    auto origClear = ctx.Original<ClearFn>(0x9bf410);
    auto origObjIdx = ctx.Original<GetIdxFn>(0x9bf560);
    auto origResIdx = ctx.Original<GetIdxFn>(0x9bf510);
    auto origGetRes = ctx.Original<GetResFn>(0x9bf500);
    auto origGetCur = ctx.Original<GetCurFn>(0x9bf5b0);

    std::mt19937 rng(0x9bf7c0);
    for (int trial = 0; trial < 200; ++trial) {
        FakeNode nodes[6];
        FakeNode foreignOwners[3];
        FakeStream streams[2];
        for (int i = 0; i < 6; ++i) nodes[i].id = 10 + i;
        for (int i = 0; i < 3; ++i) foreignOwners[i].id = 50 + i;
        for (int i = 0; i < 2; ++i) streams[i].id = 80 + i;

        FakeNode *root = &nodes[0];
        root->owner = root;
        for (int i = 1; i < 6; ++i) {
            nodes[i].owner = (rng() % 3 == 0) ? static_cast<void *>(&foreignOwners[rng() % 3]) : static_cast<void *>(root);
        }
        // Build a small random graph including cycles, duplicates, and null children.
        for (int i = 0; i < 6; ++i) {
            nodes[i].children.clear();
            int deg = rng() % 4;
            for (int k = 0; k < deg; ++k) {
                if (rng() % 6 == 0) nodes[i].children.push_back(nullptr);
                else nodes[i].children.push_back(&nodes[rng() % 6]);
            }
        }
        FakeStream *initStream = (rng() % 2 == 0) ? &streams[0] : nullptr;
        FakeStream *nextStream = (rng() % 3 == 0) ? initStream : ((rng() % 2 == 0) ? &streams[1] : nullptr);
        bool prePopulate = (rng() % 2 == 0);

        auto run = [&](int mode) {
            for (auto &n : nodes) n.refs = 100;
            for (auto &f : foreignOwners) f.refs = 100;
            for (auto &s : streams) s.refs = 100;
            cGZPersistSurveyorWriter w;
            if (initStream != nullptr) {
                *w.mStream.Out() = initStream;
                initStream->refs++;
            }
            if (prePopulate) {
                *w.mRoot.Out() = &nodes[5];
                nodes[5].refs++;
                w.mObjects.push_back(cGZPersistSurveyorWriter::Ref(&nodes[4]));
                w.mObjectIndex[&nodes[4]] = 0;
                w.mResources.push_back(cGZPersistSurveyorWriter::Ref(&foreignOwners[0]));
                w.mResourceIndex[&foreignOwners[0]] = 0;
            }
            gLog.clear();
            if (mode == 0) {
                WriteVptr(&w, ctx.image.At<void>(cGZPersistSurveyorWriter::kVTable));
                origWriteRoot(&w, root, reinterpret_cast<cIGZOStream *>(nextStream), nullptr);
                origWriteSer(&w, (rng() % 3 == 0) ? nullptr : &nodes[1]);
                origWriteFlag(&w, (rng() % 3 == 0) ? nullptr : &nodes[2]);
                origAddObj(&w, &nodes[3]);
                // Query indexes and getters before Clear.
                for (int i = 0; i < 6; ++i) {
                    uint32_t idx = origObjIdx(&w, &nodes[i]);
                    gLog.push_back({100, i, static_cast<int64_t>(idx)});
                }
                for (int i = 0; i < 3; ++i) {
                    uint32_t idx = origResIdx(&w, &foreignOwners[i]);
                    gLog.push_back({101, i, static_cast<int64_t>(idx)});
                }
                for (uint32_t i = 0; i < w.mResources.size(); ++i) {
                    void *rp = origGetRes(&w, i);
                    gLog.push_back({102, static_cast<int64_t>(i), static_cast<int64_t>(reinterpret_cast<uintptr_t>(rp))});
                }
                if (nextStream != nullptr) {
                    cIGZOStream *cur = origGetCur(&w);
                    if (cur != reinterpret_cast<cIGZOStream *>(nextStream)) ctx.Fail("orig GetCurrent mismatch");
                }
                if (trial % 4 == 0) origClear(&w);
                WriteVptr(&w, cGZPersistSurveyorWriter::OwnVTable());
            } else if (mode == 1) {
                cGZPersistSurveyorWriterAdapters::WriteRoot(&w, nullptr, root,
                                                            reinterpret_cast<cIGZOStream *>(nextStream), nullptr);
                cGZPersistSurveyorWriterAdapters::WriteSerialized(&w, nullptr, (rng() % 3 == 0) ? nullptr : &nodes[1]);
                cGZPersistSurveyorWriterAdapters::WriteFlaggedObject(&w, nullptr,
                                                                     (rng() % 3 == 0) ? nullptr : &nodes[2]);
                cGZPersistSurveyorWriterAdapters::AddObject(&w, nullptr, &nodes[3]);
                for (int i = 0; i < 6; ++i) {
                    uint32_t idx = cGZPersistSurveyorWriterAdapters::GetObjectIndex(&w, nullptr, &nodes[i]);
                    gLog.push_back({100, i, static_cast<int64_t>(idx)});
                }
                for (int i = 0; i < 3; ++i) {
                    uint32_t idx = cGZPersistSurveyorWriterAdapters::GetResourceIndex(&w, nullptr, &foreignOwners[i]);
                    gLog.push_back({101, i, static_cast<int64_t>(idx)});
                }
                for (uint32_t i = 0; i < w.mResources.size(); ++i) {
                    void *rp = cGZPersistSurveyorWriterAdapters::GetResource(&w, nullptr, i);
                    gLog.push_back({102, static_cast<int64_t>(i), static_cast<int64_t>(reinterpret_cast<uintptr_t>(rp))});
                }
                if (nextStream != nullptr) {
                    cIGZOStream *cur = cGZPersistSurveyorWriterAdapters::GetCurrent(&w, nullptr);
                    if (cur != reinterpret_cast<cIGZOStream *>(nextStream)) ctx.Fail("adapter GetCurrent mismatch");
                }
                if (trial % 4 == 0) cGZPersistSurveyorWriterAdapters::Clear(&w, nullptr);
            } else {
                cIGZPersistSurveyorWriter *iface = &w;
                iface->WriteRoot(root, reinterpret_cast<cIGZOStream *>(nextStream), nullptr);
                iface->WriteSerialized((rng() % 3 == 0) ? nullptr : &nodes[1]);
                iface->WriteFlaggedObject((rng() % 3 == 0) ? nullptr : &nodes[2]);
                w.AddObject(&nodes[3]);
                for (int i = 0; i < 6; ++i) {
                    uint32_t idx = iface->GetObjectIndex(&nodes[i]);
                    gLog.push_back({100, i, static_cast<int64_t>(idx)});
                }
                for (int i = 0; i < 3; ++i) {
                    uint32_t idx = iface->GetResourceIndex(&foreignOwners[i]);
                    gLog.push_back({101, i, static_cast<int64_t>(idx)});
                }
                for (uint32_t i = 0; i < iface->GetResourceCount(); ++i) {
                    void *rp = iface->GetResource(i);
                    gLog.push_back({102, static_cast<int64_t>(i), static_cast<int64_t>(reinterpret_cast<uintptr_t>(rp))});
                }
                if (nextStream != nullptr) {
                    cIGZOStream *cur = iface->GetCurrent();
                    if (cur != reinterpret_cast<cIGZOStream *>(nextStream)) ctx.Fail("vtable GetCurrent mismatch");
                }
                if (trial % 4 == 0) iface->Clear();
            }
            return Capture(&w);
        };

        auto seed = rng();
        rng.seed(seed);
        WriterSnap a = run(0);
        rng.seed(seed);
        WriterSnap b = run(1);
        rng.seed(seed);
        WriterSnap c = run(2);
        CheckSame(ctx, "WriteAndQueryOps (orig vs adapter)", a, b, [] {});
        CheckSame(ctx, "WriteAndQueryOps (orig vs vtable)", a, c, [] {});
    }

    // GetCurrent when mStream == nullptr: both return a valid singleton cRZNullOStream with refcount == 1.
    {
        cGZPersistSurveyorWriter w;
        cIGZOStream *s1 = cGZPersistSurveyorWriterAdapters::GetCurrent(&w, nullptr);
        cIGZOStream *s2 = w.GetCurrent();
        if (s1 == nullptr || s1 != s2) ctx.Fail("our GetCurrent null-stream singleton mismatch");
        if (s1->AddRef() != 2 || s1->Release() != 1)
            ctx.Fail("our GetCurrent null-stream refcount check failed");

        // Explicit narrowing vs ORIGINAL-BUG (0x9bf80d): original dereferences mObjects[i] unchecked when root == nullptr;
        // ours guards `if (obj != nullptr)` so WriteRoot(nullptr) is safe (not run on the original side).
        w.WriteRoot(nullptr, nullptr, nullptr);
        if (w.GetObjectCount() != 1 || w.GetObject(0) != nullptr) ctx.Fail("WriteRoot(nullptr) unexpected state");
    }
}
