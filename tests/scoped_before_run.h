// Scope guard for a test harness's before-run hook (gBeforeRun), which the world runners call ahead of every run. The hook
// usually captures the test's locals, so it must not outlive the test, whether that returns or throws a C++ exception. (A
// crash the harness catches with SEH runs no destructor, so this guard cannot help there.)
#pragma once

#include <functional>
#include <type_traits>
#include <utility>

template <typename World> class ScopedBeforeRun {
public:
    ScopedBeforeRun(std::function<void(World &)> &hook, std::type_identity_t<std::function<void(World &)>> run) : mHook(hook)
    {
        mHook = std::move(run);
    }
    ScopedBeforeRun(const ScopedBeforeRun &) = delete;
    ScopedBeforeRun &operator=(const ScopedBeforeRun &) = delete;
    ~ScopedBeforeRun() { mHook = nullptr; }

private:
    std::function<void(World &)> &mHook;
};
