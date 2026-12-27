// Differential tests of nGZSceneDBAnim::cChoreoQueue (lanes 261124v and 261125c, row CH-1; src/sg/cChoreoQueue.h).
//
// Each side's queue comes from its own factory: the game's 0x9d3030 (new 0x154, the constructor 0x9d1970) and ours
// Create; each is driven through its own vtables (the game side through the vtordisp thunks of 0xe61ea4 / 0xe61e34 and
// the referent's 0xe61e14). Every piece of the queue's state is reached through its own setters: the IK target map, IK
// objects, head transform, words and vectors by CollectIKTargets (slot 40) over the owner's tree, the morph list by
// SetMorphWeight (slot 32), the tick by PlaceSkeletonAt (slot 37), the skeleton by RefreshNodes. The world those read
// (the nodes' tags, bone data, morph data lists and transforms, the tree walk) is drawn per seed and redrawn by an op.
// The image's operator new reaches the process heap, as ours does, so our containers may grow or free the game
// object's.
//
//   SG_ChoreoQueue_Slots   random calls through the queue's faces: every own cIChoreoQueue slot, Const and non-Const
//                          tables alike (SetMorphWeight with the names m0-m7, weights 0, 1, -1, 0.5, 2, -0.25 and the
//                          IK objects posed or not; PlaceSkeletonAt with and without a skeleton, requests with and
//                          without objects; CollectIKTargets with and without the owner, called again): Stop, Update (both lists, the outlets
//                          applied or not, the done requests cancelled or not, handlers whose Update adds requests),
//                          OnTimerWrap, the attached faces, requests (AddRequest with and without a skeleton and an
//                          object: the Invert / Compose placement), handlers (ordered by kind), clients, queued and raw
//                          outlets (ordered by depth, flagged, with and without an extension owner), the morph list, the
//                          node refresh and transforms, the billboard, the IK targets (First / Next, the lookups, a miss
//                          and a hit), FindHandler over the IK interface, the getters and index slots; cIExtension
//                          (QueryInterface over the iids, IsKindOf, the type name, GetDescription, Clone, owner, next,
//                          the event slots with listeners on our connection manager and the registry's statics in place)
//                          and the referent face (type-info record, Read, Write, GetOwnerInfo). Every 8 calls and at the
//                          end the queue is dumped through its own getters, with every fake's count and state. The last
//                          reference then dropped (the destructor 0x9d1e60 runs Stop(true): every fake told).
//
//
// The world, the fakes and the operations are tests/anim_choreo_queue_fx.h's (shared with cCustomChoreoQueue's test).
//
// RVAs these tests reach (status entries cite them): the factory 0x9d3030, the constructor 0x9d1970, the destructor
// 0x9d1e60, the deleting destructor 0x9d2080 (the last Release), the class id 0x9d30b0, QueryInterface 0x9d40a0, GetTypeInfo 0x9d5610, IsKindOf 0x9d54f0, the type name 0x9d3000, and the face's
// bodies: 0x9d5390 0x9d2a00 0x9d5530 0x9d4d40 0x9d2fd0 0x9d2820 0x9d47c0 0x9d2f10 0x9d23f0 0x9d4220 0x9d4990 0x9d3d30
// 0x9d3d70 0x9d2ef0 0x9d22d0 0x9d46c0 0x9d2eb0 0x9d20b0 0x9d44c0 0x9d2ed0 0x9d2170 0x9d45a0 0x9d4110 0x9d28e0 0x9d48a0
// 0x9d4dc0 0x9d5350 0x9d4bd0 0x9d4460 0x9d3b00 0x9d3a90 0x9d4c50 0x9d5370 0x9d2f30 0x9d4d60 0x9d30c0 0x9d2d40 0x9d3ec0
// 0x9d2e40 0x9d2de0 0x9d2d90 0x9d29f0 0x9d3220 0x9d3fa0 0x9d31d0 0x9d3f80 0x9d4010 0x9d3190 0x9d3f60 0x9d3110 0x9d3f20
// 0x9d3150 0x9d3f40 0x9d3e00 0x9d3e30 0x9d3fe0 0x9d4000 0x9d30d0 0x9d3d00 0x9d3e80 0x9d3e90 0x9d29e0 0x9d3d20 0x9d3f10
// 0x9d3ce0 0x9d4de0 0x9d56c0 0x9d3260, and the folded ones in its table (0x326070 0x9d3e10 0x284f70 0x9d3fc0 0x7d8120, the shared getters).
// The game side reaches its bodies through the image's vtordisp thunks (each its own status entry, ours the compiler's
// thunks in our vtables): the face's and the cIExtension's (+0x144, those with an adjustment in front of the inherited
// cExtension bodies)
// 0x9d20a3 0x9d2159 0x9d22bd 0x9d23dc 0x9d2811 0x9d28c9 0x9d28d7 0x9d29c9 0x9d29e7 0x9d29f7 0x9d2d07 0x9d2d15
// 0x9d2d23 0x9d2d31 0x9d2d6b 0x9d2d73 0x9d2d7b 0x9d2ea5 0x9d2ec0 0x9d2ee0 0x9d2f00 0x9d2f20 0x9d2fa4 0x9d2fb2
// 0x9d2fc0 0x9d2fe0 0x9d2fee 0x9d3014 0x9d30c4 0x9d30d7 0x9d30e5 0x9d3101 0x9d3143 0x9d3183 0x9d31c3 0x9d3214
// 0x9d3a81 0x9d3af6 0x9d3cce 0x9d3ce8 0x9d3cf6 0x9d3d0b 0x9d3d27 0x9d3d63 0x9d3ded 0x9d3e1d 0x9d3e75 0x9d3e87
// 0x9d3ea0 0x9d3eae 0x9d3ef6 0x9d3f14 0x9d3f30 0x9d3f50 0x9d3f70 0x9d3f90 0x9d3fca 0x9d3ff5 0x9d4007 0x9d4088
// 0x9d40ec 0x9d40fa 0x9d4108 0x9d4213 0x9d4452 0x9d44b1 0x9d4592 0x9d46b0 0x9d47b0 0x9d4892 0x9d4981 0x9d4bbe
// 0x9d4c33 0x9d4c41 0x9d4d30 0x9d4d4d 0x9d4da5 0x9d4db3 0x9d5334 0x9d5342 0x9d5361 0x9d537d 0x9d54e6 0x9d551b
// 0x9d3253 0x9d4dcd 0x9d56b4.
#include "anim_choreo_queue_fx.h"

// Random calls through the faces of each side's queue.
DIFF_TEST(SG_ChoreoQueue_Slots, 0x9d3030)
{
    gCtx = &ctx;
    sgfx::RegistryScope registry(kExtensionRegistry);
    shape::StandIn registryStand{0x1485f0, &nGZEvent::cAbstractBehaviorType::RegistryFor, &pdfx::StandRegistry<pdfx::kBaseRegistryMap>};
    shape::StandIn findStand{0xae7490, &nGZSceneGraph::FindNodeByName, &StandFindNodeByName};
    shape::StandIn showStand{0xae2e70, &nGZSceneGraph::ShowPlayingAnimations, &StandShowPlaying};
    shape::StandIn removeStand{0xaf4120, &nGZSceneGraph::RemoveBillboardTextOutput, &StandRemoveBillboard};
    shape::StandIn makeStand{0xaf3860, &nGZSceneGraph::MakeBillboardTextOutput, &StandMakeBillboard};
    shape::StandIn frameworkStand{0x1ae18d, &GZCOM, &StandFramework};
    shape::StandIn crcStand{0xae6870, &nGZSceneGraph::NameCrc, &StandNameCrc};
    shape::StandIn dataListStand{0xaeb5b0, &nGZSceneGraph::FindDataList, &StandFindDataList};
    MissingRecordScope missing;
    sgfx::CheckSides(ctx, "slots", 128, BuildWorld, [&](bool original, std::mt19937 &rng) {
        const Queue e = Make(original);
        Dump(e);
        if (rng() % 4 == 0) { // PlaceSkeletonAt before the owner is set: nothing done
            float world[7];
            SetTransformFloats(world, rng());
            e.q->PlaceSkeletonAt(reinterpret_cast<const RigidTransform3 *>(world));
        }
        e.base->SetOwner(reinterpret_cast<cIObjectGraphNode *>(&w.owner));
        if (rng() % 4) e.q->CollectIKTargets(rng() % 2 != 0);
        if (rng() % 4) e.q->SetManager(reinterpret_cast<cIAnimManager *>(&w.manager));
        for (int k = 0; k < 96; ++k) {
            const unsigned op = rng() % 76;
            drawfx::Note("op", op);
            char step[32];
            std::snprintf(step, sizeof(step), "step %d, op %u", k, op);
            sgfx::MarkStep(ctx, step);
            Operate(e, op, rng);
            if (k % 8 == 7) Dump(e);
        }
        Dump(e);
        Drop(e);
        NoteWorld();
    });
    w.manager2.Drop();
}
