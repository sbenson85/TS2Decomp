// The thumbnail factories of src/ui/cTSUIThumbnailFactorySimHead.h (a sim's head, and its shadow) and what a head wears
// (src/ui/SimHeadAccessories.h). Slots with a folded body are not hooked (docs/subsystems/ui-game/thumbnails-and-album.md);
// our vtables hold our own copies.
#include "hook/hooks.h"
#include "ui/SimHeadAccessories.h"
#include "ui/cTSUIThumbnailFactorySimHead.h"

#include <new>

namespace {

using Head = cTSUIThumbnailFactorySimHead;
using Shadow = cTSUIThumbnailFactorySimHeadShadow;

template <class T> struct LifetimeAdapters {
    static T *__fastcall Construct(T *self, void *) { return ::new (self) T; }
    static void __fastcall Destruct(T *self, void *) { self->T::~T(); }
    static T *__fastcall DeletingDestructor(T *self, void *, uint32_t flags)
    {
        self->T::~T();
        if (flags & 1) ::operator delete(self, sizeof(T));
        return self;
    }
};

// The factory face's slots take that face, and the message face's its own.
template <class T> struct KeyAdapters {
    static void __fastcall ResolveKey(cITSUIThumbnailFactory *self, void *, cGZPersistResourceKey *key)
    {
        [[msvc::forceinline_calls]] static_cast<T *>(self)->T::ResolveKey(key);
    }
};

struct HeadAdapters {
    static bool __fastcall CreateInstance(Head *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid,
                                          void **out, uint32_t loadFlags, uint32_t reserved)
    {
        [[msvc::forceinline_calls]] return self->Head::CreateInstance(record, riid, out, loadFlags, reserved);
    }
    static bool __fastcall AddSubject(Head *self, void *, uint32_t instance, uint32_t resource)
    {
        [[msvc::forceinline_calls]] return self->Head::AddSubject(instance, resource);
    }
    static void __fastcall RemoveSubject(Head *self, void *, uint32_t instance, uint32_t resource)
    {
        [[msvc::forceinline_calls]] self->Head::RemoveSubject(instance, resource);
    }
    static bool __fastcall Init(cITSUIThumbnailFactory *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Head *>(self)->Head::Init();
    }
    static bool __fastcall Shutdown(cITSUIThumbnailFactory *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Head *>(self)->Head::Shutdown();
    }
    static bool __fastcall RenderWithProperties(cITSUIThumbnailFactory *self, void *, uint32_t loadFlags,
                                                cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                                                uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return static_cast<Head *>(self)->Head::RenderWithProperties(
            loadFlags, properties, instance, resource, iid, out);
    }
    static bool __fastcall DoMessage(cIGZMessageTarget2 *self, void *, void *message)
    {
        [[msvc::forceinline_calls]] return static_cast<Head *>(self)->Head::DoMessage(message);
    }
};

struct ShadowAdapters {
    static bool __fastcall Render(cITSUIThumbnailFactory *self, void *, uint32_t instance, uint32_t resource, uint32_t iid,
                                  void **out)
    {
        [[msvc::forceinline_calls]] return static_cast<Shadow *>(self)->Shadow::Render(instance, resource, iid, out);
    }
};

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactorySimHead_Construct", 0x72cba7, 32, 0x1c036ba5,
     reinterpret_cast<void *>(&LifetimeAdapters<Head>::Construct)},
    {"cTSUIThumbnailFactorySimHead_Destruct", 0x72cc49, 32, 0x1ae3a89a,
     reinterpret_cast<void *>(&LifetimeAdapters<Head>::Destruct)},
    {"cTSUIThumbnailFactorySimHead_DeletingDestructor", 0x72ccb1, 32, 0x1197f8b3,
     reinterpret_cast<void *>(&LifetimeAdapters<Head>::DeletingDestructor)},
    {"cTSUIThumbnailFactorySimHead_Create", 0x72cf3d, 32, 0x2c240abe, reinterpret_cast<void *>(&Head::Create)},
    {"cTSUIThumbnailFactorySimHead_CreateInstance", 0x72cce8, 32, 0xa3fced17,
     reinterpret_cast<void *>(&HeadAdapters::CreateInstance)},
    {"cTSUIThumbnailFactorySimHead_AddSubject", 0x72cff5, 32, 0x400042e2,
     reinterpret_cast<void *>(&HeadAdapters::AddSubject)},
    {"cTSUIThumbnailFactorySimHead_RemoveSubject", 0x72cfd7, 30, 0xdaf0a0d4,
     reinterpret_cast<void *>(&HeadAdapters::RemoveSubject)},
    {"cTSUIThumbnailFactorySimHead_Init", 0x72cf83, 32, 0x9a0ac2d2, reinterpret_cast<void *>(&HeadAdapters::Init)},
    {"cTSUIThumbnailFactorySimHead_Shutdown", 0x72ddd1, 32, 0x92e46553,
     reinterpret_cast<void *>(&HeadAdapters::Shutdown)},
    {"cTSUIThumbnailFactorySimHead_ResolveKey", 0x72ddf2, 32, 0x5d48a280,
     reinterpret_cast<void *>(&KeyAdapters<Head>::ResolveKey)},
    {"cTSUIThumbnailFactorySimHead_RenderWithProperties", 0x72cd64, 32, 0xbf40f951,
     reinterpret_cast<void *>(&HeadAdapters::RenderWithProperties)},
    {"cTSUIThumbnailFactorySimHead_DoMessage", 0x72cdc9, 32, 0x41c978d6,
     reinterpret_cast<void *>(&HeadAdapters::DoMessage)},
    {"cTSUIThumbnailFactorySimHeadShadow_Construct", 0x72dfa0, 31, 0xe3759532,
     reinterpret_cast<void *>(&LifetimeAdapters<Shadow>::Construct)},
    {"cTSUIThumbnailFactorySimHeadShadow_Destruct", 0x72dfbf, 18, 0x188a6993,
     reinterpret_cast<void *>(&LifetimeAdapters<Shadow>::Destruct)},
    {"cTSUIThumbnailFactorySimHeadShadow_DeletingDestructor", 0x72dfd1, 31, 0x9f6180ac,
     reinterpret_cast<void *>(&LifetimeAdapters<Shadow>::DeletingDestructor)},
    {"cTSUIThumbnailFactorySimHeadShadow_Create", 0x72e446, 32, 0x4350812b, reinterpret_cast<void *>(&Shadow::Create)},
    {"cTSUIThumbnailFactorySimHeadShadow_ResolveKey", 0x72e4f5, 32, 0x4ee306f4,
     reinterpret_cast<void *>(&KeyAdapters<Shadow>::ResolveKey)},
    {"cTSUIThumbnailFactorySimHeadShadow_Render", 0x72e105, 32, 0xf3c28745,
     reinterpret_cast<void *>(&ShadowAdapters::Render)},
    {"simhead_SumAlpha", 0x72e499, 27, 0x1d69f7a7, reinterpret_cast<void *>(&simhead::SumAlpha)},
    {"simhead_BlurRowStart", 0x72e043, 32, 0xe228349d, reinterpret_cast<void *>(&simhead::BlurRowStart)},
    {"simhead_BlurRowMiddle", 0x72dff8, 32, 0xe1bb2012, reinterpret_cast<void *>(&simhead::BlurRowMiddle)},
    {"simhead_BlurRowEnd", 0x72e081, 32, 0x097c56da, reinterpret_cast<void *>(&simhead::BlurRowEnd)},
    {"simhead_AddRow", 0x72e4b4, 30, 0x7db31fe5, reinterpret_cast<void *>(&simhead::AddRow)},
    {"simhead_AddRowTimes", 0x72e4d2, 32, 0xb5c43e88, reinterpret_cast<void *>(&simhead::AddRowTimes)},
    {"simhead_BlurColumns", 0x72e0bf, 32, 0x0d8b3948, reinterpret_cast<void *>(&simhead::BlurColumns)},
    {"CopyGripObjects", 0x3a98d0, 32, 0xdbbc9627, reinterpret_cast<void *>(&CopyGripObjects)},
    {"CopyNodeTransforms", 0x3aa130, 32, 0xec2400c2, reinterpret_cast<void *>(&CopyNodeTransforms)},
};
REGISTER_HOOKS(kHooks);

} // namespace
