#include "ts/cTSTreeConstants.h"

#include "ifaces/SimServiceC.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZVariant.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/cITSPersistDBRecord.h"

#include <algorithm>
#include <cstdio>
#include <new>

namespace {
constexpr uint32_t kPersistRecordIid = 0x3b2271c0; // cITSPersistDBRecord
constexpr uint32_t kValuesType = cTSBehaviorConstants::kType; // 'BCON': the record behaviours read the values from
constexpr int16_t kDefaultRangeLow = 0, kDefaultRangeHigh = 100;

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// The low word of an instance, sign-extended: how the resource keys carry it.
uint32_t KeyInstance(uint32_t instance)
{
    return static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(instance)));
}
} // namespace

cTSTreeConstants::cTSTreeConstants() : mName(new (std::nothrow) cRZString("uninitialized")) {}

cTSTreeConstants::~cTSTreeConstants()
{
    mConstants.clear();
    mSorted.clear();
}

cTSTreeConstants *cTSTreeConstants::Create()
{
    return new (std::nothrow) cTSTreeConstants;
}

bool cTSTreeConstants::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kIid)
        *out = static_cast<cITSTreeConstants *>(this);
    else if (riid == kPersistIid)
        *out = static_cast<cIGZPersistResource *>(this);
    else
        return false;
    AddRef();
    return true;
}

uint32_t cTSTreeConstants::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

bool cTSTreeConstants::Write(ifaces::cIGZOStream *stream)
{
    stream->SetMetadata(new cRZVariant(uint32_t(kVersion)));
    stream->SetUint32(GetGZCLSID());
    stream->SetUint32(kVersion);
    stream->SetUint32(0);
    stream->SetUint32(static_cast<uint32_t>(mConstants.size()));
    for (const auto &constant : mConstants) constant->Write(stream);
    return stream->GetError() == 0;
}

bool cTSTreeConstants::Read(ifaces::cIGZIStream *stream)
{
    uint32_t skipped = 0, version = 0;
    stream->GetUint32(&skipped); // the type word
    stream->GetUint32(&version);
    stream->GetUint32(&skipped);
    stream->SetMetadata(new cRZVariant(version)); // for the constants' Read
    int32_t count = 0;
    stream->GetSint32(&count);
    mConstants.clear();
    for (int32_t i = 0; i < count; ++i) {
        mConstants.push_back(cRZAutoRefCount<cTSTreeConstant>(new cTSTreeConstant));
        mConstants.back()->Read(stream);
    }
    return stream->GetError() == 0;
}

void cTSTreeConstants::CopyFrom(cITSTreeConstants *other)
{
    cRZString name;
    other->GetName(&name);
    SetName(&name);
    for (int32_t i = GetCount() - 1; i >= 0; --i) RemoveConstant(i);
    AppendFrom(other);
}

void cTSTreeConstants::AppendFrom(cITSTreeConstants *other)
{
    const int32_t count = other->GetCount();
    for (int32_t i = 0; i < count; ++i) {
        cITSTreeConstant *const added = GetConstant(AddConstant());
        added->CopyFrom(other->GetConstant(i));
    }
}

int32_t cTSTreeConstants::Load(cITSObjectFileRef *file, uint32_t instance)
{
    if (!file) return -1;
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    const uint32_t group = file->GetGroup();
    cRZString name;
    const int32_t result = static_cast<int32_t>(persist->ReadResourceFromSegment(this, file, instance, 0));
    if (result != 0) {
        mConstants.clear();
        mSorted.clear();
        return result;
    }
    {
        cGZPersistResourceKey valuesKey{kValuesType, group, KeyInstance(instance), 0};
        cRZAutoRefCount<cITSBehaviorConstants> values;
        if (As<ifaces::SimServiceC>(GetCachedSingletonC())
                ->GetResource(&valuesKey, cITSBehaviorConstants::kIid, values.AsPPVoid())) {
            values->GetName(&name);
            mFlag = values->GetFlag();
            for (size_t i = 0; i < mConstants.size(); ++i) {
                mConstants[i]->mIndex = static_cast<int32_t>(i);
                mConstants[i]->mValue = values->GetConstant(static_cast<int32_t>(i));
            }
        }
    }
    mFile = file;
    mInstance = static_cast<uint16_t>(instance);
    *mName.Get() = static_cast<const cIGZString &>(name);
    mSorted.clear();
    return 0;
}

int32_t cTSTreeConstants::Save()
{
    if (!mFile) return -1;
    return SaveTo(mFile.Get(), mInstance);
}

int32_t cTSTreeConstants::SaveTo(cITSObjectFileRef *file, uint32_t instance)
{
    auto *const resources = As<ifaces::cIGZPersistResourceManager>(GetCachedPersistResourceManager());
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    int32_t result = static_cast<int32_t>(persist->WriteResourceToFileRef(
        As<ifaces::cIGZSerializable>(static_cast<cIGZSerializable *>(this)), file, instance));
    if (result != 0) return result;

    // Neither record's cached resource holds any longer.
    const uint32_t group = file->GetGroup();
    const cGZPersistResourceKey tableKey{GetGZCLSID(), group, KeyInstance(instance), 0};
    As<ifaces::cIGZPersistResourceManager>(persist->GetResourceManager())->ForgetResource(&tableKey);
    const cGZPersistResourceKey valuesKey{kValuesType, file->GetGroup(), KeyInstance(instance), 0};
    resources->ForgetResource(&valuesKey);

    {
        cRZAutoRefCount<cITSPersistDBRecord> record;
        if (!file->OpenRecord(kValuesType, instance, record.AsOut())) persist->CreateRecord(kPersistRecordIid, record.AsPPVoid());
        if (record) {
            // The count (its bit 15 the flag), then the values: as cTSBehaviorConstants::Read takes them after the name.
            record->SetDataSize(static_cast<uint32_t>((mConstants.size() + 1) * sizeof(uint16_t)));
            auto *out = reinterpret_cast<uint16_t *>(record->GetData());
            const auto count = static_cast<uint16_t>(mConstants.size() & cTSBehaviorConstants::kMaxCount);
            *out++ = static_cast<uint16_t>(mFlag ? count | 0x8000 : count);
            for (const auto &constant : mConstants) *out++ = static_cast<uint16_t>(constant->mValue);
            result = file->AddRecord(record.Get(), kValuesType, instance, mName.Get(), 1);
            if (result == 0) result = file->CommitRecord(record.Get());
        }
    }
    if (result != 0) return result;
    mFile = file;
    mInstance = static_cast<uint16_t>(instance);
    return 0;
}

int32_t cTSTreeConstants::AddConstant()
{
    // The first gap, else the end. The other constants are counted on the way.
    size_t index = mConstants.size();
    int32_t others = 0;
    for (size_t i = 0; i < mConstants.size(); ++i) {
        if (index == mConstants.size() && mConstants[i]->mInUse == 0)
            index = i;
        else
            ++others;
    }
    if (index == mConstants.size()) mConstants.push_back(cRZAutoRefCount<cTSTreeConstant>(new cTSTreeConstant));

    cTSTreeConstant *const constant = mConstants[index].Get();
    char name[32];
    std::snprintf(name, sizeof name, "new constant %d", static_cast<int>(index));
    constant->mValue = static_cast<int16_t>(others);
    constant->mHasRange = false;
    constant->mRangeLow = kDefaultRangeLow;
    constant->mRangeHigh = kDefaultRangeHigh;
    constant->mIndex = static_cast<int32_t>(index);
    constant->mInUse = 1;
    // Last in the order (after the order it had itself, when it fills a gap).
    int32_t last = -1;
    for (const auto &other : mConstants) last = std::max(last, other->mOrder);
    constant->mOrder = last + 1;
    constant->mName.mString = name;
    constant->mDescription.mString = "";
    mSorted.clear();
    return static_cast<int32_t>(index);
}

void cTSTreeConstants::RemoveConstant(int32_t index)
{
    if (InRange(index)) {
        cTSTreeConstant *const constant = mConstants[index].Get();
        constant->mInUse = 0;
        constant->mName.mString = "unused";
        constant->mDescription.mString = "";
        if (static_cast<size_t>(index) == mConstants.size() - 1) mConstants.pop_back();
    }
    mSorted.clear();
}

cITSTreeConstant *cTSTreeConstants::GetConstant(int32_t index)
{
    return InRange(index) ? mConstants[index].Get() : nullptr;
}

void cTSTreeConstants::SwapOrder(int32_t first, int32_t second)
{
    if (InRange(first) && InRange(second)) std::swap(mConstants[first]->mOrder, mConstants[second]->mOrder);
    mSorted.clear();
}

const cITSTreeConstants::SortedList &cTSTreeConstants::GetSortedConstants()
{
    if (mSorted.empty()) {
        for (int32_t i = 0; i < GetCount(); ++i) {
            cITSTreeConstant *const constant = GetConstant(i);
            if (constant->IsUsed()) mSorted.push_back(cRZAutoRefCount<cITSTreeConstant>(constant));
        }
        std::sort(mSorted.begin(), mSorted.end(),
                  [](const cRZAutoRefCount<cITSTreeConstant> &a, const cRZAutoRefCount<cITSTreeConstant> &b) {
                      return a->GetOrder() < b->GetOrder();
                  });
    }
    return mSorted;
}
