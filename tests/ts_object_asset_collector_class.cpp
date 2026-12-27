// Differential tests for cTSObjectAssetCollector as a class (src/ts/cTSObjectAssetCollector.cpp): its creator (0x384950) and
// constructor (0x37f430), the deleting destructor (0x3802c0), QueryInterface (0x389020) from each of its three faces (thunks
// 0x38903b and 0x389043), and the slots Init (0x385770), Shutdown (0x389770), Report (0x387260), WatchDirectory (0x3895f0) and
// DoMessage (0x384500). Collect and Update are in tests/ts_object_asset_collector_pack.cpp.
//
// Every slot is called through the object's own vtable: the game's on the original side, our compiler's on ours. The world is
// that of ts_object_asset_collector_pack_fx.h. Compared: every call in order with its arguments, the results, every member, the
// blocks freed and every count.
//
// Narrowings:
// - 0x385770 (Init): the framework gives every service that is not in its cell yet, and the cell of the material manager is
//   filled (its getter 0xae8900 has tests of its own).
#include "ts_object_asset_collector_pack_fx.h"

#include "vt_pairs.h"

using namespace oac_test;

static const vtpair::Entry kPairs[] = {
    {"cTSObjectAssetCollector", Collector::kVTable, &Collector::OwnVTable},
    {"cTSObjectAssetCollector+8", Collector::kCollectorVTable, &Collector::OwnCollectorVTable},
    {"cTSObjectAssetCollector+0xc", Collector::kMessageVTable, &Collector::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kPairs);

namespace {

// Calls a slot of the face at `face` through the vtable there.
template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    void **const table = *static_cast<void ***>(face);
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(table[slot])(face, a...);
}
void *CollectorFace(Collector *collector) { return static_cast<cITSObjectAssetCollector *>(collector); }
void *MessageFace(Collector *collector) { return static_cast<cIGZMessageTarget2 *>(collector); }

uint32_t TableAt(const Case &c, const void *face)
{
    const uint32_t word = *static_cast<const uint32_t *>(face);
    return c.ours ? vtpair::ToGame(word) : word;
}

} // namespace

DIFF_TEST(ObjectAssets_Create, 0x384950) // and 0x37f430
{
    PackFixture fixture(ctx);
    uint32_t deleted = 0, kept = 0;
    fixture.Run("ObjectAssets_Create", 100, [&](Case &c, std::mt19937 &rng) {
        void *const face = c.CallFree<void *>(0x384950, reinterpret_cast<void *>(&Collector::Create));
        Collector *const made = static_cast<Collector *>(static_cast<cITSObjectAssetCollector *>(face));
        DumpCollector(c.log, *made);
        for (void *const at : {static_cast<void *>(made), face, MessageFace(made)}) c.log.push_back(TableAt(c, at) - P(GameAddress<void>(0)));
        c.log.push_back(static_cast<uint32_t *>(static_cast<void *>(made))[1]); // the count
        c.log.push_back(made->mObjectModule.Get() || made->mObjectDefinitions.Get() || made->mPersist.Get() || made->mMaterialCatalog.Get() ||
                        made->mResources.Get() || made->mMaterials.Get() || made->mSceneSystem.Get() || made->mWatcher.Get());

        // Filled and let go: through its count, or by the deleting destructor with and without the block.
        const uint32_t way = rng() % 3;
        Populate(*made, rng);
        difftest::AllocationCounter counter;
        if (way == 0) {
            c.log.push_back(CallSlot<uint32_t>(made, 1));
            c.log.push_back(CallSlot<uint32_t>(face, 1));
            c.log.push_back(CallSlot<uint32_t>(MessageFace(made), 2));
            c.log.push_back(CallSlot<uint32_t>(face, 2));
        } else {
            void *const answer = CallSlot<void *>(made, 3, way == 1 ? 1u : 0x5e00u);
            c.log.push_back(answer == made);
        }
        counter.Stop();
        c.log.push_back(uint32_t(counter.Blocks()));
        if (way == 2) ::operator delete(static_cast<void *>(made));
        (way == 2 ? kept : deleted) += 1;
    });
    fuzz::RequireOccurred(ctx, "a collector deleted", deleted, 20);
    fuzz::RequireOccurred(ctx, "one destroyed in place", kept, 20);
}

DIFF_TEST(ObjectAssets_DeletingDestructor, 0x3802c0)
{
    PackFixture fixture(ctx);
    fixture.Run("ObjectAssets_DeletingDestructor", 200, [&](Case &c, std::mt19937 &rng) {
        void *const memory = ::operator new(sizeof(Collector));
        if (c.ours) ::new (memory) Collector;
        else ctx.Original<void *(__thiscall *)(void *)>(0x37f430)(memory);
        Populate(*static_cast<Collector *>(memory), rng);
        const uint32_t flags = rng() % 4;
        difftest::AllocationCounter counter;
        c.log.push_back(CallSlot<void *>(memory, 3, flags) == memory);
        counter.Stop();
        c.log.push_back(uint32_t(counter.Blocks()));
        if (!(flags & 1)) ::operator delete(memory);
    });
}

DIFF_TEST(ObjectAssets_QueryInterface, 0x389020) // and 0x38903b, 0x389043
{
    PackFixture fixture(ctx);
    fixture.Run("ObjectAssets_QueryInterface", 60, [&](Case &c, std::mt19937 &rng) {
        constexpr uint32_t kIids[] = {1, cITSObjectAssetCollector::kIid, 0x12345678};
        void *const faces[] = {c.collector, CollectorFace(c.collector), MessageFace(c.collector)};
        for (void *const face : faces) {
            void *out = nullptr;
            c.log.push_back(CallSlot<uint32_t>(face, 0, kIids[rng() % 3], &out) & 0xff);
            c.log.push_back(P(out) - P(c.collector));
            c.log.push_back(static_cast<uint32_t *>(static_cast<void *>(c.collector))[1]);
        }
    });
}

DIFF_TEST(ObjectAssets_Init, 0x385770)
{
    PackFixture fixture(ctx);
    uint32_t replaced = 0;
    fixture.Run("ObjectAssets_Init", 500, [&](Case &c, std::mt19937 &rng) {
        Collector &collector = *c.collector;
        if (rng() % 2) { // as after Shutdown
            collector.mObjectModule = nullptr;
            collector.mObjectDefinitions = nullptr;
            collector.mPersist = nullptr;
            collector.mMaterialCatalog = nullptr;
        } else if (rng() % 2) { // other objects than the ones there are now
            collector.mObjectModule = As<cIEdithObjectModule>(M(mTarget));
            collector.mObjectDefinitions = As<cITSObjectFolder>(M(mTargetFile));
            collector.mPersist = As<cITSPersistSystem>(M(mTargetDb));
            collector.mMaterialCatalog = As<cITSMaterialCatalog>(M(mRecord));
            collector.mResources = As<cIGZPersistResourceManager>(M(mStream));
            collector.mMaterials = As<nGZSceneGraph::cIMaterialManager>(M(mWriter));
            collector.mSceneSystem = As<nTSSG::cITSSGSystem>(M(mFileRef));
            ++replaced;
        }
        svcfx::gEv.clear();
        c.log.push_back(CallSlot<uint32_t>(CollectorFace(&collector), 3) & 0xff);
        const void *const services[] = {collector.mObjectModule.Get(), collector.mObjectDefinitions.Get(), collector.mPersist.Get(),
                                        collector.mMaterialCatalog.Get(), collector.mResources.Get(), collector.mMaterials.Get(),
                                        collector.mSceneSystem.Get(), collector.mWatcher.Get()};
        for (const void *const service : services) c.log.push_back(svcfx::Norm(P(service)));
    });
    fuzz::RequireOccurred(ctx, "other services replaced", replaced, 50);
}

DIFF_TEST(ObjectAssets_Shutdown, 0x389770)
{
    PackFixture fixture(ctx);
    uint32_t watching = 0;
    fixture.Run("ObjectAssets_Shutdown", 300, [&](Case &c, std::mt19937 &rng) {
        Collector &collector = *c.collector;
        if (rng() % 4 == 0) collector.mObjectModule = nullptr;
        if (rng() % 4 == 0) collector.mObjectDefinitions = nullptr;
        if (rng() % 4 == 0) collector.mPersist = nullptr;
        watching += collector.mWatcher.Get() != nullptr;
        c.log.push_back(CallSlot<uint32_t>(CollectorFace(&collector), 4) & 0xff);
        const void *const services[] = {collector.mObjectModule.Get(), collector.mObjectDefinitions.Get(), collector.mPersist.Get(),
                                        collector.mMaterialCatalog.Get(), collector.mResources.Get(), collector.mMaterials.Get(),
                                        collector.mSceneSystem.Get(), collector.mWatcher.Get()};
        for (const void *const service : services) c.log.push_back(svcfx::Norm(P(service)));
    });
    fuzz::RequireOccurred(ctx, "a watched directory", watching, 50);
}

DIFF_TEST(ObjectAssets_Report, 0x387260)
{
    PackFixture fixture(ctx);
    fixture.Run("ObjectAssets_Report", 50, [&](Case &c, std::mt19937 &) { CallSlot<void>(CollectorFace(c.collector), 6); });
}

DIFF_TEST(ObjectAssets_WatchDirectory, 0x3895f0)
{
    PackFixture fixture(ctx);
    uint32_t started = 0, none = 0;
    fixture.Run("ObjectAssets_WatchDirectory", 300, [&](Case &c, std::mt19937 &rng) {
        const char *const directories[] = {"C:\\Watched", "", "C:\\A long name of a directory to watch\\"};
        CallSlot<void>(CollectorFace(c.collector), 7, directories[rng() % 3]);
        c.log.push_back(svcfx::Norm(P(c.collector->mWatcher.Get())));
        (c.collector->mWatcher ? started : none) += 1;
    });
    fuzz::RequireOccurred(ctx, "a watcher started", started, 100);
    fuzz::RequireOccurred(ctx, "no watcher made", none, 20);
}

DIFF_TEST(ObjectAssets_DoMessage, 0x384500)
{
    PackFixture fixture(ctx);
    uint32_t changed = 0, other = 0;
    fixture.Run("ObjectAssets_DoMessage", 100, [&](Case &c, std::mt19937 &rng) {
        Obj &message = K(pDefinitionFile);
        message.Set(4, "", rng() % 2 ? 0x6ae76406 : 0x6ae76405 + 2 * (rng() % 2));
        c.collector->mUpdateRequested = rng() % 4 == 0;
        const uint32_t answer = CallSlot<uint32_t>(MessageFace(c.collector), 3, static_cast<void *>(&message)) & 0xff;
        c.log.push_back(answer);
        (answer ? changed : other) += 1;
    });
    fuzz::RequireOccurred(ctx, "a change", changed, 20);
    fuzz::RequireOccurred(ctx, "another message", other, 20);
}
