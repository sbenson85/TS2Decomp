#pragma once
// cTSMotiveCurveSet (0x14 bytes, game vtable 0xdca568, 12 slots): an indexed set of cTSMotiveCurve objects loaded from
// STR# string-set resources. Implements cITSMotiveCurveSet (iid 0x7bcdf304) and serves as the base of
// cTSMotiveCurveArray<N>.
//
// Standalone shape (docs/standalone-shape.md): real C++ class deriving from cITSMotiveCurveSet; the compiler emits the
// vtable. Hook-table RVAs forward through cTSMotiveCurveSetAdapters (qualified non-virtual calls).
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ts/cTSMotiveCurve.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// Minimal typed view of slot 11 (+0x2c) on cTSMotiveCurveSet::LoadFromObject's `source` argument (0x47e710: ret 0,
// returns STR# group id). cTSBehaviorConstants::vf11 (0x46c2e0) is ret 4, so `source` cannot be cTSBehaviorConstants.
class cITSMotiveCurveGroupSource : public padslots::PadAfter<cIGZUnknown, 8> {
public:
    virtual uint32_t GetStringGroup() = 0; // slot 11 (+0x2c, ret 0)
};

class cITSMotiveCurveSet : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x7bcdf304;

    virtual void DumpToFile(const char *path) = 0;                            // slot 3  (0x47e8a0)
    virtual void LoadFromStringTable(uint32_t group, int32_t instance) = 0;   // slot 4  (0x47e490)
    virtual void LoadFromObject(void *source, int32_t instance) = 0;          // slot 5  (0x47e710)
    virtual void LoadForAgeCategory(int32_t ageCategory) = 0;                 // slot 6  (0x47e740)
    virtual void LoadFromGlobalStringTable(int32_t instance) = 0;             // slot 7  (0x47e470)
    virtual int32_t GetCurveCount() = 0;                                      // slot 8  (0x47e430)
    virtual cITSMotiveCurve *GetCurveConst(int32_t index) = 0;                // slot 9  (0x47e3e0)
    virtual cITSMotiveCurve *GetCurve(int32_t index) = 0;                     // slot 10 (0x47e3e0, same body)
    virtual ~cITSMotiveCurveSet() = default;                                  // slot 11 (0x47e320)
};

class cTSMotiveCurveSet : public cITSMotiveCurveSet {
public:
    static constexpr uint32_t kVTable = 0xdca568;
    static constexpr uint32_t kIid = cITSMotiveCurveSet::kIid;
    static constexpr uint32_t kClassId = 0x713e662c; // registered in cTSSimCOMDirector (0x415cc9)
    static constexpr uint32_t kDefaultGroup = 0x7fd46cd0;
    static constexpr uint32_t kDebugNamesGroup = 0x7fe59fd0;
    static constexpr uint16_t kDebugNamesTable = 0x86;

    cTSMotiveCurveSet();
    explicit cTSMotiveCurveSet(size_t count);                             // 0x47e000
    ~cTSMotiveCurveSet() override;                                        // 0x47e2e0 / slot 11 (0x47e320)

    static cTSMotiveCurveSet *__cdecl Create();                           // 0x47e390 (COM factory)

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override;              // slot 0  (0x47eae0)
    uint32_t AddRef() override;                                           // slot 1  (0x146a40, folded: +0x10)
    uint32_t Release() override;                                          // slot 2  (0x47eb20)

    // cITSMotiveCurveSet
    void DumpToFile(const char *path) override;                               // slot 3  (0x47e8a0)
    void LoadFromStringTable(uint32_t group, int32_t instance) override;      // slot 4  (0x47e490)
    void LoadFromObject(void *source, int32_t instance) override;             // slot 5  (0x47e710)
    void LoadForAgeCategory(int32_t ageCategory) override;                    // slot 6  (0x47e740)
    void LoadFromGlobalStringTable(int32_t instance) override;                // slot 7  (0x47e470)
    int32_t GetCurveCount() override;                                         // slot 8  (0x47e430)
    cITSMotiveCurve *GetCurveConst(int32_t index) override;                   // slot 9  (0x47e3e0)
    cITSMotiveCurve *GetCurve(int32_t index) override;                        // slot 10 (0x47e3e0)

    std::vector<cTSMotiveCurve> mCurves; // +0x04
    uint32_t mRefCount;                  // +0x10
};

static_assert(sizeof(cTSMotiveCurveSet) == 0x14, "cTSMotiveCurveSet size");
static_assert(offsetof(cTSMotiveCurveSet, mCurves) == 0x04, "mCurves");
static_assert(offsetof(cTSMotiveCurveSet, mRefCount) == 0x10, "mRefCount");

struct cTSMotiveCurveSetAdapters {
    using Self = cTSMotiveCurveSet;
    static Self *__fastcall ConstructWithCount(Self *self, void *, uint32_t count);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static void __fastcall DumpToFile(Self *self, void *, const char *path);
    static void __fastcall LoadFromStringTable(Self *self, void *, uint32_t group, int32_t instance);
    static void __fastcall LoadFromObject(Self *self, void *, void *source, int32_t instance);
    static void __fastcall LoadForAgeCategory(Self *self, void *, int32_t ageCategory);
    static void __fastcall LoadFromGlobalStringTable(Self *self, void *, int32_t instance);
    static int32_t __fastcall GetCurveCount(Self *self, void *);
    static cITSMotiveCurve *__fastcall GetCurve(Self *self, void *, int32_t index);
};
