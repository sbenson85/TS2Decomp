#pragma once
// What cEdithObjectModule's containers are: the header declares the members by their MSVC layouts, because other code reads
// them through the module's fields, and the module's own code uses them as the standard containers below.
#include "simantics/cEdithObjectModule.h"

#include "sg/cObjectModule.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSObjectGroup.h"

#include <list>
#include <map>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace edithmodule {

using ListedObjects = std::list<ifaces::cTSObject *, GZServiceAllocator<ifaces::cTSObject *>>; // +0x1a3c
using OpaqueList = std::list<void *, GZServiceAllocator<void *>>;                              // +0x1a18
using ObjectIdList = std::vector<int16_t>;                                                     // +0x1a50, +0x1a5c
using ObjectStates = std::vector<uint32_t>;                                                    // +0x1a30
using InstancesByGuid = std::map<int, ServiceRefVector *>;                                     // +0x1a68
using ModulesById = std::unordered_map<int, cRZAutoRefCount<nTSSG::cIEdithObjectModuleAggregate>>; // +0x1ab0
using ObjectGroupMap = std::map<int, cRZAutoRefCount<cITSObjectGroup>>;                        // +0x1adc
using ObjectGroups = std::vector<cEdithObjectModule::ObjectGroup>;                             // +0x1ae4
using MessageIdsByObject = std::unordered_map<int32_t, std::unordered_set<uint32_t>>;          // +0x1af0
using HandlersByObject = std::unordered_map<int32_t, cRZString>;
using HandlersByMessage = std::unordered_map<uint32_t, HandlersByObject>;                      // +0x1b10
// Any of the vectors of counted pointers, to erase from the way std::vector does.
using CountedVector = std::vector<cRZAutoRefCount<cIGZUnknown>>;

template <class Container, class Layout> Container &AsContainer(Layout &layout)
{
    static_assert(sizeof(Container) == sizeof(Layout), "container layout");
    return reinterpret_cast<Container &>(layout);
}

template <class T> ServiceRefVector &AsRefVector(cEdithObjectModule::PointerVector<T> &vector)
{
    return AsContainer<ServiceRefVector>(vector);
}

} // namespace edithmodule
