// nGZSceneGraph::cLODCommand's own vtable (lane VK): the table an image-free program's LOD commands store
// (standalone/owned_statics.cpp aliases the owned static ts2_rva_e76914 to it). The table class's own tables are the
// compiler's since lane 261202a (sg/cLODLevels.h). RVAs are 1.18.0.187.
#include "sg/cLODLevels.h"

#include "gz/CommandParser.h"

#include <cstring>

namespace nGZSceneGraph {

namespace {
template <typename T> const void *Member(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance members only");
    const void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}
} // namespace

// cLODCommand 0xe76914: a cCommandT (gz/CommandParserTables.cpp's command tables) with the LOD command's Execute and
// GetName.
const void *const cLODCommand::kOwnVTable[10] = {
    reinterpret_cast<const void *>(&gzcmd::cCommandAdapters::QueryInterface), // 0 0xaf7c30
    Member(&nGZCommandParser::cCommand::AddRef),              // 1 0x145260
    reinterpret_cast<const void *>(&gzcmd::cCommandAdapters::Release),        // 2 0x1d0be0
    Member(&nGZCommandParser::cCommandT::SetContextAdjusted), // 3 0x24c810
    Member(&cLODCommand::Execute),                            // 4 0xab6e90
    Member(&cLODCommand::GetName),                            // 5 0xab7320
    Member(&nGZCommandParser::cCommand::GetHelpDefault),      // 6 0x12e40
    Member(&nGZCommandParser::cCommand::ReturnsFalse),        // 7 0x147480
    Member(&nGZCommandParser::cCommand::ReturnsZero),         // 8 0x6c6b0
    Member(&nGZCommandParser::cCommandT::DeletingDestructor), // 9 0x247a60
};

} // namespace nGZSceneGraph
