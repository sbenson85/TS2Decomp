// nTSSG::cTSRenderTargetTextureManager and its `rttManager` cheat (lane 261129g): see sg/cTSRenderTargetTextureManager.h
// and docs/subsystems/scenegraph/ntssg-render-target-texture-manager.md.
#include "sg/cTSRenderTargetTextureManager.h"
#include "sg/cTSSGSystemHelpers.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cTextureDX.h"    // cITextureBase
#include "ifaces/cITSCheatSystem.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cTextureImage.h"
#include "ts/cITSCheatSystem.h"

#include <new>

namespace nTSSG {

namespace {

using nGZSceneGraph::cIRenderTargetTexture;
using nGZSceneGraph::cTextureHandle;

constexpr uint32_t kPropertyService = 0x0ac1887e;   // the framework's property manager
constexpr uint32_t kRenderTargetClass = 0x2b96cc2b; // nGZSceneGraph::cRenderTargetTexture's COM class
// Every page target: one colour target, created with flags 1, cleared to transparent black (the original passes a zeroed
// .bss block, 0x1107778, that nothing writes).
constexpr uint32_t kTargets = 1;
constexpr uint32_t kCreateFlags = 1;
const float kClearColour[4] = {};
constexpr float kDisplayScale = 1.0f; // formats 3 and 4: the display's size

// The cheat's name: its GetName and the registry's remove-by-name (one string in the original, 0xeb836c).
const char kCheatName[] = "rttManager";

// A counted local (released at scope end).
template <class T> struct Held {
    T *p = nullptr;
    Held() = default;
    Held(const Held &) = delete;
    Held &operator=(const Held &) = delete;
    ~Held()
    {
        if (p) p->Release(); // receiver: the held object (cIGZUnknown, slot 2)
    }
    void **Out() { return reinterpret_cast<void **>(&p); }
};

cIRenderTargetTexture *NewRenderTarget(Held<cIRenderTargetTexture> &out)
{
    cIGZCOM *const director = GZCOM();
    director->GetClassObject(kRenderTargetClass, cIRenderTargetTexture::kIid, out.Out()); // receiver: the director
    return out.p;
}

// A system service, held while the caller uses it; null without a framework or when it has none.
template <class T> struct HeldService : Held<T> {
    HeldService(uint32_t service, uint32_t iid)
    {
        if (cIGZFrameWork *const framework = RZFramework()) framework->GetSystemService(service, iid, this->Out());
    }
};

// The property testingCheatsEnabled; false without it.
bool TestingCheatsEnabled(cIGZPropertyManagerString *properties)
{
    const GZServiceString key("testingCheatsEnabled");
    if (!properties->GetPropertySet()->HasProperty(&key)) return false;
    gz::AnyBoolean enabled(0);
    properties->GetPropertySet()->GetPropertyValue(&key, &enabled);
    return enabled.mValue != 0;
}

} // namespace

// ---- life ------------------------------------------------------------------------------------------------------------

cTSRenderTargetTextureManager::cTSRenderTargetTextureManager() = default;
cTSRenderTargetTextureManager::~cTSRenderTargetTextureManager() = default;

cTSRenderTargetTextureManager *__cdecl cTSRenderTargetTextureManager::Create()
{
    return new (std::nothrow) cTSRenderTargetTextureManager;
}

__declspec(noinline) cTSRenderTargetTextureManager *__fastcall cTSRenderTargetTextureManager::Construct(void *memory,
                                                                                                         void *)
{
    return ::new (memory) cTSRenderTargetTextureManager;
}

bool cTSRenderTargetTextureManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == 1 || iid == kIid) {
        *out = static_cast<cITSRenderTargetTextureManager *>(this);
    } else if (iid == kIidMessageTarget) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    // Through the object's own table, as the original (the class is final: a plain call would bind directly).
    using AddRefSlot = uint32_t(__thiscall *)(void *);
    (*reinterpret_cast<AddRefSlot *const *>(this))[1](this); // receiver: this (slot 1, AddRef)
    return true;
}

uint32_t cTSRenderTargetTextureManager::AddRef() { return ++mRefCount; }

uint32_t cTSRenderTargetTextureManager::Release()
{
    if (--mRefCount) return mRefCount;
    // Through the object's own table (slot 10, flags 1), as the original.
    using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
    (*reinterpret_cast<DeletingDestructor *const *>(this))[10](this, 1u); // receiver: this (slot 10)
    return 0;
}

bool cTSRenderTargetTextureManager::DoMessage(void *message)
{
    if (!message) return false;
    cIGZUnknown *face = nullptr;
    // receiver: the message (cIGZUnknown, slot 0)
    static_cast<cIGZUnknown *>(message)->QueryInterface(kIidMessage, reinterpret_cast<void **>(&face));
    if (face) face->Release(); // receiver: the face got (cIGZUnknown, slot 2)
    return false;
}

// ---- the slots -------------------------------------------------------------------------------------------------------

bool cTSRenderTargetTextureManager::Init()
{
    if (mStarted) return false;
    mStarted = 1;
    RegisterRttDebugCheat(static_cast<cITSRenderTargetTextureManager *>(this));
    return true;
}

bool cTSRenderTargetTextureManager::Shutdown()
{
    if (!mStarted) return false;
    mStarted = 0;
    UnregisterRttDebugCheat();
    mPages.clear();
    return true;
}

RttPage *cTSRenderTargetTextureManager::UsedPage(int32_t page)
{
    if (page < 0 || static_cast<uint32_t>(page) >= mPages.size()) return nullptr;
    RttPage &found = mPages[static_cast<uint32_t>(page)];
    return found.uses > 0 ? &found : nullptr;
}

RttRegion cTSRenderTargetTextureManager::Allocate(int32_t width, int32_t height, int32_t format)
{
    RttRegion result{0, nGZGraphic4::cTextureAtlas::kNone};
    if (!mPages.empty()) {
        do {
            RttPage &page = mPages[static_cast<uint32_t>(result.page)];
            const int32_t pageFormat = page.format;
            // A page of any format, the same format, or (both fixed-size) a smaller fixed format.
            const bool fits = pageFormat < 0 || pageFormat == format ||
                              (pageFormat < kFixedFormats && format < kFixedFormats && pageFormat < format);
            if (fits) {
                result.region = page.atlas.Allocate(width, height);
                if (result.region != nGZGraphic4::cTextureAtlas::kNone) {
                    ++page.uses;
                    break;
                }
            }
            ++result.page;
        } while (static_cast<uint32_t>(result.page) < mPages.size());
    }

    if (result.region == nGZGraphic4::cTextureAtlas::kNone) {
        result.page = -1;
        RttPage page;
        if (CreatePage(width, height, format, &page)) {
            result.region = page.atlas.Allocate(width, height);
            if (result.region != nGZGraphic4::cTextureAtlas::kNone) {
                page.format = format;
                ++page.uses;
                result.page = static_cast<int32_t>(mPages.size());
            }
            mPages.push_back(page); // kept even when the region did not fit
        }
    }
    return result;
}

bool cTSRenderTargetTextureManager::Free(int32_t page, int32_t region)
{
    RttPage *const found = UsedPage(page);
    if (!found) return false;
    found->atlas.Free(region);
    --found->uses;
    return true;
}

uint32_t cTSRenderTargetTextureManager::GetTextureId(int32_t page, int32_t)
{
    const RttPage *const found = UsedPage(page);
    return found ? found->handle.mId : cTextureHandle::kNone;
}

bool cTSRenderTargetTextureManager::GetUvRect(int32_t page, int32_t region, float *min, float *max)
{
    const RttPage *const found = UsedPage(page);
    if (!found) return false;
    // The region is not checked against the tree.
    const cGZRect rect = found->atlas.mNodes.data()[region].rect;
    const float width = static_cast<float>(found->width);
    const float height = static_cast<float>(found->height);
    // ORIGINAL-BUG: the top is divided by the width and the right by the height (the two swapped); square pages, the
    // only ones the fixed formats make at the default sizes, hide it.
    min[0] = static_cast<float>(rect.left) / width;
    min[1] = static_cast<float>(rect.top) / width;
    max[0] = static_cast<float>(rect.right) / height;
    max[1] = static_cast<float>(rect.bottom) / height;
    return true;
}

bool cTSRenderTargetTextureManager::GetRegionRect(int32_t page, int32_t region, cGZRect *out)
{
    const RttPage *const found = UsedPage(page);
    if (!found) return false;
    *out = found->atlas.mNodes.data()[region].rect; // the region is not checked against the tree
    return true;
}

bool cTSRenderTargetTextureManager::CreatePage(int32_t width, int32_t height, int32_t format, RttPage *page)
{
    cRZString name;
    name.Sprintf("RTTM_%d", static_cast<int32_t>(mPages.size()));
    Held<cIRenderTargetTexture> target;
    NewRenderTarget(target); // not checked

    const int32_t minimum = mMinPageSize;
    const int32_t w = width < minimum ? minimum : width;
    const int32_t h = height < minimum ? minimum : height;
    // receiver: cIRenderTargetTexture (slot 9 Create, slot 11 CreateRelative)
    switch (static_cast<uint32_t>(format)) {
    case 0: target.p->Create(w, h, 0x20, 8, 0, kTargets, kClearColour, kCreateFlags); break;
    case 1: target.p->Create(w, h, 0x10, 4, 0, kTargets, kClearColour, kCreateFlags); break;
    case 2: target.p->Create(w, h, 8, 8, 0, kTargets, kClearColour, kCreateFlags); break;
    case 3:
        target.p->CreateRelative(kDisplayScale, kDisplayScale, 0x20, 8, 0, kTargets, kClearColour, kCreateFlags);
        break;
    case 4:
        target.p->CreateRelative(kDisplayScale, kDisplayScale, 0x18, 0, 8, kTargets, kClearColour, kCreateFlags);
        break;
    default: target.p->Create(minimum, minimum, 0x20, 8, 0, kTargets, kClearColour, kCreateFlags); break;
    }
    if (!target.p->IsCreated()) return false; // receiver: cITexture (slot 6)

    // receiver: the texture manager (cITextureManager, slot 20)
    page->handle = cTextureHandle(nGZSceneGraph::TextureManager()->Add(target.p, name.ToChar(), kTextureFlags));
    if (page->handle.mId == cTextureHandle::kNone) return false;

    nGZGraphic4::cITextureBase *const device = target.p->GetDeviceTexture(0); // receiver: cITexture (slot 8)
    if (!device) return false;
    page->format = format;
    page->uses = 0;
    page->width = static_cast<int32_t>(device->GetWidth(0));   // receiver: cITextureBase (slot 17)
    page->height = static_cast<int32_t>(device->GetHeight(0)); // receiver: cITextureBase (slot 18)
    page->atlas.Init(page->width, page->height);
    return true;
}

// ---- the cheat -------------------------------------------------------------------------------------------------------

cTSRenderTargetTextureManagerDebugCheat::cTSRenderTargetTextureManagerDebugCheat(cIGZUnknown *manager)
    : mManager(manager), mSpec(true)
{
    // DEVIATION(prose): 0xcbec90 our wording
    mSpec.Define("Inspects the render target manager", "-listPages^", kListPages, "Shows the pages in use", 0);
}

// The parser, then the manager's reference (members in reverse), then the base.
cTSRenderTargetTextureManagerDebugCheat::~cTSRenderTargetTextureManagerDebugCheat() = default;

void cTSRenderTargetTextureManagerDebugCheat::Execute(nGZCommandParser::cIArguments *args)
{
    mSpec.Parse(args, static_cast<nGZCommandParser::cIBaseParser *>(mParser));
}

const char *cTSRenderTargetTextureManagerDebugCheat::GetName() { return kCheatName; }

const char *cTSRenderTargetTextureManagerDebugCheat::GetHelp(uint32_t index) { return mSpec.Help(GetName(), index); }

void __cdecl RegisterRttDebugCheat(cIGZUnknown *manager)
{
    auto *const cheat = new (std::nothrow) cTSRenderTargetTextureManagerDebugCheat(manager);
    nTSSG::RegisterCheatIfTestingEnabled(cheat);
}

void __cdecl UnregisterCheatIfTestingEnabled(const char *name)
{
    const HeldService<cIGZPropertyManagerString> properties(kPropertyService, cIGZPropertyManagerString::kIid);
    if (!properties.p || !TestingCheatsEnabled(properties.p)) return;
    const HeldService<ifaces::cITSCheatSystem> cheats(cITSCheatSystem::kClsid, cITSCheatSystem::kIid);
    if (cheats.p) cheats.p->UnregisterCommand(name);
}

void __cdecl UnregisterRttDebugCheat() { UnregisterCheatIfTestingEnabled(kCheatName); }

} // namespace nTSSG
