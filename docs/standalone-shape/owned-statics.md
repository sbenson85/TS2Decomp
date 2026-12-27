# Owned statics

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Read when our code uses a static of the image (a global object, a cached pointer and its guard, a function pointer,
a hook-shaped class's vtable), or when the image-free build needs one.

## Owned statics (lane QB, milestone N)

A static of the image that our code uses (a global object, a cached pointer and its guard, a function pointer a loader
fills) must be one object in the hooked game, shared by our code and the image's, and must be our own definition in an
image-free program (milestone N: `gmdc_decode` against `ts2core_noimage`). The pattern is a per-build provider of one
named symbol, not a runtime switch:

- **Declare** it once, in the header of the code that owns it: `TS2_OWNED_STATIC(GeneralAllocator, 10cb098);`
  (src/game/owned.h; `extern "C" GeneralAllocator ts2_rva_10cb098;`, the RVA in lowercase hex without 0x). Code uses
  `&ts2_rva_10cb098` / `ts2_rva_10caea0` where it used `GameAddress<T>(0x10cb098)`.
- **Hooked builds** (ts2host, the difftest harness, anything linking ts2core with its origsyms.obj): tools/origsyms.py
  scans src/ for the declarations and defines `_ts2_rva_<hex> EQU <base + rva>` in the generated origsyms.asm. The
  symbol is the image's object; the code is the same relocated immediate GameAddress gave (matchcheck reads
  `ts2_rva_<hex>` as the RVA, checkgamebase.py checks the value). No behaviour changes in game, and no switch: the
  image's initialiser (or our XC entry in its slot) still builds the object.
- **Image-free programs**: ts2core_noimage drops origsyms.obj, so the program defines each owned static it links,
  zero-initialised like the image's .bss, in standalone/owned_statics.cpp (`TS2_OWNED_STATIC(T, hex){};` or with a
  constant initialiser), and runs what the game's XC initialiser does from its own start-up (an `init_seg(lib)` object
  there: the general allocator's Construct(nullptr, 0, 1, 0, nullptr, nullptr), Shutdown at exit). tools/noimage.py
  counts an owned symbol nobody defines as the image address it stands for, so the list stays honest.
- **Thread-safe statics** (`static T x = ...;` in a function, the image's TLS epoch at 0x10df814): use our compiler's
  own. A guard check is `if (*guard > _Init_thread_epoch)` with `extern "C" __declspec(thread) int _Init_thread_epoch;`
  (our CRT's), then `_Init_thread_header` / `_Init_thread_footer` as before. Our CRT's epoch and the image's count
  separately; a guard the image completed carries the image's epoch value, and the worst a mismatch does is take the
  slow path (header sees the guard done and returns). The guard itself stays the image's (an owned static, or
  `GameAddress` until owned). MSVC 14.40 hits an internal compiler error (C1001) when a constant-address guard is
  combined with `_Init_thread_epoch` and the header/footer in one function; `GameAddressOpaque<int>(rva)` for the guard
  avoids it.
- **Vtables of hook-shaped classes** (cRZString, cRZCriticalSection: members hooked at the game's slots, objects built
  inline by both sides): the vtable is an owned static, `TS2_OWNED_STATIC(const OwnedVTable, d9b470);` (`OwnedVTable`
  is an incomplete type in `game/owned.h`; only the address is used), and `X::VTable()` returns its address. Our
  constructors, destructors and inline builders store `X::VTable()` (the same one-instruction `offset` store as
  `GameAddress(kVTable)`). In hooked builds and the difftest harness the symbol is the game's table, whose slots are
  hooked to our members, so objects ours and the image's build are the same objects with the same word. An image-free
  program aliases the symbol to our own table: a namespaced face `rzface::X final : public cIGZX` whose overrides
  forward to the members (`[[msvc::forceinline_calls]]`, any extra slot such as the deleting destructor declared last),
  through `#pragma comment(linker, "/alternatename:_ts2_rva_d9b470=??_7X@rzface@@6B@")` in
  standalone/owned_statics.cpp, which also references `X::OwnVTable()` (reads a local face's vptr, folds to
  `offset ??_7X@rzface@@6B@`) so the face's vtable is emitted. Tests call our table's slots through `OwnVTable()`.
  Why not our table in game (lane QB tried it): vtable words are part of the objects the whole difftest suite compares
  (577 failures across cRZString users), and every image-side `GameAddress(kVTable)` store would have to change at once.
  A folded `shared_vf_*` slot body (4 B `IsValid`, 0x886f4) gets its own body in the face and is never hooked; it is
  not in effect in game (the game's table still points at the original), so its entry stays `mapped`, tested through
  `OwnVTable()`. matchcheck ties the namespaced class to the game's by its bare RTTI name.
