// Differential tests for nGZSceneDBAnim::cActiveAnimAttribute (lane 261121e, row AN-6b): the constructor 0x9febe0, destructor
// 0x9fef20, deleting destructor 0x9ff090, factory 0x9ff0b0, QueryInterface 0x9ff540, and the face's slot 0 0x9f6f40 (shared
// with the Camera). The bodies are in tests/anim_active_attr_life.h.
#include "anim_active_attr_chan.h"
#include "anim_active_attr_outlet.h"
#include "anim_active_attr_update.h"
#include "anim_active_attr_slots.h"

namespace {

using namespace axf;

DIFF_TEST(ActiveAnimAttribute_Construct, 0x9febe0) { TestConstruct<false>(ctx); }
DIFF_TEST(ActiveAnimAttribute_Destruct, 0x9fef20) { TestDestruct<false>(ctx, false); }
DIFF_TEST(ActiveAnimAttribute_DeletingDestructor, 0x9ff090) { TestDestruct<false>(ctx, true); }
DIFF_TEST(ActiveAnimAttribute_Factory, 0x9ff0b0) { TestFactory<false>(ctx); }
DIFF_TEST(ActiveAnimAttribute_QueryInterface, 0x9ff540) { TestQuery<false>(ctx); }
DIFF_TEST(ActiveAnimAttribute_FindOutlet, 0x9ff870) { TestFindOutlet<false>(ctx); }
DIFF_TEST(ActiveAnimAttribute_Update, 0x9ff130) { TestUpdate<false>(ctx); }
DIFF_TEST(ActiveAnimAttribute_MakeChannel, 0x9ff590) { TestMakeChannel<false>(ctx); }
DIFF_TEST(ActiveAnimDataFace_ReleaseNode, 0x9f6f40) { TestReleaseNode(ctx); }
DIFF_TEST(ActiveAnimAttribute_Slots, 0x9ff090) { TestSlots<false>(ctx); }

} // namespace
