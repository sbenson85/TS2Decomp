#include "ts/cTSKeyXlate.h"

namespace {

// Minimal typed view of cITSPersistDBSegment's key-translation slots (slots 4, 8, 9; see cTSPersistDBSegmentT.h).
class cITSPersistDBSegmentRules : public cIGZUnknown {
public:
    virtual void *GetPersistDBSegment() = 0; // slot 3
    virtual uint32_t GetGroup() = 0;      // slot 4 (+0x10)
    virtual void SetSegmentGroup(uint32_t group) = 0; // slot 5
    virtual uint32_t GetKind() = 0;       // slot 6 (+0x18)
    virtual void SetKind(uint32_t kind) = 0; // slot 7
    virtual void AddReadKeyTranslation(cITSPersistKeyTranslation *rule) = 0;  // slot 8 (+0x20, 0x1d24b0)
    virtual void AddWriteKeyTranslation(cITSPersistKeyTranslation *rule) = 0; // slot 9 (+0x24, 0x1d2440)
};

} // namespace

// 0x1e5770
bool cTSKeyXlate::TranslateKey(const cGZPersistResourceKey *from, cGZPersistResourceKey *to)
{
    *to = *from;
    if (from->group != mFromGroup) return false;
    to->group = mToGroup;
    return true;
}

// 0x1dab60 (__cdecl)
void __cdecl InstallSegmentKeyTranslations(cIGZUnknown *segment)
{
    auto *seg = static_cast<cITSPersistDBSegmentRules *>(segment);
    seg->AddReadKeyTranslation(new cTSKeyXlate(0xffffffffu, seg->GetGroup()));
    seg->AddWriteKeyTranslation(new cTSKeyXlate(seg->GetGroup(), 0xffffffffu));
    seg->AddReadKeyTranslation(new cTSKeyXlate(0xfffffffeu, seg->GetGroup()));
}
