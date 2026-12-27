// The thumbnail factories of src/ui/cTSUIThumbnailFactoryObjPhoto.h: deck foundations, objects, neighbourhood decorations
// and the photo booth, and the context the service gives every factory. Slots with a folded body are not hooked
// (docs/subsystems/ui-game.md lists them); our vtables hold our own copies.
#include "hook/hooks.h"
#include "ui/cTSUIThumbnailFactoryObjPhoto.h"

#include <new>

namespace {

using Deck = cTSUIThumbnailFactoryDeckFoundation;
using Object = cTSUIThumbnailFactoryObject;
using Decoration = cTSUIThumbnailFactoryCANHObjects;
using Booth = cTSUIThumbnailFactoryPhotoBooth;
using Poser = cTSUIThumbnailFactoryPhotoBooth::cPoser;
using Context = cTSUIThumbnailFactoryContext;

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

template <class T> struct SubjectAdapters {
    static bool __fastcall AddSubject(T *self, void *, uint32_t instance, uint32_t resource)
    {
        [[msvc::forceinline_calls]] return self->T::AddSubject(instance, resource);
    }
};

struct ObjectAdapters {
    static void __fastcall RemoveSubject(Object *self, void *, uint32_t instance, uint32_t resource)
    {
        [[msvc::forceinline_calls]] self->Object::RemoveSubject(instance, resource);
    }
};

struct BoothAdapters {
    static bool __fastcall ClearPosers(Booth *self, void *)
    {
        [[msvc::forceinline_calls]] return self->Booth::ClearPosers();
    }
    static bool __fastcall AddPoser(Booth *self, void *, cITSPerson *person)
    {
        [[msvc::forceinline_calls]] return self->Booth::AddPoser(person);
    }
    static void __fastcall PlacePoser(Booth *self, void *, Poser *poser)
    {
        [[msvc::forceinline_calls]] self->Booth::PlacePoser(poser);
    }
    static void __fastcall ChoosePose(Booth *self, void *, Poser *poser, int32_t pose)
    {
        [[msvc::forceinline_calls]] self->Booth::ChoosePose(poser, pose);
    }
    // The factory face's slots take that face.
    static bool __fastcall Shutdown(cITSUIThumbnailFactory *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<Booth *>(self)->Booth::Shutdown();
    }
    static bool __fastcall RenderWithProperties(cITSUIThumbnailFactory *self, void *, uint32_t loadFlags,
                                                cIGZUnknown *properties, uint32_t instance, uint32_t resource,
                                                uint32_t iid, void **out)
    {
        [[msvc::forceinline_calls]] return static_cast<Booth *>(self)->Booth::RenderWithProperties(
            loadFlags, properties, instance, resource, iid, out);
    }
};

struct PoserAdapters {
    static Poser *__fastcall Construct(Poser *self, void *, cITSPerson *person, nGZSceneGraph::cITransformNode *transform,
                                       nGZSceneGraph::cICompositionTreeNode *model,
                                       nGZSceneDBAnim::cIChoreoQueue *queue, uint32_t number)
    {
        return ::new (self) Poser(person, transform, model, queue, number);
    }
    static void __fastcall Destruct(Poser *self, void *) { self->Poser::~Poser(); }
};

// The context's own slots take its second face; QueryInterface is hooked on the first.
struct ContextAdapters {
    using Face = cITSUIThumbnailFactoryContext;
    static bool __fastcall QueryInterface(Context *self, void *, uint32_t riid, void **out)
    {
        [[msvc::forceinline_calls]] return self->Context::QueryInterface(riid, out);
    }
    static cITSModelMaterialEntry *__fastcall GetMaterialAt(Face *self, void *, uint32_t index)
    {
        [[msvc::forceinline_calls]] return static_cast<Context *>(self)->Context::GetMaterialAt(index);
    }
    static void __fastcall AddMaterial(Face *self, void *, cITSModelMaterialEntry *material)
    {
        [[msvc::forceinline_calls]] static_cast<Context *>(self)->Context::AddMaterial(material);
    }
    static void __fastcall SetModelName(Face *self, void *, const cIGZString *name)
    {
        [[msvc::forceinline_calls]] static_cast<Context *>(self)->Context::SetModelName(name);
    }
    static void __fastcall SetSize(Face *self, void *, uint32_t width, uint32_t height)
    {
        [[msvc::forceinline_calls]] static_cast<Context *>(self)->Context::SetSize(width, height);
    }
    static void __fastcall ResetSize(Face *self, void *)
    {
        [[msvc::forceinline_calls]] static_cast<Context *>(self)->Context::ResetSize();
    }
};

const HookSpec kHooks[] = {
    {"cTSUIThumbnailFactoryDeckFoundation_Construct", 0x735525, 31, 0x29c7fa4c,
     reinterpret_cast<void *>(&LifetimeAdapters<Deck>::Construct)},
    {"cTSUIThumbnailFactoryDeckFoundation_Destruct", 0x735544, 18, 0x18b9d6bc,
     reinterpret_cast<void *>(&LifetimeAdapters<Deck>::Destruct)},
    {"cTSUIThumbnailFactoryDeckFoundation_DeletingDestructor", 0x735556, 31, 0xdde3920f,
     reinterpret_cast<void *>(&LifetimeAdapters<Deck>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryDeckFoundation_Create", 0x735575, 32, 0x785cd6e7, reinterpret_cast<void *>(&Deck::Create)},
    {"cTSUIThumbnailFactoryDeckFoundation_GetDeckInfo", 0x7355b8, 32, 0x4cf7fa9a,
     reinterpret_cast<void *>(&Deck::GetDeckInfo)},
    {"cTSUIThumbnailFactoryDeckFoundation_AddSubject", 0x7357b9, 32, 0x1e96e2d5,
     reinterpret_cast<void *>(&SubjectAdapters<Deck>::AddSubject)},
    {"cTSUIThumbnailFactoryObject_Construct", 0x73230c, 32, 0xf41015ce,
     reinterpret_cast<void *>(&LifetimeAdapters<Object>::Construct)},
    {"cTSUIThumbnailFactoryObject_Destruct", 0x7323a2, 32, 0x2b463edc,
     reinterpret_cast<void *>(&LifetimeAdapters<Object>::Destruct)},
    {"cTSUIThumbnailFactoryObject_DeletingDestructor", 0x7323e5, 32, 0x0e2e9ade,
     reinterpret_cast<void *>(&LifetimeAdapters<Object>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryObject_Create", 0x7324e6, 32, 0x471880fc, reinterpret_cast<void *>(&Object::Create)},
    {"cTSUIThumbnailFactoryObject_NeedsShapeColorLight", 0x73252c, 32, 0x5fa210b3,
     reinterpret_cast<void *>(&Object::NeedsShapeColorLight)},
    {"cTSUIThumbnailFactoryObject_AddShapeColorLight", 0x732407, 32, 0x0d523550,
     MemberAddress<&Object::AddShapeColorLight>()},
    {"cTSUIThumbnailFactoryObject_AddSubject", 0x7326f2, 32, 0xc1a239a8,
     reinterpret_cast<void *>(&SubjectAdapters<Object>::AddSubject)},
    {"cTSUIThumbnailFactoryObject_RemoveSubject", 0x732588, 32, 0x896068d3,
     reinterpret_cast<void *>(&ObjectAdapters::RemoveSubject)},
    {"cTSUIThumbnailFactoryCANHObjects_Construct", 0x73ab4e, 31, 0x43c7ac15,
     reinterpret_cast<void *>(&LifetimeAdapters<Decoration>::Construct)},
    {"cTSUIThumbnailFactoryCANHObjects_Destruct", 0x73ab6d, 18, 0x12cfabf0,
     reinterpret_cast<void *>(&LifetimeAdapters<Decoration>::Destruct)},
    {"cTSUIThumbnailFactoryCANHObjects_DeletingDestructor", 0x73ab7f, 31, 0xe6185026,
     reinterpret_cast<void *>(&LifetimeAdapters<Decoration>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryCANHObjects_Create", 0x73ab9e, 32, 0x47b0b4bb,
     reinterpret_cast<void *>(&Decoration::Create)},
    {"cTSUIThumbnailFactoryCANHObjects_AddSubject", 0x73abe1, 32, 0xf122c87a,
     reinterpret_cast<void *>(&SubjectAdapters<Decoration>::AddSubject)},
    {"cTSUIThumbnailFactoryPhotoBooth_Construct", 0x73b1ba, 32, 0x69202031,
     reinterpret_cast<void *>(&LifetimeAdapters<Booth>::Construct)},
    {"cTSUIThumbnailFactoryPhotoBooth_Destruct", 0x73b2bc, 32, 0x84e0c853,
     reinterpret_cast<void *>(&LifetimeAdapters<Booth>::Destruct)},
    {"cTSUIThumbnailFactoryPhotoBooth_DeletingDestructor", 0x73b320, 32, 0xd2796fd2,
     reinterpret_cast<void *>(&LifetimeAdapters<Booth>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryPhotoBooth_Create", 0x73be32, 32, 0xd45ac18f, reinterpret_cast<void *>(&Booth::Create)},
    {"cTSUIThumbnailFactoryPhotoBooth_AddSubject", 0x73c0cc, 32, 0x4ee7bd69,
     reinterpret_cast<void *>(&SubjectAdapters<Booth>::AddSubject)},
    {"cTSUIThumbnailFactoryPhotoBooth_ClearPosers", 0x73b7b2, 32, 0x34e1c340,
     reinterpret_cast<void *>(&BoothAdapters::ClearPosers)},
    {"cTSUIThumbnailFactoryPhotoBooth_AddPoser", 0x73b342, 32, 0x1b0dbafe,
     reinterpret_cast<void *>(&BoothAdapters::AddPoser)},
    {"cTSUIThumbnailFactoryPhotoBooth_PlacePoser", 0x73be78, 32, 0x9a2e0b73,
     reinterpret_cast<void *>(&BoothAdapters::PlacePoser)},
    {"cTSUIThumbnailFactoryPhotoBooth_ChoosePose", 0x73bd70, 32, 0xcbc68a5b,
     reinterpret_cast<void *>(&BoothAdapters::ChoosePose)},
    {"cTSUIThumbnailFactoryPhotoBooth_Shutdown", 0x73c127, 32, 0xaefedeea,
     reinterpret_cast<void *>(&BoothAdapters::Shutdown)},
    {"cTSUIThumbnailFactoryPhotoBooth_RenderWithProperties", 0x73b7d4, 32, 0x5f048f26,
     reinterpret_cast<void *>(&BoothAdapters::RenderWithProperties)},
    {"cTSUIThumbnailFactoryPhotoBooth_cPoser_Construct", 0x73b13a, 32, 0xb8e68325,
     reinterpret_cast<void *>(&PoserAdapters::Construct)},
    {"cTSUIThumbnailFactoryPhotoBooth_cPoser_Destruct", 0x73b243, 32, 0x4ac4f389,
     reinterpret_cast<void *>(&PoserAdapters::Destruct)},
    {"CopyOutfitSkins", 0x3a9bd0, 32, 0x997e916e, reinterpret_cast<void *>(&CopyOutfitSkins)},
    {"cTSUIThumbnailFactoryContext_Construct", 0x73c263, 32, 0x046d7f27,
     reinterpret_cast<void *>(&LifetimeAdapters<Context>::Construct)},
    {"cTSUIThumbnailFactoryContext_Destruct", 0x73c2c4, 32, 0x59a5ff92,
     reinterpret_cast<void *>(&LifetimeAdapters<Context>::Destruct)},
    {"cTSUIThumbnailFactoryContext_DeletingDestructor", 0x73c339, 31, 0xbd2374e0,
     reinterpret_cast<void *>(&LifetimeAdapters<Context>::DeletingDestructor)},
    {"cTSUIThumbnailFactoryContext_Create", 0x73c3c7, 32, 0xf3a95c48, reinterpret_cast<void *>(&Context::Create)},
    {"cTSUIThumbnailFactoryContext_QueryInterface", 0x73c427, 32, 0x685312d1,
     reinterpret_cast<void *>(&ContextAdapters::QueryInterface)},
    {"cTSUIThumbnailFactoryContext_GetMaterialAt", 0x73c40a, 29, 0x91c6e667,
     reinterpret_cast<void *>(&ContextAdapters::GetMaterialAt)},
    {"cTSUIThumbnailFactoryContext_AddMaterial", 0x73c358, 32, 0x97a49c9c,
     reinterpret_cast<void *>(&ContextAdapters::AddMaterial)},
    {"cTSUIThumbnailFactoryContext_SetModelName", 0x73c47d, 8, 0x021933c8,
     reinterpret_cast<void *>(&ContextAdapters::SetModelName)},
    {"cTSUIThumbnailFactoryContext_SetSize", 0x73c48d, 17, 0xbc223cc8,
     reinterpret_cast<void *>(&ContextAdapters::SetSize)},
    {"cTSUIThumbnailFactoryContext_ResetSize", 0x73c46c, 9, 0xe1b9114a,
     reinterpret_cast<void *>(&ContextAdapters::ResetSize)},
};
REGISTER_HOOKS(kHooks);

} // namespace
