#include "hook/hooks.h"
#include "ui/cGZWinIMECandidateList.h"

namespace {

const HookSpec kHooks[] = {
    {"cGZWinIMECandidateList_Create", 0x92f678, 25, 0x315e96e4, reinterpret_cast<void *>(&cGZWinIMECandidateList::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
