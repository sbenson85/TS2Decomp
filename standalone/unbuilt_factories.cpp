// The factories of the classes we haven't built, in a program without the game's image (boot_check, boot_window): the
// directors register one of these where a hosted game has the game's own (src/rz/UnbuiltFactoryHosted.cpp, which this file
// replaces at link time). Asked for its class, a factory says which one is missing, once, and answers as a director does for
// a class it doesn't know. What a start still needs is then the list of those lines.
//
// TS2_UNBUILT=stop in the environment ends the process (exit code 3) at the first one instead.
#include "unbuilt_factories.h"
#include "unbuilt_factories_table.h"

#include "gz/cIGZUnknown.h"
#include "rz/COMDirectors.h"

#include <array>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <utility>

namespace unbuilt {
namespace {

constexpr int kStopExitCode = 3;

std::atomic<unsigned> gRequests[kClassCount + 1]; // by index in kClasses (its last entry is no class)
std::atomic<bool> gPrinted;

void Request(unsigned index)
{
    const Class &wanted = kClasses[index];
    if (gRequests[index]++ != 0) return;
    static const int atExit = std::atexit(&PrintRequested);
    static_cast<void>(atExit);
    std::fflush(stdout);
    std::fprintf(stderr, "class not built: %s (class 0x%08x, director %s, factory 0x%x)\n", wanted.name, wanted.clsid,
                 wanted.director, wanted.factoryRva);
    std::fflush(stderr);
    const char *const mode = std::getenv("TS2_UNBUILT");
    if (mode && std::strcmp(mode, "stop") == 0) {
        PrintRequested();
        std::_Exit(kStopExitCode); // from the middle of a start: its exit handlers would destroy what is half built
    }
}

// An object with no interface at all. A director uses the object its factory returns without a test
// (rz/RZCOMDllDirector.cpp, GetClassObject), so null would crash there; asked for any interface, this one declines, and the
// caller hears that there is no such class.
class NoObject final : public cIGZUnknown {
public:
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

template <unsigned Index> cIGZUnknown *Create()
{
    static NoObject none;
    Request(Index);
    return &none;
}

template <unsigned Index> bool CreateDirect(uint32_t, void **)
{
    Request(Index);
    return false;
}

template <unsigned... Index> std::array<void *, sizeof...(Index)> Factories(std::integer_sequence<unsigned, Index...>)
{
    return {(kClasses[Index].direct ? reinterpret_cast<void *>(&CreateDirect<Index>)
                                    : reinterpret_cast<void *>(&Create<Index>))...};
}

} // namespace

unsigned RequestedCount()
{
    unsigned count = 0;
    for (const auto &requests : gRequests) count += requests != 0;
    return count;
}

void PrintRequested()
{
    const unsigned count = RequestedCount();
    if (count == 0 || gPrinted.exchange(true)) return;
    std::fflush(stdout);
    std::fprintf(stderr, "classes asked for and not built: %u\n", count);
    for (unsigned i = 0; i < kClassCount; ++i)
        if (const unsigned times = gRequests[i])
            std::fprintf(stderr, "  %6u x %s (class 0x%08x, factory 0x%x)\n", times, kClasses[i].name, kClasses[i].clsid,
                         kClasses[i].factoryRva);
    std::fflush(stderr);
}

} // namespace unbuilt

namespace comdir {

void *UnbuiltFactory(uint32_t gameRva)
{
    static const auto factories = unbuilt::Factories(std::make_integer_sequence<unsigned, unbuilt::kClassCount + 1>{});
    for (unsigned i = 0; i < unbuilt::kClassCount; ++i)
        if (unbuilt::kClasses[i].factoryRva == gameRva) return factories[i];
    // tools/gen_com_factories.py --check keeps the table in step with the directors' rows.
    std::fprintf(stderr, "unbuilt_factories: no row for the factory 0x%x\n", gameRva);
    std::abort();
}

} // namespace comdir
