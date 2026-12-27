#pragma once
// ScriptedProcessor: CPUID and RDTSC answered by the test instead of the processor, in the image's code and in ours alike.
//
// Both instructions are two bytes long. For the life of the object each one inside the given code ranges is replaced by
// UD2 (also two bytes), and a vectored handler answers the fault: the registers from the script, and on to the next
// instruction. So the original runs its own code on a processor of the test's choosing.
//
// TakeDivision does the same to a function's DIV, for its undefined flags: the handler divides, and the zero flag comes
// out as it was or cleared.
//
// A range is scanned for the instructions' bytes without decoding it. Give it only the functions under test (ours: the
// span of our replacements, which one source file keeps together).
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <vector>

#include <windows.h>

class ScriptedProcessor {
public:
    struct Registers {
        uint32_t eax, ebx, ecx, edx;
    };
    std::function<Registers(uint32_t leaf)> cpuid;
    std::function<uint64_t()> timeStamp;
    bool divisionKeepsZeroFlag = false;

    ScriptedProcessor()
    {
        if (sActive) std::abort(); // one at a time
        sActive = this;
        handler_ = AddVectoredExceptionHandler(1, &Handle);
    }
    ~ScriptedProcessor()
    {
        for (const Patch &p : patches_) std::memcpy(p.at, p.saved, 2);
        FlushInstructionCache(GetCurrentProcess(), nullptr, 0);
        RemoveVectoredExceptionHandler(handler_);
        sActive = nullptr;
    }
    ScriptedProcessor(const ScriptedProcessor &) = delete;
    ScriptedProcessor &operator=(const ScriptedProcessor &) = delete;

    // Takes over the instructions in [first, first + size); returns how many.
    unsigned Take(void *first, size_t size)
    {
        auto *const code = static_cast<uint8_t *>(first);
        DWORD old;
        if (!VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &old)) std::abort();
        unsigned count = 0;
        for (size_t i = 0; i + 1 < size; ++i) {
            const bool isCpuid = code[i] == 0x0f && code[i + 1] == 0xa2, isRdtsc = code[i] == 0x0f && code[i + 1] == 0x31;
            if (!isCpuid && !isRdtsc) continue;
            patches_.push_back({code + i, {code[i], code[i + 1]}, isCpuid ? Kind::kCpuid : Kind::kRdtsc});
            code[i + 1] = 0x0b; // ud2
            ++count;
        }
        FlushInstructionCache(GetCurrentProcess(), code, size);
        return count;
    }
    // Takes over the first division by a register (F7 /6: of 32 bits, or of 16 after a 66 prefix) in [first, first + size).
    bool TakeDivision(void *first, size_t size)
    {
        auto *const code = static_cast<uint8_t *>(first);
        DWORD old;
        if (!VirtualProtect(code, size, PAGE_EXECUTE_READWRITE, &old)) std::abort();
        for (size_t i = 1; i + 1 < size; ++i) {
            if (code[i] != 0xf7 || (code[i + 1] & 0xf8) != 0xf0) continue;
            patches_.push_back({code + i, {code[i], code[i + 1]}, code[i - 1] == 0x66 ? Kind::kDivide16 : Kind::kDivide32});
            code[i] = 0x0f;
            code[i + 1] = 0x0b;
            FlushInstructionCache(GetCurrentProcess(), code, size);
            return true;
        }
        return false;
    }

private:
    enum class Kind { kCpuid, kRdtsc, kDivide16, kDivide32 };
    struct Patch {
        uint8_t *at;
        uint8_t saved[2];
        Kind kind;
        uintptr_t Start() const { return reinterpret_cast<uintptr_t>(at) - (kind == Kind::kDivide16 ? 1 : 0); }
    };
    void Divide(CONTEXT *c, const Patch &p) const
    {
        const DWORD registers[] = {c->Eax, c->Ecx, c->Edx, c->Ebx, c->Esp, c->Ebp, c->Esi, c->Edi};
        uint32_t divisor = registers[p.saved[1] & 7];
        if (p.kind == Kind::kDivide16) {
            divisor &= 0xffff;
            const uint32_t dividend = c->Edx << 16 | (c->Eax & 0xffff);
            c->Eax = (c->Eax & 0xffff0000) | (dividend / divisor & 0xffff);
            c->Edx = (c->Edx & 0xffff0000) | dividend % divisor;
        } else {
            const uint64_t dividend = uint64_t(c->Edx) << 32 | c->Eax;
            c->Eax = static_cast<uint32_t>(dividend / divisor);
            c->Edx = static_cast<uint32_t>(dividend % divisor);
        }
        if (!divisionKeepsZeroFlag) c->EFlags &= ~0x40u;
    }
    static LONG CALLBACK Handle(EXCEPTION_POINTERS *info)
    {
        if (info->ExceptionRecord->ExceptionCode != EXCEPTION_ILLEGAL_INSTRUCTION) return EXCEPTION_CONTINUE_SEARCH;
        CONTEXT *const c = info->ContextRecord;
        for (const Patch &p : sActive->patches_) {
            if (c->Eip != p.Start()) continue;
            if (p.kind == Kind::kCpuid) {
                const Registers r = sActive->cpuid(c->Eax);
                c->Eax = r.eax;
                c->Ebx = r.ebx;
                c->Ecx = r.ecx;
                c->Edx = r.edx;
            } else if (p.kind == Kind::kRdtsc) {
                const uint64_t stamp = sActive->timeStamp();
                c->Eax = static_cast<uint32_t>(stamp);
                c->Edx = static_cast<uint32_t>(stamp >> 32);
            } else {
                sActive->Divide(c, p);
            }
            c->Eip = reinterpret_cast<uintptr_t>(p.at) + 2;
            return EXCEPTION_CONTINUE_EXECUTION;
        }
        return EXCEPTION_CONTINUE_SEARCH;
    }

    inline static ScriptedProcessor *sActive = nullptr;
    std::vector<Patch> patches_;
    void *handler_ = nullptr;
};
