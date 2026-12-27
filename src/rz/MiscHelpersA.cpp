#include "rz/MiscHelpersA.h"

#include "game/game.h"
#include "gz/cGZWinMgrW32.h"     // cIGZWinMgr
#include "gz/cGraphicSystemDX.h" // nGZGraphic4::cIGraphicSystemDX
#include "gz/cIGZFrameWork.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"

#include <bit>
#include <new>

namespace {

// The framework's GetSystemService identifiers of 0x18de70: the graphic system (its 0xc55289ba face is the
// cIGraphicSystemDX face). The output pointer is pushed first, so the first identifier is the last one pushed.
constexpr uint32_t kQueryFirstA = nGZGraphic4::cGraphicSystemDX::kServiceId;
constexpr uint32_t kQuerySecondA = nGZGraphic4::cGraphicSystemDX::kIidGraphicSystem;
// 0xb41750's: the window manager (cIGZWinMgr).
constexpr uint32_t kQueryFirstB = 0xa417445e;
constexpr uint32_t kQuerySecondB = cIGZWinMgr::kIid;

// The texts (the fallback 0x18de70 returns when the held object's result is null, and the category and format
// 0x18def0 passes to cRZStd's slot 2) and the byte the constructor tests for mode 4 and 5 (non-zero enables the
// bit 3 rule) are owned statics (MiscHelpersA.h).

// Releases a held object when the enclosing function exits, on the normal path and when an
// exception unwinds through it. The original releases its holder in the same places (through
// the unwind cleanup of its frame).
struct ReleaseHeldOnExit {
    void *&object;
    ~ReleaseHeldOnExit() { ReleaseHeldObject(object); }
};

struct ScopedRefOnExit {
    ScopedRef &ref;
    ~ScopedRefOnExit() { ref.ReleaseObject(); }
};

} // namespace

// The constructor under a C name for its hook (src/hook/tables/MiscHelpersA.cpp).
#pragma comment(linker, "/alternatename:_AN_cRZStd_Constructor=??0cRZStd@@QAE@IPBDI@Z")

__declspec(noinline) cRZStd::cRZStd(uint32_t mode, const char *file, uint32_t line) // a call in 0x18def0
    : mFile(file), mLine(line)
{
    const uint32_t nibble = mode & 0x0fu;
    uint32_t flags = kFlagReport | kFlagWithFile | (nibble << 4);
    if (nibble != 8) {
        if (ts2_rva_ff246c != 0 && (nibble == 4 || nibble == 5)) flags &= ~kFlagWithFile;
        if (nibble == 4 || nibble == 5 || nibble == 7) flags |= kFlagStdOut;
        if (nibble == 0 || nibble == 1 || nibble == 2 || nibble == 6) flags |= kFlagAsk;
    }
    mFlags = flags;
}

// The constructor is in MiscHelpersA.size.cpp; its C name (and the table's) is given here, in an object the
// program always links, so the name pulls that object in.
#pragma comment(linker, "/alternatename:_ts2_cTSAudioAmbienceGlobalPrimitiveBase_vftable=??_7cTSAudioAmbienceGlobalPrimitiveBase@@6B@")
#pragma comment(linker, "/alternatename:_AN_cTSAudioAmbienceGlobalPrimitiveBase_Constructor=??0cTSAudioAmbienceGlobalPrimitiveBase@@QAE@I@Z")
#pragma comment(linker, "/alternatename:_AN_cTSAudioAmbienceGlobalPrimitiveBase_Destructor=??1cTSAudioAmbienceGlobalPrimitiveBase@@UAE@XZ")
#pragma comment(linker, "/alternatename:_AN_cTSAudioAmbienceGlobalPrimitiveBase_QueryInterface=?QueryInterface@cTSAudioAmbienceGlobalPrimitiveBase@@UAE_NIPAPAX@Z")

cTSAudioAmbienceGlobalPrimitiveBase::~cTSAudioAmbienceGlobalPrimitiveBase() = default;

bool cTSAudioAmbienceGlobalPrimitiveBase::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kGZIID_cIGZUnknown || iid == cITSAudioAmbiencePrimitive::kIID ||
        iid == cITSAudioAmbienceGlobalPrimitive::kIID) {
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// 0x178b60 (shared): at zero the object deletes itself through its table.
uint32_t cTSAudioAmbienceGlobalPrimitiveBase::Release()
{
    if (--mRefCount != 0) return mRefCount;
    delete this;
    return 0;
}

void *TreeEraser::EraseSubtree(void *head, TreeNodeMapped *node) noexcept
{
    while (!node->mIsNil) {
        EraseSubtree(head, node->mRight);
        TreeNodeMapped *left = node->mLeft;
        if (void *value = node->mValue) static_cast<cIGZUnknown *>(value)->Release();
        ::operator delete(node, TreeNodeMapped::kSize);
        node = left;
    }
    return this;
}

__declspec(noinline) const char *QueryServiceValue(long code) // a call in 0x18def0, as in the original
{
    void *held = nullptr;
    ReleaseHeldOnExit release{held};
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kQueryFirstA, kQuerySecondA, &held);
    // The original does not check held here; a missing service ends in a null call.
    const char *text = static_cast<nGZGraphic4::cIGraphicSystemDX *>(held)->GetErrorString(code);
    return text ? text : ts2_rva_da1088;
}

void LogD3DError(long hr, const char *file, uint32_t line)
{
    cRZStd log(3, file, line);
    cRZStd *const report = &log; // the original calls Report through the table
    report->Report(ts2_rva_da10b8, 3, ts2_rva_da10a0, QueryServiceValue(hr));
}

void ServiceCallWithHeld(const void *window, uint32_t arg2)
{
    ScopedRef held{nullptr};
    ScopedRefOnExit release{held};
    if (cIGZFrameWork *framework = RZFramework()) framework->GetSystemService(kQueryFirstB, kQuerySecondB, &held.mObject);
    static_cast<cIGZWinMgr *>(held.mObject)->SendInputEvent(0xf, std::bit_cast<uintptr_t>(window), arg2); // no check on the answer, as in the original
}
