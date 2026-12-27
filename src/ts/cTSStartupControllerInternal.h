#pragma once
// What cTSStartupController's steps share: packages opened through the persist system, and the arguments of the option and
// directory functions they all call. See cTSStartupController.h.
#include "gz/cGZDBSegmentPackedFile.h" // GZServiceAllocator
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "rz/DirectoryScan.h"
#include "rz/cRZString.h"
#include "ts/cTSPersistDBSegmentT.h"

#include <cstdint>
#include <vector>

namespace startup {

using PersistSegment = ifaces::cIGZPersistDBSegment;
using SegmentVector = std::vector<cRZAutoRefCount<PersistSegment>, GZServiceAllocator<cRZAutoRefCount<PersistSegment>>>;

// The application, a system service.
constexpr uint32_t kApplicationService = 0x5afdaae5, kApplicationIid = 0x9af89af3;

constexpr uint32_t kUserDataOption = 0x4c4324c5; // the user's neighbourhoods

constexpr uint32_t kOpenRead = 1; // OpenSegment's modes
constexpr uint32_t kOpenReadWrite = 2;

constexpr uint32_t kTreeWritable = 2; // PrepareTreeForDelete's mask: clears the read-only attribute
constexpr int32_t kEveryProduct = -1;

constexpr char kContentDefElement[] = "uContentDef";

inline PersistSegment *SegmentOf(cITSPersistDBSegment &package)
{
    return static_cast<PersistSegment *>(package.GetPersistDBSegment());
}

// The vector as FlushRollbackSegments takes it.
inline void *const *SegmentList(const SegmentVector &segments)
{
    return static_cast<void *const *>(static_cast<const void *>(&segments));
}

inline void ScanPackages(DirectoryScan &scan)
{
    const cRZString pattern("*.package");
    scan.SetPattern(&pattern, true);
}

} // namespace startup
