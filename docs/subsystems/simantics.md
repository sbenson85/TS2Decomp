# SimAntics interpreter and primitives (subsystem notes)

The working notes of the SimAntics subsystem lane: what is done, the conventions every port here
follows, the pitfalls lanes hit, and what is left. Keep it short and current: the lane that changes
the subsystem updates this file on its branch (facts, not decompiler output). Background and the
opcode map: `docs/subsystems.md` "SimAntics VM". Verification route: `trace-verified` by default
(`docs/lane/brief.md` "Simulation lanes").

## Done (2026-10-13)

- Dispatch: `cTSObject::vf332` 0x534650 and `cTSPerson::vf332` 0x51e4c0 are ours
  (`src/simantics/PrimDispatch.cpp`): a handler table (`DefaultPrimHandlers`, `PersonPrimHandlers`)
  that calls our handlers directly. Consequence: a handler's own hook counter stays 0 in game; count
  its opcode in the simtrace (`grep -c ' op 33 '`) instead.
- Operand reading: `cTSObject::vf4_7` 0x531700 (`src/simantics/OperandReader.*`) and the person
  override 0x51b870 (`PersonReadOperand`).
- Object handlers ours: 0x00, 0x02, 0x07, 0x08, 0x0b-0x10, 0x12, 0x14, 0x17, 0x19, 0x1a, 0x1c, 0x1f,
  0x20-0x24, 0x2a, 0x2e, 0x30-0x33, 0x71, 0x73, 0x76, 0x77, 0x7a-0x7c, 0x7e.
- Person handlers ours: 3, 0x11 IdleForInput, 0x1d, 0x1e selector 0, 0x25 (`src/simantics/PrimPerson*`).
- String-token expansion `cTSObject::vf262` 0x535130 (`$Local1`, `$Neighbor`, ... in dialog and action texts) and its marker finder FindToken 0x534d90:
  ours, see "Lane AE" below.

## Left

- Object opcode 0x01 GenericSimCall at 0x58bc50: every case value is ported and the function is hooked (lane Z2, `reimplemented`),
  see "GenericSimCall (0x01)" below. The dispatch table still needs `h[0x01]` pointed at `PrimGscObject::GenericSimCall` and the
  trace suite has to promote it.
- The shared animate/look-at/light case (0x69-0x6c, 0x6e, 0x6f) forwards to slot 246 of another
  object: those implementations are elsewhere (not yet located).
- Original callees of the person handlers (lane Y's `original_calls`: 0x515940, 0x5155b0, 0x516c40,
  0x516160, 0x5150d0, 0x515270, 0x4529c0, 0x5248f0, 0x525380, 0x512c30, 0x44f510/0x44f540, 0x451060,
  0x451f00, 0x5120c0, 0x5205c0, 0x523da0, 0x1d49e0, 0x520360, 0x50da10) and of Snap (0x5a6780 snap
  worker 1.7 KB, 0x7dccd0, 0x1a6c40, 0x7dd0d0, 0x7f02f0, 0x7f04e0, 0x7f0ca0, 0x7f0c00).
- The interpreter loop and cTSTreeSim/cTSTreeStack/cTSTreeStackElem are done (lanes AB and AC, below): the interpreter
  reaches no original code any more (the record/replay table and the cTSObject glue were lane AC's).
- Trace coverage the current scenarios lack: 0x0d, 0x77, 0x7b, ResolveEntityId (never reached in
  lot-simtrace); 0x73 beyond its early return (needs the debug console); Snap's modes 0-4 and failure
  branches; IdleForInput's queued-interaction paths. Writing scenarios for these is part of the work.

## Conventions

- Handlers are `__thiscall (frame, param)`, ret 8, returning the next-node code in eax (0 false,
  1 true, 2 yield, 3). Errors are `throw static_cast<short>(code)`.
- Param bytes are read directly through `PrimParamView` (the game's per-field accessors are plain
  field reads; lanes W and X list them). All `*Param` classes share one 0x18-byte layout.
- Operands go through the object's secondary vtable slot 7 (7 stack args, value in ax), which our
  dispatch now routes to `SimOperandSource::Read` / `PersonOperandSource::Read`.
- Reproduced original bugs are marked `// ORIGINAL-BUG:` (several missing null checks in 0x33, 0x73,
  IdleForInput; 0x33 mode 1 calls two inventory slots with too few arguments).

## Pitfalls

- The decompiler misattributes pushes around nested calls (e.g. `push 0; push 0; push 1` before a
  slot-63 call belong to the next call). Check every call's arity against `ret N` / stack balance.
- Function boundaries: large switch functions may be cut at the jump (0x01). Compare the size in
  db/ against the jump table targets before planning.
- Harness: originals that read a cached singleton global fault (null in the harness); redirect the
  getter in the test, and exclude such opcodes from the dispatch mapping test with a reason.
- Python edits: keep LF or CRLF as the file has it (`newline=''`); text mode broke mutate.py once.

## GenericSimCall (0x01), handler 0x58bc50 (lanes Z and Z2, 2026-10-13)

Code: `src/simantics/PrimGenericSimCall.h` (class `GenericSimCall`: the object, frame, param and the four prologue results; one
member per case), `PrimGenericSimCall.cpp` (prologue and shared helpers), `PrimGenericSimCallSwitch.cpp` (the switch), `...A..F.cpp`
(the cases, grouped by what they touch), `...Message.h` / `...Math.h` (helpers). Lane Z left 16 cases throwing `GscUnportedCase`;
lane Z2 ported them and removed it (see "Lane Z2" below). Status entry: db/status/SimAnticsPrimsGenericSimCall.jsonl.

Shape of the original: unoptimised, statement-at-a-time code (every temporary goes through a stack slot, every `Arg(i)` is a fresh
vtable call); one `_chkstk` frame of 0x1904 bytes; an EH frame with no try block (EHs), so unwinding only runs the holders'
destructors. Prologue: `this->[0x40]` (the context) slots 9, 10, 26, 24 are called in this order and kept (`mL2c`, `mL24`, `mL1c`,
`mL18c`); ebp-0x18 holds the result (starts 1; a case may store 0/2 or `jmp 0x5986e2` with its own eax). The switch value is the word
at param +4 (through 0x141120 and 0x18ea60), sign-extended, unsigned-compared with 0x54; 7, 8, 9, 15, 16 and everything above share
the default body (0x5986b8: always throws 0x2a). Cases 1/3 and 26/80 have identical bodies (26/80 is one body; 1 and 3 are two copies).

Jump table 0x5986f8 (`case:body RVA/bytes`, `n(=m)` shares case m's body; default 0x5986b8; common exit 0x5986df):
  0:591768/678 1:58bd82/24 2:58bdb2/500 3:58bd9a/24 4:58bfa6/2803 5:58cf99/213 6:58ca99/1280 10:58d06e/54
  11:58d0a4/54 12:58d0da/198 13:58d1a0/132 14:58d224/95 17:58d36b/195 18:58d283/232 19:58d42e/707 20:58d6f1/590
  21:58d93f/281 22:58da58/283 23:58db73/281 24:58dc8c/406 25:590e9b/394 26:591025/246 27:59111b/228 28:5911ff/652
  29:58e6b8/866 30:58edf8/406 31:58ea1a/990 32:58de22/2198 33:591a0e/112 34:591a7e/426 35:591c28/227 36:591d0b/181
  37:591dc0/323 38:592525/157 39:591f03/1570 40:5925c2/525 41:58f555/583 42:58fe19/664 43:5900b1/3562 44:5927cf/363
  45:59293a/1140 46:58f79c/1205 47:58fc51/456 48:592dae/654 49:59303c/402 50:5931ce/1273 51:5936c7/306 52:5937f9/1635
  53:58ef8e/1479 54:593e5c/263 55:593f63/263 56:59406a/239 57:594159/221 58:594236/387 59:5943b9/2022 60:594b9f/2798
  61:59568d/1184 62:59600e/579 63:596251/67 64:596294/214 65:59636a/22 66:596380/565 67:5965b5/520 68:5967bd/256
  69:5968bd/18 70:596a6e/2854 71:597594/277 72:59148b/589 73:5916d8/144 74:5976a9/545 75:5978ca/651 76:597b55/1047
  77:5968cf/18 78:5968e1/397 79:597f6c/157 80(=26) 81:598009/1711 82:595e48/454 83:595c7b/461 84:595b2d/334

Ported: all 80 case values (lane Z 64, lane Z2 the 16 largest: 4, 6, 29, 31, 32, 39, 43, 46, 50, 52, 53, 59, 60, 61, 70, 81).

Original callees the ported cases use (`OriginalFunction`): 0x57ee10 (cdecl, two sign-extended words, al: attribute match; cases 17,
19, 20, 26, 80), 0x211da3 (cdecl getter; 63), 0x57d860 (thiscall, one arg, ret 4: sets/clears object flags; 69, 77), 0x9c5a89 (cdecl:
the message server; 0, 28, 37, 40, 44, 45, 51, 72), 0x7e8c60 (cdecl, 7 args: object placement; 49, 68), 0x57c6d0 and 0x1d20f0 (a list
local's constructor/destructor, unused; 49), 0x4f8eb0 (cdecl: parse a GUID text; 41), 0x54b2d0 (cdecl, al; 42). Everything else is ours
or inlined (0x57c700 is a 4-dword constructor, 0x1c033d the message constructor, 0x57d6d0 the rectangle centre, 0x57cc80/0x57c290/0x57c2f0
and friends the holders).

Facts for the next lane (confirmed = read from the disassembly, nothing run):
- `this` slot 19 (0x530c10) reads argument word i (i < 8) from the array at this+0x96; slot 20 (0x53dbe0) stores it. The cases read
  their operands only through these two.
- The context (`this+0x40`) slots: 3 (a small sink object: slots 16, 20, 24, 25, 44), 4 (a per-id store: 17/19 read, 50/51 write),
  6 (a lookup list: 13, 57), 7 (a list walked with slots 19/20), 8 (slot 9 = lookup by id), 9 (entries by id, slot 11), 10 (people by
  id, slot 16 = (id, 1)), 23 (a holder: slot 24 al, slot 6), 26 (the object table: slot 29 finds an object by id; slot 39), 29.
- The frame's slot 12 is the stack object's id word, so `StackObject()` = table(slot 29)(frame.slot12()), throwing 0xa when absent.
- Messages: 0x9c5a89 is the message server; cases build cRZMessage2Standard objects (0x2c bytes, ctor inlined) and post them with slot 3
  or slot 4 (message, 0). Slots 11 / 12 of the message both store their argument (0x1c0874), so 28 and 72 store *addresses of
  locals* in the message (ORIGINAL-BUG candidate; kept as is).
- Interface ids: 0x5a69d3d5 (QueryInterface on the object itself, throws 0x1c when it fails), (0xfa1c39f7, 0xfa1c39ed) through slot 9
  of the object (a virtual-base holder), 0x1a34f3f4 through that holder's virtual base (vbptr at +4, entry 1 = displacement from +4).
- Cases 62 and 66 turn floats into ints with the 1.5*2^23 trick (add 12582912.0f, subtract the bits 0x4b400000): `gscmath::RoundViaMagic`.
  Float constants: 0xda74e8 = 0.01f, 0xda20dc = 0.001f.

Traps and ORIGINAL-BUG candidates:
- **Cases 29 and 31 (resolved, lane Z2): no stack garbage.** The 4-dword key constructor 0x57c700 (`ret 0x10`) is called with
  `push 0; push 1; call vf11; push eax; push 0xac598eac`; slot 11 of the graph object (and of the attribute-key holders in
  59, 60, 61, 32, 70) takes NO arguments, so the first two pushes belong to the constructor: the keys are
  {0xac598eac, slot11(), 1, 0} (case 29) and {0x53545223 'STR#', slot11(), 0x85, 0} (case 31). Every other case with this
  pattern agrees (case 31's 0x85 is the STR# instance), and `ret 0x10` with four pushes balances. This is the decompiler pitfall
  of docs "a push before call [reg+N] belongs to the next call", not an original bug.
- The container helpers of the unoptimised code are small and now inlined as std types: 0x57c3f0 / 0x1d20f0 / 0x22ea36 are a
  `std::vector` of 16-byte keys (default constructor, destructor), 0x288e80 a `std::vector<int16_t>`, 0x257830 (-> 0x26b820) a
  `std::vector` of rows of ten reference-counted pointers (`gscmisc::RefRow`: released from the last pointer to the first),
  0x57c230 / 0x5a9970 / 0x5a9c60 / 0x57cce0 / 0x57cda0 / 0x57cd80 / 0x57ce30 / 0x57cbb0 / 0x57cc60 / 0x57cc20 plain iterator
  steps (begin, end, deref, advance, compare, element address), 0x57c2f0 / 0x57ca80 / 0x4365a0 / 0x142080 / 0x57cee0 / 0x1dae60 /
  0x57cf70 the reference holder (`gscref::PlainRef`: AddRef on construct and assign, Release on clear), 0x57c290 / 0x2296b4 /
  0x258c70 / 0x57cf20 / 0x210cfc / 0x1fcd10 its virtual-base twin (`gscref::VBaseRef`), 0x2cbb50 / 0x57cae0 a pair of references
  (`gscmisc::HandlePair`).
- Case 47 AddRefs the virtual-base-queried object (slot 1) and then releases the holder through the virtual base: a net +1 reference
  per call unless the slots are distinct (reproduced as is).
- Case 0's flag test `if (slot6 != 0) { if (slot6 == 0) flags |= 4; }` asks twice and can only add the bit if the answer changes.
- Argument words are re-read by calling slot 19 again wherever the original does; `cwde` (sign extension) follows most of them, a
  few use `movzx`: copy the width from the disassembly, not from the name.
- Reading a case: every `mov [ebp-X], reg` / `mov reg, [ebp-X]` pair is a temporary; a `push` run before a `call [reg+N]` belongs
  to that call unless an inner call sits between (then the inner call's arguments are the *last* pushes). Check `add esp, N` after
  direct calls (cdecl) and the callee's `ret N`.

### Lane Z2: the 16 large cases (2026-10-13)

Files: `PrimGenericSimCallG.cpp` (29, 31, 32, 6, 61, 50, 39, 46, 53), `...H.cpp` (59, 60, 4), `...I.cpp` (81), `...K.cpp` (70),
`...L.cpp` (52, 43), headers `...Refs.h` (holders, loader, key service, small pure helpers moved out of D), `...Misc.h` (row/pair
holders, GUID test, scaled distance, float sqrt), `...OriginalsB.h` (more original wrappers, defined in PrimGenericSimCall.cpp so the
status entry can declare them all). Hook table `src/hook/tables/SimAnticsPrimsGenericSimCall.cpp`, status entry in
`db/status/SimAnticsPrimsGenericSimCall.jsonl` (`reimplemented`, `original_calls` 20). Method facts: `db/methods/SimAnticsGenericSimCall.jsonl`
(interfaces GscFrame, GscContext, GscGate, GscPeopleTable, GscEntryTable, GscObjectTable, GscObjectDefTable, cITSPersistSystem; the
new cases call through them, the older ones still use raw slots).

What the cases do (names from behaviour; the only community name the binary gives is 61):
- 61: `kAddExternalOutfitToFamilyClothingBin` (the game's own log text at 0xdd7be0 names it).
- 59 and 60: the sim's outfit change: 59 is the failed-plastic-surgery pick ("plasticsurgery_fail" table at 0xdd7bc8, a random row,
  key text "%d:%d:%d:"), 60 applies an outfit GUID (from a string-table text like 46/53, or from the picker object's entry when the
  table argument is 0); both end in `NotifyAppearanceChange` (tag service 0xb38ea0 slot 3 flag 0x1f, then the component holder).
- 46 and 53: read a GUID text from the string tables (table = argument 0, entry = argument 1 + 1; the group comes from the object's
  type, its owner chain or 0x7fd46cd0) and hand the parsed 16 bytes to the stack object's component interface (46: this object's).
- 31: preloads the models listed in an object's STR# 0x85 (adds "_cres" when missing, type 0xe519c933, 60 s hold).
- 32: counts (argument 3: 0 category/age mask of an entry, -1 family keys of the persist system, else a range test on the object's
  property resource); the result goes to argument 1. 29: repeats (resume state = repeats + 100) applying a property set through the
  tag service. 4: interaction start/yield with the resume state keeping the record id. 6, 50, 39, 52, 43, 70, 81: see the comments above
  each member (43 = can the object stand where it is: footprint interface, distances to other objects, blocked-position tests,
  placement worker mode 5; 52 = nearer of the two tiles in front of an object; 70 = a list pass over a sim's belongings).
- Pure helpers ported with difftests (`tests/simantics_prims_gsc_misc.cpp`, 5 of 5, 8 of 9 mutants killed, the survivor is equivalent):
  0x23f55f (category bit table), 0x54d830 (family key test), 0x4f5de0 (GUID compare), 0x57edb0 (scaled distance), 0x5a9eb0 (float
  sqrt). Ported inline without a test (tiny): 0x54a380 (slot 11 of the cached slot-23 object), 0x549fb0 / 0x54ac40 (person / object by
  id through the singleton), 0x54b290 (marked object), 0x504cb0 (null GUID test), 0x57c740/0x350d80/0x40be10 (3-float and box init/copy).
- New original callees: 0x1d0e90 (string-table loader constructor), 0x4f8e50 (the null GUID static), 0x212e61 (tile service),
  0x7dccd0 / 0x1a6c40 (notch quaternion, rotate), 0x7eed90 / 0x7eec00 (tiles of a box), 0x7deff0 (object on a tile), 0x7e7e00
  (position blocked, 1493 B), 0x7e8c60 with mode 5, 0x5a9de0 / 0x5a9a90 (sine, cosine wrappers; Snap and 0x17 use them too).

Facts for the next lane (confirmed = read from the disassembly, nothing run):
- The persist system's resource interface (the cached 0xb390c0 object, `cITSPersistSystem` at +0xa8): slot 5 = GetResource(key, type
  word, &out, 0, 0) (a thunk to the base class slot 3); slot 6 queue a resource load (key, 0, ms, 0, 1); slot 34 (ret 0xc) =
  (key, interface id, &out); slot 36 lists the keys of one type in one group into a `std::vector<Key16>`; its slot 3 returns the primary
  object whose slot 34 takes (key, &out). Resource keys are {type, group, instance, instance2}; 0xac598eac / 0xb0858c5f is the family
  of property sets of cases 29, 32, 61, 76.
- The frame's slots 18 / 19 are a resume state (0 on the first visit): cases 4 and 29 keep a counter or an id (+100) there.
- The object's component interface asked through slot 9 with (0xfa1c39f7, 0xfa1c39ed) is asked again with (0xfa1c39f7, 0x1a34f3f4)
  in 59/60/70 (the second id names the virtual-base interface directly).
- 0x1b8d5c is `cRZRandom::RandomUint32Uniform(n)`: slot 55 of the owner at this+0x48 returns the random source (case 59).
- Traps seen: `this+0x240` (outfit owner: slot 65 gates cases 59 and 60) and `this+0x48` (a log object, slot 28 takes a text) are
  fields of the object; in case 4 and 81 the row/entry index is used without a bounds check (kept).

Case 43 fix (lane Z3, 2026-10-13; the hook and the dispatch were NOT changed, the main session re-wires and runs it in game): the
bug that broke lot-simtrace-108 was three wrong things in `Case43`, found by reading the disassembly again and then proven with
`tests/simantics_prims_gsc_case43.cpp` (a recording-fake world for the whole 0x58bc50, case selector 43; 6000 worlds, 16 of 16
mutants killed, reusable as a template for the other cases: fakes log (object, slot, args) and count AddRef/Release, the world-dependent
callees 0x7e7e00 and 0x7e8c60 are redirected to logging stand-ins that also log the memory they are handed):
  - slots 21 (kind), 48 and 49 (door-like) are slots of the attribute interface itself (`[ebp-0x28]`), not of its owner (the vf8
    result); ours asked the owner, whose slots 48/49/21 are other methods;
  - the placement worker 0x7e8c60 takes (object, position block filled by owner slot 42, address of the direction handle from owner
    slot 43, 0, 0, mode, 0): ours had the second and third swapped, so the worker saw an address of a stack integer as a position and
    the position block as a handle (the likely source of the heap damage seen in cTSPerson::vf359);
  - call order: both owners (the other object's, then ours) are fetched before either one is asked for its cell.
  Lesson for the other cases: when a case calls a slot, check which object it is called on (`[ebp-0x28]`-style holder = the
  interface, `call [x+0x20]` result = its owner) and the order of evaluation; none of the other cases has a whole-function difftest yet.

### Lane Z4: whole-case difftests for every case value (2026-10-13)

Every case value now has a difftest against 0x58bc50 (only 69 and 77, one call to 0x57d860 each, were read instead). Files:
`tests/simantics_gsc_world.h` (the reusable world), then `simantics_gsc_case04/06/29/32/39/46/49/50/52/59/60/61/70/81/82.cpp`,
`simantics_gsc_attr.cpp` (17, 19, 20, 26, 80), `simantics_gsc_small_a.cpp` (the short A/B/E cases), `simantics_gsc_small_b.cpp` (messages,
holders, lookups, the per-person store) and `simantics_gsc_default.cpp` (the default body); lane Z3's `..._case43.cpp` is unchanged.
Each test ran 4,000-12,000 seeded worlds, 25% of them with a `short` thrown out of the Nth fake call (so the unwinding is compared too),
and 3-16 hand-picked mutants per file were all killed (a few survivors turned out equivalent or were fixed in the world).

How the world works (`gscw::`): a test declares fake types (name, instance count, and per virtual slot the argument words, e.g. `"VVO"`
= value, value, out-pointer, and the return kind, e.g. `"o:Person?"`, `"h{0,1,5}"`, `"b"`) and the header builds a machine-code thunk per
slot, so the callee pops exactly the declared words like the original's callees; a slot nobody declared is a trap that logs and throws, so
a call on a wrong receiver shows up. Answers are stable per (object, slot, first argument) and come from the seed; hooks (`Slot::hook`)
produce the rest (a vector filled by the fake, a list walked by successive calls). The log has (object, slot, arguments) of every call
in order; the result or thrown code and every instance's reference count are compared too. World-dependent original callees are
redirected with `CodePatch` (0x7e8c60, 0x7deff0, 0x57ee10, 0x1d0e90, 0x9c5a89, 0x1be3b0) and the cached service globals in the image
point at fake instances; the COM director singleton (0x10c9390) gets a fake vtable so 0x1ae18d and ours reach the same framework fake;
the game allocator global (0x10c95d4, guard 0x10c95d8 = INT_MIN) is a quiet fake that frees the vectors the fakes fill. Messages use the
fake type `Msg` copied into the game's message vtable (`MessageSupport`). `GSCW_PROGRESS=1` prints every call, `GSCW_ONLY=<seed>` runs one
world. Pitfalls met: a vtable slot of a fake past the table size reads garbage (kSlots is 400 now); getters must answer the same twice
(an iterator needs a hook that counts); a Release must never throw during the test's injected throw; out-of-range indexes the
original does not check (case 81 rows) must stay inside the fake's data.

Divergences found (all fixed in this lane; the hook and the dispatch are unchanged):
- 60: the picker's slot 4 takes (selector, address of the holder) and the attribute interface's slot 57 takes nothing (ours passed the
  holder to slot 57 and only the selector to the picker); the temporary pair is released before the text is read; the pair assigned is the
  pair the slot returns, not the one passed in.
- 70: the head's "refused" test is `list->slot10()->slot10()` (ours had one level more and would have dereferenced a flag).
- 59 and 81: the vector destructor of the rows releases nine references, ours ten (the tenth word is not a reference; `RefRow`).
- 31, 61, 82, 83, 84: the argument words were read in C++'s unspecified argument order (MSVC: right to left), the original reads them in
  source order (0 then 1; 3,2 then 5,4 then 7,6). Any new case must read arguments in separate statements.
- 67, 78, 83, 84: the branch result is the callee's answer (1 for a nonzero low byte, else 0); ours dropped it and always returned 1.
  Check every case for `res=` stores in the original (`mov dword ptr [ebp-0x18], X`), not only the exit value.
- 76: ours stored the reference into the holder and then called AddRef; an AddRef that throws left a holder to release (the original's
  holder constructor takes the reference first).
Original bugs reproduced (the worlds count them as "both crashed"): case 4 and 70 dereference a null entry the table did not find; case 31
dereferences the table when the director cannot make one; cases 24 and 30 call a slot on the second interface without checking it; case 81
reads rows[index] with no bounds check.

Done (main session, 2026-10-13): merged, all three scenarios PASS 3/3, 0x58bc50 `verified` on these difftests; its full extent is in
db/missed-functions.jsonl and the annotated Ghidra copy decompiles it whole.


## Lane AA: 0x6d, 0x70

Object opcodes 0x70 Effect (0x5805c0, real size 8,635 B) and 0x6d MaterialChange (0x5827e0, 11,686 B) are ported
(`src/simantics/PrimAA70.cpp`, `PrimAA6D.cpp`, shared helpers `PrimAACommon.*`), hooked and `verified` by recording-fake
differential tests (`tests/simantics_prims_aa70.cpp`, `..._aa6d.cpp`, framework `tests/simantics_prims_aa.h`, 20,000
worlds each, 23 + 27 mutants killed). The dispatch still wires the original wrappers for both: `DefaultPrimHandlers`
needs `PrimAAObject::Prim70` / `Prim6D`.

- Both handlers are long chains of virtual calls on objects reached from the context (slots 10, 24, 26), the frame
  (20 -> 38, 12, 18, 19) and cached services. Shapes that recur: the "component" holder (object slot 9 with the
  identifiers 0xfa1c39f7 / 0xfa1c39ed and an output holder with a virtual base), the string-table loader (0x1d0df0, group
  from the language entry's slot 11 or 0x7fd46cd0), reference holders released through slot 2, and two handle tags
  (`Tag`, the 0xae8260 family with the service 0xae8750; `Tag2`, the 0xae8820 family with the verified
  `GetCachedQueriedObject`) whose constructor takes a reference and destructor gives it back.
- Cached services behind getters: `GetUIServiceManager` 0x20e031 (ours; slot 4 the dialog service, slot 7 its panel object);
  still original calls: 0x20e006 (UI service: slots 6/7 return handles), 0x20df26 (file/material service), 0x20deb5,
  0x211da3 (wall-art/station service), 0xb3c1d0 (a scene component's effect manager, created on demand), 0xae7340 (string
  key parser), 0xaece50, 0x54a410, 0xb394b0 (option mask bit).
- The game's vector shapes appear (`ShortVec`: 16-bit values; `AttrVec`: 0x14-byte records; first/last/end, elements from
  the allocator service slots 3 and 4): `AllocateThroughAllocatorService` is the allocation twin of the verified
  `FreeThroughAllocatorService`.
- A recording-fake world for big handlers (reusable): `tests/simantics_prims_aa.h` describes each fake slot by its
  arguments (one character each: value, string, out string, out pointer, key, vector by value ...), logs by content so
  stack pointers never reach the trace, scripts returns per (object, slot) and per output argument, injects an exception
  at the Nth call (checks the unwinding releases), counts which (role.slot) events the worlds reach, and traps unscripted
  slots. Original callees are redirected in the image (`Redirect`) or served through their cache globals (`GlobalCell`),
  and real objects' vtable entries (cRZFile Open/SetPath, property set SetProperty) can be replaced (`VtPatch`).
  Pitfalls it exposed: a thunk with the wrong argument count corrupts the stack (fast-fail 0xc0000409, no output); the
  harness has no game TLS, so original code that reads the thread epoch (allocator helpers, the director getter) needs
  its redirect or the cell set (`0x10df814` = our `_tls_index`).
- Bugs the tests found in the first port: flag tests on bits 8..13 of the word at +0xe (a byte read lost them), a
  QueryInterface result not released when an error leaves its block (an owner that was a raw pointer), destructors that
  call virtual slots must be `noexcept(false)` (the original lets exceptions out of them).
- Decompiler pitfalls seen again: pushes before `call 0x1d0df0` and slot-11 calls are the loader's own arguments (slot 11
  takes none); `1acd4f` is `c_str()` with `this` in ecx, a preceding `push` belongs to the outer call; small displacements
  print as decimal in the disassembly (`[edx + 8]`).
- Original quirks kept: the QueryInterface result in 0x70's slot-104 path and the shader interface in 0x6d's material
  build are used unchecked (marked `ORIGINAL-BUG`), `0xb3c1d0` is called with a null component when slot 9 finds nothing.



## Lane AB: the interpreter (cTSTreeSim, cTSTreeStack, cTSTreeStackElem)

Code: `src/simantics/TreeSim.h` (the sim: `TreeSim.cpp` small slots, `TreeSimStep.cpp` the step, `TreeSimRun.cpp` push and
run, `TreeSimLife.cpp` constructor and destructors, `TreeSimRunNode.cpp` cTSObject::vf246; record/replay stays original, called from `TreeSimStep.cpp`), `TreeStack.*`,
`TreeFrame.*`, `SimTraceLog.*` (the trace log functions the interpreter calls), `TreeHeld.h` (reference holder),
`TreeSimInternal.h` (aliases for the generated interfaces). Method facts: `db/methods/SimAnticsTreeSim*.jsonl`
(interfaces cTSTreeSim, cTSTreeStack, cTSTreeStackElem, cTSBehaviorNode/Tree slots, TreeOwner, TreeIn/OutStream ...).
Hooks: `src/hook/tables/SimAnticsTreeSim.cpp`. Status: `db/status/SimAnticsTreeSim.jsonl`.

Objects (RVAs 1.18.0.187):
- `cTSTreeSim` (0x70 bytes) is the sim subobject at object + 4 of every cTSObject/cTSPerson (so its `this` is object + 4; the
  object's own fields +0x2c8 etc. are `this + 0x2c4`). Layout in the header: step counter +0xc (limit: global 0x1016914,
  100000, or 300000 when the context's gate option 0x33 bit 0 is set), the stack at +0x18, last jump target +0x28, last
  branch +0x2c, default argument block +0x30, error code +0x34, result +0x36, call depth +0x38, services +0x3c (context),
  +0x40 (debug), +0x44 (service C), +0x48 (the context's gate), replay hash map +0x4c, record/replay switch +0x6c (this is
  object + 0x70, the byte person Prim03 sets while it runs: replay is live during person actions).
- `cTSTreeStack` (0x10): vtable + `std::vector<TreeFrameRef>`. The elements are smart pointers (copy adds a reference,
  destroy releases): a reallocating push copies every element and releases the old ones, call for call, and the code
  reproduces that by using the same element type. Frames are pool blocks (allocator 0x1016994, 0x3c bytes).
- `cTSTreeStackElem` (0x3c): see `TreeFrame.h` for the fields. Slot 41 returns `this` (Self); the interpreter calls it on
  every frame it takes from the stack.

Interpreter step, `DoNodeAction` (the community name; slot 13, 0x5762d0): result 0 keep going, 1 the stack is down to its last
frame, 2 yield. Frame without owner/null: pops (needs >= 2 frames, else throws short 0x3e9); paused frame: ResumeFrame; node
index 0xfffd/0xfffe: the tree returned true/false, back to the caller frame, which jumps to the node's true/false target (the
caller's tree id lookup, the empty-tree case, the 0xfffc "no target" marker throwing 0x44c); node flag (bit 15 of the opcode
word, a breakpoint): ResumeFrame with the node; otherwise step counter and limit check (0x44d), then the node runs: opcodes
below 0x100 through slot 6 (`RunNode`, cTSObject::vf246 0x53e560), opcodes from 0x100 are a call of the tree
of that id: arguments built by one of three modes chosen by byte 0x10 of the node's parameter block (bit 0: operand
descriptors read through slot 7, bit 1: the caller frame's own arguments, else the parameter bytes +4 as the argument array),
only for tree formats >= 0x8003; then PushTree. Error codes thrown as 16-bit values: 0x11 unknown tree, 0x3e8 push failed,
0x3e9 stack too small, 0x44c bad target, 0x44d step limit, 0x44e no owner, 0x44f unknown current tree, 0x450 missing node
or called tree, 0x451 yielded in a synchronous run, 0x452 stack too deep; a missing top frame throws the 32-bit
`cTSTreeStack::kStackErrorNoFrame` (0x3ea).
`CallTree` (slot 15) runs a tree to completion above a dummy bottom frame (tree id -1), saving and restoring the step counter,
call depth, run flag byte 0x1016910 and the gate's run state; an error stores the code, tells the object (slot 8) and, for an
outermost run with service C enabled, cancels the object (slot 237) when its flags say so. `RunToCompletion` (slot 36) steps
until a step reports 1 or 2 (an error is caught and still returns true). `PushTree` (slot 12) takes a frame from the stack's
NewFrame, sets owner, tree id, inherited words and arguments, and pushes it.

Reproduced original quirks (marked ORIGINAL-BUG in the code): PushTree dereferences the context's object table without a null
test and the top frame without an empty-stack test (a null owner argument); StartTree (slot 11) passes an 8-byte argument block, so
PushTree reads garbage after the fourth argument word of a tree with more than four arguments (ours reads zeros, the one
unreproducible difference, in no test); GetArg/GetLocal/SetArg only test the upper bound.

Facts for the next lane: the record/replay table (hash map at sim + 0x4c; 0x575ed0 Record, 0x576e70 Replay, with 0x575280
insert, 0x575000 / 0x574df0 / 0x575950 / 0x575580 / 0x5758c0 / 0x575860 row and node helpers, 0x5757a0 map destructor, 0x5787b0
clear) is the old MSVC hash_map: keys are 8 bytes, values a vector of 0x1c-byte rows {args vector, result, temps vector}.
`cTSObject::vf246` (slot 6 of the sim subobject: asks slot 38 (Edith) then slot 332, falls back to opcode 0x1c, and logs when
the gate's word 0x35 changed) is ported (`TreeSimRunNode.cpp`); still original are the record/replay functions and the map helpers, and the cTSObject glue vf4_15 (0x53d2d0, forwards to CallTree) and vf4_36 (0x5315a0, 337 bytes, ends a run).

Verification: differential tests with a fake world (recording objects behind every vtable the interpreter calls, real field layout
for the frames and the stack vector): `tests/simantics_treesim*.h/.cpp`, `simantics_treeframe.cpp`, `simantics_treestack.cpp`,
`simantics_treeio.h`, `simantics_pool.h` (a stand-in for the frame pool), `simantics_treesim_life.cpp`. The fakes are described in
`simantics_treesim.h`; the loop test runs 60,000 worlds plus 40,000 multi-step worlds with the replay table live.

Status: the lane's functions are `verified` in `db/status/SimAnticsTreeSim.jsonl` (difftest on the fake world plus chosen
mutants killed). The tests also record
the run flag at each step, the sim's error word when the error handler runs, and throw at any of the first 30 fake calls.
The in-game trace has to show: person actions through Prim03 (replay switch live) with trees flagged 8, tree calls in all
three argument modes, the CallTree error path with service C, the step-limit option 0x33, the edithConfigFlags
notification, the opcode 0x1c fallback of RunNode (no test reaches it), and the trace log switched on.

## Lane AC: the record/replay table and the cTSObject glue

Code: `src/simantics/TreeReplay.h/.cpp` (the table: `TreeReplayMap`, its `TreeReplayList`, nodes, rows, keys),
`TreeSimReplay.cpp` (`cTSTreeSim::RecordResult` 0x575ed0 and `ReplayResult` 0x576e70), `TreeSimObject.h/.cpp`
(`TreeSimObject::CallTree` = cTSObject::vf4_15 0x53d2d0, `RunToCompletion` = vf4_36 0x5315a0). Method facts:
`db/methods/SimAnticsTreeSimReplay.jsonl`. Tests: `tests/simantics_treesim_replay.cpp`, `simantics_treesim_object.cpp`.
The interpreter (lane AB's files included) now calls no original function.

Facts for the next lane:
- The table is an old MSVC `hash_map`: float max load at +0, a `std::list` at +4 (sentinel `{head, size}`; its destructor
  0x575860 takes the list at map + 4, not the map), bucket vector +0xc (two entries per bucket: first, last), mask +0x18,
  bucket count +0x1c. Nodes are 0x20 bytes: next, prev, 8-byte key, `vector<Row>`. Row (0x1c): args `vector<u16>`, result
  dword (1 true / 0 false), temps `vector<u16>` (the object's 8 argument words, empty unless the tree's cache mask is set).
- Key: `{owner->slot12(opcode), (int16)opcode << 16 | (int16)stackObjectId}`; hash is the sum of the two words. Tree flag 0x10
  drops the object id from the key. TreeOwner slot 12 (`GetTreeIdentity`, tentative) is not identified in the binary.
  The object-id half is sign-extended before the OR, so an id with bit 15 set turns on the whole upper half (kept).
- Insert grows the table when `(size + 1) / buckets > maxLoad`: new bucket count = max(8, ceil(size / load)), raised to
  8 x count below 512 buckets; Rehash picks the next power of two and re-links nodes so equal keys sit together. The
  bucket vector only grows (a smaller rehash resets all its entries and keeps its size).
- Interface 0x9b25d761, asked of the sim, has the object's `GetArgument/SetArgument` at slots 19/20.
- Replay reads the recorded temps unchecked: a row recorded without them (cache mask 0, or the query failed) and replayed
  with a mask crashes (ORIGINAL-BUG, untested). A frame without an owner is dereferenced too.
- cTSObject::vf4_36 passes object slot 343 a flag whose upper 24 bits are leftover register contents; the callee ignores it.
- STL instantiations the original has for these vectors (0x575000, 0x574df0, 0x575950, 0x575460, 0x5754f0, 0x575b00,
  0x4ebd10, 0x4dffe0, 0x4124c0) are made by our toolchain from `std::vector<TreeReplayRow>`; not hooked, not in
  `library-matches.jsonl` yet (a stlprobe probe for `vector<Row>` would identify them).
- In-game trace needed: replayable trees (flag 8) while a person action runs (switch +0x6c live), including a replay hit.


## Lane AD: the person's interaction bookkeeping (queues, check-tree runner)

Why this group: the person handlers' leftover original calls (IdleForInput, opcode 3, opcode 0x1e selector 0, opcode 0x0d) fell into
two clusters. The interaction-queue cluster (0x512c30 / 0x5120c0 / 0x5205c0 / 0x520360 / 0x523da0 / 0x520e40 / 0x5208a0, the
`cEdithObjectTestSim` check-tree runner, the deque helpers) was called by IdleForInput (13 original calls), by opcode 0x1e and
by opcode 0x0d, and every function reaches only vtables, so it could be finished completely. The other cluster, opcode 3's
0x515940 / 0x5155b0 / 0x516c40 / 0x516160 / 0x5150d0 / 0x515270 (6.1 KB, with 0x515c80 / 0x516e00 / 0x50f780 below it), is one
big family that calls each other and is left for a later lane.

Code (RVAs 1.18.0.187):
- `src/simantics/RefCountedDeque.*`: the game's `std::deque` of reference-counted pointers (the toolchain's `std::deque<void *>`
  has the same 0x14-byte layout): `PushBack` 0x1d49e0, `PopFront` 0x525380 (noexcept), `Clear` 0x1d48f0 (noexcept: releases
  back to front, frees blocks and map), `ThrowDequeRangeError` 0x5248f0. `At` is `std::deque::at` (0x524900 is library code,
  not hooked). The person's queues are `PrimPersonObject::QueueA()` (+0x594, the pending queue the idle poll pops), `QueueB()`
  (+0x5a8, the action queue) and `History()` (+0x5c8); the interaction holders are +0x5bc current, +0x5c0 previous, +0x5c4 selected.
- `src/simantics/PersonInteractions.cpp`: `ClearActionQueue` 0x512c30, `RejectInteraction` 0x5120c0, `PublishActionQueue` 0x520e40,
  `PublishPendingQueue` 0x5208a0, `SelectInteraction` 0x5205c0, `StartInteraction` 0x520360, `CountInteractionUse` 0x523da0 (the
  per-Sim use counter, capped at 100; opcode 0x1e inlines the same code), and `SetUiManager` 0x4529c0 (the global 0x10da968, the
  interaction whose check tree is running). What MakeActionString offers meanwhile: `ActionStringInteraction.*`
  (`SetCheckedInteractionParameters` 0x4529d0, `AddActionStringInteraction` 0x4526a0).
  Person Data field numbers they write are named in `PersonData.h`.
- `src/simantics/EdithObjectTestSim.*`: `cIEdithObjectTestSim` (IID `0xdc130260`, `cIGZUnknown` base) and real C++
  `cEdithObjectTestSim` (CLSID `0xdc130261`, vtable `0xdc8490`, 11 slots, `0x2c` bytes; converted to standalone shape in
  lane 261219w with compiler-emitted vtable, 0 shape findings, 0 unaccounted `slotaudit` slots, 0 `original_calls`,
  `cEdithObjectTestSimAdapters` for virtual hooks, and `REGISTER_VT_PAIRS` in `tests/simantics_edith_testsim.cpp`):
  COM factory `0x450a30`, ctor `0x44f510`, non-deleting dtor `0x44f540` (noexcept: restores the actor object's eight
  saved tree arguments), `QueryInterface` `0x451530` (slot 0), `AddRef` `0x148fb0` (slot 1, shared), `Release` `0x451970`
  (slot 2, cross-family folded — unhooked override), `Begin` `0x451060` (slot 3), `SetPerson` `0x4510b0` (slot 4),
  `SetObjectKey` `0x149c60` (slot 5, shared), `AppendInteractions` `0x44fb90` (slot 6), `SetEntryIndexes` `0x20daf0`
  (slot 7, shared), `AppendDebugInteractions` `0x44f8d0` (slot 8; `ORIGINAL-BUG`: flag `0x10` calls stale `cTSObject`
  slots 47/89/241), `RunCheckTree` `0x451f00` (slot 9, `ret 0x18`), deleting dtor `0x44f5b0` (slot 10). `TestSimScope`
  holds aligned storage with placement `new` / explicit destructor. `SimTraceLogInteractionCheck.cpp`: `0x526fc0` and
  `0x526b60`, the trace-log writers around a check tree. 18/18 mutants killed (`build/m261219w_final.log`).
- Method facts: `db/methods/SimAnticsPerson.jsonl` (cTSInteraction, InteractionTableEntry, cITSPerson, cTSObject additions, CheckRecorder,
  AttributeTable, SimRowTable). Hooks: `src/hook/tables/SimAnticsPersonInteractions.cpp`. Status: `db/status/SimAnticsPersonInteractions.jsonl`.

What the objects are (from the code, tentative names in the facts): a queue entry is a `cTSInteraction` (vtable 0xdc8324; word +0xc =
actor object id, +0xe = stack object id, +0x14 = index in the stack object's interaction list, flag dword +0x68). Its slot 16 is the
stack object (a cTSObject; the trace logs it as "Stack Object"), slot 17 the actor's `cITSPerson` interface (the one opcode 0x0d
calls its "caller interface"), slot 24 the tree table entry (check tree id in the entry's slot 78, age mask in slot 18). The
check-tree runner (`RunCheckTree`) is the TTAB "check" step: it clears four attributes of the actor's Sim object, ANDs the actor's age
mask (cITSPerson slot 52) with the entry's, applies the vetoes, and runs the check tree through the tree sim's `CallTree` (slot 15,
eight arguments: owner, stack object id, tree id, actor id, mode 2, the four tree arguments, 0, 0) unless the entry has no check tree.

Pitfalls found (carry them into the next lane):
- Call arity from the pushes is a trap: the decompiler and the earlier lanes attributed the pushes of a call to its neighbour. Count
  the stack with the callee's `ret N` (`tools/classinfo.py <class> --disasm <rva>`). Opcode 0x0d called `ownerObject->vf63()` with
  three arguments and the runner with three: the real call is `vf63()` with none and `RunCheckTree` with six
  (`notifier, 2, recorder, runTree, 0, 1`); it only worked because the extra pushes stay on the stack. Fixed in `PrimRPush.cpp`.
  IdleForInput still calls `cTSInteraction` slot 15 with three arguments although the slot takes none (the same trick, left alone:
  the three values are the trailing arguments of the slot-248 call that follows).
- The runner stores its verdict into the stack slot of its first argument (the interaction pointer), so the call that stores it
  passes the interaction's address with the low byte replaced by the verdict; the setter reads the byte only.
- 0x44f540, 0x525380 and 0x1d48f0 are `noexcept` frames (flags 5): a C++ exception leaving them terminates, so the tests keep fakes
  called inside them from throwing.
- Tests: `tests/simantics_person_world.h` is the shared fake world (6 interactions, 3 table entries, 3 stack objects, the actor with
  its Sim object and tree sim, settings, sink, recorder; heap deques reduced to their contents after each run by the `Queues`
  guard). The settings singleton (0x10cc288) and the trace log (0x10149e8) are set in the mapped image, which ours reads too.

Left: the opcode 0x03 family (0x515940, 0x5155b0, 0x516c40, 0x516160, 0x5150d0, 0x515270 and their callees 0x515c80, 0x516e00,
0x50f780, 0x50dca0, 0x50de10, 0x5109a0, 0x510aa0, 0x511880, 0x512860), the motive-vector insert 0x50da10 (Prim1D), and the cTSInteraction
slot meanings still named by number in `PersonInteractions.cpp` (slots 33, 47, 66, 68, 70).

## Lane AF: FindBestAction (opcode 0x03), the scoring and choosing part

The family behind `PrimPersonObject::Prim03` is the Sim's autonomy search. Names (community opcode map: 0x03 FindBestAction):
`BeginSearch` 0x515940 (clears the last search, snapshots the state), `GatherInteractions` 0x5155b0 (fills the pending list +0x840 through
`cEdithObjectTestSim` vf6), `ScorePending` 0x516c40, `CheckInteraction` 0x515c80, `ScoreInteraction` 0x516160, `ChooseAction` 0x5150d0,
`StartChosenAction` 0x515270. Prim03's loop runs `Gather` / `ScorePending` / `ScoreInteraction` over the reaction pairs / `ChooseAction`.

Done (ours, hooked, verified, in `db/status/SimAnticsAutonomy.jsonl`; tests `tests/simantics_autonomy_*.cpp`): `ChooseAction`, `StartChosenAction`,
`CheckInteraction`, `ScoreInteraction`, `ScorePending` (`src/simantics/FindBestAction*.cpp`), `SearchSnapshot::Assign` 0x4365d0, the qsort
comparators 0x512d70 / 0x512db0, `InteractionTreeHasFlags` 0x516e00, `GetStackObjectScoreFactor` 0x512860, `GetBconTable` / `GetBconValue`
0x54a770 / 0x54a6b0, the action-string flag 0x4529b0 / 0x452690, `cEdithObjectTestSim::SetPerson` 0x4510b0, `SimTraceLog::CloseSink` 0x526b40.

Data model (`FindBestAction.h`; the person's fields are named in `PrimPerson.h`): `ActionRecord` 0x58 (id, entry index, score, parameters,
eight tree arguments, name, "checked" byte, counted interaction), `ScoreRecord` 0x44 (how a score came about; two vectors), `RecentAction`
0x28 (the memory of started actions, sorted by expiry), `SearchSnapshot` 0x8c. Person vectors: candidates +0x2f8 (+ scores +0x314), rejected
+0x43c (+ scores +0x458, only while score recording is on), the actions to choose from +0x84c, recent actions +0x580. The sorts, vector growth
and copies the original has for these types (0x50f780 introsort family, 0x50dca0 / 0x50de10 / 0x50d6a0 inserts, 0x5109a0 / 0x510aa0 / 0x510920
copies, 0x511880 / 0x511820 destructors, 0x50fea0 move) are the toolchain's `std::sort` / `std::vector` of these types and are not
reimplemented or hooked. Allocators matter: the recent-action vector uses the game's allocator (RZMemory::Malloc / Free), the others operator new.

Pitfalls found:
- Stack arities again: Prim03 (lane Y) calls `GetPersonData(0x1f, 1, 1)` with three arguments and the kind list's slot 16 with one; the real
  arities are two and two (`GetKind(kind, 1)`): the extra `push 1` of the first belongs to the second call. `ScorePending` makes the calls
  with their own counts. `0x5150d0` calls the generator's `RandomUint32Uniform(limit)` with the limit pushed before `holder->GetRandom()`.
- Return registers: `InteractionTableEntry::GetEntryIndex` (slot 8) is compared as the whole eax with a sign-extended word; declared `u32`.
- Uninitialised bytes: the rejected `ActionRecord` `CheckInteraction` builds carries stack leftovers (+8..+0x27 except two floats, +0x50) in the
  original; ours are zero, the test compares the set fields only.
- Original bugs reproduced (unreached by the tests, the original crashes): `StartChosenAction` dereferences a missing stack object / owner /
  tracker; `ScoreInteraction` and `CountingObjectId` use the tracker interface of a primitive-forwarding object without a test.
- Harness: fake vtables have 256 slots; slots 280 / 366 (stack object owner, person factor) need a longer table of their own (see
  `tests/simantics_autonomy_start.cpp`, `..._scoreworld.h`). The image's game allocator must be constructed for tests that grow the recent-action
  vector (`GameAllocatorFixture`). `tests/simantics_autonomy_checkworld.h` / `..._scoreworld.h` are worlds over the lane AD person world in which
  the check step and the scoring run for real on both sides.

Full-suite note (2026-10-13, after merging main): `tools/difftest.ps1` with no filter shows 7 failures that are there without lane AF's tests too
(PrimR_Prim10, PrimS_Prim2A, PrimT_Prim71 fault in our code on a null object at offset 0xc, TreeSim_ReplayMapFree, WinMainInfra_SendAnalyticsEvent,
simantics_gsc_small_b45 / b51; each passes alone), and 4 more `simantics_gsc_small_b37 / b40 / b44 / b72` ("ours crashed, the original did not") only when
the `simantics_autonomy_*` tests run before them; those pass alone too. The autonomy tests restore every game global they touch (`AutonomyGlobals`)
and use the image's global allocator only when it is unconstructed, so the likely cause is heap contents left behind (uninitialised reads in the gsc
replacement), not state; the next session should look at it with the gsc lane.

`BeginSearch` 0x515940 (with `std::sort` of the recent actions, descending expiry) and `SimTraceLog::LogSearchStart` 0x5273b0 are ours as well
(`FindBestActionBegin.cpp`, `SimTraceLogChecktree.cpp`; the log's file class constructor 0x1b4dd2 is still an original call).

(Done since by lane AH, see below: the gather chain is ours and verified, Prim03 has no original calls; lane HH, 2026-10-18,
checked the status files and the sources and found nothing of this list left. The paragraph is kept as history.)
Left at the time (the rest of Prim03's original calls): the gather chain `GatherInteractions` 0x5155b0 with
`cEdithObjectTestSim` vf6 0x44fb90 -> 0x44fbc0 (959) / 0x44ff80 AppendInteractionsForMenu (1432) / 0x44f760 AddCheatInteraction / 0x4519c0 /
0x38f140 and the `unordered_map<uint32, uint32>` / list-range helpers it uses (0x3b1d10, 0x42d5f0, 0x15ac20, 0x1fcdb0, 0x195720, 0x1d57e0).
Then `Prim03` must call ours: its test stands the six helpers in with `CodePatch` in the mapped image, which cannot redirect a direct call, so it
needs the check / score world instead. Also still original: 0xb39490 (option mask, used by the score factor), 0x50da10 (motive vector insert,
Prim1D), and `PrimSText.cpp` still calls 0x4529b0 as an original.
In-game trace to check: FindBestAction with score recording off and on, a gathered interaction that needs its check run before scoring (tree
flags 2 / 4), a recent-action discount, a player-controlled and an NPC choice (the random rank), the minimum-score refusal in `StartChosenAction`.

## Lane AE: string-token expansion (cTSObject::vf262, 0x535130; 2026-10-13)

What it is: `cTSObject::vf262` (slot 262, 20,690 bytes, one body shared by cTSObject, cTSPerson and cEdithMTObject) replaces the
`$Token` markers of a text with names and values. `(this, cIGZString *text, int16 stackObjectId, cTSTreeStackElem *frame, int16
outPair[2], void **outPerson)`, `__thiscall`, `ret 0x14`. Callers: MakeActionString (Prim32, 0x59d740) and the dialog / notification
code (0x572720, 0x6159ce, 0x6db392, 0x6e52e6, 0x6e9607, 0x6f7422, 0x707ebb, 0x70f04d, 0x71a80b, 0x7c1824). It works on a copy of the
text: 50 stages in a fixed order, one per marker (`StringTokenExpander::Run` lists them), each finding every occurrence of its marker
with `FindToken` (0x534d90: case-insensitive, optional `:n` and `:n:m` suffixes, the numbers are indices of the frame's *locals*; only
`$NameParam` reads arguments) and replacing it. The search resumes one character after the occurrence's start, so a replacement that
contains a later marker is expanded too. The result is handed back with `text->Copy(work)` (cIGZString slot 17) at the end.

Code: `src/simantics/TokenExpander.h` (the class, the object layout, the constants), `TokenExpander.cpp` (entry, prologue, replace and
frame helpers), `TokenExpanderPeople.cpp` (token names, families, sims, neighborhoods, lots, full names), `TokenExpanderValues.cpp`
(numbers, times, object names), `TokenExpanderStrings.cpp` (string-table texts, days, wants and fears, group and property texts),
`TokenExpanderInline.h`, `TokenFinder.{h,cpp}`. Method facts: `db/methods/SimAnticsTokens.jsonl` (tentative names; the game's
objects behind them are described by what the stages do with them). Hooks: `src/hook/tables/SimAnticsTokens.cpp` (0x535130, 0x534d90,
0x20de26); `src/ts/cTSString.{h,cpp}` + `src/hook/tables/cTSString.cpp` (0x1d0fb0, 0x1d1000). Status: `db/status/SimAnticsTokens.jsonl`,
`db/status/cTSString.jsonl` (all `verified`).

Facts for the next lane:
- Prologue: the context (this+0x40) is asked for slots 9 (entry table), 10 (people table), 8 (neighborhood table), 24 (definition
  table) in this order; slot 6 (the lookup list) is asked afresh by the stages that need it, and a few stages ask slot 9 again instead
  of using the prologue's table ($LotNameLocal); reproduced call for call. `this+0x1c4` is the owner of the object table (a vector of
  object pointers at +0x1a24 / +0x1a28, id 1 = first); the table entry answers `GetResolvedObject` (slot 280, which returns itself).
- `$TokenName*` / `$TokenDesc*` (8 markers): the family markers use the token set's two accessors the other way round than the person
  markers (Counted with the slot the person's Singular uses); kept, marked in the code. The token set returns a pointer to a cell that
  holds a pointer to the reference holder of the token (`push [eax]` then 0x304910 reads the holder's first word).
- 0x20db44 / 0x20de26 are the language service's query with a second cache global (0x10cc2dc): the "name service" of the full-name
  tokens is the language service itself (`GetLanguage(0)` then slot 28 `FormatFullName`). 0x20de26 is now a `CachedServiceGetter`
  instantiation.
- A call like `push 0x2026960b; call [reg+0x2c]` followed by the string-table constructor means the slot takes no argument and the
  pushed constant is the constructor's last argument (the decompiler shows it as the slot's argument): the group getters
  `GetStringGroup`, `GetPrivateGroup`, `GetSemiGlobalGroup` take none.
- Original bugs reproduced (ORIGINAL-BUG comments, each a crash in the original that the difftest compares as "both crash" on
  `crashy` seeds): `$Attrib` / `$NameAttrib` without a frame or a stack object; `$CatalogLocal` / `$JobTitle` for an object without a
  record; `$TimeLocal` without a language; `$FearDescriptionLocal` / `$WantHelpTextLocal` / `$FearHelpTextLocal` for a null list
  element; a token set that yields a null token. `$TokenNameLocal` can never finish: it asks `this` for interface 0x5a69d3d5, throws
  0x1c when it *gets* one (the test is inverted), and otherwise asks the context for slot 6 and reads the dword at address 0.
- Error injection: a fake that throws mid-stage shows the unwinding rules: the token reference is released only once its AddRef
  returned (`HeldReference::AddRefAndHold` adds the reference before it takes it), the interface a QueryInterface produced is
  released while an error passes.

Still original code (listed in the status entry's `original_calls`): the property text formatter 0x5307b0 (the string-table loader
0x1d0e90 / TSStringLoad was lane AG's, see "Lane AG" below; 487 bytes: a switch on a property kind id that formats numbers through the language; called
only by the property markers).

Verification: `tests/simantics_token_expander.cpp` (6,000 seeded worlds on the recording fake world of `tests/simantics_gsc_world.h`:
a random text of the 50 markers, random options, error injection, crash comparison; the marker strings are built by the test because
the harness does not run the game's static initialisers: without them every marker is the empty string and the stages never end),
`tests/simantics_token_finder.cpp` (40,000 cases), `tests/ts_string.cpp`, `tests/cached_name_service.cpp`. Mutants: FindToken 10/10
killed; the expander 47 + 19 + 3 chosen mutants over every stage family (frame and object-table bounds, stage order, each stage's
slot, argument and formula, the unwinding order of the token reference, the error and crash paths), all killed except two equivalent
ones (the empty-name choice `last.empty() ? first : last` against its mirror differs only when both are empty; `elementMayBeMissing =
!fear` is the same value on every path that reads it); cTSString 6/6 (the seventh, a memset before `std::string()`, is equivalent: the
default constructor clears the whole buffer); the 0x20de26 getter 2/2 (ids swapped, release dropped; mutants of the shared template).
Two bugs the difftest and the mutation round found in the first version of the code: the crash of `$TokenNameLocal` happens after a call
to the context's slot 6 that was missing, and an error thrown by the token reference's AddRef must not release the reference.

## Lane AG: cTSString finished (the string-table loader; 2026-10-13)

Code: `src/ts/cTSString.{h,cpp}`, hooks `src/hook/tables/cTSString.cpp`, status `db/status/cTSString.jsonl`, test `tests/ts_string.cpp`
with the fake resource manager `tests/ts_string_fake.h`, method fact `db/methods/cTSString.jsonl`. All functions of the class and its
getter are `verified`: ConstructEmpty 0x1d0fb0, the loading constructors 0x1d0df0 (with a flags byte, ret 0x14) and 0x1d0e90 (without,
ret 0x10), the loader `Load` (TSStringLoad) 0x1d10d0, Assign 0x1d1000, slot 16 0x1d1050 (a jmp into cRZString::operator=, verified but not
hooked: hookspec refuses thunks), the deleting destructor 0x1d1060 (slot 33) and the resource manager getter 0x9c5b26 (a
`CachedServiceGetter<0x10f51a8, 0x056b906e, 0x656b8efc>`). The other 32 slots of vtable 0xda5128 are cRZString's, already verified.

What the loader does: the object is a cRZString plus the 16-byte resource key (type 0x2026960b, group, instance = table << 16 | entry, a
word that is always 0 at +0x2c), a "loaded" byte (+0x30) and the flags byte (+0x31, sign-extended when passed). `Load` asks the resource
manager (slot 3 of cIGZPersistResourceManager: `GetResource(key, 0x089b7dc8, &out, flags, 0)`) for the key as a cIGZString; when it is found
it copies the text (the resource's Strlen is asked before its Data) and replaces every bullet (U+2022, UTF-8 e2 80 a2) by a zero width space
(U+200B) through two function-local statics (0x10cc044 and 0x10cc068); the resource is released before a failed load clears the text. An error
while the resource is held releases it (RZAutoRef::ReleaseUnguarded: a throwing Release ends the process, in the original too); an error out
of `Load` inside a loading constructor destroys the string again.

Facts for the next lane:
- Callers: the `Loader` helpers in PrimSText, PrimT24, PrimX73, PrimAACommon (the template over the original callees is gone),
  PrimGenericSimCallRefs, PrimR and `StringTableText` of the token expander construct a `cTSString` directly. Nothing of ours calls 0x1d0df0 /
  0x1d0e90 / 0x1d10d0 / 0x1d1000 / 0x1d0fb0 / 0x1d1060 through OriginalFunction any more.
- Testing a caller that loads texts: install the fake of `tests/ts_string_fake.h` (`ManagerFixture::InstallManagerOnly()` for a world that
  keeps its own service object, plus `tsfake::gAnswerer`, a callback `(ask, text) -> found`) instead of redirecting 0x1d0df0 in the image. Both
  the original and ours then run the real loader. The fixture builds the two statics of the original's bullet pass (the harness does not run the
  game's static initialisers) and makes their guards read as initialised with the lowest epoch (0x80000000), not by changing the thread's
  epoch: when a test aliases the game's TLS index cell (0x10df814) to `_tls_index`, that epoch is the test exe's own and our function-local
  statics would read as initialised too.
- The S/T tests (`TextFixture` in tests/simantics_prims_s_text.h) keep their own service-level fake and a needle that never matches; they
  pass unchanged with our loader on one side.
- Tests changed because a callee became ours: simantics_prims_x.h / _aa.h / _r_b.cpp, simantics_gsc_case46 / 60 and simantics_token_expander
  replaced their stand-ins for the loader constructor (a redirect of 0x1d0df0 / 0x1d0e90 in the image, which our code no longer reaches) by the
  fake resource manager; their logs keep the same words (0x10ad, table, entry, group, flag, type).
- Mutation: cTSString.cpp / .h 21 mutants (bullet and replacement strings, loaded byte, flags, interface id, reserved word, Strlen/Data order,
  clear on failure, release, unwinding in the constructors, key word 3, table/entry swap, group, flags in the no-flags constructor, flags
  zero-extended, delete flag, destructor, slot 16 result, the getter's two ids): all killed. Callers: 1 to 3 mutants each in PrimX73, PrimR,
  the token expander, PrimGenericSimCallRefs (case 46), PrimAACommon, PrimSText, PrimT24 (swapped table/entry, dropped flags, dropped Assign):
  all killed.
- Not tested: an error out of the final Release (it ends the process, as in the original).

## Lane AH: the gather step of FindBestAction, and Prim03 without original calls (2026-10-14)

`PrimPersonObject::Prim03` (opcode 0x03) now calls only our code: `BeginSearch`, `GatherInteractions`, `ScorePending`,
`ScoreInteraction`, `ChooseAction`, `StartChosenAction`; its `original_calls` are empty. It also uses the named interfaces for the
kind lookup (the real arities are `GetPersonData(0x1f, 1)` and `GetKind(kind, 1)`) and the module's function table.

Code (RVAs 1.18.0.187):
- `GatherInteractions` 0x5155b0 (`src/simantics/FindBestActionGather.cpp`): asks the object module (person slot 63, `cEdithObjectModule`,
  slot 48) for interaction groups (nodes of its std::list: stack object + vector of table entry indexes), looks every stack object
  up again in the object table, keeps the available, unhidden, not busy ones (cTSObject slots 188, 25 mask 0x10000, 190, attribute 0x38
  & 5) and, unless Prim03's flag 0x81c limits the search to the object the frame's argument 0 names, those whose owner id is in the set
  the person's cITSPerson slot 150 fills. Each kept object goes to the test sim's `AppendInteractions` (flag A set: autonomy gather).
- `cEdithObjectTestSim` gather members (`EdithObjectTestSimGather.cpp`): `AppendInteractions` 0x44fb90 (slot 6), `AppendAutonomousInteractions`
  0x44fbc0, `AppendInteractionsForMenu` 0x44ff80 (also publishes itself and the list in globals 0x10da960 / 0x10da964 for `AddActionStringInteraction` 0x4526a0),
  `AppendIfPasses` 0x4519c0 (check tree run, then list), `AddCheatInteraction` 0x44f760 (cdecl, 7 arguments). The sim's field +0x14 is
  `mEntryIndexes` (the group's vector, set by the one-store setter 0x20daf0, not hooked); +0xc is the stack object itself (slot 95 returns `this`).
- `ServiceRefVector` (`ServiceRefVector.{h,cpp}`): vectors of counted pointers whose storage is the allocator service (= RZMemory::Malloc/Free):
  `InsertGrown` 0x1d57e0 (the reallocating insert; 0x14aac0 is the same algorithm for operator new), `ReleaseAndFree` 0x38f140,
  `ServiceBlockVector::FreeBlock` 0x195720. `mPending` is one.
- The gather's local `std::unordered_set<uint32_t>` has the game's allocator (`OwnerIdSet`, 0x20 bytes): its head node (0x3b1d10), buckets
  (0x42d5f0), free (0x1fcdb0) and lookup (0x15ac20) are the toolchain's instantiation; they are not hooked and no longer called.
- Method facts: `db/methods/SimAnticsGather.jsonl` (interaction table = cTSTreeTable slots 9/12/13/19, table entry slots 56/87, interaction
  slots 7/8/13/14/26/41/48/78, cITSPerson 126-129 and 150, module 48/49, framework `CreateInstance`). `InteractionTableEntry` slot 39 is
  renamed `IsDebugOnly` (flag bit 7; the runner lets it through only on a 0x2000 stack object with the debug setting on, the gathers skip it).

Pitfalls: the sim's `0x4519c0` takes four stack arguments (`ret 0x10`), `0x44fbc0`/`0x44ff80` two, vf6 three; the `push 0; push 0x32` before the
entry's slot 8 call belong to the interaction's `SetUp` (5 arguments). The nine-slot calls of 0x44ff80 keep an unused empty reference
vector (its 0x38f140 does nothing). Original bugs reproduced and unreached by tests: a null table entry (0x44fbc0 fetches the table name and
then dereferences it), the unchecked `QueryInterface` of a Sim stack object in 0x44fbc0, a Sim without a current interaction.
The score world's interaction 5 sits on the person itself: a check run on it crashes (the person has no slot 135), so the gather worlds move it.

Tests: `tests/simantics_autonomy_gatherworld.h` (gather world over the score/check/person worlds; the director chain, allocator service
and COM director are set in the image), `tests/simantics_autonomy_gather.cpp` (six tests), `tests/simantics_service_ref_vector.cpp`,
`tests/simantics_autonomy_searchworld.h` + `tests/simantics_prims_person_03.cpp` (the whole opcode on both sides, no stand-ins; the input
object also leaves interaction/entry pairs in the reference vectors). All 24 harness fakes are taken, so gather roles share fakes by slot.

## Lane AJ: removing original callees (2026-10-14)

Done (all verified, hooked, `original_calls` entries removed from their callers):
- `SetActionStringShown` 0x4529b0 now called by MakeActionString (0x59d740); `HasOptionBits` 0xb39490 (`src/app/AppInit.cpp`) by
  `GetStackObjectScoreFactor`; `RefPtrVector::EmplaceReallocate` 0x14aac0 (`src/simantics/RefPtrVectorGrow.cpp`, the `operator new` twin of
  `ServiceRefVector::InsertGrown`: the capacity limit throws bad_alloc where the service version clamps) by cTSBehaviorTree's pushes;
  `FormatPropertyText` 0x5307b0 (`src/simantics/PropertyText.cpp`) by the token expander's `$GlobalString`-style stage.
- `src/simantics/SimGeometry.*`: 0x1a6c40 quaternion rotation, 0x7dd0d0 object vector, 0x5a9de0/0x5a9a90 float sin/cos, 0x7dcb60/0x7dcc50/
  0x7dd620 tile and position conversions, 0x7dcde0/0x7dcdb0/0x7dccd0 notch functions. Callers: GenericSimCall, Snap (X2E), T17, S2A, RFind.
- `src/simantics/SnapReport.*`: 0x7f0c00 (`SnapErrorReport::LookupMessage`) and 0x7f0ca0 (`SnapStateReports::BuildReport`), used by Snap (X2E) and T71.

Learned: the x87 steps of 0x7dccd0 (fadd, the fmod intrinsic) give the same bits as double arithmetic when the process runs at 53-bit
precision; `std::sin(double)` of this CRT equals the game's `_libm_sse2_sin_precise` result; SSE NaN-with-NaN operations follow operand
order, so NaN inputs are left out of the rotation test. A test can watch `operator new/delete` exactly by patching the image's
0x824632/0x824624 and our own `operator new/delete` to logging stubs (`tests/simantics_ref_ptr_vector.cpp`).

Left (not done, why): 0x1b4dd2 / 0x1b52d8 (cRZOFStream constructor/destructor, used by the debug log in Prim12 and
`SimTraceLog::LogSearchStart`) sit on the game's own `basic_ofstream` instantiation (0x1b4a09 -> 0x1b4a93 filebuf, 0x1b7f42 open, 0x1b48d6,
0x1b6faf, none library-matched) and open a file, which the harness traps: a class lane (cRZOFStream plus the file-stream chain) with a file
I/O fixture. SnapState construct/destroy 0x7f02f0/0x7f04e0 need four map-node allocators (0x2e5870, 0x7f0da0, 0x7f0d00) and four erasers
(0x7efa10..0x7efbb0). The Snap worker 0x5a6780 (1.7 KB) and 0x7dcc00 -> 0x7dd160 -> 0x7dd1b0 -> 0x7e4680 (cell to vector) are the next
Snap-side bodies; 0x5a98e0/0x5a9bd0/0x5a9c60/0x5a9970 are unoptimised debug-iterator copies (list begin/end) of one container.

## Lane GN: cTSTreeTableEntry, the interaction table's entry (2026-10-18)

The whole class in the standalone shape: `src/simantics/cTSTreeTableEntry.{h,cpp}` (our class deriving
`cITSTreeTableEntry : cIGZSerializable`, compiler vtable, 99 slots), hooks `src/hook/tables/cTSTreeTableEntry.cpp`, test
`tests/simantics_tree_table_entry.cpp`, status `db/status/cTSTreeTableEntry.jsonl`. vftable 0xdc4440, 0x7c bytes; built by
cTSTreeTable (0x431410 slot 15, 0x433b10 Read; ours) and one site at 0x432896 (outside a known function).

Layout (+0x04 refcount, +0x08 check tree id, +0x0a action tree id, +0x0c UI display type (i16), +0x10 motive ads by life stage
0..4 (vector of vector of cTSTreeTableAd), +0x1c trait ads by life stage 5..12 (three levels, cTSTraitAdValue), +0x28 attenuation code
(0 custom, 1 none, 2..4 tuning ids 1000/0x3e9..0x3ed), +0x2c custom attenuation, +0x30 flags, +0x34 index, +0x38 autonomy threshold
(>= 100 signed: autonomy off), +0x3c join index, +0x40 facial anim type, +0x44 memory iterative multiplier, +0x48 name (cRZString),
+0x68 icon table index, +0x6c icon guid, +0x70 use records {tick, actor (i16), 0} through the allocator service). The ads are
polymorphic 12-byte triples `cTSTriple<short>` (game vtables 0xdc4428 base, 0xdc4430 cTSTreeTableAd, 0xdc4438 cTSTraitAdValue);
a motive ad is {type (row of the 12-byte table 0xdc4314: person data index, inverted), min, delta}. Slot names and meanings are in
the header; flag bits per slot: 1 CanJoin, 2 RunImmediately, 5, 7 DebugOnly, 8 AutoFirstSelect, 14 AllowSubQueue, 15
TypeSubQueue, 17 ParentalControl, 18 AffectsOwnership, 19 ResetMotiveDecay, 20 AllowOnSelf, 21 OverrideDisable, 22, 23
PreferredByFurious; age bits 0x3f013e51.

Facts that were easy to get wrong:
- The constructor 0x430f60 takes a stack word it never reads (`ret 4`; cTSTreeTable passes its slot 8). A test calling it as
  `(this)` corrupts its caller's stack (the symptom was a seed variable changing between routes).
- Slots 65 (GetAdValue) and 67 (GetTraitAdFor) return **float** in st0 (fldz on every early exit), not an int: a caller reading
  eax sees leftovers, and a test calling them as int leaks x87 registers until a later float result reads as the indefinite NaN
  (0xffc00000). Values are thousandths: motive ad ((weight * 0.001) * delta + min) * 0.001, weight the person's data (slot 10) or
  1000 minus it per the type row; trait ads the sum of each element's value picked by two mask bits (bit 2j first, 2j+1 second,
  else third; the shift count wraps at 32), * 0.001.
- The final `* 0.001` of slots 66 and 67 is an x87 fmul left in st0 at extended precision: a product of two floats is exact
  there, so callers that store it (all seen) get our single-precision product.
- Slot 57 (GetMotiveAd) with `create` and a negative stage: the signed `> 4` check lets it through, the stages are resized to 0
  and element -1 is read (ORIGINAL-BUG, reproduced; the difftest leaves that input out).
- Slot 73's third argument is an index into the use records (resized up to it), not an id compared against.
- Read (slot 4) has three formats by the stream owner's version (stream slot 20, owner slot 78): below 0x44, 0x44..0x53 (stage
  counts first, ads stored min/delta/type and set through slot 59), from 0x54 whole vectors. Versions below 0x52 toggle flags
  0x10 and 0x40. A failed read leaves some counts in slots that held `this` or the version in the original; ours starts them at 0
  (only a stream that leaves its out-parameter unwritten can tell).

Verified: all 78 hooked functions (45 byte matches, 957 bytes; the other 33 by difftest; 10970 bytes). The test runs each case
on three entries seeded alike (original constructor + RVA; our constructor + our vtable slot found by `shape::SlotOf`; the
adapter on an original entry with a trap in that slot) and compares results, every fake call and the whole entry including
vector capacities. The folded slots (shared_vf_*: plain getters/setters, AddRef, GetGZCLSID, AsTreeTableEntry) are not hooked;
`TreeTableEntry_Slots` checks ours against the game's slot on the same entries.

Left: DumpText (slot 92, 0x432060, 1888 bytes of tab-separated debug output) is the original's code: our slot 92 forwards to it
through `OriginalFunction` (listed in the constructor's original_calls), and the RVA is not hooked (a hook would loop). The STL
instantiations the class used (0x435d90, 0x435ed0, 0x435cf0, 0x435e30, 0x435c70, 0x42f3e0, 0x42f860, 0x42f660, 0x42fcb0, 0x4300e0,
0x430a10, 0x42fe80, 0x42ffc0, 0x430bb0, 0x430a40, 0x430680, 0x435ae0) were not hooked: ours uses our std::vector; whether
other classes still call them was not checked (`tools/callers.py`). The ad element classes (cTSTriple and its two subclasses) are ours in our
entries; entries built while the Construct hook is off keep the game's element vtables (shared deleting destructor 0x4311c0).

## Lane 261217k: cTSTreeTable, the interaction table, and its persist resource factory (2026-12-17)

Both classes in the standalone shape: `src/simantics/cTSTreeTable.{h,cpp}` (0x54 bytes, `cITSTreeTable : cIGZSerializable` 27
slots, `cIGZPersistResource` at +4) and `cTSPersistResourceFactoryTreeTable.{h,cpp}`. Tests
`tests/simantics_tree_table.cpp`, `tests/simantics_persist_resource_factory_tree_table.cpp`. Two hooks, the class factories
0x432820 and 0x4327f0 (registered by address with the sim COM director). The other functions are trapped behind them, except
the folded shared bodies, which stay in the game for other classes and are implemented in our vtables.

- A table is resource 'TTAB'. The rows' display names are not in it: they are strings of the 'TTAs' string set with the same
  group and instance, row index + 1. A row with no string there is named after its action tree's 'BHAV' record, or "?" and
  the tree's number.
- The record is 0x40 bytes of name, then the stream format: two -1 shorts, version 0x55, an unused word, the row count, the
  rows, and (from version 0x47) the name again. Files without the marker start with the count and a version of 8 or more.
  The version travels to the rows as the stream's owner variant.
- Saving writes the names twice when unused strings were blanked. ORIGINAL-BUGs: a name over 0x40 bytes shifts the rows
  (0x434ab0); a debug-only row's comment gains a "!" on every save (0x434c40); the factory returns false with the resource
  still handed out when its Read fails (0x431e60).
- Open: the meaning of +0x0c (slots 10/11) and +0x10 (slot 8); nothing identified uses either.

## Lane GU: cTSBehavior, an object's behaviour context (2026-10-18)

The whole class in the standalone shape: `src/simantics/cTSBehavior.{h,cpp}` (our class deriving `cITSBehavior : cIGZUnknown`,
compiler vtable, 51 slots, the deleting destructor last), hooks `src/hook/tables/cTSBehavior.cpp`, test
`tests/simantics_behavior.cpp`, status `db/status/cTSBehavior.jsonl`. vftable 0xdc916c, 0x28 bytes, interfaces 1 and
0x7b269499, class id 0x1b269450. The factory 0x469e70 (`__cdecl`, no arguments) is registered by address with the sim COM
director (0x415c27) and is the only place the game builds one: its hook is the switch. The vtable is referenced only by the
factory and the deleting destructor 0x469560, so every slot is reached through objects only; the slots that are not byte
matches have no adapter and no hook, and their originals are trapped behind `Hooks.cTSBehavior_Create` (25 traps).

Layout: +4 refcount, +8 global source, +0xc global group, +0x10 semi-global source, +0x14 semi-global group, +0x18 private
source, +0x1c private group, +0x20 owner word (Init's first argument), +0x24 primitive set. Tree ids are 16 bits: below 0x100
primitives, 0x100..0xfff global, 0x1000..0x1fff private, 0x2000..0x2710 semi-global (kinds 0 prim, 1 global, 2 private, 3
semi-global; slot 47 / 0x46f230 compares unsigned, slots 12 and 17 signed). Trees are BHAV resources {0x42484156, group of the id,
id sign-extended, 0} from the resource cache (GetCachedSingletonC slot 72, interface 0x5b267c7c); constants are BCON the same
way. Breakpoints live in a static `std::vector` of 0x28-byte {cRZString source name, int tree id, int node} at 0x10da9f4,
owned by us (`ts2_rva_10da9f4`, `TS2_OWNED_STATIC`; ownedcheck confirms the layout), read by the file reader 0x46f290 (ours).

Facts that were easy to get wrong:
- The factory leaves +0x0c (global group) and +0x20 (owner) unwritten; ours does too (the test leaves those two words out of the
  factory comparison).
- GetTreeSize (slot 30) is the root's size shifted 16 bits up, plus the sizes of every tree reachable through calls (node opcodes
  >= 0x100), the root included. The original's two work vectors are function statics with thread-safe guards (0x10daa0c,
  0x10daa1c): a test must mark them initialised, or the original runs the CRT's init-thread code.
- GetTree, UncacheTree and GetStringCount use the resource without a null test when the lookup answers true; CreateTree uses
  the database's tree even when it answers false (ORIGINAL-BUG, kept). The fakes answer consistently (found means written).
- GetTreeName and DescribeNode call the primitive set at +0x24 without a null test (Init always sets it in game).
- Slot 46 (0x46a280) is labelled as a library function (std::less) but is the forwarder to KindName 0x46f1c0 (`ret 8`); ours
  implements the slot, and there is no status entry or hook for it. 0x46c000 (slot 47) forwards to KindForId the same way.
- Slots 12 and 17 read only the id's low word (`mov edx, [esp+4]` then 16-bit compares): with an `int16_t` parameter (the
  adapter's too) they byte-match; with a 32-bit one MSVC adds a `movzx`.
- Void slots 28 and 42 (folded 0x140fe0) leave the call target in eax: compare nothing for them.

Verified: 40 functions, 6804 bytes; 12 byte matches (matchcheck v8, 574 bytes: QueryInterface, ApplyAllBreakpoints, the three
source setters, GetGroupForId, GetSourceForId, GetSourceName, DescribePrimitive, LoadBreakpoints, GetKindForId, KindForId); the
rest by difftest. Each case runs on objects seeded alike against one fake world (every fake call logged with its arguments and
keys): the original factory's object through the game's slot, ours through our slot (`shape::SlotOf`), and for the kept
adapters the adapter on the original's object with a trap in its slot; compared are the result, the call log, every object word,
every fake's reference count, the test strings and the game's breakpoint list. The folded slots (AddRef, Release, the plain
getters, the empty slots, AsBehavior) are checked against the game's slots in `Behavior_Slots`.

Closure (lane 261218zt): the file work is ours too: the breakpoint file reader 0x46f290 (slot 41), the tree dump writer 0x46c610
(slot 43), the node writer 0x46ca20 and the target formatter 0x46bf50 are static members, verified in `Behavior_Files` (the
original's C runtime, operator new/delete and allocator service patched with the toolchain's, since the harness does not start
them). Original quirks the test narrows: the dump header line prints the name's cRZString by value (the original writes the
vtable's bytes; ours the name), and the by-name flag of DumpNode is a raw byte (the target fake answers 0/1). The tree id is
printed as passed (sign-extended by the writer) and looked up by its low 16 bits. The class has no raw slot calls, offsets or
game addresses left. GetBaseIdForKind and
GetMaxIdForKind compile to the original's instructions, but matchcheck counts our jump table (placed inside our function) in the
size, so they are difftest-verified and have no hook. In game: anything that runs trees exercises GetTree, GetGroupForId and
GetSourceForId; the SimAntics debugger exercises breakpoints; SaveTree runs when the tree editor saves.

## Lane GV: cTSInteraction, the queued interaction (2026-10-18)

The whole class in the standalone shape: `src/simantics/cTSInteraction.{h,cpp}` (our class deriving `cITSInteraction :
cIGZSerializable : cIGZUnknown`, one vtable at +0, 81 slots, the deleting destructor slot 79), hooks
`src/hook/tables/cTSInteraction.cpp`, test `tests/simantics_interaction.cpp`, status `db/status/cTSInteraction.jsonl`. vftable
0xdc8324, 0x6c bytes, class id 0xfc5ecc3d, interface 0x5aca6692. The only creator is 0x450a70 (cdecl, `new 0x6c` with the
constructor inline), registered by address in the cTSSimCOMDirector constructor (0x415bbb; src/rz/COMDirectorData.cpp): it is a
manual entry in `db/missed-functions.jsonl` (Ghidra has no function there) and its hook `cTSInteraction_Create` is the switch that
makes every interaction ours. Only the creator and the deleting destructor reference the vtable.

Layout: +0x04 refcount, +0x08 source kind (1 after SetUpBetween), +0x0c actor object id, +0x0e stack object id, +0x10 group object
id, +0x12 extra object id (all i16), +0x14 interaction index (-1 when created), +0x18 four i16 tree arguments, +0x20 priority,
+0x24 action tree id, +0x28 attenuation (float), +0x2c / +0x2e allow / type sub-queue (u16), +0x30 UI display type, +0x32 / +0x34
words (slots 74..77), +0x36 padding (never written), +0x38 / +0x3c parameters A / B, +0x40 link id, +0x42 next link id, +0x44 name
(cRZString), +0x64 serial, +0x68 flags. Flag pairs (slots 31..60) use bits 0, 1, 14, 2, 3, 4, 5, 6, 10, 11, 7, 8, 9, 12, 13 in slot
order: 0 AutoFirstSelect, 2 CheckPending, 3 CheckPassed, 5 Branch, 7 NameSet (SetName sets it, GetName clears it), 9 Vetoed.

Corrections to the earlier tentative facts (lane AD and the method facts): slot 12 is the attenuation (a float the entry gives per
the actor's choice byte, person slot 30), not a distance; slot 13 is the action tree id, not a menu string id; slot 67 is
CancelLinked(exceptPerson), not SetOwnerPerson; slot 7 is SetUpBetween(actor, source): the first argument is the actor, the
second the person whose current interaction (person slot 132) is copied and joined at its entry's join index.

Facts that were easy to get wrong:
- SetUp passes the attenuation choice to the entry as a zero-extended byte (`movzx`), not a bool.
- SetUpBetween with a null actor still looks up the actor id -1, and with an entry the original reads the actor's slot 30
  unchecked (0x4511f7): a test needs a Sim actor whenever the entry exists.
- Read (slot 4): versions from the stream owner (stream slot 20, owner slot 78): +0x12 from 0xa6; below 0x3e five bools through
  the setters (the fifth from 0x3c); from 0x3e the flag word (read into a temporary holding the version), +0x30 from 0x6f, sub-queues
  from 0x72, links from 0x7c, name and parameters from 0x97 with the language check (stream QI 0xe56b8f03, resource slot 3 key,
  framework object 0xcdcbe0e3/0xcdcbe0dd, its slots 11 and 6; the name is cleared when the language service's slot 7 differs),
  +0x32 from 0xbb. The serial counter 0x10da95c is raised to the serial (signed compare).
- FindByLinkId (slot 71) returns the last interaction it examined when none matches (ORIGINAL-BUG, reproduced).
- CancelLinked follows the chain from the next link over every person but the one excluded; a current or selected match sets the
  person's data 0x6e (person slot 11), a pending or queued one is removed by serial (person slot 123).

Verified: 65 functions (the creator, 54 byte matches with adapters, 10 by difftest through their callers). Byte matches came
from writing the object lookups to fetch the table before reading the id, and Release / HasGroup in the original's branch shape.
The 10 difftested slots (Read, SetUpBetween, SetUp, CopyFrom, GetActor, GetTableEntry, GetName, CancelLinked, FindByLinkId, the
deleting destructor) have no adapter and no hook: `"in_effect": "callers"`, trapped under `Hooks.cTSInteraction_Create=1`. The 17
folded slots (shared_vf_*) are ours in our vtable and tested against the game's slot, never hooked. No original calls.

## Lane 261219af: cTSPerson Slice 1, the `cITSPerson` face's leaf queries (2026-12-19)

39 slots of the person face at primary + 0x2f0 (vtable 0xdcf430, slots 11-71) in `src/ts/cTSPersonSlice1.cpp`, hooked by
`MemberAddress(&cTSPersonITS::X)` in `src/hook/tables/cTSPerson.cpp`, tested in `tests/ts_person_slice1.cpp` on the shared
fixture `tests/ts_person_world.h` (namespace `personworld`: fake person/object/motives/service/info vtables, a
person-data planter, the sim-service singleton cells).

- Person data is 0xe7 words at sub + 0x356 (primary + 0x646). Known indices are in `PersonDataIndex` (`cTSPerson.h`): age
  0x3a, gender 0x41 (0 male), species 0xba (0 human), young-adult 0xaf, the flag words 0x4a/0x54/0x9e, the link flag 0x39 and
  link guid 0x59/0x5a. The motives interface (`cITSMotives`) is at sub + 0x524. `GetMotive` alone checks it for null
  (and answers 0); `SetMotive`, `GetAutonomyScoreTable` and `GetOldMotivePtr` call through it unchecked, as the original does.
- Age bands (baby ≤ 1, toddler 2, child 3-0xf, teen 0x10-0x12, adult 0x13-0x32): `IsBaby`, `IsChild`, `IsTeen`,
  `IsYoungAdult`, `IsAdult` and `IsPetCode19To50` compare the age as an unsigned word; `GetAgeCategory`, `GetAgeFlag`,
  `IsElder`, `IsYoungPet` and `IsPetCodeAbove50` compare it signed. Pet bands first ask `IsPet` (slot 46) through the vtable.
- `IsAutonomyEnabled` (slot 31, 0x51c0d0): the person's own bit is 0x9e bit 0; when the sim service exists and the
  person's `PicksBestOnly` (slot 30) is set, the service's override (its slot 43) or 0x9e bit 3 (slot 55) also enables it.
- `GetGenderFlag` (slot 23) gives 2 for male, 1 for any other gender code; `GetAgeMask` maps the life stage (slot 20) to
  the age bit masks used by interaction tests.
- Still to do from slots 11-71: slots 24-28 (route and motion, the larger bodies), 53, 59, 62-64, 67, 69 and 70; slot 65 is done
  in Slice 2 (below). Slot 68 (linked object info) stays original and is faked in the fixture.

## Lane 261219ap: cTSPerson Slice 2, behaviour constants of the linked, school and major objects (2026-12-19)

43 functions in `src/ts/cTSPersonSlice2.cpp`: three cTSPerson helpers, face slot 65, and face slots 72-77, 80, 82-86, 89,
92-98, 100-113 and 116-120. Tests are in `tests/ts_person_slice2.cpp`, on the same `tests/ts_person_world.h` fixture, which
gains fakes for the globals, object table, found object, tree owner, constants and selector.

- Three objects are each named by a GUID held in two Person Data words (high:low): the linked object (0x5a:0x59), the
  "school" object (0x6c:0x6b) and the "major" object (0xab:0xaa). The names "school", "major" and "semester" are guesses.
  - `GetLinkedConstant` 0x5197d0 and `GetSchoolConstant` 0x51b170 find the object in the context's object table
    (`mTreeSim.mContext->GetObjectTable()`, not checked for null). Each takes behaviour constants `id` of the object's tree
    owner and reads one entry: index Person Data 0x39 for the linked object, `IsTeen()` for the school object.
  - `GetMajorConstant(id, index)` 0x518420 uses the major object info's selector behaviour; that behaviour is not checked
    for null. Index -1 means the current semester, `GetSemester()` (slot 95), which clamps Person Data 0xae to 1..8.
  - All three answer 0 when there is no object or no constants.
- Object-info slots 80, 86 and 98 (`GuidObjectInfo`) do check the object table for null.
- The rank slots 100, 110 and 111 compare a value against threshold constants (12 of id 0x2008, or 3 of id 0x2004) and
  answer the first threshold reached, counting down.
- Slots 116-120 get and set the target object and container ids (+0x5b2 / +0x5b4) and +0x5b6.
- `standalone/lot_route_person.h`: the slots that were `LOT_UNASKED` are now typed `Unasked` overrides.
- Narrowing: the helper tests, and the tests of slots that call the helpers, always provide an object table. The original
  does not check for one, and a null table faults in both versions.
- Deferred to Slice 3 because they need callees that are not yet ported: 79, 81, 87, 88, 90, 91, 114 and 115 (see
  `notes/feedback/261219ap.md`). Slots 78 and 99 belong to another lane.

## Lane 261219ay: cTSPerson Slice 3, the interaction queues, reaction stack, inventories and extra bits (2026-12-19)

36 face slots (35 RVAs; 145 and 146 share one body) in `src/ts/cTSPersonSlice3.cpp`: 125, 127-138, 140-142, 145/146,
147, 149, 151-158, 160, 162, 165-168, 170 and 171. None calls an original. Tests are in `tests/ts_person_slice3.cpp`, on
`tests/ts_person_world.h`, which gains fakes for the interactions, settings service, inventory tokens, object table,
routing aggregate and the learned behaviours.

- Queues: the pending queue (face +0x2a4) and the action queue (+0x2b8) are deques of `cITSInteraction *`. Slots 129 and
  130 answer null when the index is out of range. `HasPendingBelowPriority` (128) compares each priority signed. The face
  also keeps the current, previous and selected interactions (+0x2cc, +0x2d0, +0x2d4).
- `HasPendingInterrupt` (138): Person Data 0x47 set means no interrupt. Otherwise the answer is yes when the selected
  interaction has flag 8. It is also yes when the front pending priority is above the floor in Person Data 0x21, or when
  the current interaction has flag 8.
- `UpdateUnidentified2EC` (141) recomputes the byte at +0x2ec. Only the low byte of its bool argument counts. When the
  current interaction's extra object is another person and the argument is set, it follows that person's flag. Otherwise
  the flag is set when nothing is pending and the current interaction has flag 8, or when the front pending priority is
  above 50 and the current priority is not.
- Reaction stack (`mReactions`, a vector of 12-byte entries at +0x2f0): slots 134-137 read it. `GetAnimDefSource` (142)
  answers the top entry's object, or the person itself when the stack is empty.
- `CanCancelInteraction` (125): humans not under the player's or forced control can always cancel. All others read the
  "petActionCancel" setting, which answers 0 when there is no settings service.
- Inventory and records:
  - `GetInventory` is one body for both slots 145 and 146. It answers the neighbourhood's Sim inventory for the Sim row.
  - `CanPutInPersonalInventory` (153) runs two named object trees with the Sim row as parameter 0. The second tree runs
    only if the first allowed it.
  - Slots 154, 157 and 158 pass the person's record group to the object table.
  - Slots 155 and 156 load an object from records with the placement words {1, owner kind, owner id, 1-based token
    position}. Owner kind 3 with the Sim row means the Sim's inventory; owner kind 1 with the lot number means the lot's
    inventory. Slot 156 answers 0 when the globals, controller, neighbourhood or lot inventory is missing.
- `SetTemporaryObject` (149) adds the object to the routing aggregate's owned list, found through `FindModelInterface`.
  The reference is released through the aggregate's virtual base.
- Slots 151 and 152 store a word in their own field and also mirror it into Person Data 0xb2 or 0xb0.
- `DecayPersonDataAC` (160): only in a neighbourhood of kind 2, it lowers Person Data 0xac by one while the value is above
  -10.
- `RankPersonData14` (165) loads its thresholds once into statics from BCONs. The rank is the index of the first of four
  thresholds that Person Data 0x14 reaches, or 4 when it reaches none.
- `ApplyPetScale` (166) sets the portal point offset by species and age. Slots 167-171 test, set, get and store the two
  extra bit words (+0x614 and +0x618). Bits 0-31 are in word 1 and the rest are in word 2; the bit index compares as
  unsigned.
- Narrowing (written in the test file): queue and reaction entries are in range and non-null. The neighbourhood,
  controller and learned behaviours are present. `FindModelInterface`'s al agrees with the pointer it hands out.
- GscObjectTable slots 86-89 were renamed in Ghidra (RunObjectTreeByName, StoreObjectRecords, LoadObjectFromRecords,
  ReadObjectRecordIds). `standalone/lot_geometry_surroundings.h` follows the new names.
- Deferred to Slice 4 because a callee is not yet ported:

  | Slot | Unported callee(s) |
  |---|---|
  | 122 | done in Slice 10b (lane 261221ag) |
  | 123 | done in Slice 10b (lane 261221ag) |
  | 143 | 0x523970 |
  | 144 | 0x5101c0 |
  | 150 | done in Slice 10b (lane 261221ag) |
  | 161 | done in Slice 12 (lane 261221ai) |
  | 163 | done in Slice 12 (lane 261221ai) |
  | 164 | done in Slice 12 (lane 261221ai) |

  See `notes/feedback/261219ay.md`.

## Lane 261220d: cTSPerson Slice 4, the primary and cTSTreeSim simulation overrides (2026-12-20)

18 functions (5268 bytes) in `src/ts/cTSPersonSlice4.cpp`. None calls an original. They are primary slots 5, 37, 65,
119, 211, 212, 299 and 335-345, the two queue-front cancels and LoadMotiveCurves that the slots share, and cTSTreeSim
(+4) slots 9 and 36. Tests are in `tests/ts_person_slice4.cpp`. They run on the slice-3 world, which moved into
`tests/ts_person_slice3_world.h` so both test files can share it.

- The reaction-stack element is now a real class, `cTSPersonObjectRecord` (`src/ts/cTSPersonObjectRecord.h`, moved out
  of `src/misc/ClassesRound3.h`; game vtable 0xdced38). It holds one counted reference to its object, the tree-sim frame
  count when it was pushed (+8), and whether it hands the object to the interaction as group object (+0xa). Write and
  Read stay in `ClassesRound3.cpp`. `RefCountedDeque` gains `Back` and `PopBack` for the history deque (primary +0x5c8).
- Slot 345 pushes a record. The record takes its reference to the object before the frame count is asked for. When the
  flag's low byte is set, the selected interaction (or else the current one) gets the object as group object and its
  parameters cleared. The object's attribute 0x3e counts the records that point at it.
- cTSTreeSim slot 9 (`OnFramePopped`) pops the reaction of the frame just popped and hands the group back to every
  group-setting record below it. A stale record above the stack is popped without that. The selected interaction ends
  when the stack is back to its starting count; the current one ends one level below its own. A fresh interaction then
  comes from COM. The history is checked first: when it is empty, or when the pending front has flag 1, the fresh
  interaction starts. Otherwise the last history entry resumes. A default current interaction is replaced in place,
  which also clears the history.
- Slot 337 (`ShouldSkipReset`) zeroes all 0xe7 Person Data words except 0x20, 0x22, 0x23 and 0x58. When all ten
  motive weights read 0, it installs the defaults; the negative values pass sign-extended. It sets marker 0x26ac in
  0x2b, copies the neighbour in, reloads the curves and always answers false.
- Slot 340 (`OnPhaseAdvance`) deletes a person built from the transient selector. Below phase 50 (signed) it drops every
  use counter that names a transient (kind 2) object, restarting the walk after each removal.
- `LoadMotiveCurves` takes the global string table instance 0x298 when Person Data 0x54 bit 9 is set, else the object's
  own instance (attribute 0x33), else the age category. With testing cheats on, `-dumpCurves` writes
  `<life stage>EffectWeights.txt`.
- Slot 336 (`OnDetach`) removes the routing aggregate, clears the search vectors and motive snapshots, drops the
  motives, the three interactions, both queues (cancelling each front), the history and the reactions.
- Narrowing (written in the test file): the current interaction is non-null in slot 9. The selected or current
  interaction is non-null for group-setting records. COM always hands out an interaction. There are 0-4 use counters.
  SetPersonData is a recording stand-in. Slot 345's object is non-null and its flag's low byte is 0 or 1. The reaction
  vector has spare capacity.
- Deferred from Slice 4: 0x513170, 0x51e320, 0x51c800 and 0x512090. See `notes/feedback/261220d.md`.

### Saving and loading a person (slice 9, lane 261221x; 2026-12-21)

`src/ts/cTSPersonSlice9.cpp`, tests `tests/ts_person_slice9.cpp`: `cTSPerson::Write` (primary slot 3, 0x524440), `Read`
(slot 4, 0x51e9d0) and Read's helper `SkipLegacyBlock` (0x51f7a0).
- A person's part follows `cTSObject`'s: tag 0xdeadbeef and format 2, the 16 motives, the 16 old motives, the 0xe7
  Person Data words, a 0 that Read skips, the current and previous interaction, the pending queue, the reactions, the
  motive increments, the two reaction counts, the selected interaction (a flag first), the action queue, the action's
  name and parameters, eight int16 and one int32 of unknown meaning (+0x5f4, +0x60c), the history and two extra words.
- Write only writes the newest layout. Read takes the save version from the stream's metadata and guards each value
  with it; `kSavedPersonDataCounts` lists how many Person Data words each version has. Missing words become 0, and a
  person whose ten motive weights are all 0 gets the same defaults as in slot 337.
- Below version 0x2d Person Data 1, 8 and 0x15-0x1a are reset to 0.
- `SkipLegacyBlock` reads the tag from version 0x3e on and returns at format 2; an older save has three floats, an
  int16 pair count with int32 pairs, string pairs, and trailing floats, which are all dropped. The strings are read
  through the stream's persist record (0x3b2271c0). Without the tag the original tests an uninitialised format number
  (ORIGINAL-BUG at the source).

## Simulation lanes

(Moved from `docs/lane/brief.md`, 2026-11-09.) The default route is `trace-verified` (docs/verification.md), not a per-function difftest: port the function, hook it, check
it builds and the full difftest still passes, and mark it `reimplemented` with a note naming what the
trace suite must exercise (opcodes, internal cases, owners/scopes). The main session deploys, runs
the seeded trace scenarios and promotes it. Write a difftest only where it is cheap (small pure
helpers, value conversions) or where a case is unlikely to be reached by the scenarios; say which.
Spend the time saved on understanding the code: the trace check only catches what the scenarios
reach, so a careful port matters more here.

## Lane 261219ad: cTSObject Slice 7 (tree calls, routing-slot names, interaction table; 2026-12-19)

`src/ts/cTSObjectSlice7.cpp`, tests `tests/ts_object_slice7.cpp` (world fixture `tests/ts_object_world.h`). Slots:
56 NotifyStateChanged 0x534080, 81 GetRoutingSlotSubCount 0x5432f0, 82 GetSlotName 0x543090, 88 LoadInteractionTable
0x534b60, 112 GetClaimLabel 0x530a50, 210 ApplyOwnerDataChange 0x534180, 237 CancelAction 0x530f50, 241 RunTreeByName
0x53d460, 247 QueueTreeCallWithOwner 0x530da0, 248 QueueTreeCall 0x530cb0, 312/313 Get/SetInventoryGuid 0x52fbc0 /
0x53d770, 351 FindMaterialAnimIndex 0x52fd50; slot 322 NotifyPlaceablesOwnerChanged 0x540ce0 (was RunModelPlaceableSlot7; named for its only caller, ApplyOwnerIdChange, slot 209) is in `cTSObjectSlice5.cpp`.
- Facts the tests forced: the 0x92 data-word snapshots in the state-changed message go out sign-extended; slots 81, 82
  and 248 reach the tree owner through the virtual GetTreeOwner (slot 89), not the direct 0x52f0e0; slot 247 hands its
  fifth argument to slot 345; slot 351 loads the material anim table through the object info's selector face
  (cITSObjectSelector::LoadAnimTable, a virtual call).
- Routing-slot names: string table 0x90, entry = the slot's word 9 (GetUnidentified1C) + 1, in the tree owner's private
  group; the list is comma-separated, and each name is trimmed.
- Deferred: slot 260 0x57cfb0 (helpers 0x57cb40, 0x57cb60), slot 290 0x52d490 (helper 0xb39070; 0x52d240 is STL), and
  the +8-face deleting destructor 0x52d370 (thunk 0x52d363), which belongs with the class's destructor chain.

## Lane 261219al: cTSObject Slice 8 (destructors, footprint rects, tree-stack dump, material overrides; 2026-12-19)

`src/ts/cTSObjectSlice8.cpp`, tests `tests/ts_object_slice8.cpp` (world fixture `tests/ts_object_world.h`) and
`tests/ts_object_destructor.cpp` (own file: the destructor needs the tsw fixtures, which clash with tsworld in one
translation unit). Stream operators `operator<<(cIGZOStream &, const cIGZString &)` 0x57cb40 and `(…, const char *)`
0x57cb60 are in `src/gz/cIGZOStream.cpp`. Functions: `~cTSObject` 0x52cef0 and the deleting destructor 0x52d370 (the
+8-face thunk 0x52d363 is an adjustor, not hooked; storage 0x2f0 bytes); slots 52/53 GetTableEntry1/2OrField12
0x52f9d0 / 0x52faa0; footprint slots 163-169 (0x5469b0, 0x544960, 0x5468d0, 0x542ed0, 0x5443c0, 0x5448c0, 0x544450)
with helper QuadrantCornerRect 0x544700; 188 IsAvailable 0x542fc0; 207 NotifyEvent9AndRoutingOwner 0x5344d0; 209
ApplyOwnerIdChange 0x534540 (helper NotifyRoutingOwnerEvent 0x5aea60); 256 AppendRoutingSlot 0x52dc60; 260
DumpTreeStack 0x57cfb0; 290 ApplyMaterialOverride 0x52d490 (service getter 0xb39070). With these, `slotaudit
cTSObject` has no gaps.
- The material-override map (0x288) holds counted entries: its value type is `cRZAutoRefCount<cITSModelMaterialEntry>`
  (the map node destructor 0x1d9ab0 releases the entry), so the destructor's release of each entry, right after the
  data tables, is the map's own `clear()`; Slice 5/6 readers use `.Get()`.
- ApplyMaterialOverride compares material families as 16-byte keys; the subset/material names reach the model's
  ForEachSkinExtension (cIObject slot 104), now typed `(const char *, const char *, uint32_t)`.
- DumpTreeStack: the original calls the tree sim's GetStack at slot 4, ours its const twin at slot 3; both are the one
  body 0x158f90.
- Deferred to Slice 9: 0x5aad40, 0x5ac9f0, 0x5aacf0, 0x5aea00.

## Lane 261220u: cTSObject Slice 12 (routing / entry-point & named-link cluster; 2026-12-20)

`src/ts/cTSObjectSlice12.cpp`, tests `tests/ts_object_slice12.cpp`, hooks in `src/hook/tables/cTSObject.cpp`,
companion overrides in `standalone/lot_route_person.h` (slots 226, 230, 348, 358). 11 functions verified (`9,771 B`,
`original_calls: []`):
- Slots: 228 `GetPortalIndex` (`0x5ae8d0`, 294 B), 230 `FindNamedPairForRooms` (`0x5adfd0`, 611 B), 231
  `FindRoutingSlotIndex` (`0x5adca0`, 242 B), 347 `CollectNamedLinks` (`0x5ac9f0`, 185 B), 348
  `CollectRoutingSlotLinks` (`0x5acfb0`, 3,308 B), 349 `AppendRoomPortalLinks` (`0x5ae550`, 891 B).
- Private helpers: `OppositeDirectionName` (`0x5aed30`, 2,428 B), `CollectLinkedObjectPortal` (`0x5acab0`, 1,275 B),
  `FindContainmentSlotIndexByName` (`0x5adda0`, 361 B), `FindNamedEntryIndex` (`0x5aeb50`, 127 B),
  `TSObjectNamedEntry::TSObjectNamedEntry` (`0x5aaae0`, 49 B).
- Allocators & folded/STL callees: `mNamedEntries`, `mNamedPairs`, `cRZString`, and `TSRoomPortalLink` vectors all use
  the CRT allocator (`0x824632`/`0x824624`, confirmed from `0x5aa070`/`0x5aa330`/`0x41dcf0`). Folded destructors
  `0x4df1c0` (`~TSObjectNamedPair`) and `0x511820` (`~TSObjectNamedEntry`) and STL `vector::push_back`
  `0x5afca0`/`0x5afd40` are left unhooked.
- `ORIGINAL-BUG` (`0x5acecb` in `CollectLinkedObjectPortal`): checks `sourceSlot->NegatesActorRadius()` instead of
  `targetSlot->NegatesActorRadius()` when building the target `#IOPL` entry; guarded against null `sourceSlot`.
- 100% line coverage (245/245 lines), 99/99 aimed mutants killed (0 survived, 0 invalid), 4-way populated cross-lifetime
  tests pass with 0 leaked CRT blocks.

## Lane 261221a: cTSObject Slice 13c (route-obstacle registration & 100% cTSObject closure; 2026-12-21)

`src/ts/cTSObjectSlice13c.cpp`, tests `tests/ts_object_slice13c.cpp`, hooks in `src/hook/tables/cTSObject.cpp`.
5 functions verified (`7,150 B`, `original_calls: []`), closing the final open virtual slot in `cTSObject`:
- Slot 356 `AddRouteObstacles` (`0x5aad40`, 43 B; already named in `db/methods/cTSObjectSlots2.jsonl` and
  `standalone/lot_route_person.h` — confirmed in Ghidra, no standalone header edit required).
- Private helper `AddRouteObstaclesImpl` (`0x5aad70`, 5,980 B; also tail-called by `cEdithMTObject::vf356` `0x548500`).
- Private helper `GetNamedEntryWorldFacing` (`0x5adf10`, 180 B; sibling of `GetNamedEntryWorldPosition` `0x5ae240`).
- Route-manager callbacks `PortalBlockedCallback` (`0x5af7c0`, 677 B) and `PortalClosedCallback` (`0x5af6b0`, 270 B
  spanning `0x5af6b0..0x5af7bd`; Ghidra records 47 B up to its first `ret` at `0x5af6de`). Both are only referenced by
  `0x5aad70`, so implementing and hooking them eliminates all image callback addresses (`original_calls: []`).
- STL & allocator boundaries: `0x5aa7c0` (398 B) and `0x5aaaa0` (55 B) confirmed from disassembly as pure MSVC STL
  `std::vector<ResolvedEntry, std::allocator<ResolvedEntry>>::_Resize_reallocate` + `_Uninitialized_value_construct_n`
  (CRT `0x824632`/`0x824624` with `>= 0x1000` big-block alignment) and left unhooked; `portalEndpoints` (`0x5aa610`)
  also uses CRT `std::allocator`; `RectBuffer` uses `GZServiceAllocator` (`0x197100` `FreeThroughAllocatorService`).
  Verified with `svcfx::AllocatorScope`, >4 KB big-block CRT vector growth, and `AllocationCounter::Blocks() == 0`.
- `ORIGINAL-BUG` (`0x5abd48` in `AddRouteObstaclesImpl`): the layer-2 door-footprint pass swaps rectangle center
  `(centerX, centerY)` against portal endpoints stored in planner `(Y, X)` order (reproduced faithfully and tested
  with asymmetric distractors).
- 136/136 mutants killed (0 survived, 0 invalid; `build/mut_261221a.json`, `build/m261221a_final2.log`).

## Lane 261221j: cTSObject constructor & mTreeSim subobject ctor (Cluster 1 `lot_tick` A1; 2026-12-21)

`src/ts/cTSObjectCtor.cpp`, tests `tests/ts_object_ctor.cpp`, hooks in `src/hook/tables/cTSObject.cpp`.
2 functions verified (`2,124 B`, `original_calls: []`):
- `cEdithObject::cEdithObject` / `cTSObject::ConstructTreeSim` (`0x578b50`, 66 B): constructs embedded `mTreeSim`
  (`cTSObjectTreeSim` -> `cEdithObject` -> `cTSTreeSim` `0x5755e0`), installs `cEdithObject` vtables (`+0`, `+4`,
  `+0x70`), zero-initializes `mComponents`, returns `this` in `eax`.
- `cTSObject::cTSObject` (`0x52c4b0`, 2,058 B): constructs `cTSObject` (`__thiscall`, `ret 8`, returns `this` in `eax`),
  writes pre-A2 face vtables (`+0` `0xdd2f0c`, `+4` `0xdd34ac`, `+8` `0xdd3578`, `+0x74` `0xdd3594`), allocates
  `cTSRelationshipTable` into `mAttachment` (`+0x1c8`, confirming `cITSObjectAttachment` slot 8 is
  `cITSRelationshipTable::Clear(bool)`), resolves all 9 untyped receiver slot calls to typed interfaces, allocates and
  zeroes `mOwnerTable1`/`mOwnerTable2` (`operator new[]`), sizes `mObjectArrays` (clamped `<= 0x100`, capacity 16 via
  `ReallocateWordArrayExact` / `GZServiceAllocator`) and `mObjectArrayCursors` (`-1` via `FillWordRange`), creates
  `mStringSet`/`mInventoryCursor` via `GZCOM`, and fetches `mSimulator` from `TSGlobals`.
- Verified with `TSObject_ConstructTreeSim` (1,000 cases), `TSObject_Construct` (600 cases), and full 4-way populated
  lifetime matrix `TSObject_ConstructDestructMatrix` (`(orig/our ctor) x (orig/our dtor)`, 200 seeds, 0 leaks on CRT
  `AllocationCounter` and `GeneralAllocator` `HeapWatcher`). 95/95 lines covered (0 missed); 36/36 frozen mutants
  killed (`build/mut_261221j.json`, `build/m261221j_final.log`).

## Lane 261221l: cTSPerson Slice 6 (`OnRunFinished` slot 343 leaf prerequisites; 2026-12-21)

`src/ts/cTSPersonSlice6.cpp`, `src/simantics/cEdithObjectModule.cpp`, tests `tests/ts_person_slice6.cpp`, hooks in
`src/hook/tables/cTSPerson.cpp`. 9 functions verified (`5,427 B`, `original_calls: []`):
- Mood-entry partial-sort helpers & calculator: `MakeMoodEntryHeap` (`0x50e8f0`, 507 B), `PopMoodEntryHeapHole`
  (`0x50f340`, 388 B), `PartialSortCopyMoodEntries` (`0x510530`, 711 B), `cTSPerson::UpdateMoodFromEntries` (`0x5200d0`,
  646 B). Identifies `cTSPersonITS::mUnidentified5BC` (`+0x5bc`, primary `+0x8ac`) as `MoodEntryVector` (28-byte entries
  with `mScore` at `+0x0c`, `mBonus` at `+0x10`, `mMask` at `+0x18`, local top-3 vector backed by `GZServiceAllocator`).
- Action-stats record constructor: `ActionStatsRecord::ActionStatsRecord` (`0x526240`, 1,171 B, 0x54 bytes; CRT-backed
  `cRZString` object/interaction names defaulting to `"Self"`/`"Idle"` when `FindRecord` returns null).
- Close / visible people maintenance: `cTSPerson::UpdateClosePeople` (slot 359, `0x522e40`, 686 B) and
  `cTSPerson::UpdateVisiblePeople` (slot 360, `0x523fe0`, 954 B), plus `cEdithObjectModule::GetPersons` (slot 45,
  `0x4283e0`, 7 B, returning `&mPersons` at `+0x1a70`). `mClosePeople` (`+0x32c`) and `mVisiblePeople` (`+0x334`) are
  `std::set<int16_t, std::less<int16_t>, GZServiceAllocator<int16_t>>` (matching `0x4051c0`/`0x510470`/`0x197100`);
  `mUnidentified33C`/`mUnidentified33D` gate `OnClosePeopleChanged` (slot 363) and `OnVisiblePeopleChanged` (slot 364).
  `shared_vf_512840` (`0x512840`, 7 B) is folded across unrelated `cTSPerson` and `cEdithMTObject` vtables and left
  unhooked; callers dispatch virtually through `cITSPerson::GetSimObject()`.
- Cooldown ticker: `cTSLearnedBehaviors::TickTargetCooldown` (`0x55d360`, 357 B; decrements data table 7 key 2 on
  `mTarget` when key 1 is nonzero and owner2 word `0x18` bit `0x200` is clear).
- Selective coverage: 205/206 lines on `cTSPersonSlice6.cpp` (only folded epilogue `return;`), 1/1 line on
  `cEdithObjectModule::GetPersons`. 41/41 frozen mutants killed (0 survived, 0 invalid; `build/mut_261221l.json`,
  `build/m261221l_final3.log`).

## Lane 261221k: cTSPerson Slice 7 (`OnRunFinished` slot 343 + `UpdateMoodFromInventory` + `ActionStatsTracker`; 2026-12-21)

`src/ts/cTSPersonSlice7.cpp`, tests `tests/ts_person_slice7.cpp`, hooks in `src/hook/tables/cTSPerson.cpp`. 6 functions
verified (`3,453 B`, `original_calls: []`):
- `cTSPerson::OnRunFinished` (slot 343, `0x51e320`, 406 B): marks `mVisibleDirty` (`+0x354`, primary `+0x644`), updates
  motives and inventory mood every 60 ticks (`mLastMotiveUpdateTick` at `+0x004`, primary `+0x2f4`) when Person Data
  `0x1d == 0`, increments Person Data `0x1b`, applies `mMotiveIncs` when `int16_t(PersonData[0x1d]) < 2`, calls
  `mLearnedBehaviors->TickTargetCooldown()`, clears Person Data `1` when nonzero, records action stats when
  `ActionStats().mEnabled != 0`, refreshes close/visible people (slots 359/360), and calls `NotifyWantFearService`
  (slot 365) when initialized and mirrored Person Data `0xb0` or `0xb2` changed.
- `cTSPerson::UpdateMoodFromInventory` (`0x523970`, 1,067 B): gates on dirty/`mInventoryMoodUpdated` (`+0x604`, primary
  `+0x8f4`), prunes inactive expired mood tokens when `TokenCount() > 1000` (down to `remaining < 100`), steps token
  property 10 by `abs(prop9)` clamped between `prop7` and `prop8`, rebuilds `mUnidentified5BC` (`MoodEntryVector` backed
  by `GZServiceAllocator`), calls `UpdateMoodFromEntries()`, and optionally posts `cRZMessage2Standard` (`0xea990d2`).
- Action-stats tracker (`0x10dacc0`, `0x1c` bytes, zero-initialized `.bss` tail of `.data`, XC slot 231 atexit
  `0xd930d0`): `ActionMotiveSnapshot::ActionMotiveSnapshot` (`0x5266e0`, 288 B, `0x38` bytes),
  `ActionStatsRecord::~ActionStatsRecord` (`0x526930`, 164 B), `ActionStatsTracker::FindOrCreatePersonState` (`0x526c90`,
  398 B, `0x234`-byte `PersonActionState`), and `ActionStatsTracker::RecordPersonAction` (`0x5275c0`, 1,130 B, `0x50`-byte
  `ActionStatsSample` records). Pure MSVC STL helpers (`0x50d880`, `0x50d0e0`, `0x525940`, `0x525ad0`, `0x525d20`,
  `0x525f50`) and cross-family `shared_vf_512840` (`0x512840`) are left unhooked.
- Selective coverage: 194/194 lines on `cTSPersonSlice7.cpp` (100%, 0 missed). 23/23 frozen mutants killed
  (`build/mut_261221k.json`).

## Lane 261221n: `cTSObject` compiler-vtable conversion (Cluster 1 `lot_tick` A2; 2026-12-21)

`src/ts/cTSObject.h`, `src/ts/cTSObjectAdapters.cpp`, `src/ts/cTSObjectCtor.cpp`, `src/simantics/cEdithObject.h/.cpp`,
`src/hook/tables/{cTSObject,cTSPerson,SimAnticsTreeSim}.cpp`, `tests/vt_pairs.cpp`, `tests/ts_object_vtable.cpp`:
- Converted `cTSObject` from manual `WriteVTable` + non-virtual methods into a real standalone-shape virtual C++ class
  inheriting `cITSObject` (`+0x00`, 359 slots, `0xdd2f0c`) and `cEdithObject` (`+0x04` `cITSTreeSim` 50 slots
  `0xdd34ac`, `+0x08` `cRZUnknown` 6 slots `0xdd3578`, `+0x74` `cIEdithObject` 14 slots `0xdd3594`) with exact
  `sizeof(cTSObject) == 0x2f0` and **zero image references** in `cTSObject::cTSObject` (`0x52c4b0`), `ShowErrorReport`
  (`0x52a670`), and `FormatTreeError` (`0x5290e0`).
- Resolved the 5 multiple-inheritance slot collisions cleanly: renamed `+0` slot 236 to `RunObjectToCompletion`
  (keeping `+4` slot 36 `RunToCompletion`), and renamed the 4 colliding `cEdithObject` `+4` component slots (43, 44,
  46, 49) to `ShouldComponentsSkipReset`, `LoadOrQueueComponentModels`, `OnComponentsPhaseAdvance`,
  `SaveComponentsToFileRef` (preserving `cEdithObjectAdapters::*` names). Implemented all 25 folded `shared_vf_*`
  `+0` overrides cleanly on `cTSObject` without hooking cross-family bodies.
- Retired the `cITSObjectAttachment` placeholder: `mAttachment` (`+0x1c8`) is now typed directly as
  `cITSRelationshipTable *` calling `mAttachment->Clear(false)` in `Detach`.
- Migrated all virtual RVA hooks across `src/hook/tables/cTSObject.cpp` (327 qualified non-virtual `__fastcall`
  `cTSObjectAdapters::*`, including guaranteed-elision sret `QueryNodePosition`), `src/hook/tables/cTSPerson.cpp`
  (14 `cTSPersonAdapters::*` + `MemberAddress<&cTSPerson::...>()`), and `src/hook/tables/SimAnticsTreeSim.cpp`
  (`CallTree`, `RunToCompletion`, `RunNode`, `EdithMTObjectQueryInterface`).
- Registered all 4 `cTSObject` compiler vtables in `tests/vt_pairs.cpp` and proved full ABI/vtable/cross-face IUnknown/
  26-folded-slot/secondary-face/adapter-trap/`cTSPerson`-override parity in `tests/ts_object_vtable.cpp` alongside
  the full 4-way populated ctor×dtor matrix in `tests/ts_object_ctor.cpp`.

## Lane 261221q: cTSPerson Slice 8 (primary overrides + 9 pure-leaf `cITSPerson` slots + `0x54b020` + `0x4281a0` + Slice 6/7 `freefn` cleanup; 2026-12-21)

`src/ts/cTSPersonSlice8.cpp`, `src/simantics/cEdithObjectModule.cpp`, tests `tests/ts_person_slice8.cpp` +
`tests/ts_object_vtable.cpp`, hooks in `src/hook/tables/cTSPerson.cpp` and `src/hook/tables/cEdithObjectModule.cpp`. 14 functions verified (`2,721 B`,
`original_calls: []`, `shape.py` 0 findings on `cTSPersonSlice6.cpp`, `cTSPersonSlice7.cpp`, `cTSPersonSlice8.cpp`, and
`cEdithObjectModule.cpp`):
- 3 primary `+0` `cTSPerson` overrides (all marked `override` matching `cTSObject`, hooked via qualified
  `cTSPersonAdapters`, and verified via live `cITSObject*` virtual dispatch in `TSObject_PersonOverrideRegression`):
  `SetFacing` (slot 170, `0x51e7e0`, 5 B), `SetPosition` (slot 171, `0x520a90`, 28 B), and `DecayNeedStep` (slot 259,
  `0x513170`, 105 B; decrements Person Data `0xc8` while `> -10` in kind 5/6/7 neighbourhoods, then calls
  `cTSObject::DecayNeedStep` and `UpdateMoodFromInventory(true, true)`).
- 9 `+0x2f0` (`cITSPerson`) pure-leaf methods + `cTSPerson::HasMarker0xCB` (`0x54b020`, 33 B): `PassesMarker0xCBCheck`
  (slot 53, `0x51bfb0`, 47 B), `GetNextLinkedConstant` (slot 62, `0x51a7d0`, 254 B),
  `GetAdjustedNextLinkedConstant1003` (slot 63, `0x518e60`, 879 B; BCON `0x1003` adjusted by inventory tokens
  `0x74bf3b69` and `0x53fea775`), `GetLinkedFemaleTextOffset` (slot 67, `0x5195a0`, 286 B), `GetLinkedObjectInfo`
  (slot 68, `0x519a40`, 87 B), `GetLinkedText1`/`GetLinkedText2` (slots 69/70, `0x519aa0`/`0x5198e0`, 335/338 B;
  per-slot static `cRZString` loading STR# `0x93`), `GetObjectBonus` (slot 79, `0x51a980`, 171 B; reads owned statics
  `ts2_rva_10dac48` and `ts2_rva_101452c`), and `CopyMoodEntries` (slot 143, `0x519c70`, 93 B; `MoodEntryVector` backed
  by `GZServiceAllocator`, verified via `0x525480 -> 0x50f680 -> 0x50d0e0 / 0x524730`).
- `cEdithObjectModule::FindObjectWithGuid` (slot 42, `0x4281a0`, 60 B): looks up the definition via
  `TSGlobals()->GetObjectDefTable()->FindRecord(guid)` and returns the first object from `GetObjectsOfDefinition` (slot
  34).
- Moved the 3 `__fastcall` ctor/dtor hook adapters (`ConstructActionStatsRecord`, `ConstructActionMotiveSnapshot`,
  `DestructActionStatsRecord`) out of `cTSPersonSlice6.cpp` and `cTSPersonSlice7.cpp` into `cTSPersonHookAdapters`
  (declared in `src/ts/cTSPerson.h`, defined out-of-line in `src/hook/tables/cTSPerson.cpp`), keeping both direct and
  hooked adapter paths differentially tested while bringing Slices 6, 7, and 8 to 0 `shape.py` findings.

## Lane 261221t: cTSPerson Slice 11a + `WantMemoryStore::CollectMemoriesForGuid` + retiring `0x3b1d10` (2026-12-21)

`src/ts/cTSPerson.h`, `src/ts/cTSPersonSlice11.cpp`, `src/ts/cTSWantSimulator.h/.cpp`, tests
`tests/ts_person_slice11.cpp`, hooks in `src/hook/tables/{cTSPerson,cTSWantSimulator}.cpp`. 4 functions verified
(`4,764 B`, `original_calls: []`, `shape.py` 0 findings on `cTSPersonSlice11.cpp` and improved on
`cTSWantSimulator.cpp`, retiring both `#4` `0x3b1d10` and `#5` `0x550ff0` link blockers):
- `cTSPerson::CollectReachableRooms` (primary slot 367, `0x517030`, 2,824 B; `cTSPerson`-only slot past `cTSObject`'s
  359 slots): BFS from `startRoom` across partition adjacency (`cIWorldDB::GetPartitions()->AdjacentRooms`) and passable
  group-`0xf` portals (`cEdithObjectModule` slot 32), running portal check trees (`RunTree` with 9-word argument block)
  when `leadObj->GetAttribute(0x16) & 4` is set. Preserves `ORIGINAL-BUG` (`0x5177fd..0x517853`: `entryPart`/`exitPart`
  initialised to `portalObj` so the multi-tile host scan exits on iteration 0). `ReachableRoomSet` output and
  `PortalObjectSet` snapshot copy use `GZServiceAllocator`; local BFS containers use CRT `std::allocator`.
- `cTSPersonITS::GetInteractionFactor` (`cITSPerson` slot 78, `0x517b90`, 981 B): computes the autonomy bias multiplier
  from furious-Sim preference (`mFuriousSimRows` `+0x5a8`), group-outing joinable tuning (`mGroupJoinMembers` `+0x5a0`
  with `operator[]`, `mGroupLeaderSimRow` `+0x5b0`), and linear-falloff spatial bias regions (`mAutonomyBiasRegions`
  `+0x594`), raising positive/negative totals to `ts2_rva_1014534`/`ts2_rva_1014538` with a `0.0001f` floor. Typed the
  entire `+0x594..+0x5b1` region in `cTSPersonITS` (all three containers use CRT `std::allocator`).
- `cTSPersonITS::IsPrimaryOwnerOf` (`cITSPerson` slot 144, `0x51c530`, 713 B): returns whether this Sim has strictly more
  column-1 uses (`cITSRelationshipTable`) than every other Sim on a single-tile or multi-tile object (`0x5a6216f6`)
  whose flag `0x19` bit 0 is set.
- `WantMemoryStore::CollectMemoriesForGuid` (`0x550ff0`, 246 B): iterates `byGuid[guid]` (`operator[]`) and appends
  counted non-hidden memories to `out`. Switched `cTSWantSimulator::AddDefaultMemory` (`0x486310`) off `0x550ff0` and
  switched `NewMemoryNode` off `0x3b1d10` onto `GZServiceAllocator<MemoryNode>`, clearing both `0x3b1d10` and `0x550ff0`
  from `original_calls` in `db/status/cTSWantSimulator.jsonl` and retiring both from `ts2host.map`. All 12 STL/allocator helper RVAs (`0x3b1d10`, `0x41e2f0`,
  `0x421ba0`, `0x42d5f0`, `0x50e230`, `0x50e500`, `0x50ffe0`, `0x5101c0`, `0x511e10`, `0x511ef0`, `0x524ce0`,
  `0x550b90`) confirmed pure MSVC STL / `GZServiceAllocator` instantiations (unhooked).
- Selective coverage: 146/146 lines (100%, 0 missed) on `src/ts/cTSPersonSlice11.cpp` and 100% on
  `WantMemoryStore::CollectMemoriesForGuid` (`src/ts/cTSWantSimulator.cpp`).

## Lane 261221aa: `cTSWantSimulator` 11 bottom-up leaf blockers & prerequisites (2026-12-21)

`src/ts/cTSWantSimulator.h`, `src/ts/cTSWantSimulator.cpp`, `src/ts/cTSWantSimulatorDump.cpp`,
`src/ts/cTSWantSimulatorLeaves.cpp`, tests `tests/ts_want_simulator_leaves.cpp` (plus StandIn updates in
`tests/ts_want_simulator_gf.cpp`), hooks in `src/hook/tables/cTSWantSimulator.cpp`. 11 functions verified
(`2,888 B`, `original_calls: []`, `shape.py` 0 findings on `cTSWantSimulatorLeaves.cpp`):
- `WantRefList::Assign` (`0x483930`, 294 B, `#7` link blocker): `std::vector<counted ptr>::_Assign_counted_range`
  over `GZServiceAllocatorBase::AllocateWords` / `FreeThroughAllocatorService`. Switched `cTSWantSimulator.cpp:1009`
  (`QueueSimUpdate` `0x494870` -> `original_calls: []`) and `cTSWantSimulatorDump.cpp:112`.
- `WantQuoteCsv` (`0x498d20`, 731 B, `#15` link blocker): constructs a `cRZString` copy, doubles `"` to `""`, and wraps
  non-empty text in `"..."`. Switched `cTSWantSimulatorDump.cpp:475,476`.
- `WantCompareByIdAsc` (`0x487bc0`, 28 B, `#8` link blocker): ascending signed `cITSWantInstance::GetId()` (slot 24).
  Switched predicate address at `cTSWantSimulatorDump.cpp:225`.
- `WantCompareByWeightDesc` (`0x487b90`, 45 B): descending float `cITSWantInstance::GetWeight()` (slot 25, `seta`).
- `WantCopyMemoryNodes` (`0x484fe0`, 110 B): copies `count` `MemoryNode::memory` pointers with `AddRef` and throw
  rollback.
- `WantRefList::AssignFromMemoryNodes` (`0x4850c0`, 320 B, `#10` link blocker): assigns `WantRefList` from intrusive
  `MemoryNode` ring `[first, last)`. Switched `cTSWantSimulatorDump.cpp:223`.
- `WantMemoryStore::CollectMatchingMemories` (`0x551220`, 254 B): appends non-transient memories for `wantNode`'s
  definition id that match `wantNode` and are parameter-compatible with `param` (reusing `MemoryList` /
  `GZServiceAllocator<MemoryNode>`).
- `MemoryList::~MemoryList` (`0x485a20`, 127 B): hooked via `MemoryListDestructAdapter` in
  `src/hook/tables/cTSWantSimulator.cpp` to the existing destructor in `src/ts/cTSWantSimulator.cpp`.
- `WantGetSecondaryAspiration` (`0x54add0`, 174 B): looks up token `0x53d08989` in `person->GetSimInventory()`
  (slot 146) and returns property `0` or `-1`. Switched `cTSWantSimulatorDump.cpp:268`.
- `WantLerpFactor` (`0x499110`, 108 B): clamped linear interpolation factor in `[0.0f, 1.0f]` (`min == max` returns
  `1.0f` when reached).
- `WantBuildInstanceParam` (`0x491e80`, 697 B): constructs `WantInstanceParam` from `cITSWantNode` and optional
  ancestor chain (cases 0..6, default).
- `cTSWantSimulator::DumpScoredWants` (`0x489210`) `original_calls` reduced from 10 to 5 (`0x4978e0`, `0x492160`,
  `0x495650`, `0x484e00`, `0x4865b0`). Unhooked STL/folded helpers confirmed: `0x4841d0` (`_Insertion_sort`),
  `0x484a50` (`_Adjust_heap`), `0x498990`, `0x550b90`, `0x551930`, `0x3b1d10`, `0x54fc20`, `0x23e5c0`.

## Lane 261221ad: cTSPerson Slice 10a (leaves under slots 59, 122, 123, 150 and 334; 2026-12-21)

`src/ts/cTSPersonSlice10Prereqs.cpp`, `src/ts/cEdithObjectRoomConnectivityGraph.{h,cpp}`,
`src/simantics/cEdithObjectModule.{h,cpp}` and `src/world/ObjectPlacement.{h,cpp}`, tested by
`tests/ts_person_slice10_prereqs.cpp`. 6 functions, `original_calls: []`:
- `cTSPerson::RebuildAutonomyBiasRegions` (`0x5224d0`): turns the furious (`0xcf505ab0`), group (`0xef5079e1`) and
  attraction (`0x2f4d6811`) tokens of an inventory into `mAutonomyBiasRegions`, one region where each named Sim stands.
  `GetInteractionFactor` (slice 11a) reads them back. Sims that are off the lot or not available make no region; group
  tokens count only for the group leader, and group and attraction tokens are skipped for a Sim this person is furious at.
- `cEdithObjectModule` slots 50 `TryQueuedActionsWith` (`0x4252f0`) and 53 `GetRoomConnectivityGraph` (`0x428330`,
  field `+0x1b30`).
- `cEdithObjectRoomConnectivityGraph::CollectReachableRooms` (slot 0, `0x427970`): breadth-first walk over the module's
  cached room graph. A portal with attribute `0x16` bits 2-3 set asks its check tree (function 0xf). Nodes carry
  the stamp of the last walk instead of being cleared; ORIGINAL-BUG (`0x4279f1`): the walk on which the stamp wraps to 0
  finds nothing. This is the cached counterpart of `cTSPerson::CollectReachableRooms` (`0x517030`), which walks the
  partitions themselves. The rest of the class: lane 261221ak below.
- `ObjectPlacement::ValidateInPlace` (`0x7e87a0`) and `ValidatePartInPlace` (`0x7e88a0`): whether an object, all its parts
  included, may stay where it is, in its container's slot or on the ground.

Six STL callees were identified by algorithm (not byte-matched) and left unhooked: `0x524a70` (`deque::erase(first, last)`),
`0x50d180` (`deque::_Assign_range`) over counted pointers (matching `RefCountedDeque`), `0x42ddf0` / `0x42e070`
(`_Hash::_Unchecked_erase` / `clear` of `ReachableRoomSet`, freeing via `FreeThroughAllocatorService`), `0x50e060`
(`std::vector<AutonomyBiasRegion>::_Emplace_reallocate` in `0x5224d0`), and `0x420bd0` (`std::list` / `std::vector`
allocation/growth throwing `_Xlength_error` in `0x427970`). Evidence: `notes/feedback/261221ad.md`.

## Lane 261221af: the want update steps and `DumpScoredWants` closed (2026-12-21)

`src/ts/cTSWantSimulatorScoring.cpp` (new), `src/ts/cTSWantSimulatorDump.cpp`, `src/ts/cTSWantSimulator.h`; tests
`tests/ts_want_simulator_dump_closure.cpp` (new) and the stand-ins of `tests/ts_want_simulator_gf.cpp`. 8 functions
verified (8,929 B, `original_calls: []`), and `cTSWantSimulator::DumpScoredWants` (`0x489210`) has no original calls left.

How a sim's wants are chosen (`RunUpdate` `0x4880b0`, `0x48ceb0` and the dump run the same steps):
1. `GatherCandidates` (`0x4978e0`): each want tree's root is matched against the sim's memories
   (`WantMemoryStore::CollectMemoriesForNode` `0x5510f0`), and each match is followed down through later memories within the
   child's lifetime. A visible child the chain could go on with is a candidate, and so is a root without a memory (or one that
   regenerates). It works in time slices: `false` means call again; a tree that takes 500 ms is given up.
2. `ScoreCandidates` (`0x492160`): `ScoreWant` (`0x4865b0`) puts the weighted mean of seven factors (age, aspiration, mood,
   personality, relationship, aspiration score, Person Data) into the node's score range, times the lifetime left. A factor
   marked "super zero" that comes out 0 excludes the want. A match on the secondary aspiration only counts for a tuned share.
3. `ChooseWants` (`0x495650`): keeps the locked wants and the ones still allowed, then `PlaceWant` (`0x495990`) gives each
   candidate with a positive weight its slot: that of a more general want for the same event, its previous one, or a free one.
   `PassesCheckTree` (`0x48dfe0`) runs the definition's SimAntics check tree, one answer kept per want for the pass.

- **Library code, not hooked:** `0x484e00` is `std::sort` over counted pointers: insertion sort up to 32 elements
  (`0x4841d0`), the ideal count shrinking by `(i >> 1) + (i >> 2)`, the heap sort fallback (`0x484a50`), the median partition
  (`0x4843f0`) and recursion into the smaller side. `0x484120` and `0x550b90` are map lookups, `0x3b1d10` a list node.
- **The check answers' map** (`mRefMapA8`, `0xa8`) is ordered by `0x486280` (definition id, then parameter value and extra,
  signed), not by address. The member is still declared with the address order and read through `CheckResults()`.
- `mUnidentified110`: non-zero scores every want by the middle of its range only. `ChooseTestWants` (`0x48ceb0`) sets
  it while it runs.

## Lane 261221ag: cTSPerson Slice 10b (slots 59, 122, 123, 150 and 334; 2026-12-21)

`src/ts/cTSPersonSlice10.cpp`, tested by `tests/ts_person_slice10.cpp`. 7 functions, `original_calls: []`:
- `cTSPersonITS::PushInteraction` (cITSPerson slot 122, `0x512120`): where every interaction enters a person. One of the
  sub-queue type goes to `mActionQueue` and is refused unless the current interaction allows a sub queue; the rest go to
  `mPendingQueue`. Entries from the first of lower priority on are cancelled to make way; an interaction with flag 1 goes
  to the front and cancels nothing. Index -2, or a table entry marked to run immediately, skips the queues: the check
  tree runs, then the action tree on the spot (`cITSTreeSim::CallTree`), with Person Data 0x21 and 0xa6 replaced
  meanwhile. Only one such interaction runs at a time, game-wide (`0x10daca8` the interaction, `0x10dacac` its person);
  what it queues with flag 6 takes its name.
- `cTSPersonITS::CancelInteraction` (slot 123, `0x51fa30`): by serial, the first of: the current interaction (flag 8 asks
  its tree to end; interaction 0x21 is pushed unless an interrupt is pending; the selected one and the whole action queue
  are cancelled with it), the selected one, all pending entries of that serial, all action entries of that serial.
- `cTSPerson::HandleObjectReset` (primary slot 334, `0x51c800`): a null object resets the person itself. A person reacting
  to the object, or naming it in Person Data 0x9d or 0x50, starts over: routing stopped, the tree frames of its reactions
  popped, put back in its container or on the nearest free place (same room, then any; the middle of the lot when it was
  off it), main tree restarted, a fresh interaction started. Every interaction stacked on the object is then dropped, and
  those with it as group object leave their group.
- `cTSPersonITS::SetSearching` (slot 59, `0x522470`): rebuilds the three things the autonomy bias reads from the person's
  neighbourhood inventory: `RebuildFuriousSimRows` (`0x522ab0`), `RebuildGroup` (`0x522c80`) and
  `RebuildAutonomyBiasRegions` (`0x5224d0`, slice 10a). The first two are this class's own code, not library
  instantiations. `RebuildGroup` finds the leader's Sim row and, when the flag is set, who else of the group is doing what,
  keyed by (object, entry) of their interaction (Person Data 0x50, 0x15).
- `cTSPersonITS::CollectReachableRooms` (slot 150, `0x516fd0`): clears the set and asks the module's room graph.

`RefCountedDeque` gained `PushFront`, `TruncateFrom` (for the toolchain's `erase`, `0x524a70`) and `Assign` (for
`_Assign_range`, `0x50d180`). `0x42e070`, `0x42ddf0`, `0x4051c0`, `0x511ef0` and `0x5103b0` are library code: not hooked.

### cTSPerson slice 11b: the autonomy search's debug dump (lane 261221ah)

`src/ts/cTSPersonSlice11b.cpp`, tested by `tests/ts_person_slice11b.cpp`. 3 functions, `original_calls: []`:
- `cTSPersonITS::DumpScoredInteractions` (cITSPerson slot 24, `0x5144a0`): with testing cheats on, writes the last search
  to `<name><id>_ScoredInteractions_<ticks>.xls` (tab-separated text) in the current folder: a summary, the motives now
  and at the search (`mSnapshotA`, `mSnapshotB`), each scored (`mCandidates`) and failed (`mRejected`) interaction, then
  `cTSObject::DumpObjectDetails` and `DumpLotObjects`. It then opens the file with the shell unless the debugger service
  is absent or holds reports back (its slot 5).
- `cTSPerson::DumpScoredInteraction` (`0x5131e0`): one interaction: a header, a row, and the advertisements by motive.
  People get minimum, maximum and personality type (`ScoreRecord::mTableAds`); pets get a row for each alternative of
  each of their five traits (`mTraitAds`). A relationship line follows when `mSkillValues[2]` is not -1.
- `cTSPerson::GetMotiveDebugName` (`0x54a890`): the 16 motive names by id.

The headings say what some fields hold: `mSkillValues` is long-term score, short-term score, relationship bits and family
relation; `mSearchTime` is the "Base Happy" value and `mChosenInput` the "Check Trees" count; `ScoreRecord::mFlags` 4 is a
failed check tree and 0x10 a removal because of dynamic interactions. `cDebugStream::mUnused` holds a title here.

## Lane 261221ak: the room connectivity graph finished (2026-12-21)

`src/ts/cEdithObjectRoomConnectivityGraph.{h,cpp}`, `src/simantics/cEdithObjectModule.{h,cpp}` and
`src/simantics/cEdithMTObject.{h,cpp}`, tested by `tests/ts_room_connectivity_graph.cpp`. 5 functions,
`original_calls: []`; the graph is now a concrete class with the compiler's own vtables:
- `cEdithObjectRoomConnectivityGraph::Rebuild` (slot 2, `0x424850`): one node for each room the partition manager lists
  (kind 2) and one for outside (room 0); an edge without a portal to each neighbour the partitions name; then the edges
  of the portals (object group 0xf), which each portal lists itself (`cTSObject` slot 232). Portals off the lot, or with
  slot flag 1A, add none. `Clear` (slot 1, `0x425340`) empties it and keeps the node buffer. The constructor has no address:
  it is inlined in the module's (`0x421822`). The deleting destructor is `0x422890`, reached by the thunk `0x422851`.
- `cEdithObjectModule::GetObjectGroup` (slot 32, `0x427e50`): one of 57 sets of counted objects (`+0x1ae4`).
- `cEdithMTObject` slot 232 (`0x548630`): a part's portal links are those of the whole object (its lead part), which is
  asked through slot 349 with this part's object id.

Library callees left unhooked are listed with their evidence in `notes/feedback/261221ak.md`.

## Lane 261221an: `cTSWantSimulator` Slice A, events, scores and slots (2026-12-21)

`src/ts/cTSWantSimulatorSlots.cpp`, tested by `tests/ts_want_simulator_slice_a.cpp`. 24 functions, `original_calls: []`. Four
slots of the class are still the game's: 58 `0x4908e0`, 59 `0x494a70`, 60 `0x490300`, 61 `0x48ca60`.

What happens when a want's event does (slot 34 `ForEachWantOf`, `0x491960`):
1. A definition with a sim array tree is about the sims that tree names (`CollectSimArray` `0x48dcc0`: the tree leaves an
   object id, the object's first array is the list); any other is about the sim given.
2. `RecordEvent` (`0x491140`), per sim: the event becomes a memory. The lifetime want, if it matches and has no id yet, gets
   one and stays. Every want or fear that matches is worth its score and influence and leaves its slot. Before the first one
   goes, `SnapshotWants` (`0x4963e0`) keeps the sim's lists in +0x50 and +0x58 and clears their ids, unless the sim already
   waits for an update.
3. `ApplyScore` (`0x487250`) gives the sum to the live person, or to the neighbour when the sim is away: aspiration value
   within the age's thresholds (skipped for a live sim whose aspiration is fixed), a tenth of it as reward points, influence
   times the "Boundless Influence" tuning when the sim has that perk. A sim away gets the influence twice (an original bug, kept).
4. `RunFeedbackTree` (`0x491bb0`) hands the definition's feedback tree 13 words: the want, its worth, the aspiration before.

The rest:
- The aspiration score (-100..100) and the value behind it convert through seven thresholds per age (`mLevelTables`):
  `ScoreForValue`, and `ValueForScore` (slot 43, `0x492840`) the other way. Slots 39 and 40 set them for a neighbour or a person.
- Slot 36 `RecheckWants` (`0x494540`) empties the slots of wants no longer allowed. Slot 50 `SetSlotCounts` (`0x496010`)
  changes how many slots a sim has.
- `ChooseLifetimeWant` (`0x487790`): one of the default wants the sim may have, at random or the one after the present one.
- Slot 54 `ValidateDefinitions` (`0x497590`) loads every definition's icons, texts and trees; the release build reports nothing.
- **Library code, not hooked:** `0x486050` and `0x486110` are `std::map::operator[]`.

## Lane 261221ai: cTSPerson Slice 12, construction, destruction and the five vtables (2026-12-21)

`src/ts/cTSPersonCtor.cpp`, tested by `tests/ts_person_ctor_dtor.cpp`: the constructor (`0x510c50`), the destructor
(`0x511990`), the deleting destructor (`0x512090`), and slots 161, 163 and 164 of the cITSPerson face with the three
`cTSLearnedBehaviors` methods behind them (`src/ts/cTSLearnedBehavior.cpp`). `original_calls: []`. No cTSPerson slot calls
the original any more.

- **Vtables.** All five are the compiler's: `cTSPerson` derives from `cTSObject` (+0 368 slots, +4 50, +8 6, +0x74 14), and
  the +0x2f0 face is the member `mITS`, a `cTSPersonITS` that implements the 172-slot interface `cITSPerson`. It is a member,
  not a base, because its fields are named relative to it all over the slices; `Person()` goes back to the person.
- **Constructor.** After cTSObject's: two interactions from GZCOM (current, previous; left null when there is no class),
  the motives, Person Data cleared, the application's option mask fetched by the first person made (`0x1014408`, guard
  `0x10dac28`), the routing aggregate added as a component, and the learned behaviours. Left as the allocator gave them:
  the action string fields, `mReactionCountSelected`, the action parameters and the other fields without an initialiser in
  `cTSPerson.h`.
- **A person counts itself** through its motives and its learned behaviours (`SetPerson`, `SetTarget`). Its last holder can
  only delete it after those two are gone.
- **Learned behaviours.** `HasKind` (`0x55cfe0`): any known behaviour of the kinds asked for. `CollectRequiredCommands`
  (`0x55c810`): the pet commands the linked object's constants 0x1004 name (pairs of command number and level) up to one
  level above the person's, less the ones known at score 1000. The number to GUID map (`0x10db07c`) is filled from the object
  definitions on first use. `IsTargetCoolingDown` (`0x55d1d0`): data table 7, key 1 set and key 2 above 0
  (`TickTargetCooldown` counts it down).
- **Callees not hooked.** `0x511580`, `0x5116d0`, `0x511500` and `0x511820` are `std::vector` destructors (reactions, score
  records, recent actions, and one recent action's body) and `0x2e57d0` is the allocator service's 16-byte node allocation:
  compiler or library code that our containers instantiate for themselves. `0x4043a0` is a counted-pointer setter folded
  across unrelated classes.
- **Hooks.** Every row of `src/hook/tables/cTSPerson.cpp` on a virtual member goes through `FACE_SLOT` / `PERSON_SLOT`, a
  qualified call: `&cTSPerson::Method` would be a virtual call, and on the game's object that is the hook itself.
  `TSPersonVtable_HooksNeverLoop` checks it for every slot of the five tables.

## Lane 261222b: `cTSObjectSlice13b.cpp` & `cTSObjectSlice13c.cpp` shape cleanup (9 -> 0 findings; 2026-12-22)

Eliminated all 9 `shape.py` findings across `src/ts/cTSObjectSlice13b.cpp` (1 `ptrword` -> 0) and
`src/ts/cTSObjectSlice13c.cpp` (2 `freefn` + 6 `ptrword` -> 0), preserving exact ABI and layout:
- `src/ts/cTSNeighborManager.h` / `cTSObjectSlice13b.cpp` / `tests/ts_object_slice13b.cpp`: changed
  `cITSNeighborManager::IgnoreRequest` (folded `ret 4` `0x300a0`) from `uint32_t` to `cIGZOStream *` and passed `out`.
- `src/ts/cTSObject.h` / `cTSObjectSlice13c.cpp`: moved `RemoveDoorFootprintPortalEdges`, `AddStairLandingObstacles`,
  `FindClosestPortal`, and `struct PortalEndpoint` into `private:` members of `cTSObject`.
- `src/ts/cTSRouteManager.h` / `cTSObjectSlice13c.cpp`: added typed inline wrappers on `cITSRouteManager` for
  `AddPortal` and `AddLink` taking `const nPathPlanner::cPortalSideWords *` and typed `PortalBlockedCb` /
  `PortalClosedCb` pointers (exact Win32 ABI, existing raw `uint32_t` virtual slots and callers preserved). Packed side
  tags directly into `nPathPlanner::cPortalSideWords` via `PackSideTag`. **Deferred boundary debt:** the two inline
  wrappers still retain 7 `std::bit_cast<uint32_t>` pointer/fn-ptr-to-word conversions (4 in `AddPortal`, 3 in
  `AddLink`) until the virtual slot signatures and verified implementers (`cTSRouteManager.cpp`,
  `tests/ts_route_manager.cpp`, `standalone/lot_route_summary.h`) are typed directly.

## lot_tick: objects and a sim living on a lot without the image (lane 261222a; 2026-12-22)

`standalone/lot_tick.cpp` is the simulation's milestone program (9th noimage gate). `lot_tick_scenario.h` has the steps and
the lines compared, `lot_tick_world.h` the classes, services and stand-ins; `tests/lot_tick_acceptance.cpp` runs the same
steps with the original's classes. Lot 16 of N001: `108` answers, digest `a653ac05d94d319f`; the sim chooses the TV's
interaction 0 (score bits `3afbb8b5`).

What a scenario needs before shipped trees run without errors:
- **Globals.** A made `cTSSimulator` has undefined globals and counters until `Reset`. Global 10 is the lot in play; at 0 the
  sim's main tree (0x2001) goes to "CAS Main" (0x2160), which stands the sim still and sets person data 0x1d (needs
  stopped). The lot's own main loop starts with generic call 0x2f, which needs the sim's scene model.
- **Object data.** Every object needs its lead tile's id (data 0x13), or check trees that compare lead tiles stop. A sim
  needs an age (data 0x3a), or the age switch in its trees stops with error 0x3e.
- **Neighbour.** Operand owner 38 reads the sim's neighbour record: `cTSNeighborManager`, `cTSFamilyManager` and the
  family trees have to be there.
- **Model.** Primitives 0x69, 0x6a, 0x6b, 0x6c, 0x6e, 0x6f and 0x72 ask the model, whose answers here are "done".
- **Teardown.** A sim and its learned behaviours hold each other, and `Detach` does not part them: call
  `cTSLearnedBehaviors::SetTarget(nullptr)`, or the sim is never freed.

Services cache interface pointers in globals, so one process holds one loaded lot; the program repeats the scenario on it.
Left for a fuller lot: the real `cEdithObjectModule` as the object table, scene models, and a family in play.

An AddressSanitizer build (`/fsanitize=address`, STL annotations off, as in `docs/subsystems/world-lot.md`) gives the same
digest and has no finding, with `new_delete_type_mismatch` on or off.

## Lane 261221as: `cTSWantSimulator` Slice B, the want tree test tools and history files (2026-12-21)

`src/ts/cTSWantSimulatorSliceB.cpp`, tests `tests/ts_want_simulator_slice_b.cpp`. 8 functions, `original_calls: []`; with
them all 64 slots are ours. (`RunUpdate` `0x4880b0`, no slot, followed in lane 261222i, below.)

| Slot / RVA | Name | What it does |
| --- | --- | --- |
| 58, `0x4908e0` | `SaveTreeTestCase` | with exactly one want tree loaded: the selected sim's memories (`test<N>_history.csv`), the wants they give (`_result.csv`) and a copy of the wants folder's tree file (`_tree.xml`), in `<wants folder>Test\` |
| 59, `0x494a70` | `RunTreeTests` | each test replayed on a store of its own; a difference is written to `test<N>_failed.csv`; then the trees are reloaded |
| 60, `0x490300` | `LoadMemoryHistory` | a sim's memories replaced by those of `<first name><id>_history.csv` |
| 61, `0x48ca60` | `SaveMemoryHistory` | the memories written to that file, oldest first, then opened by the shell unless the debugger suppresses reports |
| `0x493730` / `0x4987c0` | `LoadTestWants` / `SaveTestWants` | the csv: a header (version 2, the store's clock, slot counts), a column line, one line per want (`*` = locked) |
| `0x48ceb0` | `ChooseTestWants` | an update run on empty slots that scores by the middle of each range, so it repeats |
| `0x1ad5f0` | `cRZString::SkipPast` (`src/rz`) | erases through the first separator |

- The slots have no caller but the vtable (`in_effect: "callers"`, trapped under `Hooks.cTSWantSimulator_Construct`);
  the four helpers are hooked.
- `+0x10c` is the store these tools work on (`mHistoryStore`).
- `DEVIATION(ub-fix)`: `0x4908e0` with no file in the wants folder appends whatever the listing's head node holds; ours
  appends nothing.

## Lane 261222i: `cTSWantSimulator`'s update closed (2026-12-22)

`src/ts/cTSWantSimulatorUpdate.cpp` (new), tests `tests/ts_want_simulator_finale.cpp` (new). No function of the class has an
original call left, and its 13 source files have no raw slot calls, offsets, image addresses or placeholder members.

`RunUpdate` (`0x4880b0`) takes one step of one sim's update; `Update` calls it once a tick with 5 ms, the functions that must
not leave an update behind (`StoreSimWants`, `DeleteSim`, `ResetMemories`, `FlushUpdates`) loop on it with 100 ms.

| `mUpdateState` | Step |
| --- | --- |
| 0 | takes a sim out of `mPendingSims`: the one asked for, else the selected sim, else the first. Its context, store, clock and the wants it had when it was queued (`mMap50` / `mMap58`) are set |
| 1 | `GatherCandidates` within the time given, until it is done |
| 2 | `ScoreCandidates` |
| 3 | `ChooseWants`; a sim without a lifetime want gets one |
| 4 | tells the UI, repeats the debug dump if asked, ages the memories; idle again |

- **Priority** (the queue's value): 0 and 1 replace the wants and the fears, 2 only the fears, a higher one fills empty slots.
- **Message `0x2d2fa4e6`** (live sims only, posted, object = the person): with priority 0 one without data; otherwise one per
  changed slot, the want slot in data 1 or the fear slot in data 2. An empty slot always counts as changed.
- **`mUpdateContext`** (`0xbc`) is one embedded `WantSimContext`; its destructor is `0x257a90`, its assignment `0x485e40`.
- **`AgeUnusedMemories`** (`0x4921e0`): `mRefMap98` maps each chain link to the memory it copies, `mOpenChainLinks` each tree
  node to the links that can still go on. A memory in no open chain is marked (`SetFulfilled`) by one update and made
  transient, so not saved, by the next; the default memory and wants with a level are kept.
- **Unreachable:** state 0 ends with `RestoreSimWants` for a sim without a person or a store, but `GetMemoryStore` has just
  made the store.
- **Library code, not hooked:** `0x498c80` is `std::map::find`, `0x472800` and `0x486050` are `std::map::operator[]`,
  `0x3b1d10` allocates a list node.

## Lane 261222e: `cEdithObjectModule` slice 1 (43 leaf slots)

`src/simantics/cEdithObjectModuleSlice1.cpp` (test `tests/edith_object_module_slice1.cpp`, hooks in
`src/hook/tables/cEdithObjectModule.cpp`): slots 0, 1, 6, 9, 26-28, 30, 31, 33, 36, 37, 39, 41, 43, 44, 46, 47, 49,
51, 52, 60-64, 69, 79, 95-104, 109, 111, 112 and the two thunks of the `+4` face. Names are tentative.

Layout (from the constructor `0x421310`):
- `+0x4` message target face; `+0x8` interaction groups, `[13 life stages][16 object functions]` of 0x20-byte maps
  (slot 49 copies their sizes; the annotation `GetFunctionTable` of slot 49 predates this).
- `+0x1a24` objects by number; `+0x1a3c` `std::list` of objects; `+0x1a70` persons; `+0x1a7c` selectable persons;
  `+0x1a94` routing slots; `+0x1aa0` queued entries (class unidentified, slot 7 is a state).
- `+0x1ab0` `std::unordered_map<id, nTSSG::cIEdithObjectModuleAggregate *>` of the attached scene modules (slots 95-104
  pass their calls on); `+0x1ad0` reference count.

The containers are declared by their MSVC layouts, because `standalone/` and tests read them through the module's fields;
the constructor builds the real ones (lane 261222zu, below).

## Lane 261222j: `cEdithObjectModule` slice 2 (31 slots)

`src/simantics/cEdithObjectModuleSlice2.cpp` (test `tests/edith_object_module_slice2.cpp`): slots 3, 5, 8, 12, 13, 19,
21-23, 25, 38, 40, 54-57, 66, 67, 71-78, 80, 81, 83, 86 and 93. Names are tentative.

Layout added:
- `+0x1a30` `std::vector` of one word per object number: low 16 bits a value (slots 71, 73; slot 72 puts it back into a
  tree frame), high 16 bits flags (74, 75; `cTSObject::HandleError` sets flag 4 through slot 74, which the generated
  interface calls `NotifyObjectError`).
- `+0x1a50` object numbers waiting to be deleted (slot 21), `+0x1a5c` numbers slot 19 flagged; both `std::vector<short>`.
- `+0x1a68` `std::map<int, std::vector<> *>` (slot 22, contents unidentified).
- `+0x1aa0` holds object dialogs (class `0x3798e2db`, iid `0x797ea13`; slots 76-78).
- `+0x1ad4` the message target's `MessageIdSet`; `+0x1adc` `std::map<int, cITSObjectGroup *>` (slot 83).

Behaviour worth knowing: slot 5 (save) returns 0; slot 8 keeps one instance of each object-type-7 definition in the
mask (none in build mode when definition field `0x1a` is set); slot 56 runs an event on objects stored in inventory
tokens by loading, storing and deleting each one.

## Lane 261222n: `cEdithObjectModule` slice 3 (16 slots)

`src/simantics/cEdithObjectModuleSlice3.cpp` (test `tests/edith_object_module_slice3.cpp`): slots 11, 20, 65, 68, 89,
90, 94, 105-107 and 113-118. Names are tentative.

Layout added: `+0x1aac` a byte set while an object dialog runs (slot 107 answers 1 and does nothing while it is set);
`+0x1b10` the message handlers, a `std::unordered_map<message id, std::unordered_map<object id, tree name>>`
(saved by slot 114, re-registered through slot 58 by slot 113 from save version `0xc4`).

Behaviour worth knowing:
- Slot 65 is the lot's value and contents summary: objects the lot reset would delete count as furnishings, others
  (only of definition field 45, or of object kinds `0xb` / `0xc`, with a catalog bonus) as unfurnished value; of a
  multi-tile object only the lead tile counts.
- Slot 89 reads the object ids from a saved object record (type `0x4f6fd33d`); slot 90 deletes it with the records of
  types `0xaf74f8cd` / `0xaf74f8e0` of the same instance. Both find the segment through the persist system's slot 34.
- Slot 115 drops every object group when the saved format is 1.

## Lane 261222t: `cEdithObjectModule` slice 4 (10 slots, 3 helpers and slot 48's second half)

`src/simantics/cEdithObjectModuleSlice4.cpp` (test `tests/edith_object_module_slice4.cpp`): slots 4, 24, 34, 48, 58, 59,
70, 82, 84 and 85, and `RemoveObject` (`0x42ab40`), `RemoveFromInteractionGroups` (`0x42b090`) and
`RemoveObjectMessageHandlers` (`0x42c5a0`). Names are tentative. `0x428259` is not a function of its own: it is slot 48's
body after the life-stage check (entered by the `jl` at `0x42824f`, sharing the frame), so it is in effect through the
slot 48 hook and trapped.

Layout added: `+0x1a14` a counted object and `+0x1a18` a `std::list` (both only released by slot 4, contents unidentified);
`+0x1a68` is `std::map<guid, vector of counted instances *>` (slots 22 and 34); `+0x1af0`
`std::unordered_map<object id, std::unordered_set<message id>>`, the reverse of the handlers at `+0x1b10`; each
`+0x8` interaction group is `std::unordered_map<object, std::vector<4-byte>>` over the allocator service.

`RemoveObject` takes an object out of, in order: its number slot, the pending and flagged delete lists, the object list,
the person list (then slot 35), the `+0x1a88` list (object kinds `0x12` / `0xd`), the interaction groups, 18 object groups
(a fixed list in the original's `.rdata` at `0xdc3ca0`; group `0x18` is listed twice), the `+0x1a44` vector, the
definition's instances, the dialogs, the message handlers, the attached modules (slot 99); then detaches it and drops
its object group when empty.

Library bodies reached by these slots, not hooked (our source uses the containers):
| RVA | instantiation |
|---|---|
| `0x41e030` | `std::vector<8-byte, allocator-service>::_Emplace_reallocate` (slot 48's output; also `0x559950`, `0xd005e0`, `0xd017c0`) |
| `0x41fef0`, `0x420350`, `0x420140` | `std::unordered_map` insert (`operator[]`) for the two handler maps and the inner tree names |
| `0x42e1c0`, `0x421000` | `std::unordered_map::erase` by key (inner tree names) and by iterator (a message's entry) |
| `0x422560`, `0x42e280` | `std::map::operator[]` and `erase(key)` for the object groups by id |
| `0x42e140` | `std::list::clear` over the allocator service |

## Lane 261222u: cEdithMTObject, slice 1 (2026-12-22)

`src/ts/cEdithMTObject.h`, `src/ts/cEdithMTObjectSlice1.cpp` (`src/simantics/cEdithMTObject.h` forwards to it), tested by
`tests/ts_edith_mtobject_slice1.cpp`. 42 rows, `original_calls: []`. The object is 0x314 bytes: cTSObject, then the
cIEdithMTObject face (interface 0x5a6216f6, 21 slots) at +0x2f0, the lead part's face (+0x2f4, null on the lead), the
next part's face (+0x2f8), the part's tile (+0x2fc: y, x, level) and the tile turned by the lead's facing (+0x308).
- The object overrides walk the parts from the lead: a part answers for the group (footprints go to the lead, flags
  are any part's, moves and notices reach each part).
- Face slots 16 to 18 keep the chain: join, leave, and refresh adjacency. Entry event 8 gets the mask of the eight
  neighbouring tiles that hold a part of the same group (0x549620).
- ORIGINAL-BUG: a saved lead id that names no object crashes the load (0x548991).
- 0x547a70 reads past the neighbouring object (0x547bc4) and guards a merge that never runs; neither is reproduced.
- The constructor, destructor and primary slots 201 and up followed in slice 2 (below).

## Lane 261222zb: `cEdithObjectModule` slice 5 (end of life and object records)

`src/simantics/cEdithObjectModuleSlice5.cpp` (test `tests/edith_object_module_slice5.cpp`): `Release` on both faces
(`0x42a9b0`, thunk `0x42a9ce`), the scalar deleting destructor (`0x422860`, slot 108), the destructor body
(`0x4221b0`, our destructor) and slots 87 (`0x423b30`, `StoreObjectRecords`) and 88 (`0x425af0`,
`LoadObjectFromRecords`). Names are tentative.

An object record is type `0x4f6fd33d`, the lot's group, an instance from `cTSInventory::ReserveObjectIds`: version 4,
the save version `0xd8`, the skin keys (type, instance, resource), the object count, each object's master GUID, then
per object its GUID, a word from `cTSObject` slot 105 (read back as the part count) and `WriteWithModel`. Versions
2 and 3 added the skin keys and the leading GUIDs. Materials (`TXMT`) and textures (`TXTR`) of the lot's group are
copied beside the record as types `0xaf74f8cd` / `0xaf74f8e0` (resource: the key's 1-based place in the list) and
copied back on load.

`0x421de0` is `std::list<T, GZServiceAllocator<T>>::~list` (the destructor's two lists): library code, not hooked.
`0x4228e0` is the `push_back` of the stack sink slot 87 hands to `cTSObject` slot 285 (vtable `0xdc42e0`), reached
only through it: not hooked either.

## Lane 261222zc: cEdithMTObject, slice 2 (2026-12-22)

`src/ts/cEdithMTObjectSlice2.cpp`, tested by `tests/ts_edith_mtobject_slice2.cpp`: 40 rows (38 primary slots, the
constructor 0x546be0 and the deleting destructor 0x546cc0), `original_calls: []`. The class is complete: it has a real
compiler vtable for all five faces, and construction stores no game static.
- Slots 359 to 362 are the class's own, past cITSObject's: set lead, set next part, set low state flags on the parts,
  centre of the parts' positions (integer sum, float division, truncated).
- The lead answers for the group: most slots on another part forward to the lead, then walk the chain. The lead counts
  `BeginPlacementChange` nesting; footprints come out on begin and go back on end unless a route wait is pending.
- `IsClosestTileForRoutingSlot` (slot 226): of the parts that have the routing slot and a cleanup tree, the one whose
  offset is shortest in x/y, the first of equals.
- ORIGINAL-BUG: reset copies the definition's word 0x6a into data word 0x52 where 0x6b was meant (0x548f22, 0x548f3c).
- The this-8 thunk at 0x546caf (8 bytes, face slot 3 of cRZUnknown) is not hooked itself; it jumps straight to the
  hooked deleting destructor at 0x546cc0.
- Tests narrow only where the original calls through a pointer it never checks (selector, definition, master definition
  in slots 201 and 352; see the test file).

Slots with no row of their own (folded bodies shared with unrelated classes or too small to hook; our class has the
same behaviour from C++):
- Primary: `AddRef` (0x512780 -> 0x148fb0), `Release` (0x51fa00, cRZUnknown's, hooked under cRZRefCount), 23
  (0x4d9eb0), 57 (0x534030), 108 / 109 (0x1d3da0), 179 (0x1b9a50, a no-op our class declares); 8 to 11 are the
  inherited cEdithObject slots, verified there.
- Face: 7 (0x46390, reads the next part), 10 (0x15e550, reads the facing-turned tile's level), 11 / 12 (0x512840, the
  7-byte `this - 0x2f0` also used by cTSPerson).

## Lane 261222zi: `cEdithObjectModule` slice 6 (creating, deleting and loading objects)

`src/simantics/cEdithObjectModuleSlice6.cpp` (test `tests/edith_object_module_slice6.cpp`): slots 7, 10, 14, 15, 16, 17,
18 and 110, and five helpers. Names are tentative.

| RVA | Ours | What it does |
|---|---|---|
| `0x42bd00` | slot 7 `StepLoadObjects` | one step of a lot load (`LoadStep`, nine steps; slot 6 calls it until it is done) |
| `0x429a70` | slot 10 `RunPostLoadPass` | `cTSObject` slot 202 on every object, a holder before what it holds |
| `0x422d70` | slot 14 `AddObject` | `InsertObject` at the front of the list |
| `0x4258e0` | slot 15 `CreateObjectInterface` | asks the attached modules, else makes a `cEdithMTObject`, `cTSPerson` or `cTSObject` |
| `0x429310` | slot 16 `CreateObject` | makes, numbers and announces an object with all its parts |
| `0x428810` | slot 17 `DeleteObject` | deletes now, through `DestroyObject` |
| `0x423150` | slot 18 `DeleteObjectDeferred` | flags the object, takes it out of its container and lists it for slot 21 |
| `0x42ea30` | slot 110 `LoadObjectIndex` | creates each object of the saved index under its number |
| `0x422910` | `InsertObject` | number slot, state word, object list and every other table |
| `0x422f40` | `AddToInteractionGroups` | the object's entries by (life stage, function) |
| `0x428dc0` | `DestroyObject` | messages 0x82 and 0x83 around emptying the slots and `RemoveObject` |
| `0x42a570` | `FlagForDeletion` | flag 0x10000 on the parts and on what the slots hold, persons excepted |
| `0x42b5a0` | `AnnounceCutoutRemoval` | message 0x118853d9 for a terrain cutout |

Layout added: `+0x1a0c` the version of the object index being loaded (-1 outside a load), `+0x1a10` the next load step,
`+0x1a14` the object index record (type `ObjM`, instance 1; the object groups are instance 2), held from the step that
creates the objects to the end; `+0x1a18` the objects whose saved data is still to be read.

Behaviour worth knowing:
- A load reads a fifth of the objects per step (all of them when that rounds to none).
- An object whose definition is gone is created from what the save says of the definition: its GUID again, else the
  placeholder or the transient person definition. Such stand-ins (also object types 0x10 and 0x11) are deleted at step 4,
  with the persons whose data 0x20 is 3 and who are not available.
- Creating an object sets attribute 0x29 (value) after `ResetObjectData` for a single tile and before it for a multi-tile
  object. When one part fails, the parts made so far are destroyed.
- A deferred delete does nothing when something that holds the object is being deleted already, except for a person.
- Slot 10 gives up on order when holders form a ring or are not listed, and runs the rest as they come.

Library or folded bodies reached by these slots, not hooked (our source uses the containers and the classes' own slots):
| RVA | instantiation |
|---|---|
| `0x41d8f0` | `std::list<T, GZServiceAllocator<T>>` assignment from a range (slot 7's `unread = listed`) |
| `0x41db50`, `0x421240` | the same list's insert of one node, and its constructor |
| `0x421de0`, `0x42e140` | its destructor and `clear` |
| `0x217dd1`, `0x3b1d10` | `GZServiceAllocator::allocate` for 12-byte nodes |
| `0x42e4b0` | `std::unordered_set` insert of a counted object into an object group |
| `0x4207b0` | `std::unordered_map::operator[]` of an interaction group |
| `0x1d3da0`, `0x512840`, `0x264260` | folded one-line slots of unrelated classes |

## Lane 261222zu: `cEdithObjectModule` slice 7 (construction and messages; the class is complete)

`src/simantics/cEdithObjectModuleSlice7.cpp` (test `tests/edith_object_module_slice7.cpp`). Every function of the class is
ours, with no call to an original. It is a real class: `cEdithObjectModule : cIEdithObjectModule (+0, 119 slots, game table
0xdc40d8), cIGZMessageTarget2 (+4, 4 slots, 0xdc42b8)`, 0x1b34 bytes, with the compiler's vtables; its own slots are
virtual calls on `this`. Names are tentative.

| RVA | Ours | What it does |
|---|---|---|
| `0x421310` | constructor | the containers, room for 0x400 objects and 0x10 persons, 57 object groups, the room graph, the message ids |
| `0x427900` | `Create` | a module on the heap |
| `0x42cf90` | slot 35 `UpdateSelectablePersons` | lists the persons that can be selected; says so when their Sims changed |
| `0x422610` | `ComesBefore` | the order of that list |
| `0x426bb0` | `DoMessage` (target face slot 3) | the messages below |
| `0x42c850` | `UpdateObjectGroups` | puts an object in the group of each function it has a tree for, out of the others |
| `0x42c9d0` | `OnWallChanged` | the objects on both sides of a wall: available placement off, scene model placed again |
| `0x42cdb0` | `OnRoomChanged` | gives the objects on a room's tiles the room and its environment score room |

Messages (the constructor's list; the rest go to the handlers objects registered with slot 58, and `DoMessage` answers
false for them):
| Id | Effect |
|---|---|
| `0x2b4d18f6` | `OnRoomChanged(data 1)` |
| `0xb4cf313`, `0x2b4cf319` | a wall was added / removed (`cWallAddSpec` / `cWallRemoveSpec`): `OnWallChanged` |
| `0xac` | the routing slots are read again (as slot 93) |
| `0xa9` | slot 20, `DeleteObjectsOutsideLot` |
| `0x9a` | selects a person when none is selected |
| `0xa3` | the interactions of a definition or of one object changed: interaction groups, object groups, queued actions |
| `0x8b`, `0x8c` | every object's slot 212 / 211 (0x8b after the room graph is built again), then message `0x709ae21b` with 1 / 0 |

Behaviour worth knowing:
- Selectable persons: Sims before pets, then by a score of three person data words (`0x3a` * 1000 - `0x5b` + `0x9c`), then by
  name, then by guid, high to low. ORIGINAL-BUG: only the low byte of the name comparison counts (`0x4227b1`, `0x4227fd`),
  so an accented letter can come out on the wrong side of a plain one.
- A new list is announced with message `0x95`, an empty one also with `0x96` when slot 37 says yes; when nobody is
  selected the next person is.

Library or folded bodies reached by these functions, not hooked (our source uses the containers):
| RVA | instantiation |
|---|---|
| `0x41fd10`, `0x41e830`, `0x41e400`, `0x41f670`, `0x421190`, `0x41e7c0` | `std::sort` of the selectable persons and its parts |
| `0x421270`, `0x421b10`, `0x421dc0` | constructor and destructors of an interaction group (`std::unordered_map`) |
| `0x42d5f0` | the bucket vector's `_Assign_grow` |
| `0x41f960`, `0x420600`, `0x421ba0` | `std::vector<ObjectGroup>::resize`, its value construction, an `ObjectGroup`'s destructor |
| `0x41e2f0` | release of a list's nodes |
| `0x42e4b0`, `0x1d8790` | `std::unordered_set` insert, `std::unordered_map::find` |
| `0x4051c0` | `std::set<int16_t>` lower bound |

Slots without a row of their own: 91 and 92 (`0x1413e0`, `mov eax, ecx; ret`, 3 bytes, folded over many classes) answer the
module itself. UNKNOWN: who calls them (no caller through a known receiver); they are overrides in our table only. The
folded `0x512840` stays unhooked too.

## Behaviour constant tables in the editor, and the object probe (lane 261223za)

`cTSTreeConstants` (0x44 bytes, `Create` `0x44c3c0`, class 'TRCN'; tables `0xdc8248` and `0xdc82b0` at +4) is a constant table
as Edith shows it. Two records make it: 'BCON' has the values (what `cTSBehaviorConstants` reads at run time) and 'TRCN'
the names, descriptions, ranges and display order. `src/ts/cTSTreeConstants.*`; one constant is a `cTSTreeConstant`
(0x5c bytes, table `0xdc81f4`, `src/ts/cTSTreeConstant.*`), which only the table builds.

- **Index and order:** behaviours name a constant by its index, so removing one from the middle leaves an unused gap that the
  next `AddConstant` fills; only the last one is really removed. A new constant's value is the number of the others, and its
  order one past the greatest.
- **`Load`** has the persist system read the 'TRCN' into the table, then takes the values, the name and the flag (bit 15 of the
  'BCON' count word) from the 'BCON'. **`SaveTo`** writes the 'TRCN', drops both records from the caches, then writes the 'BCON' by
  hand: the count word and the values.
- **Versions of 'TRCN':** ranges from version 1, strings as GZ strings from 0x3f (before that padded C strings, read
  through the stream's `cITSPersistDBRecord`), written as 0x55. A constant from before version 1 gets its default range wrong
  (ORIGINAL-BUG at `0x44ca71`: 100 goes into the low end).
- **The sorted list's storage** (+0x30) is the allocator service's, the constants' own vector (+0x24) `operator new`'s.

`cTSObjectProbe` (0x50 bytes, `Create` `0x4de6c0`, class 0x01043951; table `0xdcd840`; `src/ts/cTSObjectProbe.*`) is a profiler
of object behaviour: a ring of 300 frames, each with the trees run in it (tree 0 is "unknown tree") and their numbered steps, and
the average of the last 300 frame times. Nothing in the image asks for its interface (0xb43591), so its slot and record names
come from the bodies alone, and what the two watches at +0x10 and +0x28 of a frame time is unknown.

Library code reached by these functions, not hooked (our source uses the containers):
| RVA | instantiation |
|---|---|
| `0x44bbe0`, `0x44b3a0`, `0x44b150`, `0x44ba60`, `0x44bdc0`, `0x44b320` | `std::sort` of counted pointers and its parts (median partition, heap fallback) |
| `0x38c9a0` | `std::vector` growth over counted pointers, storage from the allocator service |
| `0x4dceb0`, `0x4dd0f0` | `std::vector<ObjectProbeStats>` and `<ObjectProbeTree>` growth |
| `0x4dd4c0`, `0x4dd770` | `std::vector<ObjectProbeFrame>::resize` growth and its move of the old frames |
| `0x4dd6c0`, `0x4dd900` | uninitialised copies of steps and of trees |
| `0xc0b944`, `0xc0b9cb` | `reserve` of steps and of trees |
| `0x176ff0` | `_snprintf` |

## Names settled from the callers (lane 261226zp)

A naming pass over `src/simantics/`: what the callers in `src/ts`, `src/ui` and `src/sg` show about what the interpreter's
lanes had left open. Older sections above still use the former names.

- **Object module (`cEdithObjectModule`).** `mLotChangeBlockers` (+0x1a44) are the objects that block a lot change: generic
  calls 10 and 11 add and remove one, and message 0xde tells the UI whether there are none. `mInstancesByGuid` (+0x1a68) are the
  live instances of each definition. `mObjectDialogs` (+0x1aa0) hold `cITSObjectDialog`s (state 0 waiting, 5 closed). Slot 37
  means "nobody can be played"; slot 66 fills in the lot statistics.
- **Interactions (`cTSInteraction`).** Flag 10: the person's own choice (person data 0xa6 while it runs); 11: picked by the
  autonomy search; 12 and 13: disabled in the pie menu, with or without the categories on its path. +0x32 is the icon mask
  (object attribute 0x65), +0x34 the menu order (attribute 0x68).
- **Person data.** 0x47: takes no interruption; 0x49: footprint state; 0x6d: the interaction's link id; 0x6e: a linked
  interaction was cancelled.
- **Frames (`cTSTreeStackElem`).** +0x18 and +0x1a: the object that runs the tree and the one it runs on; +0x1c: the call mode.
- **Set-operand owners** that read the world: owner 23, sub-id 2 gives the *level* of a room's first tile, not a room id.
- **Arguments that belong to the next call.** Some views give a slot arguments it does not take, because the original pushes
  the arguments of an outer call before the inner one (generic calls 45, 50, 59 and 70, and opcodes that call `AddEntryCount`).
  The stack balances only as a pair, so they are kept as they are here; the lane's feedback file lists the real signatures.

## cEdithLanguage: the instruction set of behaviour trees (lanes 261225a, 261225zw, 261226zj, zl, zm, zs)

`cEdithLanguage` (`src/ts/cEdithLanguage.*`, 12 bytes, class id 0xdb241995, vtable 0xdc4bfc) is a real class, all of it ours:
- **A whole node:** slot 5 (`0x44a280`) writes the text the debugger shows: whose tree the node calls, the name, and (through
  `DescribeOperands`, `0x444450`) what the operands mean. A called tree whose results are kept (flag 8 of its flags) adds
  "[Cacheable": flag 0x10 leaves the stack object out of the cache key, and its cache flags are the temps that are in it, a bit each.
  An expression has neither name nor scope. `DescribeOperands` picks the describer by opcode; eight primitives it describes itself, and
  the rest, and calls of trees, go to `edith::DescribeTreeCall`. A primitive whose first eight operand bytes are -1 was never set.
- **Nodes:** slot 8 (`0x44ad90`) says whether a node can only leave by its true exit, slot 9 (`0x44afb0`) whether it can take time.
- **Constants in operands:** slots 11 and 12 decode and encode a table's constant (7 bits of table, 7 of index), 13 and 14 one
  whose index is in a temp (10 bits of table, 3 of temp). Tables count from 0x1000 (private), 0x2000 (semi-global), 0x100 (global).
- **Values with names:** slot 15 (`0x449f90`) gives the string set that names a variable's values.
- **Described objects:** slots 16 and 17 keep, uncounted, the objects whose attributes the descriptions name (statics `0x10da958`,
  `0x10da954`; the game's descriptions read the same words in the hooked game).
- **Names:** slot 4 (`0x44aca0`) names a type of tree, slot 7 (`0x44abf0`) a primitive, slot 6 (`0x44a810`) what a node runs: a
  primitive, or whose tree it calls. The names are string sets of the group "behavior" (`edith::StringSet`); an entry's number is
  its value plus one.
- **Describers without callees** (`src/ts/cEdithLanguageFormattersL0.*`, namespace `edith`): 15 functions, one a primitive, append
  the meaning of its operands (`XPrimParam`) in parentheses. They are `__stdcall` and need no language; those of UserEvent and Loco
  take the tree's id too. `cEdithLanguage::DescribeOperand` (`0x4453f0`, 42 call sites) appends the name of a variable from its
  data owner and index: from a string set of the shared group, or of the object's or semi-global file's own, from the tree's
  properties (parameters and locals) or from a table of constants. Their hooks date from when the game's slot 5 still led to
  them. The describers that name variables are in `...FormattersL1A*` and `L1B*`.
- **ORIGINAL-BUG** (kept): the words for a token's flags say "memory" by the visible flag, not the memory one (`0x441390`).

## The want simulator's cheats (lane 261225ze, 2026-12-25)

`src/ts/cTSWantCheats.{h,cpp}`, tests `tests/ts_want_cheats.cpp`: `aspiration`, `aspirationLevel`, `aspirationPoints` and
`dumpWants` are real classes on `cCheatCommand`, made by `cTSWantSimulator::Init` (`0x4905e0`) alone; the originals are trapped
(`in_effect: "callers"`), not hooked. The usage is in the header.
- **Slot 9** is `0x3a0650`, folded across cheat classes: `cCheatCommand`'s deleting destructor that stores the base's table
  `0xda502c` first. Ours is the compiler's.
- **ORIGINAL-BUG** (kept): `aspirationLevel Platinum` compares four letters, so only `Plat` is that level and the whole word
  gives level 0 (`0x48c290`).
- `dumpWants` asks for a switch `-f` and drops the answer (`0x48c60c`); ours doesn't ask.

## Snap, the trace log's node lines and opcode 0x1e (lane 261226zy, 2026-12-26)

- **Snap** (opcode `0x2e`, `0x5a5210`, `src/simantics/PrimX2E.cpp`, test `tests/simantics_prim2e.cpp`): puts the object onto the
  stack object (mode 1), one tile in front of it (2), or at one of its routing slots: the one a frame value names (0), one by
  number (3), or an entry of its module's list (4). A routing slot either leads into a container slot or gives a free offset,
  turned with the stack object. `SnapTo` (`0x5a6780`) does the placing.
- A failed snap leaves its reason in attribute `0x34`: 1 a Sim was in the way and agreed to step aside, 2 the worker's
  outcome (another room), otherwise the first report's code plus 2 (so 2 as well when there is no report).
- The original also formats the reason as text behind the globals' slot 31, then drops it. Ours leaves the text out.
- **`SimTraceLog::LogNode`** (`0x5270a0`) swallows every C++ error. **ORIGINAL-BUG** (kept): a node text of 240 characters or
  more leaves its 256-byte line without a terminator (`0x527245`).
