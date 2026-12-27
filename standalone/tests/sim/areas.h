#pragma once
// golden_sim's areas, one per file of this folder. The harness is golden_core's.
#include "tests/core/harness.h"

namespace golden {

Area ExecutionTests();
Area TreeTests();
Area FamilyTests();
Area InventoryTests();
Area LotTests();
Area PersonTests();

} // namespace golden
