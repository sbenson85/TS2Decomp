; __penter for the TS2_ENTRYTRACE build (src/hook/entrytrace.h). /Gh makes `call __penter` the first instruction of every
; function it compiles, before the prologue: every register can hold an argument there (ecx, edx, eax), so all of them,
; the flags, the x87 stack and the SSE registers must come back as they were. This saves the two registers and the flags
; it uses and touches no x87 or SSE state. It calls nothing, so it can't enter itself, whatever is instrumented.
;
; One bit per byte of the module's code, at the return address (the function's start + 5). The bit is read first, so a
; function already seen only reads shared memory; the locked write happens once per function (and once more per thread
; that raced for it).
.686
.model flat

EXTERN _gEntryTraceBase:DWORD  ; the first address recorded
EXTERN _gEntryTraceSize:DWORD  ; the number of addresses
EXTERN _gEntryTraceBits:DWORD  ; the bitmap, 0 until EntryTraceInit has made it (published last)

.code
PUBLIC __penter
__penter PROC
    pushfd
    push eax
    push ecx
    mov ecx, _gEntryTraceBits
    test ecx, ecx
    jz done
    mov eax, [esp + 12]        ; the return address, under ecx, eax and the flags
    sub eax, _gEntryTraceBase
    cmp eax, _gEntryTraceSize
    jae done
    bt DWORD PTR [ecx], eax
    jc done
    lock bts DWORD PTR [ecx], eax
done:
    pop ecx
    pop eax
    popfd
    ret
__penter ENDP
END
