#pragma once
// Headless SimAntics BHAV execution environment for standalone/bhav_run.cpp (lane 261219j).
// Wires the real persistence, BHAV/BCON resource loading, behavior scope resolution, and SimAntics interpreter with
// zero game-image references:
//   - cGZDBSegmentPackedFile (read-only package access to objects.package)
//   - cTSBehaviorTree::Read + cTSBehaviorNode + XPrimParam
//   - cTSBehavior (Global / Private / Semi-Global tree & BCON resolution)
//   - cTSTreeSim + cTSTreeStack + cTSTreeStackElem + SimOperandSource::Read + DispatchPrimitive
//   - Custom CleanPrimHandlers() registering all verified image-free primitives without pulling in unmerged
//     PrimGenericSimCall / PrimAA6D / PrimX2E / EdithObjectTestSim files.

#include "game/owned.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cIGZPersistResourceKeyFilter.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cITSObjectSelectorStub.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSObjectStub.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "simantics/BconTable.h"
#include "simantics/OperandReader.h"
#include "simantics/PrimDispatch.h"
#include "simantics/PrimExpression.h"
#include "simantics/PrimHandlers.h"
#include "simantics/PrimMid.h"
#include "simantics/PrimR.h"
#include "simantics/PrimS.h"
#include "simantics/PrimSetToNext.h"
#include "simantics/PrimT.h"
#include "simantics/PrimW.h"
#include "simantics/SimTraceLog.h"
#include "simantics/TreeFrame.h"
#include "simantics/TreeSim.h"
#include "simantics/TreeSimGlobals.h"
#include "simantics/TreeStack.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorNode.h"
#include "simantics/cTSBehaviorTree.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectFileRef.h"

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace bhavrun {

constexpr uint32_t kTypeBhav = 0x42484156u; // "BHAV"
constexpr uint32_t kTypeBcon = 0x42434f4eu; // "BCON"
constexpr uint32_t kGroupGlobal = 0x7fd46cd0u;
constexpr uint32_t kIidUnknown = 1u;
constexpr uint32_t kIStreamIid = 0x051b11bdu;
constexpr uint32_t kIidPerson = 0x5a69d3d5u;
constexpr uint32_t kGlobalsServiceId = 0x7a3e667du;
constexpr uint32_t kGlobalsIid = cITSGlobals::kIid;
constexpr uint32_t kServiceCId = 0xdae3783fu;
constexpr uint32_t kServiceCIid = 0xdae3783eu;

constexpr uint32_t kFlagDeleted = 0x10000u;
constexpr uint32_t kFlagHidden = 0x20000u;
constexpr uint32_t kAttrCategory = 0x3bu;
constexpr int16_t kErrorUnknownOpcode = 5;

[[noreturn]] inline void Unexpected(const char *who, const char *what)
{
    std::fprintf(stderr, "bhav_run: unexpected %s call: %s\n", who, what);
    std::abort();
}

// ---- Clean image-free primitive table -----------------------------------------------------------------------------

template <typename T, uint32_t (T::*M)(void *, const PrimParamView *)>
inline uint32_t ViaPrim(void *subject, void *frame, void *param)
{
    return (static_cast<T *>(subject)->*M)(frame, static_cast<const PrimParamView *>(param));
}

inline uint32_t ViaExpressionPrim(void *subject, void *frame, void *param)
{
    return static_cast<uint32_t>(
        static_cast<ExpressionPrimitive *>(subject)->Execute(frame, static_cast<ExpressionParam *>(param)));
}

inline uint32_t ViaSetToNextPrim(void *subject, void *frame, void *param)
{
    return static_cast<SetToNextObject *>(subject)->SetToNext(frame, param);
}

// Registers all verified, image-free object primitives while bypassing DefaultPrimHandlers() so unmerged
// PrimGenericSimCall / PrimAA6D / PrimAA70 / PrimX2E / PrimRPush (EdithObjectTestSim) TUs stay unlinked.
inline const PrimHandlerTable &CleanPrimHandlers()
{
    static const PrimHandlerTable table = [] {
        PrimHandlerTable t{};
        auto &h = t.mByOpcode;
        h[0x00] = ViaPrim<PrimMidObject, &PrimMidObject::Idle>;
        h[0x02] = ViaExpressionPrim;
        h[0x07] = ViaPrim<PrimObject, &PrimObject::Prim07>;
        h[0x08] = ViaPrim<PrimObject, &PrimObject::Random>;
        // 0x0a: handled inline by DispatchPrimitive.
        h[0x0b] = ViaPrim<PrimMidObject, &PrimMidObject::DistanceTo>;
        h[0x0c] = ViaPrim<PrimMidObject, &PrimMidObject::DirectionTo>;
        h[0x0e] = ViaPrim<PrimRObject, &PrimRObject::Prim0E>;
        h[0x0f] = ViaPrim<PrimObject, &PrimObject::Prim0F>;
        h[0x12] = ViaPrim<PrimRObject, &PrimRObject::Prim12>;
        h[0x14] = ViaPrim<PrimMidObject, &PrimMidObject::Prim14>;
        h[0x19] = ViaPrim<PrimMidObject, &PrimMidObject::Budget>;
        h[0x1a] = ViaPrim<PrimRObject, &PrimRObject::Prim1A>;
        h[0x1c] = ViaPrim<PrimRObject, &PrimRObject::Prim1C>;
        h[0x1f] = ViaSetToNextPrim;
        h[0x20] = ViaPrim<PrimMidObject, &PrimMidObject::Prim20>;
        h[0x21] = ViaPrim<PrimMidObject, &PrimMidObject::Prim21>;
        h[0x22] = ViaPrim<PrimSObject, &PrimSObject::Prim22>;
        h[0x23] = ViaPrim<PrimMidObject, &PrimMidObject::Prim23>;
        h[0x24] = ViaPrim<PrimTObject, &PrimTObject::Prim24>;
        h[0x2a] = ViaPrim<PrimSObject, &PrimSObject::Prim2A>;
        h[0x30] = ViaPrim<PrimMidObject, &PrimMidObject::Prim30>;
        h[0x31] = ViaPrim<PrimSObject, &PrimSObject::Prim31>;
        h[0x32] = ViaPrim<PrimSObject, &PrimSObject::Prim32>;
        h[0x33] = ViaPrim<PrimWObject, &PrimWObject::Prim33>;
        h[0x71] = ViaPrim<PrimTObject, &PrimTObject::Prim71>;
        h[0x76] = ViaPrim<PrimTObject, &PrimTObject::Prim76>;
        h[0x77] = ViaPrim<PrimSObject, &PrimSObject::Prim77>;
        h[0x7a] = ViaPrim<PrimMidObject, &PrimMidObject::OnTimer>;
        h[0x7b] = ViaPrim<PrimSObject, &PrimSObject::Prim7B>;
        h[0x7c] = ViaPrim<PrimSObject, &PrimSObject::Prim7C>;
        h[0x7e] = ViaPrim<PrimMidObject, &PrimMidObject::Prim7E>;
        return t;
    }();
    return table;
}

// ---- Minimal BCON resource stand-in (IID 0x5b267c89, read at runtime from objects.package) ------------------------
// Accepted standalone stand-in until cTSBehaviorConstants (0x469ef0) has its own src/ lane; reads shipped BCON bytes
// directly from objects.package via real cGZDBSegmentPackedFile::OpenRecord + cIGZIStream.

// Vtable matches BconTable (slots 0..2 cIGZUnknown, slot 9 GetCount, slot 11 GetValue, slot 13 GetName).
class BhavBconTable final : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown || iid == kBconTableInterfaceId) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        if (mRefCount <= 1) {
            delete this;
            return 0;
        }
        return --mRefCount;
    }

    virtual void Slot3() { Unexpected("BconTable", "slot3"); }
    virtual void Slot4() { Unexpected("BconTable", "slot4"); }
    virtual void Slot5() { Unexpected("BconTable", "slot5"); }
    virtual void Slot6() { Unexpected("BconTable", "slot6"); }
    virtual void Slot7() { Unexpected("BconTable", "slot7"); }
    virtual void Slot8() { Unexpected("BconTable", "slot8"); }
    virtual int32_t GetCount() { return static_cast<int32_t>(mValues.size()); } // slot 9
    virtual void Slot10() { Unexpected("BconTable", "slot10"); }
    virtual int16_t GetValue(uint32_t index) // slot 11
    {
        return index < mValues.size() ? mValues[index] : int16_t(0);
    }
    virtual void Slot12() { Unexpected("BconTable", "slot12"); }
    virtual void GetName(cIGZString *out) // slot 13
    {
        if (out) out->FromChar(mName.c_str());
    }

    bool Read(ifaces::cIGZIStream *stream)
    {
        char nameBuf[64] = {};
        stream->GetVoid(nameBuf, 64);
        const char *end = std::find(nameBuf, nameBuf + 64, '\0');
        mName.assign(nameBuf, static_cast<size_t>(end - nameBuf));
        uint16_t flagAndCount = 0;
        stream->GetUint16(&flagAndCount);
        const uint16_t count = static_cast<uint16_t>(flagAndCount & 0x7fffu);
        mValues.resize(count);
        for (uint16_t i = 0; i < count; ++i) {
            int16_t v = 0;
            stream->GetSint16(&v);
            mValues[i] = v;
        }
        return stream->GetError() == 0;
    }

    const std::string &Name() const { return mName; }
    const std::vector<int16_t> &Values() const { return mValues; }

private:
    uint32_t mRefCount = 0;
    std::string mName;
    std::vector<int16_t> mValues;
};

// ---- cEdithLanguage / cITSBehaviorPrimitives stand-in (slots 11 & 13 BCON operand decoders) -----------------------

// Slots 0..8 follow cITSBehaviorPrimitives; slots 11 & 13 match cEdithLanguage::vf11 (0x449e40) and vf13 (0x449ea0)
// called by SimOperandSource::Read for owners 0x1a (constant BCON) and 0x2f (temp-indexed BCON).
class BhavPrimitives final : public cITSBehaviorPrimitives {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void UnidentifiedSlot3() override { Unexpected("Primitives", "slot3"); }
    void UnidentifiedSlot4() override { Unexpected("Primitives", "slot4"); }
    void DescribeNode(cIGZUnknown *, uint32_t, cIGZUnknown *, cIGZString *) override { Unexpected("Primitives", "DescribeNode"); }
    void DescribePrimitive(cIGZUnknown *, uint32_t, uint32_t, cIGZString *) override
    {
        Unexpected("Primitives", "DescribePrimitive");
    }
    void GetPrimitiveName(uint32_t, cIGZString *) override { Unexpected("Primitives", "GetPrimitiveName"); }
    uint8_t CheckNode(cITSBehaviorNode *) override { return 1; }

    virtual void Slot9() { Unexpected("Primitives", "slot9"); }
    virtual void Slot10() { Unexpected("Primitives", "slot10"); }

    // Slot 11 (cEdithLanguage::vf11, 0x449e40, verified via disasm): decode owner 0x1a (constant BCON id).
    // Original writes 16-bit tableId via `mov word ptr [eax], cx` (0x449e91) and 32-bit index via `mov dword ptr [eax], esi`
    // (0x449e98), returning 1 in al (`ret 0xc`). OperandReader passes slotValue as uint32_t* and forwards it to
    // cTSBehavior::GetConstants, which reads int16_t(id), so preserving the 16-bit store matches the original ABI.
    virtual uint8_t DecodeBconConst(uint32_t id, uint32_t *outTableId, int32_t *outIndex)
    {
        const int32_t s = static_cast<int16_t>(id);
        const int32_t scope = (s >> 13) & 3;
        uint16_t base = 0;
        switch (scope) {
        case 0: base = 0x1000u; break;
        case 1: base = 0x2000u; break;
        case 2: base = 0x0100u; break;
        default: return 0;
        }
        const uint16_t tableId = static_cast<uint16_t>(
            base | ((static_cast<int32_t>(id) >> 7) & 0x3f) | ((static_cast<int32_t>(id) >> 9) & 0x40));
        *reinterpret_cast<uint16_t *>(outTableId) = tableId;
        *outIndex = s & 0x7f;
        return 1;
    }

    virtual void Slot12() { Unexpected("Primitives", "slot12"); }

    // Slot 13 (cEdithLanguage::vf13, 0x449ea0, verified via disasm): decode owner 0x2f (temp-indexed BCON id).
    // Original writes 16-bit tableId via `mov word ptr [eax], cx` (0x449ee5) and 16-bit tempIndex via `mov word ptr [eax], dx`
    // (0x449eec), returning 1 in al (`ret 0xc`). OperandReader reads both low 16 bits.
    virtual uint8_t DecodeBconTemp(uint32_t id, uint32_t *outTableId, uint32_t *outTempIndex)
    {
        const uint32_t scope = static_cast<uint16_t>(id) >> 13;
        uint16_t base = 0;
        switch (scope) {
        case 0: base = 0x1000u; break;
        case 1: base = 0x2000u; break;
        case 2: base = 0x0100u; break;
        default: return 0;
        }
        const uint16_t tableId = static_cast<uint16_t>(base + ((static_cast<int32_t>(id) >> 3) & 0x3ff));
        *reinterpret_cast<uint16_t *>(outTableId) = tableId;
        *reinterpret_cast<uint16_t *>(outTempIndex) = static_cast<uint16_t>(id & 7u);
        return 1;
    }
};

// ---- Minimal cITSObjectFileRef stand-in for cTSBehavior scope groups ----------------------------------------------

class BhavFileRef final : public cITSObjectFileRef {
public:
    BhavFileRef(uint32_t group, const char *displayName) : mGroup(group), mName(displayName) {}

    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown || iid == cITSObjectFileRef::kIid) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override
    {
        if (mRefCount <= 1) {
            delete this;
            return 0;
        }
        return --mRefCount;
    }

    int32_t CreatePackageFile(cIGZString *) override { Unexpected("FileRef", "CreatePackageFile"); }
    int32_t DeletePackageFile(cIGZString *) override { Unexpected("FileRef", "DeletePackageFile"); }
    int32_t Open(uint32_t, uint32_t) override { Unexpected("FileRef", "Open"); }
    int32_t BindFile(cIGZString *, uint32_t) override { Unexpected("FileRef", "BindFile"); }
    int32_t Reopen() override { Unexpected("FileRef", "Reopen"); }
    int32_t Close(bool) override { Unexpected("FileRef", "Close"); }
    bool HasWritableSegment() override { return false; }
    uint32_t GetPackedFileKind() override { return 0; }
    uint32_t GetGroup() override { return mGroup; }
    int32_t GetPath(cIGZString *) override { Unexpected("FileRef", "GetPath"); }
    void GetFileName(cIGZString *out) override
    {
        if (out) out->FromChar(mName.c_str());
    }
    int32_t GetDisplayName(cIGZString *out) override
    {
        if (out) out->FromChar(mName.c_str());
        return 0;
    }
    void SetName(cIGZString *) override {}
    bool IsOpen() override { return true; }
    uint32_t GetPackedFileGroup() override { return mGroup; }
    bool OpenRecordByKey(const cGZPersistResourceKey *, cITSPersistDBRecord **) override { return false; }
    bool OpenRecord(uint32_t, uint32_t, cITSPersistDBRecord **) override { return false; }
    bool GetResourceName(uint32_t, uint32_t, cIGZString *) override { return false; }
    bool OpenRecordByName(uint32_t, cIGZString *, cITSPersistDBRecord **) override { return false; }
    bool GetInstanceForName(uint32_t, cIGZString *, uint16_t *) override { return false; }
    void GetRecordName(cITSPersistDBRecord *, cIGZString *) override {}
    void GetRecordInstance(cITSPersistDBRecord *, uint16_t *) override {}
    void GetRecordType(cITSPersistDBRecord *, uint32_t *) override {}
    void MakeUniqueName(uint32_t, cIGZString *) override {}
    int32_t AddRecord(cITSPersistDBRecord *, uint32_t, uint32_t, cIGZString *, uint32_t) override { return -1; }
    int32_t CommitRecord(cITSPersistDBRecord *) override { return -1; }
    int32_t DeleteRecord(cITSPersistDBRecord *) override { return -1; }
    int32_t CommitRecordAs(cITSPersistDBRecord *, uint32_t, uint32_t, cIGZString *, uint32_t) override { return -1; }

private:
    uint32_t mRefCount = 0;
    uint32_t mGroup;
    std::string mName;
};

// ---- Combined SimServiceC + PersonServices stand-in ---------------------------------------------------------------
// Serves GetCachedSingletonC() (cTSBehavior::GetTree/GetConstants via slot 72) and cTSTreeSim::mServiceC
// (cTSTreeSim + 0x44 = BhavObject + 0x48: CallTree error-path slot 18 IsEnabled, PrimObject::Random slot 55 GetRandom).

class BhavServiceC final : public cIGZUnknown {
public:
    BhavServiceC() = default;
    ~BhavServiceC() { ClearCache(); }

    void SetSegment(cIGZPersistDBSegment *segment) { mSegment = segment; }
    void SeedRandom(uint32_t seed) { mRandom.Seed(seed); }
    cRZRandom &Random() { return mRandom; }

    void ClearCache()
    {
        for (auto &kv : mTrees) kv.second->Release();
        mTrees.clear();
        for (auto &kv : mBcons) kv.second->Release();
        mBcons.clear();
    }

    BhavBconTable *GetBconDirect(uint32_t group, uint32_t instance)
    {
        void *out = nullptr;
        uint32_t key[4] = {kTypeBcon, group, instance, 0u};
        if (!GetResource(key, kBconTableInterfaceId, &out) || !out) return nullptr;
        auto *const table = static_cast<BhavBconTable *>(out);
        table->Release(); // cache holds its own reference
        return table;
    }

    cITSBehaviorTree *GetTreeDirect(uint32_t group, uint32_t instance)
    {
        void *out = nullptr;
        uint32_t key[4] = {kTypeBhav, group, instance, 0u};
        if (!GetResource(key, cTSBehaviorTree::kIidTree, &out) || !out) return nullptr;
        auto *const tree = static_cast<cITSBehaviorTree *>(out);
        tree->Release(); // cache holds its own reference
        return tree;
    }

    // cIGZUnknown (slots 0..2)
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown || iid == kServiceCIid) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    // Slots 3..17
    virtual void Slot3() { Unexpected("ServiceC", "slot3"); }
    virtual void Slot4() { Unexpected("ServiceC", "slot4"); }
    virtual void Slot5() { Unexpected("ServiceC", "slot5"); }
    virtual void Slot6() { Unexpected("ServiceC", "slot6"); }
    virtual void Slot7() { Unexpected("ServiceC", "slot7"); }
    virtual void Slot8() { Unexpected("ServiceC", "slot8"); }
    virtual void Slot9() { Unexpected("ServiceC", "slot9"); }
    virtual void Slot10() { Unexpected("ServiceC", "slot10"); }
    virtual void Slot11() { Unexpected("ServiceC", "slot11"); }
    virtual void Slot12() { Unexpected("ServiceC", "slot12"); }
    virtual void Slot13() { Unexpected("ServiceC", "slot13"); }
    virtual void Slot14() { Unexpected("ServiceC", "slot14"); }
    virtual void Slot15() { Unexpected("ServiceC", "slot15"); }
    virtual void Slot16() { Unexpected("ServiceC", "slot16"); }
    virtual void Slot17() { Unexpected("ServiceC", "slot17"); }
    // Slot 18: SimServiceC::IsEnabled
    virtual uint8_t IsEnabled() { return 0; }
    // Slots 19..54
    virtual void Slot19() { Unexpected("ServiceC", "slot19"); }
    virtual void Slot20() { Unexpected("ServiceC", "slot20"); }
    virtual void Slot21() { Unexpected("ServiceC", "slot21"); }
    virtual void Slot22() { Unexpected("ServiceC", "slot22"); }
    virtual void Slot23() { Unexpected("ServiceC", "slot23"); }
    virtual void Slot24() { Unexpected("ServiceC", "slot24"); }
    virtual void Slot25() { Unexpected("ServiceC", "slot25"); }
    virtual void Slot26() { Unexpected("ServiceC", "slot26"); }
    virtual void Slot27() { Unexpected("ServiceC", "slot27"); }
    virtual void Slot28() { Unexpected("ServiceC", "slot28"); }
    virtual void Slot29() { Unexpected("ServiceC", "slot29"); }
    virtual void Slot30() { Unexpected("ServiceC", "slot30"); }
    virtual void Slot31() { Unexpected("ServiceC", "slot31"); }
    virtual void Slot32() { Unexpected("ServiceC", "slot32"); }
    virtual void Slot33() { Unexpected("ServiceC", "slot33"); }
    virtual void Slot34() { Unexpected("ServiceC", "slot34"); }
    virtual void Slot35() { Unexpected("ServiceC", "slot35"); }
    virtual void Slot36() { Unexpected("ServiceC", "slot36"); }
    virtual void Slot37() { Unexpected("ServiceC", "slot37"); }
    virtual void Slot38() { Unexpected("ServiceC", "slot38"); }
    virtual void Slot39() { Unexpected("ServiceC", "slot39"); }
    virtual void Slot40() { Unexpected("ServiceC", "slot40"); }
    virtual void Slot41() { Unexpected("ServiceC", "slot41"); }
    virtual void Slot42() { Unexpected("ServiceC", "slot42"); }
    virtual void Slot43() { Unexpected("ServiceC", "slot43"); }
    virtual void Slot44() { Unexpected("ServiceC", "slot44"); }
    virtual void Slot45() { Unexpected("ServiceC", "slot45"); }
    virtual void Slot46() { Unexpected("ServiceC", "slot46"); }
    virtual void Slot47() { Unexpected("ServiceC", "slot47"); }
    virtual void Slot48() { Unexpected("ServiceC", "slot48"); }
    virtual void Slot49() { Unexpected("ServiceC", "slot49"); }
    virtual void Slot50() { Unexpected("ServiceC", "slot50"); }
    virtual void Slot51() { Unexpected("ServiceC", "slot51"); }
    virtual void Slot52() { Unexpected("ServiceC", "slot52"); }
    virtual void Slot53() { Unexpected("ServiceC", "slot53"); }
    virtual void Slot54() { Unexpected("ServiceC", "slot54"); }
    // Slot 55: PersonServices::GetRandom
    virtual void *GetRandom() { return &mRandom; }
    // Slots 56..71
    virtual void Slot56() { Unexpected("ServiceC", "slot56"); }
    virtual void Slot57() { Unexpected("ServiceC", "slot57"); }
    virtual void Slot58() { Unexpected("ServiceC", "slot58"); }
    virtual void Slot59() { Unexpected("ServiceC", "slot59"); }
    virtual void Slot60() { Unexpected("ServiceC", "slot60"); }
    virtual void Slot61() { Unexpected("ServiceC", "slot61"); }
    virtual void Slot62() { Unexpected("ServiceC", "slot62"); }
    virtual void Slot63() { Unexpected("ServiceC", "slot63"); }
    virtual void Slot64() { Unexpected("ServiceC", "slot64"); }
    virtual void Slot65() { Unexpected("ServiceC", "slot65"); }
    virtual void Slot66() { Unexpected("ServiceC", "slot66"); }
    virtual void Slot67() { Unexpected("ServiceC", "slot67"); }
    virtual void Slot68() { Unexpected("ServiceC", "slot68"); }
    virtual void Slot69() { Unexpected("ServiceC", "slot69"); }
    virtual void Slot70() { Unexpected("ServiceC", "slot70"); }
    virtual void Slot71() { Unexpected("ServiceC", "slot71"); }
    // Slot 72: SimServiceC::GetResource
    virtual uint8_t GetResource(void *rawKey, uint32_t iid, void **out)
    {
        if (!rawKey || !out || !mSegment) return 0;
        *out = nullptr;
        const auto *const words = static_cast<const uint32_t *>(rawKey);
        const uint32_t type = words[0];
        const uint32_t group = words[1];
        const uint32_t instance = words[2] & 0xffffu;
        const std::pair<uint32_t, uint32_t> cacheKey{group, instance};

        if (type == kTypeBhav && iid == cTSBehaviorTree::kIidTree) {
            auto it = mTrees.find(cacheKey);
            if (it == mTrees.end()) {
                cTSBehaviorTree *const loaded = LoadBhav(group, instance);
                if (!loaded) return 0;
                it = mTrees.emplace(cacheKey, loaded).first;
            }
            it->second->AddRef();
            *out = static_cast<cITSBehaviorTree *>(it->second);
            return 1;
        }
        if (type == kTypeBcon && iid == kBconTableInterfaceId) {
            auto it = mBcons.find(cacheKey);
            if (it == mBcons.end()) {
                BhavBconTable *const loaded = LoadBcon(group, instance);
                if (!loaded) return 0;
                it = mBcons.emplace(cacheKey, loaded).first;
            }
            it->second->AddRef();
            *out = it->second;
            return 1;
        }
        return 0;
    }

private:
    cTSBehaviorTree *LoadBhav(uint32_t group, uint32_t instance)
    {
        const cGZPersistResourceKey key{kTypeBhav, group, instance, 0u};
        cIGZPersistDBRecord *record = nullptr;
        if (!mSegment->OpenRecord(key, &record, 1) || !record) return nullptr;
        void *streamVoid = nullptr;
        cTSBehaviorTree *tree = nullptr;
        if (record->QueryInterface(kIStreamIid, &streamVoid) && streamVoid) {
            auto *const stream = static_cast<ifaces::cIGZIStream *>(streamVoid);
            tree = cTSBehaviorTree::Create();
            tree->AddRef();
            if (!tree->Read(stream)) {
                tree->Release();
                tree = nullptr;
            }
            As<cIGZUnknown>(streamVoid)->Release();
        }
        mSegment->CloseRecord(record);
        return tree;
    }

    BhavBconTable *LoadBcon(uint32_t group, uint32_t instance)
    {
        const cGZPersistResourceKey key{kTypeBcon, group, instance, 0u};
        cIGZPersistDBRecord *record = nullptr;
        if (!mSegment->OpenRecord(key, &record, 1) || !record) return nullptr;
        void *streamVoid = nullptr;
        BhavBconTable *bcon = nullptr;
        if (record->QueryInterface(kIStreamIid, &streamVoid) && streamVoid) {
            auto *const stream = static_cast<ifaces::cIGZIStream *>(streamVoid);
            bcon = new BhavBconTable();
            bcon->AddRef();
            if (!bcon->Read(stream)) {
                bcon->Release();
                bcon = nullptr;
            }
            As<cIGZUnknown>(streamVoid)->Release();
        }
        mSegment->CloseRecord(record);
        return bcon;
    }

    cIGZPersistDBSegment *mSegment = nullptr;
    cRZRandom mRandom;
    std::map<std::pair<uint32_t, uint32_t>, cTSBehaviorTree *> mTrees;
    std::map<std::pair<uint32_t, uint32_t>, BhavBconTable *> mBcons;
};

// ---- Combined GscGate + cTSSimulator stand-in ---------------------------------------------------------------------
// Serves cITSGlobals::GetSimulator() and cTSTreeSim::mGate:
//   slots 0..2: cIGZUnknown (AddRef/Release for cRZAutoRefCount<cIGZUnknown>)
//   slot 14:    cTSSimulator::GetTickFlags (PrimMidObject::Idle checks (flags & 6) != 0)
//   slot 15:    GscGate::GetWord / cTSSimulator::GetGlobal (TreeSimStep checks bit 0 of word 0x33)
//   slot 22:    GscGate::GetRunState
//   slot 23:    GscGate::SetRunState
//   slot 27:    GscGate::GetHaltRequest

class BhavSimulator final : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    virtual void Slot3() { Unexpected("Simulator", "slot3"); }
    virtual void Slot4() { Unexpected("Simulator", "slot4"); }
    virtual void Slot5() { Unexpected("Simulator", "slot5"); }
    virtual void Slot6() { Unexpected("Simulator", "slot6"); }
    virtual void Slot7() { Unexpected("Simulator", "slot7"); }
    virtual void Slot8() { Unexpected("Simulator", "slot8"); }
    virtual void Slot9() { Unexpected("Simulator", "slot9"); }
    virtual void Slot10() { Unexpected("Simulator", "slot10"); }
    virtual void Slot11() { Unexpected("Simulator", "slot11"); }
    virtual void Slot12() { Unexpected("Simulator", "slot12"); }
    virtual void Slot13() { Unexpected("Simulator", "slot13"); }
    virtual uint8_t GetTickFlags() { return mTickFlags; }                         // slot 14
    virtual int16_t GetWord(uint32_t index) { return index < 64 ? mWords[index] : 0; } // slot 15
    virtual void Slot16() { Unexpected("Simulator", "slot16"); }
    virtual void Slot17() { Unexpected("Simulator", "slot17"); }
    virtual void Slot18() { Unexpected("Simulator", "slot18"); }
    virtual void Slot19() { Unexpected("Simulator", "slot19"); }
    virtual void Slot20() { Unexpected("Simulator", "slot20"); }
    virtual void Slot21() { Unexpected("Simulator", "slot21"); }
    virtual uint32_t GetRunState() { return mRunState; }                          // slot 22
    virtual void SetRunState(uint32_t state) { mRunState = state; }               // slot 23
    virtual void Slot24() { Unexpected("Simulator", "slot24"); }
    virtual void Slot25() { Unexpected("Simulator", "slot25"); }
    virtual void Slot26() { Unexpected("Simulator", "slot26"); }
    virtual uint32_t GetHaltRequest() { return 0; }                               // slot 27

    uint8_t mTickFlags = 0x02u; // bit 1 set: ticking mode enabled for PrimMidObject::Idle
    uint32_t mRunState = 0;
    int16_t mWords[64] = {};
};

// ---- Object selector & Person data stand-ins ----------------------------------------------------------------------

class BhavObjectSelector final : public ifaces::cITSObjectSelectorStub<BhavObjectSelector> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unexpected(iface, slot); }

    bool QueryInterface(uint32_t iid, void *ppv) override
    {
        auto **const out = static_cast<void **>(ppv);
        if (!out) return false;
        if (iid == kIidUnknown) {
            *out = this;
            return true;
        }
        *out = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint32_t GetGUID() override { return mGuid; }
    void *GetMaster() override { return this; }
    void *FindDefinitionRecord() override { return this; }

    uint32_t mGuid = 0;
};

// Minimal cITSPerson face (IID 0x5a69d3d5): OperandReader owner 0x13 calls slot 12 for the 0xe7-element person-data table.
class BhavPersonFace final : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown || iid == kIidPerson) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    virtual void Slot3() { Unexpected("PersonFace", "slot3"); }
    virtual void Slot4() { Unexpected("PersonFace", "slot4"); }
    virtual void Slot5() { Unexpected("PersonFace", "slot5"); }
    virtual void Slot6() { Unexpected("PersonFace", "slot6"); }
    virtual void Slot7() { Unexpected("PersonFace", "slot7"); }
    virtual void Slot8() { Unexpected("PersonFace", "slot8"); }
    virtual void Slot9() { Unexpected("PersonFace", "slot9"); }
    virtual void Slot10() { Unexpected("PersonFace", "slot10"); }
    virtual void Slot11() { Unexpected("PersonFace", "slot11"); }
    virtual int16_t *GetPersonDataTable() { return mPersonData.data(); } // slot 12

    std::array<int16_t, 0xe7> mPersonData{};
};

// ---- Object registry (GscObjectTable + SimObjectTableLayout + PrimSetToNext ObjectListHead) -----------------------

class BhavObject;

struct BhavObjectListNode {
    BhavObjectListNode *next;
    BhavObjectListNode *prev;
    ifaces::cTSObject *value;
};

struct BhavObjectListHead {
    BhavObjectListNode *head;
};

class BhavObjectTable final : public ifaces::GscObjectTableStub<BhavObjectTable> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unexpected(iface, slot); }

    BhavObjectTable()
    {
        mSentinel.next = &mSentinel;
        mSentinel.prev = &mSentinel;
        mSentinel.value = nullptr;
        mListHead.head = &mSentinel;
    }

    ~BhavObjectTable() { Clear(); }

    void Clear()
    {
        for (BhavObjectListNode *n = mSentinel.next; n != &mSentinel;) {
            BhavObjectListNode *next = n->next;
            delete n;
            n = next;
        }
        mSentinel.next = &mSentinel;
        mSentinel.prev = &mSentinel;
        mSlots.clear();
        SyncBounds();
    }

    // Registers an object at its 1-based object ID (used by OperandReader::StackObjectOrNull and FindObject)
    // and appends it to the doubly-linked object list (used by PrimSetToNext::ModeAll).
    void Register(uint16_t id, BhavObject *obj);

    void *FindObject(int32_t id) override
    {
        if (id <= 0 || static_cast<size_t>(id) > mSlots.size()) return nullptr;
        return mSlots[static_cast<size_t>(id - 1)];
    }

    ifaces::cTSObject *GetObjectById(int32_t id) override
    {
        return reinterpret_cast<ifaces::cTSObject *>(FindObject(id));
    }

    void *GetObjectList() override { return &mListHead; }
    void NotifyObjectReset(int32_t, int32_t) override {}
    int32_t UnidentifiedSlot73(int32_t) override { return 1; } // 1 = not resetting (allows Idle countdown)

    // Padding so mObjectsBegin/mObjectsEnd sit at exact Win32 SimObjectTableLayout offsets (+0x1a24, +0x1a28).
    // offsetof on non-standard-layout classes with a single primary base is MSVC Win32 conditionally-supported.
    uint8_t mPadToVector[0x1a24 - sizeof(void *)]{};
    BhavObject *const *mObjectsBegin = nullptr; // +0x1a24
    BhavObject *const *mObjectsEnd = nullptr;   // +0x1a28

private:
    void SyncBounds()
    {
        mObjectsBegin = mSlots.empty() ? nullptr : mSlots.data();
        mObjectsEnd = mSlots.empty() ? nullptr : mSlots.data() + mSlots.size();
    }

    std::vector<BhavObject *> mSlots;
    BhavObjectListNode mSentinel{};
    BhavObjectListHead mListHead{};
};
static_assert(offsetof(BhavObjectTable, mObjectsBegin) == 0x1a24, "BhavObjectTable::mObjectsBegin offset");
static_assert(offsetof(BhavObjectTable, mObjectsEnd) == 0x1a28, "BhavObjectTable::mObjectsEnd offset");

// RAII scope guard that clears BhavObjectTable before stack-allocated BhavObject instances go out of scope.
class ObjectTableScope {
public:
    explicit ObjectTableScope(BhavObjectTable &table) : mTable(table) { mTable.Clear(); }
    ~ObjectTableScope() { mTable.Clear(); }
    ObjectTableScope(const ObjectTableScope &) = delete;
    ObjectTableScope &operator=(const ObjectTableScope &) = delete;

private:
    BhavObjectTable &mTable;
};

// ---- Real cTSTreeSim subclass + cTSObject-shaped BhavObject -------------------------------------------------------

inline void *ObjectFromTreeSim(cTSTreeSim *sim)
{
    return reinterpret_cast<uint8_t *>(sim) - 4;
}

class BhavTreeSim final : public cTSTreeSim {
public:
    int32_t RunNode(cTSTreeStackElem *frame, ifaces::cTSBehaviorNode *node) override
    {
        // Track peak stack depth across nested BHAV calls.
        const int32_t depth = GetFrameCount();
        if (depth > mMaxDepthSeen) mMaxDepthSeen = depth;
        ++mPrimitivesRun;
        int32_t result = -1;
        void *const subject = ObjectFromTreeSim(this);
        const uint8_t handled = DispatchPrimitive(subject, frame, node, &result, CleanPrimHandlers());
        if (!handled) {
            std::fprintf(stderr, "bhav_run: unhandled primitive opcode 0x%04x\n", unsigned(node->GetOpcode()));
            throw kErrorUnknownOpcode;
        }
        return result;
    }

    uint16_t ReadOperand(uint32_t kind, uint32_t id, void *dest, void *floatDest, void *zeroed, uint32_t clearFlag,
                         uint32_t arg7) override
    {
        return static_cast<uint16_t>(reinterpret_cast<SimOperandSource *>(this)->Read(
            static_cast<int32_t>(kind), id, static_cast<SimDataRef *>(dest), static_cast<uint32_t *>(floatDest),
            static_cast<uint32_t *>(zeroed), clearFlag, arg7));
    }

    uint32_t HandleError(uint32_t code) override
    {
        mLastHandledError = static_cast<uint16_t>(code);
        return 0;
    }

    void ResetStats()
    {
        mMaxDepthSeen = 0;
        mPrimitivesRun = 0;
        mLastHandledError = 0;
    }

    int32_t mMaxDepthSeen = 0;
    uint32_t mPrimitivesRun = 0;
    uint16_t mLastHandledError = 0;
};

// Note: BhavTreeSim adds 12 bytes of stats after cTSTreeSim's 0x70 bytes (total 0x7c), which still fits inside the
// 0x84-byte region before SimOperandSourceLayout::mOwner0Table (+0x84 from mTreeSim = +0x88 from BhavObject).
static_assert(sizeof(BhavTreeSim) <= 0x84, "BhavTreeSim fits before mOwner0Table");

class BhavObject final : public ifaces::cTSObjectStub<BhavObject> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Unexpected(iface, slot); }

    BhavObject(uint16_t id, BhavObjectTable *table, bool isPerson = false, uint32_t guid = 0)
        : mObjectId(id), mIsPerson(isPerson)
    {
        mOwner0Table = mOwner0Storage.data();
        mOwner0Length = static_cast<int16_t>(mOwner0Storage.size());
        mOwner2Table = mOwner2Storage.data();
        mOwner2Length = static_cast<int16_t>(mOwner2Storage.size());
        mObjectTable = table;
        mOwner3NotifyId = static_cast<int16_t>(id);
        mSelector.mGuid = guid;
    }

    // cTSObject virtual overrides exercised by OperandReader, PrimMid, PrimSetToNext, TreeSim.
    uint8_t QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return 0;
        if (iid == kIidUnknown) {
            *ppv = static_cast<ifaces::cTSObject *>(this);
            return 1;
        }
        if (iid == kIidPerson && mIsPerson) {
            *ppv = &mPersonFace;
            return 1;
        }
        *ppv = nullptr;
        return 0;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    uint16_t GetAttribute(uint32_t index) override
    {
        return index < 0x72u ? static_cast<uint16_t>(mAttributes[index]) : 0u;
    }
    int16_t GetArgument(uint32_t index) override { return index < 8u ? mTemps[index] : 0; }
    void SetArgument(uint32_t index, uint32_t value) override
    {
        if (index < 8u) mTemps[index] = static_cast<int16_t>(value);
    }
    uint8_t TestFlags(uint32_t mask) override { return (mStateFlags & mask) != 0 ? 1u : 0u; }
    uint32_t GetStateFlags() override { return mStateFlags; }
    uint16_t GetObjectId() override { return mObjectId; }
    void NotifyStateChanged() override { ++mStateChangedCount; }
    // Slot 61 (cTSObject::GetObjectInfo): declared returning TokenObjectInfo* in generated ifaces/, but in the game
    // the concrete cTSObjectSelector implements both views; PrimMidObject::Prim20 (PrimMid.cpp:390) immediately casts
    // this return value via As<ifaces::cITSObjectSelector>(...) to call GetGUID() (slot 28) and GetMaster() (slot 27).
    ifaces::TokenObjectInfo *GetObjectInfo() override
    {
        return reinterpret_cast<ifaces::TokenObjectInfo *>(&mSelector);
    }
    // Slot 63 (cTSObject::GetObjectModule): declared returning ObjectModule* in generated ifaces/, but the concrete
    // cEdithObjectModule implements both views; PrimMidObject::Prim20 (PrimMid.cpp:387) immediately casts this return
    // value via As<ifaces::GscObjectTable>(...) to call FindObject() (slot 29). Any unexpected slot still traps.
    ifaces::ObjectModule *GetObjectModule() override
    {
        return reinterpret_cast<ifaces::ObjectModule *>(mObjectTable);
    }
    int32_t ObjectKind() override { return mIsPerson ? 2 : 4; }
    bool IsIdle() override { return false; }
    uint8_t CancelAction(uint32_t) override { return 1; }
    ifaces::cTSObject *GetResolvedObject() override { return this; }

    // Exact binary-compatible prefix matching cTSObject / SimOperandSourceLayout / PrimHandlers / SetToNextObject:
    //   +0x000: cTSObject vptr (inherited from cTSObjectStub)
    BhavTreeSim mTreeSim;                                  // +0x004 (cTSTreeSim subobject)
    uint8_t mPadAfterTreeSim[0x88 - (4 + sizeof(BhavTreeSim))]{};
    int16_t *mOwner0Table = nullptr;                       // +0x088 (mTreeSim + 0x84)
    int16_t mOwner0Length = 0;                             // +0x08c (mTreeSim + 0x88)
    uint16_t mPad8E = 0;                                   // +0x08e
    int16_t *mOwner2Table = nullptr;                       // +0x090 (mTreeSim + 0x8c)
    int16_t mOwner2Length = 0;                             // +0x094 (mTreeSim + 0x90)
    int16_t mTemps[8]{};                                   // +0x096 (mTreeSim + 0x92)
    int16_t mAttributes[0x72]{};                           // +0x0a6 (mTreeSim + 0xa2)
    uint8_t mPad18A[0x198 - 0x18a]{};                      // +0x18a..+0x197
    const void *mRangeVecBegin = nullptr;                  // +0x198 (mTreeSim + 0x194)
    const void *mRangeVecEnd = nullptr;                    // +0x19c (mTreeSim + 0x198)
    uint32_t mPad1A0 = 0;                                  // +0x1a0
    const int16_t *mValueVecBegin = nullptr;               // +0x1a4 (mTreeSim + 0x1a0)
    const int16_t *mValueVecEnd = nullptr;                 // +0x1a8 (mTreeSim + 0x1a4)
    uint32_t mPad1AC = 0;                                  // +0x1ac
    int16_t mOwner39Values[10]{};                          // +0x1b0 (mTreeSim + 0x1ac)
    BhavObjectTable *mObjectTable = nullptr;               // +0x1c4 (mTreeSim + 0x1c0)
    uint32_t mPad1C8 = 0;                                  // +0x1c8
    int16_t mOwner3NotifyId = 0;                           // +0x1cc (mTreeSim + 0x1c8)

    // Standalone state (past the layout-pinned prefix).
    uint16_t mObjectId = 0;
    bool mIsPerson = false;
    uint32_t mStateFlags = 0;
    uint32_t mStateChangedCount = 0;
    std::array<int16_t, 16> mOwner0Storage{};
    std::array<int16_t, 16> mOwner2Storage{};
    BhavObjectSelector mSelector;
    BhavPersonFace mPersonFace;
};

static_assert(offsetof(BhavObject, mTreeSim) == 0x04, "BhavObject::mTreeSim offset");
static_assert(offsetof(BhavObject, mOwner0Table) == 0x88, "BhavObject::mOwner0Table offset");
static_assert(offsetof(BhavObject, mOwner0Length) == 0x8c, "BhavObject::mOwner0Length offset");
static_assert(offsetof(BhavObject, mOwner2Table) == 0x90, "BhavObject::mOwner2Table offset");
static_assert(offsetof(BhavObject, mOwner2Length) == 0x94, "BhavObject::mOwner2Length offset");
static_assert(offsetof(BhavObject, mTemps) == 0x96, "BhavObject::mTemps offset");
static_assert(offsetof(BhavObject, mAttributes) == 0xa6, "BhavObject::mAttributes offset");
static_assert(offsetof(BhavObject, mObjectTable) == 0x1c4, "BhavObject::mObjectTable offset");
static_assert(offsetof(BhavObject, mOwner3NotifyId) == 0x1cc, "BhavObject::mOwner3NotifyId offset");

inline void BhavObjectTable::Register(uint16_t id, BhavObject *obj)
{
    if (id == 0 || !obj) return;
    if (mSlots.size() < id) mSlots.resize(id, nullptr);
    if (mSlots[id - 1] != nullptr) {
        std::fprintf(stderr, "bhav_run: duplicate object id %u registered\n", unsigned(id));
        std::abort();
    }
    mSlots[id - 1] = obj;
    SyncBounds();
    auto *const node = new BhavObjectListNode{&mSentinel, mSentinel.prev, static_cast<ifaces::cTSObject *>(obj)};
    mSentinel.prev->next = node;
    mSentinel.prev = node;
}

// ---- Minimal cITSGlobals & cIGZFrameWork stand-ins ----------------------------------------------------------------

class BhavGlobals final : public cITSGlobals {
public:
    BhavGlobals(BhavSimulator *sim, BhavObjectTable *table) : mSimulator(sim), mObjectTable(table) {}

    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        if (iid == kIidUnknown || iid == cITSGlobals::kIid) {
            *ppv = this;
            AddRef();
            return true;
        }
        *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }

    void *GetSimulator() override { return mSimulator; }
    cITSWantSimulator *GetWantFearService() override { Unexpected("Globals", "GetWantFearService"); }
    void *GetMemorySimulator() override { Unexpected("Globals", "GetMemorySimulator"); }
    cITSNeighborhood *GetNeighborhood() override { Unexpected("Globals", "GetNeighborhood"); }
    void *GetUnidentified34() override { Unexpected("Globals", "GetUnidentified34"); }
    ifaces::cITSNeighborhoodManager *GetNeighborhoodManager() override { Unexpected("Globals", "GetNeighborhoodManager"); }
    ifaces::cITSFamilyManager *GetFamilyManager() override { Unexpected("Globals", "GetFamilyManager"); }
    ifaces::cITSNeighborManager *GetNeighborManager() override { return nullptr; }
    cITSNHoodTerrain *GetNeighborhoodTerrain() override { Unexpected("Globals", "GetNeighborhoodTerrain"); }
    void *GetOccupantManager() override { Unexpected("Globals", "GetOccupantManager"); }
    void *GetLot() override { Unexpected("Globals", "GetLot"); }
    void *GetLotCatalog() override { Unexpected("Globals", "GetLotCatalog"); }
    void *GetUIBridge() override { Unexpected("Globals", "GetUIBridge"); }
    cITSCatalog *GetCatalog() override { Unexpected("Globals", "GetCatalog"); }
    ifaces::cITSInventory *GetGlobalInventory() override { Unexpected("Globals", "GetGlobalInventory"); }
    void *GetRouteManager() override { Unexpected("Globals", "GetRouteManager"); }
    void *GetAttractionManager() override { Unexpected("Globals", "GetAttractionManager"); }
    void *GetEnvironmentScoreManager() override { Unexpected("Globals", "GetEnvironmentScoreManager"); }
    void *GetConfigurationManager() override { Unexpected("Globals", "GetConfigurationManager"); }
    void *GetConfigurationChangeManager() override { Unexpected("Globals", "GetConfigurationChangeManager"); }
    ifaces::cITSGameStateController *GetGameStateController() override { Unexpected("Globals", "GetGameStateController"); }
    ifaces::GscObjectDefTable *GetObjectDefTable() override { return nullptr; }
    cITSObjectTypeAttributeManager *GetObjectTypeAttributes() override { Unexpected("Globals", "GetObjectTypeAttributes"); }
    ifaces::GscObjectTable *GetObjectTable() override { return mObjectTable; }
    void *GetGeneticsManager() override { Unexpected("Globals", "GetGeneticsManager"); }
    void *GetNeighborGeneticDataTable() override { Unexpected("Globals", "GetNeighborGeneticDataTable"); }
    void *GetUnidentified84() override { return nullptr; }
    void *GetCameraEffectsSupport() override { Unexpected("Globals", "GetCameraEffectsSupport"); }
    bool TestingCheatsEnabled() override { return false; }
    bool TextDebuggingEnabled() override { return false; }
    void *GetWeatherInfo() override { Unexpected("Globals", "GetWeatherInfo"); }
    void *SetSimulator(void *) override { Unexpected("Globals", "SetSimulator"); }
    void *SetWantFearService(void *) override { Unexpected("Globals", "SetWantFearService"); }
    void *SetMemorySimulator(void *) override { Unexpected("Globals", "SetMemorySimulator"); }
    void *SetNeighborhood(void *) override { Unexpected("Globals", "SetNeighborhood"); }
    void *SetUnidentified34(void *) override { Unexpected("Globals", "SetUnidentified34"); }
    void *SetNeighborhoodManager(void *) override { Unexpected("Globals", "SetNeighborhoodManager"); }
    void *SetNeighborhoodTerrain(void *) override { Unexpected("Globals", "SetNeighborhoodTerrain"); }
    void *SetUnidentified6C(void *) override { Unexpected("Globals", "SetUnidentified6C"); }
    void *SetFamilyManager(void *) override { Unexpected("Globals", "SetFamilyManager"); }
    void *SetNeighborManager(void *) override { Unexpected("Globals", "SetNeighborManager"); }
    void *SetLotCatalog(void *) override { Unexpected("Globals", "SetLotCatalog"); }
    void *SetLot(void *) override { Unexpected("Globals", "SetLot"); }
    void *SetGlobalInventory(void *) override { Unexpected("Globals", "SetGlobalInventory"); }
    void *SetRouteManager(void *) override { Unexpected("Globals", "SetRouteManager"); }
    void *SetAttractionManager(void *) override { Unexpected("Globals", "SetAttractionManager"); }
    void *SetEnvironmentScoreManager(void *) override { Unexpected("Globals", "SetEnvironmentScoreManager"); }
    void *SetObjectDefTable(void *) override { Unexpected("Globals", "SetObjectDefTable"); }
    void *SetObjectTypeAttributes(void *) override { Unexpected("Globals", "SetObjectTypeAttributes"); }
    void *SetObjectTable(void *) override { Unexpected("Globals", "SetObjectTable"); }
    void *SetNeighborGeneticDataTable(void *) override { Unexpected("Globals", "SetNeighborGeneticDataTable"); }
    void *SetUnidentified84(void *) override { Unexpected("Globals", "SetUnidentified84"); }
    void *SetCameraEffectsSupport(void *) override { Unexpected("Globals", "SetCameraEffectsSupport"); }
    void SetTestingCheatsEnabled(uint32_t) override { Unexpected("Globals", "SetTestingCheatsEnabled"); }
    void SetTextDebuggingEnabled(bool) override { Unexpected("Globals", "SetTextDebuggingEnabled"); }
    void *SetWeatherInfo(void *) override { Unexpected("Globals", "SetWeatherInfo"); }

private:
    BhavSimulator *mSimulator;
    BhavObjectTable *mObjectTable;
};

class BhavFramework final : public cIGZFrameWork {
public:
    BhavFramework(BhavGlobals *globals, BhavServiceC *serviceC) : mGlobals(globals), mServiceC(serviceC) {}

    bool QueryInterface(uint32_t, void **ppv) override
    {
        if (ppv) *ppv = nullptr;
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool AddSystemService(cIGZSystemService *) override { return true; }
    bool RemoveSystemService(cIGZSystemService *) override { return true; }
    bool GetSystemService(uint32_t serviceId, uint32_t iid, void **ppv) override
    {
        if (!ppv) return false;
        *ppv = nullptr;
        if (serviceId == kGlobalsServiceId && iid == kGlobalsIid) return mGlobals->QueryInterface(iid, ppv);
        if (serviceId == kServiceCId && iid == kServiceCIid) return mServiceC->QueryInterface(iid, ppv);
        return false;
    }
    bool EnumSystemServices(cIGZUnknownEnumerator *, uint32_t, uint32_t) override
    {
        Unexpected("Framework", "EnumSystemServices");
    }
    bool AddHook(cIGZFrameWorkHooks *) override { return true; }
    bool RemoveHook(cIGZFrameWorkHooks *) override { return true; }
    bool AddToTick(cIGZSystemService *) override { return true; }
    bool RemoveFromTick(cIGZSystemService *) override { return true; }
    bool AddToOnIdle(cIGZSystemService *) override { return true; }
    bool RemoveFromOnIdle(cIGZSystemService *) override { return true; }
    uint32_t GetOnIdleInterval() override { return 0; }
    void SetOnIdleInterval(int32_t) override {}
    void OnTick(uint32_t) override {}
    void OnIdle() override {}
    uint8_t IsTickEnabled() override { return 0; }
    void ToggleTick(uint32_t) override {}
    void Quit(int32_t) override { Unexpected("Framework", "Quit"); }
    void AbortiveQuit(int32_t) override { Unexpected("Framework", "AbortiveQuit"); }
    cIGZCmdLine *CommandLine() override { Unexpected("Framework", "CommandLine"); }
    uint8_t IsInstall() override { return 0; }
    cIGZCOM *GetCOMObject() override { Unexpected("Framework", "GetCOMObject"); }
    uint32_t GetState() override { return 0; }
    void *GetDebugStream() override { return nullptr; }
    void *DefaultDebugStream() override { return nullptr; }
    void *DebugStream() override { return nullptr; }
    void SetDebugStream(void *) override {}
    bool SetDebugLevel(int32_t) override { return false; }
    int32_t GetDebugLevel() override { return 0; }
    void *StdOut() override { return nullptr; }
    void *StdErr() override { return nullptr; }
    void *StdIn() override { return nullptr; }
    bool GetStream(uint32_t, uint32_t, void **) override { return false; }
    bool SetStream(uint32_t, void *) override { return false; }
    void SetApplication(cIGZApp *) override {}
    cIGZApp *Application() override { Unexpected("Framework", "Application"); }
    void ReportException(const char *) override { Unexpected("Framework", "ReportException"); }
    void *ExceptionNotificationObj() override { return nullptr; }

private:
    BhavGlobals *mGlobals;
    BhavServiceC *mServiceC;
};

// ---- Runtime lifecycle wrapper ------------------------------------------------------------------------------------

class BhavRuntime {
public:
    BhavRuntime() : mGlobals(&mSimulator, &mObjectTable), mFramework(&mGlobals, &mServiceC) {}
    ~BhavRuntime() { Shutdown(); }

    bool Start(const std::string &packagePath)
    {
        mFile = new cGZDBSegmentPackedFile;
        mFile->AddRef();
        cIGZPersistDBSegment *const seg = static_cast<cIGZPersistDBSegment *>(mFile);
        if (!seg->Init() || !seg->SetPath(cRZString(packagePath.c_str())) || !seg->Open(true, false)) {
            mError = "cannot open package: " + packagePath;
            mFile->Release();
            mFile = nullptr;
            return false;
        }
        mServiceC.SetSegment(seg);
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = static_cast<cIGZFrameWork *>(&mFramework);
        // Ensure trace log starts disabled and clean.
        SimTraceLog::Get()->mEnabled = 0;
        SimTraceLog::Get()->mActive = 0;
        SimTraceLog::Get()->mSink = nullptr;
        return true;
    }

    void Shutdown()
    {
        mObjectTable.Clear();
        mServiceC.ClearCache();
        mServiceC.SetSegment(nullptr);
        if (mFile) {
            static_cast<cIGZPersistDBSegment *>(mFile)->Close();
            mFile->Release();
            mFile = nullptr;
        }
        GlobalFrameworkFace() = UnidentifiedFrameworkReference() = nullptr;
    }

    cTSBehavior *MakeBehavior(uint32_t privateGroup = 0, const char *privateName = "")
    {
        cTSBehavior *const beh = cTSBehavior::Create();
        beh->AddRef();
        auto *const globalRef = new BhavFileRef(kGroupGlobal, "Global");
        globalRef->AddRef();
        BhavFileRef *privateRef = nullptr;
        if (privateGroup != 0) {
            privateRef = new BhavFileRef(privateGroup, privateName);
            privateRef->AddRef();
        }
        beh->Init(0u, &mPrimitives, globalRef, privateRef, nullptr);
        globalRef->Release();
        if (privateRef) privateRef->Release();
        return beh;
    }

    cIGZPersistDBSegment *Segment() const { return static_cast<cIGZPersistDBSegment *>(mFile); }
    BhavServiceC &ServiceC() { return mServiceC; }
    BhavSimulator &Simulator() { return mSimulator; }
    BhavObjectTable &ObjectTable() { return mObjectTable; }
    const char *Error() const { return mError.c_str(); }

private:
    cGZDBSegmentPackedFile *mFile = nullptr;
    BhavPrimitives mPrimitives;
    BhavServiceC mServiceC;
    BhavSimulator mSimulator;
    BhavObjectTable mObjectTable;
    BhavGlobals mGlobals;
    BhavFramework mFramework;
    std::string mError;
};

} // namespace bhavrun
