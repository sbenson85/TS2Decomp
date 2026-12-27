#pragma once
// golden_simantics's areas, one per file of this folder. The harness is golden_core's.
#include "tests/core/harness.h"

namespace golden {

Area ExpressionTests();
Area ValueTests();
Area GeometryTests();
Area SetToNextTests();
Area RelationTests();
Area ControlTests();
Area ReplayTests();
Area TraceTests();
Area EdithTests();
Area EdithOperandTests();

} // namespace golden
