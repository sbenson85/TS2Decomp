# Byte matching in the shape

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Read when a shape class has byte-matched entries (what adapters keep or lose, matchcheck's vtable tie).

## Byte matching

- Hook-shaped matches survive where the adapter's inlined copy compiles to the same bytes: SetDirty, Clear,
  GetGZCLSID still MATCH (matchcheck v6 compares the hook's replacement, i.e. the adapter).
- Gained: **QueryInterface** (99 B) now MATCHes: `static_cast<IFace *>(this)` and a plain `AddRef()` are what the
  original's source wrote; the hand-written `-(this != 0) & face` and `As<>(this)->AddRef()` were not. Natural C++ in
  the shape tends to move codegen toward the original.
- Lost here: **Release** (0.871): byte-identical except the destructor's stores of *our* vtable addresses, which
  matchcheck refuses as named data. **RemoveRelationship** (0.701): the adapter's inlined copy leaves two `std::map`
  internals out of line (one more inlining level than the vtable's copy); the vtable's own copy is the code that
  matched before, but matchcheck only compares hook replacements. Both stay verified by their difftests.
- DW: cTSPersistResKeyList's QueryInterface (87 B) newly MATCHes the same way (0.923 in the hook shape, three hand-written
  shapes tried); GetGZCLSID stays a MATCH. The factory's deleting destructor (0.917) differs only in its vtable store.
- **matchcheck v7** (lane EB; docs/archive/proposals/byte-match-verification.md, "Vtables in the standalone shape"; approved by
  the user 2026-10-18 with v8, which adds namespaced classes; what counts: docs/verification.md): a store of our
  vtable resolves to the original's vftable of the same RTTI class and face (same
  slot count, no slot known to be another function), and a hook whose adapter only forwards
  (`[[msvc::forceinline_calls]] return self->X::f(args);`, exactly as in step 6) ties the RVA to the function our vtable
  holds in that slot: when the adapter doesn't match, that function is compared ("vtable-tie" on the MATCH line).
  Regained: Release and RemoveRelationship (DK); new: the FAMT factory's deleting destructor 0x4f2170 (DW). Keep
  adapters in the one-statement form, or the tie is not made (a hand-written adapter, like the deleting destructor's,
  must match by itself).
- Raw bytes: `bool result = false; if (q) result = f();` passes f's byte through as the original's `mov bl, al`;
  `return q && f();` normalises it to 0 / 1 (a behaviour change when a callee answers a byte like 0x80). Test answers like
  0x80 where the original moves a byte through.
- (Before v7) never matchable: constructors (vtable stores), and anything that stores or compares a vtable. Since v7
  a reference to our vtable resolves to the original's under the conditions above.
