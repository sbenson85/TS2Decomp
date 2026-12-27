// The roof pattern tool (src/ts/cTSUserToolRoofPattern.h). Built for size, as the original is.
#include "ts/cTSUserToolRoofPattern.h"

#include "rz/StaticGetters2.h" // GetCachedSingletonB
#include "rz/cIGZVariant.h"
#include "ts/UndoRecords.h"
#include "ui/cTSMainToolbar.h"

namespace {

constexpr int32_t kRoofView = 3; // cITSMainToolbar::SetView
constexpr uint32_t kNoPattern = 0xdeadbeef;

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

} // namespace

// 0x6ab01e
cTSUserToolRoofPattern::cTSUserToolRoofPattern() : mSavedView(kRoofView) {}

// 0x6ab058
cTSUserToolRoofPattern::~cTSUserToolRoofPattern() noexcept = default;

// 0x6ab0c0
cIGZUnknown *__cdecl cTSUserToolRoofPattern::Create() { return new cTSUserToolRoofPattern; }

// 0x6ab0f8
bool cTSUserToolRoofPattern::Init(uint32_t a1)
{
    cTSUserToolBuyBuild::Init(a1);
    cITSMainToolbar *const toolbar = Toolbar();
    mSavedView = toolbar->View();
    toolbar->SetView(kRoofView);

    const uint32_t pattern = *reinterpret_cast<cIGZVariant *>(a1)->AsUint32Ref();
    if (pattern == kNoPattern) return true;
    if (!mRecord) undorecords::Renew(mRecord, mUndoManager);
    if (mRecord && mRecord->SetPattern(pattern)) {
        PushUndoable(mRecord.Get());
        undorecords::Renew(mRecord, mUndoManager);
    }
    return true;
}

// 0x6ab1cb
bool cTSUserToolRoofPattern::Shutdown()
{
    if (mRecord) {
        mRecord->Shutdown();
        mRecord = nullptr;
    }
    cITSMainToolbar *const toolbar = Toolbar();
    if (toolbar->View() == kRoofView && mSavedView != kRoofView) toolbar->SetView(mSavedView);
    return true;
}

// 0x6ab0f2
uint32_t cTSUserToolRoofPattern::UnidentifiedSlot15() { return kClassId; }

// 0x6ab0b3
void cTSUserToolRoofPattern::OnDeactivateTool()
{
    if (mRecord) mRecord->Commit();
}
