#pragma once
#include "game/owned.h"
#include "audio/cITSAudioAmbiencePrimitive.h"
#include "rz/cRZStd.h"

#include <cstdint>

// QueryServiceValue's fallback text, LogD3DError's format ("%s": the text) and category, and the byte
// cRZStd's constructor tests for modes 4 and 5 (1 at load).
TS2_OWNED_STATIC(const char, da1088)[];
TS2_OWNED_STATIC(const char, da10a0)[];
TS2_OWNED_STATIC(const char, da10b8)[];
TS2_OWNED_STATIC(uint8_t, ff246c);

// Small helpers that each block many functions. RVAs are 1.18.0.187.

// cRZStd: rz/cRZStd.h (its constructor is in MiscHelpersA.cpp).

// The base every global ambience primitive derives from (vtable 0xdaddbc, 0xc bytes): a reference count and the
// primitive's id. Init and Shutdown succeed, Update does nothing; GetValue is each primitive's own. Our objects carry
// our compiler's table (OwnVTable(); a vtable pair with 0xdaddbc, tests/vt_pairs.cpp).
class cTSAudioAmbienceGlobalPrimitiveBase : public cITSAudioAmbienceGlobalPrimitive {
public:
    static constexpr uint32_t kVTable = 0xdaddbc;
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;

    // 0x2439de (src/rz/MiscHelpersA.size.cpp). Called by the 32 primitive constructors around 0x235209.
    explicit cTSAudioAmbienceGlobalPrimitiveBase(uint32_t id);
    // 0x2439f4 (slot 8 is the deleting destructor, 0x2439fb).
    virtual ~cTSAudioAmbienceGlobalPrimitiveBase();

    bool QueryInterface(uint32_t iid, void **out) override; // 0x243a1a
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    uint32_t GetId() override { return mId; }
    void Update(uint32_t) override {}

    static const void *OwnVTable();

protected:
    uint32_t mRefCount = 0; // +4
    uint32_t mId;           // +8
};
static_assert(sizeof(cTSAudioAmbienceGlobalPrimitiveBase) == 0xc, "cTSAudioAmbienceGlobalPrimitiveBase layout");

extern "C" const OwnedVTable ts2_cTSAudioAmbienceGlobalPrimitiveBase_vftable;
inline const void *cTSAudioAmbienceGlobalPrimitiveBase::OwnVTable()
{
    return &ts2_cTSAudioAmbienceGlobalPrimitiveBase_vftable;
}

// A node of an MSVC std::map/std::set, with 4-byte keys and a 4-byte mapped value at +0x14 (the
// node is 0x18 bytes). The mapped value is an object whose slot 2 (Release) is called on erase.
struct TreeNodeMapped {
    TreeNodeMapped *mLeft;   // +0
    TreeNodeMapped *mParent; // +4
    TreeNodeMapped *mRight;  // +8
    uint8_t mColor;          // +0xc
    uint8_t mIsNil;          // +0xd
    uint8_t mPad[2];         // +0xe
    uint32_t mKey;           // +0x10
    void *mValue;            // +0x14: released on erase when non-null

    static constexpr uint32_t kSize = 0x18;
};

static_assert(sizeof(TreeNodeMapped) == TreeNodeMapped::kSize, "TreeNodeMapped layout");

// The object whose tree is erased (its identity is not known; the original only passes this
// through). 0x1fc790 (__thiscall, ret 8).
struct TreeEraser {
    uint32_t mUnused;

    // Erases the subtree at node: the right subtree first (recursively), then the node's value is
    // released (slot 2, when non-null), the node is deleted (0x18 bytes), and the walk continues
    // with its left child. head is passed along unchanged. Returns this. The frame is noexcept
    // (FuncInfo flags 5) with no try blocks, so it is noexcept here too.
    void *EraseSubtree(void *head, TreeNodeMapped *node) noexcept;
};

// 0x18de70 (__cdecl, one argument, not cleared by the callee): asks the service object for a
// held object (QueryInterface-like slot 5 with identifiers 0x85522803 and 0xc55289ba), calls its
// slot 30 (GetErrorString) with the code, releases the held object and returns the text, or the
// fallback text at 0xda1088 when there is none. The service must exist (the original dereferences
// the held object without checking it).
const char *QueryServiceValue(long code);

// 0x18def0 (__cdecl, three arguments): reports a bad Direct3D return code. Builds a temporary
// cRZStd(3, file, line) on the stack and calls its slot 2 (cdecl, this first) with the category
// "D3DError", 3, the format "Bad return code : %s" and QueryServiceValue(hr) (the result's text).
// file and line are the reporting source file and line (cRZStd::mFile / mLine; slot 2 prints them).
void LogD3DError(long hr, const char *file, uint32_t line);

// 0xb41750 (__cdecl, two arguments): asks the service object for a held object (slot 5 with
// identifiers 0xa417445e and 0x5a4), calls its slot 7 (SendInputEvent) with (0xf, window, arg2)
// to post a modal dialog result, then releases the held object. Returns nothing; the original
// leaves whatever the last call left in eax, which is not reproduced.
void ServiceCallWithHeld(const void *window, uint32_t arg2);
