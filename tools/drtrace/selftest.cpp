// Self-test program for the ts2drtrace client (tools/drtrace/selftest.ps1): known indirect calls in its own module.
// Prints the rvas of the targets, then makes, from one virtual call site, 1000 calls to A::Get and 500 to B::Get
// (slot 2: displacement 8), and from one function-pointer site 300 calls to Twice and 200 to Thrice; then 700 more
// calls to A::Get from the virtual call site on a second thread.
#include <windows.h>
#include <stdio.h>

struct Base {
    virtual ~Base() {}
    virtual int Id() { return 0; }
    virtual int Get(int x) = 0; // slot 2 (MSVC: the destructor is slot 0, Id slot 1)
};
struct A : Base { int Get(int x) override; };
struct B : Base { int Get(int x) override; };
__declspec(noinline) int A::Get(int x) { return x + 1; }
__declspec(noinline) int B::Get(int x) { return x + 2; }

__declspec(noinline) int Twice(int x) { return x * 2; }
__declspec(noinline) int Thrice(int x) { return x * 3; }

__declspec(noinline) int CallGet(Base *b, int x) { return b->Get(x); } // the virtual call site
__declspec(noinline) int CallFn(int (*volatile *f)(int), int x) { return (*f)(x); } // the function-pointer site

static unsigned Rva(const void *p) { return (unsigned)((const char *)p - (const char *)GetModuleHandleW(nullptr)); }

// The vtable entry for Get, read from an object (the compiler's own address of A::Get may be an incremental-link thunk).
static const void *Slot(Base *b, int slot) { return (*reinterpret_cast<void ***>(b))[slot]; }

int main()
{
    A a;
    B b;
    Base *volatile objs[2] = { &a, &b };
    int (*volatile fns[2])(int) = { &Twice, &Thrice };
    printf("A_Get %x\nB_Get %x\nTwice %x\nThrice %x\n", Rva(Slot(&a, 2)), Rva(Slot(&b, 2)), Rva((void *)&Twice),
           Rva((void *)&Thrice));
    fflush(stdout);
    int sum = 0;
    for (int i = 0; i < 1500; i++) sum += CallGet(objs[i < 1000 ? 0 : 1], i);
    for (int i = 0; i < 500; i++) sum += CallFn(&fns[i < 300 ? 0 : 1], i);
    // A second thread: 700 more A::Get calls from the same site (the client's table under threads).
    HANDLE t = CreateThread(nullptr, 0, [](void *p) -> DWORD {
        int s = 0;
        for (int i = 0; i < 700; i++) s += CallGet(static_cast<Base *>(p), i);
        return static_cast<DWORD>(s);
    }, objs[0], 0, nullptr);
    WaitForSingleObject(t, INFINITE);
    CloseHandle(t);
    // DRTRACE_SELFTEST_HANG: after 1.5 s an empty thread, whose start makes the client's periodic write (-interval 1)
    // with every count in, then hang until killed (selftest.ps1 checks that a killed run keeps that file).
    if (GetEnvironmentVariableA("DRTRACE_SELFTEST_HANG", nullptr, 0)) {
        Sleep(1500);
        t = CreateThread(nullptr, 0, [](void *) -> DWORD { return 0; }, nullptr, 0, nullptr);
        WaitForSingleObject(t, INFINITE);
        CloseHandle(t);
        printf("hanging\n");
        fflush(stdout);
        Sleep(60000);
    }
    // DRTRACE_SELFTEST_BENCH=N: N more virtual calls, timed (the client's cost per indirect call; not part of the checks).
    char bench[16];
    if (GetEnvironmentVariableA("DRTRACE_SELFTEST_BENCH", bench, sizeof(bench))) {
        const int n = atoi(bench);
        const DWORD start = GetTickCount();
        for (int i = 0; i < n; i++) sum += CallGet(objs[i & 1], i);
        printf("bench %d calls %lu ms\n", n, GetTickCount() - start);
    }
    printf("sum %d\n", sum);
    return 0;
}
