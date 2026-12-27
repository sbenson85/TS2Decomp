// The two sound data sources (lane 261224a, src/gz/cGZSndSegmentDataSources.h): their constructors, which the original's
// cGZSndSegmentDataSourceCreator (0xb26999) calls too, so every source is ours.
#include "gz/cGZSndSegmentDataSources.h"
#include "hook/hooks.h"

#include <new>

namespace {

template <class T> T *__fastcall Construct(void *memory, void *) { return ::new (memory) T; }

const HookSpec kHooks[] = {
    {"cGZSndSegmentDataSourceXA_Construct", 0xb22549, 32, 0x492b330c, reinterpret_cast<void *>(&Construct<cGZSndSegmentDataSourceXA>)},
    {"cGZSndSegmentWavDataSource_Construct", 0xb22c42, 32, 0x59461eb9, reinterpret_cast<void *>(&Construct<cGZSndSegmentWavDataSource>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
