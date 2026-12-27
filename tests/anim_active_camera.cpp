// Differential tests for nGZSceneDBAnim::cActiveAnimCamera (lane 261121e, row AN-6b): the constructor 0x9f6a30, destructor
// 0x9f6d70, deleting destructor 0x9f6ee0, factory 0x9f6f70 and QueryInterface 0x9f74a0. The bodies are the Attribute's
// (tests/anim_active_attr_life.h) with the Camera's addresses.
#include "anim_active_attr_chan.h"
#include "anim_active_attr_outlet.h"
#include "anim_active_attr_update.h"
#include "anim_active_attr_slots.h"

namespace {

using namespace axf;

DIFF_TEST(ActiveAnimCamera_Construct, 0x9f6a30) { TestConstruct<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_Destruct, 0x9f6d70) { TestDestruct<true>(ctx, false); }
DIFF_TEST(ActiveAnimCamera_DeletingDestructor, 0x9f6ee0) { TestDestruct<true>(ctx, true); }
DIFF_TEST(ActiveAnimCamera_Factory, 0x9f6f70) { TestFactory<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_QueryInterface, 0x9f74a0) { TestQuery<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_FindOutlet, 0x9f77d0) { TestFindOutlet<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_Update, 0x9f7000) { TestUpdate<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_MakeChannel, 0x9f7520) { TestMakeChannel<true>(ctx); }
DIFF_TEST(ActiveAnimCamera_Slots, 0x9f6ee0) { TestSlots<true>(ctx); }

} // namespace
