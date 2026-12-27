#pragma once
// nTSSG::cTSRenderTargetTextureManager (lane 261129g; docs/subsystems/scenegraph/ntssg-render-target-texture-manager.md):
// the common system's render-target texture manager (class 0xed0e4590 of the director's COM, interface 0xed0e458a;
// cTSCommonSystem slot 5 hands it out). It packs small render targets (the projective lights' and the blurred targets'
// shadow maps) into big shared ones: a page is one render target texture, registered with the texture manager as
// "RTTM_<n>", carved into regions by an atlas packer (nGZGraphic4::cTextureAtlas). A region is named by its page index
// and its atlas node. RVAs 1.18.0.187; all /O2.
//
// Layout (0x28, operator new): cITSRenderTargetTextureManager +0 (vtable 0xeb8324, 11 slots), cIGZMessageTarget2 +4
// (0xeb8354), then the members below.
//
// Its debug cheat, `rttManager` (cTSRenderTargetTextureManagerDebugCheat, 0xa0, vtable 0xeb837c), is made and registered
// by Init and unregistered by name by Shutdown. Its one option, -listPages, sets a bit nothing reads: the command does
// nothing but parse.
//
// Standalone shape (docs/standalone-shape.md): the director's factory 0xcbf380 is hooked and is the only constructor call
// (constructor 0xcbec40, destructor 0xcbee00, deleting destructor 0xcbee30), so every manager carries our vtables; the
// slots, the page helper 0xcbeec0 and the cheat (made only by Init's helper 0xcbf610: constructor 0xcbec90, destructor
// 0xcbee50) are in effect through it. The cheat registry's add 0xb39640 is in sg/cTSSGSystemHelpers.h, the option parser
// (CheatOptionSpec) in ts/cTSEffectCheats.h.
#include "gz/cIGZBuffer.h" // cGZRect
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cTextureAtlas.h"
#include "sg/cTextureManager.h" // cTextureHandle
#include "ts/cCheatCommand.h"
#include "ts/cTSEffectCheats.h" // CheatOptionSpec

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"
#include <vector>

namespace nTSSG {

// A region handed out: the page's index and the region's atlas node (-1 for none).
struct RttRegion {
    int32_t page;
    int32_t region;
};
static_assert(sizeof(RttRegion) == 8);

// The interface (0xed0e458a).
class cITSRenderTargetTextureManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;     // 3
    virtual bool Shutdown() = 0; // 4
    // 5: a width x height region in a page of `format` (0-4, below), a new page when none has room.
    virtual RttRegion Allocate(int32_t width, int32_t height, int32_t format) = 0;
    virtual bool Free(int32_t page, int32_t region) = 0;                                  // 6
    virtual uint32_t GetTextureId(int32_t page, int32_t region) = 0;                      // 7: the page's texture id
    virtual bool GetUvRect(int32_t page, int32_t region, float *min, float *max) = 0;     // 8: {u, v} corners
    virtual bool GetRegionRect(int32_t page, int32_t region, cGZRect *out) = 0;           // 9: texels
    virtual ~cITSRenderTargetTextureManager() = default;                                  // 10: the deleting destructor
};

// One page (0x34): a render target and its packing tree. The copy (0xcbeae0 is the atlas's) and the destruction (the
// handle, then the atlas) are the compiler's.
struct RttPage {
    nGZGraphic4::cTextureAtlas atlas;      // +0x00
    int32_t format = 0;                    // +0x20 the format asked for (-1 or less: any)
    int32_t width = 0;                     // +0x24 the device texture's
    int32_t height = 0;                    // +0x28
    int32_t uses = 0;                      // +0x2c regions handed out from it
    nGZSceneGraph::cTextureHandle handle;  // +0x30 the texture manager's id for the target
};
static_assert(sizeof(RttPage) == 0x34);
static_assert(offsetof(RttPage, format) == 0x20 && offsetof(RttPage, width) == 0x24 &&
              offsetof(RttPage, height) == 0x28 && offsetof(RttPage, uses) == 0x2c && offsetof(RttPage, handle) == 0x30);

class cTSRenderTargetTextureManager : public cITSRenderTargetTextureManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kIid = 0xed0e458a;
    static constexpr uint32_t kClassId = 0xed0e4590;
    static constexpr uint32_t kIidMessageTarget = 0x452294aa; // the +4 face's
    static constexpr uint32_t kIidMessage = 0x65297976;       // DoMessage's QueryInterface
    static constexpr int32_t kDefaultMinPageSize = 0x200;
    static constexpr uint32_t kTextureFlags = 5;              // the texture manager's Add flags for a page
    // The page formats (the render target's format bits, alpha bits, stencil bits): 0 32/8/0, 1 16/4/0, 2 8/8/0 (the
    // three fixed-size ones, interchangeable upwards), 3 32/8/0 and 4 24/0/8 the display's size; anything else 32/8/0 at
    // the minimum size.
    static constexpr int32_t kFixedFormats = 3;

    cTSRenderTargetTextureManager();           // 0xcbec40
    ~cTSRenderTargetTextureManager() override; // 0xcbee00; deleting 0xcbee30
    static cTSRenderTargetTextureManager *__cdecl Create();                            // 0xcbf380: null on failure
    static cTSRenderTargetTextureManager *__fastcall Construct(void *memory, void *); // the tests' way to the constructor

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0xcbf420 (iids 1, kIid, kIidMessageTarget)
    uint32_t AddRef() override;                             // 1: shared 0x15e520 (++mRefCount)
    uint32_t Release() override;                            // 2: shared_vf_23d140 (deletes through slot 10)

    // Face +4, slot 3: 0xcbf300 (ret 4): the message's QueryInterface(0x65297976) (the face got released at once);
    // false whatever it answers.
    bool DoMessage(void *message) override;

    bool Init() override;     // 0xcbf3f0: once: the debug cheat made and registered; true
    bool Shutdown() override; // 0xcbf6d0: when started: the cheat unregistered, every page dropped; true
    // 0xcbf150 (ret 0x10): the first page of a fitting format with room, else a new page (kept even when the region does
    // not fit in it); {-1, -1} when no page could be made, {page, -1} when the new page has no room.
    RttRegion Allocate(int32_t width, int32_t height, int32_t format) override;
    bool Free(int32_t page, int32_t region) override;                              // 0xcbf670 (ret 8)
    uint32_t GetTextureId(int32_t page, int32_t region) override;                  // 0xcbf5c0 (ret 8): -1 for none
    bool GetUvRect(int32_t page, int32_t region, float *min, float *max) override; // 0xcbf4e0 (ret 0x10)
    bool GetRegionRect(int32_t page, int32_t region, cGZRect *out) override;       // 0xcbf480 (ret 0xc)

    // 0xcbeec0 (ret 0x10): a new render target for `page` (at least the minimum size each way), named "RTTM_<count>"
    // and added to the texture manager; the page's format, size and tree set from it. False (the page partly set) when
    // the target is not made, not added or has no device texture.
    bool CreatePage(int32_t width, int32_t height, int32_t format, RttPage *page);

    // The page a slot names when it has regions handed out, else null (the slots' shared check).
    RttPage *UsedPage(int32_t page);

    uint8_t mStarted = 0;                // +0x08
    uint32_t mRefCount = 0;              // +0x0c
    MessageIdSet mMessageIds;      // +0x10 (nothing adds to it)
    int32_t mMinPageSize = kDefaultMinPageSize; // +0x18
    std::vector<RttPage> mPages;         // +0x1c
};
static_assert(offsetof(cTSRenderTargetTextureManager, mStarted) == 0x08 &&
              offsetof(cTSRenderTargetTextureManager, mRefCount) == 0x0c &&
              offsetof(cTSRenderTargetTextureManager, mMessageIds) == 0x10 &&
              offsetof(cTSRenderTargetTextureManager, mMinPageSize) == 0x18 &&
              offsetof(cTSRenderTargetTextureManager, mPages) == 0x1c,
              "cTSRenderTargetTextureManager layout");
static_assert(sizeof(cTSRenderTargetTextureManager) == 0x28, "cTSRenderTargetTextureManager size");

// A counted pointer kept for the object's life (slot 1 when set, slot 2 at destruction).
struct CheatManagerRef {
    cIGZUnknown *p;
    explicit CheatManagerRef(cIGZUnknown *object) : p(object)
    {
        if (p) p->AddRef(); // receiver: the manager (cIGZUnknown, slot 1)
    }
    CheatManagerRef(const CheatManagerRef &) = delete;
    CheatManagerRef &operator=(const CheatManagerRef &) = delete;
    ~CheatManagerRef()
    {
        if (p) p->Release(); // receiver: the manager (cIGZUnknown, slot 2)
    }
};

// `rttManager` (0xa0, vtable 0xeb837c).
class cTSRenderTargetTextureManagerDebugCheat : public cCheatCommand {
public:
    static constexpr uint32_t kListPages = 0; // -listPages' bit (nothing reads it)

    explicit cTSRenderTargetTextureManagerDebugCheat(cIGZUnknown *manager); // 0xcbec90 (ret 4)
    ~cTSRenderTargetTextureManagerDebugCheat() override;                    // deleting 0xcbee50 (slot 9)

    void Execute(nGZCommandParser::cIArguments *args) override; // 4: 0xcbf360: the arguments parsed
    const char *GetName() override;                             // 5: 0xcbf410 "rttManager"
    const char *GetHelp(uint32_t index) override;               // 6: 0xbc6650 shared_vf_bc6650 (the parser's help)

    CheatManagerRef mManager; // +0x0c
    CheatOptionSpec mSpec;    // +0x10 (bits +0x80)
    // UNKNOWN: +0x9c: never written or read by the cheat command (0xcbec90, 0xcbf360).
    uint32_t mUnidentified9c;         // +0x9c never written or read
};
static_assert(offsetof(cTSRenderTargetTextureManagerDebugCheat, mManager) == 0x0c &&
              offsetof(cTSRenderTargetTextureManagerDebugCheat, mSpec) == 0x10 &&
              offsetof(cTSRenderTargetTextureManagerDebugCheat, mUnidentified9c) == 0x9c,
              "cTSRenderTargetTextureManagerDebugCheat layout");
static_assert(sizeof(cTSRenderTargetTextureManagerDebugCheat) == 0xa0, "cTSRenderTargetTextureManagerDebugCheat size");

// 0xcbf610 (cdecl): a new `rttManager` cheat for `manager` handed to the cheat registry (null when the allocation fails,
// as the original).
void __cdecl RegisterRttDebugCheat(cIGZUnknown *manager);
// 0xb397b0 (cdecl): the command called `name` removed from the cheat system, when the property testingCheatsEnabled is on
// (nTSSG::RegisterCheatIfTestingEnabled's counterpart; this class's cheat is the only one removed through it).
__declspec(noinline) void __cdecl UnregisterCheatIfTestingEnabled(const char *name);
// 0xcbf720 (cdecl, 12 bytes): the registry's command named "rttManager" removed.
void __cdecl UnregisterRttDebugCheat();

} // namespace nTSSG
