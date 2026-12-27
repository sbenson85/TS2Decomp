// Differential tests for cTSUINotificationPresentationStrategy (src/ui/cTSUINotificationPresentationStrategy.h / .size.cpp):
// vtable 0xdfeddc (15 slots), sizeof 0x10.
//
// Covered RVAs (verified through our vtable):
//   0x7acd01 ctor, 0x7acd19 dtor, 0x7acd20 deleting dtor (slot 14), 0x7acd3f QI. The folded bodies below are only
// exercised through the class (their bodies are shared with other classes and stay unhooked, no status rows): 0x7acd61 Release,
//   0x148fb0 AddRef (folded), 0x144910 Start/Stop (folded), 0x140fe0 Update/Clear (folded), 0x629fbf SetFlags (folded),
//   0x6298ff HasFlags (folded), 0x1b8091 AddNotification (folded), 0x18a7a0 Dismiss (folded), 0x12e40 FindNotification,
//   0x300a0 Acknowledge/SetVisible (folded).
//
// Both sides are driven through their own vtables (the game's table for the original's object, the compiler's for ours)
// and through the hook adapters the game's cTSUINotificationQueue reaches the class by; the three words of state, the
// results and the heap blocks are compared after every step.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "shape.h"
#include "vt_pairs.h"

#include "ui/cTSUINotificationPresentationStrategy.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

constexpr uint32_t kStrategyVT = 0xdfeddc;

const vtpair::Entry kStrategyVtPairs[] = {
    {"cTSUINotificationPresentationStrategy", kStrategyVT, &cTSUINotificationPresentationStrategy::OwnVTable},
};
REGISTER_VT_PAIRS(kStrategyVtPairs);

using Log = std::vector<uint32_t>;

void *__cdecl TestGameNew(uint32_t size)
{
    void *p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}
void __cdecl TestGameDelete(void *p, uint32_t size) { ::operator delete(p, size); }

template <typename R, typename... Args> R CallSlot(void *obj, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(obj, args...);
}

uint32_t ReadWord(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, sizeof(v));
    return v;
}

// The three fields of the object (the padding after the visible byte is not part of the state).
void DumpState(Log &out, const void *obj)
{
    out.push_back(ReadWord(obj, 4));
    out.push_back(ReadWord(obj, 8));
    out.push_back(static_cast<const uint8_t *>(obj)[0xc]);
}

bool SameLogs(difftest::Context &ctx, const Log &a, const Log &b, const char *label, int seed)
{
    if (a == b) return true;
    const size_t n = a.size() < b.size() ? a.size() : b.size();
    size_t first = n;
    for (size_t i = 0; i < n; ++i) {
        if (a[i] != b[i]) {
            first = i;
            break;
        }
    }
    ctx.Fail("%s (seed=%d): log mismatch at %zu (orig len=%zu ours len=%zu; orig=0x%x ours=0x%x)", label, seed, first,
             a.size(), b.size(), first < a.size() ? a[first] : 0u, first < b.size() ? b[first] : 0u);
    return false;
}

constexpr uint32_t kIids[] = {0x00000001u, cITSUINotificationPresentationStrategy::kIid, 0xabcde448u, 0u, 0xffffffffu};

namespace A = cTSUINotificationPresentationStrategyAdapters;

} // namespace

// The constructor (called directly and through the hook adapter), then a random run over every slot of the face, then the
// object is destroyed by the last Release, by the deleting destructor slot, or by the plain destructor.
DIFF_TEST(UINotificationStrategy_LifecycleAndSlots, 0x7acd01)
{
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&TestGameNew));
    shape::CodePatch gameDel(0x824624, shape::CodeOf(&TestGameDelete));
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x7acd01);

    for (int seed = 0; seed < 300; ++seed) {
        Log logs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 rng(seed * 17 + 1);
            difftest::AllocationCounter heap;
            const bool adapt = side == 1 && seed % 3 == 1;

            void *mem = TestGameNew(cTSUINotificationPresentationStrategy::kSize);
            void *obj = side == 0 ? origCtor(mem)
                         : adapt ? A::Construct(mem, nullptr)
                                 : static_cast<void *>(::new (mem) cTSUINotificationPresentationStrategy());
            DumpState(logs[side], obj);

            const unsigned steps = 6 + rng() % 40;
            for (unsigned s = 0; s < steps; ++s) {
                logs[side].push_back(0x1000 + s);
                switch (rng() % 14) {
                case 0:
                    logs[side].push_back(CallSlot<uint32_t>(obj, 1));
                    break;
                case 1:
                    // Only while another reference remains: the last Release destroys the object.
                    if (ReadWord(obj, 4) > 1) logs[side].push_back(CallSlot<uint32_t>(obj, 2));
                    break;
                case 2:
                case 3: {
                    void *out = reinterpret_cast<void *>(0xdeadbeefu);
                    const uint32_t iid = kIids[rng() % 5];
                    const bool ok = adapt && s % 2 == 0 ? A::QueryInterface(obj, nullptr, iid, &out)
                                                          : CallSlot<bool>(obj, 0, iid, &out);
                    logs[side].push_back(ok);
                    logs[side].push_back(ok ? static_cast<uint32_t>(static_cast<uint8_t *>(out) - static_cast<uint8_t *>(obj))
                                            : reinterpret_cast<uint32_t>(out) - 0xdeadbeefu);
                    logs[side].push_back(CallSlot<bool>(obj, 0, kIids[1], nullptr));
                    break;
                }
                case 4:
                    logs[side].push_back(CallSlot<bool>(obj, 3));
                    break;
                case 5:
                    CallSlot<void>(obj, 4);
                    logs[side].push_back(CallSlot<bool>(obj, 5));
                    break;
                case 6:
                case 7:
                case 8: {
                    const uint32_t mask = rng() % 3 ? 1u << (rng() % 32) : rng();
                    CallSlot<void>(obj, 6, mask, static_cast<bool>(rng() % 2));
                    logs[side].push_back(CallSlot<bool>(obj, 7, mask));
                    logs[side].push_back(CallSlot<bool>(obj, 7, rng()));
                    break;
                }
                case 9:
                    logs[side].push_back(static_cast<uint32_t>(CallSlot<int32_t>(obj, 8, rng() % 2 ? 0u : rng())));
                    break;
                case 10:
                    logs[side].push_back(CallSlot<bool>(obj, 9, static_cast<uint32_t>(rng() & 0xffff)));
                    logs[side].push_back(CallSlot<uint32_t>(obj, 10, static_cast<uint32_t>(rng() & 0xffff)));
                    break;
                case 11:
                    CallSlot<void>(obj, 11, static_cast<uint32_t>(rng() & 0xffff));
                    CallSlot<void>(obj, 12);
                    break;
                case 12:
                    CallSlot<void>(obj, 13, static_cast<uint32_t>(rng() % 2));
                    break;
                default:
                    CallSlot<void>(obj, 13, 0u);
                    CallSlot<void>(obj, 13, 1u);
                    break;
                }
                DumpState(logs[side], obj);
            }

            switch (seed % 4) {
            case 0: // the last Release
                while (ReadWord(obj, 4) > 1) CallSlot<uint32_t>(obj, 2);
                logs[side].push_back(CallSlot<uint32_t>(obj, 2));
                break;
            case 1: // the deleting destructor slot
                logs[side].push_back(reinterpret_cast<uintptr_t>(CallSlot<void *>(obj, 14, 1u)) == reinterpret_cast<uintptr_t>(obj));
                break;
            case 2: // the plain destructor, through the slot with the delete flag clear, then the caller's free
                logs[side].push_back(reinterpret_cast<uintptr_t>(CallSlot<void *>(obj, 14, 0u)) == reinterpret_cast<uintptr_t>(obj));
                TestGameDelete(mem, cTSUINotificationPresentationStrategy::kSize);
                break;
            default: // the hook adapter's destructor, as the queue's destructor reaches it
                if (side == 1) {
                    A::Destruct(obj, nullptr);
                } else {
                    CallSlot<void *>(obj, 14, 0u);
                }
                TestGameDelete(mem, cTSUINotificationPresentationStrategy::kSize);
                break;
            }
            logs[side].push_back(static_cast<uint32_t>(heap.Blocks()));
        }
        if (!SameLogs(ctx, logs[0], logs[1], "UINotificationStrategy_LifecycleAndSlots", seed)) return;
    }
}
