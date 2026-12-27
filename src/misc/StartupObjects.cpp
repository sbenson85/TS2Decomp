// The speed-profile member of src/misc/StartupObjects.h (lane HQ).
#include "misc/StartupObjects.h"

#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"

#include <cstring>

namespace startupobj {

RecordPoolReset *RecordPoolReset::Construct()
{
    std::memset(ts2_rva_10cca58, 0, sizeof(ts2_rva_10cca58));
    ts2_rva_10cca40 = 0;
    ts2_rva_ff8ba8 = 1;
    ts2_rva_10d8ca0.clear();
    return this;
}

} // namespace startupobj
