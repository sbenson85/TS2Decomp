# C++ Style & Finished-Code Bar

Canonical definition of finished, original-shaped C++ for lanes and pre-merge reviews. `tools/shape.py` and
`tools/imagefree.py` are fast screening heuristics—they catch common hook-shaped code, not everything. A
class or file is **finished** only when it reads as natural C++ a person would have written, portably and without
depending on the original binary image.

For the mechanics of real inheritance, faces, vtables, adapters, and tests, see `docs/standalone-shape.md`. For
correctness and verification rules, see `docs/verification.md`.

## What finished C++ looks like
```cpp
class cRZThing : public cIGZThing {            // the original's base, by real inheritance
public:
    cRZThing();                                // real ctor/dtor: the compiler stores the vtable
    virtual ~cRZThing();
    virtual bool QueryInterface(uint32_t iid, void **out);   // every slot a virtual, in slot order
    virtual uint32_t AddRef();
    virtual bool SetName(const cIGZString &name);            // named, typed parameters
private:
    uint32_t mRefCount = 0;                    // named, typed members
    cRZString mName;                           // member objects built and destroyed by the class
    cIGZMessageServer2 *mServer = nullptr;
};

bool cRZThing::SetName(const cIGZString &name)
{
    mName.Copy(name);
    return Notify();                           // calls on itself are plain C++ calls
}
```

## Patterns that are NOT finished (rejected at review)
If a class cannot be converted cleanly in your lane, leave it honestly hook-shaped and say what it needs; never
claim a file or class is finished while any of these remain:

1. **Offset- or slot-numbered names (any word before or after):**
   - Bad: `mPtr20`, `mWord4`, `mHeld74`, `mRef94`, `mFloat20`, `Transform54()`, `SetTransform74()`, `AnyShapeSlot52`,
     `CallSlot5ForEachKey`, `GetDwordMinus12`, `GetCachedSlot23`.
   - Use a real name from behavior/callers. If the purpose genuinely cannot be determined yet, see **`// UNKNOWN:`**
     below instead of inventing a speculative name (like `mUnusedTen`) or leaving an unmarked offset name.
2. **Known types passed as `void *` (or `uint32_t`) and immediately cast:**
   - Bad: `uint32_t GetResourceKeyList(..., void *filter, void *keyMap)` followed by
     `static_cast<cIGZPersistResourceKeyFilter *>(filter)->...`.
   - Bad: `uint32_t` parameter or return where `bool` is meant (when the ABI/width check allows `bool`); passing
     `&obj.firstMember` where `&obj` is meant; casting away type into `void *` helpers like `Arg(const cIGZString &)`.
   - **Legitimate exceptions (not findings):** COM `QueryInterface(uint32_t iid, void **out)` / `GetSystemService`,
     raw allocators (`Allocate`/`Free`), and `*Adapters` hook-table ABI forwarders.
3. **Reaching members via made-up cast structs:**
   - Bad: `reinterpret_cast<KeyMapSlot5Walker *>(&mMessageIds)->CallSlot5ForEachKey(...)`.
   - Give the member its real type (or a real helper method on its actual class).
4. **Bare `ts2_rva_<hex>` in logic where a name belongs:**
   - Bad: `if (ts2_rva_105f808 > height) ...; scale = height / ts2_rva_105f80c;`.
   - Good: keep `TS2_OWNED_STATIC` / `extern "C"` for linker binding, then expose a readable **`inline` accessor
     function** (`inline float &MinScaledHeight() { return ts2_rva_105f808; }`) or a **function-local reference** inside
     the function that uses it. **Avoid namespace/header-scope reference variables** (`static/inline T &gFoo = ts2_rva_...`):
     MSVC emits a pointer-sized static relocation for them, pulling unused `ts2_rva_*` symbols into standalone
     `noimage_gates` builds.
5. **Hook-shaped structure & raw calls:**
   - Vtable/vbtable words kept as data members (`const void *mVTable;`) or stored by hand.
   - `Construct()`/`Destruct()` instead of real constructors/destructors; "real inheritance" with no `virtual`s.
   - Methods written as free functions taking `self`/`thisPtr` (outside `*Adapters` hook glue or C callbacks).
   - Self-dispatch through generated views (`As<ifaces::cIGZThing>(this)->Notify()`).
   - `Owner()` pointer-offset arithmetic where real inheritance applies.
   - Runtime `GameAddress`/`GameText` reads outside exempt infrastructure/static-init files (`shape.py` `gameaddr`).
   - Any of the above left behind in a class's `.h` after cleaning its `.cpp`.
6. **Correctness hygiene (not optional):**
   - Fix real C++ UB, memory corruption, and data races (unsigned-char `<cctype>`, no `bit_cast<bool>`, zero-init
     locals passed to unchecked stream reads, never `final`).
   - Mark preserved original bugs with `// ORIGINAL-BUG: <RVA / brief note>`; never add speculative defensive guards
     for unreachable or contract-violating inputs.
   - **Quirk vs UB vs leak (one rule for authors and both review passes):**
     real UB reachable from a valid game state (out-of-bounds, null dereference, use after free) is always guarded and the
     narrowing documented (the "no speculative guards" rule above covers only states no valid game reaches);
     a benign logic/value bug without UB is matched and marked `// ORIGINAL-BUG:`; a pure error-path leak of an unlinked
     local allocation that nothing can observe is freed and marked `// DEVIATION(leak-fix):` (or matched where a
     `FreeRecorder` test covers it). The table is in `docs/lane/review-checklist.md`.
   - **Mark intentional deviations with `// DEVIATION(<kind>): <0xRVA / brief note>`** so every deliberate difference from
     the original binary can be audited with `git grep "DEVIATION(" src/`. Standard `<kind>` tags:
     `prose` (paraphrased developer/cheat help text), `ub-fix` (reachable UB/overflow guard), `init` (zero-initialising
     an uninitialised original field/local), `leak-fix` (unobserved error-path leak), `contract` (deliberate infrastructure
     contract).

## Marking genuinely unknown things (`mUnidentified*` + `// UNKNOWN:`)
When a field, method, IID, or constant genuinely cannot be named from currently decompiled code and callers, mark it
explicitly so it is easy to find and revisit later—just like `// ORIGINAL-BUG:`:

```cpp
// UNKNOWN: written as 10 in Construct (0xca9bf0); none of the checked console slot bodies reads it yet
uint32_t mUnidentified44 = 10;
```

- **Naming:** use `mUnidentified<Offset>` for unknown fields and `Unidentified<What>` (e.g. `UnidentifiedSlot77`,
  `cIUnidentifiedDisplayDriver`) for unknown methods/types. This never trips `shape.py`'s placeholder regex and tells
  every reader at a glance—even far from the declaration—that the purpose is deferred, not guessed.
- **Evidence required:** every `// UNKNOWN:` comment must state what is known (readers/writers, observed values,
  RVAs). A bare `// UNKNOWN:` or a lazy `// UNKNOWN:` on something already clear from callers/disassembly is a review
  finding.
- **Flexible placement:** trailing comment, multi-line comment above, or one shared comment over a small group of
  related unknown fields are all fine—tooling does not enforce comment adjacency.
- **Accounting:** `tools/shape.py` reports an informational `unknown` count of `// UNKNOWN:` comments (shown by
  `tools/imagefree.py`); it does **not** make a file dirty, so files with one truly unknown field aren't trapped
  outside clean & image-free, while the total stays visible to burn down as more callers are decompiled.

## Pre-merge Haiku review checklist (read-only)
Every lane hand-back gets a read-only Haiku review (`claude-haiku-5-5`, `effort: "medium"`) against this document:

1. **Read whole files, not just diff hunks:** read `docs/style.md`, then read every `.h`/`.cpp` pair the branch
   touches in full (companion `.h` together with its `.cpp`).
   - **Skip generated files:** never read `src/hook/trap_table.cpp`, `tests/fx_slots.h`, `tests/drawfx_core.h`,
     `tests/fx_d3d9.h`, or `tests/sg_optimized_geometry_builder.cpp`.
   - **Large files (>100 KB):** read only the classes and functions the diff touches (`tools/whereis.py` / line
     ranges).
2. **Check style & shape:** flag any violation of rules 1–6 above in both changed and untouched lines of files claiming
   clean/finished shape (especially known-type `void *` casts, bare `ts2_rva_<hex>` in logic, unmarked offset/slot
   names like `mHeld74`/`Transform54`, and fake cast-structs).
3. **List every `// UNKNOWN:` and `Unidentified*`:** report each one with its `file:line` and judge whether it carries
   real evidence and is genuinely unknowable right now (coordinator decides).
4. **Check ABI, layouts, standalone statics, and test fidelity:** verify `ret N` / calling conventions / `offsetof`
   asserts / `owned_statics` single ownership (no split `GameAddress` vs `ts2_rva_*`), check `db/annotations.jsonl`
   and `db/status/*.jsonl` consistency, and confirm no existing test assertions, seed counts, or checks were weakened
   without documented justification per `docs/verification.md`.
5. **Verdict:** end with `APPROVE`, `APPROVE WITH MINOR NOTES`, or `NEEDS FIXES`, citing exact `file:line` references.
