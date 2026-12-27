#include "ts/cTSMotiveCurveSet.h"

#include "game/vtable.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"

#include <cstdio>
#include <new>

cTSMotiveCurveSet::cTSMotiveCurveSet() : mCurves(), mRefCount(0) {}

cTSMotiveCurveSet::cTSMotiveCurveSet(size_t count) : mCurves(), mRefCount(0)
{
    mCurves.resize(count);
}

cTSMotiveCurveSet::~cTSMotiveCurveSet() = default;

cTSMotiveCurveSet *__cdecl cTSMotiveCurveSet::Create()
{
    return new (std::nothrow) cTSMotiveCurveSet();
}

bool cTSMotiveCurveSet::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSMotiveCurveSet::AddRef()
{
    return ++mRefCount;
}

uint32_t cTSMotiveCurveSet::Release()
{
    --mRefCount;
    if (mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

void cTSMotiveCurveSet::DumpToFile(const char *path)
{
    FILE *file = std::fopen(path, "w");
    if (!file) return;

    std::fprintf(file, "Values\t");
    for (int32_t i = 0; i < GetCurveCount(); ++i) {
        cITSMotiveCurve *curve = GetCurveConst(i);
        cTSString label;
        label.Construct(kDebugNamesTable, static_cast<uint16_t>(curve->GetMotiveIndex() + 1), kDebugNamesGroup,
                        cTSString::kStringTableType);
        if (label.mLoaded) std::fprintf(file, "%s\t", label.mString.mString.c_str());
        else std::fprintf(file, "%d\t", i);
        label.Destruct();
    }
    std::fprintf(file, "\n");

    for (float x = -100.0f; x <= 100.0f; x += 1.0f) {
        std::fprintf(file, "%f\t", static_cast<double>(x));
        const int32_t count = GetCurveCount();
        for (int32_t i = 0; i < count; ++i) {
            cITSMotiveCurve *curve = GetCurveConst(i);
            std::fprintf(file, "%f\t", static_cast<double>(curve->Evaluate(x)));
        }
        std::fprintf(file, "\n");
    }
    std::fclose(file);
}

void cTSMotiveCurveSet::LoadFromStringTable(uint32_t group, int32_t instance)
{
    const uint32_t key[4] = {
        cTSStringSet::kTypeSTR,
        group,
        static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(instance))),
        0,
    };
    auto *persist = CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
    cITSStringSet *stringSet = nullptr;
    void *rawSet = nullptr;
    const bool found = static_cast<uint8_t>(persist->GetResource(key, cITSStringSet::kIid, &rawSet, 0, 0)) != 0;
    stringSet = static_cast<cITSStringSet *>(rawSet);
    if (!found) {
        if (stringSet) {
            cITSStringSet *old = stringSet;
            stringSet = nullptr;
            old->Release();
        }
        void *createdSet = nullptr;
        GZCOM()->GetClassObject(cTSStringSet::kClassId, cITSStringSet::kIid, &createdSet);
        stringSet = static_cast<cITSStringSet *>(createdSet);
        cGZPersistResourceKey resKey{key[0], key[1], key[2], key[3]};
        stringSet->GetPersistResource()->SetKey(resKey);
    }

    const int32_t strCount = static_cast<int32_t>(stringSet->GetStringCount(0));
    if (strCount > GetCurveCount()) mCurves.resize(static_cast<size_t>(strCount));

    int32_t index = 1;
    while (index <= strCount) {
        cITSMotiveCurve *curve = static_cast<cITSMotiveCurve *>(&mCurves[static_cast<size_t>(index - 1)]);
        curve->GetFunction()->Clear();
        cRZString text;
        stringSet->GetStringInto(text.AsInterface(), static_cast<uint32_t>(index), 0);
        if (!text.mString.empty()) curve->GetFunction()->ParsePoints(text.mString.c_str());
        ++index;
    }

    if (strCount < GetCurveCount()) {
        while (index <= GetCurveCount()) {
            cITSMotiveCurve *curve = static_cast<cITSMotiveCurve *>(&mCurves[static_cast<size_t>(index - 1)]);
            curve->GetFunction()->Clear();
            cTSPiecewiseFunction::Point defaultPoint{0.0f, 1.0f};
            curve->GetFunction()->AddPoint(&defaultPoint);
            ++index;
        }
    }

    if (stringSet) stringSet->Release();
}

void cTSMotiveCurveSet::LoadFromObject(void *source, int32_t instance)
{
    if (!source) return;
    // 0x47e710 proves slot 11 on `source` is ret 0 (returns STR# group id); cTSBehaviorConstants::vf11 (0x46c2e0)
    // is ret 4, so `source` cannot be cTSBehaviorConstants.
    const uint32_t group = static_cast<cITSMotiveCurveGroupSource *>(source)->GetStringGroup();
    LoadFromStringTable(group, instance);
}

void cTSMotiveCurveSet::LoadForAgeCategory(int32_t ageCategory)
{
    static constexpr int32_t kAgeCategoryTableInstances[] = {
        0x28b, 0x28d, 0x28e, 0x28c, 0x28a, 0x291, 0x290, 0x293, 0x292, 0x296, 0x295, 0x294, 0x297, 0x28f,
    };
    if (static_cast<uint32_t>(ageCategory) >= sizeof(kAgeCategoryTableInstances) / sizeof(kAgeCategoryTableInstances[0]))
        return;
    LoadFromStringTable(kDefaultGroup, kAgeCategoryTableInstances[ageCategory]);
}

void cTSMotiveCurveSet::LoadFromGlobalStringTable(int32_t instance)
{
    if (instance != 0) LoadFromStringTable(kDefaultGroup, instance);
}

int32_t cTSMotiveCurveSet::GetCurveCount()
{
    return static_cast<int32_t>(mCurves.size());
}

cITSMotiveCurve *cTSMotiveCurveSet::GetCurve(int32_t index)
{
    if (index < 0 || static_cast<uint32_t>(index) >= mCurves.size()) return nullptr;
    return static_cast<cITSMotiveCurve *>(&mCurves[static_cast<size_t>(index)]);
}

cITSMotiveCurve *cTSMotiveCurveSet::GetCurveConst(int32_t index)
{
    return cTSMotiveCurveSet::GetCurve(index);
}

cTSMotiveCurveSet *__fastcall cTSMotiveCurveSetAdapters::ConstructWithCount(Self *self, void *, uint32_t count)
{
    return ::new (self) cTSMotiveCurveSet(count);
}

void __fastcall cTSMotiveCurveSetAdapters::Destruct(Self *self, void *)
{
    self->cTSMotiveCurveSet::~cTSMotiveCurveSet();
}

cTSMotiveCurveSet *__fastcall cTSMotiveCurveSetAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSMotiveCurveSet::~cTSMotiveCurveSet();
    if (flags & 1u) ::operator delete(self, sizeof(cTSMotiveCurveSet));
    return self;
}

bool __fastcall cTSMotiveCurveSetAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->cTSMotiveCurveSet::QueryInterface(riid, out);
}

uint32_t __fastcall cTSMotiveCurveSetAdapters::Release(Self *self, void *)
{
    return self->cTSMotiveCurveSet::Release();
}

void __fastcall cTSMotiveCurveSetAdapters::DumpToFile(Self *self, void *, const char *path)
{
    self->cTSMotiveCurveSet::DumpToFile(path);
}

void __fastcall cTSMotiveCurveSetAdapters::LoadFromStringTable(Self *self, void *, uint32_t group, int32_t instance)
{
    self->cTSMotiveCurveSet::LoadFromStringTable(group, instance);
}

void __fastcall cTSMotiveCurveSetAdapters::LoadFromObject(Self *self, void *, void *source, int32_t instance)
{
    self->cTSMotiveCurveSet::LoadFromObject(source, instance);
}

void __fastcall cTSMotiveCurveSetAdapters::LoadForAgeCategory(Self *self, void *, int32_t ageCategory)
{
    self->cTSMotiveCurveSet::LoadForAgeCategory(ageCategory);
}

void __fastcall cTSMotiveCurveSetAdapters::LoadFromGlobalStringTable(Self *self, void *, int32_t instance)
{
    self->cTSMotiveCurveSet::LoadFromGlobalStringTable(instance);
}

int32_t __fastcall cTSMotiveCurveSetAdapters::GetCurveCount(Self *self, void *)
{
    return self->cTSMotiveCurveSet::GetCurveCount();
}

cITSMotiveCurve *__fastcall cTSMotiveCurveSetAdapters::GetCurve(Self *self, void *, int32_t index)
{
    return self->cTSMotiveCurveSet::GetCurve(index);
}
