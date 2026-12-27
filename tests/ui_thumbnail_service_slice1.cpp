// Differential tests for cTSUIThumbnailService, slice 1 (lane 261222zm, src/ui/cTSUIThumbnailService.h): one DIFF_TEST per
// function, original against ours.
//
// Both sides run on an object the original constructor (0x7255c4) built, with the game's vtables, filled with the same random
// cache entries, neighbourhood groups and factories; ours is called the way the hook calls it (the slot's adapter, or the
// member itself). Afterwards the object's fields, then the original destructor's (0x725791) releases and every fake's
// reference count are compared with everything the call did to the outside.
//
// The outside is recording fakes (tests/drawfx_core.h) whose slots take what the callers push: buffers, COM director, resource
// manager, persist system, segments, records, resources, the thumbnail factories and their shared context, selectors,
// materials, objects, persons, neighbours, the message server. Their answers come from a script seeded with the case; a byte
// answer has junk in the high bytes, so a test of the whole register fails. The service's own vtable at +8 is replaced by a
// recording face, so a slot that forwards to another slot (61 and 62 of slice 2 among them) is compared by the arguments
// it passes. The private helpers under a slot run for real on both sides.
//
// Stood in for on both sides (each verified by its own tests): GZCOM 0x1ae18d, the image scaler 0x7444d5 and resampler
// 0x74437e, the message-id walks 0x1c0458 / 0x1c081e, and cRZString::Sprintf 0x1ad6f7 (the image's formatting needs a CRT the
// harness does not start).
//
// Narrowings. The fakes always hand out the pointers these originals dereference without a check:
// - 0x72a65b, 0x72ac87: the persist system's resource manager and a factory's resource factory; 0x72a65b also the image
//   resource's buffer face.
// - 0x727fd8: a recolour's base. 0x729934: the persist system, the master's file reference and its resource.
// - 0x72a4c5: the selector's file reference. 0x7274bc, 0x72788c: the master's definition.
// - 0x7274bc, 0x72788c, 0x727699, 0x7279fb: the main object of a multi-tile object that has a host.
// - 0x72a313, 0x72a354, 0x72b834, 0x729eb3, 0x729efa: a person's sim object. 0x72a388: TSGlobals.
// - 0x726a3f, 0x72af26, 0x729f2e, 0x72a1db, 0x72a160, 0x72979e, 0x72b789, 0x729a3e, 0x729dd1: the game state controller's
//   neighbourhood info.
// 0x725a68 gets no buffer over 4096 pixels a side (past 2^22 the original's rounding trick is no longer an exact floor).
#include "ui_thumbnail_service_fx.h"

// ---- ui_image ----

DIFF_TEST(ThumbnailService_CopyBuffer, 0x7422fc)
{
    using Fn = U(__cdecl *)(void *, U, void **);
    Compare<Fn>(ctx, "CopyBuffer", 0x7422fc, Adapter(&ui_image::CopyBuffer), 0,
                [](Fn fn) { NoteResult(fn(Source(), Iid(), &gW.out)); });
}

DIFF_TEST(ThumbnailService_FitBuffer, 0x74206a)
{
    using Fn = U(__cdecl *)(void *, U, U, U, void **);
    Compare<Fn>(ctx, "FitBuffer", 0x74206a, Adapter(&ui_image::FitBuffer), 0, [](Fn fn) {
        void *const source = Source();
        const U width = Side(), height = Side();
        NoteResult(fn(source, width, height, Iid(), &gW.out));
    }, 1500);
}

// ---- the cache ----

DIFF_TEST(ThumbnailService_CacheKeyEquals, 0x725830)
{
    using Fn = bool(__thiscall *)(const void *, const void *);
    const Fn original = ctx.Original<Fn>(0x725830), ours = reinterpret_cast<Fn>(Code(&cTSUIThumbnailCacheKey::operator==));
    std::mt19937 rng(1);
    for (unsigned i = 0; i < 4000; ++i) {
        uint32_t a[7], b[7];
        for (uint32_t &w : a) w = rng();
        a[6] = (rng() & 0xffffff00) | (rng() & 1);
        std::memcpy(b, a, sizeof(a));
        b[6] ^= 0x5a5a5a00; // the padding does not count
        const unsigned word = rng() % 9;
        if (word < 7) b[word] ^= 1u << (word == 6 ? 0 : rng() % 32);
        ++ctx.cases;
        const bool x = original(a, b), y = ours(a, b);
        if (x != y || x != (word >= 7)) ctx.Fail("word %u: original %u ours %u", word, x, y);
    }
}

DIFF_TEST(ThumbnailService_FindCached, 0x726443)
{
    using Fn = Method<const void *, U, void **>;
    Compare<Fn>(ctx, "FindCached", 0x726443, Code(&Service::FindCached), 0, [](Fn fn) {
        cTSUIThumbnailCacheKey key = RandomCacheKey();
        const auto &cache = gW.service()->mCache;
        if (!cache.empty() && gW.Chance(75)) key = std::next(cache.begin(), int(gW.Below(uint32_t(cache.size()))))->mKey;
        NoteResult(fn(gW.memory, &key, Iid(), &gW.out));
    });
}

DIFF_TEST(ThumbnailService_AddCached, 0x72596f)
{
    using Fn = Method<const void *, void *>;
    Compare<Fn>(ctx, "AddCached", 0x72596f, Code(&Service::AddCached), 0, [](Fn fn) {
        Service &s = *gW.service();
        const cTSUIThumbnailCacheKey key = RandomCacheKey();
        if (gW.Chance(10)) s.mCache.push_back({RandomCacheKey(), cRZAutoRefCount<cIGZBuffer>()}); // an entry with no picture
        Fake &image = NextBuffer();
        const bool atLimit = gW.Chance(15);
        if (atLimit) s.mMaxCachedBytes = s.mCachedBytes + image.ret[13] - gW.Below(2);
        NoteResult(fn(gW.memory, &key, gW.Or(image, 5)));
    });
}

DIFF_TEST(ThumbnailService_ClearCache, 0x725a29)
{
    using Fn = Method<U>;
    Compare<Fn>(ctx, "ClearCache", 0x725a29, Adapter(&A::ClearCache), 0,
                [](Fn fn) { NoteResult(fn(Face(), gW.Chance(25) ? 0u : gW.Of(kTypes))); });
}

// ---- construction, services ----

DIFF_TEST(ThumbnailService_QueryInterface, 0x72bb24)
{
    using Fn = Method<U, void **>;
    Compare<Fn>(ctx, "QueryInterface", 0x72bb24, Adapter(&A::QueryInterface), 0, [](Fn fn) {
        static const uint32_t iids[] = {1, 0x8db5bf48, 0xec278fb1, 0x0bd09a11, 0x20732180, 0x652294c7};
        const uint32_t iid = gW.Of(iids);
        NoteResult(fn(gW.memory, iid, gW.Chance(8) ? nullptr : &gW.out));
    }, 200);
}

DIFF_TEST(ThumbnailService_Init, 0x72ad5e)
{
    using Fn = Method<>;
    Compare<Fn>(ctx, "Init", 0x72ad5e, Adapter(&A::Init), kNullServices, [](Fn fn) { NoteResult(fn(gW.memory)); }, 200);
}

DIFF_TEST(ThumbnailService_Shutdown, 0x72c718)
{
    using Fn = Method<>;
    Compare<Fn>(ctx, "Shutdown", 0x72c718, Adapter(&A::Shutdown), kNullServices, [](Fn fn) { NoteResult(fn(gW.memory)); }, 200);
}

DIFF_TEST(ThumbnailService_RegisterFactory, 0x72c008)
{
    using Fn = Method<U, U>;
    Compare<Fn>(ctx, "RegisterFactory", 0x72c008, Code(&Service::RegisterFactory), kNullServices, [](Fn fn) {
        const U classId = gW.args();
        NoteResult(fn(gW.memory, classId, gW.Chance(70) ? gW.Of(kTypes) : 0x77u));
    });
}

DIFF_TEST(ThumbnailService_UnregisterFactory, 0x72c895)
{
    using Fn = Method<U, U>;
    Compare<Fn>(ctx, "UnregisterFactory", 0x72c895, Code(&Service::UnregisterFactory), kNullServices, [](Fn fn) {
        const U classId = gW.args();
        NoteResult(fn(gW.memory, classId, gW.Chance(70) ? gW.Of(kTypes) : 0x77u));
    });
}

// The scalar deleting destructor: the members' releases, and the block freed with its size only when bit 0 says so.
DIFF_TEST(ThumbnailService_DeletingDestructor, 0x725935)
{
    using Fn = Method<U>;
    Stands stands;
    const auto side = [&](Fn fn, uint32_t seed) {
        drawfx::Cells cells;
        return drawfx::Side([&] { Build(ctx, cells, seed, 0); }, [&] {
            auto *const block = static_cast<uint8_t *>(::operator new(sizeof(Service)));
            drawfx::AddRange(block, sizeof(Service), 0x73000000);
            ctx.Original<void *(__thiscall *)(void *)>(0x7255c4)(block);
            auto *const service = reinterpret_cast<Service *>(block);
            service->mContext = reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context);
            auto *const image = reinterpret_cast<cIGZBuffer *>(&NextBuffer());
            service->mCache.push_back({RandomCacheKey(), cRZAutoRefCount<cIGZBuffer>(image)});
            service->mFactories[1] = reinterpret_cast<cITSUIThumbnailFactory *>(&gW.factory[0]);
            service->mUnidentified48 = reinterpret_cast<cIGZUnknown *>(&gW.scene);
            service->mSimGroups.emplace("N001", 1u);
            service->mFamilyGroups.emplace("N002", 2u);
            service->mNeighborhoodImages.emplace(
                7u, cRZAutoRefCount<cIGZBuffer>(reinterpret_cast<cIGZBuffer *>(&NextBuffer())));
            const U flags = gW.Below(4);
            {
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const U result = fn(block, flags);
                deletes.End();
                Note("result", U(result == shape::P(block)));
                Note("deletes", U(deletes.Count()));
                Note("freed", U(deletes.Deleted(block)));
                if (flags & 1) Note("size", U(deletes.Is(deletes.Count() - 1, block, sizeof(Service))));
            }
            if (!(flags & 1)) ::operator delete(block);
            ctx.Original<void(__thiscall *)(void *)>(0x725791)(gW.memory);
            for (const Fake *f : drawfx::gFakes) Note("refs", {f->id, uint32_t(f->refs)});
            gPrefix.reset();
        });
    };
    for (uint32_t seed = 0; seed < 60; ++seed) {
        const auto original = side(ctx.Original<Fn>(0x725935), seed);
        const auto ours = side(reinterpret_cast<Fn>(Adapter(&A::DeletingDestructor)), seed);
        if (!drawfx::Same(ctx, original.first, ours.first, "DeletingDestructor", seed, ours.second)) return;
    }
}

DIFF_TEST(ThumbnailService_WithDefaults, 0x726372)
{
    using Fn = Method<void *, const void *>;
    Compare<Fn>(ctx, "WithDefaults", 0x726372, Code(&Service::WithDefaults), 0, [](Fn fn) {
        cGZPersistResourceKey key = RandomKey(), result{};
        if (gW.Chance(50)) key.type = 0;
        if (gW.Chance(50)) key.group = 0;
        Note("result", U(fn(gW.memory, &result, &key) == shape::P(&result)));
        Note("key", {result.type, result.group, result.instance, result.resource});
    }, 100);
}

// ---- pictures by key ----

DIFF_TEST(ThumbnailService_LoadThumbnail, 0x72a65b)
{
    using Fn = Method<const void *, U, void **, U, void *, U>;
    Compare<Fn>(ctx, "LoadThumbnail", 0x72a65b, Code(&Service::LoadThumbnail), kNullServices, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        const U iid = Iid(), flags = gW.Below(3);
        void *const properties = gW.Or(gW.properties, 50);
        NoteResult(fn(gW.memory, &key, iid, &gW.out, flags, properties, gW.Flag()));
        Note("key", {key.type, key.group, key.instance, key.resource});
    }, 4000);
}

DIFF_TEST(ThumbnailService_GetThumbnail, 0x72abfc)
{
    using Fn = Method<U, U, U, U, U, void **, U, void *>;
    Compare<Fn>(ctx, "GetThumbnail", 0x72abfc, Code(&Service::GetThumbnail), 0, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        const U flags = gW.Below(3);
        NoteResult(fn(gW.memory, key.type, key.group, key.instance, key.resource, Iid(), &gW.out, flags,
                      gW.Or(gW.properties, 50)));
    });
}

DIFF_TEST(ThumbnailService_GetScaledThumbnail, 0x72aaac)
{
    using Fn = Method<U, U, U, U, U, U, U, void **, U>;
    Compare<Fn>(ctx, "GetScaledThumbnail", 0x72aaac, Code(&Service::GetScaledThumbnail), 0, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        const U width = RandomSide(), height = RandomSide(), iid = Iid();
        NoteResult(fn(gW.memory, key.type, key.group, key.instance, key.resource, width, height, iid, &gW.out, gW.Flag()));
    }, 1500);
}

DIFF_TEST(ThumbnailService_LoadProductThumbnail, 0x729745)
{
    using Fn = Method<void *, U, U, void **>;
    Compare<Fn>(ctx, "LoadProductThumbnail", 0x729745, Code(&Service::LoadProductThumbnail), 0, [](Fn fn) {
        const U variant = gW.Below(4);
        NoteResult(fn(gW.memory, gW.Or(gW.product, 8), variant, Iid(), &gW.out));
    });
}

DIFF_TEST(ThumbnailService_LoadScaledProductThumbnail, 0x7296da)
{
    using Fn = Method<void *, U, U, U, U, void **>;
    Compare<Fn>(ctx, "LoadScaledProductThumbnail", 0x7296da, Code(&Service::LoadScaledProductThumbnail), 0, [](Fn fn) {
        const U variant = gW.Below(4), width = Side(), height = Side();
        NoteResult(fn(gW.memory, gW.Or(gW.product, 8), variant, width, height, Iid(), &gW.out));
    });
}

DIFF_TEST(ThumbnailService_HasThumbnail, 0x72ac87)
{
    using Fn = Method<const void *>;
    Compare<Fn>(ctx, "HasThumbnail", 0x72ac87, Code(&Service::HasThumbnail), kNullServices, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        NoteResult(fn(gW.memory, &key));
    });
}

DIFF_TEST(ThumbnailService_ForgetThumbnail, 0x72b860)
{
    using Fn = Method<const void *>;
    Compare<Fn>(ctx, "ForgetThumbnail", 0x72b860, Code(&Service::ForgetThumbnail), kNullServices, [](Fn fn) {
        cGZPersistResourceKey key = RandomKey();
        auto &cache = gW.service()->mCache;
        if (!cache.empty() && gW.Chance(70)) key = cache.front().mKey.mKey;
        if (gW.Chance(30)) // several sizes of one picture in the cache, under both of its keys
            for (cTSUIThumbnailCacheEntry &e : cache)
                e.mKey.mKey = {key.type, key.group, key.instance, gW.Below(2) * key.resource};
        NoteResult(fn(gW.memory, &key));
    }, 1500);
}

DIFF_TEST(ThumbnailService_RemoveThumbnail, 0x72ba84)
{
    using Fn = Method<U, U, U, U>;
    Compare<Fn>(ctx, "RemoveThumbnail", 0x72ba84, Code(&Service::RemoveThumbnail), 0, [](Fn fn) {
        const cGZPersistResourceKey key = RandomKey();
        NoteResult(fn(gW.memory, key.type, key.group, key.instance, key.resource));
    });
}

DIFF_TEST(ThumbnailService_ShrinkIntoCenter, 0x725a68)
{
    using Fn = Method<void *, float, U, void **>;
    Compare<Fn>(ctx, "ShrinkIntoCenter", 0x725a68, Code(&Service::ShrinkIntoCenter), 0, [](Fn fn) {
        static const float scales[] = {0.7f, 0.7f, 0.5f, 0.25f, 0.1f, 1.0f};
        void *const source = Source();
        NoteResult(fn(gW.memory, source, scales[gW.Below(6)], Iid(), &gW.out));
    }, 3000);
}

// ---- families ----

DIFF_TEST(ThumbnailService_GetFittedFamilyThumbnail, 0x7269d9)
{
    using Fn = Method<U, U, U, U, void **>;
    Compare<Fn>(ctx, "GetFittedFamilyThumbnail", 0x7269d9, Adapter(&A::GetFittedFamilyThumbnail), 0, [](Fn fn) {
        const U width = Side(), height = Side();
        NoteResult(fn(Face(), Guid(), width, height, Iid(), &gW.out));
    });
}

DIFF_TEST(ThumbnailService_GetFamilyThumbnail, 0x726a3f)
{
    using Fn = Method<U, U, void **>;
    Compare<Fn>(ctx, "GetFamilyThumbnail", 0x726a3f, Adapter(&A::GetFamilyThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Guid(), Iid(), &gW.out)); });
}

DIFF_TEST(ThumbnailService_RemoveFamilyThumbnail, 0x72af26)
{
    using Fn = Method<U>;
    Compare<Fn>(ctx, "RemoveFamilyThumbnail", 0x72af26, Adapter(&A::RemoveFamilyThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Guid())); });
}

// ---- sims ----

DIFF_TEST(ThumbnailService_IsPortal, 0x72c984)
{
    using Fn = Method<void *>;
    Compare<Fn>(ctx, "IsPortal", 0x72c984, Code(&Service::IsPortal), 0,
                [](Fn fn) { NoteResult(fn(gW.memory, Selector())); }, 100);
}

DIFF_TEST(ThumbnailService_GetScaledPersonThumbnail, 0x72a313)
{
    using Fn = Method<void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledPersonThumbnail", 0x72a313, Adapter(&A::GetScaledPersonThumbnail), 0, [](Fn fn) {
        void *const person = Person();
        const U width = Side(), height = Side(), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), person, width, height, Iid(), &gW.out, useCache, shrink));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetScaledSelectorThumbnail, 0x72a258)
{
    using Fn = Method<void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledSelectorThumbnail", 0x72a258, Adapter(&A::GetScaledSelectorThumbnail), 0, [](Fn fn) {
        void *const selector = Selector();
        const U width = Side(), height = Side(), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), selector, width, height, Iid(), &gW.out, useCache, shrink));
    }, 300);
}

DIFF_TEST(ThumbnailService_GetScaledSimThumbnail, 0x729f2e)
{
    using Fn = Method<U, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledSimThumbnail", 0x729f2e, Adapter(&A::GetScaledSimThumbnail), 0, [](Fn fn) {
        const U width = RandomSide(), height = RandomSide(), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), Guid(), width, height, Iid(), &gW.out, useCache, shrink));
    }, 2500);
}

DIFF_TEST(ThumbnailService_GetSimThumbnailWithProperties, 0x72a1db)
{
    using Fn = Method<U, U, void **, void *>;
    Compare<Fn>(ctx, "GetSimThumbnailWithProperties", 0x72a1db, Adapter(&A::GetSimThumbnailWithProperties), 0, [](Fn fn) {
        void *const properties = gW.Or(gW.properties, 30);
        NoteResult(fn(Face(), Guid(), Iid(), &gW.out, properties));
    });
}

DIFF_TEST(ThumbnailService_GetPersonThumbnail, 0x72a354)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetPersonThumbnail", 0x72a354, Adapter(&A::GetPersonThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Person(), Iid(), &gW.out)); }, 200);
}

DIFF_TEST(ThumbnailService_GetSelectorThumbnail, 0x72a2c4)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetSelectorThumbnail", 0x72a2c4, Adapter(&A::GetSelectorThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Selector(), Iid(), &gW.out)); }, 300);
}

DIFF_TEST(ThumbnailService_GetSimThumbnail, 0x72a160)
{
    using Fn = Method<U, U, void **>;
    Compare<Fn>(ctx, "GetSimThumbnail", 0x72a160, Adapter(&A::GetSimThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Guid(), Iid(), &gW.out)); });
}

DIFF_TEST(ThumbnailService_GetScaledNeighborThumbnail, 0x72a388)
{
    using Fn = Method<U, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledNeighborThumbnail", 0x72a388, Adapter(&A::GetScaledNeighborThumbnail), 0, [](Fn fn) {
        const U id = gW.args(), width = Side(), height = Side(), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), id, width, height, Iid(), &gW.out, useCache, shrink));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetRealtimeSimThumbnail, 0x72979e)
{
    using Fn = Method<U, U, U, U, void **, U, void *>;
    Compare<Fn>(ctx, "GetRealtimeSimThumbnail", 0x72979e, Adapter(&A::GetRealtimeSimThumbnail), 0, [](Fn fn) {
        const U width = Side(), height = Side(), shrink = gW.Flag();
        void *const properties = gW.Or(gW.properties, 30);
        NoteResult(fn(Face(), Guid(), width, height, Iid(), &gW.out, shrink, properties));
    }, 1500);
}

DIFF_TEST(ThumbnailService_RemovePersonThumbnail, 0x72b834)
{
    using Fn = Method<void *>;
    Compare<Fn>(ctx, "RemovePersonThumbnail", 0x72b834, Adapter(&A::RemovePersonThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Person())); }, 200);
}

DIFF_TEST(ThumbnailService_RemoveSelectorThumbnail, 0x72b812)
{
    using Fn = Method<void *>;
    Compare<Fn>(ctx, "RemoveSelectorThumbnail", 0x72b812, Adapter(&A::RemoveSelectorThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Selector())); }, 200);
}

DIFF_TEST(ThumbnailService_RemoveSimThumbnail, 0x72b789)
{
    using Fn = Method<U>;
    Compare<Fn>(ctx, "RemoveSimThumbnail", 0x72b789, Adapter(&A::RemoveSimThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Guid())); });
}

// ---- sims' shadows ----

DIFF_TEST(ThumbnailService_GetScaledPersonShadow, 0x729eb3)
{
    using Fn = Method<void *, U, U, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledPersonShadow", 0x729eb3, Adapter(&A::GetScaledPersonShadow), 0, [](Fn fn) {
        void *const person = Person();
        const U width = Side(), height = Side(), x = gW.Below(9), y = gW.Below(9), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), person, width, height, x, y, Iid(), &gW.out, useCache, shrink));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetScaledSelectorShadow, 0x729e4c)
{
    using Fn = Method<void *, U, U, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledSelectorShadow", 0x729e4c, Adapter(&A::GetScaledSelectorShadow), 0, [](Fn fn) {
        void *const selector = Selector();
        const U width = Side(), height = Side(), x = gW.Below(9), y = gW.Below(9), useCache = gW.Flag(), shrink = gW.Flag();
        NoteResult(fn(Face(), selector, width, height, x, y, Iid(), &gW.out, useCache, shrink));
    }, 200);
}

DIFF_TEST(ThumbnailService_GetScaledSimShadow, 0x729a3e)
{
    using Fn = Method<U, U, U, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledSimShadow", 0x729a3e, Adapter(&A::GetScaledSimShadow), 0, [](Fn fn) {
        const U width = RandomSide(), height = RandomSide(), useCache = gW.Flag(), shrink = gW.Flag();
        const auto offset = [](U side) {
            static const U edges[] = {0, 0, 5};
            return gW.Chance(70) ? gW.Of(edges) : side - 1 + gW.Below(3);
        };
        const U x = offset(width), y = offset(height);
        NoteResult(fn(Face(), Guid(), width, height, x, y, Iid(), &gW.out, useCache, shrink));
    }, 4000);
}

DIFF_TEST(ThumbnailService_GetPersonShadow, 0x729efa)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetPersonShadow", 0x729efa, Adapter(&A::GetPersonShadow), 0,
                [](Fn fn) { NoteResult(fn(Face(), Person(), Iid(), &gW.out)); }, 200);
}

DIFF_TEST(ThumbnailService_GetSelectorShadow, 0x729e89)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "GetSelectorShadow", 0x729e89, Adapter(&A::GetSelectorShadow), 0,
                [](Fn fn) { NoteResult(fn(Face(), Selector(), Iid(), &gW.out)); }, 200);
}

DIFF_TEST(ThumbnailService_GetSimShadow, 0x729dd1)
{
    using Fn = Method<U, U, void **>;
    Compare<Fn>(ctx, "GetSimShadow", 0x729dd1, Adapter(&A::GetSimShadow), 0,
                [](Fn fn) { NoteResult(fn(Face(), Guid(), Iid(), &gW.out)); });
}

// ---- objects by selector ----

DIFF_TEST(ThumbnailService_GetObjectSourceGroup, 0x729934)
{
    using Fn = U(__cdecl *)(void *);
    Compare<Fn>(ctx, "GetObjectSourceGroup", 0x729934, Adapter(&Service::GetObjectSourceGroup), 0, [](Fn fn) {
        gW.master.Returns(67, &gW.fileRef);
        Note("group", fn(&gW.master));
    });
}

DIFF_TEST(ThumbnailService_GetObjectThumbnailId, 0x727fd8)
{
    using Fn = Method<void *, void *, void *, U, void *, void *>;
    Compare<Fn>(ctx, "GetObjectThumbnailId", 0x727fd8, Code(&Service::GetObjectThumbnailId), 0, [](Fn fn) {
        void *const selector = Selector(), *const first = Material(0), *const second = Material(1);
        cRZString name;
        if (gW.Chance(25)) name.FromChar(kModelNames[gW.Below(6)]);
        U id[2] = {0x5e5e5e5e, 0x5e5e5e5e};
        NoteResult(fn(gW.memory, selector, first, second, State(), id, &name));
        Note("id", {id[0], id[1]});
        reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context)->SetModelName(&name);
    }, 3000);
}

DIFF_TEST(ThumbnailService_GetPlainObjectThumbnailId, 0x727fbc)
{
    using Fn = Method<void *, U, void *, void *>;
    Compare<Fn>(ctx, "GetPlainObjectThumbnailId", 0x727fbc, Code(&Service::GetPlainObjectThumbnailId), 0, [](Fn fn) {
        void *const selector = Selector();
        cRZString name;
        U id[2] = {0x5e5e5e5e, 0x5e5e5e5e};
        NoteResult(fn(gW.memory, selector, State(), id, &name));
        Note("id", {id[0], id[1]});
        reinterpret_cast<cITSUIThumbnailFactoryContext *>(&gW.context)->SetModelName(&name);
    });
}

DIFF_TEST(ThumbnailService_GetScaledMaterialThumbnail, 0x727d15)
{
    using Fn = Method<void *, void *, void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledMaterialThumbnail", 0x727d15, Adapter(&A::GetScaledMaterialThumbnail), 0, [](Fn fn) {
        void *const selector = Selector(), *const first = Material(0), *const second = Material(1);
        const U width = Side(), height = Side(), useCache = gW.Flag(), state = State();
        NoteResult(fn(Face(), selector, first, second, width, height, Iid(), &gW.out, useCache, state));
    }, 1500);
}

DIFF_TEST(ThumbnailService_GetMaterialThumbnail, 0x727e6f)
{
    using Fn = Method<void *, void *, void *, U, void **>;
    Compare<Fn>(ctx, "GetMaterialThumbnail", 0x727e6f, Adapter(&A::GetMaterialThumbnail), 0, [](Fn fn) {
        void *const selector = Selector(), *const first = Material(0), *const second = Material(1);
        NoteResult(fn(Face(), selector, first, second, Iid(), &gW.out));
    }, 1500);
}

DIFF_TEST(ThumbnailService_GetScaledCatalogThumbnail, 0x7277e5)
{
    using Fn = Method<void *, void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledCatalogThumbnail", 0x7277e5, Adapter(&A::GetScaledCatalogThumbnail), 0, [](Fn fn) {
        void *const selector = Selector();
        const U width = Side(), height = Side(), useCache = gW.Flag(), state = State();
        NoteResult(fn(Face(), gW.flag, selector, width, height, Iid(), &gW.out, useCache, state));
    }, 200);
}

DIFF_TEST(ThumbnailService_RenderScaledSelectorThumbnail, 0x727b26)
{
    using Fn = Method<void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "RenderScaledSelectorThumbnail", 0x727b26, Adapter(&A::RenderScaledSelectorThumbnail), 0, [](Fn fn) {
        void *const selector = Selector();
        const U width = Side(), height = Side(), useCache = gW.Flag(), state = State();
        NoteResult(fn(Face(), selector, width, height, Iid(), &gW.out, useCache, state));
    }, 1000);
}

DIFF_TEST(ThumbnailService_GetCatalogThumbnail, 0x727840)
{
    using Fn = Method<void *, void *, U, void **, U>;
    Compare<Fn>(ctx, "GetCatalogThumbnail", 0x727840, Adapter(&A::GetCatalogThumbnail), 0, [](Fn fn) {
        void *const selector = Selector();
        const U state = State();
        NoteResult(fn(Face(), gW.flag, selector, Iid(), &gW.out, state));
    }, 200);
}

DIFF_TEST(ThumbnailService_RenderSelectorThumbnail, 0x727c20)
{
    using Fn = Method<void *, U, void **, U>;
    Compare<Fn>(ctx, "RenderSelectorThumbnail", 0x727c20, Adapter(&A::RenderSelectorThumbnail), 0, [](Fn fn) {
        void *const selector = Selector();
        const U state = State();
        NoteResult(fn(Face(), selector, Iid(), &gW.out, state));
    }, 1000);
}

// ---- placed objects ----

DIFF_TEST(ThumbnailService_GetScaledObjectThumbnail, 0x7274bc)
{
    using Fn = Method<void *, void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "GetScaledObjectThumbnail", 0x7274bc, Adapter(&A::GetScaledObjectThumbnail), 0, [](Fn fn) {
        gW.master.Returns(4, &gW.definition);
        void *const object = Object();
        const U width = Side(), height = Side(), useCache = gW.Flag(), state = State();
        NoteResult(fn(Face(), gW.flag, object, width, height, Iid(), &gW.out, useCache, state));
    }, 1500);
}

DIFF_TEST(ThumbnailService_RenderScaledObjectThumbnail, 0x72788c)
{
    using Fn = Method<void *, U, U, U, void **, U, U>;
    Compare<Fn>(ctx, "RenderScaledObjectThumbnail", 0x72788c, Adapter(&A::RenderScaledObjectThumbnail), 0, [](Fn fn) {
        gW.master.Returns(4, &gW.definition);
        void *const object = Object();
        const U width = Side(), height = Side(), useCache = gW.Flag(), state = State();
        NoteResult(fn(Face(), object, width, height, Iid(), &gW.out, useCache, state));
    }, 1000);
}

DIFF_TEST(ThumbnailService_GetObjectThumbnail, 0x727699)
{
    using Fn = Method<void *, void *, U, void **>;
    Compare<Fn>(ctx, "GetObjectThumbnail", 0x727699, Adapter(&A::GetObjectThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), gW.flag, Object(), Iid(), &gW.out)); });
}

DIFF_TEST(ThumbnailService_RenderObjectThumbnail, 0x7279fb)
{
    using Fn = Method<void *, U, void **>;
    Compare<Fn>(ctx, "RenderObjectThumbnail", 0x7279fb, Adapter(&A::RenderObjectThumbnail), 0,
                [](Fn fn) { NoteResult(fn(Face(), Object(), Iid(), &gW.out)); });
}

// ---- rendered at twice the size ----

DIFF_TEST(ThumbnailService_GetScaledSceneThumbnail, 0x72a3d8)
{
    using Fn = Method<void *, U, U, U, void **>;
    Compare<Fn>(ctx, "GetScaledSceneThumbnail", 0x72a3d8, Adapter(&A::GetScaledSceneThumbnail), 0, [](Fn fn) {
        const U width = Side(), height = Side();
        NoteResult(fn(Face(), gW.Or(gW.scene, 20), width, height, Iid(), &gW.out));
    });
}

DIFF_TEST(ThumbnailService_RenderScaledPreview, 0x72a4c5)
{
    using Fn = Method<void *, void *, void *, U, U, U, void **>;
    Compare<Fn>(ctx, "RenderScaledPreview", 0x72a4c5, Adapter(&A::RenderScaledPreview), 0, [](Fn fn) {
        gW.selector.Returns(67, &gW.fileRef);
        void *const selector = Selector(), *const first = Material(0), *const second = Material(1);
        const U width = Side(), height = Side();
        NoteResult(fn(Face(), selector, first, second, width, height, Iid(), &gW.out));
    }, 1000);
}

DIFF_TEST(ThumbnailService_RemoveObjectThumbnail, 0x72af98)
{
    using Fn = Method<void *, void *, void *>;
    Compare<Fn>(ctx, "RemoveObjectThumbnail", 0x72af98, Adapter(&A::RemoveObjectThumbnail), 0, [](Fn fn) {
        void *const selector = Selector(), *const first = Material(0), *const second = Material(1);
        NoteResult(fn(Face(), selector, first, second));
    }, 1000);
}
