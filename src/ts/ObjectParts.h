#pragma once
// Walking the parts of an object that covers several tiles. Such an object forwards its primitives (cTSObject slot 104)
// and answers the tracker interface; the tracker's hosts, from the lead one on, each have an object of their own. The
// original inlines this in every caller.
#include "gz/cRZAutoRefCount.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/cTSObject.h"

#include <cstdint>

namespace objectparts {

constexpr uint32_t kTrackerIid = 0x5a6216f6;

using PartRef = cRZAutoRefCount<ifaces::ObjectTrackerHost>;

// The lead part of a multi-tile object. The tracker is not checked: only objects that have one may be asked.
inline PartRef LeadPart(ifaces::cTSObject *multiTile)
{
    PartRef part;
    multiTile->QueryInterface(kTrackerIid, part.AsPPVoid());
    part = part->GetLeadHost();
    return part;
}

} // namespace objectparts
