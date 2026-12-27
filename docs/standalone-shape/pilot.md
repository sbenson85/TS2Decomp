# The pilot: creation sites, RTTI, status entries, in game

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Read when checking a class's RTTI and vtable identity, recording the status entries of a shape class, or taking a
class out in game. The pilot is cTSFamilyRelationshipArray (milestone D, lane DK, 2026-10-17):
`src/ts/cTSFamilyRelationshipArray.{h,cpp}`, `tests/ts_family_relationship_array.cpp`,
`src/hook/tables/cTSFamilyRelationshipArray.cpp`.

## The pilot's creation sites (lanes DK, DW)

- cTSFamilyRelationshipArray: two sites, both through the constructor 0x4f2070: `Create` (ours) and the persist resource
  factory `cTSPersistResourceFactoryFamilyRelationshipArray::CreateInstanceByType` 0x4f25d0 (since lane DW ours too,
  `new cTSFamilyRelationshipArray`). The vtables are referenced only by the constructor and Release. So with the two
  hooks on, no object carries the game's vtables.
- cTSPersistResourceFactoryFamilyRelationshipArray (DW): one site, the creator 0x4f2740 (`new 8`, vtable, count; not a
  known function, only its address is stored by the cTSSimCOMDirector constructor). The vtable is referenced only there and
  by the deleting destructor 0x4f2170.
- cTSPersistResKeyList (DW): one site, the factory 0x1f4dc0 (constructor inline; its address stored by the
  cTSPersistCOMDirector getter). Vtables referenced only there and by the deleting destructor 0x1f4d20.

## RTTI and vtable identity

- The compiler emits our RTTI (complete-object locator before each vtable, type descriptors named as the original's
  when the classes are global). Whether anything reads it: the image has no `__RTDynamicCast` / `__RTtypeid` (their
  exception texts "Bad dynamic_cast!" and "Attempted a typeid of NULL pointer!" are absent from the unpacked exe), and
  `tools/xrefs.py <type descriptor>` shows only RTTI data referencing the class's and its interfaces' descriptors (no
  code). Exception matching uses ThrowInfo, not the vtable locator. So nothing in the game reads our locators; check the
  descriptors per class anyway (`db/classes.jsonl` has `td`), since a class that is thrown or caught by type would be
  different.
- Vtable comparisons: xrefs on each vtable RVA; any reference outside the class's own constructor/destructor (a
  `cmp [obj], vtable`) must be understood before the shape is taken. None for this class.

## Status entries

What each kind of function in the shape may be recorded as (slot functions behind adapters, the compiler's adjustor
thunks, folded `shared_vf_*` bodies and thunks, dropped adapters): docs/verification.md. Here:
- Slot functions keep their entries; the notes say the hook is an adapter and the difftest goes through our vtable.
- The pilot's own adjustor thunks (0x4f2f63, 0x4f2f6b, 0x4f2f73, 0x4f37c6, 0x4f37ce, 0x4f37d6, 0x4f2dfc) are the first
  entries of the "compiler-made thunks only in our vtables" row.
- A slot only a secondary interface declares (cTSPersistResKeyList's GetRefCount, persist face slot 11) has no thunk:
  the compiler builds the body with `this` = that face, as the original (`mov eax, [ecx + 8]`).
- Creators that are not known function starts here: 0x4f2740, 0x1f4dc0.

## In game (coordinator)

- One switch per class: with the constructor and Create hooks on, every object carries our vtables and every slot is
  ours, whatever the slot hooks say. Turning a slot hook off no longer turns that slot off. To take the class out
  (bisect), turn off **both** the constructor hook and the factory/Create hook; the slot adapters then serve the
  game-built objects as the hook shape did.
- Slots that were the game's until now run ours in game: AddRef, IsDirty, slots 10/11/12/15, the persist face's key
  accessors and every adjustor thunk.
- Heap: objects from the game's factory are allocated by the game's `operator new` and freed by our sized delete, as
  in the hook shape (both CRTs use the process heap).
