// Companion differential test for cTSWinListBox::OnKeyDown (0xb68a20) default key-forwarding to FocusFallback().
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgrStub.h"
#include "ui/cTSWinListBox.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <vector>

namespace {

constexpr uint32_t kMgrCell = 0x10f51ac;
constexpr uint32_t kFrameworkCell = 0x10c9378;

std::vector<uint32_t> gLog;

void *__cdecl KeyTestNew(uint32_t size)
{
    void *const p = ::operator new(size);
    std::memset(p, 0xc5, size);
    return p;
}

void __cdecl KeyTestDelete(void *p, uint32_t) { ::operator delete(p); }
void __cdecl KeyTestFree(void *p) { ::operator delete(p); }

struct KeyGameHeap {
    shape::CodePatch news{0x824632, shape::CodeOf(&KeyTestNew)};
    shape::CodePatch newArr{0x8252b1, shape::CodeOf(&KeyTestNew)};
    shape::CodePatch deletes{0x824624, shape::CodeOf(&KeyTestDelete)};
    shape::CodePatch frees{0x6c4b50, shape::CodeOf(&KeyTestFree)};
};

template <typename R, typename... Args> R CallSlot(void *face, size_t slot, Args... args)
{
    using Fn = R(__thiscall *)(void *, Args...);
    void **vt = nullptr;
    std::memcpy(&vt, face, sizeof(vt));
    return reinterpret_cast<Fn>(vt[slot])(face, args...);
}

struct KeyWinMgr final : public ifaces::cIGZWinMgrStub<KeyWinMgr> {
    [[noreturn]] void Unasked(const char *iface, const char *slot) const
    {
        std::fprintf(stderr, "KeyWinMgr: unexpected call %s::%s\n", iface, slot);
        std::fflush(stderr);
        std::abort();
    }

    bool RegisterWindow(void *) override { return true; }
    bool UnregisterWindow(void *) override { return true; }
    bool IsWindowRegistered(void *win) override { return win != nullptr; }
    void OnWindowRemoved(void *) override {}
    void *GetKeyboard() override { return nullptr; }
};

struct RecordingFallbackWin final : public cGZWin {
    RecordingFallbackWin() : cGZWin(nullptr, nullptr) {}

    bool DoMessage(cGZMessage *message) override
    {
        gLog.push_back(message->mId);
        gLog.push_back(message->mData1);
        gLog.push_back(message->mNumber);
        gLog.push_back(message->mData3);
        return true;
    }
};

} // namespace

DIFF_TEST(ui_listbox_keydown_DefaultForward, 0xb68a20)
{
    svcfx::Globals globals;
    KeyGameHeap heap;

    std::vector<uint32_t> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        KeyWinMgr winMgr;
        RecordingFallbackWin fallbackWin;
        globals.Set(kMgrCell, &winMgr);
        globals.Set(kFrameworkCell, nullptr);

        cTSWinListBox *const lb =
            (side == 0) ? static_cast<cTSWinListBox *>(ctx.Original<void *(__cdecl *)()>(0xb689b0)())
                        : static_cast<cTSWinListBox *>(cTSWinListBox::Create());
        void *const face0 = lb;
        void *const face4 = static_cast<uint8_t *>(face0) + 4;
        CallSlot<bool>(face0, 6, nullptr);

        // With null FocusFallback: non-nav key produces no forwarded message.
        logs[side].push_back(CallSlot<bool>(face4, 151, 0x41u, 0u) ? 1u : 0u);

        // With FocusFallback set: non-nav keys forward message 5 (kKeyDown) with (key, modifiers, 0).
        lb->SetFocusFallback(reinterpret_cast<ifaces::cIGZWin *>(&fallbackWin));
        for (uint32_t key : {0x41u, 0x0du, 0x1bu, 0x25u, 0x27u}) {
            for (uint32_t mod : {0u, 1u, 2u}) {
                logs[side].push_back(CallSlot<bool>(face4, 151, key, mod) ? 1u : 0u);
            }
        }

        CallSlot<void *>(face4, 170, 1u);
        logs[side].insert(logs[side].end(), gLog.begin(), gLog.end());
    }

    ++ctx.cases;
    if (logs[0] != logs[1]) {
        ctx.Fail("ui_listbox_keydown_DefaultForward: mismatch (orig len=%zu ours len=%zu)", logs[0].size(),
                 logs[1].size());
    }
}
